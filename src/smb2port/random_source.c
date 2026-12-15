/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Random source for libsmb2 (random_source.h). A classic Macintosh has no
 * random generator: the pool gathers what varies from one moment to the
 * next (Ticks, Time, the mouse position, the counters of the VIA's two
 * timers, which run at 783 kHz) at every call and at every network
 * receive, and each output is the SHA-256 of the pool and a counter, fed
 * back into the pool. This is a best effort, not a cryptographic generator:
 * at the first connection after startup, the pool holds little more than
 * the time of startup and the timers.
 *
 * With SMB 2.1 and NTLMSSP as Mamba uses them, libsmb2 draws only the
 * client challenge of NTLMv2 and the client GUID; the session key is not
 * exchanged (no NTLMSSP_NEGOTIATE_KEY_EXCH), so the signing key does not
 * depend on these bytes.
 */
#include <stdint.h>
#include <string.h>

#include "sha.h"
#include "random_source.h"

/* Low-memory globals (Inside Macintosh) and VIA registers. Reading the
 * high byte of a timer counter does not clear its interrupt flag, unlike
 * the low byte, so the Time Manager and the Sound Driver are undisturbed. */
enum {
    kTicks = 0x16A,
    kVIA = 0x1D4,
    kTime = 0x20C,
    kRawMouse = 0x82C,
    kViaT1CounterHigh = 0x0A00,         /* register 5, registers 512 bytes apart */
    kViaT2CounterHigh = 0x1200          /* register 9 */
};

static uint8_t pool[SHA256HashSize];
static uint32_t jitter;                 /* timings gathered since the last output */
static uint32_t counter;

static uint16_t via_timers(void)
{
    volatile const uint8_t *via = *(volatile uint8_t *const *)kVIA;

    return (uint16_t)(via[kViaT1CounterHigh] << 8 | via[kViaT2CounterHigh]);
}

void mamba_random_stir(void)
{
    jitter = (jitter << 5 | jitter >> 27) ^ via_timers() ^ *(volatile uint32_t *)kTicks;
}

int mamba_random_bytes(void *buf, size_t len)
{
    uint8_t *out = buf;
    SHA256Context sha;
    uint8_t digest[SHA256HashSize];

    while (len > 0) {
        size_t n = len < sizeof(digest) ? len : sizeof(digest);
        uint32_t sample[6];

        sample[0] = *(volatile uint32_t *)kTicks;
        sample[1] = *(volatile uint32_t *)kTime;
        sample[2] = *(volatile uint32_t *)kRawMouse;
        sample[3] = via_timers();
        sample[4] = jitter;
        sample[5] = ++counter;
        SHA256Reset(&sha);
        SHA256Input(&sha, pool, sizeof(pool));
        SHA256Input(&sha, (const uint8_t *)sample, sizeof(sample));
        SHA256Result(&sha, digest);
        /* The pool takes a hash distinct from the output, so an output
         * does not reveal the next state of the pool. */
        SHA256Reset(&sha);
        SHA256Input(&sha, digest, sizeof(digest));
        SHA256Input(&sha, pool, sizeof(pool));
        SHA256Result(&sha, pool);
        memcpy(out, digest, n);
        out += n;
        len -= n;
    }
    memset(digest, 0, sizeof(digest));
    memset(&sha, 0, sizeof(sha));
    return 0;
}
