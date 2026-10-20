/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * RAM volume internals, shared by its source files.
 *
 * The tree lives in a node table. Each node carries its CNID (dirID of a
 * folder, file number of a file), its parent's, its MacRoman name (Pascal,
 * 31 bytes at most), its Finder Info (FInfo/DInfo then FXInfo/DXInfo, 32
 * bytes) and its dates; a folder's children are enumerated in table order.
 *
 * Seed nodes:
 * - "Desktop", invisible, type FNDR/ERIK; its resource fork stays writable:
 *   the Finder writes to it on an unlocked volume.
 * - "Lisez-moi", the 2,000-byte witness; "Dossier" holds an accented
 *   MacRoman name, a 31-byte name and "Sous-dossier", which holds the 8 MB
 *   "Gros fichier". Computed contents, locked files, fixed folders (not
 *   renamed, moved or deleted).
 *
 * Created files, and the Desktop resource fork, live in kAllocBlockCount
 * allocation blocks of 512 bytes reserved in the system heap at boot: a fork
 * is a chain of blocks (gNextBlock), never compacted. Fixed limits:
 * kMaxRamNodes nodes, kAllocBlockCount blocks; beyond them, dirFulErr and
 * dskFulErr, never silent truncation.
 */
#ifndef MAMBA_RAM_VOLUME_INTERNAL_H
#define MAMBA_RAM_VOLUME_INTERNAL_H

#include <Files.h>

#include <stdint.h>

#include "../file_manager.h"
#include "../mamba_api.h"

enum {
    kRamVRefNum = -77,
    kWitnessFileNum = 16,
    kDesktopFileNum = 17,
    kDossierDirID = 20,
    kLastSeedID = 24,
    kMaxRamNodes = 48,
    kAllocBlockCount = 128,
    kAllocBlockSize = 512,
    kNoBlock = -1,
    kFirstFreeCNID = 100
};

/* Content of a fork: computed (seed nodes) or stored in allocation blocks. */
enum { kContentNone, kContentWitness, kContentSummer, kContentBig, kContentInBlocks };

/* fdFlags/frFlags fInited: position already set; without it the Finder
 * places the icon itself and ignores fdLocation. frView $0100: icon view
 * (value observed under Snow). */
enum { kFinderInited = 0x0100, kFinderIconView = 0x0100 };

/* Layout read by scripts/ram-volume-forks.py: do not reorder. */
typedef struct RamFork {
    int32_t eof;
    int16_t blocks;             /* allocation blocks of the fork */
    int16_t first;              /* first block, kNoBlock if none */
    uint8_t content;
} RamFork;

typedef struct RamNode {
    int32_t id;                 /* CNID; 0: free entry */
    int32_t parent;
    uint8_t dir;
    uint8_t fixed;              /* seed node: locked, never renamed or moved */
    unsigned char name[32];     /* Pascal, MacRoman */
    unsigned char finder[32];   /* FInfo/DInfo then FXInfo/DXInfo */
    uint32_t crdate, mddate;
    RamFork fork[2];            /* data, resources */
} RamNode;

extern VCB gRamVCB;
extern RamNode gRamNodes[kMaxRamNodes];
extern int16_t gNextBlock[kAllocBlockCount];
extern int16_t gFreeBlockCount;
extern int32_t gNextCNID;

/* ram_forks.c: allocation blocks. */
int ram_forks_init(void);
const char *ram_alloc_blocks_area(void);
int32_t physical_size(int32_t size);
int fork_resize(RamFork *f, int32_t blocks);
void fork_copy(RamFork *f, int32_t pos, unsigned char *buf, int32_t n, int to_fork);
/* Bytes of the fork from pos, at most n, up to and including the first
 * newline (-1: n). */
int32_t fork_newline_span(const RamFork *f, int32_t pos, int32_t n, int newline);
int32_t fork_physical_length(const RamFork *f);

/* ram_catalog.c: seed nodes and their computed contents, names, paths. */
void ram_catalog_seed(void);
unsigned char computed_byte(uint8_t content, int32_t i);
RamNode *ram_node(int32_t id);
RamNode *ram_node_new(void);
void ram_set_name(RamNode *n, const unsigned char *s, int len);
int ram_child_count(int32_t dir, int files_only);
RamNode *ram_child_at(int32_t dir, int index, int files_only);
RamNode *ram_child_named(int32_t dir, const unsigned char *s, int len);
short ram_resolve_path(const unsigned char *name, int32_t start, RamNode **out,
                       const unsigned char **leaf, int *leaf_len);
short ram_resolve(const char *pb, int hfs, RamNode **out);
uint32_t ram_now(void);

/* ram_volume.c: volume state. */
short ram_check_writable(void);
void ram_recount(void);
void ram_touch(RamNode *n);

/* ram_files.c: open files. */
void ram_sync_fcbs(const RamNode *n, int rsrc);
short ram_open(char *pb, int rsrc, char *free_fcb);
short ram_close(char *fcb);
short ram_read(char *pb, char *fcb);
short ram_write(char *pb, char *fcb);
short ram_set_eof(char *pb, char *fcb);
short ram_allocate(char *pb, char *fcb);

/* ram_catalog_calls.c: catalog and volume calls. */
short ram_get_cat_info(char *pb);
short ram_get_file_info(char *pb);
short ram_set_file_info(char *pb);
short ram_set_cat_info(char *pb);
short ram_set_vol_info(char *pb);
short ram_get_vol_info(char *pb, char *wdcb);
short ram_create(char *pb, int dir);
short ram_delete(char *pb);
short ram_rename(char *pb);
short ram_cat_move(char *pb);
short ram_set_lock(char *pb, int lock);
short ram_open_wd(char *pb);
short ram_close_wd(char *wdcb);
short ram_get_wd_info(char *pb, char *wdcb);
short ram_set_default_folder(char *pb);

#endif
