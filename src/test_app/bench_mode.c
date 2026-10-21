/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Bench mode ("Mamba Bench" in the System Folder): mounts the SMB share of
 * "Mamba Host", then times the same File Manager calls on every mounted
 * volume holding the comparison files of experiments/netatalk (the SMB
 * volume and an AppleShare volume mounted beforehand from the Chooser):
 * the listing of Dossier-200 and full reads of Banc-1Mo and Banc-8Mo. A
 * last read of Banc-1Mo by asynchronous PBRead counts the turns of a busy
 * loop while each read is in progress: the processor left to the
 * application during the transfer, against the same loop run idle.
 * docs/en/notes/bn-04-appleshare-comparison.md.
 */
#include <Files.h>
#include <Memory.h>

#include <string.h>

#include "driver_client.h"
#include "file_helpers.h"
#include "system_files.h"
#include "test_report.h"
#include "tests.h"

enum { kLargeRead = 65536L, kSmallRead = 4096L, kMaxVolumes = 32, kCalibrationTicks = 120 };

/* Ticks, the low-memory global (IM I-260), read without a trap so that
 * the idle loop and the loop around a read cost the same per turn. */
#define kTicks (*(volatile long *)0x16A)

#define kBenchShare "banc"
#define kSmallFile "Banc-1Mo"
#define kLargeFile "Banc-8Mo"
#define kFolder "Dossier-200"
/* cksum of the files written by experiments/netatalk/entrypoint.sh. */
#define kSmallCksum 2100622641UL
#define kLargeCksum 1130008226UL

/* Bytes per second from bytes and ticks, in whole KB/s. */
static long kb_per_second(long bytes, long ticks)
{
    if (ticks <= 0)
        return 0;
    return (long)(((unsigned long)bytes / 1024UL) * 60UL / (unsigned long)ticks);
}

static void time_listing(short vref, const char *volume)
{
    CInfoPBRec cpb;
    Str255 name;
    long dir, ticks;
    short index = 0;
    OSErr err = catalog_info(vref, 0, kFolder, &cpb);

    if (err != noErr) {
        line("bench %s: %s missing, err %d", volume, kFolder, err);
        return;
    }
    dir = cpb.dirInfo.ioDrDirID;
    ticks = (long)TickCount();
    for (;;) {
        memset(&cpb, 0, sizeof(cpb));
        cpb.hFileInfo.ioNamePtr = name;
        cpb.hFileInfo.ioVRefNum = vref;
        cpb.hFileInfo.ioFDirIndex = (short)(index + 1);
        cpb.hFileInfo.ioDirID = dir;
        err = PBGetCatInfoSync(&cpb);
        if (err != noErr)
            break;
        index++;
    }
    ticks = (long)TickCount() - ticks;
    line("bench %s: listing of %s, %d entries in %ld ticks, end %d", volume, kFolder, index,
         ticks, err);
    check(index == 200 && err == fnfErr, "bench: folder listing complete", err);
}

static void time_read(short vref, const char *volume, const char *file, Ptr buf, long chunk,
                      unsigned long expected)
{
    unsigned long crc = 0;
    long total = 0, count, ticks;
    short refnum = 0;
    OSErr err = open_data_fork(vref, file, fsRdPerm, &refnum);

    ticks = (long)TickCount();
    while (err == noErr) {
        count = chunk;
        err = FSRead(refnum, &count, buf);
        crc = cksum_update(crc, (unsigned char *)buf, count);
        total += count;
    }
    ticks = (long)TickCount() - ticks;
    crc = cksum_final(crc, (unsigned long)total);
    if (refnum != 0)
        FSClose(refnum);
    line("bench %s: read %s by %ld bytes, %ld bytes in %ld ticks, %ld KB/s, cksum %lu, end %d",
         volume, file, chunk, total, ticks, kb_per_second(total, ticks), crc, err);
    check(err == eofErr && crc == expected, "bench: full read (cksum)", err);
}

/* Turns of the busy loop per tick with nothing in progress. */
static long idle_turns_per_tick(void)
{
    long turns = 0, end;

    end = kTicks + 1;
    while (kTicks < end)                                    /* start on a tick edge */
        ;
    end += kCalibrationTicks;
    while (kTicks < end)
        turns++;
    return turns / kCalibrationTicks;
}

