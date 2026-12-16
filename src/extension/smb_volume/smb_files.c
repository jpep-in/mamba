/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * SMB volume open files: Open, OpenRF, Read with read-ahead, Close.
 *
 * Read-ahead: a single buffer of kReadAheadSize bytes, taken from the
 * libsmb2 block when first used, shared by the open files and tied to the
 * last refnum read. A read shorter than the buffer fills it from its
 * position; a longer read goes straight into the caller's buffer, in
 * several READs sent together, so that the latency of each one overlaps
 * the data of the others. The volume is read-only: the buffer is
 * invalidated only when the file closes.
 *
 * The resource fork of a file with an AppleDouble companion is read in the
 * "._name" file, from the offset its header gives (smb_metadata.c).
 *
 * Each open fork counts the bytes it gives and the ticks spent in its reads;
 * its Close records them as the last transfer (MambaTransfer), from which
 * smb info computes a throughput.
 */
#include <fcntl.h>

#include <errno.h>
#include <stdlib.h>
#include <string.h>

#include "../custom_icon.h"
#include "../desktop_file.h"
#include "smb_volume_internal.h"

/* Read sizes: under Snow, a 32 KB read-ahead reads a file in 4 KB FSReads
 * 30% faster than 16 KB; a larger one would not fit the production block.
 * A long read is split into READs of kMaxReadSize, at most kReadsInFlight
 * sent together (docs/en/notes/sm-11-read-throughput.md). */
enum {
    kMaxOpenFiles = 8,
    kReadAheadSize = 32768,
    kMaxReadSize = 61440,           /* one credit: at most 64 KB */
    kReadsInFlight = 4
};

static struct {
    int16_t refnum;
    struct smb2fh *handle;
    uint32_t base;                     /* fork offset in the server file */
    uint32_t opened;                   /* Ticks at Open */
    uint32_t bytes, read_ticks;        /* given to the caller, time in Read */
} gOpenFiles[kMaxOpenFiles];

static MambaTransfer gLastTransfer;

static struct {
    int16_t refnum;
    int32_t start, length;
    unsigned char *buffer;
} gReadAhead;

static int open_file_slot(int16_t refnum)
{
    int i;

    for (i = 0; i < kMaxOpenFiles; i++)
        if (gOpenFiles[i].refnum == refnum)
            return i;
    return -1;
}

static int open_on_server(SmbNode *n, int rsrc, struct smb2fh **handle)
{
    char path[256 + 16];
    static SmbWait wait;
    int status;

    if (rsrc && n->apple_double) {
        smb_companion_path(n, path, 256);
    } else {
        smb_server_path(n, path, 256);
        if (rsrc)
            strcat(path, ":AFP_Resource");
    }
    memset(&wait, 0, sizeof(wait));
    status = smb2_open_async(gSmb, path, O_RDONLY, smb_wait_callback, &wait);
    if (status == 0)
        status = smb_pump(&wait, kRequestTicks);
    gStats.requests++;
    *handle = (struct smb2fh *)wait.data;
    return status;
}

/* Open, OpenRF: read-only. The data fork is opened on the server, the
 * resource fork through its AFP_Resource stream when it is not empty; the
 * Desktop's and the "Icon\r" file's are in memory. */
short smb_open(char *pb, int rsrc, char *free_fcb)
{
    unsigned char perm = (unsigned char)pb[27];
    SmbNode *n;
    struct smb2fh *handle = NULL;
    int32_t size;
    short err;
    int slot = -1;

    if (free_fcb == NULL)
        return tmfoErr;
    if ((err = smb_resolve(pb, is_hfs_call(pb), &n)) != noErr)
        return err;
    if (n->dir)
        return fnfErr;
    if (perm != fsCurPerm && perm != fsRdPerm) {
        write16(pb + 24, 0);
        return permErr;
    }
    size = rsrc ? smb_resource_size(n) : (int32_t)n->size;
    if (!smb_synthesized(n) && (!rsrc || size > 0)) {
        int status;

        if (gConnectionLost)
            return ioErr;
        if ((slot = open_file_slot(0)) < 0)
            return tmfoErr;
        status = open_on_server(n, rsrc, &handle);
        if (status != 0)
            return status == -ENOENT ? fnfErr
                 : status == -EACCES || status == -EPERM ? kAccessDeniedErr : ioErr;
    }
    memset(free_fcb, 0, (size_t)fcb_entry_size());
    write32(free_fcb + kFcbFileNum, n->id);
    free_fcb[kFcbFlags] = (char)(rsrc ? kFcbResource : 0);
    write32(free_fcb + kFcbEOF, size);
    write32(free_fcb + kFcbPhysLen, (size + 511) & ~511L);
    write32(free_fcb + kFcbVCB, (int32_t)&gSmbVCB);
    write32(free_fcb + kFcbClumpSize, 512);
    smb_finder_type(n, free_fcb + kFcbFileType);
    write32(free_fcb + kFcbDirID, n->parent);
    free_fcb[kFcbName] = (char)n->name[0];
    memcpy(free_fcb + kFcbName + 1, n->name + 1, n->name[0]);
    write16(pb + 24, (int16_t)(free_fcb - fcb_table()));
    if (slot >= 0) {
        gOpenFiles[slot].refnum = (int16_t)(free_fcb - fcb_table());
        gOpenFiles[slot].handle = handle;
        gOpenFiles[slot].base = rsrc && n->apple_double ? n->resource_offset : 0;
        gOpenFiles[slot].opened = lowmem_ticks();
        gOpenFiles[slot].bytes = 0;
        gOpenFiles[slot].read_ticks = 0;
    }
    gSmbVCB.vcbAtrb |= kVolumeBusyBit;
    return noErr;
}

