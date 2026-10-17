/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * RAM volume catalog: seed nodes, node table, names and path resolution.
 */
#include <string.h>

#include "../desktop_file.h"
#include "ram_volume_internal.h"

RamNode gRamNodes[kMaxRamNodes];
int32_t gNextCNID = kFirstFreeCNID;

/* Text of the file with an accented name, in MacRoman (É = $83, é = $8E,
 * à = $88). */
static const char kSummerText[] = "\x83t\x8E \x88 Cupertino, 1987.\r";

typedef struct RamSeed {
    const char *name;
    int32_t id, parent;
    uint8_t dir;
    int32_t data_size, rsrc_size;
    const char *type_creator;
    uint16_t finder_flags;
    int16_t v, h;               /* icon position in the parent's window */
    uint8_t data_content;
} RamSeed;

static const RamSeed kSeeds[] = {
    { "Mamba", kRootDirID, 1, 1, 0, 0, NULL, 0, 0, 0, kContentNone },
    { "Desktop", kDesktopFileNum, kRootDirID, 0, 0, kDesktopResourceSize, "FNDRERIK", 0x4000,
      0, 0, kContentNone },
    { "Dossier", kDossierDirID, kRootDirID, 1, 0, 0, NULL, 0, 20, 50, kContentNone },
    { kMambaWitnessName, kWitnessFileNum, kRootDirID, 0, kMambaWitnessSize, 0, "TEXTttxt", 0,
      20, 150, kContentWitness },
    { "\x83t\x8E \x88 Cupertino", 21, kDossierDirID, 0, sizeof(kSummerText) - 1, 0, "TEXTttxt",
      0, 20, 50, kContentSummer },
    { kMambaLongName, 23, kDossierDirID, 0, 100, 0, "TEXTttxt", 0, 80, 110, kContentWitness },
    { "Sous-dossier", 22, kDossierDirID, 1, 0, 0, NULL, 0, 20, 170, kContentNone },
    { "Gros fichier", 24, 22, 0, kMambaBigSize, 0, "BINA????", 0, 20, 50, kContentBig },
};

enum { kSeedCount = sizeof(kSeeds) / sizeof(kSeeds[0]) };

uint32_t ram_now(void)
{
    return lowmem_time();
}

RamNode *ram_node(int32_t id)
{
    int i;

    for (i = 0; i < kMaxRamNodes; i++)
        if (gRamNodes[i].id == id && id != 0)
            return &gRamNodes[i];
    return NULL;
}

RamNode *ram_node_new(void)
{
    int i;

    for (i = 0; i < kMaxRamNodes; i++)
        if (gRamNodes[i].id == 0) {
            memset(&gRamNodes[i], 0, sizeof(gRamNodes[i]));
            gRamNodes[i].fork[0].first = gRamNodes[i].fork[1].first = kNoBlock;
            gRamNodes[i].fork[0].content = gRamNodes[i].fork[1].content = kContentInBlocks;
            return &gRamNodes[i];
        }
    return NULL;
}

void ram_set_name(RamNode *n, const unsigned char *s, int len)
{
    n->name[0] = (unsigned char)len;
    memcpy(n->name + 1, s, (size_t)len);
}

/* DInfo of a seed folder: frRect offset by depth, frFlags, frLocation,
 * frView. */
static void seed_folder_info(RamNode *n, const RamSeed *s)
{
    int16_t shift = (int16_t)(s->id == kDossierDirID ? 0 : 30);

    write16((char *)n->finder + 0, (int16_t)(80 + shift));
    write16((char *)n->finder + 2, (int16_t)(60 + shift));
    write16((char *)n->finder + 4, (int16_t)(270 + shift));
    write16((char *)n->finder + 6, (int16_t)(400 + shift));
    write16((char *)n->finder + 8, kFinderInited);
    write16((char *)n->finder + 10, s->v);
    write16((char *)n->finder + 12, s->h);
    write16((char *)n->finder + 14, kFinderIconView);
}

/* Seed nodes, with the Desktop resource fork copied into allocation blocks. */
void ram_catalog_seed(void)
{
    int i;

    for (i = 0; i < kSeedCount; i++) {
        const RamSeed *s = &kSeeds[i];
        RamNode *n = ram_node_new();

        n->id = s->id;
        n->parent = s->parent;
        n->dir = s->dir;
        n->fixed = s->id != kDesktopFileNum;                /* the Desktop stays writable */
        ram_set_name(n, (const unsigned char *)s->name, (int)strlen(s->name));
        n->crdate = n->mddate = kMambaWitnessDate;
        if (s->dir) {
            if (s->id != kRootDirID)
                seed_folder_info(n, s);
            continue;
        }
        memcpy(n->finder, s->type_creator, 8);              /* FInfo */
        write16((char *)n->finder + 8, (int16_t)(s->finder_flags | kFinderInited));
        write16((char *)n->finder + 10, s->v);
        write16((char *)n->finder + 12, s->h);
        n->fork[0].content = s->data_content;
        n->fork[0].eof = s->data_size;
        n->fork[1].content = kContentNone;
        if (s->id == kDesktopFileNum) {
            n->fork[0].content = n->fork[1].content = kContentInBlocks;
            fork_resize(&n->fork[1], physical_size(kDesktopResourceSize) / kAllocBlockSize);
            fork_copy(&n->fork[1], 0, (unsigned char *)desktop_resource_fork(),
                      kDesktopResourceSize, 1);
            n->fork[1].eof = kDesktopResourceSize;
        }
    }
}

