/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Test report on the modem port (.AOut): one text line per result, read by
 * the bench scripts. A check prints "PASS" or "FAIL" with its description.
 */
#ifndef MAMBA_TEST_REPORT_H
#define MAMBA_TEST_REPORT_H

#include <MacTypes.h>

/* Opens .AOut; without it the report is silently discarded. */
void report_open(void);

void line(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
void check(int ok, const char *what, OSErr err);
void report_summary(const char *scope);

/* Pascal and C strings. */
void p2c(char *dst, const unsigned char *src, int max);
void c2p(unsigned char *dst, const char *src);

/* System heap size, total free space and largest free block (an INIT or a
 * driver needs its nonrelocatable blocks in one piece). */
void report_system_heap(const char *when);

/* POSIX cksum(1) CRC, as in experiments/libsmb2. */
unsigned long cksum_update(unsigned long crc, const unsigned char *p, long n);
unsigned long cksum_final(unsigned long crc, unsigned long length);

#endif
