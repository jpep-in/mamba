/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Synthesized Desktop file. The System 6 Finder wants a "Desktop" file at
 * the root of every volume; on a locked volume it cannot create one. Both
 * volumes serve an invisible Desktop (type FNDR, creator ERIK) whose
 * resource fork holds 'STR ' 0 = "Finder 1.0" (IM I-128).
 */
#ifndef MAMBA_DESKTOP_FILE_H
#define MAMBA_DESKTOP_FILE_H

enum { kDesktopResourceSize = 322 };

const unsigned char *desktop_resource_fork(void);

#endif
