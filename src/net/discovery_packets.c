/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Discovery questions and answers (see discovery_packets.h).
 *
 * The reading of DNS names (next_label, skip_name, extract_name) is adapted
 * from mdns_get_next_substring, mdns_string_skip and mdns_string_extract of
 * mjansson/mdns, revision a569c4759bd47e0f2a7bfc4d4c19620445782806, by
 * Mattias Jansson, released into the public domain (Unlicense). Changes:
 * byte-wise reads instead of memcpy and ntohs, a terminated string without
 * the final dot, a lower-case comparison helper, C89 declarations.
 */
#include <string.h>

#include "discovery_packets.h"

enum {
    kHeaderSize = 12,
    kMaxPointerJumps = 16,      /* as mdns_get_next_substring */
    kMaxLabels = 64,            /* MDNS_MAX_SUBSTRINGS */
    kTypeA = 1, kTypePtr = 12, kTypeSrv = 33, kTypeNbstat = 0x21,
    kClassIn = 1,
    kUnicastResponse = 0x8000,  /* QU bit of the question class (RFC 6762 5.4) */
    kFileServerSuffix = 0x20,
    kGroupName = 0x8000
};

static const char kSmbService[] = "_smb._tcp.local";

static uint16_t get16(const uint8_t *p)
{
    return (uint16_t)(p[0] << 8 | p[1]);
}

static void put16(uint8_t *p, uint16_t v)
{
    p[0] = (uint8_t)(v >> 8);
    p[1] = (uint8_t)v;
}

typedef struct Label {
    size_t offset;              /* first character, or kInvalid */
    size_t length;
    int via_pointer;
} Label;

#define kInvalid ((size_t)-1)

/* Label at offset, following compression pointers (RFC 1035 4.1.4). */
static Label next_label(const uint8_t *buf, size_t size, size_t offset)
{
    Label label;
    int jumps = 0;

    label.offset = kInvalid;
    label.length = 0;
    label.via_pointer = 0;
    if (offset >= size)
        return label;
    if (buf[offset] == 0) {
        label.offset = offset;
        return label;
    }
    while ((buf[offset] & 0xC0) == 0xC0) {
        if (size < offset + 2)
            return label;
        offset = get16(buf + offset) & 0x3FFF;
        if (offset >= size || ++jumps > kMaxPointerJumps)
            return label;
        label.via_pointer = 1;
    }
    label.length = buf[offset++];
    if (size < offset + label.length)
        return label;
    label.offset = offset;
    return label;
}

/* Moves *offset past the name; 0 if malformed. */
static int skip_name(const uint8_t *buf, size_t size, size_t *offset)
{
    size_t cur = *offset;
    Label label;
    int count = 0;

    do {
        label = next_label(buf, size, cur);
        if (label.offset == kInvalid || count++ > kMaxLabels)
            return 0;
        if (label.via_pointer) {
            *offset = cur + 2;
            return 1;
        }
        cur = label.offset + label.length;
    } while (label.length);
    *offset = cur + 1;
    return 1;
}

/* Dotted name at *offset into str (terminated, truncated to capacity - 1);
 * moves *offset past it. 0 if malformed. */
static int extract_name(const uint8_t *buf, size_t size, size_t *offset, char *str,
                        size_t capacity)
{
    size_t cur = *offset, end = kInvalid, n = 0;
    Label label;
    int count = 0;

    do {
        label = next_label(buf, size, cur);
        if (label.offset == kInvalid || count++ > kMaxLabels)
            return 0;
        if (label.via_pointer && end == kInvalid)
            end = cur + 2;
        if (label.length) {
            size_t i;

            if (n > 0 && n + 1 < capacity)
                str[n++] = '.';
            for (i = 0; i < label.length && n + 1 < capacity; i++)
                str[n++] = (char)buf[label.offset + i];
        }
        cur = label.offset + label.length;
    } while (label.length);
    if (capacity > 0)
        str[n] = 0;
    *offset = end == kInvalid ? cur + 1 : end;
    return 1;
}

static int same_name(const char *a, const char *b)
{
    size_t la = strlen(a), lb = strlen(b);

    if (la > 0 && a[la - 1] == '.')
        la--;
    if (lb > 0 && b[lb - 1] == '.')
        lb--;
    if (la != lb)
        return 0;
    while (la--) {
        char ca = *a++, cb = *b++;

        if (ca >= 'A' && ca <= 'Z')
            ca = (char)(ca - 'A' + 'a');
        if (cb >= 'A' && cb <= 'Z')
            cb = (char)(cb - 'A' + 'a');
        if (ca != cb)
            return 0;
    }
    return 1;
}

static size_t put_header(uint8_t *buf, uint16_t id, uint16_t flags)
{
    memset(buf, 0, kHeaderSize);
    put16(buf, id);
    put16(buf + 2, flags);
    put16(buf + 4, 1);                                      /* one question */
    return kHeaderSize;
}

size_t discovery_mdns_query(uint8_t *buf, size_t capacity, uint16_t id)
{
    const char *p = kSmbService;
    size_t n;

    if (capacity < kHeaderSize + sizeof(kSmbService) + 1 + 4)
        return 0;
    n = put_header(buf, id, 0);
    while (*p) {                                            /* labels */
        const char *dot = strchr(p, '.');
        size_t len = dot ? (size_t)(dot - p) : strlen(p);

        buf[n++] = (uint8_t)len;
        memcpy(buf + n, p, len);
        n += len;
        p += len + (dot ? 1 : 0);
    }
    buf[n++] = 0;
    put16(buf + n, kTypePtr);
    put16(buf + n + 2, kClassIn | kUnicastResponse);
    return n + 4;
}

