/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Request trace (see trace_log.h).
 */
#include <string.h>

#include "file_manager.h"
#include "trace_log.h"

MambaTraceLog gTraceLog;

void trace_request(long d0, const char *pb, long return_address, short answer)
{
    MambaTraceEntry *e;
    const unsigned char *name;
    int n = 0;

    e = &gTraceLog.entries[(uint16_t)(gTraceLog.count + gTraceLog.lost) % kMambaTraceMax];
    e->seq = (uint16_t)(gTraceLog.count + gTraceLog.lost);
    if (gTraceLog.count < kMambaTraceMax)
        gTraceLog.count++;
    else
        gTraceLog.lost++;
    e->d0 = d0;
    e->ret = return_address;
    e->pb = (long)pb;
    e->qtype = read16(pb + 4);
    e->trap = read16(pb + 6);
    e->ioresult = read16(pb + 16);
    e->vref = read16(pb + 22);
    e->refnum = read16(pb + 24);
    e->answer = answer;
    /* ioNamePtr means nothing in refnum calls: FSClose, for instance,
     * leaves it uninitialised, and reading it caused a bus error on the
     * SE/30 (address $6BC4007F). The pointer is also bounded by MemTop. */
    name = is_refnum_call(e->trap & 0xFF) ? NULL : (const unsigned char *)read32(pb + 18);
    if (((unsigned long)name & 0x00FFFFFFUL) >= *(unsigned long *)kMemTop)
        name = NULL;
    if (name != NULL) {
        n = name[0] < sizeof(e->name) - 1 ? name[0] : sizeof(e->name) - 1;
        memcpy(e->name, name + 1, (size_t)n);
    }
    e->name[n] = '\0';
}
