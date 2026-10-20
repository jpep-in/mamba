/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Folder listing through the libsmb2 raw API: CREATE, QUERY_DIRECTORY with
 * replies of at most kListChunk bytes decoded into the node table as they
 * arrive, then CLOSE. smb2_opendir would keep the whole list and ask for
 * 64 KB replies: a 108 KB peak in the block for 200 entries.
 *
 * AAPL extension (Apple, also in Samba vfs_fruit; constants from
 * libcli/smb/smb2_create_ctx.h, handled in vfs_fruit.c check_aapl). A
 * 24-byte "AAPL" create context on a CREATE of the connection: command
 * SERVER_QUERY (1), request bitmap SERVER_CAPS (1), client capability
 * SUPPORTS_READ_DIR_ATTR (1). When the server returns that bit,
 * QUERY_DIRECTORY in FILE_ID_BOTH_DIRECTORY_INFORMATION carries, in place of
 * the short name, the resource fork size and the Finder Info of each entry
 * (Samba, smbd_marshall_dir_entry): one listing is enough, like the HFS
 * catalog. Otherwise metadata is read in batches (smb_metadata.c).
 */
#include <errno.h>
#include <stdlib.h>
#include <string.h>

#include "smb_volume_internal.h"

enum { kListChunk = 16384 };

int gAaplReadDirAttr;

static const unsigned char kAaplCreateContext[48] = {
    0, 0, 0, 0,                        /* Next: last context */
    16, 0, 4, 0,                       /* NameOffset 16, NameLength 4 */
    0, 0, 24, 0,                       /* Reserved, DataOffset 24 */
    24, 0, 0, 0,                       /* DataLength 24 */
    'A', 'A', 'P', 'L', 0, 0, 0, 0,    /* name, padded to 8 */
    1, 0, 0, 0, 0, 0, 0, 0,            /* command SERVER_QUERY, reserved */
    1, 0, 0, 0, 0, 0, 0, 0,            /* request bitmap: SERVER_CAPS */
    1, 0, 0, 0, 0, 0, 0, 0             /* client: SUPPORTS_READ_DIR_ATTR */
};

typedef struct Listing {
    SmbWait wait;
    SmbNode *folder;
    smb2_file_id handle;
    int full;                          /* node table or block full */
    int more;                          /* reply carried entries */
    int aapl_asked;                    /* AAPL context sent with the CREATE */
    uint16_t count;                    /* entries kept, for the rank */
    int relisting;                     /* the folder kept some children */
    char **companions;                 /* names whose "._name" file was listed */
    int companion_count;
} Listing;

/* Directory entry, whatever its information class. */
typedef struct ListEntry {
    const char *name;                  /* UTF-8 */
    uint32_t attributes;
    uint64_t size;
    uint32_t mtime;                    /* seconds since 1970 */
    uint64_t fileid;
    const uint8_t *aapl;               /* 24 AAPL bytes (resource size, Finder Info), or NULL */
} ListEntry;

