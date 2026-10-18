/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * RAM volume catalog and volume calls: GetCatInfo, GetFileInfo,
 * SetFileInfo, SetCatInfo, SetVolInfo, GetVolInfo, Create, DirCreate,
 * Delete, Rename, CatMove, SetFilLock, RstFilLock and working directories.
 */
#include <string.h>

#include "ram_volume_internal.h"

/* Fields shared by GetFileInfo (80-byte block) and GetCatInfo (IM IV-122,
 * IV-155). */
static void fill_file_info(char *pb, const RamNode *n, int catalog)
{
    int16_t refnum = refnum_of_open_file(&gRamVCB, n->id);

    write16(pb + 24, refnum);                               /* ioFRefNum */
    pb[30] = (char)((n->fixed ? 0x01 : 0) | (refnum ? 0x80 : 0)); /* locked, open */
    pb[31] = 0;                                             /* ioACUser, see fill_folder_info */
    memcpy(pb + 32, n->finder, 16);                         /* ioFlFndrInfo */
    write32(pb + 48, n->id);                                /* ioFlNum / ioDirID */
    write16(pb + 52, 0);
    write32(pb + 54, n->fork[0].eof);                       /* ioFlLgLen */
    write32(pb + 58, fork_physical_length(&n->fork[0]));
    write16(pb + 62, 0);
    write32(pb + 64, n->fork[1].eof);                       /* ioFlRLgLen */
    write32(pb + 68, fork_physical_length(&n->fork[1]));
    write32(pb + 72, (int32_t)n->crdate);
    write32(pb + 76, (int32_t)n->mddate);
    if (catalog) {
        write32(pb + 80, 0);
        memcpy(pb + 84, n->finder + 16, 16);                /* ioFlXFndrInfo */
        write32(pb + 100, n->parent);                       /* ioFlParID */
        write32(pb + 104, 0);
    }
}

static void fill_folder_info(char *pb, const RamNode *n)
{
    pb[30] = 0x10;                                          /* folder */
    /* ioACUser (IM V-390): the user's AppleShare privileges, read by
     * Standard File on an external volume; 0 = all rights. Left as is, the
     * caller's byte can forbid writing. */
    pb[31] = 0;
    memcpy(pb + 32, n->finder, 16);                         /* ioDrUsrWds (DInfo) */
    write32(pb + 48, n->id);                                /* ioDrDirID */
    write16(pb + 52, (int16_t)ram_child_count(n->id, 0));   /* ioDrNmFls: valence */
    memset(pb + 54, 0, 18);
    write32(pb + 72, (int32_t)n->crdate);
    write32(pb + 76, (int32_t)n->mddate);
    write32(pb + 80, 0);
    memcpy(pb + 84, n->finder + 16, 16);                    /* ioDrFndrInfo (DXInfo) */
    write32(pb + 100, n->id == kRootDirID ? 1 : n->parent); /* ioDrParID */
}

/* GetCatInfo (IM IV-155): index < 0, the folder ioDirID itself; index > 0,
 * the n-th child of the starting folder; index 0, the resolved name. */
short ram_get_cat_info(char *pb)
{
    int16_t index = read16(pb + 28);
    RamNode *n;
    short err;

    if (index != 0) {
        n = ram_node(request_start_dir(pb, 1, &gRamVCB));
        if (n == NULL || !n->dir)
            return dirNFErr;
        if (index > 0 && (n = ram_child_at(n->id, index, 0)) == NULL)
            return fnfErr;
    } else if ((err = ram_resolve(pb, 1, &n)) != noErr) {
        return err;
    }
    if (n->dir)
        fill_folder_info(pb, n);
    else
        fill_file_info(pb, n, 1);
    if (index != 0)
        return_name(pb, n->name);
    return noErr;
}