size_t discovery_nbns_query(uint8_t *buf, size_t capacity, uint16_t id)
{
    size_t n, i;

    if (capacity < kHeaderSize + 34 + 4)
        return 0;
    n = put_header(buf, id, 0);
    /* Name "*" padded with zeros, first-level encoded (RFC 1001 14.1). */
    buf[n++] = 32;
    buf[n++] = 'C';
    buf[n++] = 'K';
    for (i = 0; i < 15; i++) {
        buf[n++] = 'A';
        buf[n++] = 'A';
    }
    buf[n++] = 0;
    put16(buf + n, kTypeNbstat);
    put16(buf + n + 2, kClassIn);
    return n + 4;
}

/* First label of a name, as the instance name shown to the user. */
static void first_label(const uint8_t *buf, size_t size, size_t offset, char *str,
                        size_t capacity)
{
    Label label = next_label(buf, size, offset);
    size_t n = 0;

    if (label.offset != kInvalid)
        for (; n < label.length && n + 1 < capacity; n++)
            str[n] = (char)buf[label.offset + n];
    str[n] = 0;
}

int discovery_parse_mdns(const uint8_t *msg, size_t len, uint32_t from, DiscoveredServer *out)
{
    char owner[128], instance[128], target[64];
    size_t offset = kHeaderSize;
    unsigned questions, records, i;
    int found = 0;

    if (len < kHeaderSize || (msg[2] & 0x80) == 0)         /* QR: an answer */
        return 0;
    memset(out, 0, sizeof(*out));
    out->address = from;
    out->port = kSmbPort;
    out->found_by = kFoundByMdns;
    instance[0] = target[0] = 0;
    questions = get16(msg + 4);
    records = (unsigned)get16(msg + 6) + get16(msg + 8) + get16(msg + 10);
    for (i = 0; i < questions; i++) {
        if (!skip_name(msg, len, &offset) || offset + 4 > len)
            return 0;
        offset += 4;
    }
    /* Records in any order: PTR names the instance, its SRV gives the port
     * and the host, the host's A gives the address. Two passes, since the
     * additional records may come before or after. */
    for (i = 0; i < 2 * records; i++) {
        size_t data;
        uint16_t type, rdlen;

        if (i == records) {
            if (!found)
                return 0;
            offset = kHeaderSize;
            {
                unsigned q;

                for (q = 0; q < questions; q++) {
                    skip_name(msg, len, &offset);
                    offset += 4;
                }
            }
        }
        if (!extract_name(msg, len, &offset, owner, sizeof(owner)) || offset + 10 > len)
            return 0;
        type = get16(msg + offset);
        rdlen = get16(msg + offset + 8);
        data = offset + 10;
        if (data + rdlen > len)
            return 0;
        if (type == kTypePtr && same_name(owner, kSmbService) && !found) {
            size_t p = data;

            if (extract_name(msg, len, &p, instance, sizeof(instance))) {
                first_label(msg, len, data, out->name, sizeof(out->name));
                found = 1;
            }
        } else if (type == kTypeSrv && found && rdlen >= 7 && same_name(owner, instance)) {
            size_t p = data + 6;

            out->port = get16(msg + data + 4);
            if (extract_name(msg, len, &p, target, sizeof(target)))
                strcpy(out->host, target);
        } else if (type == kTypeA && rdlen == 4 && target[0] && same_name(owner, target)) {
            out->address = (uint32_t)msg[data] << 24 | (uint32_t)msg[data + 1] << 16 |
                           (uint32_t)msg[data + 2] << 8 | msg[data + 3];
        }
        offset = data + rdlen;
    }
    return found;
}

int discovery_parse_nbns(const uint8_t *msg, size_t len, uint32_t from, DiscoveredServer *out)
{
    size_t offset = kHeaderSize, data;
    unsigned count, i;

    if (len < kHeaderSize || (msg[2] & 0x80) == 0 || get16(msg + 6) == 0)
        return 0;
    if (!skip_name(msg, len, &offset) || offset + 11 > len)
        return 0;
    if (get16(msg + offset) != kTypeNbstat)
        return 0;
    data = offset + 10;
    count = msg[data];
    data++;
    if (data + 18 * (size_t)count > len)
        return 0;
    for (i = 0; i < count; i++, data += 18) {
        const uint8_t *entry = msg + data;
        int n = 15;

        if (entry[15] != kFileServerSuffix || (get16(entry + 16) & kGroupName))
            continue;
        while (n > 0 && entry[n - 1] == ' ')
            n--;
        memset(out, 0, sizeof(*out));
        memcpy(out->name, entry, (size_t)n);
        out->address = from;
        out->port = kSmbPort;
        out->found_by = kFoundByNetbios;
        return 1;
    }
    return 0;
}

int discovery_merge(DiscoveredServer *list, int count, int max, const DiscoveredServer *server)
{
    int i;

    for (i = 0; i < count; i++) {
        if (list[i].address != server->address)
            continue;
        /* mDNS gives the friendlier name and the host name: it wins. */
        if (server->found_by == kFoundByMdns && list[i].found_by == kFoundByNetbios) {
            uint8_t by = list[i].found_by;

            list[i] = *server;
            list[i].found_by = (uint8_t)(by | kFoundByMdns);
        } else {
            list[i].found_by = (uint8_t)(list[i].found_by | server->found_by);
        }
        return count;
    }
    if (count >= max)
        return count;
    list[count] = *server;
    return count + 1;
}

uint32_t discovery_lookup(const DiscoveredServer *list, int count, const char *host)
{
    int i;

    for (i = 0; i < count; i++)
        if (list[i].host[0] && same_name(list[i].host, host))
            return list[i].address;
    return 0;
}
