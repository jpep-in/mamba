/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Tests sur l'hôte de l'arena (src/mactcp/MambaArena.c) : allocation,
 * alignement, fusion, réutilisation, échec propre, realloc et calloc, puis
 * un millier d'opérations pseudo-aléatoires vérifiées après chaque pas.
 * Usage : tests/hote/run.sh
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "MambaArena.h"

static int failures;

#define CHECK(cond, what)                                                     \
    do {                                                                      \
        if (!(cond)) {                                                        \
            printf("ECHEC %s (ligne %d)\n", what, __LINE__);                  \
            failures++;                                                       \
        }                                                                     \
    } while (0)

int main(void)
{
    static unsigned char mem[65536 + 3];
    void *a, *b, *c, *p[64];
    unsigned long seed = 12345;
    int i, k;

    CHECK(mamba_arena_init(mem + 3, 65536), "init sur une adresse non alignée");
    a = mamba_arena_alloc(1);
    b = mamba_arena_alloc(100);
    c = mamba_arena_alloc(1000);
    CHECK(a && b && c, "trois allocations");
    CHECK(((uintptr_t)a & 3) == 0 && ((uintptr_t)b & 3) == 0, "alignement sur 4");
    memset(b, 0xAA, 100);
    memset(c, 0x55, 1000);
    CHECK(mamba_arena_check() == 0, "cohérence après allocations");
    mamba_arena_free(b);
    CHECK(mamba_arena_alloc(64) == b, "réutilisation du premier bloc libre");
    mamba_arena_free(a);
    mamba_arena_free(b);
    mamba_arena_free(c);
    CHECK(mamba_arena_check() == 0 && mamba_arena_stats()->used == 0, "tout libéré");
    CHECK(mamba_arena_stats()->largest_free >= 65536 - 64, "fusion complète");
    CHECK(mamba_arena_alloc(70000) == NULL, "demande plus grande que l'arena");
    CHECK(mamba_arena_stats()->failures == 1, "échec compté");
    mamba_arena_free(mem + 3);                          /* pointeur étranger : ignoré */
    CHECK(mamba_arena_check() == 0, "pointeur étranger ignoré");

    a = mamba_arena_alloc(10);
    memcpy(a, "0123456789", 10);
    a = mamba_arena_realloc(a, 5000);
    CHECK(a && memcmp(a, "0123456789", 10) == 0, "realloc conserve le contenu");
    b = mamba_arena_calloc(100, 10);
    for (i = 0; i < 1000 && b && ((unsigned char *)b)[i] == 0; i++)
        ;
    CHECK(b && i == 1000, "calloc met à zéro");
    CHECK(mamba_arena_calloc((size_t)-1, 2) == NULL, "calloc détecte le débordement");
    mamba_arena_free(a);
    mamba_arena_free(b);

    /* Remplissage jusqu'à l'échec, puis libération : l'arena redevient entière. */
    for (k = 0; k < 64 && (p[k] = mamba_arena_alloc(1500)) != NULL; k++)
        ;
    CHECK(k > 30 && k < 64, "remplissage jusqu'à l'échec");
    while (k-- > 0)
        mamba_arena_free(p[k]);
    CHECK(mamba_arena_check() == 0 && mamba_arena_stats()->used == 0, "vidée après remplissage");

    /* Opérations pseudo-aléatoires, cohérence vérifiée à chaque pas. */
    memset(p, 0, sizeof(p));
    for (i = 0; i < 1000; i++) {
        seed = seed * 1103515245 + 12345;
        k = (int)((seed >> 16) % 64);
        if (p[k] != NULL) {
            mamba_arena_free(p[k]);
            p[k] = NULL;
        } else {
            p[k] = mamba_arena_alloc((seed >> 8) % 3000 + 1);
        }
        if (mamba_arena_check() != 0) {
            CHECK(0, "cohérence pendant les opérations aléatoires");
            break;
        }
    }
    for (k = 0; k < 64; k++)
        mamba_arena_free(p[k]);
    CHECK(mamba_arena_check() == 0 && mamba_arena_stats()->used == 0, "vidée à la fin");
    printf("arena : %lu allocations, %lu libérations, %lu échecs, pic %lu octets\n",
           mamba_arena_stats()->allocs, mamba_arena_stats()->frees,
           mamba_arena_stats()->failures, (unsigned long)mamba_arena_stats()->peak);
    printf("%s\n", failures ? "ECHEC" : "OK");
    return failures != 0;
}
