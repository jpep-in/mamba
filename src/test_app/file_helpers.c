/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include <string.h>

#include "file_helpers.h"
#include "test_report.h"

static unsigned char gName[256], gNewName[256];

static void path_block(HParamBlockRec *hpb, short vref, const char *path)
{
    c2p(gName, path);
    memset(hpb, 0, sizeof(*hpb));
    hpb->fileParam.ioNamePtr = gName;
    hpb->fileParam.ioVRefNum = vref;
}

OSErr catalog_info(short vref, long dir, const char *path, CInfoPBRec *cpb)
{
    c2p(gName, path);
    memset(cpb, 0, sizeof(*cpb));
    cpb->hFileInfo.ioNamePtr = gName;
    cpb->hFileInfo.ioVRefNum = vref;
    cpb->hFileInfo.ioDirID = dir;
    return PBGetCatInfoSync(cpb);
}

OSErr flat_file_info(short vref, const char *path, ParamBlockRec *pb)
{
    c2p(gName, path);
    memset(pb, 0, sizeof(*pb));
    pb->fileParam.ioNamePtr = gName;
    pb->fileParam.ioVRefNum = vref;
    return PBGetFInfoSync(pb);
}

OSErr file_info(short vref, const char *path, HParamBlockRec *hpb)
{
    path_block(hpb, vref, path);
    return PBHGetFInfoSync(hpb);
}

OSErr create_file(short vref, const char *path)
{
    HParamBlockRec hpb;

    path_block(&hpb, vref, path);
    return PBHCreateSync(&hpb);
}

OSErr create_folder(short vref, const char *path, long *dir)
{
    HParamBlockRec hpb;
    OSErr err;

    path_block(&hpb, vref, path);
    err = PBDirCreateSync(&hpb);
    *dir = hpb.fileParam.ioDirID;
    return err;
}

OSErr delete_path(short vref, const char *path)
{
    HParamBlockRec hpb;

    path_block(&hpb, vref, path);
    return PBHDeleteSync(&hpb);
}

OSErr lock_file(short vref, const char *path)
{
    HParamBlockRec hpb;

    path_block(&hpb, vref, path);
    return PBHSetFLockSync(&hpb);
}

OSErr unlock_file(short vref, const char *path)
{
    HParamBlockRec hpb;

    path_block(&hpb, vref, path);
    return PBHRstFLockSync(&hpb);
}

OSErr rename_path(short vref, const char *path, const char *new_name)
{
    HParamBlockRec hpb;

    path_block(&hpb, vref, path);
    c2p(gNewName, new_name);
    hpb.ioParam.ioMisc = (Ptr)gNewName;
    return PBHRenameSync(&hpb);
}

OSErr move_path(short vref, const char *path, long dest_dir)
{
    CMovePBRec mpb;

    c2p(gName, path);
    memset(&mpb, 0, sizeof(mpb));
    mpb.ioNamePtr = gName;
    mpb.ioVRefNum = vref;
    mpb.ioNewDirID = dest_dir;
    return PBCatMoveSync(&mpb);
}

static OSErr open_fork(short vref, const char *path, int resource, char permission,
                       short *refnum)
{
    HParamBlockRec hpb;
    OSErr err;

    path_block(&hpb, vref, path);
    hpb.ioParam.ioPermssn = permission;
    err = resource ? PBHOpenRFSync(&hpb) : PBHOpenSync(&hpb);
    *refnum = hpb.ioParam.ioRefNum;
    return err;
}

OSErr open_data_fork(short vref, const char *path, char permission, short *refnum)
{
    return open_fork(vref, path, 0, permission, refnum);
}

OSErr open_resource_fork(short vref, const char *path, char permission, short *refnum)
{
    return open_fork(vref, path, 1, permission, refnum);
}

static void io_block(ParamBlockRec *pb, short refnum, short mode, long offset, const void *buf,
                     long count)
{
    memset(pb, 0, sizeof(*pb));
    pb->ioParam.ioRefNum = refnum;
    pb->ioParam.ioBuffer = (Ptr)buf;
    pb->ioParam.ioReqCount = count;
    pb->ioParam.ioPosMode = mode;
    pb->ioParam.ioPosOffset = offset;
}

