/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * _Read and _SetFPos at the edges: negative count and position, position
 * past the EOF, newline mode. The same checks run on an HFS file of the boot
 * disk, where the File Manager does the work, and on Mamba's volumes, which
 * must do it themselves: for an external file system the ROM goes to
 * ToExtFS before Seek and before its newline loop.
 */
#include <Files.h>
#include <Memory.h>

#include <stdio.h>
#include <string.h>

#include "file_helpers.h"
#include "mamba_api.h"
#include "read_semantics.h"
#include "test_report.h"

enum {
    kSentinel = 0xEE,
    kNewlineMode = 0x80,           /* ioPosMode bit 7; the character in the high byte */
    kLongReadSize = 40000L
};

static const char *gScope;
static char gWhat[96];

static const char *what(const char *text)
{
    snprintf(gWhat, sizeof(gWhat), "%s: %s", gScope, text);
    return gWhat;
}

static OSErr read_block(short refnum, short mode, long offset, void *buf, long count,
                        ParamBlockRec *pb)
{
    memset(pb, 0, sizeof(*pb));
    pb->ioParam.ioRefNum = refnum;
    pb->ioParam.ioBuffer = (Ptr)buf;
    pb->ioParam.ioReqCount = count;
    pb->ioParam.ioPosMode = mode;
    pb->ioParam.ioPosOffset = offset;
    pb->ioParam.ioActCount = -1;
    return PBReadSync(pb);
}

static long mark_of(short refnum)
{
    long mark = -1;

    GetFPos(refnum, &mark);
    return mark;
}

static short newline_mode(short mode, unsigned char c)
{
    return (short)(((unsigned short)c << 8) | kNewlineMode | mode);
}

/* count bytes of buf match the witness from offset, and the next one is
 * the sentinel: nothing written past ioActCount. */
static int witness_at(const unsigned char *buf, long offset, long count)
{
    long i;

    for (i = 0; i < count; i++)
        if (buf[i] != mamba_witness_byte(offset + i))
            return 0;
    return buf[count] == kSentinel;
}

/* paramErr. HFS then writes into the mark and ioPosOffset a register that
 * Seek has not loaded yet: the mark is checked only on Mamba's volumes. */
static void test_negative_count(short refnum, int hfs)
{
    unsigned char buf[16];
    ParamBlockRec pb;
    OSErr err;

    SetFPos(refnum, fsFromStart, 40);
    err = read_block(refnum, fsAtMark, 0, buf, -1, &pb);
    line("%s: count -1: err %d, actual %ld, ioPosOffset %ld, mark %ld", gScope, err,
         pb.ioParam.ioActCount, pb.ioParam.ioPosOffset, mark_of(refnum));
    check(err == paramErr && pb.ioParam.ioActCount == 0 && (hfs || mark_of(refnum) == 40),
          what(hfs ? "Read count -1: paramErr" : "Read count -1: paramErr, mark kept"), err);
}

/* posErr. HFS under System 6 and 7 writes the negative position into the
 * mark and ioPosOffset, and Mamba's volumes do the same; the HFS of Mac OS
 * 8.1 keeps the previous mark instead (BN-06). On HFS either is accepted,
 * the same one for the three checks. */
static void test_negative_position(short refnum, int hfs)
{
    unsigned char buf[16];
    ParamBlockRec pb;
    long mark = 0;
    long expected = -10;
    OSErr err;

    SetFPos(refnum, fsFromStart, 40);
    err = read_block(refnum, fsFromStart, -10, buf, 10, &pb);
    line("%s: Read at -10: err %d, actual %ld, ioPosOffset %ld, mark %ld", gScope, err,
         pb.ioParam.ioActCount, pb.ioParam.ioPosOffset, mark_of(refnum));
    if (hfs && pb.ioParam.ioPosOffset == 40)
        expected = 40;
    check(err == posErr && pb.ioParam.ioActCount == 0 && pb.ioParam.ioPosOffset == expected &&
              mark_of(refnum) == expected,
          what(expected == 40 ? "Read at -10: posErr, mark kept (Mac OS 8)"
                              : "Read at -10: posErr, mark -10"),
          err);
    SetFPos(refnum, fsFromStart, 40);
    err = SetFPos(refnum, fsFromStart, -10);
    line("%s: SetFPos -10: err %d, mark %ld", gScope, err, mark_of(refnum));
    check(err == posErr && mark_of(refnum) == expected,
          what(expected == 40 ? "SetFPos -10: posErr, mark kept (Mac OS 8)"
                              : "SetFPos -10: posErr, mark -10"),
          err);
    err = GetFPos(refnum, &mark);
    check(err == noErr && mark == expected, what("GetFPos after a negative position: noErr"),
          err);
    SetFPos(refnum, fsFromStart, 0);
}

