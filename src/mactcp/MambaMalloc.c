/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * malloc et compagnie (dont les variantes réentrantes de newlib, appelées par
 * asiprintf ou strdup) détournés vers l'arena de Mamba : aucun appel au
 * Memory Manager une fois l'arena prête. Le code résident l'initialise lui-
 * même au démarrage ; à défaut, une application la prend à la première
 * allocation dans sa zone (kLazyArena octets). Le code résident est compilé
 * avec MAMBA_ARENA_NO_LAZY : sans arena, malloc rend NULL, sans jamais
 * appeler le Memory Manager.
 */
#include <Memory.h>

#include <reent.h>
#include <stddef.h>

#include "MambaArena.h"

enum { kLazyArena = 256 * 1024L };

static int ready(void)
{
#ifdef MAMBA_ARENA_NO_LAZY
    return mamba_arena_ready();
#else
    if (!mamba_arena_ready()) {
        void *mem = NewPtr(kLazyArena);

        if (mem == NULL || !mamba_arena_init(mem, kLazyArena))
            return 0;
    }
    return 1;
#endif
}

void *malloc(size_t n) { return ready() ? mamba_arena_alloc(n) : NULL; }
void free(void *p) { mamba_arena_free(p); }
void *realloc(void *p, size_t n) { return ready() ? mamba_arena_realloc(p, n) : NULL; }
void *calloc(size_t c, size_t n) { return ready() ? mamba_arena_calloc(c, n) : NULL; }

void *_malloc_r(struct _reent *r, size_t n) { (void)r; return malloc(n); }
void _free_r(struct _reent *r, void *p) { (void)r; free(p); }
void *_realloc_r(struct _reent *r, void *p, size_t n) { (void)r; return realloc(p, n); }
void *_calloc_r(struct _reent *r, size_t c, size_t n) { (void)r; return calloc(c, n); }