/* GetFileInfo, HGetFileInfo: files only, index counted among files. */
short ram_get_file_info(char *pb)
{
    int hfs = is_hfs_call(pb);
    int16_t index = read16(pb + 28);
    RamNode *n;
    short err;

    if (index > 0) {
        n = ram_child_at(request_start_dir(pb, hfs, &gRamVCB), index, 1);
        if (n == NULL)
            return fnfErr;
    } else {
        if ((err = ram_resolve(pb, hfs, &n)) != noErr)
            return err;
        if (n->dir)
            return fnfErr;
    }
    fill_file_info(pb, n, 0);
    if (index > 0)
        return_name(pb, n->name);
    return noErr;
}

/* SetFileInfo: FInfo and dates. Allowed on a locked file, like the icon
 * positions the Finder records there. */
short ram_set_file_info(char *pb)
{
    RamNode *n;
    short err;

    if ((err = ram_check_writable()) != noErr)
        return err;
    if ((err = ram_resolve(pb, is_hfs_call(pb), &n)) != noErr)
        return err;
    if (n->dir)
        return fnfErr;
    memcpy(n->finder, pb + 32, 16);
    n->crdate = (uint32_t)read32(pb + 72);
    n->mddate = (uint32_t)read32(pb + 76);
    gRamVCB.vcbLsMod = ram_now();
    return noErr;
}

/* SetCatInfo: full Finder Info and dates, file or folder. */
short ram_set_cat_info(char *pb)
{
    RamNode *n;
    short err;

    if ((err = ram_check_writable()) != noErr)
        return err;
    if ((err = ram_resolve(pb, 1, &n)) != noErr)
        return err;
    memcpy(n->finder, pb + 32, 16);
    memcpy(n->finder + 16, pb + 84, 16);
    n->crdate = (uint32_t)read32(pb + 72);
    n->mddate = (uint32_t)read32(pb + 76);
    gRamVCB.vcbLsMod = ram_now();
    return noErr;
}

/*
 * SetVolInfo (TFSVOL.a): for an external volume the File Manager returns
 * extFSErr before touching the VCB (ExtOffLinCk); this does what HFS does:
 * dates, software lock only, clump size, backup date, sequence number,
 * vcbFndrInfo (32 bytes) and the name, cut at the first ":" and at 27 bytes.
 */
short ram_set_vol_info(char *pb)
{
    const unsigned char *name = (const unsigned char *)read32(pb + 18);
    RamNode *root = ram_node(kRootDirID);
    short err = ram_check_writable();

    if (err != noErr && err != vLckdErr)                    /* unlocking stays allowed */
        return err;
    gRamVCB.vcbCrDate = (uint32_t)read32(pb + 30);
    gRamVCB.vcbLsMod = (uint32_t)read32(pb + 34);
    gRamVCB.vcbAtrb = (uint16_t)((gRamVCB.vcbAtrb & 0x7FFF) | (read16(pb + 38) & 0x8000));
    gRamVCB.vcbClpSiz = read32(pb + 52);
    gRamVCB.vcbVolBkUp = (uint32_t)read32(pb + 72);
    gRamVCB.vcbVSeqNum = read16(pb + 76);
    memcpy(gRamVCB.vcbFndrInfo, pb + 90, 32);
    if (name != NULL && name[0] > 0) {
        int len = 0;

        while (len < name[0] && len < 27 && name[len + 1] != ':')
            len++;
        if (len > 0) {
            ram_set_name(root, name + 1, len);
            memcpy(gRamVCB.vcbVN, root->name, (size_t)len + 1);
        }
    }
    return noErr;
}

/*
 * GetVolInfo (TFSVOL.a): on a volume with the HFS signature, the File
 * Manager has already copied everything from the VCB, then calls the
 * external file system. For a WD refnum, or ioVRefNum 0 with a default WDCB
 * on this volume, HFS replaces ioVNmFls with the folder's valence, which it
 * does not do on an external volume: that is ours to do. The WDCB arrives
 * in A3 (NULL otherwise).
 */
short ram_get_vol_info(char *pb, char *wdcb)
{
    int32_t dir = 0;

    if (wdcb != NULL && read32(wdcb) == (int32_t)&gRamVCB)
        dir = read32(wdcb + 4);                             /* WDDirID */
    if (dir != 0 && dir != kRootDirID)
        write16(pb + 40, (int16_t)ram_child_count(dir, 0)); /* ioVNmFls */
    return noErr;
}

