/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#include <stdio.h>
#include <stdint.h>

#include "smb_format.h"

void format_seconds(char *dst, long cap, long ticks)
{
    long tenths = (ticks * 10 + 30) / 60;

    snprintf(dst, (size_t)cap, "%ld.%ld s", tenths / 10, tenths % 10);
}

void format_rate(char *dst, long cap, uint32_t bytes, uint32_t ticks)
{
    /* Tenths of KB/s: bytes * 600 / ticks / 1024, rounded. In 32 bits: the
     * 64-bit division of libgcc brings an .eh_frame section the CLX packer
     * refuses. With bytes = q * ticks + r, q * 600 / 1024 is split on the
     * low 10 bits of q, and r * 600 / ticks (< 600) is computed without
     * overflow whatever the size of ticks. */
    uint32_t q, r, part, tenths;

    if (ticks == 0) {
        snprintf(dst, (size_t)cap, "-");
        return;
    }
    q = bytes / ticks;
    r = bytes % ticks;
    part = r <= 7000000UL ? r * 600 / ticks : r / (ticks / 600);
    tenths = (q >> 10) * 600 + (((q & 1023) * 600 + part + 512) >> 10);
    snprintf(dst, (size_t)cap, "%lu.%lu KB/s", (unsigned long)(tenths / 10),
             (unsigned long)(tenths % 10));
}

void format_duration(char *dst, long cap, uint32_t ticks)
{
    unsigned long s = (unsigned long)(ticks / 60);

    if (s < 60)
        snprintf(dst, (size_t)cap, "%lu s", s);
    else if (s < 3600)
        snprintf(dst, (size_t)cap, "%lu min %lu s", s / 60, s % 60);
    else
        snprintf(dst, (size_t)cap, "%lu h %02lu min", s / 3600, s / 60 % 60);
}

void format_dialect(char *dst, long cap, uint16_t dialect)
{
    static const struct {
        uint16_t code;
        const char *name;
    } names[] = {
        { 0x0202, "SMB 2.0.2" }, { 0x0210, "SMB 2.1" }, { 0x0300, "SMB 3.0" },
        { 0x0302, "SMB 3.0.2" }, { 0x0311, "SMB 3.1.1" },
    };
    unsigned i;

    for (i = 0; i < sizeof(names) / sizeof(names[0]); i++)
        if (names[i].code == dialect) {
            snprintf(dst, (size_t)cap, "%s", names[i].name);
            return;
        }
    snprintf(dst, (size_t)cap, "0x%04X", (unsigned)dialect);
}
