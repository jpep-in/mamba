/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * MambaTrace — le plus petit système de fichiers externe de Mamba (M1).
 * Extension (INIT) qui se chaîne à ToExtFS et inscrit un lecteur sans pilote
 * dont dQFSID vaut 'MM'. PBMountVol sur ce lecteur monte le volume « Mamba »,
 * en mémoire, qui sert en lecture seule un fichier témoin ; chaque appel
 * transmis par le File Manager est noté dans un journal.
 *
 * Contrat (docs/notes/interface-externe-system6.md, sources d'époque) : appel
 * en fin de commande avec D0 = ExtFSErr ou sélecteur de _HFSDispatch, A0 =
 * bloc de l'appelant, D1 = FCB libre pour Open ; le volume visé est dans
 * ReqstVol. Résultat dans D0 ; extFSErr (-58) signifie « pas pour moi ». Tous
 * les autres registres sont préservés. Aucune allocation, aucun appel au File
 * Manager ni entrée-sortie dans le crochet : tout est réservé au démarrage.
 */
#include <Devices.h>
#include <Files.h>
#include <Memory.h>
#include <OSUtils.h>
#include <Resources.h>

#include <stdint.h>
#include <string.h>

#include "Retro68Runtime.h"
#include "MambaTrace.h"
#include "MambaIcon.h"

enum {
    kToExtFS = 0x3F2,
    kReqstVol = 0x3EE,
    kVCBQHdr = 0x356,
    kDrvQHdr = 0x308,
    kExtFSErr = -58,
    kMountVolTrap = 0x0F, /* octet bas de _MountVol ($A00F) */
    kMambaVRefNum = -77
};

/* Données résidentes : dans le BSS, alloué en tas système par la relocation
 * Retro68 puisque l'INIT y est chargée (attribut sysheap). */
MambaTraceLog gLog; /* global : référencé par l'assembleur */
static VCB gVCB;
static int gMounted;
static short gDriveNum;

/* Élément de la file des lecteurs, précédé de ses 4 octets d'état (IM II). */
static struct {
    char flags[4];
    DrvQEl q;
} gDrive;

/* Ancien crochet, lu par l'assembleur ci-dessous : symbole global. */
long mamba_old_hook;

/*
 * Entrée appelée par le File Manager. Pile à l'entrée : adresse de retour.
 * Une case de saut est réservée sous les registres sauvés : pour transmettre
 * la requête, on y écrit l'ancien crochet et un rts y saute avec tous les
 * registres d'origine, l'adresse de retour de l'appelant restant en place.
 */
__asm__(
    "    .text\n"
    "    .globl mamba_hook\n"
    "    .long gLog\n"                     /* journal, lu par l'hôte à ToExtFS - 4 */
    "mamba_hook:\n"
    "    subq.l #4,%sp\n"                  /* case de saut */
    "    movem.l %d0-%d7/%a0-%a6,-(%sp)\n" /* 60 octets */
    "    subq.l #4,%sp\n"                  /* résultat */
    "    move.l %sp,-(%sp)\n"              /* &résultat */
    "    move.l 72(%sp),-(%sp)\n"          /* adresse de retour de l'appelant */
    "    move.l %d1,-(%sp)\n"              /* FCB libre (Open) */
    "    move.l %a0,-(%sp)\n"              /* bloc de paramètres */
    "    move.l %d0,-(%sp)\n"              /* code reçu */
    "    jsr mamba_hook_c\n"
    "    lea 20(%sp),%sp\n"
    "    move.l (%sp)+,%d1\n"              /* résultat ; pile : registres, case, retour */
    "    cmp.l #2,%d0\n"
    "    beq.s 4f\n"
    "    tst.l %d0\n"
    "    beq.s 1f\n"
    "    move.l %d1,(%sp)\n"               /* D0 sauvé := résultat */
    "    bra.s 2f\n"
    "1:  move.l mamba_old_hook,%d1\n"
    "    ble.s 3f\n"
    "    move.l %d1,60(%sp)\n"             /* case de saut := ancien crochet */
    "    movem.l (%sp)+,%d0-%d7/%a0-%a6\n"
    "    rts\n"                            /* saute à l'ancien crochet */
    "3:  move.l #-58,(%sp)\n"              /* aucun autre système : extFSErr */
    "2:  movem.l (%sp)+,%d0-%d7/%a0-%a6\n"
    "    addq.l #4,%sp\n"                  /* case de saut, sans toucher aux codes */
    "    tst.w %d0\n"
    "    rts\n"
    /* Fin de commande différée (FileMgrHooks.a, figure 1) : dépiler l'adresse
     * de fin de commande, la garder, et rendre la main au contexte asynchrone
     * par rts. Le File Manager reste occupé jusqu'au saut ultérieur. */
    "4:  clr.l (%sp)\n"                    /* D0 sauvé := 0, requête acceptée */
    "    movem.l (%sp)+,%d0-%d7/%a0-%a6\n"
    "    addq.l #4,%sp\n"                  /* case de saut */
    "    move.l (%sp)+,mamba_cmddone\n"    /* adresse de fin de commande */
    "    rts\n"                            /* vers le contexte asynchrone */

    /* Tâche VBL, appelée quand vblCount atteint 0 : saute à la fin de commande
     * gardée avec D0 = résultat, puis reste dormante (vblCount = 0). La fin de
     * commande de la ROM poste ioResult, appelle la routine de fin, lance la
     * requête suivante et se termine par rts. */
    "    .globl mamba_vbl\n"
    "mamba_vbl:\n"
    "    movem.l %d0-%d7/%a0-%a6,-(%sp)\n"
    "    move.l mamba_cmddone,%d1\n"
    "    ble.s 5f\n"
    "    clr.l mamba_cmddone\n"
    "    move.l %d1,%a1\n"
    "    move.w mamba_deferred_result,%d0\n"
    "    ext.l %d0\n"
    "    jsr (%a1)\n"
    "5:  movem.l (%sp)+,%d0-%d7/%a0-%a6\n"
    "    rts\n");

/* Fin de commande différée : adresse gardée, résultat et tâche VBL dormante. */
long mamba_cmddone;
short mamba_deferred_result;
extern void mamba_vbl(void);
static VBLTask gVBL;
static int gDeferNext;
static int gRemoved; /* retiré : crochet transparent */

/* Délai de démonstration avant la fin d'un Read asynchrone (ticks). */
enum { kAsyncDelayTicks = 30, kAsyncBit = 0x0400 };

static int16_t rd16(const char *p) { return *(const int16_t *)p; }
static int32_t rd32(const char *p) { return *(const int32_t *)p; }
static void wr16(char *p, int16_t v) { *(int16_t *)p = v; }
static void wr32(char *p, int32_t v) { *(int32_t *)p = v; }

static void record(long d0, const char *pb, long ret, short answer)
{
    MambaTraceEntry *e;
    const unsigned char *name;
    int n;

    if (gLog.count >= kMambaTraceMax) {
        gLog.lost++;
        return;
    }
    e = &gLog.entries[gLog.count];
    e->seq = (uint16_t)(gLog.count + gLog.lost);
    e->d0 = d0;
    e->ret = ret;
    e->pb = (long)pb;
    e->qtype = rd16(pb + 4);
    e->trap = rd16(pb + 6);
    e->ioresult = rd16(pb + 16);
    e->vref = rd16(pb + 22);
    e->refnum = rd16(pb + 24);
    e->answer = answer;
    name = (const unsigned char *)rd32(pb + 18);
    n = 0;
    if (name != NULL) {
        n = name[0] < sizeof(e->name) - 1 ? name[0] : sizeof(e->name) - 1;
        memcpy(e->name, name + 1, (size_t)n);
    }
    e->name[n] = '\0';
    gLog.count++;
}

static void mount(void)
{
    static const unsigned char name[] = "\pMamba";

    memset(&gVCB, 0, sizeof(gVCB));
    gVCB.qType = 5; /* fsQType */
    gVCB.vcbSigWord = kMambaFSID;
    gVCB.vcbAtrb = 0x8080; /* verrouillé par logiciel et par matériel */
    /* Taille et dates lues par le Finder (Lire les informations) : blocs de
     * 512 octets occupés par les deux fichiers, aucun libre ; même date que
     * les fichiers. */
    gVCB.vcbNmAlBlks = (uint16_t)(1 + (kMambaWitnessSize + 511) / 512); /* Desktop 1, témoin 4 */
    gVCB.vcbFreeBks = 0;
    gVCB.vcbNmFls = 2;
    gVCB.vcbNmRtDirs = 0;
    gVCB.vcbFilCnt = 2;
    gVCB.vcbDirCnt = 0;
    gVCB.vcbCrDate = kMambaWitnessDate;
    gVCB.vcbLsMod = kMambaWitnessDate;
    gVCB.vcbVolBkUp = 0;
    gVCB.vcbAlBlkSiz = 512;
    gVCB.vcbClpSiz = 512;
    memcpy(gVCB.vcbVN, name, (size_t)name[0] + 1);
    gVCB.vcbDrvNum = gDriveNum;
    gVCB.vcbDRefNum = gDrive.q.dQRefNum; /* pilote .Mamba */
    gVCB.vcbFSID = kMambaFSID;
    gVCB.vcbVRefNum = kMambaVRefNum;
    /* Repère pour MambaTest : signature et adresse du journal. */
    gVCB.vcbFndrInfo[0] = kMambaTraceMagic;
    gVCB.vcbFndrInfo[1] = (LONGINT)&gLog;
    Enqueue((QElemPtr)&gVCB, (QHdrPtr)kVCBQHdr);
    gMounted = 1;
}

/* ---- Service en lecture seule du volume Mamba (M1) ------------------- */

enum {
    kFCBSPtr = 0x34E,
    kFSFCBLen = 0x3F6,
    kRootDirID = 2,
    kWitnessFileNum = 16,
    kBusyBit = 0x0040 /* vcbAtrb : fichiers ouverts */
};


static char *fcb_base(void) { return *(char **)kFCBSPtr; }

/* FCB du numéro d'accès s'il désigne un fichier ouvert du volume Mamba. */
static char *our_fcb(int16_t refnum)
{
    char *base = fcb_base();
    int16_t len = rd16(base);

    if (refnum < 2 || refnum + rd16((char *)kFSFCBLen) > len)
        return NULL;
    if (rd32(base + refnum) == 0 || rd32(base + refnum + 20) != (int32_t)&gVCB)
        return NULL;
    return base + refnum;
}

static int any_open(void)
{
    char *base = fcb_base();
    int16_t len = rd16(base), step = rd16((char *)kFSFCBLen), off;

    for (off = 2; off + step <= len; off += step)
        if (rd32(base + off) != 0 && rd32(base + off + 20) == (int32_t)&gVCB)
            return 1;
    return 0;
}

/*
 * Fichiers du volume, à la racine, dans l'ordre du catalogue HFS :
 * - « Desktop », invisible, type FNDR/ERIK : le Finder de System 6 exige ce
 *   fichier sur un volume verrouillé (sinon « Please unlock the disk »), et
 *   juge « à réparer » un fichier de ressources vide. Sa resource fork ne
 *   contient que 'STR ' 0 = « Finder 1.0 », comme un Desktop créé par le
 *   Finder (format : IM I-128 ; voir docs/notes/interface-externe-system6.md).
 * - « Lisez-moi », le témoin de 2 000 octets.
 */
enum { kDesktopFileNum = 17, kDesktopRsrcSize = 322, kFileCount = 2 };

/* En-tête (données à 256, carte à 272, 16 et 50 octets), données, carte. */
static const unsigned char kDesktopRsrc[kDesktopRsrcSize] = {
    [0] = 0, 0, 1, 0,  0, 0, 1, 16,  0, 0, 0, 16,  0, 0, 0, 50,
    [256] = 0, 0, 0, 11,  10, 'F', 'i', 'n', 'd', 'e', 'r', ' ', '1', '.', '0',
    [272] = 0, 0, 1, 0,  0, 0, 1, 16,  0, 0, 0, 16,  0, 0, 0, 50, /* copie de l'en-tête */
    [288] = 0, 0, 0, 0,  0, 0,  0, 0,  0, 28,  0, 50,  /* poignée, fichier, attributs, listes */
    [300] = 0, 0,                                         /* un seul type */
    [302] = 'S', 'T', 'R', ' ',  0, 0,  0, 10,            /* 'STR ', une ressource, références */
    [310] = 0, 0,  0xFF, 0xFF,  0, 0, 0, 0,  0, 0, 0, 0,  /* id 0, sans nom, données à 0 */
};

typedef struct MambaFile {
    const char *name;
    int32_t num;
    int32_t data_size;
    int32_t rsrc_size;
    const char *type_creator;
    uint16_t finder_flags;
} MambaFile;

static const MambaFile kFiles[kFileCount] = {
    { "Desktop", kDesktopFileNum, 0, kDesktopRsrcSize, "FNDRERIK", 0x4000 /* invisible */ },
    { kMambaWitnessName, kWitnessFileNum, kMambaWitnessSize, 0, "TEXTttxt", 0 },
};

static unsigned char desktop_rsrc_byte(int32_t i)
{
    return kDesktopRsrc[i];
}

static unsigned char file_byte(const MambaFile *mf, int rsrc, int32_t i)
{
    if (mf->num == kDesktopFileNum)
        return rsrc ? desktop_rsrc_byte(i) : 0;
    return rsrc ? 0 : mamba_witness_byte(i);
}

static const MambaFile *file_by_num(int32_t num)
{
    int i;

    for (i = 0; i < kFileCount; i++)
        if (kFiles[i].num == num)
            return &kFiles[i];
    return NULL;
}

/* Dernier élément d'un chemin (« Mamba:Lisez-moi » → « Lisez-moi »), comparé
 * sans tenir compte de la casse ASCII. */
static const MambaFile *file_by_name(const unsigned char *name)
{
    int i, j, n, start = 1;

    if (name == NULL)
        return NULL;
    for (j = 1; j <= name[0]; j++)
        if (name[j] == ':')
            start = j + 1;
    n = name[0] - start + 1;
    for (i = 0; i < kFileCount; i++) {
        const char *want = kFiles[i].name;

        if ((int)strlen(want) != n)
            continue;
        for (j = 0; j < n; j++) {
            unsigned char c = name[start + j], w = (unsigned char)want[j];
            if (c >= 'a' && c <= 'z') c = (unsigned char)(c - 32);
            if (w >= 'a' && w <= 'z') w = (unsigned char)(w - 32);
            if (c != w)
                break;
        }
        if (j == n)
            return &kFiles[i];
    }
    return NULL;
}

/* Nom vide, réduit au volume (« Mamba: ») ou absent : la racine. */
static int is_root_name(const unsigned char *name)
{
    return name == NULL || name[0] == 0 || name[name[0]] == ':';
}

static void put_name(char *pb, const char *s)
{
    unsigned char *out = (unsigned char *)rd32(pb + 18);
    size_t n = strlen(s);

    if (out != NULL) {
        out[0] = (unsigned char)n;
        memcpy(out + 1, s, n);
    }
}

static int16_t open_refnum(int32_t num)
{
    char *base = fcb_base();
    int16_t len = rd16(base), step = rd16((char *)kFSFCBLen), off;

    for (off = 2; off + step <= len; off += step)
        if (rd32(base + off) == num && rd32(base + off + 20) == (int32_t)&gVCB)
            return off;
    return 0;
}

static int32_t phys(int32_t size) { return (size + 511) & ~511L; }

/* Champs communs à GetFileInfo (bloc de 80 octets) et GetCatInfo. */
static void fill_file(char *pb, const MambaFile *mf, int catalog)
{
    int16_t refnum = open_refnum(mf->num);

    wr16(pb + 24, refnum);                                  /* ioFRefNum */
    pb[30] = (char)(0x01 | (refnum ? 0x80 : 0));            /* verrouillé, ouvert */
    memset(pb + 32, 0, 16);                                 /* ioFlFndrInfo */
    memcpy(pb + 32, mf->type_creator, 8);
    wr16(pb + 40, (int16_t)mf->finder_flags);               /* fdFlags */
    wr32(pb + 48, mf->num);                                 /* ioFlNum / ioDirID */
    wr16(pb + 52, 0);
    wr32(pb + 54, mf->data_size);                           /* ioFlLgLen */
    wr32(pb + 58, phys(mf->data_size));
    wr16(pb + 62, 0);
    wr32(pb + 64, mf->rsrc_size);                           /* ioFlRLgLen */
    wr32(pb + 68, phys(mf->rsrc_size));
    wr32(pb + 72, (int32_t)kMambaWitnessDate);
    wr32(pb + 76, (int32_t)kMambaWitnessDate);
    if (catalog) {
        wr32(pb + 80, 0);
        memset(pb + 84, 0, 16);                             /* ioFlXFndrInfo */
        wr32(pb + 100, kRootDirID);                         /* ioFlParID */
        wr32(pb + 104, 0);
    }
}

static void fill_root(char *pb)
{
    pb[30] = 0x10;                                          /* dossier */
    memset(pb + 32, 0, 16);
    wr32(pb + 48, kRootDirID);                              /* ioDrDirID */
    wr16(pb + 52, kFileCount);                              /* ioDrNmFls */
    memset(pb + 54, 0, 18);
    wr32(pb + 72, (int32_t)kMambaWitnessDate);
    wr32(pb + 76, (int32_t)kMambaWitnessDate);
    wr32(pb + 80, 0);
    memset(pb + 84, 0, 16);
    wr32(pb + 100, 1);                                      /* ioDrParID : parent de la racine */
}

static short get_cat_info(char *pb)
{
    int16_t index = rd16(pb + 28);
    int32_t dir = rd32(pb + 48);
    const unsigned char *name = (const unsigned char *)rd32(pb + 18);
    const MambaFile *mf;

    if (index < 0 || (index == 0 && is_root_name(name))) {
        if (index < 0 && dir != kRootDirID && dir != 0)
            return dirNFErr;
        fill_root(pb);
        if (index < 0)
            put_name(pb, "Mamba");
        return noErr;
    }
    if (dir != kRootDirID && dir != 0)
        return dirNFErr;
    mf = index > 0 ? (index <= kFileCount ? &kFiles[index - 1] : NULL) : file_by_name(name);
    if (mf == NULL)
        return fnfErr;
    fill_file(pb, mf, 1);
    if (index > 0)
        put_name(pb, mf->name);
    return noErr;
}

static short get_file_info(char *pb)
{
    int16_t index = rd16(pb + 28);
    const MambaFile *mf;

    mf = index > 0 ? (index <= kFileCount ? &kFiles[index - 1] : NULL)
                   : file_by_name((const unsigned char *)rd32(pb + 18));
    if (mf == NULL)
        return fnfErr;
    fill_file(pb, mf, 0);
    if (index > 0)
        put_name(pb, mf->name);
    return noErr;
}

static short open_file(char *pb, int rsrc, char *f)
{
    int16_t step = rd16((char *)kFSFCBLen);
    unsigned char perm = (unsigned char)pb[27];
    const MambaFile *mf = file_by_name((const unsigned char *)rd32(pb + 18));
    int32_t size;

    /* FCB libre choisi par le File Manager et passé dans D1 (FileOpen). */
    if (f == NULL)
        return tmfoErr;
    if (mf == NULL)
        return fnfErr;
    if (perm == fsWrPerm || perm == fsRdWrPerm || perm == fsRdWrShPerm)
        return wPrErr;
    size = rsrc ? mf->rsrc_size : mf->data_size;
    memset(f, 0, (size_t)step);
    wr32(f + 0, mf->num);                                   /* fcbFlNum */
    f[4] = (char)(rsrc ? 0x02 : 0x00);                      /* fcbMdRByt : lecture seule */
    wr32(f + 8, size);                                      /* fcbEOF */
    wr32(f + 12, phys(size));                               /* fcbPLen */
    wr32(f + 16, 0);                                        /* fcbCrPs */
    wr32(f + 20, (int32_t)&gVCB);                           /* fcbVPtr */
    wr32(f + 30, 512);                                      /* fcbClmpSize */
    memcpy(f + 50, mf->type_creator, 4);                    /* fcbFType */
    wr32(f + 58, kRootDirID);                               /* fcbDirID */
    f[62] = (char)strlen(mf->name);                         /* fcbCName */
    memcpy(f + 63, mf->name, strlen(mf->name));
    wr16(pb + 24, (int16_t)(f - fcb_base()));               /* ioRefNum */
    gVCB.vcbAtrb |= kBusyBit;
    return noErr;
}

/* Position demandée selon ioPosMode ; -1 si invalide. */
static int32_t position(const char *pb, const char *f)
{
    int32_t off = rd32(pb + 46);

    switch (rd16(pb + 44) & 3) {
    case fsAtMark: return rd32(f + 16);
    case fsFromStart: return off;
    case fsFromLEOF: return rd32(f + 8) + off;
    default: return rd32(f + 16) + off;
    }
}

static short read_file(char *pb, char *f)
{
    int32_t pos = position(pb, f), eof = rd32(f + 8), req = rd32(pb + 36), n, i;
    unsigned char *buf = (unsigned char *)rd32(pb + 32);
    const MambaFile *mf = file_by_num(rd32(f));
    int rsrc = (f[4] & 0x02) != 0;

    wr32(pb + 40, 0);
    if (pos < 0 || mf == NULL)
        return posErr;
    n = pos >= eof ? 0 : (req < eof - pos ? req : eof - pos);
    for (i = 0; i < n; i++)
        buf[i] = file_byte(mf, rsrc, pos + i);
    wr32(pb + 40, n);                                       /* ioActCount */
    wr32(f + 16, pos + n);                                  /* fcbCrPs */
    wr32(pb + 46, pos + n);                                 /* ioPosOffset */
    return n < req ? eofErr : noErr;
}

static short set_fpos(char *pb, char *f)
{
    int32_t pos = position(pb, f), eof = rd32(f + 8);

    if (pos < 0)
        return posErr;
    if (pos > eof) {
        wr32(f + 16, eof);
        wr32(pb + 46, eof);
        return eofErr;
    }
    wr32(f + 16, pos);
    wr32(pb + 46, pos);
    return noErr;
}

/* OpenWD : comme HFS pour la racine, rendre le vRefNum du volume sans WDCB
 * (TFSVOL.a, OpenWDTrap). Le volume n'a pas d'autre dossier. */
static short open_wd(char *pb)
{
    int32_t dir = rd32(pb + 48);

    if (!is_root_name((const unsigned char *)rd32(pb + 18)) || (dir != 0 && dir != kRootDirID))
        return dirNFErr;
    wr16(pb + 22, kMambaVRefNum);
    return noErr;
}

/* GetWDInfo sur le vRefNum du volume : la racine. */
static short get_wd_info(char *pb)
{
    wr16(pb + 32, kMambaVRefNum);                           /* ioWDVRefNum */
    wr32(pb + 48, kRootDirID);                              /* ioWDDirID */
    wr32(pb + 28, 0);                                       /* ioWDProcID */
    put_name(pb, "Mamba");
    return noErr;
}

static short unmount(void)
{
    if (any_open())
        return fBsyErr;
    Dequeue((QElemPtr)&gVCB, (QHdrPtr)kVCBQHdr);
    gMounted = 0;
    return noErr;
}

/* Requêtes par numéro d'accès : le volume se déduit du FCB. */
static int by_refnum(int low)
{
    switch (low) {
    case 0x01: case 0x02: case 0x03: case 0x10: case 0x11: case 0x12:
    case 0x18: case 0x44: case 0x45:
        return 1;
    }
    return 0;
}

static short serve(long d0, char *pb, char *free_fcb)
{
    int low = rd16(pb + 6) & 0xFF;
    char *f = by_refnum(low) ? our_fcb(rd16(pb + 24)) : NULL;

    if (by_refnum(low) && f == NULL)
        return rfNumErr;
    switch (low) {
    case 0x00: return open_file(pb, 0, free_fcb);        /* Open */
    case 0x0A: return open_file(pb, 1, free_fcb);        /* OpenRF */
    case 0x01:                                              /* Close */
        memset(f, 0, (size_t)rd16((char *)kFSFCBLen));
        if (!any_open())
            gVCB.vcbAtrb &= ~kBusyBit;
        return noErr;
    case 0x02:                                              /* Read */
        /* Async : copie faite tout de suite, fin de commande différée. */
        if (rd16(pb + 6) & kAsyncBit)
            gDeferNext = 1;
        return read_file(pb, f);
    case 0x11: wr32(pb + 28, rd32(f + 8)); return noErr;    /* GetEOF → ioMisc */
    case 0x18: wr32(pb + 46, rd32(f + 16)); return noErr;   /* GetFPos */
    case 0x44: return set_fpos(pb, f);                      /* SetFPos */
    case 0x0C: return get_file_info(pb);                    /* GetFileInfo */
    case 0x13: case 0x45: return noErr;                     /* FlushVol, FlushFile */
    case 0x0E: return unmount();                            /* UnmountVol */
    case 0x03: case 0x08: case 0x09: case 0x0B: case 0x0D:  /* Write, Create, Delete, */
    case 0x10: case 0x12: case 0x41: case 0x42: case 0x43:  /* Rename, SetFileInfo, … */
        return wPrErr;                                      /* volume verrouillé */
    case 0x60:                                              /* _HFSDispatch, D0 = sélecteur */
        switch (d0) {
        case 9: return get_cat_info(pb);                    /* GetCatInfo */
        case 1: return open_wd(pb);                         /* OpenWD */
        case 2: return noErr;                               /* CloseWD : aucun WDCB créé */
        case 7: return get_wd_info(pb);                     /* GetWDInfo */
        case 5: case 6: case 10:                            /* CatMove, DirCreate, SetCatInfo */
            return wPrErr;
        }
        return paramErr;
    }
    return paramErr;                                        /* non pris en charge, explicite */
}

/* Le File Manager range le VCB visé dans ReqstVol (DtrmVol, RfNCall). */
static int targets_us(void)
{
    return gMounted && *(volatile long *)kReqstVol == (long)&gVCB;
}

int mamba_hook_c(long d0, char *pb, long d1, long ret, long *result)
{
    short trap = rd16(pb + 6);

    if (gRemoved) {
        record(d0, pb, ret, 1);
        return 0;
    }
    /* MountVol sur notre lecteur : FindDrive a vu dQFSID non nul. */
    if (d0 == kExtFSErr && (trap & 0xFF) == kMountVolTrap && rd16(pb + 22) == gDriveNum) {
        if (!gMounted)
            mount();
        record(d0, pb, ret, noErr);
        *result = noErr;
        return 1;
    }
    if (targets_us()) {
        gDeferNext = 0;
        *result = serve(d0, pb, (trap & 0xFF) <= 0x0A ? (char *)d1 : NULL);
        record(d0, pb, ret, (short)*result);
        if (gDeferNext) {
            mamba_deferred_result = (short)*result;
            gLog.deferred++;
            gVBL.vblCount = kAsyncDelayTicks; /* réveil unique */
            return 2;
        }
        return 1;
    }
    record(d0, pb, ret, 1); /* 1 : transmis à l'ancien crochet */
    return 0;
}

extern void mamba_hook(void);

/* ---- Pilote .Mamba : icône du volume pour le Finder ------------------
 *
 * Le Finder demande l'icône d'un volume au pilote de son lecteur : Control
 * csCode 21 (icône et masque du support, chaîne « Where: ») et 22 (icône du
 * lecteur), Inside Macintosh V-470. Sans pilote, il affiche une disquette.
 * Pilote non relogeable, résident dans le code de l'INIT ; en-tête et retours
 * conformes au Device Manager (IM III-76 à 78) : Open et Close par rts,
 * Prime, Control et Status par IODone (JIODone, $8FC, A1 = DCE) sauf appel
 * immédiat (noQueueBit, bit 9 de ioTrap).
 */
__asm__(
    "    .text\n"
    "    .align 2\n"
    "    .globl mamba_drvr\n"
    "mamba_drvr:\n"
    "    .word 0x4C00\n"                  /* dNeedLock, dStatEnable, dCtlEnable */
    "    .word 0, 0, 0\n"                 /* délai, masque d'événements, menu */
    "    .word mamba_drvr_open - mamba_drvr\n"
    "    .word mamba_drvr_prime - mamba_drvr\n"
    "    .word mamba_drvr_ctl - mamba_drvr\n"
    "    .word mamba_drvr_stat - mamba_drvr\n"
    "    .word mamba_drvr_close - mamba_drvr\n"
    "    .byte 6\n"
    "    .ascii \".Mamba\"\n"
    "    .align 2\n"
    "mamba_drvr_open:\n"
    "mamba_drvr_close:\n"
    "    moveq #0,%d0\n"
    "    rts\n"
    "mamba_drvr_prime:\n"
    "    moveq #-19,%d0\n"                /* readErr : aucun bloc à lire */
    "    bra.s mamba_drvr_done\n"
    "mamba_drvr_stat:\n"
    "    moveq #-18,%d0\n"                /* statusErr */
    "    bra.s mamba_drvr_done\n"
    "mamba_drvr_ctl:\n"
    "    movem.l %d1-%d2/%a0-%a1,-(%sp)\n"
    "    move.l %a0,-(%sp)\n"
    "    jsr mamba_drvr_control\n"
    "    addq.l #4,%sp\n"
    "    movem.l (%sp)+,%d1-%d2/%a0-%a1\n"
    "mamba_drvr_done:\n"
    "    btst #1,6(%a0)\n"                /* noQueueBit : appel immédiat */
    "    bne.s 1f\n"
    "    move.l 0x8FC,-(%sp)\n"           /* JIODone, avec A1 = DCE et D0 */
    "1:  rts\n");

extern char mamba_drvr[];

/* Icône du support (image, masque) suivie de la chaîne « Where: ». */
static struct {
    unsigned char icn[256];
    unsigned char where[32];
} gMediaIcon;

/*
 * Retrait : refusé tant que le volume est monté ou qu'une fin de commande est
 * en attente. Le lecteur quitte la file des lecteurs et la tâche VBL celle du
 * VBL. ToExtFS ne retrouve son ancienne valeur que si MambaTrace est en tête
 * de chaîne (comme NetBoot, BootUtils.a) ; sinon le crochet suivant garde
 * notre adresse et MambaTrace transmet désormais tout. Code et données
 * restent résidents : un crochet chaîné au-dessus peut encore nous appeler.
 */
static short remove_self(char *pb)
{
    int unhooked = 0;

    if (gMounted || mamba_cmddone != 0)
        return fBsyErr;
    if (!gRemoved) {
        gRemoved = 1;
        Dequeue((QElemPtr)&gDrive.q, (QHdrPtr)kDrvQHdr);
        VRemove(&gVBL);
    }
    if (*(volatile long *)kToExtFS == (long)mamba_hook) {
        *(volatile long *)kToExtFS = mamba_old_hook;
        unhooked = 1;
    }
    wr16(pb + 28, (int16_t)unhooked);                       /* csParam[0] */
    return noErr;
}

int mamba_drvr_control(char *pb)
{
    switch (rd16(pb + 26)) {                                /* csCode */
    case kMambaCsRemove:
        return remove_self(pb);
    case 21:                                                /* icône du support */
    case 22:                                                /* icône du lecteur */
        wr32(pb + 28, (int32_t)&gMediaIcon);                /* csParam */
        return noErr;
    case 1:                                                 /* killCode */
        return noErr;
    }
    return controlErr;
}

/* Inscrit le pilote dans une case libre de la table des unités et l'ouvre. */
static short install_driver(void)
{
    DCtlHandle *table = *(DCtlHandle **)0x11C;              /* UTableBase */
    short count = *(short *)0x1D2;                          /* UnitNtryCnt */
    short unit, refnum = 0;
    DCtlHandle h;

    memcpy(gMediaIcon.icn, kMambaIcon, sizeof(gMediaIcon.icn));
    memcpy(gMediaIcon.where, "\pMamba", 6);
    for (unit = 12; unit < count && table[unit] != NULL; unit++)
        ;
    if (unit >= count)
        return 0;
    h = (DCtlHandle)NewHandleSysClear(sizeof(DCtlEntry));
    if (h == NULL)
        return 0;
    HLock((Handle)h);
    (*h)->dCtlDriver = (void *)mamba_drvr;                  /* pointeur : dRAMBased clair */
    (*h)->dCtlFlags = 0x4C00;
    (*h)->dCtlRefNum = (short)-(unit + 1);
    table[unit] = h;
    if (OpenDriver("\p.Mamba", &refnum) != noErr)
        return 0;
    gLog.driver = refnum;
    return refnum;
}

/* Premier numéro de lecteur libre à partir de 9, après ceux du système. */
static short first_free_drive(void)
{
    short n;

    for (n = 9;; n++) {
        DrvQEl *q = (DrvQEl *)((QHdr *)kDrvQHdr)->qHead;

        for (; q != NULL && q->dQDrive != n; q = (DrvQEl *)q->qLink)
            ;
        if (q == NULL)
            return n;
    }
}

void _start(void)
{
    Handle self;

    RETRO68_RELOCATE();
    /* Si le BSS n'a pas pu être alloué, la relocation de Retro68 l'a placé à
     * l'adresse 0 : ne rien écrire et ne pas s'installer. */
    if ((unsigned long)&gLog < 0x10000UL)
        return;
    /* Rester résident : le système libérerait sinon la ressource après l'appel. */
    self = Get1Resource('INIT', 128);
    if (self != NULL)
        DetachResource(self);
    gLog.magic = kMambaTraceMagic;
    gDriveNum = first_free_drive();
    gDrive.q.qType = 3; /* drvQType */
    gDrive.q.dQDrive = gDriveNum;
    gDrive.q.dQRefNum = install_driver(); /* 0 si l'installation échoue */
    gDrive.q.dQFSID = kMambaFSID;
    gLog.drive = gDriveNum;
    Enqueue((QElemPtr)&gDrive.q, (QHdrPtr)kDrvQHdr);
    mamba_old_hook = *(volatile long *)kToExtFS;
    gLog.old_hook = mamba_old_hook;
    /* Tâche VBL dormante (vblCount = 0 : jamais exécutée au repos). */
    gVBL.qType = 1; /* vType */
    gVBL.vblAddr = (ProcPtr)mamba_vbl;
    gVBL.vblCount = 0;
    gVBL.vblPhase = 0;
    VInstall(&gVBL);
    *(volatile long *)kToExtFS = (long)mamba_hook;

    /* Monter le volume dès le démarrage, hors du crochet : le Finder le
     * trouvera dans la file des volumes. */
    {
        ParamBlockRec pb;

        memset(&pb, 0, sizeof(pb));
        pb.volumeParam.ioVRefNum = gDriveNum;
        gLog.boot_mount = PBMountVol(&pb);
    }
}
