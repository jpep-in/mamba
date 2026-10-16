/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * MambaTrace — le plus petit external file system de Mamba (M1).
 * Extension (INIT) qui se chaîne à ToExtFS et inscrit un drive sans driver
 * dont dQFSID vaut 'MM'. PBMountVol sur ce drive monte le volume « Mamba »,
 * en mémoire, qui sert en lecture seule un fichier témoin ; chaque appel
 * transmis par le File Manager est noté dans un journal.
 *
 * Contrat (docs/notes/interface-externe-system6.md, sources d'époque) : appel
 * en CmdDone avec D0 = ExtFSErr ou selector de _HFSDispatch, A0 =
 * bloc de l'appelant, D1 = FCB libre pour Open ; le volume visé est dans
 * ReqstVol. Résultat dans D0 ; extFSErr (-58) signifie « pas pour moi ». Tous
 * les autres registres sont préservés. Aucune allocation, aucun appel au File
 * Manager ni entrée-sortie dans le hook : tout est réservé au démarrage.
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

/* Données résidentes : dans le BSS, alloué en system heap par la relocation
 * Retro68 puisque l'INIT y est chargée (attribut sysheap). */
MambaTraceLog gLog; /* global : référencé par l'assembleur */
static VCB gVCB;
static int gMounted;
static short gDriveNum;

/* Élément de la drive queue, précédé de ses 4 octets d'état (IM II). */
static struct {
    char flags[4];
    DrvQEl q;
} gDrive;

/* Ancien hook, lu par l'assembleur ci-dessous : symbole global. */
long mamba_old_hook;

/*
 * Entrée appelée par le File Manager. Pile à l'entrée : adresse de retour.
 * Une case de saut est réservée sous les registres sauvés : pour transmettre
 * la requête, on y écrit l'ancien hook et un rts y saute avec tous les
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
    "    move.l %a3,-(%sp)\n"              /* WDCB éventuel (GetVolInfo) */
    "    pea 4(%sp)\n"                     /* &résultat */
    "    move.l 76(%sp),-(%sp)\n"          /* adresse de retour de l'appelant */
    "    move.l %d1,-(%sp)\n"              /* FCB libre (Open) */
    "    move.l %a0,-(%sp)\n"              /* parameter block */
    "    move.l %d0,-(%sp)\n"              /* code reçu */
    "    jsr mamba_hook_c\n"
    "    lea 24(%sp),%sp\n"
    "    move.l (%sp)+,%d1\n"              /* résultat ; pile : registres, case, retour */
    "    cmp.l #2,%d0\n"
    "    beq.s 4f\n"
    "    tst.l %d0\n"
    "    beq.s 1f\n"
    "    move.l %d1,(%sp)\n"               /* D0 sauvé := résultat */
    "    bra.s 2f\n"
    "1:  move.l mamba_old_hook,%d1\n"
    "    ble.s 3f\n"
    "    move.l %d1,60(%sp)\n"             /* case de saut := ancien hook */
    "    movem.l (%sp)+,%d0-%d7/%a0-%a6\n"
    "    rts\n"                            /* saute à l'ancien hook */
    "3:  move.l #-58,(%sp)\n"              /* aucun autre système : extFSErr */
    "2:  movem.l (%sp)+,%d0-%d7/%a0-%a6\n"
    "    addq.l #4,%sp\n"                  /* case de saut, sans toucher aux codes */
    "    tst.w %d0\n"
    "    rts\n"
    /* CmdDone différé (FileMgrHooks.a, figure 1) : dépiler l'adresse
     * de CmdDone, la garder, et rendre la main à l'async context
     * par rts. mamba_hook_c a déjà sorti le parameter block de la file et
     * libéré FSBusy quand c'était possible (defer_request). */
    "4:  clr.l (%sp)\n"                    /* D0 sauvé := 0, requête acceptée */
    "    movem.l (%sp)+,%d0-%d7/%a0-%a6\n"
    "    addq.l #4,%sp\n"                  /* case de saut */
    "    move.l (%sp)+,mamba_cmddone\n"    /* adresse de CmdDone */
    "    rts\n"                            /* vers l'async context */

    /* VBL task, appelée quand vblCount atteint 0 : mamba_resume remet le
     * parameter block en tête de file et rend l'adresse de CmdDone, ou 0
     * pour réessayer au tick suivant. CmdDone de la ROM ($402A26 sur Plus)
     * libère FSBusy, retire la tête de FSQHead, poste ioResult, appelle la
     * completion routine, lance la requête suivante et se termine par rts. */
    "    .globl mamba_vbl\n"
    "mamba_vbl:\n"
    "    movem.l %d0-%d7/%a0-%a6,-(%sp)\n"
    "    jsr mamba_resume\n"
    "    tst.l %d0\n"
    "    beq.s 5f\n"
    "    move.l %d0,%a1\n"
    "    move.w mamba_deferred_result,%d0\n"
    "    ext.l %d0\n"
    "    jsr (%a1)\n"
    "5:  movem.l (%sp)+,%d0-%d7/%a0-%a6\n"
    "    rts\n"

    /* Routine de commande du parameter block remis en queue de FSQueue :
     * le dispatch du File Manager l'appelle par jsr, A0 = FSQHead, FSBusy
     * posé. Elle saute à CmdDone gardée, qui se termine par rts vers le
     * dispatch, comme toute routine du File Manager. */
    "    .globl mamba_cmd_stub\n"
    "mamba_cmd_stub:\n"
    "    jsr mamba_take\n"
    "    move.l %d0,%a1\n"
    "    move.w mamba_deferred_result,%d0\n"
    "    ext.l %d0\n"
    "    jmp (%a1)\n");

