/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Cost of SMB 2.1 signing on this Macintosh: libsmb2 checks the HMAC-SHA256
 * of every message it receives once signing is in effect (macOS file
 * sharing requires it), READ replies included. Measured on 64 KB with
 * libsmb2's own code (docs/en/notes/sm-11-read-throughput.md).
 */
#include <Memory.h>
#include <OSUtils.h>

#define HAVE_STDINT_H 1
#define HAVE_STDLIB_H 1
#include "../../external/libsmb2/lib/sha.h"

#include "test_report.h"
#include "tests.h"

void report_signing_cost(void)
{
    static const unsigned char key[16] = { 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16 };
    uint8_t digest[USHAMaxHashSize];
    Ptr data = NewPtrClear(65536);
    long ticks;

    if (data == NULL)
        return;
    ticks = (long)TickCount();
    hmac(SHA256, (const unsigned char *)data, 65536, key, sizeof(key), digest);
    ticks = (long)TickCount() - ticks;
    line("signing: HMAC-SHA256 of 65536 bytes in %ld ticks (%ld bytes/s)", ticks,
         ticks > 0 ? 65536L * 60 / ticks : 0L);
    DisposePtr(data);
}
