/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Server discovery through the .Mamba driver (Control 132,
 * docs/en/notes/ch-04), against the bench host: its mDNSResponder on port
 * 5353, and the witness Samba's nmbd through the UDP relay on port 1137.
 * Under Snow, the subnet of the emulated Mac is the NAT's: the questions
 * go to these explicit targets. The subnet search is also run: its two
 * broadcast questions must leave and the search end within its bound, but
 * the NAT drops broadcasts and nothing answers.
 */
#include <stdio.h>
#include <string.h>

#include "driver_client.h"
#include "test_report.h"
#include "tests.h"

enum { kRelayNbnsPort = 1137 };

static void report(const char *what, const MambaDiscovery *d, OSErr err)
{
    int i;

    line("discovery %s: err=%d result=%d count=%d in %ld ticks; port %u sent %d reads %d "
         "datagrams %d parsed %d error %d", what, err, d->result, d->count, (long)d->ticks,
         d->local_port, d->sent, d->reads, d->datagrams, d->parsed, d->last_error);
    for (i = 0; i < d->count; i++) {
        const MambaFoundServer *s = &d->servers[i];
        char name[32];

        memcpy(name, s->mac_name + 1, s->mac_name[0]);
        name[s->mac_name[0]] = 0;
        line("discovery %s: %lu.%lu.%lu.%lu port %u by %d name \"%s\" host \"%s\"", what,
             (unsigned long)(s->address >> 24), (unsigned long)(s->address >> 16 & 255),
             (unsigned long)(s->address >> 8 & 255), (unsigned long)(s->address & 255),
             s->port, s->found_by, name, s->host);
    }
}

void test_discovery(uint32_t host)
{
    static MambaDiscovery d;
    OSErr err;

    memset(&d, 0, sizeof(d));
    d.target_count = 1;
    d.targets[0].address = host;
    d.targets[0].port = 5353;
    d.targets[0].is_mdns = 1;
    err = mamba_discover(&d);
    report("mDNS", &d, err);
    check(err == noErr && d.count == 1 && d.servers[0].address == host &&
              d.servers[0].port == 445 && d.servers[0].found_by == 1 && d.servers[0].host[0] != 0,
          "discovery: the host Mac found by unicast mDNS", err);

    memset(&d, 0, sizeof(d));
    d.target_count = 1;
    d.targets[0].address = host;
    d.targets[0].port = kRelayNbnsPort;
    d.targets[0].is_mdns = 0;
    err = mamba_discover(&d);
    report("NetBIOS", &d, err);
    check(err == noErr && d.count == 1 && d.servers[0].found_by == 2 &&
              d.servers[0].mac_name[0] == 6 && memcmp(d.servers[0].mac_name + 1, "TEMOIN", 6) == 0,
          "discovery: the witness Samba found by NetBIOS node status", err);

    memset(&d, 0, sizeof(d));
    err = mamba_discover(&d);
    report("subnet", &d, err);
    check(err == noErr && d.result >= 0 && d.sent == 4 && d.last_error == 0 && d.ticks < 5 * 60L,
          "discovery: subnet search by broadcast, bounded", err);
}
