/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Build profiles. MambaTrace (diagnostics) adds the RAM volume and a large
 * trace log. Mamba (production, MAMBA_PRODUCTION) has no RAM volume and a
 * smaller private stack and libsmb2 block. Branches guarded by
 * kRamVolumeEnabled disappear at compile time, and --gc-sections removes
 * the code they called.
 */
#ifndef MAMBA_BUILD_PROFILE_H
#define MAMBA_BUILD_PROFILE_H

#ifdef MAMBA_PRODUCTION
enum { kRamVolumeEnabled = 0 };
#define kSmbBlockSize (112 * 1024L)    /* measured peak: 73 KB with AAPL, 98 KB without */
#define kSmbStackSize (12 * 1024L)     /* 2.3 KB used (note MF-01) */
#else
enum { kRamVolumeEnabled = 1 };
#define kSmbBlockSize (128 * 1024L)
#define kSmbStackSize (32 * 1024L)
#endif

#endif
