/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Journal de MambaTrace, lu par MambaTest. Son adresse est publiée dans
 * vcbFndrInfo[1] du volume Mamba, avec la signature dans vcbFndrInfo[0], et
 * dans le long qui précède l'entrée du crochet (ToExtFS - 4) pour l'hôte.
 * Le lecteur de MambaTrace se reconnaît à dQFSID = kMambaFSID.
 */
#ifndef MAMBA_TRACE_H
#define MAMBA_TRACE_H

#include <stdint.h>

#define kMambaTraceMagic 0x4D425452L /* 'MBTR' */
#define kMambaTraceMax 96
#define kMambaFSID 0x4D4D /* 'MM', dQFSID et vcbFSID */

/* Control du pilote .Mamba : retrait de MambaTrace (volume démonté). En
 * retour, csParam[0] vaut 1 si ToExtFS a retrouvé son ancienne valeur, 0 si
 * un autre crochet a été chaîné au-dessus : MambaTrace reste alors dans la
 * chaîne et transmet toute requête. Le code reste résident dans les deux cas. */
#define kMambaCsRemove 128

typedef struct MambaTraceEntry {
    uint16_t seq;
    int16_t trap;     /* ioTrap du bloc */
    int32_t d0;       /* D0 à l'entrée du crochet */
    int32_t ret;      /* adresse de retour dans le File Manager */
    int32_t pb;       /* adresse du bloc de paramètres (A0) */
    int16_t qtype;
    int16_t ioresult;
    int16_t vref;     /* ioVRefNum */
    int16_t refnum;   /* ioRefNum (offset 24) */
    int16_t answer;   /* réponse : résultat, ou 1 si transmis */
    char name[16];    /* ioNamePtr, tronqué */
} MambaTraceEntry;

typedef struct MambaTraceLog {
    int32_t magic;
    int32_t old_hook; /* ToExtFS trouvé au démarrage */
    int16_t count;
    int16_t lost;
    int16_t drive;    /* lecteur inscrit par MambaTrace (dQFSID 'MM') */
    int16_t boot_mount; /* résultat du PBMountVol fait au démarrage */
    int16_t driver;   /* numéro de référence du pilote .Mamba, 0 si absent */
    int16_t deferred; /* fins de commande différées (appels Async) */
    MambaTraceEntry entries[kMambaTraceMax];
} MambaTraceLog;

/* Fichier témoin servi en lecture seule à la racine du volume Mamba : même
 * motif que le témoin du Samba de experiments/libsmb2, contenu déterministe. */
#define kMambaWitnessName "Lisez-moi"
#define kMambaWitnessSize 2000L
#define kMambaWitnessDate 3874996800UL /* 2026-10-16 12:00, secondes depuis 1904 */

static inline unsigned char mamba_witness_byte(long i)
{
    static const char pattern[] = "Mamba temoin 0123456789abcdef\n";
    return (unsigned char)pattern[i % (long)(sizeof(pattern) - 1)];
}

#endif
