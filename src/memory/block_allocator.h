/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Block allocator: sub-allocates one fixed nonrelocatable block without
 * calling the Memory Manager after initialisation. First fit, free neighbours
 * coalesced, 4-byte alignment. Pure code, tested on the host
 * (tests/host/test_block_allocator.c). No locking: the caller guarantees a
 * single allocation at a time.
 */
#ifndef MAMBA_BLOCK_ALLOCATOR_H
#define MAMBA_BLOCK_ALLOCATOR_H

#include <stddef.h>
#include <stdint.h>

typedef struct MambaBlockStats {
    size_t size;            /* bytes managed */
    size_t used;            /* bytes allocated, headers included */
    size_t peak;            /* highest value of used */
    size_t largest_free;    /* largest free run (updated by mamba_block_check) */
    unsigned long allocs, frees, failures;
} MambaBlockStats;

/* Manages [mem, mem + size); returns 0 if the area is too small. */
int mamba_block_init(void *mem, size_t size);
int mamba_block_ready(void);
/* Forgets the area (the caller then disposes of it); malloc returns NULL. */
void mamba_block_reset(void);

void *mamba_block_alloc(size_t n);
void mamba_block_free(void *p);
void *mamba_block_realloc(void *p, size_t n);
void *mamba_block_calloc(size_t count, size_t n);

/* Walks the block, checks its consistency (0 if sound) and updates
 * largest_free. */
int mamba_block_check(void);
const MambaBlockStats *mamba_block_stats(void);

#endif
