/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * AppleDouble header ("._name" companion file): where the Finder Info and
 * the resource fork of a file are stored when the server has no named
 * streams. Format: magic $00051607, version, 16 filler bytes, entry count,
 * then entries of 12 bytes (ID, offset, length), all big-endian. Pure code,
 * tested on the host (tests/host/test_apple_double.c).
 */
#ifndef MAMBA_APPLE_DOUBLE_H
#define MAMBA_APPLE_DOUBLE_H

#include <stdint.h>

enum { kAppleDoublePrefixLength = 2 };      /* "._" */

typedef struct AppleDouble {
    const unsigned char *finder_info;       /* 16 bytes of FInfo, NULL if absent */
    uint32_t resource_offset, resource_length; /* length 0 if absent */
} AppleDouble;

/* Parses the first len bytes of an AppleDouble file; 1 if the header is
 * valid. An entry that lies outside the bytes read is ignored, except the
 * resource fork, whose data is read later. */
int apple_double_parse(const unsigned char *buf, uint32_t len, AppleDouble *out);

#endif
