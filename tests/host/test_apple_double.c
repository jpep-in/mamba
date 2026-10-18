/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Host tests of the AppleDouble header (src/extension/apple_double.c).
 * Usage: tests/host/run.sh
 */
#include <stdio.h>
#include <string.h>

#include "apple_double.h"

static int failures;

#define CHECK(cond, what)                                                     \
    do {                                                                      \
        if (!(cond)) {                                                        \
            printf("FAIL %s (line %d)\n", what, __LINE__);                    \
            failures++;                                                       \
        }                                                                     \
    } while (0)

static void put32(unsigned char *p, unsigned long v)
{
    p[0] = (unsigned char)(v >> 24);
    p[1] = (unsigned char)(v >> 16);
    p[2] = (unsigned char)(v >> 8);
    p[3] = (unsigned char)v;
}

/* Header with Finder Info (ID 9) then resource fork (ID 2), as the witness. */
static unsigned build(unsigned char *buf, unsigned long finfo_offset, unsigned long rsrc_length)
{
    memset(buf, 0, 512);
    put32(buf, 0x00051607UL);
    put32(buf + 4, 0x00020000UL);
    buf[25] = 2;
    put32(buf + 26, 9);
    put32(buf + 30, finfo_offset);
    put32(buf + 34, 32);
    put32(buf + 38, 2);
    put32(buf + 42, 0x52);
    put32(buf + 46, rsrc_length);
    if (finfo_offset + 32 <= 512)
        memcpy(buf + finfo_offset, "TEXTttxt", 8);
    return 0x52;
}

int main(void)
{
    unsigned char buf[512];
    AppleDouble ad;
    unsigned len = build(buf, 0x32, 333);

    CHECK(apple_double_parse(buf, len, &ad), "valid header");
    CHECK(ad.finder_info == buf + 0x32 && memcmp(ad.finder_info, "TEXTttxt", 8) == 0, "Finder Info");
    CHECK(ad.resource_offset == 0x52 && ad.resource_length == 333, "resource fork entry");

    build(buf, 0x32, 0);
    CHECK(apple_double_parse(buf, len, &ad) && ad.resource_length == 0, "empty resource fork");

    build(buf, 0x1000, 333);                                /* Finder Info beyond the bytes read */
    CHECK(apple_double_parse(buf, len, &ad) && ad.finder_info == NULL && ad.resource_length == 333,
          "Finder Info outside the bytes read ignored");

    build(buf, 0x32, 333);
    buf[3] = 0x00;                                          /* AppleSingle magic: refused */
    CHECK(!apple_double_parse(buf, len, &ad), "wrong magic refused");

    build(buf, 0x32, 333);
    CHECK(!apple_double_parse(buf, 20, &ad), "truncated header refused");
    CHECK(apple_double_parse(buf, 38, &ad) && ad.finder_info == NULL && ad.resource_length == 0,
          "entries beyond the bytes read ignored");

    build(buf, 0x32, 333);
    put32(buf + 42, 0xFFFFFFF0UL);                          /* offset + length wraps around */
    CHECK(apple_double_parse(buf, len, &ad) && ad.resource_length == 0, "wrapping entry ignored");

    printf("AppleDouble: %d failure(s)\n", failures);
    return failures != 0;
}
