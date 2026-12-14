/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * SMB volume: drive, VCB, mount and unmount, catalog information and
 * request routing (see smb_volume.h).
 *
 * Icon positions. Without the fInited bit of fdFlags/frFlags, the Finder
 * places every icon itself and ignores fdLocation; on a locked volume it
 * cannot record the positions found and starts again at every opening.
 * Observed under Snow (Plus): Dossier-200 took 80 to 100 emulated seconds
 * to open without any network traffic, and 8 to 15 s with fInited and a
 * grid. So Mamba gives fInited and a grid from the rank, and a window
 * rectangle (docs/en/notes/fn-03-folder-opening-performance.md).
 * Folder view: frView $0200, the list by name, readable for folders of a
 * hundred items; $0100 gives icons and $0300 the list by date (observed
 * under Snow, System 6.0.8 Finder). The positions stay for a switch to
 * icon view through the View menu
 * (docs/en/notes/fn-05-list-view-by-name.md).
 */
#include <Files.h>

#include <string.h>

#include "../custom_icon.h"
#include "smb_volume.h"
#include "smb_volume_internal.h"

enum {
    kVolumeNameMax = 27,               /* vcbVN */
    kFinderInited = 0x0100, kFinderNameView = 0x0200, kFinderInvisible = 0x4000,
    kGridColumns = 6, kGridWidth = 64, kGridHeight = 64, kGridLeft = 24, kGridTop = 10
};

VCB gSmbVCB;
static int gMounted;

/* Drive queue element, preceded by its 4 status bytes (IM II-128). */
static struct {
    char flags[4];
    DrvQEl q;
} gDrive;

void smb_volume_add_drive(short drive, short driver_refnum)
{
    /* Status bytes: disk in place, not ejectable (8), like a hard disk. At 0
     * ("no disk"), the Finder did not go as far as unmounting when the
     * volume was dragged to the Trash (observed under Snow). */
    gDrive.flags[1] = 8;
    gDrive.q.qType = 3;                                     /* drvQType */
    gDrive.q.dQDrive = drive;
    gDrive.q.dQRefNum = driver_refnum;
    gDrive.q.dQFSID = kMambaFSID;
    Enqueue((QElemPtr)&gDrive.q, (QHdrPtr)kDrvQHdr);
}

void smb_volume_remove_drive(void)
{
    if (gDrive.q.dQDrive != 0)
        Dequeue((QElemPtr)&gDrive.q, (QHdrPtr)kDrvQHdr);
    gDrive.q.dQDrive = 0;
}

short smb_volume_drive(void)
{
    return gDrive.q.dQDrive;
}

int smb_volume_mounted(void)
{
    return gMounted;
}

static void count_root_entries(void)
{
    int i;

    for (i = 0; i < kMaxSmbNodes; i++)
        if (gSmbNodes[i].id != 0 && gSmbNodes[i].parent == kRootDirID) {
            if (gSmbNodes[i].dir)
                gSmbVCB.vcbNmRtDirs++;
            else
                gSmbVCB.vcbNmFls++;
        }
    gSmbVCB.vcbFilCnt = gSmbVCB.vcbNmFls;                   /* known: the root only */
    gSmbVCB.vcbDirCnt = gSmbVCB.vcbNmRtDirs;
}

static short mount(void)
{
    SmbNode *root, *desktop;
    unsigned char volume_name[256];

    if (gSmb == NULL)
        return nsvErr;
    if (gMounted)
        return noErr;
    smb_catalog_forget();
    smb_files_forget();
    root = smb_node_new();
    smb_node_set_id(root, kRootDirID);
    root->parent = 1;
    root->dir = 1;
    mac_name_from_utf8(smb_share_name(), volume_name);
    if (volume_name[0] > kVolumeNameMax)
        volume_name[0] = kVolumeNameMax;
    memcpy(root->name, volume_name, (size_t)volume_name[0] + 1);
    desktop = smb_node_new();
    smb_node_set_id(desktop, kSmbDesktopID);
    desktop->parent = kRootDirID;
    memcpy(desktop->name, "\pDesktop", 9);                  /* with the final 0 */
    if (custom_icon_supported()) {
        SmbNode *icon = smb_node_new();

        smb_node_set_id(icon, kSmbIconID);
        icon->parent = kRootDirID;
        memcpy(icon->name, "\pIcon\r", 7);                  /* with the final 0 */
    }
    if (smb_list_folder(root) != 0)
        return ioErr;
    memset(&gSmbVCB, 0, sizeof(gSmbVCB));
    gSmbVCB.qType = 5;
    gSmbVCB.vcbSigWord = 0x4244;
    gSmbVCB.vcbAtrb = kVolumeLockedBits;                    /* read-only */
    gSmbVCB.vcbNmAlBlks = 0xFFFF;
    gSmbVCB.vcbFreeBks = 0;
    gSmbVCB.vcbAlBlkSiz = 512;
    gSmbVCB.vcbClpSiz = 512;
    gSmbVCB.vcbCrDate = gSmbVCB.vcbLsMod = lowmem_time();
    memcpy(gSmbVCB.vcbVN, volume_name, (size_t)volume_name[0] + 1);
    gSmbVCB.vcbDrvNum = gDrive.q.dQDrive;
    gSmbVCB.vcbDRefNum = gDrive.q.dQRefNum;
    gSmbVCB.vcbFSID = kMambaFSID;
    gSmbVCB.vcbVRefNum = kSmbVRefNum;
    count_root_entries();
    Enqueue((QElemPtr)&gSmbVCB, (QHdrPtr)kVCBQHdr);
    gMounted = 1;
    return noErr;
}

