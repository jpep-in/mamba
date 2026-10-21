/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Test groups run by main, in this order: network first, since the RAM
 * volume tests end with the uninstall of MambaTrace.
 */
#ifndef MAMBA_TESTS_H
#define MAMBA_TESTS_H

#include <MacTypes.h>
#include <stdint.h>

/* MacTCP transport against scripts/test-servers.py, then the SMB tests if
 * the bench gives an SMB port. */
void test_network(void);

/* Time of an HMAC-SHA256 over 64 KB, as SMB 2.1 signing computes it. */
void report_signing_cost(void);

/* SMB2 NEGOTIATE by hand, without libsmb2. */
void test_smb_negotiate(uint32_t host, uint16_t port, Ptr receive_buffer);
/* Full libsmb2 session inside the application. */
void test_smb_session(uint32_t host, uint16_t port);
/* Resident SMB client of the extension: connect, mount; with
 * run_volume_tests, the volume tests then the resilience tests. */
void test_resident_smb(uint32_t host, uint16_t port, const char *share, int run_volume_tests);
/* SMB volume (-78) through ordinary File Manager calls; ends unmounted. */
void test_smb_volume(void);
/* Release after disconnection, reconnection, network loss. */
void test_smb_resilience(uint32_t host, uint16_t port);
/* count connections of the resident client, each followed by unmount and
 * release: intermittent connection failures. */
void test_connect_loop(uint32_t host, uint16_t port, const char *share, long count);
/* Shares that keep Macintosh metadata otherwise: named streams without
 * AAPL ("temoin-flux"), AppleDouble files ("temoin-ad"). */
void test_metadata_shares(uint32_t host, uint16_t port);
void test_share_list(uint32_t host, uint16_t port);
void test_discovery(uint32_t host);

void test_ram_volume(void);

/* Bench mode: SMB share "banc" mounted, then the same timed reads on every
 * volume holding the comparison files (AppleShare and SMB). */
void run_bench_mode(void);

#endif
