/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * malloc et compagnie (dont les variantes réentrantes de newlib, appelées par
 * asiprintf ou strdup) détournés vers le bloc de Mamba : aucun appel au
 * Memory Manager une fois le bloc prêt. Le code résident l'initialise lui-
 * même au démarrage ; à défaut, une application la prend à la première
 * allocation dans sa zone (kLazyBlock octets). Le code résident est compilé
 * avec MAMBA_BLOCK_NO_LAZY : sans bloc, malloc rend NULL, sans jamais
 * appeler le Memory Manager.
 */
#include <Memory.h>

#include <reent.h>
#include <stddef.h>

#include "MambaBlock.h"

enum { kLazyBlock = 256 * 1024L };

static int ready(void)
{
#ifdef MAMBA_BLOCK_NO_LAZY
    return mamba_block_ready();
#else
    if (!mamba_block_ready()) {
        void *mem = NewPtr(kLazyBlock);

        if (mem == NULL || !mamba_block_init(mem, kLazyBlock))
            return 0;
    }
    return 1;
#endif
}

void *malloc(size_t n) { return ready() ? mamba_block_alloc(n) : NULL; }
void free(void *p) { mamba_block_free(p); }
void *realloc(void *p, size_t n) { return ready() ? mamba_block_realloc(p, n) : NULL; }
void *calloc(size_t c, size_t n) { return ready() ? mamba_block_calloc(c, n) : NULL; }

void *_malloc_r(struct _reent *r, size_t n) { (void)r; return malloc(n); }
void _free_r(struct _reent *r, void *p) { (void)r; free(p); }
void *_realloc_r(struct _reent *r, void *p, size_t n) { (void)r; return realloc(p, n); }
void *_calloc_r(struct _reent *r, size_t c, size_t n) { (void)r; return calloc(c, n); }