/* CmdDone différé : adresse gardée, résultat et VBL task « one-shot ». Un seul
 * appel différé à la fois (gPending) ; gReleased : parameter block sorti
 * de la file et FSBusy libéré pendant l'attente. */
long mamba_cmddone;
short mamba_deferred_result;
extern void mamba_vbl(void);
extern void mamba_cmd_stub(void);
static VBLTask gVBL;
static int gDeferNext;
static int gPending;
static int gReleased;
static char *gDeferredPB;
static int gUninstalled; /* après l'uninstall : hook transparent */

/* Délai de démonstration avant la fin d'un Read asynchrone (ticks). */
enum { kAsyncDelayTicks = 30, kAsyncBit = 0x0400 };

static int16_t rd16(const char *p) { return *(const int16_t *)p; }
static int32_t rd32(const char *p) { return *(const int32_t *)p; }
static void wr16(char *p, int16_t v) { *(int16_t *)p = v; }
static void wr32(char *p, int32_t v) { *(int32_t *)p = v; }

/* File du File Manager (FSQueue, CmdDone de la ROM du Plus). */
enum { kFSBusy = 0x360, kFSQHead = 0x362, kFSQTail = 0x366 };

static unsigned short irq_off(void)
{
    unsigned short sr;

    __asm__ volatile("move.w %%sr,%0\n\tori.w #0x0700,%%sr" : "=d"(sr) : : "memory");
    return sr;
}

static void irq_restore(unsigned short sr)
{
    __asm__ volatile("move.w %0,%%sr" : : "d"(sr) : "memory", "cc");
}

/*
 * Début de l'attente, comme AppleShare (FileMgrHooks.a, « Reentrancy ») :
 * sortir le parameter block de la tête de la FSQueue et libérer FSBusy,
 * pour que le File Manager serve les autres volumes. Seulement s'il est
 * seul dans la file : sinon personne ne lancerait les requêtes suivantes
 * avant le prochain appel, et l'on garde le File Manager occupé.
 */
static void defer_request(char *pb)
{
    unsigned short sr = irq_off();

    gDeferredPB = pb;
    gReleased = *(char **)kFSQHead == pb && rd32(pb) == 0;
    if (gReleased) {
        *(volatile long *)kFSQHead = 0;
        *(volatile long *)kFSQTail = 0;
        *(volatile short *)kFSBusy = 0;
        gLog.released++;
    }
    irq_restore(sr);
}

/*
 * Fin de l'attente (VBL task). Si le parameter block a été sorti de la file :
 * - File Manager libre : le remettre en tête, poser FSBusy et rendre
 *   l'adresse de CmdDone, à laquelle mamba_vbl saute ;
 * - File Manager occupé : l'ajouter en queue de FSQueue avec ioCmdAddr =
 *   mamba_cmd_stub ; le File Manager le dispatchera à son tour (FIFO), sans
 *   réveil périodique. Rendre 0.
 */
long mamba_resume(void)
{
    long addr = mamba_cmddone;
    unsigned short sr;

    if (addr <= 0)
        return 0;
    if (gReleased) {
        sr = irq_off();
        if (*(volatile short *)kFSBusy != 0) {
            char *tail = *(char **)kFSQTail;

            wr32(gDeferredPB + 8, (int32_t)mamba_cmd_stub);  /* ioCmdAddr */
            wr32(gDeferredPB, 0);                           /* qLink */
            if (tail != NULL)
                wr32(tail, (int32_t)gDeferredPB);
            else
                *(volatile long *)kFSQHead = (long)gDeferredPB;
            *(volatile long *)kFSQTail = (long)gDeferredPB;
            irq_restore(sr);
            gLog.queued++;
            return 0;
        }
        wr32(gDeferredPB, *(volatile long *)kFSQHead);     /* qLink */
        if (*(volatile long *)kFSQHead == 0)
            *(volatile long *)kFSQTail = (long)gDeferredPB;
        *(volatile long *)kFSQHead = (long)gDeferredPB;
        *(volatile short *)kFSBusy = 1;
        irq_restore(sr);
    }
    mamba_cmddone = 0;
    gPending = 0;
    return addr;
}

/* Appelée par mamba_cmd_stub : rend l'adresse de CmdDone et clôt l'attente. */
long mamba_take(void)
{
    long addr = mamba_cmddone;

    mamba_cmddone = 0;
    gPending = 0;
    return addr;
}