static short unmount(void)
{
    if (refnum_of_open_file(&gSmbVCB, 0) != 0 || (gSmbVCB.vcbAtrb & kVolumeBusyBit))
        return fBsyErr;
    Dequeue((QElemPtr)&gSmbVCB, (QHdrPtr)kVCBQHdr);
    gMounted = 0;
    smb_catalog_forget();
    smb_files_forget();
    smb_disconnect();
    return noErr;
}

static void put_grid_position(char *location, uint16_t rank)
{
    write16(location, (int16_t)(kGridTop + (rank / kGridColumns) * kGridHeight));       /* v */
    write16(location + 2, (int16_t)(kGridLeft + (rank % kGridColumns) * kGridWidth));   /* h */
}

static void fill_file_info(char *pb, SmbNode *n, int catalog)
{
    int16_t refnum = refnum_of_open_file(&gSmbVCB, n->id);
    int32_t resource_size;

    write16(pb + 24, refnum);
    /* Not locked: the Finder would copy the lock to the copy; the volume
     * lock and permErr on an open for writing keep it read-only. */
    pb[30] = (char)(refnum ? 0x80 : 0);                     /* open */
    pb[31] = 0;                                             /* ioACUser: all rights */
    memset(pb + 32, 0, 16);
    smb_finder_type(n, pb + 32);
    if (smb_synthesized(n)) {
        write16(pb + 40, kFinderInvisible);
    } else {
        write16(pb + 40, (int16_t)(n->finder_info[8] << 8 | kFinderInited));  /* fdFlags */
        put_grid_position(pb + 42, n->rank);                /* fdLocation */
    }
    write32(pb + 48, n->id);
    write16(pb + 52, 0);
    write32(pb + 54, (int32_t)n->size);
    write32(pb + 58, (int32_t)((n->size + 511) & ~511UL));
    write16(pb + 62, 0);
    resource_size = smb_resource_size(n);
    write32(pb + 64, resource_size);
    write32(pb + 68, (resource_size + 511) & ~511L);
    write32(pb + 72, (int32_t)n->mtime);
    write32(pb + 76, (int32_t)n->mtime);
    if (catalog) {
        write32(pb + 80, 0);
        memset(pb + 84, 0, 16);
        write32(pb + 100, n->parent);
        write32(pb + 104, 0);
    }
}

/* Valence: SMB does not give it without listing the folder. Named directly
 * (index 0, or by dirID), the folder is listed; met while enumerating its
 * parent (enumerated), a folder never listed gives 0, without a request:
 * otherwise opening a folder would read every one of its subfolders. */
static void fill_folder_info(char *pb, SmbNode *n, int enumerated)
{
    if (!enumerated || n->listed)
        smb_list_folder(n);
    else
        gStats.lazy_valences++;
    pb[30] = 0x10;
    pb[31] = 0;
    /* DInfo: frRect, frFlags, frLocation, frView. */
    write16(pb + 32, 60);
    write16(pb + 34, 40);
    write16(pb + 36, 300);
    write16(pb + 38, 40 + kGridLeft + kGridColumns * kGridWidth);
    /* The root's custom icon: the "Icon\r" file exists only under System 7. */
    write16(pb + 40, (int16_t)(kFinderInited |
                               (n->id == kRootDirID && smb_node(kSmbIconID) != NULL ? kHasCustomIcon : 0)));
    put_grid_position(pb + 42, n->rank);
    write16(pb + 46, kFinderNameView);
    write32(pb + 48, n->id);
    write16(pb + 52, (int16_t)smb_child_count(n->id, 0));
    memset(pb + 54, 0, 18);
    write32(pb + 72, (int32_t)n->mtime);
    write32(pb + 76, (int32_t)n->mtime);
    write32(pb + 80, 0);
    memset(pb + 84, 0, 16);
    write32(pb + 100, n->id == kRootDirID ? 1 : n->parent);
}

