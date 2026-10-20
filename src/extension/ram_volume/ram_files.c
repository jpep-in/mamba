/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * RAM volume open files: Open, Close, Read, Write, SetEOF, Allocate, and the
 * FCBs that mirror each fork (SetFPos: file_manager.c).
 */
#include <string.h>

#include "ram_volume_internal.h"

/* First FCB open for writing on this fork, or 0. */
static int16_t writer_refnum(int32_t file_num, int rsrc)
{
    char *table = fcb_table();
    int16_t length = read16(table), step = fcb_entry_size(), off;

    for (off = 2; off + step <= length; off += step) {
        char *fcb = table + off;

        if (read32(fcb + kFcbFileNum) == file_num && read32(fcb + kFcbVCB) == (int32_t)&gRamVCB &&
            ((fcb[kFcbFlags] & kFcbResource) != 0) == rsrc && (fcb[kFcbFlags] & kFcbWrite))
            return off;
    }
    return 0;
}

/* Every FCB of a fork takes its logical and physical length (like AdjEOF in
 * HFS), its name and its folder. */
void ram_sync_fcbs(const RamNode *n, int rsrc)
{
    char *table = fcb_table();
    int16_t length = read16(table), step = fcb_entry_size(), off;
    const RamFork *f = &n->fork[rsrc];

    for (off = 2; off + step <= length; off += step) {
        char *fcb = table + off;

        if (read32(fcb + kFcbFileNum) != n->id || read32(fcb + kFcbVCB) != (int32_t)&gRamVCB ||
            ((fcb[kFcbFlags] & kFcbResource) != 0) != rsrc)
            continue;
        write32(fcb + kFcbEOF, f->eof);
        write32(fcb + kFcbPhysLen, fork_physical_length(f));
        if (read32(fcb + kFcbMark) > f->eof)
            write32(fcb + kFcbMark, f->eof);
        fcb[kFcbName] = (char)n->name[0];
        memcpy(fcb + kFcbName + 1, n->name + 1, n->name[0]);
        write32(fcb + kFcbDirID, n->parent);
    }
}

/*
 * Open, OpenRF (TFSDIR1.a, PermssnChk): read permission (1) is always
 * granted; a locked file is read-only for ioPermssn 0 and refused (permErr)
 * otherwise; a second writer on the same fork gets opWrErr and the first
 * writer's refnum (ioPermssn 0: read-only). Shared writing (fsRdWrShPerm) is
 * granted only when there is no other writer. The free FCB comes from the
 * File Manager in D1 (FileOpen).
 */
short ram_open(char *pb, int rsrc, char *free_fcb)
{
    unsigned char perm = (unsigned char)pb[27];
    int write = perm != fsRdPerm;
    RamNode *n;
    short err;

    if (free_fcb == NULL)
        return tmfoErr;
    if ((err = ram_resolve(pb, is_hfs_call(pb), &n)) != noErr)
        return err;
    if (n->dir)
        return fnfErr;
    if (write && n->fixed) {
        if (perm != fsCurPerm) {
            write16(pb + 24, 0);
            return permErr;
        }
        write = 0;
    }
    if (write) {
        int16_t other = writer_refnum(n->id, rsrc);

        if (other != 0) {
            if (perm != fsCurPerm) {
                write16(pb + 24, other);
                return opWrErr;
            }
            write = 0;
        }
    }
    memset(free_fcb, 0, (size_t)fcb_entry_size());
    write32(free_fcb + kFcbFileNum, n->id);
    free_fcb[kFcbFlags] = (char)((rsrc ? kFcbResource : 0) | (write ? kFcbWrite : 0));
    write32(free_fcb + kFcbVCB, (int32_t)&gRamVCB);
    write32(free_fcb + kFcbClumpSize, kAllocBlockSize);
    memcpy(free_fcb + kFcbFileType, n->finder, 4);
    write16(pb + 24, (int16_t)(free_fcb - fcb_table()));    /* ioRefNum */
    ram_sync_fcbs(n, rsrc);                                 /* EOF, PLen, name, folder */
    write32(free_fcb + kFcbMark, 0);
    gRamVCB.vcbAtrb |= kVolumeBusyBit;
    return noErr;
}

