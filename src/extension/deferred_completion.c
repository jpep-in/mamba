/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Deferred CmdDone (see deferred_completion.h).
 */
#include <OSUtils.h>

#include "deferred_completion.h"
#include "mac_lowmem.h"
#include "trace_log.h"

/* Delay before an asynchronous call completes (ticks): a demonstration of
 * the mechanism, until the network client fills the buffer at wake-up. */
enum { kCompletionDelayTicks = 30 };

long mamba_cmddone;                    /* CmdDone address kept by the hook entry */
short mamba_deferred_result;           /* result posted when CmdDone runs */
long mamba_deferred_resume(void);
long mamba_deferred_take(void);

__asm__(
    /* VBL task, run when vblCount reaches 0: mamba_deferred_resume puts the
     * parameter block back at the head of the queue and returns the CmdDone
     * address, or 0 when the block went to the FSQueue tail. The ROM's
     * CmdDone ($402A26 on the Plus) releases FSBusy, removes the FSQHead
     * entry, posts ioResult, calls the completion routine, starts the next
     * request and returns with rts. */
    "    .text\n"
    "    .globl mamba_vbl\n"
    "mamba_vbl:\n"
    "    movem.l %d0-%d7/%a0-%a6,-(%sp)\n"
    "    jsr mamba_deferred_resume\n"
    "    tst.l %d0\n"
    "    beq.s 1f\n"
    "    move.l %d0,%a1\n"
    "    move.w mamba_deferred_result,%d0\n"
    "    ext.l %d0\n"
    "    jsr (%a1)\n"
    "1:  movem.l (%sp)+,%d0-%d7/%a0-%a6\n"
    "    rts\n"

    /* Command routine of a parameter block requeued at the FSQueue tail:
     * the File Manager dispatch calls it with jsr, A0 = FSQHead and FSBusy
     * set. It jumps to the kept CmdDone, which returns with rts to the
     * dispatch, like any File Manager routine. */
    "    .globl mamba_cmd_stub\n"
    "mamba_cmd_stub:\n"
    "    jsr mamba_deferred_take\n"
    "    move.l %d0,%a1\n"
    "    move.w mamba_deferred_result,%d0\n"
    "    ext.l %d0\n"
    "    jmp (%a1)\n");

extern void mamba_vbl(void);
extern void mamba_cmd_stub(void);

static VBLTask gVBL;
static int gPending;
static int gTakenOffQueue;             /* block off the FSQueue, FSBusy released */
static char *gDeferredPB;

static unsigned short interrupts_off(void)
{
    unsigned short sr;

    __asm__ volatile("move.w %%sr,%0\n\tori.w #0x0700,%%sr" : "=d"(sr) : : "memory");
    return sr;
}

static void interrupts_restore(unsigned short sr)
{
    __asm__ volatile("move.w %0,%%sr" : : "d"(sr) : "memory", "cc");
}

void deferred_completion_init(void)
{
    /* Prepared now, installed only during a wait: a task left with
     * vblCount 0 is not dormant, its counter would wrap to $FFFF. */
    gVBL.qType = 1;                                         /* vType */
    gVBL.vblAddr = (ProcPtr)mamba_vbl;
    gVBL.vblPhase = 0;
}

int deferred_completion_pending(void)
{
    return gPending;
}

/* Start of the wait: take the parameter block off the FSQueue head and
 * release FSBusy, so the File Manager serves other volumes. Only when it is
 * alone in the queue: otherwise nobody would start the requests behind it
 * before the next call, so the File Manager stays busy. */
static void release_file_manager(char *pb)
{
    unsigned short sr = interrupts_off();

    gDeferredPB = pb;
    gTakenOffQueue = *(char **)kFSQHead == pb && read32(pb) == 0;
    if (gTakenOffQueue) {
        *(volatile long *)kFSQHead = 0;
        *(volatile long *)kFSQTail = 0;
        *(volatile short *)kFSBusy = 0;
        gTraceLog.released++;
    }
    interrupts_restore(sr);
}

void deferred_completion_start(char *pb, short result)
{
    unsigned short sr;

    mamba_deferred_result = result;
    gTraceLog.deferred++;
    gPending = 1;
    release_file_manager(pb);
    /* Installed for this single wake-up: the Vertical Retrace Manager removes
     * a task that leaves vblCount at 0 (VerticalRetraceMgr.a, RunVBLs). The
     * Plus ROM recomputes the initial count from the phase (30 to 60 ticks
     * observed); fix <C204>, which keeps Count when Phase is 0, came later.
     * So the count is set again after VInstall. */
    gVBL.vblCount = kCompletionDelayTicks;
    sr = interrupts_off();
    VInstall(&gVBL);
    gVBL.vblCount = kCompletionDelayTicks;
    interrupts_restore(sr);
}

/* End of the wait (VBL task). If the block was taken off the queue:
 * - File Manager free: put it back at the head, set FSBusy and return the
 *   CmdDone address, to which mamba_vbl jumps;
 * - File Manager busy: append it to the FSQueue tail with ioCmdAddr =
 *   mamba_cmd_stub; the File Manager dispatches it in turn (FIFO), with no
 *   periodic wake-up. Return 0. */
long mamba_deferred_resume(void)
{
    long cmddone = mamba_cmddone;
    unsigned short sr;

    if (cmddone <= 0)
        return 0;
    if (gTakenOffQueue) {
        sr = interrupts_off();
        if (*(volatile short *)kFSBusy != 0) {
            char *tail = *(char **)kFSQTail;

            write32(gDeferredPB + 8, (int32_t)mamba_cmd_stub);  /* ioCmdAddr */
            write32(gDeferredPB, 0);                        /* qLink */
            if (tail != NULL)
                write32(tail, (int32_t)gDeferredPB);
            else
                *(volatile long *)kFSQHead = (long)gDeferredPB;
            *(volatile long *)kFSQTail = (long)gDeferredPB;
            interrupts_restore(sr);
            gTraceLog.queued++;
            return 0;
        }
        write32(gDeferredPB, *(volatile long *)kFSQHead);  /* qLink */
        if (*(volatile long *)kFSQHead == 0)
            *(volatile long *)kFSQTail = (long)gDeferredPB;
        *(volatile long *)kFSQHead = (long)gDeferredPB;
        *(volatile short *)kFSBusy = 1;
        interrupts_restore(sr);
    }
    mamba_cmddone = 0;
    gPending = 0;
    return cmddone;
}

/* Called by mamba_cmd_stub: returns the CmdDone address and ends the wait. */
long mamba_deferred_take(void)
{
    long cmddone = mamba_cmddone;

    mamba_cmddone = 0;
    gPending = 0;
    return cmddone;
}
