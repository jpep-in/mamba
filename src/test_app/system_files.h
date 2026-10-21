/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Bench settings left in the System Folder of the throwaway disk copy by
 * scripts/snow-bench.sh and scripts/network-bench.sh.
 */
#ifndef MAMBA_SYSTEM_FILES_H
#define MAMBA_SYSTEM_FILES_H

#include <MacTypes.h>
#include <stddef.h>
#include <stdint.h>

/* File of the System Folder (sysVRefNum, a WDCB): launched by the Finder,
 * MambaTest has its own folder as default volume. */
OSErr open_system_file(ConstStr255Param name, short *ref);

/* "Mamba Host": "a.b.c.d echo_port [smb_port]" (MAMBA_HOST of the bench). */
int read_bench_host(uint32_t *host, uint16_t *echo_port, uint16_t *smb_port);

/* "Mamba Account": user, then password, one per line. The password is never
 * printed. */
int read_test_account(char *user, size_t user_size, char *password, size_t password_size);

/* "Mamba Share": name of the share mounted in connect mode, on one line;
 * returns 0 if the file is absent or the name does not fit. */
int read_bench_share(char *share, size_t size);

/* "Mamba Connect" present: connect mode for the real Finder. */
int connect_mode_requested(void);

/* "Mamba Bench" present: bench mode, timed reads on the comparison volumes. */
int bench_mode_requested(void);

/* "Mamba Loop": number of connections of the connect loop, 0 if absent. */
long connect_loop_count(void);

#endif