static short get_cat_info(char *pb)
{
    int16_t index = read16(pb + 28);
    SmbNode *n;
    short err;

    if (index != 0) {
        n = smb_node(request_start_dir(pb, 1, &gSmbVCB));
        if (n == NULL || !n->dir)
            return dirNFErr;
        if (index > 0) {
            if ((err = smb_list_folder(n)) != 0)
                return err == kAccessDeniedErr ? kAccessDeniedErr : ioErr;
            if ((n = smb_child_at(n->id, index, 0)) == NULL)
                return fnfErr;
        }
    } else if ((err = smb_resolve(pb, 1, &n)) != noErr) {
        return err;
    }
    /* A folder named directly (index 0, or -1 for its dirID: how the Finder
     * opens it) that the server refuses to list: afpAccessDenied, for which
     * the Finder says the folder "couldn't be opened (access privileges
     * error)". Its info alone would open an empty window: the Finder takes
     * an enumeration error for the end of the list. */
    if (index <= 0 && n->dir && smb_list_folder(n) == kAccessDeniedErr)
        return kAccessDeniedErr;
    if (n->dir)
        fill_folder_info(pb, n, index > 0);
    else
        fill_file_info(pb, n, 1);
    if (index != 0)
        return_name(pb, n->name);
    return noErr;
}

static short get_file_info(char *pb)
{
    int hfs = is_hfs_call(pb);
    int16_t index = read16(pb + 28);
    SmbNode *n;
    short err;

    if (index > 0) {
        SmbNode *folder = smb_node(request_start_dir(pb, hfs, &gSmbVCB));

        if (folder == NULL)
            return ioErr;
        if ((err = smb_list_folder(folder)) != 0)
            return err == kAccessDeniedErr ? kAccessDeniedErr : ioErr;
        if ((n = smb_child_at(folder->id, index, 1)) == NULL)
            return fnfErr;
    } else {
        if ((err = smb_resolve(pb, hfs, &n)) != noErr)
            return err;
        if (n->dir)
            return fnfErr;
    }
    fill_file_info(pb, n, 0);
    if (index > 0)
        return_name(pb, n->name);
    return noErr;
}

/* GetVolInfo with a WDCB in A3: the valence of the WD's folder. */
static short get_vol_info(char *pb, char *wdcb)
{
    if (wdcb != NULL && read32(wdcb) == (int32_t)&gSmbVCB && read32(wdcb + 4) != kRootDirID) {
        SmbNode *folder = smb_node(read32(wdcb + 4));

        if (folder == NULL)
            return nsvErr;
        if (smb_list_folder(folder) != 0)
            return ioErr;
        write16(pb + 40, (int16_t)smb_child_count(folder->id, 1));  /* ioVNmFls */
    }
    return noErr;
}

/* OpenWD (TFSVOL.a, OpenWDTrap): the root gives the volume's vRefNum,
 * another folder gets a WDCB from SetupWDCB. */
static short open_wd(char *pb)
{
    SmbNode *n;
    short err, wd;

    if ((err = smb_resolve(pb, 1, &n)) != noErr)
        return err;
    if (!n->dir)
        return dirNFErr;
    if (n->id == kRootDirID) {
        write16(pb + 22, kSmbVRefNum);
        return noErr;
    }
    err = setup_working_directory(kSmbVRefNum, read32(pb + 28), n->id, &wd);
    if (err == noErr)
        write16(pb + 22, wd);
    return err;
}

/* HSetVol (TFSVOL.a, SetDir): the File Manager has determined the volume and
 * passes the call on; the folder named by ioVRefNum, ioDirID and ioNamePtr
 * becomes the default directory. Like HFS, DefVRefNum then holds the
 * volume's vRefNum, even when ioVRefNum was a WD refnum. */
static short set_default_folder(char *pb)
{
    SmbNode *n;
    short err;

    if ((err = smb_resolve(pb, 1, &n)) != noErr)
        return err;
    if (!n->dir)
        return dirNFErr;
    return set_default_directory(kSmbVRefNum, read32(pb + 28), n->id);  /* ioWDProcID */
}

