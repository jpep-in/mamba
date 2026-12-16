/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Mamba extension (INIT): an external file system chained to ToExtFS. At
 * boot it reserves its memory in the system heap, installs the .Mamba
 * driver, registers its drives (dQFSID 'MM') and chains the hook. The SMB
 * volume is mounted later, on request (Control kMambaCsConnect). The
 * diagnostic profile also mounts the RAM volume at boot.
 */
#include <Files.h>
#include <Resources.h>

#include "Retro68Runtime.h"
#include "build_profile.h"
#include "deferred_completion.h"
#include "driver.h"
#include "hook.h"
#include "installation.h"
#include "mac_lowmem.h"
#include "ram_volume/ram_volume.h"
#include "smb_volume/smb_volume.h"
#include "trace_log.h"

static int gUninstalled;

/* First free drive number from 9 on, after the system's. */
static short first_free_drive(void)
{
    short n;

    for (n = 9;; n++) {
        DrvQEl *q = (DrvQEl *)((QHdr *)kDrvQHdr)->qHead;

        for (; q != NULL && q->dQDrive != n; q = (DrvQEl *)q->qLink)
            ;
        if (q == NULL)
            return n;
    }
}

void _start(void)
{
    Handle self;
    short driver_refnum;

    RETRO68_RELOCATE();
    /* If the BSS could not be allocated, the Retro68 relocation placed it at
     * address 0: write nothing and do not install. */
    if ((unsigned long)&gTraceLog < 0x10000UL)
        return;
    /* Stay resident: otherwise the system releases the resource afterwards. */
    self = Get1Resource('INIT', 128);
    if (self != NULL)
        DetachResource(self);
    gTraceLog.magic = kMambaTraceMagic;
    gTraceLog.capacity = kMambaTraceMax;
    gTraceLog.memory_volume = kRamVolumeEnabled;
    if (kRamVolumeEnabled && !ram_volume_init())
        return;
    gTraceLog.smb_ready = (int16_t)smb_volume_reserve_memory(kSmbBlockSize, kSmbStackSize);
    smb_volume_reserve_mactcp();
    driver_record_version();
    driver_refnum = driver_install();                      /* 0 on failure */
    if (kRamVolumeEnabled)
        ram_volume_add_drive(first_free_drive(), driver_refnum);
    smb_volume_add_drive(first_free_drive(), driver_refnum);
    deferred_completion_init();
    hook_install();
    /* Mount the RAM volume now, outside the hook: the Finder finds it in the
     * VCB queue. */
    if (kRamVolumeEnabled)
        gTraceLog.boot_mount = ram_volume_mount_at_boot();
}

int mamba_uninstalled(void)
{
    return gUninstalled;
}

short mamba_uninstall(int *unhooked)
{
    if ((kRamVolumeEnabled && (ram_volume_mounted() || deferred_completion_pending())) ||
        smb_volume_mounted())
        return fBsyErr;
    if (!gUninstalled) {
        gUninstalled = 1;
        hook_become_transparent();
        if (kRamVolumeEnabled)
            ram_volume_remove_drive();
        smb_volume_remove_drive();
    }
    *unhooked = hook_remove_if_first();
    return noErr;
}
