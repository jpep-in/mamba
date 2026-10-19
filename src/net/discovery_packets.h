/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Server discovery without multicast (docs/en/notes/ch-03): the questions
 * sent in unicast UDP to each address of the subnet, and the reading of
 * their answers. mDNS PTR _smb._tcp.local on port 5353 (Macs, Linux with
 * Avahi, NAS); NetBIOS node status on port 137 (Windows, Samba with nmbd).
 * Pure functions on byte buffers, tested on the host.
 */
#ifndef MAMBA_DISCOVERY_PACKETS_H
#define MAMBA_DISCOVERY_PACKETS_H

#include <stddef.h>
#include <stdint.h>

enum {
    kMdnsPort = 5353,
    kNbnsPort = 137,
    kSmbPort = 445,
    kFoundByMdns = 1,
    kFoundByNetbios = 2
};

typedef struct DiscoveredServer {
    uint32_t address;       /* IPv4, most significant byte first */
    uint16_t port;          /* SMB port, 445 unless the SRV record says otherwise */
    uint8_t found_by;       /* kFoundByMdns, kFoundByNetbios */
    uint8_t reserved;
    char name[64];          /* mDNS instance (UTF-8) or NetBIOS name */
    char host[64];          /* mDNS host name ("john-mbpro.local"), empty for NetBIOS */
} DiscoveredServer;

/* Questions; return their length, 0 if capacity is too small. */
size_t discovery_mdns_query(uint8_t *buf, size_t capacity, uint16_t id);
size_t discovery_nbns_query(uint8_t *buf, size_t capacity, uint16_t id);

/* Answers received from address `from`. Fill *out and return 1 when the
 * answer announces an SMB server, 0 otherwise (malformed, truncated,
 * another service). */
int discovery_parse_mdns(const uint8_t *msg, size_t len, uint32_t from, DiscoveredServer *out);
int discovery_parse_nbns(const uint8_t *msg, size_t len, uint32_t from, DiscoveredServer *out);

/* Merges a server into a list of at most max entries, by address: the two
 * protocols may describe the same machine. Returns the new count. */
int discovery_merge(DiscoveredServer *list, int count, int max, const DiscoveredServer *server);

/* Address of a host name ("john-mbpro.local", case-insensitive, final dot
 * optional) among the servers found; 0 if absent. */
uint32_t discovery_lookup(const DiscoveredServer *list, int count, const char *host);

#endif
