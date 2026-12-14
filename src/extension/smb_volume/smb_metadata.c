/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Macintosh metadata of a file, as the macOS SMB client and Samba vfs_fruit
 * store it: the AFP_AfpInfo stream (60 bytes: "AFP\0", version $00000100,
 * then the 32 bytes of Finder Info at offset 16) and the AFP_Resource
 * stream (the resource fork). Read once, when first needed, by two compound
 * requests: CREATE, READ, CLOSE for AFP_AfpInfo; CREATE, CLOSE for
 * AFP_Resource, whose size comes from the CREATE reply. A missing stream
 * leaves the type guessed from the extension and an empty resource fork.
 * Servers with AAPL readdirattr give all this in the listing instead.
 *
 * On a server without named streams, a file whose "._name" companion was
 * listed (AppleDouble) is read instead with one compound request: CREATE,
 * READ of the first kCompanionRead bytes, CLOSE. The header gives the
 * Finder Info and where the resource fork lies (apple_double.h).
 *
 * A Finder opening a folder asks for every file, so metadata is read in
 * batches: the file asked for and the next ones of the same folder, all the
 * batch's requests in flight together (one round trip instead of
 * kMetaBatch). Static context: a late reply after an expired delay never
 * hits a freed stack, and no batch leaves until the previous one is done.
 */
#include <string.h>

#include "../custom_icon.h"
#include "../desktop_file.h"
#include "../file_types.h"
#include "smb_volume_internal.h"

enum { kAfpInfoSize = 60, kMetaBatch = 8, kCompanionRead = 512 };

typedef struct MetaRequest {
    SmbNode *node;
    int afp_info_found, resource_found, companion_found;
    uint32_t afp_info_length, resource_size, companion_length;
    unsigned char afp_info[kAfpInfoSize];
    unsigned char companion[kCompanionRead];
} MetaRequest;

static struct {
    SmbWait wait;
    int pending;                       /* chains still waiting for their CLOSE reply */
    MetaRequest request[kMetaBatch];
} gBatch;

static void afp_info_opened(struct smb2_context *smb2, int status, void *data, void *request)
{
    (void)smb2; (void)data;
    ((MetaRequest *)request)->afp_info_found = status == 0;
}

static void afp_info_read(struct smb2_context *smb2, int status, void *data, void *request)
{
    MetaRequest *m = (MetaRequest *)request;
    struct smb2_read_reply *reply = (struct smb2_read_reply *)data;

    (void)smb2;
    if (status != 0 || reply == NULL || reply->data == NULL)
        return;
    /* In a compound request libsmb2 does not always read into the buffer
     * given: reply->data always points at the data. */
    m->afp_info_length = reply->data_length < kAfpInfoSize ? reply->data_length : kAfpInfoSize;
    memmove(m->afp_info, reply->data, m->afp_info_length);
}

static void resource_opened(struct smb2_context *smb2, int status, void *data, void *request)
{
    MetaRequest *m = (MetaRequest *)request;

    (void)smb2;
    if (status == 0 && data != NULL) {
        uint64_t eof = ((struct smb2_create_reply *)data)->end_of_file;

        m->resource_found = 1;
        m->resource_size = eof > 0x7FFFFFFFUL ? 0x7FFFFFFFUL : (uint32_t)eof;
    }
}

static void companion_opened(struct smb2_context *smb2, int status, void *data, void *request)
{
    (void)smb2; (void)data;
    ((MetaRequest *)request)->companion_found = status == 0;
}

static void companion_read(struct smb2_context *smb2, int status, void *data, void *request)
{
    MetaRequest *m = (MetaRequest *)request;
    struct smb2_read_reply *reply = (struct smb2_read_reply *)data;

    (void)smb2;
    if (status != 0 || reply == NULL || reply->data == NULL)
        return;
    m->companion_length = reply->data_length < kCompanionRead ? reply->data_length : kCompanionRead;
    memmove(m->companion, reply->data, m->companion_length);
}

