/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Async reads of the witness file: MambaTrace defers their CmdDone by about
 * 30 ticks, takes the parameter block off the FSQueue and releases FSBusy
 * meanwhile. On wake-up it puts the parameter block back at the head if the
 * File Manager is idle, or at the tail of the FSQueue (ioCmdAddr = its stub)
 * if it is busy. Both branches are checked deterministically.
 */
#include <Files.h>
#include <OSUtils.h>

#include <string.h>

#include "mac_lowmem.h"
#include "ram_tests.h"
#include "system_files.h"
#include "test_report.h"

static volatile int gCompletions;
static volatile short gCompletionResult;

/* I/O completion routine: called with A0 = parameter block, often at
 * interrupt level; only records the call. */
static void read_done(void)
{
    ParmBlkPtr pb;

    __asm__ volatile("move.l %%a0,%0" : "=g"(pb));
    gCompletionResult = pb->ioParam.ioResult;
    gCompletions++;
}

static void start_witness_read(ParamBlockRec *pb, short refnum, unsigned char *buf, long offset,
                               long count)
{
    memset(pb, 0, sizeof(*pb));
    memset(buf, 0, (size_t)count);
    pb->ioParam.ioRefNum = refnum;
    pb->ioParam.ioBuffer = (Ptr)buf;
    pb->ioParam.ioReqCount = count;
    pb->ioParam.ioPosMode = fsFromStart;
    pb->ioParam.ioPosOffset = offset;
    pb->ioParam.ioCompletion = (ProcPtr)read_done;
    gCompletions = 0;
}

static int matches_witness(const unsigned char *buf, long offset, long count)
{
    long i;

    for (i = 0; i < count && buf[i] == mamba_witness_byte(offset + i); i++)
        ;
    return i == count;
}

static long wait_for(const ParamBlockRec *pb, long start)
{
    while (pb->ioParam.ioResult > 0 && (long)TickCount() - start < 600)
        ;
    return (long)TickCount() - start;
}

static short queued(const MambaTraceLog *log) { return log != NULL ? log->queued : 0; }

/* While a read waits, a request on the startup volume goes through at once;
 * so do a synchronous call and a second async call on Mamba, served without
 * waiting (one deferred call at a time). */
static void test_calls_during_wait(short refnum, const ParamBlockRec *waiting, long start)
{
    HParamBlockRec vpb;
    CInfoPBRec cpb;
    ParamBlockRec second;
    unsigned char name[32], buf[16];
    long eof = 0, local_ticks;
    short during, second_result;
    OSErr local, local_catalog, eof_err, second_err;

    memset(&vpb, 0, sizeof(vpb));
    local = PBHGetVInfoSync(&vpb);
    memset(&cpb, 0, sizeof(cpb));
    c2p(name, "System Folder");
    cpb.dirInfo.ioNamePtr = name;
    cpb.dirInfo.ioVRefNum = vpb.volumeParam.ioVRefNum;
    cpb.dirInfo.ioDrDirID = 2;
    local_catalog = PBGetCatInfoSync(&cpb);
    local_ticks = (long)TickCount() - start;
    during = waiting->ioParam.ioResult;
    {
        ParamBlockRec epb;

        memset(&epb, 0, sizeof(epb));
        epb.ioParam.ioRefNum = refnum;
        eof_err = PBGetEOFSync(&epb);
        eof = (long)epb.ioParam.ioMisc;
    }
    memset(&second, 0, sizeof(second));
    second.ioParam.ioRefNum = refnum;
    second.ioParam.ioBuffer = (Ptr)buf;
    second.ioParam.ioReqCount = sizeof(buf);
    second.ioParam.ioPosMode = fsFromStart;
    second_err = PBReadAsync(&second);
    second_result = second.ioParam.ioResult;
    line("async: during the wait, local err=%d/%d in %ld ticks, Mamba=%d, GetEOF=%d (%ld), "
         "second async err=%d ioResult=%d",
         local, local_catalog, local_ticks, during, eof_err, eof, second_err, second_result);
    check(local == noErr && local_catalog == noErr && local_ticks < 25 && during == 1,
          "local request served during the wait", local ? local : local_catalog);
    check(eof_err == noErr && second_err == noErr && second_result == noErr &&
              waiting->ioParam.ioResult == 1 && buf[0] == mamba_witness_byte(0),
          "Mamba calls served during the wait", eof_err ? eof_err : second_err);
}

/* Keeps the File Manager busy until the deferred read ends: two async reads
 * of the System file always stay queued, so when one ends the other is
 * already waiting and FSBusy stays set. (Synchronous calls in a loop let the
 * wake-up fall between two calls: intermittent failure, October 2026.) */
static void keep_file_manager_busy(const ParamBlockRec *waiting, long start)
{
    static ParamBlockRec reads[2];
    static char buffers[2][16384];
    long calls = 0;
    short system_ref = 0;
    OSErr err = open_system_file("\pSystem", &system_ref);
    int k;

    for (k = 0; k < 2; k++)
        reads[k].ioParam.ioResult = 0;
    while (err == noErr && waiting->ioParam.ioResult > 0 && (long)TickCount() - start < 600) {
        for (k = 0; k < 2; k++) {
            if (reads[k].ioParam.ioResult > 0)
                continue;                                   /* still queued */
            if (reads[k].ioParam.ioResult < 0 && reads[k].ioParam.ioResult != eofErr) {
                err = reads[k].ioParam.ioResult;
                break;
            }
            memset(&reads[k], 0, sizeof(reads[k]));
            reads[k].ioParam.ioRefNum = system_ref;
            reads[k].ioParam.ioBuffer = buffers[k];
            reads[k].ioParam.ioReqCount = sizeof(buffers[k]);
            reads[k].ioParam.ioPosMode = fsFromStart;
            reads[k].ioParam.ioPosOffset = (long)(calls % 16) * sizeof(buffers[k]);
            PBReadAsync(&reads[k]);
            calls++;
        }
    }
    for (k = 0; k < 2; k++)                                 /* reads still in flight */
        while (reads[k].ioParam.ioResult > 0)
            ;
    if (system_ref != 0)
        FSClose(system_ref);
    line("async: %ld local reads queued during the wait, err=%d", calls, err);
    check(err == noErr && calls > 2, "local reads keep going during the wait", err);
}