static void time_async_read(short vref, const char *volume, const char *file, Ptr buf,
                            unsigned long expected, long idle_rate)
{
    ParamBlockRec pb;
    unsigned long crc = 0;
    long total = 0, turns = 0, ticks, percent;
    short refnum = 0;
    OSErr err = open_data_fork(vref, file, fsRdPerm, &refnum);

    ticks = kTicks;
    while (err == noErr) {
        memset(&pb, 0, sizeof(pb));
        pb.ioParam.ioRefNum = refnum;
        pb.ioParam.ioBuffer = buf;
        pb.ioParam.ioReqCount = kLargeRead;
        pb.ioParam.ioPosMode = fsAtMark;
        PBReadAsync(&pb);
        while (*(volatile short *)&pb.ioParam.ioResult > 0)
            turns++;
        err = pb.ioParam.ioResult;
        crc = cksum_update(crc, (unsigned char *)buf, pb.ioParam.ioActCount);
        total += pb.ioParam.ioActCount;
    }
    ticks = kTicks - ticks;
    crc = cksum_final(crc, (unsigned long)total);
    if (refnum != 0)
        FSClose(refnum);
    /* Rounded to the nearest percent; turns * 100 stays far below 2^31. */
    percent = (ticks > 0 && idle_rate > 0)
                  ? (turns * 100 + ticks * idle_rate / 2) / (ticks * idle_rate) : 0;
    line("bench %s: async read %s by %ld bytes, %ld bytes in %ld ticks, %ld KB/s, "
         "%ld loop turns, %ld%% of the processor left to the application, end %d",
         volume, file, kLargeRead, total, ticks, kb_per_second(total, ticks), turns, percent,
         err);
    check(err == eofErr && crc == expected, "bench: full asynchronous read (cksum)", err);
}

void run_bench_mode(void)
{
    uint32_t host;
    uint16_t echo_port, smb_port;
    short vrefs[kMaxVolumes];
    char names[kMaxVolumes][32];
    int found = 0, i;
    long idle_rate;
    Ptr buf;

    if (read_bench_host(&host, &echo_port, &smb_port) && smb_port != 0)
        check(mamba_connect_share(host, smb_port, kBenchShare, "bench") == noErr,
              "bench: SMB share mounted", noErr);
    else
        line("bench: no SMB server in \"Mamba Host\"");

    /* Volumes holding the comparison files, listed before any read. */
    for (i = 1; found < kMaxVolumes; i++) {
        HParamBlockRec pb;
        Str255 name;
        HParamBlockRec info;

        memset(&pb, 0, sizeof(pb));
        pb.volumeParam.ioNamePtr = name;
        pb.volumeParam.ioVolIndex = (short)i;
        if (PBHGetVInfoSync(&pb) != noErr)
            break;
        if (file_info(pb.volumeParam.ioVRefNum, kSmallFile, &info) != noErr)
            continue;
        vrefs[found] = pb.volumeParam.ioVRefNum;
        p2c(names[found], name, sizeof(names[found]));
        line("bench: volume \"%s\" (vRefNum %d, FSID %d)", names[found], vrefs[found],
             pb.volumeParam.ioVFSID);
        found++;
    }
    check(found > 0, "bench: volume with the comparison files", found > 0 ? noErr : nsvErr);

    buf = NewPtr(kLargeRead);
    if (buf == NULL) {
        check(0, "bench: read buffer", memFullErr);
        return;
    }
    idle_rate = idle_turns_per_tick();
    line("bench: idle loop, %ld turns per tick", idle_rate);
    for (i = 0; i < found; i++) {
        time_listing(vrefs[i], names[i]);
        time_read(vrefs[i], names[i], kSmallFile, buf, kSmallRead, kSmallCksum);
        time_read(vrefs[i], names[i], kSmallFile, buf, kLargeRead, kSmallCksum);
        time_read(vrefs[i], names[i], kLargeFile, buf, kLargeRead, kLargeCksum);
        time_async_read(vrefs[i], names[i], kSmallFile, buf, kSmallCksum, idle_rate);
    }
    DisposePtr(buf);
}
