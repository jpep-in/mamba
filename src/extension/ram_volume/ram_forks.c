/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * RAM volume allocation blocks: a fork is a chain of 512-byte blocks taken
 * from a free list, zeroed when allocated, never compacted.
 */
#include <Memory.h>

#include <string.h>

#include "ram_volume_internal.h"

static char *gBlocks;
int16_t gNextBlock[kAllocBlockCount];
static int16_t gFreeHead = kNoBlock;
int16_t gFreeBlockCount;

int ram_forks_init(void)
{
    int16_t i;

    gBlocks = NewPtrSysClear((long)kAllocBlockCount * kAllocBlockSize);
    if (gBlocks == NULL)
        return 0;
    for (i = 0; i < kAllocBlockCount; i++)
        gNextBlock[i] = (int16_t)(i + 1 < kAllocBlockCount ? i + 1 : kNoBlock);
    gFreeHead = 0;
    gFreeBlockCount = kAllocBlockCount;
    return 1;
}

const char *ram_alloc_blocks_area(void)
{
    return gBlocks;
}

int32_t physical_size(int32_t size)
{
    return (size + kAllocBlockSize - 1) & ~(int32_t)(kAllocBlockSize - 1);
}

/* n-th block of a fork (n < blocks). */
static int16_t fork_block(const RamFork *f, int32_t n)
{
    int16_t b = f->first;

    while (n-- > 0 && b != kNoBlock)
        b = gNextBlock[b];
    return b;
}

/* Grows or shrinks a fork to want blocks; 0 if space is short (nothing is
 * changed then). */
int fork_resize(RamFork *f, int32_t want)
{
    if (want > f->blocks) {
        int16_t last = f->blocks > 0 ? fork_block(f, f->blocks - 1) : kNoBlock;

        if (want - f->blocks > gFreeBlockCount)
            return 0;
        while (f->blocks < want) {
            int16_t b = gFreeHead;

            gFreeHead = gNextBlock[b];
            gFreeBlockCount--;
            gNextBlock[b] = kNoBlock;
            memset(gBlocks + (int32_t)b * kAllocBlockSize, 0, kAllocBlockSize);
            if (last == kNoBlock)
                f->first = b;
            else
                gNextBlock[last] = b;
            last = b;
            f->blocks++;
        }
    } else if (want < f->blocks) {
        int16_t keep = want > 0 ? fork_block(f, want - 1) : kNoBlock;
        int16_t b = keep == kNoBlock ? f->first : gNextBlock[keep];

        if (keep == kNoBlock)
            f->first = kNoBlock;
        else
            gNextBlock[keep] = kNoBlock;
        while (b != kNoBlock) {
            int16_t next = gNextBlock[b];

            gNextBlock[b] = gFreeHead;
            gFreeHead = b;
            gFreeBlockCount++;
            b = next;
        }
        f->blocks = (int16_t)want;
    }
    return 1;
}

void fork_copy(RamFork *f, int32_t pos, unsigned char *buf, int32_t n, int to_fork)
{
    int16_t b = fork_block(f, pos / kAllocBlockSize);
    int32_t off = pos % kAllocBlockSize;

    while (n > 0 && b != kNoBlock) {
        int32_t chunk = kAllocBlockSize - off < n ? kAllocBlockSize - off : n;
        char *p = gBlocks + (int32_t)b * kAllocBlockSize + off;

        if (to_fork)
            memcpy(p, buf, (size_t)chunk);
        else
            memcpy(buf, p, (size_t)chunk);
        buf += chunk;
        n -= chunk;
        off = 0;
        b = gNextBlock[b];
    }
}

int32_t fork_newline_span(const RamFork *f, int32_t pos, int32_t n, int newline)
{
    int16_t b = fork_block(f, pos / kAllocBlockSize);
    int32_t off = pos % kAllocBlockSize, done = 0;

    if (newline < 0)
        return n;
    while (done < n && b != kNoBlock) {
        int32_t chunk = kAllocBlockSize - off < n - done ? kAllocBlockSize - off : n - done;
        int32_t k = newline_span((unsigned char *)gBlocks + (int32_t)b * kAllocBlockSize + off,
                                 chunk, newline);

        done += k;
        if (k < chunk || gBlocks[(int32_t)b * kAllocBlockSize + off + k - 1] == (char)newline)
            break;
        off = 0;
        b = gNextBlock[b];
    }
    return done;
}

int32_t fork_physical_length(const RamFork *f)
{
    return f->content == kContentInBlocks ? (int32_t)f->blocks * kAllocBlockSize
                                          : physical_size(f->eof);
}
