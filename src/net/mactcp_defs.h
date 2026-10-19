/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Minimal interface to the MacTCP driver (.IPP): the Retro68 toolchain has
 * no MacTCP.h. Codes and offsets come from the MacTCP Programmer's Guide
 * (Apple, 1989) and "MacTCP Cookbook", develop issue 6 (spring 1991). They
 * were validated under Snow by a real TCP exchange, then checked against
 * Apple's TCPPB.h and MacTCPCommonTypes.h (1993): csCode values, mac68k
 * offsets and error codes match (docs/en/notes/nt-01-mactcp-under-snow.md). Those Apple
 * files are not copied. The parameter block is a byte array: every field is
 * read and written at its offset, big-endian, independent of C struct
 * alignment.
 *
 * Parameter block (TCPiopb, 2-byte alignment):
 *   0 qLink, 4 qType, 6 ioTrap, 8 ioCmdAddr, 12 ioCompletion, 16 ioResult,
 *   18 ioNamePtr, 22 ioVRefNum, 24 ioCRefNum, 26 csCode, 28 tcpStream,
 *   32 csParam (per call, below). IP controls have no stream: their
 *   parameters start at 28 (observed under Snow).
 */
#ifndef MAMBA_MACTCP_DEFS_H
#define MAMBA_MACTCP_DEFS_H

#include <stdint.h>

enum {
    kTCPPBSize = 100,               /* at least the largest variant */

    /* IP controls (same driver) */
    ipctlGetAddr = 15,              /* 28 ourAddress, 32 ourNetMask */

    /* UDP controls (UDPPB.h of Apple's TCP sample, read and not copied;
     * offsets checked under Snow by MambaTest's discovery test) */
    UDPCreate = 20,                 /* 32 rcvBuff, 36 rcvBuffLen, 40 notifyProc, 44 localPort,
                                       46 userDataPtr; stream returned at 28 */
    UDPRead = 21,                   /* 32 timeOut (s), 34 remoteHost, 38 remotePort, 40 rcvBuff,
                                       44 rcvBuffLen (word) returned */
    UDPBfrReturn = 22,              /* 40 rcvBuff given back */
    UDPWrite = 23,                  /* 34 remoteHost, 38 remotePort, 40 wdsPtr, 44 checkSum */
    UDPRelease = 24,

    /* TCP controls */
    TCPCreate = 30,                 /* 32 rcvBuff, 36 rcvBuffLen, 40 notifyProc, 44 userDataPtr */
    TCPPassiveOpen = 31,
    TCPActiveOpen = 32,             /* 32 ulpTimeoutValue, 33 ulpTimeoutAction, 34 validityFlags,
                                       35 commandTimeoutValue, 36 remoteHost, 40 remotePort,
                                       42 localHost, 46 localPort, ... */
    TCPSend = 34,                   /* 32 ulpTimeoutValue, 33 ulpTimeoutAction, 34 validityFlags,
                                       35 pushFlag, 36 urgentFlag, 38 wdsPtr, 42 sendFree,
                                       46 sendLength */
    TCPRcv = 37,                    /* 32 commandTimeoutValue, 34 markFlag, 35 urgentFlag,
                                       36 rcvBuff, 40 rcvBuffLen (word) */
    TCPClose = 38,                  /* 32 ulpTimeoutValue, 33 ulpTimeoutAction, 34 validityFlags */
    TCPAbort = 39,
    TCPRelease = 42,                /* 32 rcvBuff, 36 rcvBuffLen returned */

    /* validityFlags */
    kTCPTimeoutValueValid = 0x80,
    kTCPTimeoutActionValid = 0x40,

    /* Common error codes */
    ipBadCnfgErr = -23001,
    ipBadAddr = -23004,
    connectionClosing = -23005,
    connectionExists = -23007,
    connectionDoesntExist = -23008,
    connectionTerminated = -23012,
    openFailed = -23015,
    commandTimeout = -23016
};

/* Big-endian parameter block fields, 2-byte aligned as the 68000 requires. */
static inline void pb_write16(unsigned char *pb, int off, uint16_t v)
{
    pb[off] = (unsigned char)(v >> 8);
    pb[off + 1] = (unsigned char)v;
}

static inline void pb_write32(unsigned char *pb, int off, uint32_t v)
{
    pb_write16(pb, off, (uint16_t)(v >> 16));
    pb_write16(pb, off + 2, (uint16_t)v);
}

static inline uint16_t pb_read16(const unsigned char *pb, int off)
{
    return (uint16_t)(pb[off] << 8 | pb[off + 1]);
}

static inline uint32_t pb_read32(const unsigned char *pb, int off)
{
    return (uint32_t)pb_read16(pb, off) << 16 | pb_read16(pb, off + 2);
}

#endif
