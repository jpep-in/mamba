/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-2.0-or-later
 *
 * Durations and throughputs as text, in integers: no floating point on the
 * 68000. Pure functions, tested on the host (tests/host/test_smb_format.c).
 */
#ifndef SMB_FORMAT_H
#define SMB_FORMAT_H

#include <stdint.h>

/* A duration in ticks (1/60 s) as seconds with one decimal, "2.9 s". */
void format_seconds(char *dst, long cap, long ticks);

/* bytes in ticks as kilobytes (1024 bytes) per second with one decimal,
 * "53.3 KB/s", rounded; "-" for 0 ticks, too short to measure. */
void format_rate(char *dst, long cap, uint32_t bytes, uint32_t ticks);

/* A long duration in ticks, to the second: "12 s", "3 min 12 s",
 * "2 h 05 min". */
void format_duration(char *dst, long cap, uint32_t ticks);

/* A negotiated SMB dialect, "SMB 2.1" for 0x0210; hexadecimal if unknown. */
void format_dialect(char *dst, long cap, uint16_t dialect);

#endif
