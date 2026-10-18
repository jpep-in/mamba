/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * RAM volume: drive, VCB, mount and unmount, and request routing (see
 * ram_volume.h).
 */
#include <Files.h>

#include <string.h>

#include "../deferred_completion.h"
#include "../trace_log.h"
#include "ram_volume.h"
#include "ram_volume_internal.h"

VCB gRamVCB;
static int gMounted;

/* Drive queue element, preceded by its 4 status bytes (IM II-128). */
static struct {
    char flags[4];
    DrvQEl q;
} gDrive;

int ram_volume_init(void)
{
    if (!ram_forks_init())
        return 0;
    ram_catalog_seed();
    gTraceLog.alloc_blocks = (int32_t)ram_alloc_blocks_area();
    gTraceLog.nodes = (int32_t)gRamNodes;
    gTraceLog.next = (int32_t)gNextBlock;
    return 1;
}

void ram_volume_add_drive(short drive, short driver_refnum)
{
    gDrive.q.qType = 3;                                     /* drvQType */
    gDrive.q.dQDrive = drive;
    gDrive.q.dQRefNum = driver_refnum;
    gDrive.q.dQFSID = kMambaFSID;
    gTraceLog.drive = drive;
    Enqueue((QElemPtr)&gDrive.q, (QHdrPtr)kDrvQHdr);
}

void ram_volume_remove_drive(void)
{
    Dequeue((QElemPtr)&gDrive.q, (QHdrPtr)kDrvQHdr);
}

short ram_volume_mount_at_boot(void)
{
    ParamBlockRec pb;

    memset(&pb, 0, sizeof(pb));
    pb.volumeParam.ioVRefNum = gDrive.q.dQDrive;
    return PBMountVol(&pb);
}

int ram_volume_mounted(void)
{
    return gMounted;
}

/* Writable volume (TFSVOL.a, CVFlgs): software lock, vLckdErr; hardware
 * lock, wPrErr. */
short ram_check_writable(void)
{
    if (gRamVCB.vcbAtrb & 0x8000)
        return vLckdErr;
    if (gRamVCB.vcbAtrb & 0x0080)
        return wPrErr;
    return noErr;
}

/* VCB counts: root files and folders, totals, blocks. */
void ram_recount(void)
{
    int32_t used = 0, files = 0, dirs = 0;
    int i;

    for (i = 0; i < kMaxRamNodes; i++) {
        RamNode *n = &gRamNodes[i];

        if (n->id == 0 || n->id == kRootDirID)
            continue;
        if (n->dir)
            dirs++;
        else
            files++;
        if (n->fork[0].content != kContentInBlocks)
            used += physical_size(n->fork[0].eof) / kAllocBlockSize;
    }
    gRamVCB.vcbNmAlBlks = (uint16_t)(used + kAllocBlockCount);
    gRamVCB.vcbFreeBks = (uint16_t)gFreeBlockCount;
    gRamVCB.vcbNmFls = (uint16_t)ram_child_count(kRootDirID, 1);
    gRamVCB.vcbNmRtDirs = (uint16_t)(ram_child_count(kRootDirID, 0) - ram_child_count(kRootDirID, 1));
    gRamVCB.vcbFilCnt = files;
    gRamVCB.vcbDirCnt = dirs;
    gRamVCB.vcbNxtCNID = gNextCNID;
}

void ram_touch(RamNode *n)
{
    n->mddate = ram_now();
    gRamVCB.vcbLsMod = n->mddate;
}

static void mount(void)
{
    const unsigned char *name = ram_node(kRootDirID)->name; /* renamable */

    memset(&gRamVCB, 0, sizeof(gRamVCB));
    gRamVCB.qType = 5;                                      /* fsQType */
    /* HFS signature: otherwise the System 6 Finder treats the volume as flat
     * (MFS) and enumerates it with GetFileInfo only, without folders. */
    gRamVCB.vcbSigWord = 0x4244;
    gRamVCB.vcbAtrb = 0;                                    /* unlocked: writes go to RAM */
    /* Size, free space and dates read by the Finder (Get Info): 512-byte
     * blocks; ram_recount keeps them current after each change. */
    gRamVCB.vcbCrDate = kMambaWitnessDate;
    gRamVCB.vcbLsMod = kMambaWitnessDate;
    gRamVCB.vcbVolBkUp = 0;
    gRamVCB.vcbAlBlkSiz = kAllocBlockSize;
    gRamVCB.vcbClpSiz = kAllocBlockSize;
    memcpy(gRamVCB.vcbVN, name, (size_t)name[0] + 1);
    gRamVCB.vcbDrvNum = gDrive.q.dQDrive;
    gRamVCB.vcbDRefNum = gDrive.q.dQRefNum;                 /* .Mamba driver */
    gRamVCB.vcbFSID = kMambaFSID;
    gRamVCB.vcbVRefNum = kRamVRefNum;
    ram_recount();
    Enqueue((QElemPtr)&gRamVCB, (QHdrPtr)kVCBQHdr);
    gMounted = 1;
}

