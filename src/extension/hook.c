/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * ToExtFS hook (see hook.h): assembly entry and request routing.
 */
#include "build_profile.h"
#include "deferred_completion.h"
#include "file_manager.h"
#include "hook.h"
#include "ram_volume/ram_volume.h"
#include "smb_volume/smb_volume.h"
#include "trace_log.h"

long mamba_old_hook;                   /* read by the entry below: global symbol */
static int gTransparent;

/*
 * Entry called by the File Manager. Stack on entry: return address. A jump
 * slot is reserved below the saved registers: to pass a request on, the old
 * hook is written there and an rts jumps to it with every original
 * register, the caller's return address still in place.
 * mamba_hook_dispatch returns 0 to pass on, 1 when answered, 2 to defer the
 * CmdDone of an asynchronous call (FileMgrHooks.a, figure 1).
 */
__asm__(
    "    .text\n"
    "    .globl mamba_hook\n"
    "    .long gTraceLog\n"                /* trace log, read by the host at ToExtFS - 4 */
    "mamba_hook:\n"
    "    subq.l #4,%sp\n"                  /* jump slot */
    "    movem.l %d0-%d7/%a0-%a6,-(%sp)\n" /* 60 bytes */
    "    subq.l #4,%sp\n"                  /* result */
    "    move.l %a3,-(%sp)\n"              /* WDCB, if any (GetVolInfo) */
    "    pea 4(%sp)\n"                     /* &result */
    "    move.l 76(%sp),-(%sp)\n"          /* caller's return address */
    "    move.l %d1,-(%sp)\n"              /* free FCB (Open) */
    "    move.l %a0,-(%sp)\n"              /* parameter block */
    "    move.l %d0,-(%sp)\n"              /* code received */
    "    jsr mamba_hook_dispatch\n"
    "    lea 24(%sp),%sp\n"
    "    move.l (%sp)+,%d1\n"              /* result; stack: registers, slot, return */
    "    cmp.l #2,%d0\n"
    "    beq.s 4f\n"
    "    tst.l %d0\n"
    "    beq.s 1f\n"
    "    move.l %d1,(%sp)\n"               /* saved D0 := result */
    "    bra.s 2f\n"
    "1:  move.l mamba_old_hook,%d1\n"
    "    ble.s 3f\n"
    "    move.l %d1,60(%sp)\n"             /* jump slot := old hook */
    "    movem.l (%sp)+,%d0-%d7/%a0-%a6\n"
    "    rts\n"                            /* jumps to the old hook */
    "3:  move.l #-58,(%sp)\n"              /* no other file system: extFSErr */
    "2:  movem.l (%sp)+,%d0-%d7/%a0-%a6\n"
    "    addq.l #4,%sp\n"                  /* jump slot, condition codes untouched */
    "    tst.w %d0\n"
    "    rts\n"
    /* Deferred CmdDone: pop the CmdDone address, keep it, and return to the
     * async context with rts. mamba_hook_dispatch has already taken the
     * parameter block off the queue and released FSBusy when it could. */
    "4:  clr.l (%sp)\n"                    /* saved D0 := 0, request accepted */
    "    movem.l (%sp)+,%d0-%d7/%a0-%a6\n"
    "    addq.l #4,%sp\n"                  /* jump slot */
    "    move.l (%sp)+,mamba_cmddone\n"    /* CmdDone address */
    "    rts\n");                          /* to the async context */

extern void mamba_hook(void);

int mamba_hook_dispatch(long d0, char *pb, long d1, long return_address, long *result,
                        char *wdcb)
{
    short answer;
    int defer = 0;

    if (gTransparent) {
        trace_request(d0, pb, return_address, 1);
        return 0;
    }
    if (smb_volume_handles(d0, pb, d1, wdcb, &answer) ||
        (kRamVolumeEnabled && ram_volume_handles(d0, pb, d1, wdcb, &answer, &defer))) {
        trace_request(d0, pb, return_address, answer);
        *result = answer;
        if (defer) {
            deferred_completion_start(pb, answer);
            return 2;
        }
        return 1;
    }
    trace_request(d0, pb, return_address, 1);              /* 1: passed on */
    return 0;
}

void hook_install(void)
{
    mamba_old_hook = *(volatile long *)kToExtFS;
    gTraceLog.old_hook = mamba_old_hook;
    *(volatile long *)kToExtFS = (long)mamba_hook;
}

void hook_become_transparent(void)
{
    gTransparent = 1;
}

int hook_remove_if_first(void)
{
    if (*(volatile long *)kToExtFS != (long)mamba_hook)
        return 0;
    *(volatile long *)kToExtFS = mamba_old_hook;
    return 1;
}