static int by_refnum(int low);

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
    /* ioNamePtr n'a de sens que hors des appels par refnum : FSClose, par
     * exemple, le laisse non initialisé, et sa lecture a provoqué un bus
     * error sur SE/30 (adresse $6BC4007F). Pointeur borné par MemTop. */
    name = by_refnum(e->trap & 0xFF) ? NULL : (const unsigned char *)rd32(pb + 18);
    if (((unsigned long)name & 0x00FFFFFFUL) >= *(unsigned long *)0x108UL) /* MemTop */
        name = NULL;
    n = 0;
    if (name != NULL) {
        n = name[0] < sizeof(e->name) - 1 ? name[0] : sizeof(e->name) - 1;
        memcpy(e->name, name + 1, (size_t)n);
    }
    e->name[n] = '\0';
    gLog.count++;
}

enum {
    kFCBSPtr = 0x34E,
    kFSFCBLen = 0x3F6,
    kRootDirID = 2,
    kWitnessFileNum = 16,
    kBusyBit = 0x0040 /* vcbAtrb : fichiers ouverts */
};

/* Comptes du VCB, tirés de l'arborescence (plus bas). */
static int child_count(int32_t dir, int files_only);
static uint16_t volume_blocks(void);
static int file_total(int files);

static void mount(void)
{
    static const unsigned char name[] = "\pMamba";

    memset(&gVCB, 0, sizeof(gVCB));
    gVCB.qType = 5; /* fsQType */
    /* Signature HFS : le Finder de System 6 traite sinon le volume comme
     * plat (MFS) et ne l'énumère que par GetFileInfo, sans les dossiers. */
    gVCB.vcbSigWord = 0x4244;
    gVCB.vcbAtrb = 0x8080; /* verrouillé par logiciel et par matériel */
    /* Taille et dates lues par le Finder (Get Info) : blocs de 512 octets
     * occupés par les fichiers, aucun libre ; même date que les fichiers. */
    gVCB.vcbNmAlBlks = volume_blocks();
    gVCB.vcbFreeBks = 0;
    gVCB.vcbNmFls = (uint16_t)child_count(kRootDirID, 1);
    gVCB.vcbNmRtDirs = (uint16_t)(child_count(kRootDirID, 0) - child_count(kRootDirID, 1));
    gVCB.vcbFilCnt = (int32_t)file_total(1);
    gVCB.vcbDirCnt = (int32_t)file_total(0) - 1;            /* sans la racine */
    gVCB.vcbCrDate = kMambaWitnessDate;
    gVCB.vcbLsMod = kMambaWitnessDate;
    gVCB.vcbVolBkUp = 0;
    gVCB.vcbAlBlkSiz = 512;
    gVCB.vcbClpSiz = 512;
    memcpy(gVCB.vcbVN, name, (size_t)name[0] + 1);
    gVCB.vcbDrvNum = gDriveNum;
    gVCB.vcbDRefNum = gDrive.q.dQRefNum; /* driver .Mamba */
    gVCB.vcbFSID = kMambaFSID;
    gVCB.vcbVRefNum = kMambaVRefNum;
    /* Repère pour MambaTest : signature et adresse du journal. */
    gVCB.vcbFndrInfo[0] = kMambaTraceMagic;
    gVCB.vcbFndrInfo[1] = (LONGINT)&gLog;
    Enqueue((QElemPtr)&gVCB, (QHdrPtr)kVCBQHdr);
    gMounted = 1;
}

/* ---- Service en lecture seule du volume Mamba (M1) ------------------- */



static char *fcb_base(void) { return *(char **)kFCBSPtr; }

/* FCB du refnum s'il désigne un fichier ouvert du volume Mamba. */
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
 * Arborescence du volume, en lecture seule. Chaque nœud porte son CNID
 * (dirID d'un dossier, numéro d'un fichier) et celui de son parent ; les
 * enfants d'un dossier sont énumérés dans l'ordre de la table.
 * - « Desktop », invisible, type FNDR/ERIK : le Finder de System 6 exige ce
 *   fichier sur un volume verrouillé (sinon « Please unlock the disk »), et
 *   juge « à réparer » un fichier de ressources vide. Sa resource fork ne
 *   contient que 'STR ' 0 = « Finder 1.0 », comme un Desktop créé par le
 *   Finder (format : IM I-128 ; voir docs/notes/interface-externe-system6.md).
 * - « Lisez-moi », le témoin de 2 000 octets.
 * - « Dossier » : un nom accentué MacRoman, un nom de 31 octets (limite HFS)
 *   et « Sous-dossier », qui contient « Gros fichier » de 8 Mo, plus gros que
 *   la mémoire d'un Plus.
 * Les noms sont en MacRoman, uniques sans tenir compte de la casse.
 */
enum { kDesktopRsrcSize = 322 };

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

/* Texte du fichier au nom accentué, en MacRoman (É = $83, é = $8E, à = $88). */
static const char kSummerText[] = "\x83t\x8E \x88 Cupertino, 1987.\r";

enum { kNone, kWitness, kDesktop, kSummer, kBig };

/* fdFlags/frFlags : fInited, position déjà attribuée ; sans lui, le Finder
 * range lui-même l'icône et ignore fdLocation. */
