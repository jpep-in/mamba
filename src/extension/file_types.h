/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Macintosh type and creator from the extension of a name, for files
 * without Finder Info (non-HFS share, file from a modern system). Basilisk
 * II table (see file_types.c). Pure code, tested on the host
 * (tests/host/test_file_types.c).
 */
#ifndef MAMBA_FILE_TYPES_H
#define MAMBA_FILE_TYPES_H

/* Writes type then creator (8 bytes) to finfo and returns 1 if the
 * extension of name (UTF-8 or ASCII, NUL-terminated) is known; 0 otherwise. */
int mamba_file_type(const char *name, unsigned char finfo[8]);

#endif
