/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * File Manager structures and conventions shared by Mamba's volumes: trap
 * numbers, FCB fields, working directories, starting directory and position
 * of a request (Inside Macintosh II and IV, TFS sources).
 */
#ifndef MAMBA_FILE_MANAGER_H
#define MAMBA_FILE_MANAGER_H

#include <Files.h>

#include <stdint.h>

#include "mac_lowmem.h"

enum {
    kExtFSErr = -58,               /* "not for me", passed on to the next hook */
    kRootDirID = 2,
    kHFSTrapBit = 0x0200,          /* ioTrap: HFS variant (ioDirID valid) */
    kAsyncTrapBit = 0x0400,        /* ioTrap: asynchronous call */
    kVolumeBusyBit = 0x0040,       /* vcbAtrb: files open */
    kVolumeLockedBits = 0x8080     /* vcbAtrb: software and hardware lock */
};

/* Low byte of ioTrap. */
enum {
    kTrapOpen = 0x00, kTrapClose = 0x01, kTrapRead = 0x02, kTrapWrite = 0x03,
    kTrapGetVolInfo = 0x07, kTrapCreate = 0x08, kTrapDelete = 0x09, kTrapOpenRF = 0x0A,
    kTrapRename = 0x0B, kTrapGetFileInfo = 0x0C, kTrapSetFileInfo = 0x0D,
    kTrapUnmountVol = 0x0E, kTrapMountVol = 0x0F, kTrapAllocate = 0x10, kTrapGetEOF = 0x11,
    kTrapSetEOF = 0x12, kTrapFlushVol = 0x13, kTrapSetVol = 0x15, kTrapEject = 0x17, kTrapGetFPos = 0x18,
    kTrapOffline = 0x35, kTrapSetFilLock = 0x41, kTrapRstFilLock = 0x42,
    kTrapSetFilType = 0x43, kTrapSetFPos = 0x44, kTrapFlushFile = 0x45,
    kTrapHFSDispatch = 0x60
};

/* _HFSDispatch selectors (D0). */
enum {
    kSelOpenWD = 1, kSelCloseWD = 2, kSelSetDir = 3, kSelCatMove = 5, kSelDirCreate = 6, kSelGetWDInfo = 7,
    kSelGetCatInfo = 9, kSelSetCatInfo = 10, kSelSetVolInfo = 11
};

/* WDCB fields (FSEqu.a: WDVCBPtr, WDDirID, WDCatHint, WDProcID), 16 bytes
 * each; the array at WDCBsPtr starts with its length word, and the entry at
 * offset 2 is the default WDCB (TFSVOL.a, SetDefWDCB). */
enum { kWdcbVCB = 0, kWdcbDirID = 4, kWdcbCatHint = 8, kWdcbProcID = 12, kWdcbSize = 16,
       kDefaultWdcb = 2 };

/* FCB fields (IM IV-179) and fcbMdRByt flags. */
enum {
    kFcbFileNum = 0, kFcbFlags = 4, kFcbEOF = 8, kFcbPhysLen = 12, kFcbMark = 16,
    kFcbVCB = 20, kFcbClumpSize = 30, kFcbFileType = 50, kFcbDirID = 58, kFcbName = 62
};
enum { kFcbWrite = 0x01, kFcbResource = 0x02, kFcbDirty = 0x80 };

static inline int trap_number(const char *pb) { return read16(pb + 6) & 0xFF; }
static inline int is_hfs_call(const char *pb) { return (read16(pb + 6) & kHFSTrapBit) != 0; }
static inline int is_async_call(const char *pb) { return (read16(pb + 6) & kAsyncTrapBit) != 0; }

/* Calls that name a file by refnum: the volume follows from the FCB. */
int is_refnum_call(int trap);

static inline char *fcb_table(void) { return *(char **)kFCBSPtr; }
static inline int16_t fcb_entry_size(void) { return read16((char *)kFSFCBLen); }

/* FCB of refnum if it is an open file of vcb, else NULL. */
char *volume_fcb(const VCB *vcb, int16_t refnum);
/* Refnum of the first FCB of vcb open on file_num, or 0. */
int16_t refnum_of_open_file(const VCB *vcb, int32_t file_num);
int volume_has_open_files(const VCB *vcb);

/* Starting directory of a request (IM IV-99, TFSVOL.a DtrmV1): ioDirID if
 * non-zero in an HFS call; else the WDCB named by ioVRefNum, or the default
 * WDCB if ioVRefNum is 0; else the root. */
int32_t request_start_dir(const char *pb, int hfs, const VCB *vcb);

/* Position asked by ioPosMode and ioPosOffset, relative to the FCB mark. */
int32_t request_position(const char *pb, const char *fcb);

/* Mark and ioPosOffset after a refused or clamped positioning: the ROM's
 * Seek leaves them at the position reached, negative included. */
void set_mark(char *pb, char *fcb, int32_t pos);

/* SetFPos as the ROM does it for HFS, a Read of 0 bytes: the mark past the
 * EOF stays at the EOF with eofErr; a negative position is posErr and still
 * becomes the mark. */
short set_file_position(char *pb, char *fcb);

/* GetFPos: the mark in ioPosOffset, noErr even if it is negative, as HFS
 * answers under System 6.0.8 (docs/en/notes/fs-09-read-edge-cases.md). */
short get_file_position(char *pb, const char *fcb);

/* Newline character of a Read (IM II-84: bit 7 of ioPosMode enables
 * newline mode, its high byte is the character), or -1. */
int request_newline(const char *pb);

/* Length of the first n bytes of p up to and including newline, or n if
 * newline is -1 or absent. */
int32_t newline_span(const unsigned char *p, int32_t n, int newline);

/* Copies a Pascal name to ioNamePtr, if the caller gave one. */
void return_name(char *pb, const unsigned char *pname);

/* SetupWDCB (_HFSDispatch $0D), the raw call offered to external file
 * systems since October 1985: it reuses a WDCB of the same volume, directory
 * and ioWDProcID. Safe from the hook (TFS.a, TFSVOL.a). */
short setup_working_directory(short vref, long proc_id, long dir_id, short *wd);

/* SetupDef (_HFSDispatch $0E), the raw call offered to external file
 * systems with SetupWDCB (TFSVOL.a, 26 September 1985): sets DefVRefNum to
 * the volume's vRefNum, DefVCBPtr, and the default WDCB (dirID, no catalog
 * hint, ioWDProcID). What HSetVol does on an HFS volume (TFSVOL.a, SetDir,
 * SetDefDir). */
short set_default_directory(short vref, long proc_id, long dir_id);

#endif
