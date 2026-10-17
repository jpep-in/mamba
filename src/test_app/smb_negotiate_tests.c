/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * SMB2 NEGOTIATE (MS-SMB2 2.2.3) to the witness Samba, without libsmb2:
 * direct transport header (4 bytes, big-endian length), 64-byte SMB2
 * header, 36-byte body and two dialects, 2.0.2 and 2.1. SMB fields are
 * little-endian, encoded one by one.
 */
#include <string.h>

#include "tcp_stream.h"
#include "test_report.h"
#include "tests.h"

enum { kHeaderSize = 64, kBodySize = 40, kTransportSize = 4, kTicks = 15 * 60L };

static void put_le16(unsigned char *p, uint16_t v)
{
    p[0] = (unsigned char)v;
    p[1] = (unsigned char)(v >> 8);
}

static uint16_t get_le16(const unsigned char *p) { return (uint16_t)(p[0] | p[1] << 8); }

static uint32_t get_le32(const unsigned char *p)
{
    return (uint32_t)get_le16(p) | (uint32_t)get_le16(p + 2) << 16;
}

static void build_negotiate(unsigned char *request)
{
    unsigned char *header = request + kTransportSize, *body = header + kHeaderSize;

    memset(request, 0, kTransportSize + kHeaderSize + kBodySize);
    request[3] = kHeaderSize + kBodySize;                   /* message length */
    memcpy(header, "\xFESMB", 4);                           /* ProtocolId */
    put_le16(header + 4, kHeaderSize);                      /* StructureSize */
    put_le16(header + 12, 0);                               /* Command: NEGOTIATE */
    put_le16(header + 14, 1);                               /* CreditRequest */
    put_le16(body + 0, 36);                                 /* StructureSize */
    put_le16(body + 2, 2);                                  /* DialectCount */
    put_le16(body + 4, 1);                                  /* SecurityMode: signing enabled */
    memcpy(body + 12, "MAMBA-SE-ou-PLUS", 16);              /* ClientGuid */
    put_le16(body + 36, 0x0202);                            /* Dialects */
    put_le16(body + 38, 0x0210);
}

/* Receives until *got reaches want bytes. */
static OSErr receive_up_to(uint32_t stream, unsigned char *buf, long want, long *got)
{
    OSErr err = noErr;

    while (err == noErr && *got < want) {
        unsigned short n;

        err = tcp_receive(stream, buf + *got, (unsigned short)(want - *got), 10, kTicks, &n);
        *got += n;
    }
    return err;
}

void test_smb_negotiate(uint32_t host, uint16_t port, Ptr receive_buffer)
{
    static unsigned char request[kTransportSize + kHeaderSize + kBodySize], response[512];
    const unsigned char *header = response + kTransportSize, *body = header + kHeaderSize;
    uint32_t stream;
    long got = 0, length;
    OSErr err;

    build_negotiate(request);
    err = tcp_connect(host, port, receive_buffer, 8192, &stream);
    line("smb: connect port %u err=%d", port, err);
    if (err != noErr) {
        check(0, "smb connection to the witness Samba", err);
        return;
    }
    err = tcp_send(stream, request, sizeof(request), kTicks);
    if (err == noErr)
        err = receive_up_to(stream, response, kTransportSize, &got);
    length = (long)response[1] << 16 | (long)response[2] << 8 | response[3];
    if (err == noErr && length >= kHeaderSize + 8 &&
        length + kTransportSize <= (long)sizeof(response))
        err = receive_up_to(stream, response, length + kTransportSize, &got);
    line("smb: response err=%d length=%ld protocol=%02X%c%c%c command=%u status=%08lX "
         "dialect=%04X security=%04X",
         err, length, header[0], header[1], header[2], header[3], get_le16(header + 12),
         (unsigned long)get_le32(header + 8), get_le16(body + 4), get_le16(body + 2));
    check(err == noErr && memcmp(header, "\xFESMB", 4) == 0 && get_le16(header + 12) == 0 &&
              get_le32(header + 8) == 0 &&
              (get_le16(body + 4) == 0x0202 || get_le16(body + 4) == 0x0210),
          "smb NEGOTIATE accepted by the witness Samba", err);
    line("smb: close err=%d", tcp_close_and_release(stream));
}
