/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Read-only volume served over SMB by the resident client
 * (docs/en/notes/sm-01-smb-client-placement.md, option C): libsmb2 runs on a private stack
 * and allocates from its own block; every wait is a bounded pump of MacTCP
 * and libsmb2 inside the hook.
 */
#ifndef MAMBA_SMB_VOLUME_H
#define MAMBA_SMB_VOLUME_H

#include "../mamba_api.h"

/* Reserves the libsmb2 block and the private stack in the system heap; 0 on
 * failure. Application context only (boot, or a connection request). */
int smb_volume_reserve_memory(long block_size, long stack_size);

/* At startup: keeps room in the system heap for MacTCP's first opening. */
void smb_volume_reserve_mactcp(void);

/* Opens MacTCP with the room kept for it; application context. */
void smb_volume_open_mactcp(void);

/* accRun of the .Mamba driver (SystemTask, application context): gives the
 * block and the private stack back to the system heap after a disconnect.
 * Returns 1 while more time is needed. */
int smb_volume_release_idle_memory(void);

/* Registers the volume's drive (dQFSID 'MM', driver .Mamba). */
void smb_volume_add_drive(short drive, short driver_refnum);
void smb_volume_remove_drive(void);

/* Connects to the share (Control kMambaCsConnect), from an application,
 * then mounts the volume on its drive. */
short smb_volume_connect(MambaConnect *request);

/* Session on IPC$ and list of the disk shares, left open for the connect
 * that follows; closed by smb_volume_close_session if no share is chosen.
 * Application context (driver Control). */
short smb_volume_list_shares(MambaConnect *request, MambaShareList *list);
short smb_volume_close_session(void);
int smb_volume_mounted(void);

/* Called by the hook: 1 if the request is for this volume (or its
 * MountVol); *result then holds the answer. wdcb: the WDCB of GetVolInfo,
 * if any. */
int smb_volume_handles(long d0, char *pb, long d1, char *wdcb, short *result);

/* Statistics (Status kMambaCsSmbStats); the stack high-water mark is
 * measured by the call, by looking for the pattern laid down at reserve. */
const MambaSmbStats *smb_volume_stats(void);

/* Session and last transfer (Status kMambaCsSession). */
const MambaSession *smb_volume_session(void);

/* Control kMambaCsResetStats: counters and last transfer back to zero;
 * peaks, state and configuration kept. */
void smb_volume_reset_stats(void);

#endif
