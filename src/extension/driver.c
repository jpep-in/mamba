/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * The .Mamba driver (see driver.h). Non-relocatable, resident in the INIT
 * code. Header and returns follow the Device Manager (IM III-76 to 78): Open
 * and Close return with rts; Prime, Control and Status go through IODone
 * (JIODone, $8FC, A1 = DCE) unless the call is immediate (noQueueBit, bit 9
 * of ioTrap).
 */
#include <Devices.h>
#include <Memory.h>
#include <Resources.h>

#include <string.h>

#include "discovery_control.h"
#include "driver.h"
#include "installation.h"
#include "mac_lowmem.h"
#include "mamba_api.h"
#include "smb_volume/smb_volume.h"
#include "trace_log.h"
#include "volume_icon.h"

enum {
    kCsKill = 1, kCsEject = 7, kCsMediaIcon = 21, kCsDriveIcon = 22, kCsAccRun = 65,
    kDCtlFlags = 0x4C00,               /* dNeedLock, dStatEnable, dCtlEnable */
    kNeedTimeFlag = 0x2000,
    kFirstFreeUnit = 12
};

__asm__(
    "    .text\n"
    "    .align 2\n"
    "    .globl mamba_drvr\n"
    "mamba_drvr:\n"
    "    .word 0x4C00\n"                  /* dNeedLock, dStatEnable, dCtlEnable */
    "    .word 0, 0, 0\n"                 /* delay, event mask, menu */
    "    .word mamba_drvr_open - mamba_drvr\n"
    "    .word mamba_drvr_prime - mamba_drvr\n"
    "    .word mamba_drvr_ctl - mamba_drvr\n"
    "    .word mamba_drvr_stat - mamba_drvr\n"
    "    .word mamba_drvr_close - mamba_drvr\n"
    "    .byte 6\n"
    "    .ascii \".Mamba\"\n"
    "    .align 2\n"
    "mamba_drvr_open:\n"
    "mamba_drvr_close:\n"
    "    moveq #0,%d0\n"
    "    rts\n"
    "mamba_drvr_prime:\n"
    "    moveq #-19,%d0\n"                /* readErr: no block to read */
    "    bra.s mamba_drvr_done\n"
    "mamba_drvr_stat:\n"
    "    movem.l %d1-%d2/%a0-%a1,-(%sp)\n"
    "    move.l %a0,-(%sp)\n"
    "    jsr mamba_driver_status\n"
    "    addq.l #4,%sp\n"
    "    movem.l (%sp)+,%d1-%d2/%a0-%a1\n"
    "    bra.s mamba_drvr_done\n"
    "mamba_drvr_ctl:\n"
    "    movem.l %d1-%d2/%a0-%a1,-(%sp)\n"
    "    move.l %a0,-(%sp)\n"
    "    jsr mamba_driver_control\n"
    "    addq.l #4,%sp\n"
    "    movem.l (%sp)+,%d1-%d2/%a0-%a1\n"
    "mamba_drvr_done:\n"
    "    btst #1,6(%a0)\n"                /* noQueueBit: immediate call */
    "    bne.s 1f\n"
    "    move.l 0x8FC,-(%sp)\n"           /* JIODone, with A1 = DCE and D0 */
    "1:  rts\n");

extern char mamba_drvr[];

/* Media icon (image, mask) followed by the "Where:" string. */
static struct {
    unsigned char icon[256];
    unsigned char where[32];
} gMediaIcon;

static DCtlHandle gDCE;
static MambaVersion gVersion;

/* Copies Pascal string src, at most avail bytes left in the resource, into
 * dst of size cap, truncated; returns the bytes it occupied in the resource. */
static long copy_pstring(unsigned char *dst, long cap, const unsigned char *src, long avail)
{
    long length;

    if (avail < 1)
        return avail;
    length = src[0];
    if (length > avail - 1)
        length = avail - 1;
    if (length > cap - 1)
        dst[0] = (unsigned char)(cap - 1);
    else
        dst[0] = (unsigned char)length;
    memcpy(dst + 1, src + 1, dst[0]);
    return 1 + length;
}

/* 'vers' layout: NumVersion (4 bytes), region code (2), short version and
 * long version as Pascal strings (Inside Macintosh: Macintosh Toolbox
 * Essentials, Finder Interface). The resource is purgeable: it is copied,
 * then released. */