static int read_from_server(int slot, unsigned char *buffer, uint32_t count, int32_t pos)
{
    static SmbWait wait;
    int status;

    if (gConnectionLost)
        return -ENOTCONN;
    memset(&wait, 0, sizeof(wait));
    status = smb2_pread_async(gSmb, gOpenFiles[slot].handle, buffer, count,
                              (uint64_t)gOpenFiles[slot].base + (uint64_t)pos, smb_wait_callback,
                              &wait);
    if (status == 0)
        status = smb_pump(&wait, kRequestTicks);
    gStats.requests++;
    if (status > 0)
        gStats.bytes += (uint32_t)status;
    return status;
}

/* Reads up to kReadsInFlight * kMaxReadSize bytes from pos straight into
 * buf, the READs sent together, then waits for all of them: none is left
 * pending with the caller's buffer. Returns the bytes read contiguously
 * from pos, or a negative error when the first READ failed. */
static int read_in_flight(int slot, unsigned char *buf, int32_t n, int32_t pos)
{
    static SmbWait waits[kReadsInFlight];
    int32_t sizes[kReadsInFlight];
    int count = 0, i;
    int32_t done = 0, at = 0;

    int32_t total, share;

    if (gConnectionLost)
        return -ENOTCONN;
    /* Equal READs, in 4 KB units: 64 KB as two of 32 KB, not 60 + 4. */
    total = n < kReadsInFlight * (int32_t)kMaxReadSize ? n : kReadsInFlight * (int32_t)kMaxReadSize;
    share = (total + kMaxReadSize - 1) / kMaxReadSize;
    share = ((total + share - 1) / share + 4095) & ~4095L;
    while (count < kReadsInFlight && at < total) {
        sizes[count] = total - at > share ? share : total - at;
        memset(&waits[count], 0, sizeof(waits[count]));
        if (smb2_pread_async(gSmb, gOpenFiles[slot].handle, buf + at, (uint32_t)sizes[count],
                             (uint64_t)gOpenFiles[slot].base + (uint64_t)(pos + at),
                             smb_wait_callback, &waits[count]) != 0)
            break;
        at += sizes[count];
        count++;
    }
    for (i = 0; i < count; i++) {
        int got = smb_pump(&waits[i], kRequestTicks);

        gStats.requests++;
        if (got > 0)
            gStats.bytes += (uint32_t)got;
    }
    /* Contiguous bytes: stop at the first READ that came back short. */
    for (i = 0; i < count; i++) {
        if (waits[i].status != sizes[i]) {
            if (waits[i].status > 0)
                done += waits[i].status;
            break;
        }
        done += sizes[i];
    }
    if (done == 0 && count > 0 && waits[0].status < 0)
        return waits[0].status;
    return count == 0 ? -EIO : (int)done;
}

/* Reads n bytes from pos, through the read-ahead buffer; returns the bytes
 * read. In newline mode (newline >= 0) the bytes come from the read-ahead
 * buffer, so that none past the newline reaches the caller's buffer; only
 * without that buffer is a direct READ scanned after the fact. */
static int32_t read_through_cache(int slot, int16_t refnum, unsigned char *buf, int32_t pos,
                                  int32_t n, int32_t eof, int newline)
{
    int32_t done = 0;

    if (gReadAhead.buffer == NULL)
        gReadAhead.buffer = malloc(kReadAheadSize);         /* NULL: no read-ahead */
    while (done < n) {
        int32_t at = pos + done, left = n - done;
        int status;

        if (gReadAhead.refnum == refnum && at >= gReadAhead.start &&
            at < gReadAhead.start + gReadAhead.length) {
            unsigned char *from = gReadAhead.buffer + (at - gReadAhead.start);
            int32_t k = gReadAhead.start + gReadAhead.length - at;

            k = newline_span(from, k > left ? left : k, newline);
            memcpy(buf + done, from, (size_t)k);
            done += k;
            gStats.cached += (uint32_t)k;
            if (buf[done - 1] == newline)
                break;
            continue;
        }
        if (gReadAhead.buffer == NULL || (newline < 0 && left >= kReadAheadSize)) {
            status = read_in_flight(slot, buf + done, left, at);
            if (status <= 0)
                break;
            status = newline_span(buf + done, status, newline);
            done += status;
            if (buf[done - 1] == newline)
                break;
            continue;
        }
        gReadAhead.refnum = 0;
        status = read_from_server(slot, gReadAhead.buffer,
                                  eof - at < kReadAheadSize ? (uint32_t)(eof - at) : kReadAheadSize,
                                  at);
        if (status <= 0)
            break;
        gReadAhead.refnum = refnum;
        gReadAhead.start = at;
        gReadAhead.length = status;
    }
    return done;
}