static void chain_closed(struct smb2_context *smb2, int status, void *data, void *unused)
{
    (void)smb2; (void)status; (void)data; (void)unused;
    if (--gBatch.pending <= 0)
        gBatch.wait.done = 1;
}

/* CREATE for reading of a named stream of the file. */
static struct smb2_pdu *open_stream(const char *path, smb2_command_cb done, MetaRequest *m)
{
    struct smb2_create_request create;

    memset(&create, 0, sizeof(create));
    create.requested_oplock_level = SMB2_OPLOCK_LEVEL_NONE;
    create.impersonation_level = SMB2_IMPERSONATION_IMPERSONATION;
    create.desired_access = SMB2_FILE_READ_DATA | SMB2_FILE_READ_ATTRIBUTES;
    create.share_access = SMB2_FILE_SHARE_READ | SMB2_FILE_SHARE_WRITE;
    create.create_disposition = SMB2_FILE_OPEN;
    create.create_options = SMB2_FILE_NON_DIRECTORY_FILE;
    create.name = path;
    return smb2_cmd_create_async(gSmb, &create, done, m);
}

/* Appends the next request to the chain; frees the chain on failure. */
static int chain(struct smb2_pdu *pdu, struct smb2_pdu *next)
{
    if (next == NULL) {
        smb2_free_pdu(gSmb, pdu);
        return 0;
    }
    smb2_add_compound_pdu(gSmb, pdu, next);
    return 1;
}

static struct smb2_pdu *close_compound(void)
{
    struct smb2_close_request close_request;

    memset(&close_request, 0, sizeof(close_request));
    memcpy(close_request.file_id, compound_file_id, SMB2_FD_SIZE);
    return smb2_cmd_close_async(gSmb, &close_request, chain_closed, NULL);
}

/* Chain of a file with an AppleDouble companion: CREATE, READ, CLOSE of
 * "._name". */
static int queue_companion_request(MetaRequest *m)
{
    char path[256 + 16];
    struct smb2_pdu *companion;
    struct smb2_read_request read_request;

    smb_companion_path(m->node, path, sizeof(path));
    if ((companion = open_stream(path, companion_opened, m)) == NULL)
        return 0;
    memset(&read_request, 0, sizeof(read_request));
    read_request.length = kCompanionRead;
    read_request.buf = m->companion;
    memcpy(read_request.file_id, compound_file_id, SMB2_FD_SIZE);
    if (!chain(companion, smb2_cmd_read_async(gSmb, &read_request, companion_read, m)) ||
        !chain(companion, close_compound()))
        return 0;
    smb2_queue_pdu(gSmb, companion);
    gBatch.pending++;
    gStats.requests++;
    return 1;
}

/* Builds the two chains of one file and queues them; 0 on failure, with
 * nothing left queued. */
static int queue_requests(MetaRequest *m)
{
    char path[256 + 16];
    struct smb2_pdu *afp_info, *resource;
    struct smb2_read_request read_request;
    size_t length;

    if (m->node->apple_double)
        return queue_companion_request(m);
    smb_server_path(m->node, path, 256);
    length = strlen(path);
    strcpy(path + length, ":AFP_AfpInfo");
    if ((afp_info = open_stream(path, afp_info_opened, m)) == NULL)
        return 0;
    memset(&read_request, 0, sizeof(read_request));
    read_request.length = kAfpInfoSize;
    read_request.buf = m->afp_info;
    memcpy(read_request.file_id, compound_file_id, SMB2_FD_SIZE);
    if (!chain(afp_info, smb2_cmd_read_async(gSmb, &read_request, afp_info_read, m)) ||
        !chain(afp_info, close_compound()))
        return 0;
    strcpy(path + length, ":AFP_Resource");
    if ((resource = open_stream(path, resource_opened, m)) == NULL ||
        !chain(resource, close_compound())) {
        smb2_free_pdu(gSmb, afp_info);
        return 0;
    }
    smb2_queue_pdu(gSmb, afp_info);
    smb2_queue_pdu(gSmb, resource);
    gBatch.pending += 2;
    gStats.requests += 2;
    return 1;
}

