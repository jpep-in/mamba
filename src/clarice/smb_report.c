/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-2.0-or-later
 *
 * Reporting commands: status, info, stats and trace. They call Status on
 * the driver and PBHGetVInfo; stats --reset and trace --clear also send the
 * Control calls that set the counters and the log back to zero.
 */
#include <Events.h>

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

/* "temoin-64k.txt, 65536 bytes in 1.2 s, 53.3 KB/s" */
static void print_transfer(const MambaTransfer *t)
{
    char name[32], took[16], rate[24];

    pstring_to_c(name, sizeof(name), t->name);
    format_seconds(took, sizeof(took), (long)t->ticks);
    format_rate(rate, sizeof(rate), t->bytes, t->ticks);
    out_fmt(1, "last file: %s%s, %lu bytes in %s, %s\n", name,
            t->resource_fork ? " (resource fork)" : "", (ulong)t->bytes, took, rate);
}

static const MambaSession *session_or_say(short ref)
{
    const MambaSession *s = mamba_status(ref, kMambaCsSession);

    if (s == NULL)
        out_text(2, "smb: this Mamba gives no session information; it needs\n"
                    "Mamba 0.7.1d15 or later.\n");
    return s;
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
    {
        const MambaSession *session = mamba_status(ref, kMambaCsSession);

        if (session != NULL && session->last.name[0] != 0)
            print_transfer(&session->last);
    }
    return kExitOk;
}

/* info [VOLUME]: the session of the mounted share and the last file read,
 * with its throughput from Open to Close and inside Mamba's reads. */
int cmd_info(int argc, char **argv)
{
    const MambaSession *s;
    char volume[32], text[24], rate[24];
    short ref;

    if (argc != 2 && argc != 3)
        return usage("info [VOLUME]");
    if (mamba_open(&ref) != noErr) {
        out_text(2, "smb: Mamba is not installed.\n");
        return kExitError;
    }
    if ((s = session_or_say(ref)) == NULL)
        return kExitError;
    if (find_mamba_volume(argc == 3 ? argv[2] : NULL, volume, sizeof(volume), NULL))
        return kExitError;
    out_fmt(1, "volume:      /mnt/%s\n", volume);
    if (s->state == kMambaSessionMounted) {
        const MambaSmbStats *stats = mamba_status(ref, kMambaCsSmbStats);

        out_fmt(1, "server:      %s\n", s->server);
        out_fmt(1, "share:       %s\n", s->share);
        out_fmt(1, "user:        %s\n", s->user[0] ? s->user : "guest");
        format_dialect(text, sizeof(text), s->dialect);
        out_fmt(1, "dialect:     %s\n", text);
        if (stats != NULL)
            out_fmt(1, "signatures:  %s\n", stats->replies_unchecked
                                                 ? "replies not checked (--no-reply-check)"
                                                 : "replies checked");
        format_duration(text, sizeof(text), (uint32_t)(TickCount() - (long)s->opened));
        out_fmt(1, "connected:   %s\n", text);
    }
    if (s->last.name[0] == 0) {
        out_text(1, "last file:   none read since the counters were reset\n");
        return kExitOk;
    }
    pstring_to_c(volume, sizeof(volume), s->last.name);
    out_fmt(1, "last file:   %s%s, %lu bytes\n", volume,
            s->last.resource_fork ? " (resource fork)" : "", (ulong)s->last.bytes);
    format_seconds(text, sizeof(text), (long)s->last.ticks);
    format_rate(rate, sizeof(rate), s->last.bytes, s->last.ticks);
    out_fmt(1, "  open to close  %s, %s\n", text, rate);
    format_seconds(text, sizeof(text), (long)s->last.read_ticks);
    format_rate(rate, sizeof(rate), s->last.bytes, s->last.read_ticks);
    out_fmt(1, "  in Mamba reads %s, %s\n", text, rate);
    return kExitOk;
}

int cmd_stats(int argc, char **argv)
{
    const MambaSmbStats *s;
    char took[16];
    short ref;

    if (argc != 2 && !(argc == 3 && strcmp(argv[2], "--reset") == 0))
        return usage("stats [--reset]");
    if (mamba_open(&ref) != noErr) {
        out_text(2, "smb: Mamba is not installed.\n");
        return kExitError;
    }
    if (argc == 3) {
        if (mamba_control(ref, kMambaCsResetStats, NULL, NULL) != noErr) {
            out_text(2, "smb: this Mamba cannot reset its counters; it needs\n"
                        "Mamba 0.7.1d15 or later.\n");
            return kExitError;
        }
        out_text(1, "SMB counters reset.\n");
        return kExitOk;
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

    static const char synopsis[] = "trace [-n COUNT | --clear]";
    int clear = 0;

    if (argc == 4 && strcmp(argv[2], "-n") == 0) {
        char *end;

        wanted = strtol(argv[3], &end, 10);
        if (*end != 0 || wanted < 1)
            return usage(synopsis);
    } else if (argc == 3 && strcmp(argv[2], "--clear") == 0) {
        clear = 1;
    } else if (argc != 2) {
        return usage(synopsis);
    }
    if (mamba_open(&ref) != noErr) {
        out_text(2, "smb: Mamba is not installed.\n");
        return kExitError;
    }
    if (clear) {
        if (mamba_control(ref, kMambaCsClearTrace, NULL, NULL) != noErr) {
            out_text(2, "smb: this Mamba cannot clear its trace log; it needs\n"
                        "Mamba 0.7.1d15 or later.\n");
            return kExitError;
        }
        out_text(1, "Trace log cleared.\n");
        return kExitOk;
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