static void test_past_eof(short refnum, long eof)
{
    unsigned char buf[16];
    ParamBlockRec pb;
    OSErr err;

    SetFPos(refnum, fsFromStart, 40);
    err = read_block(refnum, fsFromStart, eof + 100, buf, 10, &pb);
    line("%s: Read at EOF+100: err %d, actual %ld, ioPosOffset %ld, mark %ld", gScope, err,
         pb.ioParam.ioActCount, pb.ioParam.ioPosOffset, mark_of(refnum));
    check(err == eofErr && pb.ioParam.ioActCount == 0 && pb.ioParam.ioPosOffset == eof &&
              mark_of(refnum) == eof,
          what("Read past the EOF: eofErr, mark at the EOF"), err);

    SetFPos(refnum, fsFromStart, 40);
    err = read_block(refnum, fsFromStart, eof + 1, buf, 0, &pb);
    check(err == eofErr && pb.ioParam.ioPosOffset == eof && mark_of(refnum) == eof,
          what("Read of 0 bytes past the EOF: eofErr"), err);

    err = read_block(refnum, fsFromStart, eof, buf, 0, &pb);
    check(err == noErr && pb.ioParam.ioActCount == 0, what("Read of 0 bytes at the EOF: noErr"),
          err);

    err = read_block(refnum, fsFromStart, eof, buf, 10, &pb);
    check(err == eofErr && pb.ioParam.ioActCount == 0 && pb.ioParam.ioPosOffset == eof,
          what("Read at the EOF: eofErr"), err);

    SetFPos(refnum, fsFromStart, 40);
    err = SetFPos(refnum, fsFromStart, eof + 100);
    check(err == eofErr && mark_of(refnum) == eof, what("SetFPos past the EOF: eofErr, mark at the EOF"),
          err);
}

static void test_newline(short refnum, long eof)
{
    static unsigned char buf[128];
    ParamBlockRec pb;
    unsigned char last = mamba_witness_byte(eof - 1);
    OSErr err;

    memset(buf, kSentinel, sizeof(buf));
    err = read_block(refnum, newline_mode(fsFromStart, '\n'), 0, buf, 100, &pb);
    line("%s: newline '\\n' from 0: err %d, actual %ld, ioPosOffset %ld", gScope, err,
         pb.ioParam.ioActCount, pb.ioParam.ioPosOffset);
    check(err == noErr && pb.ioParam.ioActCount == 30 && witness_at(buf, 0, 30) &&
              pb.ioParam.ioPosOffset == 30 && mark_of(refnum) == 30,
          what("newline '\\n': 30 bytes, newline included"), err);

    memset(buf, kSentinel, sizeof(buf));
    err = read_block(refnum, newline_mode(fsAtMark, ' '), 0, buf, 100, &pb);
    check(err == noErr && pb.ioParam.ioActCount == 6 && witness_at(buf, 30, 6) &&
              mark_of(refnum) == 36,
          what("newline ' ' at the mark: \"Mamba \""), err);

    memset(buf, kSentinel, sizeof(buf));
    err = read_block(refnum, newline_mode(fsFromStart, 'Z'), 0, buf, 10, &pb);
    check(err == noErr && pb.ioParam.ioActCount == 10 && witness_at(buf, 0, 10),
          what("newline absent: the count is read"), err);

    memset(buf, kSentinel, sizeof(buf));
    err = read_block(refnum, (short)(('\n' << 8) | fsFromStart), 0, buf, 40, &pb);
    check(err == noErr && pb.ioParam.ioActCount == 40 && witness_at(buf, 0, 40),
          what("newline character without bit 7: ignored"), err);

    memset(buf, kSentinel, sizeof(buf));
    err = read_block(refnum, newline_mode(fsFromStart, 'Z'), eof - 5, buf, 100, &pb);
    check(err == eofErr && pb.ioParam.ioActCount == 5 && witness_at(buf, eof - 5, 5) &&
              pb.ioParam.ioPosOffset == eof,
          what("newline absent up to the EOF: eofErr"), err);

    memset(buf, kSentinel, sizeof(buf));
    err = read_block(refnum, newline_mode(fsFromStart, last), eof - 1, buf, 100, &pb);
    check(err == noErr && pb.ioParam.ioActCount == 1 && witness_at(buf, eof - 1, 1),
          what("newline on the last byte: noErr"), err);
    SetFPos(refnum, fsFromStart, 0);
}

