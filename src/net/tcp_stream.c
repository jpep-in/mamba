/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Asynchronous TCP over MacTCP (see tcp_stream.h and mactcp_defs.h).
 */
#include <Devices.h>
#include <Events.h>
#include <Memory.h>

#include <string.h>

#include "tcp_stream.h"

static short gIPP;
static OSErr gLastError;            /* last MacTCP result other than noErr */

void tcp_note_error(OSErr err)
{
    if (err != noErr)
        gLastError = err;
}

OSErr tcp_last_error(void)
{
    OSErr err = gLastError;

    gLastError = noErr;
    return err;
}

/* MacTCP completion routine: a C function with the parameter block on the
 * stack (TCPIOCompletionProc, kCStackBased in TCPPB.h). The block is the
 * first field of TcpCall: only that call is touched. */
static void call_completed(unsigned char *pb)
{
    ((TcpCall *)pb)->done = 1;
}

/* The first opening loads MacTCP and lets it allocate its data in the
 * current zone: with the system heap current, MacTCP outlives the
 * application that opened it, and does not depend on its heap. Observed:
 * opened from the Chooser in the Finder's heap, on the SE/30, the opening
 * failed with memFullErr (docs/en/notes/ch-02-chooser-connection.md). */
OSErr tcp_open_driver(void)
{
    THz zone = GetZone();
    OSErr err;

    SetZone(LMGetSysZone());                                /* SysZone, $2A6 */
    err = OpenDriver("\p.IPP", &gIPP);
    SetZone(zone);
    tcp_note_error(err);
    return err;
}

unsigned char *tcp_prepare(TcpCall *call, uint32_t stream)
{
    unsigned char *pb = (unsigned char *)call->pb;

    memset(pb, 0, kTCPPBSize);
    call->done = 0;
    pb_write32(pb, 28, stream);                             /* tcpStream */
    return pb;
}

OSErr tcp_start(TcpCall *call, short code)
{
    unsigned char *pb = (unsigned char *)call->pb;
    OSErr err;

    call->done = 0;
    pb_write32(pb, 12, (uint32_t)call_completed);           /* ioCompletion */
    pb_write16(pb, 24, (uint16_t)gIPP);                     /* ioCRefNum */
    pb_write16(pb, 26, (uint16_t)code);                     /* csCode */
    err = PBControlAsync((ParmBlkPtr)pb);
    if (err != noErr) {
        call->done = 1;                                     /* refused: nothing to wait for */
        tcp_note_error(err);
    }
    return err;
}

OSErr tcp_wait(TcpCall *call, long ticks, long *spins)
{
    unsigned long deadline = TickCount() + (unsigned long)ticks;
    long n = 0;

    while (!call->done && TickCount() < deadline)
        n++;
    if (spins != NULL)
        *spins = n;
    if (!call->done) {
        tcp_note_error(commandTimeout);
        return commandTimeout;
    }
    tcp_note_error((OSErr)pb_read16((unsigned char *)call->pb, 16));
    return (OSErr)pb_read16((unsigned char *)call->pb, 16); /* ioResult */
}

OSErr tcp_call(TcpCall *call, short code, long ticks)
{
    OSErr err = tcp_start(call, code);

    return err != noErr ? err : tcp_wait(call, ticks, NULL);
}

OSErr tcp_abort(uint32_t stream)
{
    static TcpCall call;

    tcp_prepare(&call, stream);
    return tcp_call(&call, TCPAbort, 600);
}

/* Local port of each connection, chosen here rather than by MacTCP, in the
 * dynamic range (49152-65535), one more per connection. Under Snow, MacTCP
 * took its ports in 1024-2047 and gave one again within a minute; the
 * emulator's NAT drops a SYN whose ports match a connection closed less than
 * 45 s before, and the open failed (docs/en/notes/sm-10-intermittent-
 * connection-refusal.md). A middlebox that keeps a closed connection a while
 * would do the same. */