static short check_leaf_name(const unsigned char *leaf, int len)
{
    int i;

    if (leaf == NULL || len == 0 || len > 31)
        return bdNamErr;
    for (i = 0; i < len; i++)
        if (leaf[i] == ':')
            return bdNamErr;
    return noErr;
}

/* Create and DirCreate (TFSDIR1.a, CreateCN): existing name, dupFNErr. */
short ram_create(char *pb, int dir)
{
    int hfs = dir || is_hfs_call(pb);
    const unsigned char *leaf;
    int len;
    RamNode *parent, *n;
    short err;

    if ((err = ram_check_writable()) != noErr)
        return err;
    err = ram_resolve_path((const unsigned char *)read32(pb + 18),
                           request_start_dir(pb, hfs, &gRamVCB), &parent, &leaf, &len);
    if (err != noErr)
        return err;
    if ((err = check_leaf_name(leaf, len)) != noErr)
        return err;
    if (ram_child_named(parent->id, leaf, len) != NULL)
        return dupFNErr;
    if ((n = ram_node_new()) == NULL)
        return dirFulErr;
    n->id = gNextCNID++;
    n->parent = parent->id;
    n->dir = (uint8_t)dir;
    ram_set_name(n, leaf, len);
    n->crdate = n->mddate = ram_now();
    ram_touch(parent);
    if (dir)
        write32(pb + 48, n->id);                            /* ioDirID */
    ram_recount();
    return noErr;
}

short ram_delete(char *pb)
{
    RamNode *n, *parent;
    short err;

    if ((err = ram_check_writable()) != noErr)
        return err;
    if ((err = ram_resolve(pb, is_hfs_call(pb), &n)) != noErr)
        return err;
    if (n->id == kRootDirID || n->fixed)
        return fLckdErr;
    if (n->dir ? ram_child_count(n->id, 0) != 0 : refnum_of_open_file(&gRamVCB, n->id) != 0)
        return fBsyErr;
    fork_resize(&n->fork[0], 0);
    fork_resize(&n->fork[1], 0);
    parent = ram_node(n->parent);
    n->id = 0;
    if (parent != NULL)
        ram_touch(parent);
    ram_recount();
    return noErr;
}

/* Rename (IM II-105): new name in ioMisc; on the root, the volume. */
short ram_rename(char *pb)
{
    const unsigned char *new_name = (const unsigned char *)read32(pb + 28);
    const unsigned char *leaf;
    RamNode *n, *other;
    int len, j;
    short err;

    if ((err = ram_check_writable()) != noErr)
        return err;
    if ((err = ram_resolve(pb, is_hfs_call(pb), &n)) != noErr)
        return err;
    if (new_name == NULL)
        return bdNamErr;
    /* Last element of the new name ("Mamba:New" or "New:"). */
    len = new_name[0];
    while (len > 0 && new_name[len] == ':')
        len--;
    for (j = len; j > 0 && new_name[j] != ':'; j--)
        ;
    leaf = new_name + j + 1;
    len -= j;
    if (n->id == kRootDirID) {
        if (len == 0 || len > 27)
            return bdNamErr;
        ram_set_name(n, leaf, len);
        memcpy(gRamVCB.vcbVN, n->name, (size_t)len + 1);
        gRamVCB.vcbLsMod = ram_now();
        return noErr;
    }
    if ((err = check_leaf_name(leaf, len)) != noErr)
        return err;
    if (n->fixed)
        return fLckdErr;
    other = ram_child_named(n->parent, leaf, len);
    if (other != NULL && other != n)
        return dupFNErr;
    ram_set_name(n, leaf, len);
    if (!n->dir) {
        ram_sync_fcbs(n, 0);
        ram_sync_fcbs(n, 1);
    }
    ram_touch(ram_node(n->parent));
    return noErr;
}

/* CatMove (IM IV-158): ioNewName (28) and ioNewDirID (36) name the
 * destination folder; a folder cannot move into its own descendants. */
