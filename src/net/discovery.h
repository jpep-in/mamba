/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Server discovery over MacTCP UDP: one stream, an mDNS and a NetBIOS
 * question to each target (the subnet's broadcast address by default), the answers read while the questions leave and
 * for a bounded time after (docs/en/notes/ch-04). Synchronous, application
 * context: it allocates its receive buffer with the Memory Manager.
 */
#ifndef MAMBA_DISCOVERY_H
#define MAMBA_DISCOVERY_H

#include <MacTypes.h>
#include <stdint.h>

#include "discovery_packets.h"

typedef struct DiscoveryTarget {
    uint32_t address;
    uint16_t port;          /* kMdnsPort, kNbnsPort, or another port for the bench */
    uint8_t is_mdns;        /* 1: mDNS question, 0: NetBIOS node status */
    uint8_t reserved;
} DiscoveryTarget;

/* Targets for the local subnet: an mDNS and a NetBIOS question to the
 * broadcast address of the subnet given by MacTCP. Returns the count, or a
 * negative MacTCP error (driver not opened, no address). */
int discovery_subnet_targets(DiscoveryTarget *targets, int max);

/* Asks the targets and fills servers (at most max, merged by address);
 * listen_ticks: time given to the answers after the last question.
 * Returns the number of servers, or a negative MacTCP error. */
int discovery_search(const DiscoveryTarget *targets, int count, DiscoveredServer *servers,
                     int max, long listen_ticks);

/* Counters of the last search, for the bench. */
typedef struct DiscoveryStats {
    int16_t sent;           /* questions accepted by MacTCP */
    int16_t reads;          /* UDPRead completed */
    int16_t datagrams;      /* of which with a datagram */
    int16_t parsed;         /* of which announcing an SMB server */
    int16_t last_error;     /* last MacTCP error other than a read timeout */
    uint16_t local_port;
} DiscoveryStats;

const DiscoveryStats *discovery_stats(void);

#endif