unsigned char computed_byte(uint8_t content, int32_t i)
{
    switch (content) {
    case kContentWitness: return mamba_witness_byte(i);
    case kContentSummer: return (unsigned char)kSummerText[i];
    case kContentBig: return mamba_big_byte(i);
    }
    return 0;
}

/* Children of a folder; files_only for GetFileInfo, which does not see
 * folders. */
int ram_child_count(int32_t dir, int files_only)
{
    int i, n = 0;

    for (i = 0; i < kMaxRamNodes; i++)
        if (gRamNodes[i].id != 0 && gRamNodes[i].id != kRootDirID &&
            gRamNodes[i].parent == dir && !(files_only && gRamNodes[i].dir))
            n++;
    return n;
}

RamNode *ram_child_at(int32_t dir, int index, int files_only)
{
    int i;

    for (i = 0; i < kMaxRamNodes; i++)
        if (gRamNodes[i].id != 0 && gRamNodes[i].id != kRootDirID &&
            gRamNodes[i].parent == dir && !(files_only && gRamNodes[i].dir) && --index == 0)
            return &gRamNodes[i];
    return NULL;
}

/* MacRoman upper case, diacritics kept (like HFS name comparison: case
 * ignored, diacritical marks significant). Accented lower case from $87 to
 * $9F and their upper case. */
static unsigned char fold_case(unsigned char c)
{
    static const unsigned char upper[25] = {
        0xE7, 0xCB, 0xE5, 0x80, 0xCC, 0x81, 0x82, 0x83, 0xE9, 0xE6, 0xE8, 0xEA, 0xED, /* $87-$93 */
        0xEB, 0xEC, 0x84, 0xEE, 0xF1, 0xEF, 0x85, 0xCD, 0xF2, 0xF4, 0xF3, 0x86,       /* $94-$9F */
    };

    if (c >= 'a' && c <= 'z')
        return (unsigned char)(c - 32);
    if (c >= 0x87 && c <= 0x9F)
        return upper[c - 0x87];
    if (c == 0xBE) return 0xAE; /* æ */
    if (c == 0xBF) return 0xAF; /* ø */
    if (c == 0xCF) return 0xCE; /* œ */
    return c;
}

static int same_name(const unsigned char *pname, const unsigned char *s, int len)
{
    int j;

    if (pname[0] != len)
        return 0;
    for (j = 0; j < len && fold_case(s[j]) == fold_case(pname[j + 1]); j++)
        ;
    return j == len;
}

RamNode *ram_child_named(int32_t dir, const unsigned char *s, int len)
{
    int i;

    for (i = 0; i < kMaxRamNodes; i++)
        if (gRamNodes[i].id != 0 && gRamNodes[i].id != kRootDirID &&
            gRamNodes[i].parent == dir && same_name(gRamNodes[i].name, s, len))
            return &gRamNodes[i];
    return NULL;
}

/*
 * Resolves a path from the starting directory: simple name, relative path
 * (":a:b", "::" for the parent) or full path ("Mamba:a:b", whose first
 * element, the volume, already chose ReqstVol). An element longer than 31
 * bytes gives bdNamErr; names are never truncated. With leaf non-NULL, stops
 * before the last element: *out receives the parent folder and *leaf,
 * *leaf_len the name to create or look up.
 */
short ram_resolve_path(const unsigned char *name, int32_t start, RamNode **out,
                       const unsigned char **leaf, int *leaf_len)
{
    RamNode *cur = ram_node(start);
    int n, i = 1;

    if (cur == NULL || !cur->dir)
        return dirNFErr;
    n = name != NULL ? name[0] : 0;
    if (n > 0 && name[1] != ':') {
        int j;

        for (j = 1; j <= n && name[j] != ':'; j++)
            ;
        if (j <= n) {                                       /* full path */
            cur = ram_node(kRootDirID);
            i = j + 1;
        }
    } else if (n > 0) {
        i = 2;                                              /* relative path */
    }
    if (leaf != NULL) {
        *leaf = NULL;
        *leaf_len = 0;
    }
    while (i <= n) {
        int element = i, len;

        while (i <= n && name[i] != ':')
            i++;
        len = i - element;
        if (leaf != NULL && i > n && len > 0) {             /* last element */
            if (len > 31)
                return bdNamErr;
            *leaf = name + element;
            *leaf_len = len;
            break;
        }
        if (len == 0) {                                     /* "::": parent */
            if (cur->id == kRootDirID)
                return dirNFErr;
            cur = ram_node(cur->parent);
        } else {
            RamNode *child;

            if (len > 31)
                return bdNamErr;
            child = ram_child_named(cur->id, name + element, len);
            if (child == NULL)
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

short ram_resolve(const char *pb, int hfs, RamNode **out)
{
    return ram_resolve_path((const unsigned char *)read32(pb + 18),
                            request_start_dir(pb, hfs, &gRamVCB), out, NULL, NULL);
}
