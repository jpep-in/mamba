/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Low-memory globals used by the extension (Inside Macintosh, System 6) and
 * native access to parameter block fields. The 68000 is big-endian like the
 * Toolbox structures, and every field used is word-aligned.
 */
#ifndef MAMBA_MAC_LOWMEM_H
#define MAMBA_MAC_LOWMEM_H

#include <stdint.h>

enum {
    kMemTop = 0x108,
    kStkLowPt = 0x110,
    kUTableBase = 0x11C,
    kTicks = 0x16A,
    kUnitNtryCnt = 0x1D2,
    kSysVersion = 0x15A,               /* system file version, $0700 for 7.0 */
    kTime = 0x20C,
    kDrvQHdr = 0x308,
    kFCBSPtr = 0x34E,
    kVCBQHdr = 0x356,
    kFSBusy = 0x360,
    kFSQHead = 0x362,
    kFSQTail = 0x366,
    kWDCBsPtr = 0x372,
    kReqstVol = 0x3EE,
    kToExtFS = 0x3F2,
    kFSFCBLen = 0x3F6
};

static inline int16_t read16(const char *p) { return *(const int16_t *)p; }
static inline int32_t read32(const char *p) { return *(const int32_t *)p; }
static inline void write16(char *p, int16_t v) { *(int16_t *)p = v; }
static inline void write32(char *p, int32_t v) { *(int32_t *)p = v; }

static inline uint32_t lowmem_ticks(void) { return *(volatile uint32_t *)kTicks; }
static inline uint32_t lowmem_time(void) { return *(volatile uint32_t *)kTime; }
static inline uint16_t lowmem_system_version(void) { return *(volatile uint16_t *)kSysVersion; }

#endif
