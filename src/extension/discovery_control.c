/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Server discovery for the Chooser (docs/en/notes/ch-04): the driver opens
 * MacTCP with the room kept for it, asks the subnet or the targets given,
 * and returns the servers with a MacRoman name. Application context only:
 * temporary blocks come from the current heap zone.
 */
#include <Events.h>
#include <Memory.h>

#include <string.h>

#include "discovery.h"
#include "discovery_control.h"
#include "mac_names.h"
#include "smb_volume/smb_volume.h"

enum {
    kSubnetTargets = 2 * 254,
    kDefaultListenTicks = 120
};

OSErr discovery_control(MambaDiscovery *request)
{
    DiscoveryTarget *targets;
    DiscoveredServer *servers;
    long start = TickCount();
    int count, found, i;

    request->count = 0;
    targets = (DiscoveryTarget *)NewPtr(kSubnetTargets * (long)sizeof(DiscoveryTarget));
    servers = (DiscoveredServer *)NewPtr(kMambaMaxFound * (long)sizeof(DiscoveredServer));
    if (targets == NULL || servers == NULL) {
        if (targets != NULL)
            DisposePtr((Ptr)targets);
        if (servers != NULL)
            DisposePtr((Ptr)servers);
        request->result = memFullErr;
        return memFullErr;
    }
    smb_volume_open_mactcp();
    if (request->target_count > 0) {
        count = request->target_count < kMambaMaxTargets ? request->target_count
                                                         : kMambaMaxTargets;
        for (i = 0; i < count; i++) {
            targets[i].address = request->targets[i].address;
            targets[i].port = request->targets[i].port;
            targets[i].is_mdns = request->targets[i].is_mdns;
            targets[i].reserved = 0;
        }
    } else {
        count = discovery_subnet_targets(targets, kSubnetTargets);
    }
    found = discovery_search(targets, count, servers, kMambaMaxFound,
                             request->listen_ticks > 0 ? request->listen_ticks
                                                       : kDefaultListenTicks);
    request->result = (int16_t)found;
    for (i = 0; i < found; i++) {
        MambaFoundServer *out = &request->servers[i];

        memset(out, 0, sizeof(*out));
        out->address = servers[i].address;
        out->port = servers[i].port;
        out->found_by = servers[i].found_by;
        mac_name_from_utf8(servers[i].name, out->mac_name);
        if (out->mac_name[0] > 31)
            out->mac_name[0] = 31;
        memcpy(out->host, servers[i].host, sizeof(out->host));
        out->host[sizeof(out->host) - 1] = 0;
    }
    request->count = (int16_t)(found > 0 ? found : 0);
    request->ticks = TickCount() - start;
    request->sent = discovery_stats()->sent;
    request->reads = discovery_stats()->reads;
    request->datagrams = discovery_stats()->datagrams;
    request->parsed = discovery_stats()->parsed;
    request->last_error = discovery_stats()->last_error;
    request->local_port = discovery_stats()->local_port;
    DisposePtr((Ptr)servers);
    DisposePtr((Ptr)targets);
    return noErr;
}
