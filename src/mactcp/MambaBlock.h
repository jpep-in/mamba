/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Bloc de Mamba : un nonrelocatable block fixe, sous-alloué à la demande, sans
 * appel au Memory Manager après l'initialisation. Premier ajustement, blocs
 * libres fusionnés avec leurs voisins, alignement sur 4 octets. Code pur,
 * testé sur l'hôte (tests/hote/test_block.c). Pas de verrou : l'appelant
 * garantit qu'une seule allocation est en cours à la fois.
 */
#ifndef MAMBA_BLOCK_H
#define MAMBA_BLOCK_H

#include <stddef.h>
#include <stdint.h>

typedef struct MambaBlockStats {
    size_t size;            /* octets gérés */
    size_t used;            /* octets alloués, en-têtes compris */
    size_t peak;            /* maximum de used */
    size_t largest_free;    /* plus grand bloc libre (calculé par mamba_block_check) */
    unsigned long allocs, frees, failures;
} MambaBlockStats;

/* Gère [mem, mem + size) ; rend 0 si la zone est trop petite. */
int mamba_block_init(void *mem, size_t size);
int mamba_block_ready(void);
/* Oublie la zone (rendue ensuite par l'appelant) ; malloc rend alors NULL. */
void mamba_block_reset(void);

void *mamba_block_alloc(size_t n);
void mamba_block_free(void *p);
void *mamba_block_realloc(void *p, size_t n);
void *mamba_block_calloc(size_t count, size_t n);

/* Parcourt le bloc, vérifie sa cohérence (0 si correcte) et met à jour
 * largest_free. */
int mamba_block_check(void);
const MambaBlockStats *mamba_block_stats(void);

#endif