/*
 * Read, as the ROM's FileRead and Seek do it for HFS before an external file
 * system sees the call: a negative ioReqCount is paramErr; a negative
 * position is posErr and becomes the mark; a position past the EOF moves the
 * mark to the EOF and gives eofErr; in newline mode the read stops after the
 * newline character, which ioActCount counts, and returns noErr.
 */
short smb_read(char *pb, char *fcb, int16_t refnum)
{
    int32_t pos = request_position(pb, fcb), eof = read32(fcb + kFcbEOF);
    int32_t req = read32(pb + 36), n, done;
    int newline = request_newline(pb), past_eof;
    unsigned char *buf = (unsigned char *)read32(pb + 32);
    int slot = open_file_slot(refnum);

    write32(pb + 40, 0);
    if (req < 0)
        return paramErr;
    if (pos < 0) {
        set_mark(pb, fcb, pos);
        return posErr;
    }
    past_eof = pos > eof;
    if (past_eof)
        pos = eof;
    n = req < eof - pos ? req : eof - pos;
    if (slot < 0) {                                         /* resource fork in memory */
        const unsigned char *fork = read32(fcb + kFcbFileNum) == kSmbIconID ? custom_icon_resource_fork()
                                                                             : desktop_resource_fork();

        if (n > 0 && (fcb[kFcbFlags] & kFcbResource)) {
            n = newline_span(fork + pos, n, newline);
            memcpy(buf, fork + pos, (size_t)n);
        }
        done = n;
    } else {
        uint32_t start = lowmem_ticks();

        done = read_through_cache(slot, refnum, buf, pos, n, eof, newline);
        gOpenFiles[slot].read_ticks += lowmem_ticks() - start;
        gOpenFiles[slot].bytes += (uint32_t)done;
    }
    write32(pb + 40, done);                                 /* ioActCount */
    set_mark(pb, fcb, pos + done);
    if (past_eof)
        return eofErr;
    if (done > 0 && buf[done - 1] == newline)
        return noErr;
    if (done < n)
        return ioErr;
    return n < req ? eofErr : noErr;
}

short smb_close(char *fcb, int16_t refnum)
{
    int slot = open_file_slot(refnum);

    if (slot >= 0) {
        static SmbWait wait;

        if (gOpenFiles[slot].bytes > 0) {
            int n = (unsigned char)fcb[kFcbName];

            if (n > 31)
                n = 31;
            gLastTransfer.name[0] = (unsigned char)n;
            memcpy(gLastTransfer.name + 1, fcb + kFcbName + 1, (size_t)n);
            gLastTransfer.bytes = gOpenFiles[slot].bytes;
            gLastTransfer.read_ticks = gOpenFiles[slot].read_ticks;
            gLastTransfer.resource_fork = (fcb[kFcbFlags] & kFcbResource) != 0;
        }
        memset(&wait, 0, sizeof(wait));
        if (!gConnectionLost &&
            smb2_close_async(gSmb, gOpenFiles[slot].handle, smb_wait_callback, &wait) == 0)
            smb_pump(&wait, 10 * 60L);
        if (gOpenFiles[slot].bytes > 0)                     /* Close included */
            gLastTransfer.ticks = lowmem_ticks() - gOpenFiles[slot].opened;
        gOpenFiles[slot].refnum = 0;
        gOpenFiles[slot].handle = NULL;
        gOpenFiles[slot].base = 0;
    }
    if (gReadAhead.refnum == refnum)
        gReadAhead.refnum = 0;
    memset(fcb, 0, (size_t)fcb_entry_size());
    if (!volume_has_open_files(&gSmbVCB))
        gSmbVCB.vcbAtrb &= ~kVolumeBusyBit;
    return noErr;
}

/* Unmount: the read-ahead buffer goes back to the block. */
void smb_files_forget(void)
{
    free(gReadAhead.buffer);
    memset(&gReadAhead, 0, sizeof(gReadAhead));
}

const MambaTransfer *smb_files_last_transfer(void)
{
    return &gLastTransfer;
}

void smb_files_reset_transfer(void)
{
    int i;

    memset(&gLastTransfer, 0, sizeof(gLastTransfer));
    for (i = 0; i < kMaxOpenFiles; i++) {               /* forks open now count afresh */
        gOpenFiles[i].opened = lowmem_ticks();
        gOpenFiles[i].bytes = 0;
        gOpenFiles[i].read_ticks = 0;
    }
}
