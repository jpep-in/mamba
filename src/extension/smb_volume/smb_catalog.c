/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * SMB volume catalog: the node table shared by the whole volume, its ID
 * index, stable IDs, names and server paths, enumeration, path resolution
 * and eviction.
 */
#include <stdlib.h>
#include <string.h>

#include "smb_volume_internal.h"

/* Mac IDs: derived from the server (stable from one listing to the next,
 * hence after an eviction), between kFirstDerivedID and kFirstFallbackID;
 * numbered from kFirstFallbackID on a collision. */
enum { kFirstDerivedID = 16, kIndexBuckets = 256 };
#define kFirstFallbackID 0x40000000L

SmbNode gSmbNodes[kMaxSmbNodes];
static int32_t gNextFallbackID = kFirstFallbackID;
static int16_t gIndex[kIndexBuckets];  /* ID index: slot + 1 */
static int gFreeHint;                  /* first slot that may be free */
static uint32_t gUseClock;             /* folder use clock, for eviction */

/* Enumeration cursor of smb_child_at: the Finder asks for indexes 1, 2, ...
 * n of the same folder; resuming after the last one found makes enumeration
 * linear instead of quadratic. Invalidated by any change to the table. */
static struct {
    int32_t dir;
    int index, slot, files_only;
} gCursor;

SmbNode *smb_node(int32_t id)
{
    int16_t k;

    if (id == 0)
        return NULL;
    for (k = gIndex[id & (kIndexBuckets - 1)]; k != 0; k = gSmbNodes[k - 1].hash_next)
        if (gSmbNodes[k - 1].id == id)
            return &gSmbNodes[k - 1];
    return NULL;
}

/* Gives a node its ID and enters it in the index. */
void smb_node_set_id(SmbNode *n, int32_t id)
{
    int16_t *bucket = &gIndex[id & (kIndexBuckets - 1)];

    n->id = id;
    n->hash_next = *bucket;
    *bucket = (int16_t)(n - gSmbNodes + 1);
}

static void remove_from_index(SmbNode *n)
{
    int16_t *k = &gIndex[n->id & (kIndexBuckets - 1)], self = (int16_t)(n - gSmbNodes + 1);

    while (*k != 0 && *k != self)
        k = &gSmbNodes[*k - 1].hash_next;
    if (*k == self)
        *k = n->hash_next;
}

/* Stable ID: from the 64-bit FileId if non-zero; otherwise from the parent
 * folder and the server name (32-bit FNV-1a). Samba vfs_fruit gives zero
 * FileIds to an AAPL client (observed with Samba 4.19; likely
 * fruit:zero_file_id). A collision falls back to a numbered ID. */
int32_t smb_stable_id(uint64_t fileid, int32_t parent, const char *server_name)
{
    int32_t id;

    if (fileid != 0) {
        id = (int32_t)((uint32_t)fileid ^ (uint32_t)(fileid >> 32)) & 0x3FFFFFFF;
    } else {
        uint32_t h = 2166136261UL;
        int k;

        for (k = 0; k < 4; k++)
            h = (h ^ (uint8_t)((uint32_t)parent >> (8 * k))) * 16777619UL;
        while (*server_name != 0)
            h = (h ^ (uint8_t)*server_name++) * 16777619UL;
        id = (int32_t)(h & 0x3FFFFFFF);
    }
    if (id < kFirstDerivedID)
        id += kFirstDerivedID;
    if (smb_node(id) != NULL) {
        gStats.id_collisions++;
        return gNextFallbackID++;
    }
    return id;
}

SmbNode *smb_node_new(void)
{
    int k;

    gCursor.dir = 0;
    for (k = 0; k < kMaxSmbNodes; k++) {
        int i = (gFreeHint + k) % kMaxSmbNodes;

        if (gSmbNodes[i].id == 0) {
            memset(&gSmbNodes[i], 0, sizeof(gSmbNodes[i]));
            gFreeHint = i + 1;
            return &gSmbNodes[i];
        }
    }
    return NULL;
}

void smb_node_free(SmbNode *n)
{
    if (n->id != 0)
        remove_from_index(n);
    free(n->server_name);
    memset(n, 0, sizeof(*n));
    gCursor.dir = 0;
    if (n - gSmbNodes < gFreeHint)
        gFreeHint = (int)(n - gSmbNodes);
}