static int needs_metadata(const SmbNode *n, int32_t parent)
{
    return n->id != 0 && !n->has_metadata && !n->dir && !smb_synthesized(n) &&
           n->parent == parent;
}

/* fdFlags: only invisible, bundle and name locked are kept. fInited and
 * fdLocation come from another Finder: ours places the icons. */
static void take_finder_info(SmbNode *n, const unsigned char *finder_info)
{
    memcpy(n->finder_info, finder_info, 10);
    n->finder_info[8] &= 0x70;
    n->finder_info[9] = 0;
    gStats.finder_infos++;
}

static void fetch_metadata(SmbNode *n)
{
    int i, k, count = 0, start = (int)(n - gSmbNodes);

    if (!needs_metadata(n, n->parent) || gBatch.pending > 0 || gConnectionLost)
        return;
    memset(&gBatch, 0, sizeof(gBatch));
    /* The file asked for, then the next ones of the same folder. */
    for (k = 0; k < kMaxSmbNodes && count < kMetaBatch; k++) {
        SmbNode *candidate = &gSmbNodes[(start + k) % kMaxSmbNodes];

        if (!needs_metadata(candidate, n->parent))
            continue;
        candidate->has_metadata = 1;                        /* a single attempt */
        gBatch.request[count].node = candidate;
        if (queue_requests(&gBatch.request[count]))
            count++;
        else
            gBatch.request[count].node = NULL;
    }
    if (count == 0 || (smb_pump(&gBatch.wait, kRequestTicks) != 0 && !gBatch.wait.done))
        return;                                             /* delay expired */
    for (i = 0; i < count; i++) {
        MetaRequest *m = &gBatch.request[i];
        AppleDouble ad;

        if (m->node->apple_double) {
            if (m->companion_found && apple_double_parse(m->companion, m->companion_length, &ad)) {
                if (ad.finder_info != NULL)
                    take_finder_info(m->node, ad.finder_info);
                m->node->resource_size = ad.resource_length;
                m->node->resource_offset = ad.resource_offset;
            }
            continue;
        }
        if (m->afp_info_found && m->afp_info_length >= 16 + 10 &&
            memcmp(m->afp_info, "AFP\0\0\0\001\0", 8) == 0)
            take_finder_info(m->node, m->afp_info + 16);
        if (m->resource_found)
            m->node->resource_size = m->resource_size;
    }
}

/* Type and creator, as Basilisk II on a macOS host: the server's Finder
 * Info if type and creator are both non-zero, else the extension table
 * (file_types.c), else "????". */
void smb_finder_type(SmbNode *n, char *finfo)
{
    if (n->id == kSmbDesktopID) {
        memcpy(finfo, "FNDRERIK", 8);
        return;
    }
    if (n->id == kSmbIconID) {
        memcpy(finfo, "iconMACS", 8);                       /* as the Finder makes it */
        return;
    }
    fetch_metadata(n);
    if (memcmp(n->finder_info, "\0\0\0\0", 4) != 0 && memcmp(n->finder_info + 4, "\0\0\0\0", 4) != 0) {
        memcpy(finfo, n->finder_info, 8);
        return;
    }
    if (!mamba_file_type(smb_server_name(n), (unsigned char *)finfo))
        memcpy(finfo, "????????", 8);
}

int32_t smb_resource_size(SmbNode *n)
{
    if (n->id == kSmbDesktopID)
        return kDesktopResourceSize;
    if (n->id == kSmbIconID)
        return custom_icon_fork_size();
    fetch_metadata(n);
    return (int32_t)n->resource_size;
}
