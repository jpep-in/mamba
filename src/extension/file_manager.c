/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * File Manager helpers shared by Mamba's volumes (see file_manager.h).
 */
#include <string.h>

#include "file_manager.h"

enum { kWDRefNumMin = -32767, kWDRefNumMax = -4096 };

int is_refnum_call(int trap)
{
    switch (trap) {
    case kTrapClose: case kTrapRead: case kTrapWrite: case kTrapAllocate: case kTrapGetEOF:
    case kTrapSetEOF: case kTrapGetFPos: case kTrapSetFPos: case kTrapFlushFile:
        return 1;
    }
    return 0;
}

char *volume_fcb(const VCB *vcb, int16_t refnum)
{
    char *table = fcb_table();
    int16_t length = read16(table);

    if (refnum < 2 || refnum + fcb_entry_size() > length)
        return NULL;
    if (read32(table + refnum + kFcbFileNum) == 0 ||
        read32(table + refnum + kFcbVCB) != (int32_t)vcb)
        return NULL;
    return table + refnum;
}

int16_t refnum_of_open_file(const VCB *vcb, int32_t file_num)
{
    char *table = fcb_table();
    int16_t length = read16(table), step = fcb_entry_size(), off;

    for (off = 2; off + step <= length; off += step)
        if (read32(table + off + kFcbFileNum) == file_num &&
            read32(table + off + kFcbVCB) == (int32_t)vcb)
            return off;
    return 0;
}

int volume_has_open_files(const VCB *vcb)
{
    char *table = fcb_table();
    int16_t length = read16(table), step = fcb_entry_size(), off;

    for (off = 2; off + step <= length; off += step)
        if (read32(table + off + kFcbFileNum) != 0 &&
            read32(table + off + kFcbVCB) == (int32_t)vcb)
            return 1;
    return 0;
}

/* Directory of a WDCB of vcb (offset in the WDCB array), or 0. */
static int32_t working_directory(const VCB *vcb, int32_t off)
{
    char *array = *(char **)kWDCBsPtr;

    if (off < 2 || off >= read16(array) || (off - 2) % kWdcbSize != 0)
        return 0;
    if (read32(array + off + kWdcbVCB) != (int32_t)vcb)
        return 0;
    return read32(array + off + kWdcbDirID);
}

int32_t request_start_dir(const char *pb, int hfs, const VCB *vcb)
{
    int16_t vref = read16(pb + 22);
    int32_t dir = hfs ? read32(pb + 48) : 0;

    if (dir != 0)
        return dir;
    if (vref == 0)
        dir = working_directory(vcb, kDefaultWdcb);
    else if (vref <= kWDRefNumMax)
        dir = working_directory(vcb, (int32_t)vref - kWDRefNumMin);
    return dir != 0 ? dir : kRootDirID;
}

int32_t request_position(const char *pb, const char *fcb)
{
    int32_t offset = read32(pb + 46);                       /* ioPosOffset */

    switch (read16(pb + 44) & 3) {                          /* ioPosMode */
    case fsAtMark: return read32(fcb + kFcbMark);
    case fsFromStart: return offset;
    case fsFromLEOF: return read32(fcb + kFcbEOF) + offset;
    default: return read32(fcb + kFcbMark) + offset;
    }
}

void set_mark(char *pb, char *fcb, int32_t pos)
{
    write32(fcb + kFcbMark, pos);
    write32(pb + 46, pos);                                  /* ioPosOffset */
}

short set_file_position(char *pb, char *fcb)
{
    int32_t pos = request_position(pb, fcb), eof = read32(fcb + kFcbEOF);
    short err = pos < 0 ? posErr : noErr;

    write32(pb + 40, 0);                                    /* ioActCount */
    if (pos > eof) {
        pos = eof;
        err = eofErr;
    }
    set_mark(pb, fcb, pos);
    return err;
}

short get_file_position(char *pb, const char *fcb)
{
    write32(pb + 40, 0);                                    /* ioActCount */
    write32(pb + 46, read32(fcb + kFcbMark));               /* ioPosOffset */
    return noErr;
}

int request_newline(const char *pb)
{
    int16_t mode = read16(pb + 44);                         /* ioPosMode */

    return (mode & 0x80) ? (unsigned char)(mode >> 8) : -1;
}

int32_t newline_span(const unsigned char *p, int32_t n, int newline)
{
    const unsigned char *end = newline < 0 ? NULL : memchr(p, newline, (size_t)n);

    return end != NULL ? (int32_t)(end - p) + 1 : n;
}

void return_name(char *pb, const unsigned char *pname)
{
    unsigned char *out = (unsigned char *)read32(pb + 18);  /* ioNamePtr */

    if (out != NULL)
        memcpy(out, pname, (size_t)pname[0] + 1);
}

/* Synchronous _HFSDispatch from the hook: only for the raw selectors ($D to
 * $F), which do not go through the File Manager queue. */
static short hfs_dispatch(char *pb, long selector)
{
    register char *a0 __asm__("a0") = pb;
    register long d0 __asm__("d0") = selector;

    __asm__ volatile(".word 0xA260" : "+r"(d0) : "r"(a0) : "d1", "d2", "a1", "memory", "cc");
    return (short)d0;
}

short setup_working_directory(short vref, long proc_id, long dir_id, short *wd)
{
    static WDPBRec request;                                 /* never the caller's block */
    short err;

    memset(&request, 0, sizeof(request));
    request.ioVRefNum = vref;
    request.ioWDProcID = proc_id;
    request.ioWDDirID = dir_id;
    err = hfs_dispatch((char *)&request, 0x0D);
    if (err == noErr)
        *wd = request.ioVRefNum;
    return err;
}

short set_default_directory(short vref, long proc_id, long dir_id)
{
    static WDPBRec request;                                 /* never the caller's block */

    memset(&request, 0, sizeof(request));
    request.ioVRefNum = vref;                               /* a vRefNum, never a WD */
    request.ioWDProcID = proc_id;
    request.ioWDDirID = dir_id;                             /* ioDirID */
    return hfs_dispatch((char *)&request, 0x0E);
}