/* Unmount: the table is emptied and the UTF-8 names go back to the block.
 * The table itself is in the INIT's BSS. */
void smb_catalog_forget(void)
{
    int i;

    for (i = 0; i < kMaxSmbNodes; i++)
        smb_node_free(&gSmbNodes[i]);
    memset(gIndex, 0, sizeof(gIndex));
    gFreeHint = 0;
    gCursor.dir = 0;
}

void smb_mark_used(SmbNode *folder)
{
    folder->used = ++gUseClock;
}

/* Server name: the MacRoman name when it is plain ASCII. */
const char *smb_server_name(const SmbNode *n)
{
    return n->server_name != NULL ? n->server_name : (const char *)n->name + 1;
}

/* Server path: UTF-8 names joined by "/", empty for the root. */
void smb_server_path(const SmbNode *n, char *out, size_t max)
{
    const SmbNode *chain[16];
    int depth = 0, i;
    size_t len = 0;

    while (n != NULL && n->id != kRootDirID && depth < 16) {
        chain[depth++] = n;
        n = smb_node(n->parent);
    }
    out[0] = 0;
    for (i = depth - 1; i >= 0; i--) {
        size_t l = strlen(smb_server_name(chain[i]));

        if (len + l + 2 >= max)
            return;
        if (len > 0)
            out[len++] = '/';
        memcpy(out + len, smb_server_name(chain[i]), l + 1);
        len += l;
    }
}

/* UTF-8 to MacRoman: ASCII, then U+00A0 to U+00FF; 0 if impossible. */
int smb_to_macroman(const char *utf8, unsigned char *out, int max)
{
    static const unsigned char latin1[96] = {
        0xCA, 0xC1, 0xA2, 0xA3, 0x00, 0xB4, 0x00, 0xA4, 0xAC, 0xA9, 0xBB, 0xC7, 0xC2, 0x00, 0xA8, 0xF8,
        0xA1, 0xB1, 0x00, 0x00, 0xAB, 0xB5, 0xA6, 0xE1, 0xFC, 0x00, 0xBC, 0xC8, 0x00, 0x00, 0x00, 0xC0,
        0xCB, 0xE7, 0xE5, 0xCC, 0x80, 0x81, 0xAE, 0x82, 0xE9, 0x83, 0xE6, 0xE8, 0xED, 0xEA, 0xEB, 0xEC,
        0x00, 0x84, 0xF1, 0xEE, 0xEF, 0xCD, 0x85, 0x00, 0xAF, 0xF4, 0xF2, 0xF3, 0x86, 0x00, 0x00, 0xA7,
        0x88, 0x87, 0x89, 0x8B, 0x8A, 0x8C, 0xBE, 0x8D, 0x8F, 0x8E, 0x90, 0x91, 0x93, 0x92, 0x94, 0x95,
        0x00, 0x96, 0x98, 0x97, 0x99, 0x9B, 0x9A, 0xD6, 0xBF, 0x9D, 0x9C, 0x9E, 0x9F, 0x00, 0x00, 0xD8,
    };
    const unsigned char *s = (const unsigned char *)utf8;
    int n = 0;

    while (*s) {
        unsigned c = *s++;

        if (c >= 0x80) {
            if ((c & 0xE0) != 0xC0 || (*s & 0xC0) != 0x80)
                return 0;
            c = (c & 0x1F) << 6 | (*s++ & 0x3F);
            if (c < 0xA0 || c > 0xFF || latin1[c - 0xA0] == 0)
                return 0;
            c = latin1[c - 0xA0];
        } else if (c == ':' || c < 0x20) {
            return 0;
        }
        if (n >= max)
            return 0;
        out[1 + n++] = (unsigned char)c;
    }
    out[0] = (unsigned char)n;
    return n > 0;
}

int smb_child_count(int32_t dir, int files_only)
{
    int i, n = 0;

    for (i = 0; i < kMaxSmbNodes; i++)
        if (gSmbNodes[i].id != 0 && gSmbNodes[i].id != kRootDirID &&
            gSmbNodes[i].parent == dir && !(files_only && gSmbNodes[i].dir))
            n++;
    return n;
}

