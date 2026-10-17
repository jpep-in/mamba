/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Host tests of the block allocator (src/memory/block_allocator.c):
 * allocation, alignment, coalescing, reuse, clean failure, realloc and
 * calloc, then a thousand pseudo-random operations checked after each step.
 * Usage: tests/host/run.sh
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "block_allocator.h"

static int failures;

#define CHECK(cond, what)                                                     \
    do {                                                                      \
        if (!(cond)) {                                                        \
            printf("FAIL %s (line %d)\n", what, __LINE__);                    \
            failures++;                                                       \
        }                                                                     \
    } while (0)

int main(void)
{
    static unsigned char mem[65536 + 3];
    void *a, *b, *c, *p[64];
    unsigned long seed = 12345;
    int i, k;

    CHECK(mamba_block_init(mem + 3, 65536), "init on an unaligned address");
    a = mamba_block_alloc(1);
    b = mamba_block_alloc(100);
    c = mamba_block_alloc(1000);
    CHECK(a && b && c, "three allocations");
    CHECK(((uintptr_t)a & 3) == 0 && ((uintptr_t)b & 3) == 0, "4-byte alignment");
    memset(b, 0xAA, 100);
    memset(c, 0x55, 1000);
    CHECK(mamba_block_check() == 0, "consistent after allocations");
    mamba_block_free(b);
    CHECK(mamba_block_alloc(64) == b, "first free chunk reused");
    mamba_block_free(a);
    mamba_block_free(b);
    mamba_block_free(c);
    CHECK(mamba_block_check() == 0 && mamba_block_stats()->used == 0, "everything freed");
    CHECK(mamba_block_stats()->largest_free >= 65536 - 64, "fully coalesced");
    CHECK(mamba_block_alloc(70000) == NULL, "request larger than the block");
    CHECK(mamba_block_stats()->failures == 1, "failure counted");
    mamba_block_free(mem + 3);                          /* foreign pointer: ignored */
    CHECK(mamba_block_check() == 0, "foreign pointer ignored");

    a = mamba_block_alloc(10);
    memcpy(a, "0123456789", 10);
    a = mamba_block_realloc(a, 5000);
    CHECK(a && memcmp(a, "0123456789", 10) == 0, "realloc keeps the content");
    b = mamba_block_calloc(100, 10);
    for (i = 0; i < 1000 && b && ((unsigned char *)b)[i] == 0; i++)
        ;
    CHECK(b && i == 1000, "calloc clears");
    CHECK(mamba_block_calloc((size_t)-1, 2) == NULL, "calloc detects overflow");
    mamba_block_free(a);
    mamba_block_free(b);

    /* Fill until failure, then free: the block is whole again. */
    for (k = 0; k < 64 && (p[k] = mamba_block_alloc(1500)) != NULL; k++)
        ;
    CHECK(k > 30 && k < 64, "filled until failure");
    while (k-- > 0)
        mamba_block_free(p[k]);
    CHECK(mamba_block_check() == 0 && mamba_block_stats()->used == 0, "empty after filling");

    /* Pseudo-random operations, consistency checked at each step. */
    memset(p, 0, sizeof(p));
    for (i = 0; i < 1000; i++) {
        seed = seed * 1103515245 + 12345;
        k = (int)((seed >> 16) % 64);
        if (p[k] != NULL) {
            mamba_block_free(p[k]);
            p[k] = NULL;
        } else {
            p[k] = mamba_block_alloc((seed >> 8) % 3000 + 1);
        }
        if (mamba_block_check() != 0) {
            CHECK(0, "consistent during random operations");
            break;
        }
    }
    for (k = 0; k < 64; k++)
        mamba_block_free(p[k]);
    CHECK(mamba_block_check() == 0 && mamba_block_stats()->used == 0, "empty at the end");
    printf("block: %lu allocations, %lu frees, %lu failures, peak %lu bytes\n",
           mamba_block_stats()->allocs, mamba_block_stats()->frees,
           mamba_block_stats()->failures, (unsigned long)mamba_block_stats()->peak);
    printf("%s\n", failures ? "FAIL" : "PASS");
    return failures != 0;
}
