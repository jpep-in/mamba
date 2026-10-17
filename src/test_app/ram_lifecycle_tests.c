/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * End of life of the RAM volume and coexistence with other file systems:
 * refused uninstall, Eject, unmount, foreign requests passed on, uninstall
 * under a chained hook, then at the head of the chain.
 */
#include <Files.h>
#include <OSUtils.h>

#include <string.h>

#include "driver_client.h"
#include "file_helpers.h"
#include "mac_lowmem.h"
#include "ram_tests.h"
#include "test_report.h"

/* Test hook chained above MambaTrace: jumps to the old hook, kept in the
 * long before it, without touching the stack or the registers. */
__asm__(
    "    .text\n"
    "    .align 2\n"
    "    .globl test_hook_old\n"
    "test_hook_old:\n"
    "    .long 0\n"
    "    .globl test_hook\n"
    "test_hook:\n"
    "    move.l test_hook_old(%pc),-(%sp)\n"
    "    rts\n");
extern void test_hook(void);
extern long test_hook_old;

/* Foreign drive: dQFSID neither zero nor 'MM', no driver. */
static struct {
    char flags[4];
    DrvQEl q;
} gForeignDrive;

/* MountVol on the foreign drive: FindDrive returns extFSErr and the request
 * walks the ToExtFS chain, claimed by nobody. */
static OSErr mount_foreign_drive(void)
{
    ParamBlockRec pb;
    OSErr err;

    gForeignDrive.q.qType = 3;
    gForeignDrive.q.dQDrive = 30;
    gForeignDrive.q.dQFSID = 0x5858;                        /* 'XX' */
    Enqueue((QElemPtr)&gForeignDrive.q, (QHdrPtr)kDrvQHdr);
    memset(&pb, 0, sizeof(pb));
    pb.volumeParam.ioVRefNum = gForeignDrive.q.dQDrive;
    err = PBMountVol(&pb);
    Dequeue((QElemPtr)&gForeignDrive.q, (QHdrPtr)kDrvQHdr);
    return err;
}

static long to_ext_fs(void) { return read32((char *)kToExtFS); }
static void set_to_ext_fs(long hook) { write32((char *)kToExtFS, hook); }

/* Eject, which the Finder calls before UnmountVol when the volume is
 * dragged to the Trash: accepted, the volume stays mounted. Then unmount. */
static void test_eject_and_unmount(short vref)
{
    HParamBlockRec hpb;
    short unhooked;
    OSErr err;

    err = mamba_uninstall(&unhooked);
    check(err == fBsyErr && mamba_drive_present(), "uninstall refused, volume mounted", err);
    memset(&hpb, 0, sizeof(hpb));
    hpb.ioParam.ioVRefNum = vref;
    err = PBEject((ParmBlkPtr)&hpb);
    check(err == noErr && external_vcb() != NULL, "eject accepted, volume still mounted", err);
    err = unmount_volume(vref);
    check(err == noErr && external_vcb() == NULL, "unmount", err);
}

static void test_foreign_request(const MambaTraceLog *log)
{
    short before = trace_logged_calls(log);
    OSErr err = mount_foreign_drive();

    line("foreign: MountVol err=%d, answer logged=%d", err,
         trace_logged_calls(log) > before ? trace_last_answer(log) : 0);
    check(err == extFSErr && trace_logged_calls(log) == before + 1 &&
              trace_last_answer(log) == 1,
          "foreign request passed on", err);
}

/* Under a chained hook, uninstall cannot unhook: MambaTrace stays
 * transparent and passes every request on. */
static void test_uninstall_under_chained_hook(const MambaTraceLog *log)
{
    long mamba_entry = to_ext_fs(), after;
    short unhooked, before = log != NULL ? trace_logged_calls(log) : 0;
    ParamBlockRec mpb;
    OSErr err, mount_err, foreign;

    test_hook_old = mamba_entry;
    set_to_ext_fs((long)test_hook);
    err = mamba_uninstall(&unhooked);
    memset(&mpb, 0, sizeof(mpb));
    mpb.volumeParam.ioVRefNum = 9;
    mount_err = PBMountVol(&mpb);
    foreign = mount_foreign_drive();
    after = to_ext_fs();
    line("uninstall under hook: err=%d unhook=%d ToExtFS=%08lX drive=%d MountVol(9)=%d "
         "foreign=%d",
         err, unhooked, after, mamba_drive_present(), mount_err, foreign);
    check(err == noErr && unhooked == 0 && after == (long)test_hook && !mamba_drive_present() &&
              mount_err == nsDrvErr && foreign == extFSErr &&
              (log == NULL || trace_logged_calls(log) == before + 1),
          "uninstall under a chained hook, requests passed on", err);
    set_to_ext_fs(mamba_entry);                             /* the test hook leaves */
}

static void test_uninstall_at_head(const MambaTraceLog *log)
{
    short unhooked, before;
    long after;
    OSErr err, foreign;

    err = mamba_uninstall(&unhooked);
    after = to_ext_fs();
    before = log != NULL ? trace_logged_calls(log) : 0;
    foreign = mount_foreign_drive();
    line("uninstall at head: err=%d unhook=%d ToExtFS=%08lX foreign=%d", err, unhooked, after,
         foreign);
    check(err == noErr && unhooked == 1 && log != NULL && after == log->old_hook &&
              foreign == extFSErr && trace_logged_calls(log) == before,
          "uninstall at the head of the chain", err);
}

void test_ram_lifecycle(short vref, const MambaTraceLog *log)
{
    test_eject_and_unmount(vref);
    if (log != NULL)
        test_foreign_request(log);
    test_uninstall_under_chained_hook(log);
    test_uninstall_at_head(log);
}
