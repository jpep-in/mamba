/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * malloc and friends, including the newlib reentrant variants called by
 * asiprintf or strdup, redirected to the block allocator: no Memory Manager
 * call once the block is ready. The resident code sets the block up at boot.
 * An application without a block gets one lazily in its own heap zone
 * (kLazyBlockSize bytes). The resident code is built with
 * MAMBA_BLOCK_NO_LAZY: without a block, malloc returns NULL and never calls
 * the Memory Manager.
 */
#include <Memory.h>

#include <reent.h>
#include <stddef.h>

#include "block_allocator.h"

enum { kLazyBlockSize = 256 * 1024L };

static int block_available(void)
{
#ifdef MAMBA_BLOCK_NO_LAZY
    return mamba_block_ready();
#else
    if (!mamba_block_ready()) {
        void *mem = NewPtr(kLazyBlockSize);

        if (mem == NULL || !mamba_block_init(mem, kLazyBlockSize))
            return 0;
    }
    return 1;
#endif
}

void *malloc(size_t n) { return block_available() ? mamba_block_alloc(n) : NULL; }
void free(void *p) { mamba_block_free(p); }
void *realloc(void *p, size_t n) { return block_available() ? mamba_block_realloc(p, n) : NULL; }
void *calloc(size_t c, size_t n) { return block_available() ? mamba_block_calloc(c, n) : NULL; }

void *_malloc_r(struct _reent *r, size_t n) { (void)r; return malloc(n); }
void _free_r(struct _reent *r, void *p) { (void)r; free(p); }
void *_realloc_r(struct _reent *r, void *p, size_t n) { (void)r; return realloc(p, n); }
void *_calloc_r(struct _reent *r, size_t c, size_t n) { (void)r; return calloc(c, n); }