enum { kFinderInited = 0x0100 };

/* frView : présentation de la fenêtre du dossier (valeur constatée sous Snow). */
enum { kFinderIconView = 0x0100 };

typedef struct MambaNode {
    const char *name;           /* MacRoman */
    int32_t id;                 /* CNID */
    int32_t parent;
    int dir;
    int32_t data_size;
    int32_t rsrc_size;
    const char *type_creator;
    uint16_t finder_flags;
    int16_t v, h;               /* icône dans la fenêtre du parent */
    int content;
} MambaNode;

enum { kNodeCount = 8 };

static const MambaNode kNodes[kNodeCount] = {
    { "Mamba", kRootDirID, 1, 1, 0, 0, NULL, 0, 0, 0, kNone },
    { "Desktop", 17, kRootDirID, 0, 0, kDesktopRsrcSize, "FNDRERIK", 0x4000, 0, 0, kDesktop },
    { "Dossier", 20, kRootDirID, 1, 0, 0, NULL, 0, 20, 50, kNone },
    { kMambaWitnessName, kWitnessFileNum, kRootDirID, 0, kMambaWitnessSize, 0, "TEXTttxt", 0,
      20, 150, kWitness },
    { "\x83t\x8E \x88 Cupertino", 21, 20, 0, sizeof(kSummerText) - 1, 0, "TEXTttxt", 0,
      20, 50, kSummer },
    { kMambaLongName, 23, 20, 0, 100, 0, "TEXTttxt", 0, 80, 110, kWitness },
    { "Sous-dossier", 22, 20, 1, 0, 0, NULL, 0, 20, 170, kNone },
    { "Gros fichier", 24, 22, 0, kMambaBigSize, 0, "BINA????", 0, 20, 50, kBig },
};

/* Nombre de fichiers (files = 1) ou de dossiers, racine comprise. */
static int file_total(int files)
{
    int i, n = 0;

    for (i = 0; i < kNodeCount; i++)
        if (kNodes[i].dir != files)
            n++;
    return n;
}

static int32_t phys(int32_t size) { return (size + 511) & ~511L; }

/* Blocs de 512 octets occupés par les deux forks de tous les fichiers. */
static uint16_t volume_blocks(void)
{
    int32_t n = 0;
    int i;

    for (i = 0; i < kNodeCount; i++)
        n += (phys(kNodes[i].data_size) + phys(kNodes[i].rsrc_size)) / 512;
    return (uint16_t)n;
}

static unsigned char file_byte(const MambaNode *n, int rsrc, int32_t i)
{
    if (rsrc)
        return n->content == kDesktop ? kDesktopRsrc[i] : 0;
    switch (n->content) {
    case kWitness: return mamba_witness_byte(i);
    case kSummer: return (unsigned char)kSummerText[i];
    case kBig: return mamba_big_byte(i);
    }
    return 0;
}

static const MambaNode *node_by_id(int32_t id)
{
    int i;

    for (i = 0; i < kNodeCount; i++)
        if (kNodes[i].id == id)
            return &kNodes[i];
    return NULL;
}

/* Enfants d'un dossier ; files_only pour GetFileInfo, qui ne voit pas les dossiers. */
static int child_count(int32_t dir, int files_only)
{
    int i, n = 0;

    for (i = 1; i < kNodeCount; i++)
        if (kNodes[i].parent == dir && !(files_only && kNodes[i].dir))
            n++;
    return n;
}

static const MambaNode *child_at(int32_t dir, int index, int files_only)
{
    int i;

    for (i = 1; i < kNodeCount; i++)
        if (kNodes[i].parent == dir && !(files_only && kNodes[i].dir) && --index == 0)
            return &kNodes[i];
    return NULL;
}

/* Majuscule MacRoman, accents conservés (comme la comparaison HFS : casse
 * ignorée, signes diacritiques significatifs). Minuscules accentuées de
 * $87 à $9F et leurs majuscules. */
static unsigned char fold(unsigned char c)
{
    static const unsigned char upper[25] = {
        0xE7, 0xCB, 0xE5, 0x80, 0xCC, 0x81, 0x82, 0x83, 0xE9, 0xE6, 0xE8, 0xEA, 0xED, /* $87-$93 */
        0xEB, 0xEC, 0x84, 0xEE, 0xF1, 0xEF, 0x85, 0xCD, 0xF2, 0xF4, 0xF3, 0x86,       /* $94-$9F */
    };

    if (c >= 'a' && c <= 'z')
        return (unsigned char)(c - 32);
    if (c >= 0x87 && c <= 0x9F)
        return upper[c - 0x87];
    if (c == 0xBE) return 0xAE; /* æ */
    if (c == 0xBF) return 0xAF; /* ø */
    if (c == 0xCF) return 0xCE; /* œ */
    return c;
}

static const MambaNode *child_by_name(int32_t dir, const unsigned char *s, int len)
{
    int i, j;

    for (i = 1; i < kNodeCount; i++) {
        const unsigned char *w = (const unsigned char *)kNodes[i].name;

        if (kNodes[i].parent != dir || (int)strlen((const char *)w) != len)
            continue;
        for (j = 0; j < len && fold(s[j]) == fold(w[j]); j++)
            ;
        if (j == len)
            return &kNodes[i];
    }
    return NULL;
}