void driver_record_version(void)
{
    Handle vers = Get1Resource('vers', 1);
    const unsigned char *p;
    long size, used;

    if (vers == NULL || *vers == NULL)
        return;
    size = GetHandleSize(vers);
    p = (const unsigned char *)*vers;
    if (size >= 7) {
        gVersion.major = p[0];
        gVersion.minor_bugfix = p[1];
        gVersion.stage = p[2];
        gVersion.non_release = p[3];
        gVersion.region = (int16_t)((p[4] << 8) | p[5]);
        used = 6 + copy_pstring(gVersion.short_version, sizeof(gVersion.short_version), p + 6,
                                size - 6);
        copy_pstring(gVersion.long_version, sizeof(gVersion.long_version), p + used, size - used);
    }
    ReleaseResource(vers);
}

int mamba_driver_status(char *pb)
{
    switch (read16(pb + 26)) {                              /* csCode */
    case kMambaCsTraceLog:
        write32(pb + 28, (int32_t)&gTraceLog);              /* csParam */
        return noErr;
    case kMambaCsSmbStats:
        write32(pb + 28, (int32_t)smb_volume_stats());
        return noErr;
    case kMambaCsSession:
        write32(pb + 28, (int32_t)smb_volume_session());   /* csParam */
        return noErr;
    case kMambaCsVersion:
        if (gVersion.short_version[0] == 0)
            return statusErr;                               /* no 'vers' at boot */
        write32(pb + 28, (int32_t)&gVersion);               /* csParam */
        return noErr;
    }
    return statusErr;
}

int mamba_driver_control(char *pb)
{
    switch (read16(pb + 26)) {                              /* csCode */
    case kMambaCsUninstall: {
        int unhooked;
        short err = mamba_uninstall(&unhooked);

        if (err == noErr)
            write16(pb + 28, (int16_t)unhooked);            /* csParam[0] */
        return err;
    }
    case kMambaCsConnect:                                   /* csParam: MambaConnect * */
    case kMambaCsListShares:            /* csParam: MambaConnect *, MambaShareList * */
        if (mamba_uninstalled()) {
            /* No drive left to mount on: refuse before opening a session
             * that no volume would ever close. */
            MambaConnect *request = (MambaConnect *)read32(pb + 28);

            memset(request->password, 0, sizeof(request->password));
            return nsDrvErr;
        }
        if (read16(pb + 26) == kMambaCsConnect)
            return smb_volume_connect((MambaConnect *)read32(pb + 28));
        return smb_volume_list_shares((MambaConnect *)read32(pb + 28),
                                      (MambaShareList *)read32(pb + 32));
    case kMambaCsCloseSession:
        return smb_volume_close_session();
    case kMambaCsDiscover:                                  /* csParam: MambaDiscovery * */
        return discovery_control((MambaDiscovery *)read32(pb + 28));
    case kMambaCsResetStats:
        smb_volume_reset_stats();
        return noErr;
    case kMambaCsClearTrace:
        gTraceLog.count = 0;
        gTraceLog.lost = 0;
        return noErr;
    case kCsMediaIcon:
    case kCsDriveIcon:
        write32(pb + 28, (int32_t)&gMediaIcon);             /* csParam */
        return noErr;
    case kCsKill:
        return noErr;
    case kCsEject:                                          /* IM II-215 */
        return noErr;                                       /* nothing to eject: network volume */
    case kCsAccRun:                                         /* from SystemTask */
        if (!smb_volume_release_idle_memory())
            driver_request_periodic_time(0);
        return noErr;
    }
    return controlErr;
}

void driver_request_periodic_time(int on)
{
    if (gDCE == NULL)
        return;
    (*gDCE)->dCtlDelay = 0;
    if (on)
        (*gDCE)->dCtlFlags |= kNeedTimeFlag;
    else
        (*gDCE)->dCtlFlags &= ~kNeedTimeFlag;
}

short driver_install(void)
{
    DCtlHandle *table = *(DCtlHandle **)kUTableBase;
    short count = *(short *)kUnitNtryCnt;
    short unit, refnum = 0;
    DCtlHandle h;

    memcpy(gMediaIcon.icon, kMambaIcon, sizeof(gMediaIcon.icon));
    memcpy(gMediaIcon.where, "\pMamba", 6);
    for (unit = kFirstFreeUnit; unit < count && table[unit] != NULL; unit++)
        ;
    if (unit >= count)
        return 0;
    h = (DCtlHandle)NewHandleSysClear(sizeof(DCtlEntry));
    if (h == NULL)
        return 0;
    HLock((Handle)h);
    (*h)->dCtlDriver = (void *)mamba_drvr;                  /* pointer: dRAMBased clear */
    (*h)->dCtlFlags = kDCtlFlags;
    (*h)->dCtlRefNum = (short)-(unit + 1);
    table[unit] = h;
    gDCE = h;
    if (OpenDriver("\p.Mamba", &refnum) != noErr)
        return 0;
    gTraceLog.driver = refnum;
    return refnum;
}
