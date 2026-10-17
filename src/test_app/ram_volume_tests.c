/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Entry of the RAM volume tests. First read-only probes of File Manager
 * calls that might go through ToExtFS, each announced before the call to be
 * matched with the trace log; then the RAM volume mounted at boot, and its
 * tests. They end with the uninstall of MambaTrace.
 */
#include <Files.h>

#include <string.h>

#include "desktop_file.h"
#include "driver_client.h"
#include "file_helpers.h"
#include "mac_lowmem.h"
#include "ram_tests.h"
#include "test_report.h"
#include "tests.h"

static void probe_file_manager_calls(void)
{
    unsigned char parms[32];
    HParamBlockRec hpb;
    ParamBlockRec pb;
    OSErr err;

    memset(&hpb, 0, sizeof(hpb));
    memset(parms, 0, sizeof(parms));
    hpb.ioParam.ioVRefNum = -1;
    hpb.ioParam.ioBuffer = (Ptr)parms;
    hpb.ioParam.ioReqCount = sizeof(parms);
    line("probe GetVolParms volume=-1");
    err = PBHGetVolParmsSync(&hpb);
    line("  err=%d version=%u attributes=%02X%02X%02X%02X", err,
         (unsigned)(parms[0] << 8 | parms[1]), parms[2], parms[3], parms[4], parms[5]);

    memset(&hpb, 0, sizeof(hpb));
    hpb.volumeParam.ioVRefNum = 12345;
    line("probe HGetVInfo volume=12345");
    line("  err=%d", PBHGetVInfoSync(&hpb));

    memset(&hpb, 0, sizeof(hpb));
    hpb.ioParam.ioNamePtr = (StringPtr)"\pMambaAbsent";
    hpb.ioParam.ioVRefNum = -1;
    hpb.ioParam.ioPermssn = fsRdPerm;
    line("probe HOpen missing file");
    err = PBHOpenSync(&hpb);
    line("  err=%d", err);
    if (err == noErr)
        FSClose(hpb.ioParam.ioRefNum);

    memset(&pb, 0, sizeof(pb));
    pb.volumeParam.ioVRefNum = 1;                           /* internal floppy drive, empty */
    line("probe MountVol drive=1");
    line("  err=%d", PBMountVol(&pb));
}

/* Drive added by MambaTrace (dQFSID 'MM', no driver), or NULL. */
static DrvQEl *mamba_drive(void)
{
    DrvQEl *drv = (DrvQEl *)((QHdr *)kDrvQHdr)->qHead;

    for (; drv != NULL && drv->dQFSID != kMambaFSID; drv = (DrvQEl *)drv->qLink)
        ;
    return drv;
}

/* GetCatInfo of the root (index -1) and of its entries by index. */
static void test_root_catalog(short vref)
{
    unsigned char name[64];
    CInfoPBRec cpb;
    OSErr err;

    memset(&cpb, 0, sizeof(cpb));
    cpb.dirInfo.ioNamePtr = name;
    cpb.dirInfo.ioVRefNum = vref;
    cpb.dirInfo.ioFDirIndex = -1;
    cpb.dirInfo.ioDrDirID = 2;
    err = PBGetCatInfoSync(&cpb);
    check(err == noErr && (cpb.dirInfo.ioFlAttrib & kAttribDirectory) &&
              cpb.dirInfo.ioDrNmFls == 3 && cpb.dirInfo.ioDrParID == 1,
          "root GetCatInfo index=-1", err);

    memset(&cpb, 0, sizeof(cpb));
    name[0] = 0;
    cpb.hFileInfo.ioNamePtr = name;
    cpb.hFileInfo.ioVRefNum = vref;
    cpb.hFileInfo.ioFDirIndex = 1;
    cpb.hFileInfo.ioDirID = 2;
    err = PBGetCatInfoSync(&cpb);
    check(err == noErr && name[0] == 7 && memcmp(name + 1, "Desktop", 7) == 0 &&
              (cpb.hFileInfo.ioFlFndrInfo.fdFlags & 0x4000) &&
              cpb.hFileInfo.ioFlRLgLen == kDesktopResourceSize,
          "invisible Desktop GetCatInfo index=1", err);

    memset(&cpb, 0, sizeof(cpb));
    name[0] = 0;
    cpb.hFileInfo.ioNamePtr = name;
    cpb.hFileInfo.ioVRefNum = vref;
    cpb.hFileInfo.ioFDirIndex = 3;
    cpb.hFileInfo.ioDirID = 2;
    err = PBGetCatInfoSync(&cpb);
    check(err == noErr && name[0] == strlen(kMambaWitnessName) &&
              memcmp(name + 1, kMambaWitnessName, name[0]) == 0 &&
              cpb.hFileInfo.ioFlLgLen == kMambaWitnessSize &&
              cpb.hFileInfo.ioFlFndrInfo.fdType == 'TEXT',
          "file GetCatInfo index=3", err);

    cpb.hFileInfo.ioFDirIndex = 4;
    cpb.hFileInfo.ioDirID = 2;
    err = PBGetCatInfoSync(&cpb);
    check(err == fnfErr, "end of folder GetCatInfo index=4", err);
}

