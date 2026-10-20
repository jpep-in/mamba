/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * TCP over MacTCP: asynchronous calls (PBControlAsync) with a completion
 * routine, bounded waits and abort. Independent of the File Manager; the
 * completion routine touches no application global.
 *
 * A TcpCall owns its parameter block: it must live until it is done, never
 * on a stack that disappears first.
 */
#ifndef MAMBA_TCP_STREAM_H
#define MAMBA_TCP_STREAM_H

#include <MacTypes.h>
#include <stdint.h>

#include "mactcp_defs.h"

typedef struct TcpCall {
    uint32_t pb[kTCPPBSize / 4];    /* first: the completion routine gets its address */
    volatile short done;            /* set by the completion routine */
} TcpCall;

/* Opens .IPP; call once. */
OSErr tcp_open_driver(void);

/* Clears the call for a stream (0 for TCPCreate) and returns its block. */
unsigned char *tcp_prepare(TcpCall *call, uint32_t stream);

/* Starts the call asynchronously; noErr if MacTCP accepted it. */
OSErr tcp_start(TcpCall *call, short code);

/* Waits at most ticks; returns ioResult, or commandTimeout if the wait
 * expired (the call is still running: abort the stream). *spins receives
 * the number of wait iterations, proof that the call did not block. */
OSErr tcp_wait(TcpCall *call, long ticks, long *spins);

/* Starts the call and waits at most ticks. */
OSErr tcp_call(TcpCall *call, short code, long ticks);

/* Last MacTCP result other than noErr (driver opening, call refused, call
 * completed in error, timeout); reading it clears it. Shown to the user
 * when a connection fails. */
void tcp_note_error(OSErr err);
OSErr tcp_last_error(void);

/* Synchronous TCPAbort: ends the connection and its pending calls. */
OSErr tcp_abort(uint32_t stream);

/* Local port for the next TCPActiveOpen, in the dynamic range: one more
 * per connection, so that a port closed shortly before is not reused. */
uint16_t tcp_next_local_port(void);

/* Creates a stream with rcvlen bytes of buffer and connects it to
 * host:port; *stream is 0 on failure, the stream then released. */
OSErr tcp_connect(uint32_t host, uint16_t port, Ptr rcvbuf, long rcvlen, uint32_t *stream);

/* Sends len bytes (one WDS, kept in a static call during the send). */
OSErr tcp_send(uint32_t stream, const void *data, unsigned short len, long ticks);

/* Receives up to len bytes in one call; *got = bytes received.
 * timeout_s: MacTCP timeout (0: none), ticks: our own bound. */
OSErr tcp_receive(uint32_t stream, void *buf, unsigned short len, unsigned char timeout_s,
                  long ticks, unsigned short *got);

/* Closes (short timeout) then releases the stream; returns TCPRelease's error. */
OSErr tcp_close_and_release(uint32_t stream);

#endif