enum { kWDCBsPtr = 0x372, kWDRfnMin = -32767, kWDRfnMax = -4096, kHFSBit = 0x0200 };

/* Dossier d'un WDCB de notre volume (offset dans le tableau), ou 0. */
static int32_t wdcb_dir(int32_t off)
{
    char *base = *(char **)kWDCBsPtr;

    if (off < 2 || off >= rd16(base) || (off - 2) % 16 != 0)
        return 0;
    if (rd32(base + off) != (int32_t)&gVCB)
        return 0;
    return rd32(base + off + 4);                            /* WDDirID */
}

/*
 * Dossier de départ d'une requête (IM IV-99, TFSVOL.a DtrmV1) : ioDirID s'il
 * est non nul dans un appel HFS ; sinon le WDCB désigné par ioVRefNum, ou le
 * WDCB par défaut si ioVRefNum vaut 0 ; sinon la racine.
 */
static int32_t base_dir(const char *pb, int hfs)
{
    int16_t vref = rd16(pb + 22);
    int32_t dir = hfs ? rd32(pb + 48) : 0;

    if (dir != 0)
        return dir;
    if (vref == 0)
        dir = wdcb_dir(2);
    else if (vref <= kWDRfnMax)
        dir = wdcb_dir((int32_t)vref - kWDRfnMin);
    return dir != 0 ? dir : kRootDirID;
}

/*
 * Résout ioNamePtr depuis le dossier de départ : nom simple, chemin relatif
 * (« :a:b », « :: » pour le parent) ou complet (« Mamba:a:b », dont le premier
 * élément, le volume, a déjà servi au File Manager pour choisir ReqstVol).
 * Élément de plus de 31 octets : bdNamErr. Le nom n'est jamais tronqué.
 */
