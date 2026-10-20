/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Client side of the .Mamba driver (mamba_api.h): trace log, SMB client
 * statistics, uninstall and connection of the resident SMB client; plus the
 * queues where Mamba shows up (drive queue, VCB queue).
 */
#ifndef MAMBA_DRIVER_CLIENT_H
#define MAMBA_DRIVER_CLIENT_H

#include <Files.h>
#include <stdint.h>

#include "mamba_api.h"

/* NULL if the driver is missing or answers with an unknown log. */
const MambaTraceLog *mamba_trace_log(void);
const MambaSmbStats *mamba_smb_stats(void);

/* Control kMambaCsUninstall; *unhooked receives csParam[0]. */
OSErr mamba_uninstall(short *unhooked);

/* Control kMambaCsConnect to host:port and the given share, with the bench
 * test account. Returns the mount result, or kConnectFailed. */
enum { kConnectFailed = 1 };
#define kWitnessShare "temoin"
/* The next mamba_connect_share asks for unchecked reply signatures. */
void mamba_skip_next_reply_checks(void);

OSErr mamba_connect_share(uint32_t host, uint16_t port, const char *share, const char *what);

/* Control kMambaCsListShares on host:port with the bench test account;
 * returns the call's result. kMambaCsCloseSession closes the session left
 * open. */
OSErr mamba_list_shares(uint32_t host, uint16_t port, MambaShareList *list);

/* same_session of the last mamba_connect_share. */
int mamba_last_same_session(void);
OSErr mamba_close_session(void);

/* Control kMambaCsDiscover. */
OSErr mamba_discover(MambaDiscovery *request);

/* Calls logged, kept or overwritten (circular log). */
short trace_logged_calls(const MambaTraceLog *log);
/* Answer of the last call logged, always kept. */
short trace_last_answer(const MambaTraceLog *log);
void trace_dump(const MambaTraceLog *log);

int mamba_drive_present(void);
/* Volume of an external file system (non-zero vcbFSID), or NULL. */
VCB *external_vcb(void);

#endif
