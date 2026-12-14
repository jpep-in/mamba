/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Asynchronous MacTCP transport (src/net/tcp_stream.c) against the servers
 * of scripts/test-servers.py, one per port from the echo port: echo, echo
 * by fragments, silent host, closing host, nothing listening, bulk sender.
 */
#include <Memory.h>
#include <OSUtils.h>

#include <string.h>

#include "driver_client.h"
#include "system_files.h"
#include "tcp_stream.h"
#include "test_report.h"
#include "tests.h"

enum {
    kEchoPort, kFragmentPort, kSilentPort, kClosingPort, kRefusedPort, kBulkPort
};
enum { kReceiveBufferSize = 8192, kSendTicks = 15 * 60L };

static const char kMessage[] = "MAMBA-ECHO 0123456789\r\n";
#define kMessageLength ((long)sizeof(kMessage) - 1)

static void print_address(const char *what, uint32_t a, uint16_t port)
{
    line("tcp: %s %lu.%lu.%lu.%lu:%u", what, (unsigned long)(a >> 24),
         (unsigned long)(a >> 16 & 255), (unsigned long)(a >> 8 & 255), (unsigned long)(a & 255),
         port);
}

/* Receives exactly length bytes; *calls counts the TCPRcv (partial reads). */
static OSErr receive_all(uint32_t stream, unsigned char *buf, long length, long *got, int *calls)
{
    OSErr err = noErr;

    *got = 0;
    *calls = 0;
    while (err == noErr && *got < length) {
        unsigned short n;

        err = tcp_receive(stream, buf + *got, (unsigned short)(length - *got), 10, kSendTicks, &n);
        *got += n;
        (*calls)++;
    }
    return err;
}

static int test_local_address(void)
{
    static TcpCall call;
    unsigned char *pb;
    uint32_t address, mask;
    OSErr err = tcp_open_driver();

    line("tcp: OpenDriver .IPP err=%d", err);
    report_system_heap("after MacTCP opened");
    if (err != noErr)
        return 0;
    pb = tcp_prepare(&call, 0);
    err = tcp_call(&call, ipctlGetAddr, 600);
    address = pb_read32(pb, 28);                            /* ourAddress */
    mask = pb_read32(pb, 32);                               /* ourNetMask */
    print_address("local address", address, 0);
    check(err == noErr && address != 0 && mask != 0, "tcp IP address", err);
    return 1;
}

/* The receive is started asynchronously: it is still pending when TCPRcv
 * gives control back, proof that the application is not blocked. The loops
 * counted while waiting are only reported: when the echo comes back during
 * the synchronous send, as under Snow's newer NAT, there are none. */
static void test_async_echo(uint32_t host, uint16_t port, Ptr receive_buffer)
{
    static TcpCall call;
    static unsigned char reply[64];
    unsigned char *pb;
    uint32_t stream;
    long got = 0, spins = 0;
    OSErr err, send_err;
    int r, calls, pending;

    err = tcp_connect(host, port, receive_buffer, kReceiveBufferSize, &stream);
    if (err != noErr) {
        check(0, "tcp echo connection", err);
        return;
    }
    pb = tcp_prepare(&call, stream);
    pb[32] = 10;                                            /* commandTimeoutValue (s) */
    pb_write32(pb, 36, (uint32_t)reply);                    /* rcvBuff */
    pb_write16(pb, 40, kMessageLength);                     /* rcvBuffLen */
    err = tcp_start(&call, TCPRcv);
    pending = err == noErr && !call.done;
    send_err = tcp_send(stream, kMessage, kMessageLength, kSendTicks);
    if (err == noErr)
        err = tcp_wait(&call, kSendTicks, &spins);
    got = pb_read16(pb, 40);
    while (err == noErr && got < kMessageLength) {
        unsigned short n;

        err = tcp_receive(stream, reply + got, (unsigned short)(kMessageLength - got), 10,
                          kSendTicks, &n);
        got += n;
    }
    line("tcp: async echo err=%d send=%d received=%ld pending after TCPRcv=%d "
         "loops while waiting=%ld",
         err, send_err, got, pending, spins);
    check(err == noErr && send_err == noErr && got == kMessageLength &&
              memcmp(reply, kMessage, (size_t)got) == 0 && pending,
          "tcp async echo, application not blocked", err);
    {
        long round_trip[5] = { 0 };

        for (r = 0; r < 5 && err == noErr; r++) {
            long t1 = (long)TickCount();

            err = tcp_send(stream, kMessage, kMessageLength, kSendTicks);
            if (err == noErr)
                err = receive_all(stream, reply, kMessageLength, &got, &calls);
            round_trip[r] = (long)TickCount() - t1;
        }
        line("tcp: echo round trip (ticks) %ld %ld %ld %ld %ld err=%d", round_trip[0],
             round_trip[1], round_trip[2], round_trip[3], round_trip[4], err);
    }
    line("tcp: close err=%d", tcp_close_and_release(stream));
}

