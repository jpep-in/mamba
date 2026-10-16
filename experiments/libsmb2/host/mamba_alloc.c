/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Allocateur instrumenté pour la mesure hôte de libsmb2. Chaque bloc porte un
 * en-tête avec sa taille demandée ; les volumes rapportés sont les octets
 * demandés, sans le surcoût d'un futur allocateur 68000.
 *
 * MAMBA_ALLOC_LIMIT=<octets> refuse toute allocation qui porterait le volume
 * vivant au-delà de la limite, pour observer le comportement sous budget.
 */
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "mamba_alloc.h"

#define MAGIC 0x4d414d42u /* 'MAMB' */
#define NBUCKETS 13       /* <=16 o ... <=64 Kio, puis au-delà */

struct header {
    size_t size;
    uint32_t magic;
    uint32_t pad;
};

struct counters {
    unsigned long allocs, frees, refused;
    unsigned long long bytes;
};

static struct counters total, phase;
static size_t live_bytes, peak_bytes, phase_peak_bytes, limit_bytes, largest;
static long live_blocks, peak_blocks, phase_peak_blocks;
static unsigned long buckets[NBUCKETS + 1];
static const char *phase_name;
static int limit_read;

static void note_alloc(size_t size)
{
    size_t b = 16;
    int i = 0;

    total.allocs++; phase.allocs++;
    total.bytes += size; phase.bytes += size;
    live_bytes += size; live_blocks++;
    if (size > largest) largest = size;
    if (live_bytes > peak_bytes) peak_bytes = live_bytes;
    if (live_blocks > peak_blocks) peak_blocks = live_blocks;
    if (live_bytes > phase_peak_bytes) phase_peak_bytes = live_bytes;
    if (live_blocks > phase_peak_blocks) phase_peak_blocks = live_blocks;
    while (i < NBUCKETS && size > b) { b <<= 1; i++; }
    buckets[i]++;
}

static int over_limit(size_t size)
{
    if (!limit_read) {
        const char *s = getenv("MAMBA_ALLOC_LIMIT");
        limit_bytes = s ? (size_t)strtoul(s, NULL, 10) : 0;
        limit_read = 1;
    }
    if (limit_bytes && live_bytes + size > limit_bytes) {
        total.refused++; phase.refused++;
        return 1;
    }
    return 0;
}

static struct header *header_of(void *ptr)
{
    struct header *h = (struct header *)ptr - 1;
    if (h->magic != MAGIC) {
        fprintf(stderr, "mamba_alloc : bloc inconnu %p (libération d'une mémoire non comptée)\n", ptr);
        abort();
    }
    return h;
}

void *mamba_malloc(size_t size)
{
    struct header *h;

    if (over_limit(size) || size > SIZE_MAX - sizeof(*h)) return NULL;
    h = malloc(sizeof(*h) + size);
    if (h == NULL) return NULL;
    h->size = size;
    h->magic = MAGIC;
    note_alloc(size);
    return h + 1;
}

void *mamba_calloc(size_t count, size_t size)
{
    void *p;

    if (size && count > SIZE_MAX / size) return NULL;
    p = mamba_malloc(count * size);
    if (p) memset(p, 0, count * size);
    return p;
}

void mamba_free(void *ptr)
{
    struct header *h;

    if (ptr == NULL) return;
    h = header_of(ptr);
    total.frees++; phase.frees++;
    live_bytes -= h->size;
    live_blocks--;
    h->magic = 0;
    free(h);
}

void *mamba_realloc(void *ptr, size_t size)
{
    void *p;
    size_t old;

    if (ptr == NULL) return mamba_malloc(size);
    if (size == 0) { mamba_free(ptr); return NULL; }
    old = header_of(ptr)->size;
    p = mamba_malloc(size);
    if (p == NULL) return NULL;
    memcpy(p, ptr, old < size ? old : size);
    mamba_free(ptr);
    return p;
}

char *mamba_strdup(const char *s)
{
    size_t n = strlen(s) + 1;
    char *p = mamba_malloc(n);
    if (p) memcpy(p, s, n);
    return p;
}

int mamba_vasprintf(char **strp, const char *fmt, va_list ap)
{
    va_list aq;
    int n;

    va_copy(aq, ap);
    n = vsnprintf(NULL, 0, fmt, aq);
    va_end(aq);
    *strp = NULL;
    if (n < 0) return -1;
    *strp = mamba_malloc((size_t)n + 1);
    if (*strp == NULL) return -1;
    return vsnprintf(*strp, (size_t)n + 1, fmt, ap);
}

int mamba_asprintf(char **strp, const char *fmt, ...)
{
    va_list ap;
    int n;

    va_start(ap, fmt);
    n = mamba_vasprintf(strp, fmt, ap);
    va_end(ap);
    return n;
}

void mamba_alloc_phase_begin(const char *name)
{
    memset(&phase, 0, sizeof(phase));
    phase_name = name;
    phase_peak_bytes = live_bytes;
    phase_peak_blocks = live_blocks;
}

void mamba_alloc_phase_end(void)
{
    static int header_done;

    if (!header_done) {
        printf("%-12s %7s %7s %10s %10s %7s %10s %7s %6s\n", "phase", "allocs", "frees",
               "octets", "pic_oct", "pic_blk", "vif_oct", "vif_blk", "refus");
        header_done = 1;
    }
    printf("%-12s %7lu %7lu %10llu %10zu %7ld %10zu %7ld %6lu\n", phase_name, phase.allocs,
           phase.frees, phase.bytes, phase_peak_bytes, phase_peak_blocks, live_bytes,
           live_blocks, phase.refused);
}

void mamba_alloc_report(void)
{
    size_t b = 16;
    int i;

    printf("\nTotal : %lu allocations, %lu libérations, %llu octets demandés, %lu refus\n",
           total.allocs, total.frees, total.bytes, total.refused);
    printf("Pic : %zu octets en %ld blocs ; plus grand bloc : %zu octets\n",
           peak_bytes, peak_blocks, largest);
    printf("Restant après destruction : %zu octets en %ld blocs\n", live_bytes, live_blocks);
    printf("Tailles demandées :");
    for (i = 0; i < NBUCKETS; i++, b <<= 1)
        if (buckets[i]) printf(" <=%zu:%lu", b, buckets[i]);
    if (buckets[NBUCKETS]) printf(" >%zu:%lu", b >> 1, buckets[NBUCKETS]);
    printf("\n");
}

long mamba_alloc_live_blocks(void)
{
    return live_blocks;
}