/* The witness file is locked: refused for writing, read through the
 * read-only path, which must keep it busy until closed. */
static void test_witness_file(short vref, const MambaTraceLog *log)
{
    short refnum;
    OSErr err;

    err = open_data_fork(vref, kMambaWitnessName, fsRdWrPerm, &refnum);
    check(err == permErr, "opening a locked file for writing refused", err);
    err = open_data_fork(vref, kMambaWitnessName, fsRdPerm, &refnum);
    check(err == noErr && refnum > 0, "open for reading", err);
    if (err != noErr)
        return;
    test_ram_reads(vref, refnum);
    test_deferred_completion(refnum, log);
    err = write_at(refnum, fsAtMark, 0, "x", 1, NULL);
    check(err == wrPermErr, "write on a read-only path refused", err);
    err = unmount_volume(vref);
    check(err == fBsyErr, "unmount refused, file open", err);
    err = close_file(refnum);
    check(err == noErr, "close", err);
    test_ram_lifecycle(vref, log);
}

static void test_mounted_volume(void)
{
    VCB *vcb = external_vcb();
    const MambaTraceLog *log;
    char name[64];
    short vref;

    if (vcb == NULL) {
        line("external: no volume with non-zero vcbFSID");
        return;
    }
    vref = vcb->vcbVRefNum;
    log = mamba_trace_log();
    p2c(name, vcb->vcbVN, sizeof(name));
    line("external vref=%d fsid=%04X drive=%d name=%s", vref, (unsigned)vcb->vcbFSID,
         vcb->vcbDrvNum, name);
    test_root_catalog(vref);
    test_ram_tree(vref);
    test_ram_writes(vref);
    test_witness_file(vref, log);
    report_summary("RAM volume");
    if (log != NULL)
        trace_dump(log);
    else
        line("trace: log not found");
}

void test_ram_volume(void)
{
    HParamBlockRec hpb;
    ParamBlockRec pb;
    DrvQEl *drv;
    OSErr err;

    probe_file_manager_calls();
    if ((drv = mamba_drive()) == NULL) {
        line("probe MountVol Mamba: no drive with dQFSID 'MM'");
        return;
    }
    memset(&pb, 0, sizeof(pb));
    pb.volumeParam.ioVRefNum = drv->dQDrive;
    line("probe MountVol drive=%d (Mamba)", drv->dQDrive);
    err = PBMountVol(&pb);
    line("  err=%d%s", err, err == volOnLinErr ? " (already mounted at boot)" : "");
    /* As Standard File does (SniffDisk): HGetVInfo by drive number. */
    memset(&hpb, 0, sizeof(hpb));
    hpb.volumeParam.ioVRefNum = drv->dQDrive;
    line("probe HGetVInfo drive=%d err=%d atrb=%04X", drv->dQDrive, PBHGetVInfoSync(&hpb),
         (unsigned)hpb.volumeParam.ioVAtrb);
    if (err == noErr || err == volOnLinErr)
        test_mounted_volume();
}
