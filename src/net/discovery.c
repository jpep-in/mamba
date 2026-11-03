/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Server discovery over MacTCP UDP (see discovery.h).
 */
#include <Events.h>
#include <Memory.h>

#include <string.h>

#include "discovery.h"
#include "tcp_stream.h"

enum {
    kReceiveBufferSize = 8192,      /* MacTCP keeps the datagrams there until returned */
    kReadTimeoutSeconds = 1,
    kSendTicks = 30,
    kQuestionSize = 64,
    kFirstLocalPort = 50000,        /* above 1023: Snow's NAT forwards it */
    kRounds = 2
};

typedef struct Wds {
    uint16_t length;
    Ptr ptr;
    uint16_t end;                   /* length 0: end of the list */
} Wds;

static uint32_t gStream;
static TcpCall gRead, gWrite, gControl;
static int gReading;
static int gWriteBusy;           /* a write MacTCP did not complete */
static DiscoveryStats gStats;

const DiscoveryStats *discovery_stats(void)
{
    return &gStats;
}

/* Starts an asynchronous UDPRead; the answer is handled when it is done. */
static void start_read(void)
{
    unsigned char *pb = tcp_prepare(&gRead, gStream);

    pb_write16(pb, 32, kReadTimeoutSeconds);
    gReading = tcp_start(&gRead, UDPRead) == noErr;
    if (!gReading)
        gStats.last_error = (int16_t)pb_read16(pb, 16);
}

/* Handles a completed read: parses the datagram, gives the buffer back to
 * MacTCP and starts the next read. */
static int take_answer(const DiscoveryTarget *targets, int count, DiscoveredServer *servers,
                       int found, int max)
{
    unsigned char *pb = (unsigned char *)gRead.pb;
    OSErr err = (OSErr)pb_read16(pb, 16);
    uint32_t from = pb_read32(pb, 34);
    uint16_t port = pb_read16(pb, 38);
    const uint8_t *data = (const uint8_t *)pb_read32(pb, 40);
    uint16_t len = pb_read16(pb, 44);
    DiscoveredServer server;
    int i;

    gReading = 0;
    gStats.reads++;
    if (err != noErr && err != commandTimeout)
        gStats.last_error = err;
    if (err == noErr && data != NULL) {
        int parsed = 0;

        gStats.datagrams++;

        for (i = 0; i < count && !parsed; i++) {
            if (targets[i].port != port)
                continue;
            parsed = targets[i].is_mdns ? discovery_parse_mdns(data, len, from, &server)
                                        : discovery_parse_nbns(data, len, from, &server);
        }
        if (parsed) {
            gStats.parsed++;
            found = discovery_merge(servers, found, max, &server);
        }
        pb = tcp_prepare(&gControl, gStream);
        pb_write32(pb, 40, (uint32_t)data);
        tcp_call(&gControl, UDPBfrReturn, 60);
    }
    start_read();
    return found;
}

static int already_found(const DiscoveredServer *servers, int found, uint32_t address)
{
    int i;

    for (i = 0; i < found; i++)
        if (servers[i].address == address)
            return 1;
    return 0;
}

/* Sends one question without reusing a call MacTCP still holds: a write
 * whose completion did not come within kSendTicks is left alone, and no
 * other question is sent (gWriteBusy). The answers are read meanwhile. */
static int send_question(const DiscoveryTarget *target, uint16_t id, const DiscoveryTarget *targets,
                         int count, DiscoveredServer *servers, int *found, int max)
{
    static uint8_t question[kQuestionSize];
    static Wds wds;
    unsigned char *pb;
    unsigned long deadline;
    size_t n;

    if (gWriteBusy)
        return 0;
    n = target->is_mdns ? discovery_mdns_query(question, sizeof(question), id)
                        : discovery_nbns_query(question, sizeof(question), id);
    wds.length = (uint16_t)n;
    wds.ptr = (Ptr)question;
    wds.end = 0;
    pb = tcp_prepare(&gWrite, gStream);
    pb_write32(pb, 34, target->address);
    pb_write16(pb, 38, target->port);
    pb_write32(pb, 40, (uint32_t)&wds);
    pb[44] = 1;                                             /* checksum */
    if (tcp_start(&gWrite, UDPWrite) != noErr) {
        gStats.last_error = (int16_t)pb_read16(pb, 16);
        return 0;
    }
    deadline = TickCount() + kSendTicks;
    while (!gWrite.done && TickCount() < deadline) {
        if (gRead.done && gReading)
            *found = take_answer(targets, count, servers, *found, max);
    }
    if (!gWrite.done) {
        gWriteBusy = 1;
        gStats.last_error = commandTimeout;
        return 0;
    }
    if ((OSErr)pb_read16(pb, 16) != noErr) {
        gStats.last_error = (int16_t)pb_read16(pb, 16);
        return 0;
    }
    gStats.sent++;
    return 1;
}