/* A newline read longer than the SMB read-ahead buffer (32 KB). */
static void test_long_newline(short refnum, long eof)
{
    unsigned char *buf;
    ParamBlockRec pb;
    OSErr err;

    if (eof < 1000 + kLongReadSize + 100)
        return;
    buf = (unsigned char *)NewPtr(kLongReadSize + 1);
    if (buf == NULL) {
        check(0, what("long newline read"), memFullErr);
        return;
    }
    buf[kLongReadSize] = kSentinel;
    err = read_block(refnum, newline_mode(fsFromStart, 'Z'), 1000, buf, kLongReadSize, &pb);
    check(err == noErr && pb.ioParam.ioActCount == kLongReadSize &&
              witness_at(buf, 1000, kLongReadSize),
          what("newline absent over 40000 bytes"), err);
    memset(buf, kSentinel, 200);
    err = read_block(refnum, newline_mode(fsFromStart, '\n'), 40000L, buf, 199, &pb);
    check(err == noErr && pb.ioParam.ioActCount == 20 && witness_at(buf, 40000L, 20),
          what("newline '\\n' from 40000: 20 bytes"), err);
    DisposePtr((Ptr)buf);
    SetFPos(refnum, fsFromStart, 0);
}

static void run_read_semantics(const char *scope, short refnum, int hfs)
{
    long eof = 0;

    gScope = scope;
    GetEOF(refnum, &eof);
    if (eof < 64) {
        check(0, what("file too short for the read checks"), eofErr);
        return;
    }
    test_negative_count(refnum, hfs);
    test_negative_position(refnum, hfs);
    test_past_eof(refnum, eof);
    test_newline(refnum, eof);
    test_long_newline(refnum, eof);
}

void test_read_semantics(const char *scope, short refnum)
{
    run_read_semantics(scope, refnum, 0);
}

OSErr write_witness_file(short vref, const char *path, long size, short *refnum)
{
    static unsigned char buf[512];
    long done = 0, i;
    OSErr err;

    delete_path(vref, path);
    err = create_file(vref, path);
    if (err == noErr)
        err = open_data_fork(vref, path, fsRdWrPerm, refnum);
    while (err == noErr && done < size) {
        long count = size - done < (long)sizeof(buf) ? size - done : (long)sizeof(buf);

        for (i = 0; i < count; i++)
            buf[i] = mamba_witness_byte(done + i);
        err = write_at(*refnum, fsAtMark, 0, buf, count, NULL);
        done += count;
    }
    return err;
}

void test_hfs_read_semantics(void)
{
    static const char kPath[] = "Mamba read reference";
    short refnum = 0;
    OSErr err = write_witness_file(0, kPath, kMambaWitnessSize, &refnum);

    check(err == noErr, "HFS: reference file written on the boot disk", err);
    if (err == noErr)
        run_read_semantics("HFS", refnum, 1);
    if (refnum != 0)
        close_file(refnum);
    delete_path(0, kPath);
}