static short resolve(const char *pb, int hfs, const MambaNode **out)
{
    const unsigned char *name = (const unsigned char *)rd32(pb + 18);
    const MambaNode *cur = node_by_id(base_dir(pb, hfs));
    int n, i = 1;

    if (cur == NULL || !cur->dir)
        return dirNFErr;
    n = name != NULL ? name[0] : 0;
    if (n > 0 && name[1] != ':') {
        int j;

        for (j = 1; j <= n && name[j] != ':'; j++)
            ;
        if (j <= n) {                                       /* chemin complet */
            cur = &kNodes[0];
            i = j + 1;
        }
    } else if (n > 0) {
        i = 2;                                              /* chemin relatif */
    }
    while (i <= n) {
        int start = i, len;

        while (i <= n && name[i] != ':')
            i++;
        len = i - start;
        if (len == 0) {                                     /* « :: » : parent */
            if (cur->id == kRootDirID)
                return dirNFErr;
            cur = node_by_id(cur->parent);
        } else {
            const MambaNode *c;

            if (len > 31)
                return bdNamErr;
            c = child_by_name(cur->id, name + start, len);
            if (c == NULL)
                return i > n ? fnfErr : dirNFErr;
            cur = c;
        }
        if (i <= n) {                                       /* séparateur */
            i++;
            if (!cur->dir)
                return dirNFErr;
        }
    }
    *out = cur;
    return noErr;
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

/* Champs communs à GetFileInfo (bloc de 80 octets) et GetCatInfo (IM IV-122, IV-155). */
static void fill_file(char *pb, const MambaNode *n, int catalog)
{
    int16_t refnum = open_refnum(n->id);

    wr16(pb + 24, refnum);                                  /* ioFRefNum */
    pb[30] = (char)(0x01 | (refnum ? 0x80 : 0));            /* verrouillé, ouvert */
    memset(pb + 32, 0, 16);                                 /* ioFlFndrInfo */
    memcpy(pb + 32, n->type_creator, 8);
    wr16(pb + 40, (int16_t)(n->finder_flags | kFinderInited)); /* fdFlags */
    wr16(pb + 42, n->v);                                    /* fdLocation */
    wr16(pb + 44, n->h);
    wr32(pb + 48, n->id);                                   /* ioFlNum / ioDirID */
    wr16(pb + 52, 0);
    wr32(pb + 54, n->data_size);                            /* ioFlLgLen */
    wr32(pb + 58, phys(n->data_size));
    wr16(pb + 62, 0);
    wr32(pb + 64, n->rsrc_size);                            /* ioFlRLgLen */
    wr32(pb + 68, phys(n->rsrc_size));
    wr32(pb + 72, (int32_t)kMambaWitnessDate);
    wr32(pb + 76, (int32_t)kMambaWitnessDate);
    if (catalog) {
        wr32(pb + 80, 0);
        memset(pb + 84, 0, 16);                             /* ioFlXFndrInfo */
        wr32(pb + 100, n->parent);                          /* ioFlParID */
        wr32(pb + 104, 0);
    }
}

static void fill_dir(char *pb, const MambaNode *n)
{
    pb[30] = 0x10;                                          /* dossier */
    memset(pb + 32, 0, 16);                                 /* ioDrUsrWds (DInfo) */
    if (n->id != kRootDirID) {
        /* frRect : fenêtre du dossier, décalée selon sa profondeur. */
        int16_t d = (int16_t)(n->id == 20 ? 0 : 30);

        wr16(pb + 32, (int16_t)(80 + d));
        wr16(pb + 34, (int16_t)(60 + d));
        wr16(pb + 36, (int16_t)(270 + d));
        wr16(pb + 38, (int16_t)(400 + d));
        wr16(pb + 40, kFinderInited);                       /* frFlags */
        wr16(pb + 42, n->v);                                /* frLocation */
        wr16(pb + 44, n->h);
        wr16(pb + 46, kFinderIconView);                     /* frView */
    }
    wr32(pb + 48, n->id);                                   /* ioDrDirID */
    wr16(pb + 52, (int16_t)child_count(n->id, 0));          /* ioDrNmFls : valence */
    memset(pb + 54, 0, 18);
    wr32(pb + 72, (int32_t)kMambaWitnessDate);
    wr32(pb + 76, (int32_t)kMambaWitnessDate);
    wr32(pb + 80, 0);
    memset(pb + 84, 0, 16);
    wr32(pb + 100, n->parent);                              /* ioDrParID */
}

/* GetCatInfo (IM IV-155) : index < 0, le dossier ioDirID lui-même ; index > 0,
 * le n-ième enfant du dossier de départ ; index 0, le nom résolu. */
static short get_cat_info(char *pb)
{
    int16_t index = rd16(pb + 28);
    const MambaNode *n;
    short err;

    if (index < 0) {
        n = node_by_id(base_dir(pb, 1));
        if (n == NULL || !n->dir)
            return dirNFErr;
    } else if (index > 0) {
        n = node_by_id(base_dir(pb, 1));
        if (n == NULL || !n->dir)
            return dirNFErr;
        n = child_at(n->id, index, 0);
        if (n == NULL)
            return fnfErr;
    } else if ((err = resolve(pb, 1, &n)) != noErr) {
        return err;
    }
    if (n->dir)
        fill_dir(pb, n);
    else
        fill_file(pb, n, 1);
    if (index != 0)
        put_name(pb, n->name);
    return noErr;
}

/* GetFileInfo, HGetFileInfo : fichiers seulement, index parmi les fichiers. */
static short get_file_info(char *pb)
{
    int hfs = (rd16(pb + 6) & kHFSBit) != 0;
    int16_t index = rd16(pb + 28);
    const MambaNode *n;
    short err;

    if (index > 0) {
        n = child_at(base_dir(pb, hfs), index, 1);
        if (n == NULL)
            return fnfErr;
    } else {
        if ((err = resolve(pb, hfs, &n)) != noErr)
            return err;
        if (n->dir)
            return fnfErr;
    }
    fill_file(pb, n, 0);
    if (index > 0)
        put_name(pb, n->name);
    return noErr;
}

static short open_file(char *pb, int rsrc, char *f)
{
    int16_t step = rd16((char *)kFSFCBLen);
    unsigned char perm = (unsigned char)pb[27];
    int hfs = (rd16(pb + 6) & kHFSBit) != 0;
    const MambaNode *n;
    int32_t size;
    short err;

    /* FCB libre choisi par le File Manager et passé dans D1 (FileOpen). */
    if (f == NULL)
        return tmfoErr;
    if ((err = resolve(pb, hfs, &n)) != noErr)
        return err;
    if (n->dir)
        return fnfErr;
    if (perm == fsWrPerm || perm == fsRdWrPerm || perm == fsRdWrShPerm)
        return wPrErr;
    size = rsrc ? n->rsrc_size : n->data_size;
    memset(f, 0, (size_t)step);
    wr32(f + 0, n->id);                                     /* fcbFlNum */
    f[4] = (char)(rsrc ? 0x02 : 0x00);                      /* fcbMdRByt : lecture seule */
    wr32(f + 8, size);                                      /* fcbEOF */
    wr32(f + 12, phys(size));                               /* fcbPLen */
    wr32(f + 16, 0);                                        /* fcbCrPs */
    wr32(f + 20, (int32_t)&gVCB);                           /* fcbVPtr */
    wr32(f + 30, 512);                                      /* fcbClmpSize */
    memcpy(f + 50, n->type_creator, 4);                     /* fcbFType */
    wr32(f + 58, n->parent);                                /* fcbDirID */
    f[62] = (char)strlen(n->name);                          /* fcbCName */
    memcpy(f + 63, n->name, strlen(n->name));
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
    const MambaNode *node = node_by_id(rd32(f));
    int rsrc = (f[4] & 0x02) != 0;

    wr32(pb + 40, 0);
    if (pos < 0 || node == NULL)
        return posErr;
    n = pos >= eof ? 0 : (req < eof - pos ? req : eof - pos);
    for (i = 0; i < n; i++)
        buf[i] = file_byte(node, rsrc, pos + i);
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

/* _HFSDispatch synchrone, depuis le hook : réservé aux sélecteurs « raw »
 * ($D à $F) qui n'attendent pas la file du File Manager (TFS.a, TFSVOL.a). */
static short hfs_dispatch(char *pb, long selector)
{
    register char *a0 __asm__("a0") = pb;
    register long d0 __asm__("d0") = selector;

    __asm__ volatile(".word 0xA260" : "+r"(d0) : "r"(a0) : "d1", "d2", "a1", "memory", "cc");
    return (short)d0;
}

/* Bloc de travail de SetupWDCB : jamais celui de l'appelant. */
static WDPBRec gWDPB;

/*
 * OpenWD (TFSVOL.a, OpenWDTrap) : la racine rend le vRefNum du volume sans
 * WDCB, comme HFS. Un autre dossier reçoit un WDCB par SetupWDCB ($D), appel
 * prévu pour les external file systems depuis octobre 1985 : il recycle un
 * WDCB du même volume, du même dossier et du même ioWDProcID.
 */
static short open_wd(char *pb)
{
    const MambaNode *n;
    short err;

    if ((err = resolve(pb, 1, &n)) != noErr)
        return err;
    if (!n->dir)
        return dirNFErr;
    if (n->id == kRootDirID) {
        wr16(pb + 22, kMambaVRefNum);
        return noErr;
    }
    memset(&gWDPB, 0, sizeof(gWDPB));
    gWDPB.ioVRefNum = kMambaVRefNum;
    gWDPB.ioWDProcID = rd32(pb + 28);
    gWDPB.ioWDDirID = n->id;
    err = hfs_dispatch((char *)&gWDPB, 0x0D);
    if (err == noErr)
        wr16(pb + 22, gWDPB.ioVRefNum);
    return err;
}

/* CloseWD : le File Manager passe le WDCB dans D1 sans le libérer (TFSVOL.a,
 * CloseWDTrap, « WITHOUT clearing WDCB ») ; D1 nul pour un vRefNum. */
static short close_wd(char *wdcb)
{
    if (wdcb != NULL && rd32(wdcb) == (int32_t)&gVCB)
        wr32(wdcb, 0);                                      /* WDVCBPtr */
    return noErr;
}

/* GetWDInfo : pour un WD refnum (D1 = WDCB), le File Manager a déjà copié
 * vRefNum, dirID, procID et le nom du volume ; pour un vRefNum, la racine. */
static short get_wd_info(char *pb, char *wdcb)
{
    if (wdcb != NULL)
        return noErr;
    wr16(pb + 32, kMambaVRefNum);                           /* ioWDVRefNum */
    wr32(pb + 48, kRootDirID);                              /* ioWDDirID */
    wr32(pb + 28, 0);                                       /* ioWDProcID */
    put_name(pb, "Mamba");
    return noErr;
}

/*
 * GetVolInfo (TFSVOL.a) : sur un volume à signature HFS, le File Manager a
 * déjà tout copié du VCB, puis appelle l'external file system. Pour un WD
 * refnum, ou ioVRefNum 0 avec un WDCB par défaut sur ce volume, HFS remplace
 * ioVNmFls par la valence du dossier, ce qu'il ne fait pas sur un volume
 * externe : c'est à nous. Le WDCB arrive dans A3 (nul sinon) ; ioVRefNum a
 * déjà été remplacé par le vRefNum du volume dans la variante HFS.
 */
static short get_vol_info(char *pb, char *wdcb)
{
    int32_t dir = 0;

    if (wdcb != NULL && rd32(wdcb) == (int32_t)&gVCB)
        dir = rd32(wdcb + 4);                               /* WDDirID */
    if (dir != 0 && dir != kRootDirID)
        wr16(pb + 40, (int16_t)child_count(dir, 0));        /* ioVNmFls */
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

/* Requêtes par refnum : le volume se déduit du FCB. */
static int by_refnum(int low)
{
    switch (low) {
    case 0x01: case 0x02: case 0x03: case 0x10: case 0x11: case 0x12:
    case 0x18: case 0x44: case 0x45:
        return 1;
    }
    return 0;
}

static short serve(long d0, char *pb, long d1, char *a3)
{
    int low = rd16(pb + 6) & 0xFF;
    char *free_fcb = low <= 0x0A ? (char *)d1 : NULL;       /* Open, OpenRF */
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
        /* Async : copie faite tout de suite, CmdDone différé. */
        if ((rd16(pb + 6) & kAsyncBit) && !gPending)
            gDeferNext = 1;
        return read_file(pb, f);
    case 0x11: wr32(pb + 28, rd32(f + 8)); return noErr;    /* GetEOF → ioMisc */
    case 0x18: wr32(pb + 46, rd32(f + 16)); return noErr;   /* GetFPos */
    case 0x44: return set_fpos(pb, f);                      /* SetFPos */
    case 0x0C: return get_file_info(pb);                    /* GetFileInfo */
    case 0x07: return get_vol_info(pb, a3);                 /* GetVolInfo, A3 = WDCB */
    case 0x13: case 0x45: return noErr;                     /* FlushVol, FlushFile */
    case 0x0E: return unmount();                            /* UnmountVol */
    case 0x03: case 0x08: case 0x09: case 0x0B: case 0x0D:  /* Write, Create, Delete, */
    case 0x10: case 0x12: case 0x41: case 0x42: case 0x43:  /* Rename, SetFileInfo, … */
        return wPrErr;                                      /* volume verrouillé */
    case 0x60:                                              /* _HFSDispatch, D0 = selector */
        switch (d0) {
        case 9: return get_cat_info(pb);                    /* GetCatInfo */
        case 1: return open_wd(pb);                         /* OpenWD */
        case 2: return close_wd((char *)d1);                /* CloseWD, D1 = WDCB */
        case 7: return get_wd_info(pb, (char *)d1);         /* GetWDInfo, D1 = WDCB */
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

int mamba_hook_c(long d0, char *pb, long d1, long ret, long *result, char *a3)
{
    short trap = rd16(pb + 6);

    if (gUninstalled) {
        record(d0, pb, ret, 1);
        return 0;
    }
    /* MountVol sur notre drive : FindDrive a vu dQFSID non nul. */
    if (d0 == kExtFSErr && (trap & 0xFF) == kMountVolTrap && rd16(pb + 22) == gDriveNum) {
        if (!gMounted)
            mount();
        record(d0, pb, ret, noErr);
        *result = noErr;
        return 1;
    }
    if (targets_us()) {
        gDeferNext = 0;
        *result = serve(d0, pb, d1, a3);
        record(d0, pb, ret, (short)*result);
        if (gDeferNext) {
            mamba_deferred_result = (short)*result;
            gLog.deferred++;
            gPending = 1;
            defer_request(pb);
            /* VBL task installée pour ce seul réveil : le Vertical Retrace
             * Manager la retire de sa queue quand elle laisse vblCount à 0
             * (VerticalRetraceMgr.a, RunVBLs). */
            gVBL.vblCount = kAsyncDelayTicks;
            {
                /* La ROM du Plus recalcule le compteur initial selon la phase
                 * (30 à 60 ticks constatés) ; le correctif <C204> de
                 * VerticalRetraceMgr.a, qui garde Count si Phase = 0, est
                 * postérieur. Le compteur est donc reposé après VInstall. */
                unsigned short sr = irq_off();

                VInstall(&gVBL);
                gVBL.vblCount = kAsyncDelayTicks;
                irq_restore(sr);
            }
            return 2;
        }
        return 1;
    }
    record(d0, pb, ret, 1); /* 1 : transmis à l'ancien hook */
    return 0;
}

extern void mamba_hook(void);

/* ---- Driver .Mamba : icône du volume pour le Finder ------------------
 *
 * Le Finder demande l'icône d'un volume au driver de son drive : Control
 * csCode 21 (icône et masque du support, chaîne « Where: ») et 22 (icône du
 * drive), Inside Macintosh V-470. Sans driver, il affiche une disquette.
 * Driver non relogeable, résident dans le code de l'INIT ; en-tête et retours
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
 * Uninstall : refusé tant que le volume est monté ou qu'un CmdDone est
 * en attente ; hors attente, la VBL task n'est pas installée. Le drive sort
 * de la drive queue. Unhook (ancienne valeur rendue à ToExtFS) seulement si
 * MambaTrace est en tête de chaîne, comme le NetBoot AppleTalk de la ROM
 * (BootUtils.a) ; sinon le hook suivant garde notre adresse et MambaTrace
 * transmet désormais tout. Code et données restent résidents : un hook
 * chaîné au-dessus peut encore nous appeler.
 */
static short uninstall(char *pb)
{
    int unhooked = 0;

    if (gMounted || gPending)
        return fBsyErr;
    if (!gUninstalled) {
        gUninstalled = 1;
        Dequeue((QElemPtr)&gDrive.q, (QHdrPtr)kDrvQHdr);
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
    case kMambaCsUninstall:
        return uninstall(pb);
    case 21:                                                /* icône du support */
    case 22:                                                /* icône du drive */
        wr32(pb + 28, (int32_t)&gMediaIcon);                /* csParam */
        return noErr;
    case 1:                                                 /* killCode */
        return noErr;
    }
    return controlErr;
}

/* Inscrit le driver dans une case libre de la unit table et l'ouvre. */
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

/* Premier numéro de drive libre à partir de 9, après ceux du système. */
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
    /* VBL task préparée, installée seulement pendant une attente : une tâche
     * à vblCount 0 n'est pas dormante, le compteur passerait à $FFFF. */
    gVBL.qType = 1; /* vType */
    gVBL.vblAddr = (ProcPtr)mamba_vbl;
    gVBL.vblPhase = 0;
    *(volatile long *)kToExtFS = (long)mamba_hook;

    /* Monter le volume dès le démarrage, hors du hook : le Finder le
     * trouvera dans la VCB queue. */
    {
        ParamBlockRec pb;

        memset(&pb, 0, sizeof(pb));
        pb.volumeParam.ioVRefNum = gDriveNum;
        gLog.boot_mount = PBMountVol(&pb);
    }
}