int discovery_subnet_targets(DiscoveryTarget *targets, int max)
{
    static TcpCall call;
    unsigned char *pb;
    uint32_t address, mask, broadcast;
    OSErr err;

    if (max < 2)
        return 0;
    if ((err = tcp_open_driver()) != noErr)
        return err;
    pb = tcp_prepare(&call, 0);
    if ((err = tcp_call(&call, ipctlGetAddr, 600)) != noErr)
        return err;
    address = pb_read32(pb, 28);
    mask = pb_read32(pb, 32);
    if (address == 0)
        return ipBadCnfgErr;
    /* One question of each kind to the subnet's broadcast address: the
     * responders answer to our port (observed: macOS, an Internet router and
     * Samba's nmbd, docs/en/notes/ch-05-broadcast-discovery-and-dialog.md).
     * A question to each address costs an ARP request per absent host:
     * minutes on a real /24. */
    broadcast = mask != 0 ? (address | ~mask) : 0xFFFFFFFFUL;
    targets[0].address = broadcast;
    targets[0].port = kMdnsPort;
    targets[0].is_mdns = 1;
    targets[0].reserved = 0;
    targets[1] = targets[0];
    targets[1].port = kNbnsPort;
    targets[1].is_mdns = 0;
    return 2;
}

int discovery_search(const DiscoveryTarget *targets, int count, DiscoveredServer *servers,
                     int max, long listen_ticks)
{
    Ptr buffer;
    unsigned char *pb;
    unsigned long deadline;
    OSErr err;
    int found = 0, i, round;

    memset(&gStats, 0, sizeof(gStats));
    gWriteBusy = 0;
    gWrite.done = 1;
    if ((err = tcp_open_driver()) != noErr)
        return err;
    if ((buffer = NewPtr(kReceiveBufferSize)) == NULL)
        return memFullErr;
    pb = tcp_prepare(&gControl, 0);
    pb_write32(pb, 32, (uint32_t)buffer);
    pb_write32(pb, 36, kReceiveBufferSize);
    gStats.local_port = (uint16_t)(kFirstLocalPort + (TickCount() & 0x3FF));
    pb_write16(pb, 44, gStats.local_port);
    if ((err = tcp_call(&gControl, UDPCreate, 600)) != noErr) {
        DisposePtr(buffer);
        return err;
    }
    gStream = pb_read32(pb, 28);
    start_read();
    /* Two rounds: UDP gives no retransmission, and a lost question or
     * answer would hide a server (observed under Snow on the Plus). The
     * second round skips the addresses already found. */
    for (round = 0; round < kRounds; round++) {
        for (i = 0; i < count; i++) {
            if (round > 0 && already_found(servers, found, targets[i].address))
                continue;
            send_question(&targets[i], (uint16_t)(0x4D00 + i), targets, count, servers, &found,
                          max);
        }
        deadline = TickCount() + (unsigned long)listen_ticks / kRounds;
        while (TickCount() < deadline) {
            if (gRead.done && gReading)
                found = take_answer(targets, count, servers, found, max);
        }
    }
    /* UDPRelease ends the pending calls; wait for them before the buffer
     * and the question go. */
    pb = tcp_prepare(&gControl, gStream);
    tcp_call(&gControl, UDPRelease, 600);
    tcp_wait(&gRead, 120, NULL);
    tcp_wait(&gWrite, 120, NULL);
    gReading = 0;
    gWriteBusy = 0;
    gStream = 0;
    DisposePtr(buffer);
    return found;
}