/* The echo comes back 3 bytes at a time. */
static void test_partial_reads(uint32_t host, uint16_t port, Ptr receive_buffer)
{
    static unsigned char reply[64];
    uint32_t stream;
    long got = 0;
    int calls = 0;
    OSErr err = tcp_connect(host, port, receive_buffer, kReceiveBufferSize, &stream);

    if (err != noErr) {
        check(0, "tcp fragments connection", err);
        return;
    }
    memset(reply, 0, sizeof(reply));
    err = tcp_send(stream, kMessage, kMessageLength, kSendTicks);
    if (err == noErr)
        err = receive_all(stream, reply, kMessageLength, &got, &calls);
    line("tcp: fragments err=%d received=%ld in %d TCPRcv", err, got, calls);
    check(err == noErr && got == kMessageLength && memcmp(reply, kMessage, (size_t)got) == 0 &&
              calls > 1,
          "tcp partial reads reassembled", err);
    tcp_close_and_release(stream);
}

/* Silent host: no MacTCP timeout, our own 3 s bound, then abort. */
static void test_silent_host(uint32_t host, uint16_t port, Ptr receive_buffer)
{
    static unsigned char reply[64];
    unsigned short n = 0;
    uint32_t stream;
    long ticks;
    OSErr err = tcp_connect(host, port, receive_buffer, kReceiveBufferSize, &stream), release;

    if (err != noErr) {
        check(0, "tcp silent connection", err);
        return;
    }
    tcp_send(stream, kMessage, kMessageLength, kSendTicks);
    ticks = (long)TickCount();
    err = tcp_receive(stream, reply, sizeof(reply), 0, 3 * 60L, &n);
    ticks = (long)TickCount() - ticks;
    release = tcp_close_and_release(stream);
    line("tcp: silent host err=%d after %ld ticks, release err=%d", err, ticks, release);
    check(err == commandTimeout && ticks >= 170 && ticks < 400 && release == noErr,
          "tcp silent host: timeout, abort and release", err);
}

/* The server closes without answering. */
static void test_closing_host(uint32_t host, uint16_t port, Ptr receive_buffer)
{
    static unsigned char reply[64];
    unsigned short n = 0;
    uint32_t stream;
    OSErr err = tcp_connect(host, port, receive_buffer, kReceiveBufferSize, &stream), release;

    if (err != noErr) {
        check(0, "tcp closing connection", err);
        return;
    }
    tcp_send(stream, kMessage, kMessageLength, kSendTicks);
    err = tcp_receive(stream, reply, sizeof(reply), 10, kSendTicks, &n);
    release = tcp_close_and_release(stream);
    line("tcp: close by server err=%d received=%u release err=%d", err, n, release);
    check(err != noErr && err != commandTimeout && n == 0 && release == noErr,
          "tcp close by the server detected", err);
}

