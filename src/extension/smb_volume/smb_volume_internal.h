/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * SMB volume internals, shared by its source files.
 *
 * Second drive and second VCB, read-only. The catalog is a node table filled
 * folder by folder. UTF-8 names become MacRoman names (mac_names.h); a name
 * that loses characters, is too long or collides gets '#' and its ID. The Desktop the Finder needs on a locked
 * volume is synthesized at the root, and under System 7 the "Icon\r" file
 * of the volume's colour icon.
 */
#ifndef MAMBA_SMB_VOLUME_INTERNAL_H
#define MAMBA_SMB_VOLUME_INTERNAL_H

#include <Files.h>

#include <stdint.h>

#include "../file_manager.h"
#include "../apple_double.h"
#include "../mac_names.h"
#include "../mamba_api.h"

#include <stddef.h>
#include <sys/types.h>
#include <time.h>

#include <smb2/smb2.h>
#include <smb2/libsmb2.h>
#include <smb2/libsmb2-raw.h>
#include <smb2/smb2-errors.h>

enum {
    kSmbVRefNum = -78,
    kSmbDesktopID = 3,
    kSmbIconID = 4,                    /* "Icon\r", System 7 (custom_icon.h) */
    kMaxSmbNodes = 512,
    kMacEpochOffset = 2082844800UL,    /* seconds from 1904 to 1970 */
    /* afpAccessDenied, the error an AppleShare volume returns for a file
     * the user may not open (Inside Macintosh: Files, File Manager result
     * codes); absent from the Retro68 headers. */
    kAccessDeniedErr = -5000,
    /* afpUserNotAuth, the error of an AppleShare login refused for a wrong
     * name or password (same source). */
    kUserNotAuthErr = -5023
};

/* Time a request served in the hook may take, during which the Mac waits:
 * past it the connection is declared lost. 15 s let a 16 KB reply through
 * on a slow link (MacIP over LocalTalk: a few KB/s). */
#define kRequestTicks (15 * 60L)

typedef struct SmbNode {
    int32_t id, parent;
    uint64_t fileid;                   /* server FileId, 0 if it gives none */
    uint32_t used;                     /* folder: last use (gUseClock) */
    int16_t hash_next;                 /* ID index chain: slot + 1 */
    uint8_t dir, listed;
    unsigned char name[33];            /* Pascal, MacRoman, followed by a 0 */
    char *server_name;                 /* UTF-8 server name if it differs, in the
                                          libsmb2 block; NULL otherwise */
    uint32_t size, mtime;
    uint8_t has_metadata;              /* Finder Info and resource fork read */
    uint8_t finder_info[10];           /* type, creator, fdFlags (AFP_AfpInfo) */
    uint32_t resource_size;            /* size of the AFP_Resource stream */
    uint8_t apple_double;              /* metadata in a "._name" companion file */
    uint32_t resource_offset;          /* resource fork offset in that file */
    uint16_t rank;                     /* rank in its folder, listing order */
} SmbNode;

/* Wait context of one request. Always static: libsmb2 calls back pending
 * requests when the context is destroyed (SMB2_STATUS_SHUTDOWN), and a late
 * callback must never hit a stack that was reused. */
typedef struct SmbWait {
    volatile int done;
    int status;
    void *data;
} SmbWait;

extern struct smb2_context *gSmb;
extern MambaSmbStats gStats;
extern VCB gSmbVCB;
extern SmbNode gSmbNodes[kMaxSmbNodes];
extern int gConnectionLost;
extern int gAaplReadDirAttr;           /* AAPL: 0 not tried, 1 readdirattr, -1 refused */

/* smb_session.c: private stack, memory and the libsmb2 session. */
long smb_on_private_stack(long (*fn)(void *), void *arg);
void smb_wait_callback(struct smb2_context *smb2, int status, void *data, void *wait);
int smb_pump(SmbWait *wait, long ticks);
void smb_disconnect(void);
const char *smb_share_name(void);

/* Files served from memory, not from the server: Desktop and "Icon\r". */
static inline int smb_synthesized(const SmbNode *n)
{
    return n->id == kSmbDesktopID || n->id == kSmbIconID;
}

/* smb_volume.c: the volume. */
short smb_volume_drive(void);

/* smb_catalog.c: node table and paths. */
SmbNode *smb_node(int32_t id);
SmbNode *smb_node_new(void);
void smb_node_free(SmbNode *n);
void smb_node_set_id(SmbNode *n, int32_t id);
int32_t smb_stable_id(uint64_t fileid, int32_t parent, const char *server_name);
const char *smb_server_name(const SmbNode *n);
void smb_server_path(const SmbNode *n, char *out, size_t max);
void smb_companion_path(const SmbNode *n, char *out, size_t max);
int smb_child_count(int32_t dir, int files_only);
SmbNode *smb_child_at(int32_t dir, int index, int files_only);
SmbNode *smb_child_named(int32_t dir, const unsigned char *s, int len);
short smb_resolve(const char *pb, int hfs, SmbNode **out);
void smb_mark_used(SmbNode *folder);
int smb_evict(const SmbNode *keep);
void smb_catalog_forget(void);

/* smb_listing.c: folder listings. */
int smb_list_folder(SmbNode *d);

/* smb_metadata.c: Finder Info and resource forks. */
void smb_finder_type(SmbNode *n, char *finfo);
int32_t smb_resource_size(SmbNode *n);

/* smb_files.c: open files. */
short smb_open(char *pb, int rsrc, char *free_fcb);
short smb_read(char *pb, char *fcb, int16_t refnum);
short smb_close(char *fcb, int16_t refnum);
const MambaTransfer *smb_files_last_transfer(void);
void smb_files_reset_transfer(void);
void smb_files_forget(void);

#endif