static short unmount(void)
{
    if (volume_has_open_files(&gRamVCB))
        return fBsyErr;
    Dequeue((QElemPtr)&gRamVCB, (QHdrPtr)kVCBQHdr);
    gMounted = 0;
    return noErr;
}

static short serve_hfs_dispatch(long selector, char *pb, long d1)
{
    switch (selector) {
    case kSelGetCatInfo: return ram_get_cat_info(pb);
    case kSelOpenWD: return ram_open_wd(pb);
    case kSelCloseWD: return ram_close_wd((char *)d1);      /* D1 = WDCB */
    case kSelGetWDInfo: return ram_get_wd_info(pb, (char *)d1);
    case kSelSetDir: return ram_set_default_folder(pb);
    case kSelCatMove: return ram_cat_move(pb);
    case kSelDirCreate: return ram_create(pb, 1);
    case kSelSetCatInfo: return ram_set_cat_info(pb);
    case kSelSetVolInfo: return ram_set_vol_info(pb);
    }
    return paramErr;
}

static short serve(long d0, char *pb, long d1, char *wdcb, int *defer)
{
    int trap = trap_number(pb);
    char *free_fcb = trap <= kTrapOpenRF ? (char *)d1 : NULL; /* Open, OpenRF */
    char *fcb = is_refnum_call(trap) ? volume_fcb(&gRamVCB, read16(pb + 24)) : NULL;

    if (is_refnum_call(trap) && fcb == NULL)
        return rfNumErr;
    switch (trap) {
    case kTrapOpen: return ram_open(pb, 0, free_fcb);
    case kTrapOpenRF: return ram_open(pb, 1, free_fcb);
    case kTrapClose: return ram_close(fcb);
    case kTrapRead:
    case kTrapWrite:
        /* Asynchronous: the copy is done now, CmdDone is deferred. */
        *defer = is_async_call(pb) && !deferred_completion_pending();
        return trap == kTrapRead ? ram_read(pb, fcb) : ram_write(pb, fcb);
    case kTrapAllocate: return ram_allocate(pb, fcb);
    case kTrapSetEOF: return ram_set_eof(pb, fcb);
    case kTrapCreate: return ram_create(pb, 0);
    case kTrapDelete: return ram_delete(pb);
    case kTrapRename: return ram_rename(pb);
    case kTrapSetFileInfo: return ram_set_file_info(pb);
    case kTrapSetFilLock: return ram_set_lock(pb, 1);
    case kTrapRstFilLock: return ram_set_lock(pb, 0);
    case kTrapGetEOF: write32(pb + 28, read32(fcb + kFcbEOF)); return noErr; /* ioMisc */
    case kTrapGetFPos: write32(pb + 46, read32(fcb + kFcbMark)); return noErr;
    case kTrapSetFPos: return ram_set_mark(pb, fcb);
    case kTrapGetFileInfo: return ram_get_file_info(pb);
    case kTrapGetVolInfo: return ram_get_vol_info(pb, wdcb);
    case kTrapSetVol: return ram_set_default_folder(pb);   /* HSetVol only */
    case kTrapFlushVol: case kTrapFlushFile: return noErr;
    case kTrapEject: case kTrapOffline:
        /* Dragging the volume to the Trash: the Finder closes the Desktop,
         * calls Eject, then unmounts (observed under Snow, as on the SMB
         * volume). Nothing to eject: the volume stays mounted and online
         * until UnmountVol. paramErr used to stop the Finder here. */
        return noErr;
    case kTrapUnmountVol: return unmount();
    case kTrapHFSDispatch: return serve_hfs_dispatch(d0, pb, d1);
    }
    return paramErr;                                        /* unsupported, explicitly */
}

int ram_volume_handles(long d0, char *pb, long d1, char *wdcb, short *result, int *defer)
{
    *defer = 0;
    /* MountVol on our drive: FindDrive saw a non-zero dQFSID. */
    if (d0 == kExtFSErr && trap_number(pb) == kTrapMountVol && read16(pb + 22) == gDrive.q.dQDrive &&
        gDrive.q.dQDrive != 0) {
        if (!gMounted)
            mount();
        *result = noErr;
        return 1;
    }
    /* The File Manager stores the target VCB in ReqstVol (DtrmVol, RfNCall). */
    if (!gMounted || *(volatile long *)kReqstVol != (long)&gRamVCB)
        return 0;
    *result = serve(d0, pb, d1, wdcb, defer);
    return 1;
}