OSErr read_at(short refnum, short mode, long offset, void *buf, long count, long *actual)
{
    ParamBlockRec pb;
    OSErr err;

    io_block(&pb, refnum, mode, offset, buf, count);
    err = PBReadSync(&pb);
    if (actual != NULL)
        *actual = pb.ioParam.ioActCount;
    return err;
}

OSErr write_at(short refnum, short mode, long offset, const void *buf, long count,
               long *actual)
{
    ParamBlockRec pb;
    OSErr err;

    io_block(&pb, refnum, mode, offset, buf, count);
    err = PBWriteSync(&pb);
    if (actual != NULL)
        *actual = pb.ioParam.ioActCount;
    return err;
}

OSErr get_eof(short refnum, long *eof)
{
    ParamBlockRec pb;
    OSErr err;

    memset(&pb, 0, sizeof(pb));
    pb.ioParam.ioRefNum = refnum;
    err = PBGetEOFSync(&pb);
    *eof = (long)pb.ioParam.ioMisc;
    return err;
}

OSErr set_eof(short refnum, long eof)
{
    ParamBlockRec pb;

    memset(&pb, 0, sizeof(pb));
    pb.ioParam.ioRefNum = refnum;
    pb.ioParam.ioMisc = (Ptr)eof;
    return PBSetEOFSync(&pb);
}

OSErr close_file(short refnum)
{
    ParamBlockRec pb;

    memset(&pb, 0, sizeof(pb));
    pb.ioParam.ioRefNum = refnum;
    return PBCloseSync(&pb);
}

OSErr unmount_volume(short vref)
{
    ParamBlockRec pb;

    memset(&pb, 0, sizeof(pb));
    pb.ioParam.ioVRefNum = vref;
    return PBUnmountVol(&pb);
}

OSErr set_default_folder(short vref, long dir, const char *path)
{
    WDPBRec wpb;

    memset(&wpb, 0, sizeof(wpb));
    if (path != NULL) {
        c2p(gName, path);
        wpb.ioNamePtr = gName;
    }
    wpb.ioVRefNum = vref;
    wpb.ioWDDirID = dir;
    return PBHSetVolSync(&wpb);
}

OSErr get_default_folder(short *def_vref, short *volume, long *dir)
{
    WDPBRec wpb;
    OSErr err;

    memset(&wpb, 0, sizeof(wpb));
    err = PBHGetVolSync(&wpb);
    *def_vref = wpb.ioVRefNum;
    *volume = wpb.ioWDVRefNum;
    *dir = wpb.ioWDDirID;
    return err;
}

OSErr get_default_volume(short *def_vref, unsigned char *name)
{
    ParamBlockRec pb;
    OSErr err;

    memset(&pb, 0, sizeof(pb));
    name[0] = 0;
    pb.volumeParam.ioNamePtr = name;
    err = PBGetVolSync(&pb);
    *def_vref = pb.volumeParam.ioVRefNum;
    return err;
}

void save_default(SavedDefault *saved)
{
    get_default_folder(&saved->def_vref, &saved->volume, &saved->dir);
}

void restore_default(const SavedDefault *saved)
{
    ParamBlockRec pb;

    if (saved->def_vref > -4096) {                          /* not a WD refnum */
        set_default_folder(saved->volume, saved->dir, NULL);
        return;
    }
    memset(&pb, 0, sizeof(pb));
    pb.volumeParam.ioVRefNum = saved->def_vref;
    PBSetVolSync(&pb);
}

long volume_free_bytes(short vref)
{
    HParamBlockRec hpb;

    memset(&hpb, 0, sizeof(hpb));
    hpb.volumeParam.ioVRefNum = vref;
    if (PBHGetVInfoSync(&hpb) != noErr)
        return -1;
    return (long)hpb.volumeParam.ioVFrBlk * hpb.volumeParam.ioVAlBlkSiz;
}