static void test_deferred_read_under_load(short refnum, const MambaTraceLog *log)
{
    static ParamBlockRec pb;
    static unsigned char buf[100];
    short initial, queued_before = queued(log);
    long start, waited;
    OSErr err;

    start_witness_read(&pb, refnum, buf, 0, sizeof(buf));
    start = (long)TickCount();
    err = PBReadAsync(&pb);
    initial = pb.ioParam.ioResult;
    test_calls_during_wait(refnum, &pb, start);
    keep_file_manager_busy(&pb, start);
    waited = (long)TickCount() - start;
    line("async: call err=%d ioResult initial=%d final=%d wait=%ld ticks completion=%d (%d) "
         "bytes=%ld",
         err, initial, pb.ioParam.ioResult, waited, gCompletions, gCompletionResult,
         (long)pb.ioParam.ioActCount);
    check(err == noErr && initial == 1 && pb.ioParam.ioResult == noErr && waited >= 25 &&
              waited <= 40 && gCompletions == 1 && gCompletionResult == noErr &&
              pb.ioParam.ioActCount == 100 && matches_witness(buf, 0, 100),
          "async read with deferred completion", pb.ioParam.ioResult);
    /* Under real load the branch taken depends on timing: the System 6 SCSI
     * driver is synchronous and cached reads end during the call, so the
     * File Manager is idle between two calls. Information only. */
    line("async: under load, wake-up %s",
         log == NULL ? "?" : log->queued > queued_before ? "File Manager busy (FSQueue)"
                                                         : "File Manager idle (head)");
}

/* Waiting at rest: on wake-up the File Manager is idle and MambaTrace puts
 * the parameter block back at the head itself. */
static void test_deferred_read_idle(short refnum, const MambaTraceLog *log)
{
    static ParamBlockRec pb;
    static unsigned char buf[50];
    short deferred_before = log != NULL ? log->deferred : 0;
    short released_before = log != NULL ? log->released : 0;
    short queued_before = queued(log);
    long start, waited;
    OSErr err;

    start_witness_read(&pb, refnum, buf, 1000, sizeof(buf));
    start = (long)TickCount();
    err = PBReadAsync(&pb);
    waited = wait_for(&pb, start);
    line("async at rest: err=%d final=%d wait=%ld completion=%d, deferred +%d released +%d "
         "queued +%d",
         err, pb.ioParam.ioResult, waited, gCompletions,
         log ? log->deferred - deferred_before : -1, log ? log->released - released_before : -1,
         log ? log->queued - queued_before : -1);
    check(err == noErr && pb.ioParam.ioResult == noErr && waited >= 25 && waited <= 40 &&
              gCompletions == 1 && matches_witness(buf, 1000, 50) && log != NULL &&
              log->deferred == deferred_before + 1 && log->released == released_before + 1 &&
              log->queued == queued_before,
          "deferred completion, File Manager idle: PB back at the head", pb.ioParam.ioResult);
}

/* File Manager busy on wake-up, deterministically: MambaTest sets FSBusy
 * itself just before the wake-up (simulation). MambaTrace must then append
 * the parameter block to the FSQueue. MambaTest releases FSBusy and makes a
 * local call: the File Manager runs the FSQueue in order, and our parameter
 * block, the oldest, goes first. */
static void test_deferred_read_busy_file_manager(short refnum, const MambaTraceLog *log)
{
    static ParamBlockRec pb;
    static unsigned char buf[50];
    volatile int16_t *fs_busy = (volatile int16_t *)kFSBusy;
    HParamBlockRec vpb;
    short queued_before = queued(log), still_queued;
    long start;
    OSErr err, local;

    start_witness_read(&pb, refnum, buf, 1500, sizeof(buf));
    start = (long)TickCount();
    err = PBReadAsync(&pb);
    while ((long)TickCount() - start < 20)
        ;
    *fs_busy = 1;
    while ((long)TickCount() - start < 45)                  /* wake-up at 30 ticks */
        ;
    still_queued = pb.ioParam.ioResult;
    *fs_busy = 0;
    memset(&vpb, 0, sizeof(vpb));
    local = PBHGetVInfoSync(&vpb);                          /* runs the FSQueue */
    wait_for(&pb, start);
    line("async simulated FSBusy: err=%d queued at wake-up=%d, local call %d, final=%d "
         "completion=%d, queued +%d",
         err, still_queued, local, pb.ioParam.ioResult, gCompletions,
         log ? log->queued - queued_before : -1);
    check(err == noErr && still_queued == 1 && local == noErr && pb.ioParam.ioResult == noErr &&
              gCompletions == 1 && matches_witness(buf, 1500, 50) && log != NULL &&
              log->queued == queued_before + 1,
          "deferred completion, File Manager busy: PB at the tail of FSQueue",
          pb.ioParam.ioResult);
}

void test_deferred_completion(short witness_refnum, const MambaTraceLog *log)
{
    test_deferred_read_under_load(witness_refnum, log);
    test_deferred_read_idle(witness_refnum, log);
    test_deferred_read_busy_file_manager(witness_refnum, log);
}