short ram_close(char *fcb)
{
    memset(fcb, 0, (size_t)fcb_entry_size());
    if (!volume_has_open_files(&gRamVCB))
        gRamVCB.vcbAtrb &= ~kVolumeBusyBit;
    return noErr;
}

static RamNode *fcb_node(const char *fcb, RamFork **fork)
{
    RamNode *n = ram_node(read32(fcb + kFcbFileNum));

    if (n != NULL)
        *fork = &n->fork[(fcb[kFcbFlags] & kFcbResource) != 0];
    return n;
}

/* After a transfer: ioActCount, the FCB mark and ioPosOffset. */
static void report_transfer(char *pb, char *fcb, int32_t pos, int32_t n)
{
    write32(pb + 40, n);                                    /* ioActCount */
    write32(fcb + kFcbMark, pos + n);
    write32(pb + 46, pos + n);                              /* ioPosOffset */
}

/*
 * Read, as the ROM's FileRead and Seek do it for HFS before an external file
 * system sees the call: a negative ioReqCount is paramErr; a negative
 * position is posErr and becomes the mark; a position past the EOF moves the
 * mark to the EOF and gives eofErr; in newline mode the read stops after the
 * newline character, which ioActCount counts, and returns noErr.
 */
short ram_read(char *pb, char *fcb)
{
    int32_t pos = request_position(pb, fcb), req = read32(pb + 36), n, i, eof;
    int newline = request_newline(pb), past_eof;
    unsigned char *buf = (unsigned char *)read32(pb + 32);
    RamFork *fork = NULL;
    RamNode *node = fcb_node(fcb, &fork);

    write32(pb + 40, 0);
    if (req < 0)
        return paramErr;
    if (node == NULL)
        return posErr;
    if (pos < 0) {
        set_mark(pb, fcb, pos);
        return posErr;
    }
    eof = fork->eof;
    past_eof = pos > eof;
    if (past_eof)
        pos = eof;
    n = req < eof - pos ? req : eof - pos;
    if (fork->content == kContentInBlocks) {
        n = fork_newline_span(fork, pos, n, newline);
        fork_copy(fork, pos, buf, n, 0);
    } else {
        for (i = 0; i < n; i++)
            if ((buf[i] = computed_byte(fork->content, pos + i)) == newline)
                n = i + 1;
    }
    report_transfer(pb, fcb, pos, n);
    if (past_eof)
        return eofErr;
    if (n > 0 && buf[n - 1] == newline)
        return noErr;
    return n < req ? eofErr : noErr;
}

static void zero_fill(RamFork *fork, int32_t at, int32_t count)
{
    static const unsigned char zeros[kAllocBlockSize];

    while (count > 0) {
        int32_t chunk = count < kAllocBlockSize ? count : kAllocBlockSize;

        fork_copy(fork, at, (unsigned char *)zeros, chunk, 1);
        at += chunk;
        count -= chunk;
    }
}

/* Write (TFSRFN1.a, FileWrite): the FCB write permission, then allocation;
 * if space is short, writes what fits and returns dskFulErr. */
