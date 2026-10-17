/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Journal de MambaTrace, lu par MambaTest. Son adresse est rendue par le
 * Status kMambaCsTraceLog du driver .Mamba (csParam, un long), et publiée
 * dans le long qui précède l'entrée du hook (ToExtFS - 4) pour l'hôte.
 * vcbFndrInfo reste au Finder, qui y écrit par SetVolInfo.
 * Le drive de MambaTrace se reconnaît à dQFSID = kMambaFSID.
 */
#ifndef MAMBA_TRACE_H
#define MAMBA_TRACE_H

#include <stdint.h>

#define kMambaTraceMagic 0x4D425452L /* 'MBTR' */
/* Journal : 400 entrées pour le diagnostic, 32 dans le profil de production
 * (MAMBA_PRODUCTION) ; la capacité réelle est dans l'en-tête (capacity). */
#ifdef MAMBA_PRODUCTION
#define kMambaTraceMax 32
#else
#define kMambaTraceMax 400
#endif
#define kMambaFSID 0x4D4D /* 'MM', dQFSID et vcbFSID */

/* Control du driver .Mamba : uninstall de MambaTrace (volume unmounted). En
 * retour, csParam[0] vaut 1 si MambaTrace s'est unhook (ancienne valeur rendue
 * à ToExtFS), 0 si un autre hook est chaîné au-dessus : MambaTrace reste alors
 * dans la chaîne et transmet toute requête. Le code reste résident dans les deux cas. */
#define kMambaCsUninstall 128

/* Control du driver .Mamba : connexion au partage SMB. csParam reçoit
 * l'adresse d'un MambaConnect ; le résultat (0 ou -errno de libsmb2) est
 * rendu dans result. Le mot de passe est effacé de la structure. */
#define kMambaCsConnect 129

typedef struct MambaConnect {
    char server[32];   /* « a.b.c.d:port » */
    char share[32];
    char user[32];
    char password[64];
    int32_t result;
    int32_t ticks;     /* durée de la connexion et du montage */
    int16_t mount;     /* résultat du MountVol du volume SMB */
} MambaConnect;

/* Status du driver .Mamba : csParam reçoit l'adresse du journal. */
#define kMambaCsTraceLog 128

/* Status du driver .Mamba : csParam reçoit l'adresse des statistiques du
 * client SMB résident, mises à jour par l'appel (haut de pile, bloc). */
#define kMambaCsSmbStats 129

typedef struct MambaSmbStats {
    uint32_t calls;       /* requêtes du File Manager servies */
    uint32_t requests;    /* requêtes SMB */
    uint32_t bytes;       /* octets reçus du serveur */
    uint32_t cached;      /* octets servis par la lecture anticipée */
    uint32_t skipped;     /* noms non représentables en MacRoman */
    uint32_t overflows;   /* listes de dossier refusées, table pleine */
    uint32_t finder_infos; /* Finder Info retenus (AFP_AfpInfo ou AAPL) */
    int32_t aapl;         /* 1 AAPL readdirattr, -1 refusé, 0 pas essayé */
    uint32_t evictions;   /* évictions de la table des nœuds */
    uint32_t evicted;     /* nœuds de fichiers oubliés */
    uint32_t id_collisions; /* FileId dont l'ID dérivé était pris */
    uint32_t lazy_valences; /* sous-dossiers énumérés sans être lus */
    uint32_t max_ticks;   /* plus longue requête servie dans le hook */
    uint32_t stack_used;  /* pile privée touchée, en octets */
    uint32_t stack_size;
    uint32_t block_peak;  /* bloc de libsmb2 */
    uint32_t block_size;
    uint32_t block_used;  /* occupée au moment de l'appel */
    uint32_t reserved;    /* bloc et pile privée réservés, 0 si rendus */
    int32_t connected;    /* session SMB vivante */
    uint32_t losses;      /* connexions déclarées perdues */
    uint32_t releases;    /* bloc rendu au system heap */
} MambaSmbStats;

typedef struct MambaTraceEntry {
    uint16_t seq;
    int16_t trap;     /* ioTrap du bloc */
    int32_t d0;       /* D0 à l'entrée du hook */
    int32_t ret;      /* adresse de retour dans le File Manager */
    int32_t pb;       /* adresse du parameter block (A0) */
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
    int16_t lost;     /* entrées écrasées : le journal est circulaire et garde les
                         kMambaTraceMax plus récentes, la n-ième en (n % max) */
    int16_t drive;    /* drive inscrit par MambaTrace (dQFSID 'MM') */
    int16_t boot_mount; /* résultat du PBMountVol fait au démarrage */
    int16_t driver;   /* numéro de référence du driver .Mamba, 0 si absent */
    int16_t deferred; /* CmdDone différés (appels Async) */
    int16_t released; /* attentes avec parameter block sorti de la file */
    int16_t queued;   /* réveils avec File Manager occupé : PB mis en FSQueue */
    int32_t alloc_blocks;    /* adresses pour l'hôte : allocation blocks des forks, */
    int32_t nodes;    /* table des nœuds (MambaNode), */
    int32_t next;     /* chaînage des blocs (int16_t par bloc) */
    int16_t smb_ready; /* bloc et pile privée du client SMB réservés */
    int16_t capacity; /* entrées du journal (kMambaTraceMax de l'extension) */
    int16_t memory_volume; /* volume en mémoire présent (profil de diagnostic) */
    MambaTraceEntry entries[kMambaTraceMax];
} MambaTraceLog;

/* Fichier témoin servi en lecture seule à la racine du volume Mamba : même
 * motif que le témoin du Samba de experiments/libsmb2, contenu déterministe. */
#define kMambaWitnessName "Lisez-moi"
#define kMambaWitnessSize 2000L
#define kMambaWitnessDate 3874996800UL /* 2026-10-16 12:00, secondes depuis 1904 */

/* Arborescence : « Dossier » contient un nom de 31 octets, la limite HFS, et
 * « Sous-dossier », qui contient « Gros fichier » (8 Mo, plus que la mémoire
 * d'un Plus). Contenu de ce dernier calculé à partir de la position. */
#define kMambaLongName "Nom long de trente-et-un octets"
#define kMambaBigSize (8L * 1024 * 1024)

static inline unsigned char mamba_big_byte(long i)
{
    return (unsigned char)(i ^ (i >> 8) ^ (i >> 16));
}

static inline unsigned char mamba_witness_byte(long i)
{
    static const char pattern[] = "Mamba temoin 0123456789abcdef\n";
    return (unsigned char)pattern[i % (long)(sizeof(pattern) - 1)];
}

#endif
