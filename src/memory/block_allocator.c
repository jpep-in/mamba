/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Block allocator (see block_allocator.h).
 *
 * Every chunk starts with a 4-byte header: the chunk size (header included,
 * multiple of 4) with bit 0 set when allocated. Chunks follow each other up
 * to the end of the block. Allocation walks the chunks from the start,
 * coalesces consecutive free chunks on the way and splits the first one that
 * is large enough.
 */
#include <string.h>

#include "block_allocator.h"

enum { kHeader = 4, kAlign = 4, kMinChunk = 16 };

static unsigned char *gBase;
static size_t gSize;
static MambaBlockStats gStats;

static uint32_t header(const unsigned char *c) { return *(const uint32_t *)c; }
static void set_header(unsigned char *c, uint32_t v) { *(uint32_t *)c = v; }
static size_t chunk_size(const unsigned char *c) { return header(c) & ~(uint32_t)3; }
static int chunk_used(const unsigned char *c) { return (header(c) & 1) != 0; }

int mamba_block_init(void *mem, size_t size)
{
    size_t skip = (size_t)(-(uintptr_t)mem & (kAlign - 1));

    if (mem == NULL || size < skip + kMinChunk)
        return 0;
    gBase = (unsigned char *)mem + skip;
    gSize = (size - skip) & ~(size_t)(kAlign - 1);
    set_header(gBase, (uint32_t)gSize);
    memset(&gStats, 0, sizeof(gStats));
    gStats.size = gSize;
    return 1;
}

int mamba_block_ready(void)
{
    return gBase != NULL;
}

void mamba_block_reset(void)
{
    gBase = NULL;
    gSize = 0;
    memset(&gStats, 0, sizeof(gStats));
}

void *mamba_block_alloc(size_t n)
{
    size_t need = (n + kHeader + kAlign - 1) & ~(size_t)(kAlign - 1);
    unsigned char *c, *end = gBase + gSize;

    if (gBase == NULL || n == 0 || n > gSize)
        goto fail;
    if (need < kMinChunk)
        need = kMinChunk;
    for (c = gBase; c < end; c += chunk_size(c)) {
        if (chunk_used(c))
            continue;
        while (c + chunk_size(c) < end && !chunk_used(c + chunk_size(c)))
            set_header(c, (uint32_t)(chunk_size(c) + chunk_size(c + chunk_size(c))));
        if (chunk_size(c) < need)
            continue;
        if (chunk_size(c) - need >= kMinChunk) {            /* split */
            set_header(c + need, (uint32_t)(chunk_size(c) - need));
            set_header(c, (uint32_t)need | 1);
        } else {
            set_header(c, header(c) | 1);
        }
        gStats.used += chunk_size(c);
        if (gStats.used > gStats.peak)
            gStats.peak = gStats.used;
        gStats.allocs++;
        return c + kHeader;
    }
fail:
    gStats.failures++;
    return NULL;
}

void mamba_block_free(void *p)
{
    unsigned char *c;

    if (p == NULL)
        return;
    c = (unsigned char *)p - kHeader;
    if (c < gBase || c >= gBase + gSize || !chunk_used(c))
        return;                                         /* foreign pointer or double free */
    gStats.used -= chunk_size(c);
    gStats.frees++;
    set_header(c, header(c) & ~(uint32_t)1);
}

void *mamba_block_realloc(void *p, size_t n)
{
    unsigned char *q;
    size_t have;

    if (p == NULL)
        return mamba_block_alloc(n);
    if (n == 0) {
        mamba_block_free(p);
        return NULL;
    }
    have = chunk_size((unsigned char *)p - kHeader) - kHeader;
    if (n <= have)
        return p;
    if ((q = mamba_block_alloc(n)) == NULL)
        return NULL;
    memcpy(q, p, have);
    mamba_block_free(p);
    return q;
}

void *mamba_block_calloc(size_t count, size_t n)
{
    void *p;

    if (n != 0 && count > (size_t)-1 / n)
        return NULL;
    if ((p = mamba_block_alloc(count * n)) != NULL)
        memset(p, 0, count * n);
    return p;
}

int mamba_block_check(void)
{
    unsigned char *c = gBase, *end = gBase + gSize;
    size_t used = 0, largest = 0, run = 0;

    if (gBase == NULL)
        return -1;
    while (c < end) {
        size_t s = chunk_size(c);

        if (s < kMinChunk || (s & (kAlign - 1)) != 0 || c + s > end)
            return -2;                                  /* broken chain */
        if (chunk_used(c)) {
            used += s;
            run = 0;
        } else {
            run += s;
            if (run > largest)
                largest = run;
        }
        c += s;
    }
    if (used != gStats.used)
        return -3;
    gStats.largest_free = largest > kHeader ? largest - kHeader : 0;
    return 0;
}

const MambaBlockStats *mamba_block_stats(void)
{
    return &gStats;
}