SmbNode *smb_child_at(int32_t dir, int index, int files_only)
{
    int i = 0, wanted = index;

    if (index <= 0)
        return NULL;
    if (gCursor.dir == dir && gCursor.files_only == files_only && gCursor.index < index) {
        i = gCursor.slot + 1;                               /* resume after the last one */
        index -= gCursor.index;
    }
    for (; i < kMaxSmbNodes; i++)
        if (gSmbNodes[i].id != 0 && gSmbNodes[i].id != kRootDirID &&
            gSmbNodes[i].parent == dir && !(files_only && gSmbNodes[i].dir) && --index == 0) {
            gCursor.dir = dir;
            gCursor.index = wanted;
            gCursor.slot = i;
            gCursor.files_only = files_only;
            return &gSmbNodes[i];
        }
    return NULL;
}

static unsigned char ascii_upper(unsigned char c) { return c >= 'a' && c <= 'z' ? c - 32 : c; }

SmbNode *smb_child_named(int32_t dir, const unsigned char *s, int len)
{
    int i, j;

    for (i = 0; i < kMaxSmbNodes; i++) {
        SmbNode *n = &gSmbNodes[i];

        if (n->id == 0 || n->id == kRootDirID || n->parent != dir || n->name[0] != len)
            continue;
        for (j = 0; j < len && ascii_upper(s[j]) == ascii_upper(n->name[j + 1]); j++)
            ;
        if (j == len)
            return n;
    }
    return NULL;
}

/* Name resolution: simple, relative or full, as on the RAM volume; every
 * folder crossed is listed on demand. */
short smb_resolve(const char *pb, int hfs, SmbNode **out)
{
    const unsigned char *name = (const unsigned char *)read32(pb + 18);
    SmbNode *cur = smb_node(request_start_dir(pb, hfs, &gSmbVCB));
    int n, i = 1;

    if (cur == NULL || !cur->dir)
        return dirNFErr;
    n = name != NULL ? name[0] : 0;
    if (n > 0 && name[1] != ':') {
        int j;

        for (j = 1; j <= n && name[j] != ':'; j++)
            ;
        if (j <= n) {                                       /* full path */
            cur = smb_node(kRootDirID);
            i = j + 1;
        }
    } else if (n > 0) {
        i = 2;                                              /* relative path */
    }
    while (i <= n) {
        int element = i, len;

        while (i <= n && name[i] != ':')
            i++;
        len = i - element;
        if (len == 0) {                                     /* "::": parent */
            if (cur->id == kRootDirID)
                return dirNFErr;
            cur = smb_node(cur->parent);
        } else {
            SmbNode *child;

            if (len > 31)
                return bdNamErr;
            if (smb_list_folder(cur) != 0)
                return ioErr;
            if ((child = smb_child_named(cur->id, name + element, len)) == NULL)
                return i > n ? fnfErr : dirNFErr;
            cur = child;
        }
        if (i <= n) {                                       /* separator */
            i++;
            if (!cur->dir)
                return dirNFErr;
        }
    }
    *out = cur;
    return noErr;
}

/*
 * Eviction: the node table serves the whole volume. When it is full, the
 * files of the least recently used listed folder are forgotten; the folder
 * is listed again on demand. Never evicted: folders (their dirIDs live in
 * WDCBs, Finder windows and Standard File), open files (FCBs), the Desktop,
 * and the children of the folder being listed. IDs, derived from the
 * server, stay the same after a new listing. Returns the nodes freed.
 */
int smb_evict(const SmbNode *keep)
{
    int tries, i, freed = 0;

    for (tries = 0; tries < 4 && freed == 0; tries++) {
        SmbNode *victim = NULL;

        for (i = 0; i < kMaxSmbNodes; i++) {
            SmbNode *d = &gSmbNodes[i];

            if (d->id != 0 && d->dir && d->listed && d != keep &&
                (victim == NULL || d->used < victim->used))
                victim = d;
        }
        if (victim == NULL)
            break;
        for (i = 0; i < kMaxSmbNodes; i++) {
            SmbNode *n = &gSmbNodes[i];

            if (n->id != 0 && n->parent == victim->id && !n->dir && n->id != kSmbDesktopID &&
                refnum_of_open_file(&gSmbVCB, n->id) == 0) {
                smb_node_free(n);
                freed++;
            }
        }
        if (freed > 0)
            victim->listed = 0;                             /* to list again */
        else
            victim->used = gUseClock;                       /* nothing to take here */
    }
    if (freed > 0) {
        gStats.evictions++;
        gStats.evicted += (uint32_t)freed;
    }
    return freed;
}