short ram_cat_move(char *pb)
{
    RamNode *n, *dest, *p;
    short err;

    if ((err = ram_check_writable()) != noErr)
        return err;
    if ((err = ram_resolve(pb, 1, &n)) != noErr)
        return err;
    err = ram_resolve_path((const unsigned char *)read32(pb + 28),
                           read32(pb + 36) != 0 ? read32(pb + 36) : kRootDirID, &dest, NULL, NULL);
    if (err != noErr)
        return err == fnfErr ? dirNFErr : err;
    if (!dest->dir)
        return dirNFErr;
    if (n->id == kRootDirID || n->fixed)
        return fLckdErr;
    for (p = dest; p != NULL && p->id != kRootDirID; p = ram_node(p->parent))
        if (p == n)
            return badMovErr;
    if (ram_child_named(dest->id, n->name + 1, n->name[0]) != NULL)
        return dupFNErr;
    ram_touch(ram_node(n->parent));
    n->parent = dest->id;
    ram_touch(dest);
    if (!n->dir) {
        ram_sync_fcbs(n, 0);
        ram_sync_fcbs(n, 1);
    }
    ram_recount();
    return noErr;
}

/* SetFilLock, RstFilLock: on created files; seed nodes stay locked. */
short ram_set_lock(char *pb, int lock)
{
    RamNode *n;
    short err;

    if ((err = ram_check_writable()) != noErr)
        return err;
    if ((err = ram_resolve(pb, is_hfs_call(pb), &n)) != noErr)
        return err;
    if (n->dir)
        return fnfErr;
    if (n->id <= kLastSeedID)
        return lock ? noErr : fLckdErr;
    n->fixed = (uint8_t)lock;
    ram_touch(n);
    return noErr;
}

/* OpenWD (TFSVOL.a, OpenWDTrap): the root gives the volume's vRefNum
 * without a WDCB, like HFS; another folder gets a WDCB from SetupWDCB. */
short ram_open_wd(char *pb)
{
    RamNode *n;
    short err, wd;

    if ((err = ram_resolve(pb, 1, &n)) != noErr)
        return err;
    if (!n->dir)
        return dirNFErr;
    if (n->id == kRootDirID) {
        write16(pb + 22, kRamVRefNum);
        return noErr;
    }
    err = setup_working_directory(kRamVRefNum, read32(pb + 28), n->id, &wd);
    if (err == noErr)
        write16(pb + 22, wd);
    return err;
}

/* HSetVol (TFSVOL.a, SetDir): the folder named by ioVRefNum, ioDirID and
 * ioNamePtr becomes the default directory; DefVRefNum receives the volume's
 * vRefNum, as on HFS. */
short ram_set_default_folder(char *pb)
{
    RamNode *n;
    short err;

    if ((err = ram_resolve(pb, 1, &n)) != noErr)
        return err;
    if (!n->dir)
        return dirNFErr;
    return set_default_directory(kRamVRefNum, read32(pb + 28), n->id);  /* ioWDProcID */
}

/* CloseWD: the File Manager passes the WDCB in D1 without clearing it
 * (TFSVOL.a, CloseWDTrap, "WITHOUT clearing WDCB"); D1 is 0 for a vRefNum. */
short ram_close_wd(char *wdcb)
{
    if (wdcb != NULL && read32(wdcb) == (int32_t)&gRamVCB)
        write32(wdcb, 0);                                   /* WDVCBPtr */
    return noErr;
}

/* GetWDInfo: for a WD refnum (D1 = WDCB), the File Manager has already
 * copied vRefNum, dirID, procID and the volume name; for a vRefNum, the
 * root. */
short ram_get_wd_info(char *pb, char *wdcb)
{
    if (wdcb != NULL)
        return noErr;
    write16(pb + 32, kRamVRefNum);                          /* ioWDVRefNum */
    write32(pb + 48, kRootDirID);                           /* ioWDDirID */
    write32(pb + 28, 0);                                    /* ioWDProcID */
    return_name(pb, ram_node(kRootDirID)->name);
    return noErr;
}