short ram_write(char *pb, char *fcb)
{
    int32_t pos = request_position(pb, fcb), req = read32(pb + 36), end, n;
    unsigned char *buf = (unsigned char *)read32(pb + 32);
    RamFork *fork = NULL;
    RamNode *node = fcb_node(fcb, &fork);
    short err = noErr;

    write32(pb + 40, 0);
    if (!(fcb[kFcbFlags] & kFcbWrite))
        return wrPermErr;
    if (ram_check_writable() != noErr)
        return ram_check_writable();
    if (pos < 0 || node == NULL || req < 0)
        return posErr;
    /* Past the EOF, HFS writes at the requested position (FileWrite: "extend
     * added to cur pos"); the gap is zero-filled. The Resource Manager relies
     * on it to write a file's map. */
    end = pos + req;
    /* A write only grows the fork: after an Allocate it may hold more blocks
     * than its EOF needs (shrinking would lose a resource map written further
     * on). */
    if (physical_size(end) / kAllocBlockSize > fork->blocks &&
        !fork_resize(fork, physical_size(end) / kAllocBlockSize)) {
        fork_resize(fork, fork->blocks + gFreeBlockCount);  /* all that is left */
        end = (int32_t)fork->blocks * kAllocBlockSize;
        if (end < pos)
            end = pos;
        err = dskFulErr;
    }
    if (pos > fork->eof && fork->eof < (int32_t)fork->blocks * kAllocBlockSize)
        zero_fill(fork, fork->eof, pos - fork->eof);       /* gap between EOF and position */
    n = end - pos;
    fork_copy(fork, pos, buf, n, 1);
    if (end > fork->eof)
        fork->eof = end;
    report_transfer(pb, fcb, pos, n);
    fcb[kFcbFlags] |= (char)kFcbDirty;
    ram_touch(node);
    ram_sync_fcbs(node, (fcb[kFcbFlags] & kFcbResource) != 0);
    write32(fcb + kFcbMark, pos + n);
    ram_recount();
    return err;
}

/* SetEOF (ioMisc): grows with zeros, or shrinks and frees blocks. */
short ram_set_eof(char *pb, char *fcb)
{
    int32_t eof = read32(pb + 28);
    RamFork *fork = NULL;
    RamNode *node = fcb_node(fcb, &fork);

    if (!(fcb[kFcbFlags] & kFcbWrite))
        return wrPermErr;
    if (ram_check_writable() != noErr)
        return ram_check_writable();
    if (node == NULL || eof < 0)
        return posErr;
    if (eof > (int32_t)fork->blocks * kAllocBlockSize &&
        !fork_resize(fork, physical_size(eof) / kAllocBlockSize))
        return dskFulErr;
    if (eof < fork->eof) {
        int32_t tail = physical_size(eof) - eof;

        fork_resize(fork, physical_size(eof) / kAllocBlockSize);
        if (tail > 0)                                       /* zeros past the new EOF */
            zero_fill(fork, eof, tail);
    }
    fork->eof = eof;
    fcb[kFcbFlags] |= (char)kFcbDirty;
    ram_touch(node);
    ram_sync_fcbs(node, (fcb[kFcbFlags] & kFcbResource) != 0);
    ram_recount();
    return noErr;
}

/* Allocate (ioReqCount): reserves space without changing the EOF. */
short ram_allocate(char *pb, char *fcb)
{
    int32_t req = read32(pb + 36), want;
    RamFork *fork = NULL;
    RamNode *node = fcb_node(fcb, &fork);
    short err = noErr;
    int16_t before;

    write32(pb + 40, 0);
    if (!(fcb[kFcbFlags] & kFcbWrite))
        return wrPermErr;
    if (ram_check_writable() != noErr)
        return ram_check_writable();
    if (node == NULL || req < 0)
        return paramErr;
    before = fork->blocks;
    want = physical_size((int32_t)fork->blocks * kAllocBlockSize + req) / kAllocBlockSize;
    if (!fork_resize(fork, want)) {
        fork_resize(fork, fork->blocks + gFreeBlockCount);
        err = dskFulErr;
    }
    write32(pb + 40, (int32_t)(fork->blocks - before) * kAllocBlockSize);  /* ioActCount */
    ram_sync_fcbs(node, (fcb[kFcbFlags] & kFcbResource) != 0);
    ram_recount();
    return err;
}
