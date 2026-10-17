/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Synthesized Desktop resource fork (see desktop_file.h).
 */
#include "desktop_file.h"

/* Header (data at 256, map at 272, 16 and 50 bytes long), data, map. */
static const unsigned char kDesktopResource[kDesktopResourceSize] = {
    [0] = 0, 0, 1, 0,  0, 0, 1, 16,  0, 0, 0, 16,  0, 0, 0, 50,
    [256] = 0, 0, 0, 11,  10, 'F', 'i', 'n', 'd', 'e', 'r', ' ', '1', '.', '0',
    [272] = 0, 0, 1, 0,  0, 0, 1, 16,  0, 0, 0, 16,  0, 0, 0, 50, /* copy of the header */
    [288] = 0, 0, 0, 0,  0, 0,  0, 0,  0, 28,  0, 50,  /* handle, file, attributes, lists */
    [300] = 0, 0,                                         /* one type */
    [302] = 'S', 'T', 'R', ' ',  0, 0,  0, 10,            /* 'STR ', one resource, references */
    [310] = 0, 0,  0xFF, 0xFF,  0, 0, 0, 0,  0, 0, 0, 0,  /* id 0, no name, data at 0 */
};

const unsigned char *desktop_resource_fork(void)
{
    return kDesktopResource;
}