uint16_t tcp_next_local_port(void)
{
    static uint16_t port;

    if (port == 0)
        port = (uint16_t)(49152U + (uint16_t)(TickCount() & 0x3FFF));
    else if (++port < 49152U)
        port = 49152U;
    return port;
}

OSErr tcp_connect(uint32_t host, uint16_t port, Ptr rcvbuf, long rcvlen, uint32_t *stream)
{
    static TcpCall call;
    unsigned char *pb = tcp_prepare(&call, 0);
    OSErr err;

    *stream = 0;
    pb_write32(pb, 32, (uint32_t)rcvbuf);                   /* rcvBuff */
    pb_write32(pb, 36, (uint32_t)rcvlen);                   /* rcvBuffLen */
    if ((err = tcp_call(&call, TCPCreate, 600)) != noErr)
        return err;
    *stream = pb_read32(pb, 28);
    pb = tcp_prepare(&call, *stream);
    pb[32] = 15;                                            /* ulpTimeoutValue (s) */
    pb[33] = 1;                                             /* ulpTimeoutAction: abort */
    pb[34] = kTCPTimeoutValueValid | kTCPTimeoutActionValid;
    pb[35] = 15;                                            /* commandTimeoutValue (s) */
    pb_write32(pb, 36, host);                               /* remoteHost */
    pb_write16(pb, 40, port);                               /* remotePort */
    pb_write16(pb, 46, tcp_next_local_port());              /* localPort */
    err = tcp_call(&call, TCPActiveOpen, 20 * 60L);
    if (err == commandTimeout)
        tcp_abort(*stream);
    if (err != noErr) {
        tcp_prepare(&call, *stream);
        tcp_call(&call, TCPRelease, 600);
        *stream = 0;
    }
    return err;
}

OSErr tcp_send(uint32_t stream, const void *data, unsigned short len, long ticks)
{
    static struct {
        TcpCall call;
        struct { uint16_t len; Ptr ptr; uint16_t end; } wds;
    } send;
    unsigned char *pb = tcp_prepare(&send.call, stream);

    send.wds.len = len;
    send.wds.ptr = (Ptr)data;
    send.wds.end = 0;
    pb[35] = 1;                                             /* pushFlag */
    pb_write32(pb, 38, (uint32_t)&send.wds);                /* wdsPtr */
    return tcp_call(&send.call, TCPSend, ticks);
}

OSErr tcp_receive(uint32_t stream, void *buf, unsigned short len, unsigned char timeout_s,
                  long ticks, unsigned short *got)
{
    static TcpCall call;
    unsigned char *pb = tcp_prepare(&call, stream);
    OSErr err;

    pb[32] = timeout_s;                                     /* commandTimeoutValue */
    pb_write32(pb, 36, (uint32_t)buf);                      /* rcvBuff */
    pb_write16(pb, 40, len);                                /* rcvBuffLen */
    err = tcp_call(&call, TCPRcv, ticks);
    if (err == commandTimeout) {
        /* Our bound expired: abort the connection, which ends the pending
         * call, then wait for it before giving the buffer back. */
        tcp_abort(stream);
        tcp_wait(&call, 600, NULL);
        *got = 0;
        return commandTimeout;
    }
    /* On error MacTCP leaves rcvBuffLen at the requested value (observed on
     * a connection cut, connectionClosing): count no bytes. */
    *got = err == noErr ? pb_read16(pb, 40) : 0;
    return err;
}

OSErr tcp_close_and_release(uint32_t stream)
{
    static TcpCall call;
    unsigned char *pb = tcp_prepare(&call, stream);

    pb[32] = 10;
    pb[33] = 1;
    pb[34] = kTCPTimeoutValueValid | kTCPTimeoutActionValid;
    if (tcp_call(&call, TCPClose, 15 * 60L) == commandTimeout)
        tcp_abort(stream);
    tcp_prepare(&call, stream);
    return tcp_call(&call, TCPRelease, 600);
}
