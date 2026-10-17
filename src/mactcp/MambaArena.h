/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Arène d'allocation de Mamba : un bloc fixe, découpé à la demande, sans
 * appel au Memory Manager après l'initialisation. Premier ajustement, blocs
 * libres fusionnés avec leurs voisins, alignement sur 4 octets. Code pur,
 * testé sur l'hôte (tests/hote/test_arena.c). Pas de verrou : l'appelant
 * garantit qu'une seule allocation est en cours à la fois.
 */
#ifndef MAMBA_ARENA_H
#define MAMBA_ARENA_H

#include <stddef.h>
#include <stdint.h>

typedef struct MambaArenaStats {
    size_t size;            /* octets gérés */
    size_t used;            /* octets alloués, en-têtes compris */
    size_t peak;            /* maximum de used */
    size_t largest_free;    /* plus grand bloc libre (calculé par mamba_arena_check) */
    unsigned long allocs, frees, failures;
} MambaArenaStats;

/* Gère [mem, mem + size) ; rend 0 si la zone est trop petite. */
int mamba_arena_init(void *mem, size_t size);
int mamba_arena_ready(void);
/* Oublie la zone (rendue ensuite par l'appelant) ; malloc rend alors NULL. */
void mamba_arena_reset(void);

void *mamba_arena_alloc(size_t n);
void mamba_arena_free(void *p);
void *mamba_arena_realloc(void *p, size_t n);
void *mamba_arena_calloc(size_t count, size_t n);

/* Parcourt l'arène, vérifie sa cohérence (0 si correcte) et met à jour
 * largest_free. */
int mamba_arena_check(void);
const MambaArenaStats *mamba_arena_stats(void);

#endif