static uint32_t le32(const uint8_t *p)
{
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

static uint64_t le64(const uint8_t *p)
{
    return (uint64_t)le32(p) | (uint64_t)le32(p + 4) << 32;
}

/* Contexts of the CREATE reply ([MS-SMB2] 2.2.14.2): AAPL capabilities. */
static int server_offers_readdirattr(const uint8_t *contexts, uint32_t len)
{
    uint32_t off = 0;

    while (off + 16 <= len) {
        const uint8_t *e = contexts + off;
        uint32_t next = le32(e), name_off = e[4] | e[5] << 8, name_len = e[6] | e[7] << 8;
        uint32_t data_off = e[10] | e[11] << 8, data_len = le32(e + 12);

        if (name_len == 4 && off + name_off + 4 <= len && memcmp(e + name_off, "AAPL", 4) == 0 &&
            data_len >= 24 && off + data_off + data_len <= len) {
            const uint8_t *d = e + data_off;

            /* command, reserved, reply bitmap, then the server capabilities */
            return le32(d) == 1 && (le64(d + 8) & 1) != 0 && (le64(d + 16) & 1) != 0;
        }
        if (next == 0 || next > len - off)
            break;
        off += next;
    }
    return 0;
}

static void create_done(struct smb2_context *smb2, int status, void *data, void *listing)
{
    Listing *l = (Listing *)listing;
    struct smb2_create_reply *reply = (struct smb2_create_reply *)data;

    (void)smb2;
    if (status == 0) {
        memcpy(l->handle, reply->file_id, SMB2_FD_SIZE);
        if (l->aapl_asked)
            gAaplReadDirAttr = reply->create_context != NULL &&
                server_offers_readdirattr(reply->create_context, reply->create_context_length) ? 1 : -1;
    }
    l->wait.status = status;
    l->wait.done = 1;
}

/* Child kept from a previous listing (folder, open file, or any child if
 * eviction removed nothing): same FileId, or same server name when the
 * server gives none. */
static SmbNode *kept_child(int32_t dir, const ListEntry *e)
{
    int i;

    for (i = 0; i < kMaxSmbNodes; i++) {
        SmbNode *n = &gSmbNodes[i];

        if (n->id == 0 || n->parent != dir || n->id == kSmbDesktopID)
            continue;
        if (e->fileid != 0 ? n->fileid == e->fileid : strcmp(smb_server_name(n), e->name) == 0)
            return n;
    }
    return NULL;
}

/* Finder Info from the AAPL short-name area: type, creator, fdFlags
 * (big-endian, as in AFP_AfpInfo), extended flags, date; zeros if absent. */
static void take_aapl_metadata(SmbNode *n, const uint8_t *aapl)
{
    uint64_t resource_size = le64(aapl);

    memcpy(n->finder_info, aapl + 8, 10);
    n->finder_info[8] &= 0x70;                              /* as in smb_metadata.c */
    n->finder_info[9] = 0;
    if (n->finder_info[0] != 0)
        gStats.finder_infos++;
    n->resource_size = resource_size > 0x7FFFFFFFUL ? 0x7FFFFFFFUL : (uint32_t)resource_size;
    n->has_metadata = 1;                                    /* nothing more to ask */
}

/* Macintosh name of a new node (mac_names.h). A name that lost characters,
 * is longer than 31 bytes or equals a sibling's, case ignored, gets '#' and
 * the node's ID before its extension; nothing is hidden. The UTF-8 name is
 * kept, in the libsmb2 block, when it differs from the Macintosh name.
 * Returns 0 if the block is full. */
static int set_mac_name(SmbNode *n, int32_t folder, const char *server_name)
{
    unsigned char name[256];
    int replaced = mac_name_from_utf8(server_name, name);

    if (replaced || name[0] > kMacNameMax || smb_child_named(folder, name + 1, name[0]) != NULL) {
        mac_name_mangle(name, (uint32_t)n->id, kMacNameMax);
        gStats.mangled++;
    }
    memcpy(n->name, name, (size_t)name[0] + 1);
    n->name[name[0] + 1] = 0;
    if (strcmp(server_name, (const char *)n->name + 1) != 0) {
        if ((n->server_name = malloc(strlen(server_name) + 1)) == NULL)
            return 0;
        strcpy(n->server_name, server_name);
    }
    return 1;
}

/* "._name" files hold the Macintosh metadata of "name" on a server without
 * named streams (AppleDouble): they are not shown; their main file is
 * marked once the whole folder is listed. */
static void note_companion(Listing *l, const char *main_name)
{
    char **grown = realloc(l->companions, (size_t)(l->companion_count + 1) * sizeof(char *));
    char *copy = malloc(strlen(main_name) + 1);

    if (grown == NULL || copy == NULL) {                    /* block full: metadata not found */
        free(copy);
        if (grown != NULL)
            l->companions = grown;
        return;
    }
    l->companions = grown;
    strcpy(copy, main_name);
    l->companions[l->companion_count++] = copy;
}

static void mark_companions(Listing *l)
{
    int i, k;

    for (k = 0; k < l->companion_count; k++) {
        for (i = 0; i < kMaxSmbNodes; i++) {
            SmbNode *n = &gSmbNodes[i];

            if (n->id != 0 && n->parent == l->folder->id && !n->dir &&
                strcmp(smb_server_name(n), l->companions[k]) == 0)
                n->apple_double = 1;
        }
        free(l->companions[k]);
    }
    free(l->companions);
    l->companions = NULL;
    l->companion_count = 0;
}

/* Adds an entry to the folder being listed; 0 if the table or block is full. */
static int add_entry(Listing *l, const ListEntry *e)
{
    SmbNode *n = NULL;

    if (strcmp(e->name, ".") == 0 || strcmp(e->name, "..") == 0)
        return 1;
    if (e->name[0] == '.' && e->name[1] == '_' && e->name[kAppleDoublePrefixLength] != 0) {
        note_companion(l, e->name + kAppleDoublePrefixLength);
        return 1;
    }
    if (l->relisting)
        n = kept_child(l->folder->id, e);
    if (n == NULL) {
        if ((n = smb_node_new()) == NULL && smb_evict(l->folder) > 0)
            n = smb_node_new();
        if (n == NULL)
            return 0;
        n->fileid = e->fileid;
        smb_node_set_id(n, smb_stable_id(e->fileid, l->folder->id, e->name));
        if (!set_mac_name(n, l->folder->id, e->name))
            return 0;
        n->parent = l->folder->id;
    }
    n->rank = l->count++;
    n->dir = (e->attributes & SMB2_FILE_ATTRIBUTE_DIRECTORY) != 0;
    n->size = e->size > 0x7FFFFFFFUL ? 0x7FFFFFFFUL : (uint32_t)e->size;
    n->mtime = e->mtime + kMacEpochOffset;
    if (e->aapl != NULL && !n->dir)
        take_aapl_metadata(n, e->aapl);
    return 1;
}

/* FILETIME (hundreds of ns since 1601) to seconds since 1970. */
static uint32_t unix_time(uint64_t filetime)
{
    uint64_t s = filetime / 10000000UL;

    return s > 11644473600ULL ? (uint32_t)(s - 11644473600ULL) : 0;
}

/* One FILE_ID_BOTH_DIRECTORY_INFORMATION entry ([MS-FSCC] 2.4.17) with the
 * AAPL short-name area: 0 if it is malformed. */
static int decode_both_entry(const uint8_t *e, uint32_t room, ListEntry *out, uint32_t *next)
{
    uint32_t name_len;

    if (room < 104)
        return 0;
    name_len = le32(e + 60);
    if (name_len > room - 104 || (name_len & 1) != 0)
        return 0;
    *next = le32(e);
    out->attributes = le32(e + 56);
    out->size = le64(e + 40);
    out->mtime = unix_time(le64(e + 24));
    out->fileid = le64(e + 96);
    out->aapl = e[68] == 24 ? e + 70 : NULL;                /* AAPL short name */
    out->name = smb2_utf16_to_utf8((const uint16_t *)(const void *)(e + 104), name_len / 2);
    return 1;
}

static int decode_full_entry(struct smb2_context *smb2, const uint8_t *e, uint32_t room,
                             ListEntry *out, uint32_t *next)
{
    struct smb2_iovec v;
    struct smb2_fileidfulldirectoryinformation fs;

    v.buf = (uint8_t *)e;
    v.len = room;
    v.free = NULL;
    memset(&fs, 0, sizeof(fs));
    if (smb2_decode_fileidfulldirectoryinformation(smb2, &fs, &v) < 0)
        return 0;
    *next = fs.next_entry_offset;
    out->name = fs.name;
    out->attributes = fs.file_attributes;
    out->size = fs.end_of_file;
    out->mtime = (uint32_t)fs.last_write_time.tv_sec;
    out->fileid = fs.file_id;
    return 1;
}

/* QUERY_DIRECTORY reply: entries chained by NextEntryOffset, bounded by the
 * reply size; FILE_ID_BOTH_DIRECTORY_INFORMATION with AAPL, otherwise
 * FILE_ID_FULL_DIRECTORY_INFORMATION decoded by libsmb2 ([MS-FSCC] 2.4.18). */
static void query_done(struct smb2_context *smb2, int status, void *data, void *listing)
{
    Listing *l = (Listing *)listing;
    struct smb2_query_directory_reply *reply = (struct smb2_query_directory_reply *)data;
    uint32_t off = 0, next;

    l->more = 0;
    if (status == 0) {
        l->more = 1;
        while (!l->full && off < reply->output_buffer_length) {
            uint32_t room = reply->output_buffer_length - off;
            const uint8_t *raw = reply->output_buffer + off;
            ListEntry e;
            int decoded;

            memset(&e, 0, sizeof(e));
            decoded = gAaplReadDirAttr > 0 ? decode_both_entry(raw, room, &e, &next)
                                           : decode_full_entry(smb2, raw, room, &e, &next);
            if (!decoded) {
                status = -EIO;
                break;
            }
            if (e.name == NULL) {                           /* block full */
                l->full = 1;
                break;
            }
            if (!add_entry(l, &e))
                l->full = 1;
            free((void *)e.name);
            if (next == 0)
                break;
            off += next;
        }
    } else if ((uint32_t)status == SMB2_STATUS_NO_MORE_FILES) {
        status = 0;
    }
    l->wait.status = status;
    l->wait.done = 1;
}

/* Sends pdu and pumps until its callback: one SMB request. */
static int send_and_wait(Listing *l, struct smb2_pdu *pdu, long ticks)
{
    if (pdu == NULL)
        return -ENOMEM;
    if (gConnectionLost) {
        smb2_free_pdu(gSmb, pdu);
        return -ENOTCONN;
    }
    memset(&l->wait, 0, sizeof(l->wait));
    smb2_queue_pdu(gSmb, pdu);
    gStats.requests++;
    return smb_pump(&l->wait, ticks);
}

static int any_child(int32_t dir)
{
    int i;

    for (i = 0; i < kMaxSmbNodes; i++)
        if (gSmbNodes[i].id != 0 && gSmbNodes[i].parent == dir && gSmbNodes[i].id != kSmbDesktopID)
            return 1;
    return 0;
}

/* Partial list removed rather than a wrong valence; folders and open files
 * stay, for their IDs. */
static void drop_listed_files(int32_t dir)
{
    int i;

    for (i = 0; i < kMaxSmbNodes; i++) {
        SmbNode *n = &gSmbNodes[i];

        if (n->id != 0 && n->parent == dir && !n->dir && n->id != kSmbDesktopID &&
            refnum_of_open_file(&gSmbVCB, n->id) == 0)
            smb_node_free(n);
    }
}

/* Fills a folder's children once. Names are converted by set_mac_name; if the node table or the block is
 * full, the partial list is removed and the folder gives memFullErr; a folder
 * the server refuses to list gives kAccessDeniedErr. */
int smb_list_folder(SmbNode *folder)
{
    char path[256];
    static Listing l;                                       /* static: see gConnectionLost */
    struct smb2_create_request create;
    struct smb2_query_directory_request query;
    struct smb2_close_request close_request;
    int status;

    smb_mark_used(folder);
    if (folder->listed)
        return 0;
    smb_server_path(folder, path, sizeof(path));
    memset(&l, 0, sizeof(l));
    l.folder = folder;
    l.relisting = any_child(folder->id);
    memset(&create, 0, sizeof(create));
    create.requested_oplock_level = SMB2_OPLOCK_LEVEL_NONE;
    create.impersonation_level = SMB2_IMPERSONATION_IMPERSONATION;
    create.desired_access = SMB2_FILE_LIST_DIRECTORY | SMB2_FILE_READ_ATTRIBUTES;
    create.file_attributes = SMB2_FILE_ATTRIBUTE_DIRECTORY;
    create.share_access = SMB2_FILE_SHARE_READ | SMB2_FILE_SHARE_WRITE;
    create.create_disposition = SMB2_FILE_OPEN;
    create.create_options = SMB2_FILE_DIRECTORY_FILE;
    create.name = path;
    if (gAaplReadDirAttr == 0) {                            /* first CREATE */
        create.create_context = (uint8_t *)kAaplCreateContext;
        create.create_context_length = sizeof(kAaplCreateContext);
        l.aapl_asked = 1;
    }
    status = send_and_wait(&l, smb2_cmd_create_async(gSmb, &create, create_done, &l),
                           kRequestTicks);
    /* A folder the account may not list: macOS file sharing gives the
     * share's ACL to its root only, a Unix 700 folder refuses Samba's user.
     * Reported as on an AppleShare volume, not as an empty folder. */
    if (status == -EACCES || status == -EPERM || (uint32_t)status == SMB2_STATUS_ACCESS_DENIED)
        return kAccessDeniedErr;
    if (status != 0)
        return status;
    do {
        memset(&query, 0, sizeof(query));
        query.file_information_class = gAaplReadDirAttr > 0 ? SMB2_FILE_ID_BOTH_DIRECTORY_INFORMATION
                                                            : SMB2_FILE_ID_FULL_DIRECTORY_INFORMATION;
        memcpy(query.file_id, l.handle, SMB2_FD_SIZE);
        query.output_buffer_length = kListChunk;
        query.name = "*";
        status = send_and_wait(&l, smb2_cmd_query_directory_async(gSmb, &query, query_done, &l),
                               kRequestTicks);
    } while (status == 0 && l.more && !l.full);
    memset(&close_request, 0, sizeof(close_request));
    memcpy(close_request.file_id, l.handle, SMB2_FD_SIZE);
    send_and_wait(&l, smb2_cmd_close_async(gSmb, &close_request, smb_wait_callback, &l.wait),
                  10 * 60L);
    mark_companions(&l);
    if (status != 0 || l.full) {
        if (l.full)
            gStats.overflows++;
        drop_listed_files(folder->id);
        return l.full ? memFullErr : status;
    }
    folder->listed = 1;
    return 0;
}
