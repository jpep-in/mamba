/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * RAM volume "Mamba", diagnostic profile only: the smallest complete
 * external file system, served from memory, used to establish the File
 * Manager contract (M1, M2). It holds a tree of witness files and folders,
 * and accepts writes into allocation blocks reserved at boot.
 */
#ifndef MAMBA_RAM_VOLUME_H
#define MAMBA_RAM_VOLUME_H

/* Reserves the allocation blocks and seeds the tree; 0 on failure. */
int ram_volume_init(void);

/* Registers the volume's drive (dQFSID 'MM', driver .Mamba). */
void ram_volume_add_drive(short drive, short driver_refnum);
void ram_volume_remove_drive(void);

/* PBMountVol on the drive, outside the hook; returns its result. */
short ram_volume_mount_at_boot(void);
int ram_volume_mounted(void);

/* Called by the hook: 1 if the request is for this volume (or its
 * MountVol); *result then holds the answer, and *defer is set when the
 * CmdDone of an asynchronous call must be deferred. */
int ram_volume_handles(long d0, char *pb, long d1, char *wdcb, short *result, int *defer);

#endif
