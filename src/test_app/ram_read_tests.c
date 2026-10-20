/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include <Files.h>

#include <string.h>

#include "file_helpers.h"
#include "ram_tests.h"
#include "read_semantics.h"
#include "test_report.h"

/* Desktop resource fork: a resource file holding 'STR ' 0. */
static void test_desktop_resource_fork(short vref)
{
    unsigned char buf[16];
    short refnum;
    OSErr err = open_resource_fork(vref, "Desktop", fsRdPerm, &refnum);

    if (err != noErr) {
        check(0, "Desktop OpenRF", err);
        return;
    }
    err = read_at(refnum, fsFromStart, 0, buf, sizeof(buf), NULL);
    check(err == noErr && buf[2] == 1 && buf[7] == 16 && buf[15] == 50,
          "Desktop resource fork valid", err);
    close_file(refnum);
}

static unsigned long witness_cksum(void)
{
    unsigned long crc = 0;
    long i;

    for (i = 0; i < kMambaWitnessSize; i++) {
        unsigned char c = mamba_witness_byte(i);

        crc = cksum_update(crc, &c, 1);
    }
    return cksum_final(crc, kMambaWitnessSize);
}

static void test_read_to_end(short refnum)
{
    unsigned char buf[300];
    unsigned long crc = 0;
    long total = 0, actual;
    OSErr err;

    do {
        err = read_at(refnum, fsAtMark, 0, buf, sizeof(buf), &actual);
        crc = cksum_update(crc, buf, actual);
        total += actual;
    } while (err == noErr);
    crc = cksum_final(crc, (unsigned long)total);
    line("read %ld bytes cksum %lu expected %lu", total, crc, witness_cksum());
    check(err == eofErr && total == kMambaWitnessSize && crc == witness_cksum(),
          "complete read up to eofErr", err);
}

static void test_positioned_read(short refnum)
{
    unsigned char buf[10];
    ParamBlockRec pb;
    OSErr err;
    long i;

    memset(&pb, 0, sizeof(pb));
    pb.ioParam.ioRefNum = refnum;
    pb.ioParam.ioBuffer = (Ptr)buf;
    pb.ioParam.ioReqCount = sizeof(buf);
    pb.ioParam.ioPosMode = fsFromStart;
    pb.ioParam.ioPosOffset = 1234;
    err = PBReadSync(&pb);
    for (i = 0; i < 10 && buf[i] == mamba_witness_byte(1234 + i); i++)
        ;
    check(err == noErr && pb.ioParam.ioActCount == 10 && i == 10 &&
              pb.ioParam.ioPosOffset == 1244,
          "positioned read at 1234", err);
}

void test_ram_reads(short vref, short witness_refnum)
{
    long eof = 0;
    OSErr err;

    test_desktop_resource_fork(vref);
    err = get_eof(witness_refnum, &eof);
    check(err == noErr && eof == kMambaWitnessSize, "GetEOF", err);
    test_read_to_end(witness_refnum);
    test_positioned_read(witness_refnum);
    test_read_semantics("RAM witness", witness_refnum);
}
