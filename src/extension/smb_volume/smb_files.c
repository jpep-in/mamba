/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * SMB volume open files: Open, OpenRF, Read with read-ahead, Close.
 *
 * Read-ahead: a single buffer of kReadAheadSize bytes, taken from the
 * libsmb2 block when first used, shared by the open files and tied to the
 * last refnum read. A read shorter than the buffer fills it from its
 * position; a longer read goes straight into the caller's buffer. The
 * volume is read-only: the buffer is invalidated only when the file closes.
 *
 * The resource fork of a file with an AppleDouble companion is read in the
 * "._name" file, from the offset its header gives (smb_metadata.c).
 */
#include <fcntl.h>

#include <errno.h>
#include <stdlib.h>
#include <string.h>

#include "../desktop_file.h"
#include "smb_volume_internal.h"

enum { kMaxOpenFiles = 8, kReadAheadSize = 16384, kMaxReadSize = 32768 };

static struct {
    int16_t refnum;
    struct smb2fh *handle;
    uint32_t base;                     /* fork offset in the server file */
} gOpenFiles[kMaxOpenFiles];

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
 * Desktop's is in memory. */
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
    if (n->id != kSmbDesktopID && (!rsrc || size > 0)) {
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

/* Reads n bytes from pos, through the read-ahead buffer; returns the bytes
 * read. */
static int32_t read_through_cache(int slot, int16_t refnum, unsigned char *buf, int32_t pos,
                                  int32_t n, int32_t eof)
{
    int32_t done = 0;

    if (gReadAhead.buffer == NULL)
        gReadAhead.buffer = malloc(kReadAheadSize);         /* NULL: no read-ahead */
    while (done < n) {
        int32_t at = pos + done, left = n - done;
        int status;

        if (gReadAhead.refnum == refnum && at >= gReadAhead.start &&
            at < gReadAhead.start + gReadAhead.length) {
            int32_t k = gReadAhead.start + gReadAhead.length - at;

            if (k > left)
                k = left;
            memcpy(buf + done, gReadAhead.buffer + (at - gReadAhead.start), (size_t)k);
            done += k;
            gStats.cached += (uint32_t)k;
            continue;
        }
        if (gReadAhead.buffer == NULL || left >= kReadAheadSize) {
            status = read_from_server(slot, buf + done,
                                      left > kMaxReadSize ? kMaxReadSize : (uint32_t)left, at);
            if (status <= 0)
                break;
            done += status;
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

short smb_read(char *pb, char *fcb, int16_t refnum)
{
    int32_t pos = request_position(pb, fcb), eof = read32(fcb + kFcbEOF);
    int32_t req = read32(pb + 36), n, done;
    unsigned char *buf = (unsigned char *)read32(pb + 32);
    int slot = open_file_slot(refnum);

    write32(pb + 40, 0);
    if (pos < 0)
        return posErr;
    n = pos >= eof ? 0 : (req < eof - pos ? req : eof - pos);
    if (slot < 0) {                                         /* resource fork in memory */
        if (n > 0 && read32(fcb + kFcbFileNum) == kSmbDesktopID && (fcb[kFcbFlags] & kFcbResource))
            memcpy(buf, desktop_resource_fork() + pos, (size_t)n);
        done = n;
    } else {
        done = read_through_cache(slot, refnum, buf, pos, n, eof);
    }
    write32(pb + 40, done);                                 /* ioActCount */
    write32(fcb + kFcbMark, pos + done);
    write32(pb + 46, pos + done);                           /* ioPosOffset */
    if (done < n)
        return ioErr;
    return n < req ? eofErr : noErr;
}

short smb_close(char *fcb, int16_t refnum)
{
    int slot = open_file_slot(refnum);

    if (slot >= 0) {
        static SmbWait wait;

        memset(&wait, 0, sizeof(wait));
        if (!gConnectionLost &&
            smb2_close_async(gSmb, gOpenFiles[slot].handle, smb_wait_callback, &wait) == 0)
            smb_pump(&wait, 10 * 60L);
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
