/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Transport TCP asynchrone de Mamba (voir MambaNet.h et MambaTCP.h).
 */
#include <Devices.h>
#include <Events.h>
#include <Memory.h>

#include <string.h>

#include "MambaNet.h"

static short gIPP;

/* Routine de fin de MacTCP : fonction C, bloc en paramètre sur la pile
 * (TCPIOCompletionProc, kCStackBased dans TCPPB.h). Le bloc est en tête de
 * MambaNetOp : on ne touche qu'à cette opération. */
static void mnet_completion(unsigned char *pb)
{
    ((MambaNetOp *)pb)->done = 1;
}

OSErr mnet_open(void)
{
    return OpenDriver("\p.IPP", &gIPP);
}

unsigned char *mnet_prepare(MambaNetOp *op, uint32_t stream)
{
    unsigned char *pb = (unsigned char *)op->pb;

    memset(pb, 0, kTCPPBSize);
    op->done = 0;
    tcp_w32(pb, 28, stream);                                /* tcpStream */
    return pb;
}

OSErr mnet_start(MambaNetOp *op, short code)
{
    unsigned char *pb = (unsigned char *)op->pb;
    OSErr err;

    op->done = 0;
    tcp_w32(pb, 12, (uint32_t)mnet_completion);             /* ioCompletion */
    tcp_w16(pb, 24, (uint16_t)gIPP);                        /* ioCRefNum */
    tcp_w16(pb, 26, (uint16_t)code);                        /* csCode */
    err = PBControlAsync((ParmBlkPtr)pb);
    if (err != noErr)
        op->done = 1;                                       /* refusé : pas de fin à attendre */
    return err;
}

OSErr mnet_wait(MambaNetOp *op, long ticks, long *spins)
{
    unsigned long deadline = TickCount() + (unsigned long)ticks;
    long n = 0;

    while (!op->done && TickCount() < deadline)
        n++;
    if (spins != NULL)
        *spins = n;
    if (!op->done)
        return commandTimeout;
    return (OSErr)tcp_r16((unsigned char *)op->pb, 16);    /* ioResult */
}

OSErr mnet_call(MambaNetOp *op, short code, long ticks)
{
    OSErr err = mnet_start(op, code);

    return err != noErr ? err : mnet_wait(op, ticks, NULL);
}

OSErr mnet_abort(uint32_t stream)
{
    static MambaNetOp op;

    mnet_prepare(&op, stream);
    return mnet_call(&op, TCPAbort, 600);
}

OSErr mnet_connect(uint32_t host, uint16_t port, Ptr rcvbuf, long rcvlen, uint32_t *stream)
{
    static MambaNetOp op;
    unsigned char *pb = mnet_prepare(&op, 0);
    OSErr err;

    *stream = 0;
    tcp_w32(pb, 32, (uint32_t)rcvbuf);                     /* rcvBuff */
    tcp_w32(pb, 36, (uint32_t)rcvlen);                     /* rcvBuffLen */
    if ((err = mnet_call(&op, TCPCreate, 600)) != noErr)
        return err;
    *stream = tcp_r32(pb, 28);
    pb = mnet_prepare(&op, *stream);
    pb[32] = 15;                                            /* ulpTimeoutValue (s) */
    pb[33] = 1;                                             /* ulpTimeoutAction : abandon */
    pb[34] = kTCPTimeoutValueValid | kTCPTimeoutActionValid;
    pb[35] = 15;                                            /* commandTimeoutValue (s) */
    tcp_w32(pb, 36, host);                                  /* remoteHost */
    tcp_w16(pb, 40, port);                                  /* remotePort */
    err = mnet_call(&op, TCPActiveOpen, 20 * 60L);
    if (err == commandTimeout)
        mnet_abort(*stream);
    if (err != noErr) {
        mnet_prepare(&op, *stream);
        mnet_call(&op, TCPRelease, 600);
        *stream = 0;
    }
    return err;
}

OSErr mnet_send(uint32_t stream, const void *data, unsigned short len, long ticks)
{
    static struct {
        MambaNetOp op;
        struct { uint16_t len; Ptr ptr; uint16_t end; } wds;
    } s;
    unsigned char *pb = mnet_prepare(&s.op, stream);

    s.wds.len = len;
    s.wds.ptr = (Ptr)data;
    s.wds.end = 0;
    pb[35] = 1;                                             /* pushFlag */
    tcp_w32(pb, 38, (uint32_t)&s.wds);                      /* wdsPtr */
    return mnet_call(&s.op, TCPSend, ticks);
}

OSErr mnet_recv(uint32_t stream, void *buf, unsigned short len, unsigned char timeout_s,
                long ticks, unsigned short *got)
{
    static MambaNetOp op;
    unsigned char *pb = mnet_prepare(&op, stream);
    OSErr err;

    pb[32] = timeout_s;                                     /* commandTimeoutValue */
    tcp_w32(pb, 36, (uint32_t)buf);                         /* rcvBuff */
    tcp_w16(pb, 40, len);                                   /* rcvBuffLen */
    err = mnet_call(&op, TCPRcv, ticks);
    if (err == commandTimeout) {
        /* Notre délai est dépassé : abandonner la connexion, ce qui termine
         * l'appel en cours, puis attendre sa fin avant de rendre le tampon. */
        mnet_abort(stream);
        mnet_wait(&op, 600, NULL);
        *got = 0;
        return commandTimeout;
    }
    /* En erreur, MacTCP laisse rcvBuffLen à la valeur demandée (constaté
     * sur une coupure, connectionClosing) : aucun octet n'est compté. */
    *got = err == noErr ? tcp_r16(pb, 40) : 0;
    return err;
}

OSErr mnet_close_release(uint32_t stream)
{
    static MambaNetOp op;
    unsigned char *pb = mnet_prepare(&op, stream);

    pb[32] = 10;
    pb[33] = 1;
    pb[34] = kTCPTimeoutValueValid | kTCPTimeoutActionValid;
    if (mnet_call(&op, TCPClose, 15 * 60L) == commandTimeout)
        mnet_abort(stream);
    mnet_prepare(&op, stream);
    return mnet_call(&op, TCPRelease, 600);
}
