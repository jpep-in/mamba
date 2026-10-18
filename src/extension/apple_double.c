/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * AppleDouble header (see apple_double.h).
 */
#include <string.h>

#include "apple_double.h"

enum {
    kMagic = 0x00051607UL,
    kHeaderSize = 26,                       /* magic, version, filler, count */
    kEntrySize = 12,
    kResourceForkID = 2,
    kFinderInfoID = 9,
    kFinderInfoSize = 16                    /* FInfo; FXInfo follows */
};

static uint32_t be32(const unsigned char *p)
{
    return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
}

int apple_double_parse(const unsigned char *buf, uint32_t len, AppleDouble *out)
{
    uint32_t count, i;

    memset(out, 0, sizeof(*out));
    if (len < kHeaderSize || be32(buf) != kMagic)
        return 0;
    count = (uint32_t)buf[24] << 8 | buf[25];
    for (i = 0; i < count && kHeaderSize + (i + 1) * kEntrySize <= len; i++) {
        const unsigned char *entry = buf + kHeaderSize + i * kEntrySize;
        uint32_t id = be32(entry), offset = be32(entry + 4), length = be32(entry + 8);

        if (id == kFinderInfoID && length >= kFinderInfoSize && offset <= len &&
            len - offset >= kFinderInfoSize)
            out->finder_info = buf + offset;
        else if (id == kResourceForkID && offset + length >= offset) {   /* no wrap-around */
            out->resource_offset = offset;
            out->resource_length = length;
        }
    }
    return 1;
}
