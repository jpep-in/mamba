/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Transport TCP de Mamba sur MacTCP : appels asynchrones (PBControlAsync)
 * avec routine de fin, attente bornée et abandon. Indépendant du File
 * Manager ; aucune variable globale de l'application dans la routine de fin.
 *
 * Une opération (MambaNetOp) possède son bloc d'appel : elle doit vivre
 * jusqu'à sa fin (done), jamais sur une pile qui disparaît avant.
 */
#ifndef MAMBA_NET_H
#define MAMBA_NET_H

#include <MacTypes.h>
#include <stdint.h>

#include "MambaTCP.h"

typedef struct MambaNetOp {
    uint32_t pb[kTCPPBSize / 4];    /* en tête : la routine de fin reçoit son adresse */
    volatile short done;            /* posé par la routine de fin */
} MambaNetOp;

/* Ouvre .IPP ; à appeler une fois. */
OSErr mnet_open(void);

/* Prépare l'opération pour un flux (0 pour TCPCreate) et rend son bloc. */
unsigned char *mnet_prepare(MambaNetOp *op, uint32_t stream);

/* Lance l'appel en asynchrone ; noErr si MacTCP l'a accepté. */
OSErr mnet_start(MambaNetOp *op, short code);

/* Attend la fin au plus ticks ; rend ioResult, ou commandTimeout si le délai
 * est dépassé (l'opération reste en cours : abandonner le flux). *spins
 * reçoit le nombre de tours d'attente, preuve que l'appel n'a pas bloqué. */
OSErr mnet_wait(MambaNetOp *op, long ticks, long *spins);

/* Appel complet : lance puis attend au plus ticks. */
OSErr mnet_call(MambaNetOp *op, short code, long ticks);

/* TCPAbort synchrone : termine la connexion et les appels en cours. */
OSErr mnet_abort(uint32_t stream);

/* Crée un flux avec rcvlen octets de tampon, le connecte à host:port
 * (délais en secondes) ; *stream nul si échec, flux alors libéré. */
OSErr mnet_connect(uint32_t host, uint16_t port, Ptr rcvbuf, long rcvlen, uint32_t *stream);

/* Envoie len octets (une seule WDS, dans op pendant l'appel). */
OSErr mnet_send(uint32_t stream, const void *data, unsigned short len, long ticks);

/* Reçoit jusqu'à len octets en un appel ; *got = octets reçus. timeout_s :
 * délai de MacTCP (0 : aucun), ticks : notre délai. */
OSErr mnet_recv(uint32_t stream, void *buf, unsigned short len, unsigned char timeout_s,
                long ticks, unsigned short *got);

/* Ferme (délai court) puis libère le flux ; rend l'erreur de TCPRelease. */
OSErr mnet_close_release(uint32_t stream);

#endif
