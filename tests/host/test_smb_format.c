/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-2.0-or-later
 *
 * Durations and throughputs of the smb command for Clarice.
 */
#include <stdio.h>
#include <string.h>

#include "smb_format.h"

static int failures;

static void expect(const char *got, const char *want, const char *what)
{
    if (strcmp(got, want) != 0) {
        printf("FAIL %s: \"%s\", expected \"%s\"\n", what, got, want);
        failures++;
    }
}

int main(void)
{
    char s[32];

    format_seconds(s, sizeof(s), 0);
    expect(s, "0.0 s", "0 ticks");
    format_seconds(s, sizeof(s), 174);
    expect(s, "2.9 s", "174 ticks");
    format_seconds(s, sizeof(s), 3);
    expect(s, "0.1 s", "3 ticks round up to 0.05 s");
    format_seconds(s, sizeof(s), 3600);
    expect(s, "60.0 s", "one minute");

    format_rate(s, sizeof(s), 65536, 0);
    expect(s, "-", "no time");
    format_rate(s, sizeof(s), 65536, 60);
    expect(s, "64.0 KB/s", "64 KB in one second");
    format_rate(s, sizeof(s), 65536, 72);
    expect(s, "53.3 KB/s", "64 KB in 1.2 s");
    format_rate(s, sizeof(s), 22, 1);
    expect(s, "1.3 KB/s", "22 bytes in one tick");
    format_rate(s, sizeof(s), 4294967295UL, 60);
    expect(s, "4194304.0 KB/s", "4 GB, no overflow");
    format_rate(s, sizeof(s), 1, 4294967295UL);
    expect(s, "0.0 KB/s", "longest time");
    format_rate(s, sizeof(s), 104857600UL, 60);
    expect(s, "102400.0 KB/s", "100 MB in one second");
    format_rate(s, sizeof(s), 4000000000UL, 4000000000UL);
    expect(s, "0.1 KB/s", "huge remainder path");
    format_rate(s, sizeof(s), 3000, 7);
    expect(s, "25.1 KB/s", "3000 bytes in 7 ticks");

    format_duration(s, sizeof(s), 59 * 60 + 59);
    expect(s, "59 s", "under a minute");
    format_duration(s, sizeof(s), 192 * 60);
    expect(s, "3 min 12 s", "minutes");
    format_duration(s, sizeof(s), 7500UL * 60);
    expect(s, "2 h 05 min", "hours");

    format_dialect(s, sizeof(s), 0x0210);
    expect(s, "SMB 2.1", "2.1");
    format_dialect(s, sizeof(s), 0x0311);
    expect(s, "SMB 3.1.1", "3.1.1");
    format_dialect(s, sizeof(s), 0x02FF);
    expect(s, "0x02FF", "wildcard, unknown");

    printf("smb_format: %d failure(s)\n", failures);
    return failures != 0;
}
