/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Sous-allocation du bloc de Mamba (voir MambaBlock.h).
 *
 * Chaque bloc commence par un en-tête de 4 octets : taille totale du bloc
 * (en-tête compris, multiple de 4) et bit 0 à 1 si le bloc est alloué. Les
 * blocs se suivent sans trou jusqu'à la fin du bloc. L'allocation
 * parcourt les blocs depuis le début, fusionne au passage les blocs libres
 * consécutifs et découpe le premier assez grand.
 */
#include <string.h>

#include "MambaBlock.h"

enum { kHeader = 4, kAlign = 4, kMinBlock = 16 };

static unsigned char *gBase;
static size_t gSize;
static MambaBlockStats gStats;

static uint32_t hdr(const unsigned char *b) { return *(const uint32_t *)b; }
static void set_hdr(unsigned char *b, uint32_t v) { *(uint32_t *)b = v; }
static size_t bsize(const unsigned char *b) { return hdr(b) & ~(uint32_t)3; }
static int bused(const unsigned char *b) { return (hdr(b) & 1) != 0; }

int mamba_block_init(void *mem, size_t size)
{
    size_t skip = (size_t)(-(uintptr_t)mem & (kAlign - 1));

    if (mem == NULL || size < skip + kMinBlock)
        return 0;
    gBase = (unsigned char *)mem + skip;
    gSize = (size - skip) & ~(size_t)(kAlign - 1);
    set_hdr(gBase, (uint32_t)gSize);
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
    unsigned char *b, *end = gBase + gSize;

    if (gBase == NULL || n == 0 || n > gSize)
        goto fail;
    if (need < kMinBlock)
        need = kMinBlock;
    for (b = gBase; b < end; b += bsize(b)) {
        if (bused(b))
            continue;
        /* Fusion des blocs libres qui suivent. */
        while (b + bsize(b) < end && !bused(b + bsize(b)))
            set_hdr(b, (uint32_t)(bsize(b) + bsize(b + bsize(b))));
        if (bsize(b) < need)
            continue;
        if (bsize(b) - need >= kMinBlock) {             /* découpe */
            set_hdr(b + need, (uint32_t)(bsize(b) - need));
            set_hdr(b, (uint32_t)need | 1);
        } else {
            set_hdr(b, hdr(b) | 1);
        }
        gStats.used += bsize(b);
        if (gStats.used > gStats.peak)
            gStats.peak = gStats.used;
        gStats.allocs++;
        return b + kHeader;
    }
fail:
    gStats.failures++;
    return NULL;
}

void mamba_block_free(void *p)
{
    unsigned char *b;

    if (p == NULL)
        return;
    b = (unsigned char *)p - kHeader;
    if (b < gBase || b >= gBase + gSize || !bused(b))
        return;                                         /* pointeur étranger ou double libération */
    gStats.used -= bsize(b);
    gStats.frees++;
    set_hdr(b, hdr(b) & ~(uint32_t)1);
}

void *mamba_block_realloc(void *p, size_t n)
{
    unsigned char *b, *q;
    size_t have;

    if (p == NULL)
        return mamba_block_alloc(n);
    if (n == 0) {
        mamba_block_free(p);
        return NULL;
    }
    b = (unsigned char *)p - kHeader;
    have = bsize(b) - kHeader;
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
    unsigned char *b = gBase, *end = gBase + gSize;
    size_t used = 0, largest = 0, run = 0;

    if (gBase == NULL)
        return -1;
    while (b < end) {
        size_t s = bsize(b);

        if (s < kMinBlock || (s & (kAlign - 1)) != 0 || b + s > end)
            return -2;                                  /* chaînage rompu */
        if (bused(b)) {
            used += s;
            run = 0;
        } else {
            run += s;                                   /* blocs libres consécutifs */
            if (run > largest)
                largest = run;
        }
        b += s;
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
