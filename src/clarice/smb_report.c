/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-2.0-or-later
 *
 * Read-only commands: status, stats and trace. They only call Status on
 * the driver and PBHGetVInfo, and change nothing.
 */
#include <stdlib.h>
#include <string.h>

#include "smb.h"

typedef unsigned long ulong;

static int list_volumes(void)
{
    char name[32];
    int n;

    for (n = 0; mamba_volume(n, name, sizeof(name), NULL) == 0; n++)
        if (out_fmt(1, "volume: /mnt/%s\n", name))
            return -1;
    return n == 0 ? out_text(1, "volume: none mounted\n") : 0;
}

int cmd_status(int argc, char **argv)
{
    const MambaSmbStats *s;
    short ref;

    (void)argv;
    if (argc != 2)
        return usage("status");
    if (report_mamba(&ref) != noErr)
        return kExitError;
    out_fmt(1, "driver: .Mamba, refnum %d\n", (int)ref);
    if (list_volumes())
        return kExitError;
    s = mamba_status(ref, kMambaCsSmbStats);
    if (s == NULL)
        return out_text(1, "client: no statistics\n") ? kExitError : kExitOk;
    out_text(1, s->connected ? "session: connected\n" : "session: none\n");
    out_fmt(1, "requests: %lu File Manager, %lu SMB\n", (ulong)s->calls, (ulong)s->requests);
    out_fmt(1, "received: %lu bytes, %lu from read-ahead\n", (ulong)s->bytes, (ulong)s->cached);
    out_fmt(1, "block: %lu of %lu bytes at peak\n", (ulong)s->block_peak, (ulong)s->block_size);
    if (s->net_error != 0)
        out_fmt(1, "last network error: %ld\n", (long)s->net_error);
    return kExitOk;
}

int cmd_stats(int argc, char **argv)
{
    const MambaSmbStats *s;
    char took[16];
    short ref;

    (void)argv;
    if (argc != 2)
        return usage("stats");
    if (mamba_open(&ref) != noErr) {
        out_text(2, "smb: Mamba is not installed.\n");
        return kExitError;
    }
    s = mamba_status(ref, kMambaCsSmbStats);
    if (s == NULL) {
        out_text(2, "smb: the driver gives no statistics.\n");
        return kExitError;
    }
    out_fmt(1, "session            %s\n", s->connected ? "connected" : "none");
    out_fmt(1, "reply signatures   %s\n", s->replies_unchecked ? "not checked" : "checked");
    out_fmt(1, "File Manager calls %lu\n", (ulong)s->calls);
    out_fmt(1, "SMB requests       %lu\n", (ulong)s->requests);
    out_fmt(1, "bytes received     %lu\n", (ulong)s->bytes);
    out_fmt(1, "read-ahead bytes   %lu\n", (ulong)s->cached);
    format_seconds(took, sizeof(took), (long)s->max_ticks);
    out_fmt(1, "longest request    %s\n", took);
    out_fmt(1, "names shortened    %lu\n", (ulong)s->mangled);
    out_fmt(1, "listings refused   %lu\n", (ulong)s->overflows);
    out_fmt(1, "Finder Info kept   %lu\n", (ulong)s->finder_infos);
    out_fmt(1, "AAPL readdirattr   %s\n",
            s->aapl > 0 ? "yes" : s->aapl < 0 ? "refused" : "not tried");
    out_fmt(1, "node evictions     %lu (%lu file nodes)\n", (ulong)s->evictions,
            (ulong)s->evicted);
    out_fmt(1, "ID collisions      %lu\n", (ulong)s->id_collisions);
    out_fmt(1, "lazy valences      %lu\n", (ulong)s->lazy_valences);
    out_fmt(1, "private stack      %lu of %lu bytes used\n", (ulong)s->stack_used,
            (ulong)s->stack_size);
    out_fmt(1, "libsmb2 block      %lu in use, %lu at peak, %lu bytes\n",
            (ulong)s->block_used, (ulong)s->block_peak, (ulong)s->block_size);
    out_fmt(1, "memory reserved    %lu bytes\n", (ulong)s->reserved);
    out_fmt(1, "block releases     %lu\n", (ulong)s->releases);
    out_fmt(1, "connections lost   %lu\n", (ulong)s->losses);
    out_fmt(1, "last network error %ld\n", (long)s->net_error);
    return kExitOk;
}

int cmd_trace(int argc, char **argv)
{
    const MambaTraceLog *log;
    long wanted = 16, kept, first, i;
    short ref;

    if (argc == 4 && strcmp(argv[2], "-n") == 0) {
        char *end;

        wanted = strtol(argv[3], &end, 10);
        if (*end != 0 || wanted < 1)
            return usage("trace [-n COUNT]");
    } else if (argc != 2) {
        return usage("trace [-n COUNT]");
    }
    if (mamba_open(&ref) != noErr) {
        out_text(2, "smb: Mamba is not installed.\n");
        return kExitError;
    }
    log = mamba_status(ref, kMambaCsTraceLog);
    if (log == NULL || log->magic != kMambaTraceMagic || log->capacity <= 0) {
        out_text(2, "smb: the driver gives no trace log.\n");
        return kExitError;
    }
    /* Circular log: count entries kept, lost overwritten; the entry of
     * sequence number n is at n % capacity. */
    kept = log->count < log->capacity ? log->count : log->capacity;
    out_fmt(1, "%ld calls logged, %ld kept (capacity %d)\n",
            (long)log->count + log->lost, kept, (int)log->capacity);
    if (wanted > kept)
        wanted = kept;
    first = (long)log->lost + kept - wanted;
    out_text(1, "  seq trap answer result  vref   ref name\n");
    for (i = 0; i < wanted; i++) {
        const MambaTraceEntry *e = &log->entries[(uint16_t)(first + i) % log->capacity];

        if (out_fmt(1, "%5u %04X %6d %6d %5d %5d %s\n", (unsigned)e->seq,
                    (unsigned)(uint16_t)e->trap, (int)e->answer, (int)e->ioresult, (int)e->vref,
                    (int)e->refnum, e->name))
            return kExitError;
    }
    return kExitOk;
}
