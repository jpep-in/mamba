/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Low-memory globals read (Inside Macintosh III, File Manager and Device
 * Manager summaries; IV-178 to IV-182): ToExtFS $3F2, VCBQHdr $356,
 * DrvQHdr $308, UTableBase $11C, UnitNtryCnt $1D2, SysZone $2A6,
 * ApplZone $2AA, FSFCBLen $3F6, MemTop $108, BufPtr $10C.
 */
#include <Devices.h>
#include <Files.h>
#include <Memory.h>
#include <OSUtils.h>

#include <string.h>

#include "environment_report.h"
#include "mac_lowmem.h"
#include "test_report.h"

enum {
    kBufPtr = 0x10C,
    kSysZone = 0x2A6,
    kApplZone = 0x2AA,
    kDRAMBased = 0x0040,        /* dCtlFlags: driver in RAM, dCtlDriver is a handle */
    kDrvrNameOffset = 18,       /* drvrName in the driver header */
    kEGetInfo = 252             /* Ethernet driver (IM V-199) */
};

void report_environment(void)
{
    SysEnvRec env;
    OSErr err = SysEnvirons(1, &env);
    THz appl = GetZone();
    long sys_free;

    line("sysenv err=%d machine=%d system=%04X processor=%d fpu=%d color=%d", err,
         env.machineType, (unsigned)env.systemVersion, env.processor, env.hasFPU,
         env.hasColorQD);
    SetZone(*(THz *)kSysZone);                              /* no SystemZone() glue */
    sys_free = (long)FreeMem();
    SetZone(appl);
    MaxApplZone();
    line("memory MemTop=%08lX BufPtr=%08lX sys_free=%ld appl_free=%ld",
         (long)read32((char *)kMemTop), (long)read32((char *)kBufPtr), sys_free,
         (long)FreeMem());
    line("zones sys=%08lX appl=%08lX", (long)read32((char *)kSysZone),
         (long)read32((char *)kApplZone));
    report_system_heap("at startup");
    line("ToExtFS=%08lX FSFCBLen=%d", (long)read32((char *)kToExtFS),
         read16((char *)kFSFCBLen));
}

void report_volumes(void)
{
    VCB *vcb = (VCB *)((QHdr *)kVCBQHdr)->qHead;
    char name[32];

    for (; vcb != NULL; vcb = (VCB *)vcb->qLink) {
        p2c(name, vcb->vcbVN, sizeof(name));
        line("volume ref=%d fsid=%d sig=%04X name=%s", vcb->vcbVRefNum, vcb->vcbFSID,
             (unsigned)vcb->vcbSigWord, name);
    }
}

void report_drives(void)
{
    DrvQEl *drv = (DrvQEl *)((QHdr *)kDrvQHdr)->qHead;

    for (; drv != NULL; drv = (DrvQEl *)drv->qLink)
        line("drive num=%d unit=%d fsid=%d", drv->dQDrive, drv->dQRefNum, drv->dQFSID);
}

void report_drivers(void)
{
    DCtlHandle *table = *(DCtlHandle **)kUTableBase;
    short count = read16((char *)kUnitNtryCnt);
    char name[64];
    short unit;

    line("unit table: %d entries", count);
    for (unit = 0; unit < count; unit++) {
        DCtlHandle h = table[unit];
        unsigned char *drvr;

        if (h == NULL || *h == NULL)
            continue;
        drvr = (unsigned char *)(*h)->dCtlDriver;
        if ((*h)->dCtlFlags & kDRAMBased)
            drvr = drvr != NULL ? *(unsigned char **)drvr : NULL;
        if (drvr == NULL)
            continue;
        p2c(name, drvr + kDrvrNameOffset, sizeof(name));
        line("driver unit=%d ref=%d name=%s", unit, -(unit + 1), name);
    }
}

/* Ethernet driver and its hardware address (EGetInfo). */
void report_ethernet(void)
{
    static const char *const names[] = { ".ENET", ".ENET0" };
    int k;

    for (k = 0; k < 2; k++) {
        unsigned char name[16], info[78];
        CntrlParam cp;
        Ptr ePointer = (Ptr)info;
        short ref = 0;
        OSErr err;

        c2p(name, names[k]);
        err = OpenDriver(name, &ref);
        line("network: OpenDriver %s err=%d ref=%d", names[k], err, ref);
        if (err != noErr)
            continue;
        memset(&cp, 0, sizeof(cp));
        memset(info, 0, sizeof(info));
        cp.ioCRefNum = ref;
        cp.csCode = kEGetInfo;
        memcpy(&cp.csParam[0], &ePointer, sizeof(ePointer));
        cp.csParam[2] = sizeof(info);                       /* eBuffSize */
        err = PBControlSync((ParmBlkPtr)&cp);
        line("network: EGetInfo err=%d address=%02X:%02X:%02X:%02X:%02X:%02X", err, info[0],
             info[1], info[2], info[3], info[4], info[5]);
    }
}
