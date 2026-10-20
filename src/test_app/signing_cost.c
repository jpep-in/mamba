/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * SMB 2.1 signing on this Macintosh: libsmb2 checks the HMAC-SHA256 of
 * every message it receives once signing is in effect (macOS file sharing
 * requires it), READ replies included. Known digests first, since the
 * block compression is in assembly (patch 0004, src/smb2port/sha256_68k.s),
 * then the time over 64 KB (docs/en/notes/sm-11-read-throughput.md).
 */
#include <Memory.h>
#include <OSUtils.h>

#include <string.h>

#define HAVE_STDINT_H 1
#define HAVE_STDLIB_H 1
#include "../../external/libsmb2/lib/sha.h"

#include "test_report.h"
#include "tests.h"

/* Expected digests, computed on the host with Python's hashlib and hmac. */
static const uint8_t kAbc[32] = {
    0xba, 0x78, 0x16, 0xbf, 0x8f, 0x01, 0xcf, 0xea, 0x41, 0x41, 0x40, 0xde, 0x5d, 0xae, 0x22, 0x23,
    0xb0, 0x03, 0x61, 0xa3, 0x96, 0x17, 0x7a, 0x9c, 0xb4, 0x10, 0xff, 0x61, 0xf2, 0x00, 0x15, 0xad
};
static const uint8_t kRfc4231Case1[32] = {    /* key 0x0b x 20, "Hi There" */
    0xb0, 0x34, 0x4c, 0x61, 0xd8, 0xdb, 0x38, 0x53, 0x5c, 0xa8, 0xaf, 0xce, 0xaf, 0x0b, 0xf1, 0x2b,
    0x88, 0x1d, 0xc2, 0x00, 0xc9, 0x83, 0x3d, 0xa7, 0x26, 0xe9, 0x37, 0x6c, 0x2e, 0x32, 0xcf, 0xf7
};
static const uint8_t kZeros64K[32] = {        /* key 1..16, 65536 zero bytes */
    0x6e, 0xf9, 0x60, 0xc2, 0xe0, 0xa9, 0x4a, 0xfb, 0x79, 0xa6, 0x93, 0x2e, 0x86, 0xe9, 0x39, 0xd6,
    0x25, 0x8a, 0xed, 0x52, 0x0a, 0xc4, 0x4e, 0x33, 0xc0, 0x03, 0xe9, 0xe2, 0x84, 0x14, 0x63, 0x26
};
static const uint8_t kOddPattern[32] = {      /* key 1..16, (i * 7 + 3) & 255 for i = 1..1000 */
    0x51, 0xff, 0x30, 0xc3, 0x93, 0xc5, 0xe9, 0x57, 0xd8, 0x13, 0x5a, 0xef, 0xb7, 0x66, 0xea, 0x95,
    0xe4, 0x98, 0xec, 0xb5, 0xbd, 0x65, 0x12, 0xe4, 0xeb, 0xc5, 0xd9, 0xeb, 0x6c, 0xdd, 0x9f, 0xcc
};

void report_signing_cost(void)
{
    static const unsigned char key[16] = { 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16 };
    static unsigned char key0b[20], pattern[1001];
    uint8_t digest[USHAMaxHashSize];
    SHA256Context sha;
    Ptr data = NewPtrClear(65536);
    long ticks, i;
    int ok;

    SHA256Reset(&sha);
    SHA256Input(&sha, (const uint8_t *)"abc", 3);
    SHA256Result(&sha, digest);
    ok = memcmp(digest, kAbc, 32) == 0;
    memset(key0b, 0x0b, sizeof(key0b));
    hmac(SHA256, (const unsigned char *)"Hi There", 8, key0b, sizeof(key0b), digest);
    ok = ok && memcmp(digest, kRfc4231Case1, 32) == 0;
    for (i = 0; i < (long)sizeof(pattern); i++)
        pattern[i] = (unsigned char)((i * 7 + 3) & 255);
    hmac(SHA256, pattern + 1, 1000, key, sizeof(key), digest);   /* odd address */
    ok = ok && memcmp(digest, kOddPattern, 32) == 0;
    if (data == NULL) {
        check(0, "signing: SHA-256 and HMAC-SHA256 digests", memFullErr);
        return;
    }
    ticks = (long)TickCount();
    hmac(SHA256, (const unsigned char *)data, 65536, key, sizeof(key), digest);
    ticks = (long)TickCount() - ticks;
    ok = ok && memcmp(digest, kZeros64K, 32) == 0;
    line("signing: HMAC-SHA256 of 65536 bytes in %ld ticks (%ld bytes/s)", ticks,
         ticks > 0 ? 65536L * 60 / ticks : 0L);
    check(ok, "signing: SHA-256 and HMAC-SHA256 digests (FIPS 180, RFC 4231, odd address)", noErr);
    DisposePtr(data);
}
