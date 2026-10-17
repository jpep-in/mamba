/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Interface minimale du driver MacTCP (.IPP) pour Mamba : la toolchain
 * Retro68 ne fournit pas MacTCP.h. Codes et décalages d'après le MacTCP
 * Programmer's Guide (Apple, 1989) et « MacTCP Cookbook », develop no 6
 * (printemps 1991) ; validés sous Snow par un échange TCP réel, puis
 * confrontés à TCPPB.h et MacTCPCommonTypes.h d'Apple (1993) : csCode,
 * décalages en alignement mac68k et codes d'erreur identiques (voir
 * docs/notes/mactcp-snow.md). Ces fichiers Apple ne sont pas repris. Le bloc est un tableau d'octets : chaque champ
 * est lu et écrit à son décalage, gros-boutiste, sans dépendre de
 * l'alignement d'une structure C.
 *
 * Bloc d'appel (TCPiopb, 2 octets d'alignement) :
 *   0 qLink, 4 qType, 6 ioTrap, 8 ioCmdAddr, 12 ioCompletion, 16 ioResult,
 *   18 ioNamePtr, 22 ioVRefNum, 24 ioCRefNum, 26 csCode, 28 tcpStream,
 *   32 csParam (selon l'appel, ci-dessous). Les contrôles IP n'ont pas de
 *   flux : leurs paramètres commencent à 28 (constaté sous Snow).
 */
#ifndef MAMBA_TCP_H
#define MAMBA_TCP_H

#include <stdint.h>

enum {
    kTCPPBSize = 100,               /* au moins la plus grande variante */

    /* Contrôles IP (même driver) */
    ipctlGetAddr = 15,              /* 28 ourAddress, 32 ourNetMask */

    /* Contrôles TCP */
    TCPCreate = 30,                 /* 32 rcvBuff, 36 rcvBuffLen, 40 notifyProc, 44 userDataPtr */
    TCPPassiveOpen = 31,
    TCPActiveOpen = 32,             /* 32 ulpTimeoutValue, 33 ulpTimeoutAction, 34 validityFlags,
                                       35 commandTimeoutValue, 36 remoteHost, 40 remotePort,
                                       42 localHost, 46 localPort, … */
    TCPSend = 34,                   /* 32 ulpTimeoutValue, 33 ulpTimeoutAction, 34 validityFlags,
                                       35 pushFlag, 36 urgentFlag, 38 wdsPtr, 42 sendFree,
                                       46 sendLength */
    TCPRcv = 37,                    /* 32 commandTimeoutValue, 34 markFlag, 35 urgentFlag,
                                       36 rcvBuff, 40 rcvBuffLen (mot) */
    TCPClose = 38,                  /* 32 ulpTimeoutValue, 33 ulpTimeoutAction, 34 validityFlags */
    TCPAbort = 39,
    TCPRelease = 42,                /* 32 rcvBuff, 36 rcvBuffLen rendus */

    /* validityFlags */
    kTCPTimeoutValueValid = 0x80,
    kTCPTimeoutActionValid = 0x40,

    /* Codes d'erreur courants */
    ipBadAddr = -23004,
    connectionClosing = -23005,
    connectionExists = -23007,
    connectionDoesntExist = -23008,
    connectionTerminated = -23012,
    openFailed = -23015,
    commandTimeout = -23016
};

/* Accès gros-boutistes au bloc, alignés sur 2 comme l'exige le 68000. */
static inline void tcp_w16(unsigned char *pb, int off, uint16_t v)
{
    pb[off] = (unsigned char)(v >> 8);
    pb[off + 1] = (unsigned char)v;
}

static inline void tcp_w32(unsigned char *pb, int off, uint32_t v)
{
    tcp_w16(pb, off, (uint16_t)(v >> 16));
    tcp_w16(pb, off + 2, (uint16_t)v);
}

static inline uint16_t tcp_r16(const unsigned char *pb, int off)
{
    return (uint16_t)(pb[off] << 8 | pb[off + 1]);
}

static inline uint32_t tcp_r32(const unsigned char *pb, int off)
{
    return (uint32_t)tcp_r16(pb, off) << 16 | tcp_r16(pb, off + 2);
}

#endif