static short get_wd_info(char *pb, char *wdcb)
{
    if (wdcb != NULL)
        return noErr;                                       /* WD refnum: already copied */
    write16(pb + 32, kSmbVRefNum);
    write32(pb + 48, kRootDirID);
    write32(pb + 28, 0);
    return_name(pb, gSmbVCB.vcbVN);
    return noErr;
}

static short serve_hfs_dispatch(long selector, char *pb, long d1)
{
    switch (selector) {
    case kSelGetCatInfo: return get_cat_info(pb);
    case kSelOpenWD: return open_wd(pb);
    case kSelCloseWD:                                       /* D1 = WDCB */
        if (d1 != 0 && read32((char *)d1) == (int32_t)&gSmbVCB)
            write32((char *)d1, 0);                         /* WDVCBPtr */
        return noErr;
    case kSelGetWDInfo: return get_wd_info(pb, (char *)d1);
    case kSelSetDir: return set_default_folder(pb);
    case kSelCatMove: case kSelDirCreate: case kSelSetCatInfo: case kSelSetVolInfo:
        return wPrErr;
    }
    return paramErr;
}

typedef struct Request {
    long d0;
    char *pb;
    long d1;
    char *wdcb;
    int mount;
} Request;

static long serve_on_private_stack(void *arg)
{
    Request *r = (Request *)arg;
    char *pb = r->pb;
    int trap = trap_number(pb);
    int16_t refnum = read16(pb + 24);
    char *fcb = NULL;

    if (r->mount)
        return mount();
    if (is_refnum_call(trap) && (fcb = volume_fcb(&gSmbVCB, refnum)) == NULL)
        return rfNumErr;
    switch (trap) {
    case kTrapOpen: return smb_open(pb, 0, (char *)r->d1);
    case kTrapOpenRF: return smb_open(pb, 1, (char *)r->d1);
    case kTrapClose: return smb_close(fcb, refnum);
    case kTrapRead: return smb_read(pb, fcb, refnum);
    case kTrapGetEOF: write32(pb + 28, read32(fcb + kFcbEOF)); return noErr;
    case kTrapGetFPos: return get_file_position(pb, fcb);
    case kTrapSetFPos: return set_file_position(pb, fcb);
    case kTrapGetFileInfo: return get_file_info(pb);
    case kTrapGetVolInfo: return get_vol_info(pb, r->wdcb);
    case kTrapSetVol: return set_default_folder(pb);       /* HSetVol only */
    case kTrapFlushVol: case kTrapFlushFile: return noErr;
    case kTrapEject: case kTrapOffline:
        /* Dragging the volume to the Trash: the Finder closes the Desktop,
         * calls Eject, then unmounts (observed under Snow). Nothing to eject
         * or take offline on a network volume; paramErr used to stop the
         * Finder before UnmountVol. */
        return noErr;
    case kTrapUnmountVol: return unmount();
    case kTrapWrite: case kTrapCreate: case kTrapDelete: case kTrapRename:
    case kTrapSetFileInfo: case kTrapAllocate: case kTrapSetEOF: case kTrapSetFilLock:
    case kTrapRstFilLock: case kTrapSetFilType:
        return wPrErr;                                      /* read-only */
    case kTrapHFSDispatch: return serve_hfs_dispatch(r->d0, pb, r->d1);
    }
    return paramErr;
}

int smb_volume_handles(long d0, char *pb, long d1, char *wdcb, short *result)
{
    Request r;
    uint32_t start;

    memset(&r, 0, sizeof(r));
    r.d0 = d0;
    r.pb = pb;
    r.d1 = d1;
    r.wdcb = wdcb;
    if (d0 == kExtFSErr && trap_number(pb) == kTrapMountVol && read16(pb + 22) == gDrive.q.dQDrive &&
        gDrive.q.dQDrive != 0)
        r.mount = 1;                                        /* MountVol on our drive */
    else if (!gMounted || *(volatile long *)kReqstVol != (long)&gSmbVCB)
        return 0;
    if (gSmb == NULL) {
        *result = nsvErr;
        return 1;
    }
    start = lowmem_ticks();
    *result = (short)smb_on_private_stack(serve_on_private_stack, &r);
    start = lowmem_ticks() - start;
    if (start > gStats.max_ticks)
        gStats.max_ticks = start;
    gStats.calls++;
    return 1;
}