static void test_refused_connection(uint32_t host, uint16_t port, Ptr receive_buffer)
{
    uint32_t stream;
    long ticks = (long)TickCount();
    OSErr err = tcp_connect(host, port, receive_buffer, kReceiveBufferSize, &stream);

    ticks = (long)TickCount() - ticks;
    line("tcp: refused err=%d after %ld ticks stream=%08lX", err, ticks, (unsigned long)stream);
    /* MacTCP answers openFailed; Open Transport's MacTCP compatibility,
     * under System 7.5.3, connectionTerminated. */
    check((err == openFailed || err == connectionTerminated) && stream == 0 && ticks < 20 * 60L,
          "tcp connection refused", err);
}

/* Raw throughput: 64 KB sent at once by the host, received until it closes,
 * content checked byte by byte; for three stream buffer sizes. The 8 KB
 * buffer is only measured: Mamba's sockets use 32 KB (socket_shim.c), and
 * under Open Transport an 8 KB buffer stops receiving after 8,760 bytes. */
static void test_bulk_receive(uint32_t host, uint16_t port, long buffer_size, int checked)
{
    static unsigned char chunk[4096];
    long ok = 1, total = 0, receives = 0, ticks, i;
    uint32_t stream;
    Ptr buffer = NewPtr(buffer_size);
    OSErr err;

    if (buffer == NULL) {
        check(0, "tcp raw throughput 64 KB: stream buffer", memFullErr);
        return;
    }
    err = tcp_connect(host, port, buffer, buffer_size, &stream);
    line("tcp: stream buffer %ld bytes", buffer_size);
    if (err != noErr) {
        check(0, "tcp raw throughput 64 KB: connection", err);   /* never ignored silently */
        DisposePtr(buffer);
        return;
    }
    ticks = (long)TickCount();
    for (;;) {
        unsigned short got;

        err = tcp_receive(stream, chunk, sizeof(chunk), 30, 40 * 60L, &got);
        if (err != noErr || got == 0)
            break;
        for (i = 0; i < got; i++)
            ok = ok && chunk[i] == (unsigned char)((total + i) * 7 + 3);
        total += got;
        receives++;
    }
    ticks = (long)TickCount() - ticks;
    line("tcp: throughput %ld bytes in %ld ticks (%ld bytes/s), %ld TCPRcv, end %d", total,
         ticks, ticks > 0 ? total * 60 / ticks : 0, receives, err);
    if (checked)
        check(total == 65536 && ok, "tcp raw throughput 64 KB", err);
    tcp_close_and_release(stream);
    DisposePtr(buffer);
}

void test_network(void)
{
    static const long buffer_sizes[3] = { 8192, 32768, 65536 };
    uint32_t host;
    uint16_t base, smb_port;
    Ptr receive_buffer;
    int k;

    if (!read_bench_host(&host, &base, &smb_port)) {
        line("tcp: no \"Mamba Host\" file (MAMBA_HOST of the bench), skipped");
        return;
    }
    if (!test_local_address())
        return;
    receive_buffer = NewPtr(kReceiveBufferSize);
    if (receive_buffer == NULL)
        return;
    print_address("host", host, base);
    test_async_echo(host, (uint16_t)(base + kEchoPort), receive_buffer);
    test_partial_reads(host, (uint16_t)(base + kFragmentPort), receive_buffer);
    test_silent_host(host, (uint16_t)(base + kSilentPort), receive_buffer);
    test_closing_host(host, (uint16_t)(base + kClosingPort), receive_buffer);
    test_refused_connection(host, (uint16_t)(base + kRefusedPort), receive_buffer);
    for (k = 0; k < 3; k++)
        test_bulk_receive(host, (uint16_t)(base + kBulkPort), buffer_sizes[k],
                          buffer_sizes[k] >= 32768);
    if (smb_port != 0)
        test_smb_negotiate(host, smb_port, receive_buffer);
    DisposePtr(receive_buffer);
    if (smb_port != 0) {
        test_smb_session(host, smb_port);
        test_resident_smb(host, smb_port, kWitnessShare, 1);
        test_discovery(host);
    }
}
