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
#include "MambaSMB.h"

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

    /* Journal circulaire : les entrées les plus récentes, celles qui
     * expliquent l'état final d'un essai, écrasent les plus anciennes. */
    e = &gLog.entries[(uint16_t)(gLog.count + gLog.lost) % kMambaTraceMax];
    e->seq = (uint16_t)(gLog.count + gLog.lost);
    if (gLog.count < kMambaTraceMax)
        gLog.count++;
    else
        gLog.lost++;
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
}

enum {
    kFCBSPtr = 0x34E,
    kFSFCBLen = 0x3F6,
    kRootDirID = 2,
    kWitnessFileNum = 16,
    kBusyBit = 0x0040 /* vcbAtrb : fichiers ouverts */
};

/* Comptes du VCB, tirés de l'arborescence (plus bas). */
static void recount(void);
static const unsigned char *node_by_id_root_name(void);

static void mount(void)
{
    memset(&gVCB, 0, sizeof(gVCB));
    gVCB.qType = 5; /* fsQType */
    /* Signature HFS : le Finder de System 6 traite sinon le volume comme
     * plat (MFS) et ne l'énumère que par GetFileInfo, sans les dossiers. */
    gVCB.vcbSigWord = 0x4244;
    gVCB.vcbAtrb = 0;      /* déverrouillé : écriture dans les allocation blocks en RAM */
    /* Taille, espace libre et dates lus par le Finder (Get Info) : blocs de
     * 512 octets ; recount() les tient à jour après chaque modification. */
    gVCB.vcbCrDate = kMambaWitnessDate;
    gVCB.vcbLsMod = kMambaWitnessDate;
    gVCB.vcbVolBkUp = 0;
    gVCB.vcbAlBlkSiz = 512;
    gVCB.vcbClpSiz = 512;
    {
        const unsigned char *vn = node_by_id_root_name();  /* renommable */

        memcpy(gVCB.vcbVN, vn, (size_t)vn[0] + 1);
    }
    gVCB.vcbDrvNum = gDriveNum;
    gVCB.vcbDRefNum = gDrive.q.dQRefNum; /* driver .Mamba */
    gVCB.vcbFSID = kMambaFSID;
    gVCB.vcbVRefNum = kMambaVRefNum;
    recount();
    Enqueue((QElemPtr)&gVCB, (QHdrPtr)kVCBQHdr);
    gMounted = 1;
}

/* ---- Service du volume Mamba ------------------------------------------ */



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
 * Arborescence du volume, en RAM. Chaque nœud porte son CNID (dirID d'un
 * dossier, numéro d'un fichier), celui de son parent, son nom MacRoman
 * (Pascal, 31 octets au plus), ses Finder Info (FInfo/DInfo puis
 * FXInfo/DXInfo, 32 octets) et ses dates ; les enfants d'un dossier sont
 * énumérés dans l'ordre de la table.
 *
 * Nœuds de départ (kSeeds) :
 * - « Desktop », invisible, type FNDR/ERIK, fichier du Finder ; sa resource
 *   fork commence par 'STR ' 0 = « Finder 1.0 » (IM I-128) et reste
 *   modifiable : le Finder y écrit sur un volume déverrouillé.
 * - « Lisez-moi », le témoin de 2 000 octets ; « Dossier » : un nom accentué
 *   MacRoman, un nom de 31 octets et « Sous-dossier », qui contient « Gros
 *   fichier » de 8 Mo. Contenus calculés, fichiers verrouillés, dossiers
 *   fixes (ni renommés, ni déplacés, ni supprimés).
 *
 * Les fichiers créés, et la resource fork du Desktop, vivent dans
 * kAllocBlocks allocation blocks de 512 octets, pris au démarrage dans le
 * system heap : un fork est une chaîne de blocs (gNext), sans compactage. Plafonds
 * fixes : kMaxNodes nœuds, kAllocBlocks blocs ; au-delà, dirFulErr et
 * dskFulErr, sans troncature silencieuse.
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

/* Contenu d'un fork : calculé (nœuds de départ) ou dans les allocation blocks. */
enum { kNone, kWitness, kSummer, kBig, kInBlocks };

/* fdFlags/frFlags : fInited, position déjà attribuée ; sans lui, le Finder
 * range lui-même l'icône et ignore fdLocation. */
enum { kFinderInited = 0x0100 };

/* frView : présentation de la fenêtre du dossier (valeur constatée sous Snow). */
enum { kFinderIconView = 0x0100 };

/* Profil de production (MAMBA_PRODUCTION) : sans le volume en mémoire, qui
 * ne sert qu'au diagnostic, avec une pile privée et un bloc de libsmb2 réduits. Les
 * branches gardées par kMemoryVolume disparaissent à la compilation, et
 * --gc-sections retire le code qu'elles appelaient. */
#ifdef MAMBA_PRODUCTION
enum { kMemoryVolume = 0 };
#define kSmbBlock (112 * 1024L)        /* pic mesuré : 73 Ko avec AAPL, 98 Ko sans */
#define kSmbStack (12 * 1024L)         /* 2,3 Ko utilisés (E5) */
#else
enum { kMemoryVolume = 1 };
#define kSmbBlock (128 * 1024L)
#define kSmbStack (32 * 1024L)
#endif

enum { kMaxNodes = 48, kAllocBlocks = 128, kBlock = 512, kNoBlock = -1, kFirstFreeCNID = 100 };

typedef struct MambaFork {
    int32_t eof;
    int16_t blocks;             /* allocation blocks du fork */
    int16_t first;              /* premier bloc, kNoBlock si aucun */
    uint8_t content;
} MambaFork;

typedef struct MambaNode {
    int32_t id;                 /* CNID ; 0 : case libre */
    int32_t parent;
    uint8_t dir;
    uint8_t fixed;              /* nœud de départ : verrouillé, ni renommé ni déplacé */
    unsigned char name[32];     /* Pascal, MacRoman */
    unsigned char finder[32];   /* FInfo/DInfo puis FXInfo/DXInfo */
    uint32_t crdate, mddate;
    MambaFork fork[2];          /* données, ressources */
} MambaNode;

static MambaNode gNodes[kMaxNodes];
static char *gAllocBlocks;
static int16_t gNext[kAllocBlocks];
static int16_t gFreeHead = kNoBlock, gFreeCount;
static int32_t gNextCNID = kFirstFreeCNID;

typedef struct MambaSeed {
    const char *name;
    int32_t id, parent;
    uint8_t dir;
    int32_t data_size, rsrc_size;
    const char *type_creator;
    uint16_t finder_flags;
    int16_t v, h;               /* icône dans la fenêtre du parent */
    uint8_t data_content;
} MambaSeed;

static const MambaSeed kSeeds[] = {
    { "Mamba", kRootDirID, 1, 1, 0, 0, NULL, 0, 0, 0, kNone },
    { "Desktop", 17, kRootDirID, 0, 0, kDesktopRsrcSize, "FNDRERIK", 0x4000, 0, 0, kNone },
    { "Dossier", 20, kRootDirID, 1, 0, 0, NULL, 0, 20, 50, kNone },
    { kMambaWitnessName, kWitnessFileNum, kRootDirID, 0, kMambaWitnessSize, 0, "TEXTttxt", 0,
      20, 150, kWitness },
    { "\x83t\x8E \x88 Cupertino", 21, 20, 0, sizeof(kSummerText) - 1, 0, "TEXTttxt", 0,
      20, 50, kSummer },
    { kMambaLongName, 23, 20, 0, 100, 0, "TEXTttxt", 0, 80, 110, kWitness },
    { "Sous-dossier", 22, 20, 1, 0, 0, NULL, 0, 20, 170, kNone },
    { "Gros fichier", 24, 22, 0, kMambaBigSize, 0, "BINA????", 0, 20, 50, kBig },
};

enum { kSeedCount = sizeof(kSeeds) / sizeof(kSeeds[0]) };

/* Nom de la racine, donc du volume, une fois les nœuds initialisés. */
static MambaNode *node_by_id(int32_t id);

static const unsigned char *node_by_id_root_name(void)
{
    MambaNode *root = node_by_id(kRootDirID);

    return root != NULL ? root->name : NULL;
}

static uint32_t now(void) { return *(volatile uint32_t *)0x20C; } /* Time */

static int32_t phys(int32_t size) { return (size + 511) & ~511L; }

/* ---- Allocation blocks------------------------------------------------------ */

static void alloc_blocks_init(void)
{
    int16_t i;

    for (i = 0; i < kAllocBlocks; i++)
        gNext[i] = (int16_t)(i + 1 < kAllocBlocks ? i + 1 : kNoBlock);
    gFreeHead = 0;
    gFreeCount = kAllocBlocks;
}

/* n-ième bloc d'un fork (n < blocks). */
static int16_t fork_block(const MambaFork *f, int32_t n)
{
    int16_t b = f->first;

    while (n-- > 0 && b != kNoBlock)
        b = gNext[b];
    return b;
}

/* Ajuste le nombre de blocs d'un fork en allocation blocks ; 0 si la place manque
 * (rien n'est alors changé). */
static int fork_set_blocks(MambaFork *f, int32_t want)
{
    if (want > f->blocks) {
        int16_t last = f->blocks > 0 ? fork_block(f, f->blocks - 1) : kNoBlock;

        if (want - f->blocks > gFreeCount)
            return 0;
        while (f->blocks < want) {
            int16_t b = gFreeHead;

            gFreeHead = gNext[b];
            gFreeCount--;
            gNext[b] = kNoBlock;
            memset(gAllocBlocks + (int32_t)b * kBlock, 0, kBlock);
            if (last == kNoBlock)
                f->first = b;
            else
                gNext[last] = b;
            last = b;
            f->blocks++;
        }
    } else if (want < f->blocks) {
        int16_t keep = want > 0 ? fork_block(f, want - 1) : kNoBlock;
        int16_t b = keep == kNoBlock ? f->first : gNext[keep];

        if (keep == kNoBlock)
            f->first = kNoBlock;
        else
            gNext[keep] = kNoBlock;
        while (b != kNoBlock) {
            int16_t next = gNext[b];

            gNext[b] = gFreeHead;
            gFreeHead = b;
            gFreeCount++;
            b = next;
        }
        f->blocks = (int16_t)want;
    }
    return 1;
}

/* Copie entre un fork en allocation blocks et un tampon (write = 1 : vers le fork). */
static void fork_copy(MambaFork *f, int32_t pos, unsigned char *buf, int32_t n, int write)
{
    int16_t b = fork_block(f, pos / kBlock);
    int32_t off = pos % kBlock;

    while (n > 0 && b != kNoBlock) {
        int32_t chunk = kBlock - off < n ? kBlock - off : n;
        char *p = gAllocBlocks + (int32_t)b * kBlock + off;

        if (write)
            memcpy(p, buf, (size_t)chunk);
        else
            memcpy(buf, p, (size_t)chunk);
        buf += chunk;
        n -= chunk;
        off = 0;
        b = gNext[b];
    }
}

static int32_t fork_phys(const MambaFork *f)
{
    return f->content == kInBlocks ? (int32_t)f->blocks * kBlock : phys(f->eof);
}

/* ---- Nœuds ----------------------------------------------------------- */

static MambaNode *node_by_id(int32_t id)
{
    int i;

    for (i = 0; i < kMaxNodes; i++)
        if (gNodes[i].id == id && id != 0)
            return &gNodes[i];
    return NULL;
}

static MambaNode *node_alloc(void)
{
    int i;

    for (i = 0; i < kMaxNodes; i++)
        if (gNodes[i].id == 0) {
            memset(&gNodes[i], 0, sizeof(gNodes[i]));
            gNodes[i].fork[0].first = gNodes[i].fork[1].first = kNoBlock;
            gNodes[i].fork[0].content = gNodes[i].fork[1].content = kInBlocks;
            return &gNodes[i];
        }
    return NULL;
}

static void set_name(MambaNode *n, const unsigned char *s, int len)
{
    n->name[0] = (unsigned char)len;
    memcpy(n->name + 1, s, (size_t)len);
}

/* Nœuds de départ, puis Desktop recopié dans les allocation blocks. */
static void nodes_init(void)
{
    int i;

    for (i = 0; i < kSeedCount; i++) {
        const MambaSeed *s = &kSeeds[i];
        MambaNode *n = node_alloc();

        n->id = s->id;
        n->parent = s->parent;
        n->dir = s->dir;
        n->fixed = s->id != 17;                             /* Desktop modifiable */
        set_name(n, (const unsigned char *)s->name, (int)strlen(s->name));
        n->crdate = n->mddate = kMambaWitnessDate;
        if (s->dir) {
            if (s->id != kRootDirID) {
                /* DInfo : frRect, décalé selon la profondeur, frFlags,
                 * frLocation, frView. */
                int16_t d = (int16_t)(s->id == 20 ? 0 : 30);

                wr16((char *)n->finder + 0, (int16_t)(80 + d));
                wr16((char *)n->finder + 2, (int16_t)(60 + d));
                wr16((char *)n->finder + 4, (int16_t)(270 + d));
                wr16((char *)n->finder + 6, (int16_t)(400 + d));
                wr16((char *)n->finder + 8, kFinderInited);
                wr16((char *)n->finder + 10, s->v);
                wr16((char *)n->finder + 12, s->h);
                wr16((char *)n->finder + 14, kFinderIconView);
            }
            continue;
        }
        memcpy(n->finder, s->type_creator, 8);              /* FInfo */
        wr16((char *)n->finder + 8, (int16_t)(s->finder_flags | kFinderInited));
        wr16((char *)n->finder + 10, s->v);
        wr16((char *)n->finder + 12, s->h);
        n->fork[0].content = s->data_content;
        n->fork[0].eof = s->data_size;
        n->fork[1].content = kNone;
        if (s->id == 17) {
            n->fork[0].content = n->fork[1].content = kInBlocks;
            fork_set_blocks(&n->fork[1], phys(kDesktopRsrcSize) / kBlock);
            fork_copy(&n->fork[1], 0, (unsigned char *)kDesktopRsrc, kDesktopRsrcSize, 1);
            n->fork[1].eof = kDesktopRsrcSize;
        }
    }
}

const unsigned char *mamba_desktop_rsrc(void)
{
    return kDesktopRsrc;
}

static unsigned char generated_byte(uint8_t content, int32_t i)
{
    switch (content) {
    case kWitness: return mamba_witness_byte(i);
    case kSummer: return (unsigned char)kSummerText[i];
    case kBig: return mamba_big_byte(i);
    }
    return 0;
}

/* Enfants d'un dossier ; files_only pour GetFileInfo, qui ne voit pas les dossiers. */
static int child_count(int32_t dir, int files_only)
{
    int i, n = 0;

    for (i = 0; i < kMaxNodes; i++)
        if (gNodes[i].id != 0 && gNodes[i].id != kRootDirID && gNodes[i].parent == dir &&
            !(files_only && gNodes[i].dir))
            n++;
    return n;
}

static MambaNode *child_at(int32_t dir, int index, int files_only)
{
    int i;

    for (i = 0; i < kMaxNodes; i++)
        if (gNodes[i].id != 0 && gNodes[i].id != kRootDirID && gNodes[i].parent == dir &&
            !(files_only && gNodes[i].dir) && --index == 0)
            return &gNodes[i];
    return NULL;
}

/* Comptes du VCB : fichiers et dossiers de la racine, totaux, blocs. */
static void recount(void)
{
    int32_t used = 0, files = 0, dirs = 0;
    int i;

    for (i = 0; i < kMaxNodes; i++) {
        MambaNode *n = &gNodes[i];

        if (n->id == 0 || n->id == kRootDirID)
            continue;
        if (n->dir)
            dirs++;
        else
            files++;
        if (n->fork[0].content != kInBlocks)
            used += phys(n->fork[0].eof) / kBlock;
    }
    gVCB.vcbNmAlBlks = (uint16_t)(used + kAllocBlocks);
    gVCB.vcbFreeBks = (uint16_t)gFreeCount;
    gVCB.vcbNmFls = (uint16_t)child_count(kRootDirID, 1);
    gVCB.vcbNmRtDirs = (uint16_t)(child_count(kRootDirID, 0) - child_count(kRootDirID, 1));
    gVCB.vcbFilCnt = files;
    gVCB.vcbDirCnt = dirs;
    gVCB.vcbNxtCNID = gNextCNID;
}

static void touch(MambaNode *n)
{
    n->mddate = now();
    gVCB.vcbLsMod = n->mddate;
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

static int same_name(const unsigned char *pname, const unsigned char *s, int len)
{
    int j;

    if (pname[0] != len)
        return 0;
    for (j = 0; j < len && fold(s[j]) == fold(pname[j + 1]); j++)
        ;
    return j == len;
}

static MambaNode *child_by_name(int32_t dir, const unsigned char *s, int len)
{
    int i;

    for (i = 0; i < kMaxNodes; i++)
        if (gNodes[i].id != 0 && gNodes[i].id != kRootDirID && gNodes[i].parent == dir &&
            same_name(gNodes[i].name, s, len))
            return &gNodes[i];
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
 * Résout un chemin depuis le dossier de départ : nom simple, chemin relatif
 * (« :a:b », « :: » pour le parent) ou complet (« Mamba:a:b », dont le premier
 * élément, le volume, a déjà servi au File Manager pour choisir ReqstVol).
 * Élément de plus de 31 octets : bdNamErr. Le nom n'est jamais tronqué.
 * Avec leaf non nul, s'arrête avant le dernier élément : *out reçoit le
 * dossier parent et *leaf, *leaf_len le nom à créer ou à chercher.
 */
static short resolve_path(const unsigned char *name, int32_t start, MambaNode **out,
                          const unsigned char **leaf, int *leaf_len)
{
    MambaNode *cur = node_by_id(start);
    int n, i = 1;

    if (cur == NULL || !cur->dir)
        return dirNFErr;
    n = name != NULL ? name[0] : 0;
    if (n > 0 && name[1] != ':') {
        int j;

        for (j = 1; j <= n && name[j] != ':'; j++)
            ;
        if (j <= n) {                                       /* chemin complet */
            cur = node_by_id(kRootDirID);
            i = j + 1;
        }
    } else if (n > 0) {
        i = 2;                                              /* chemin relatif */
    }
    if (leaf != NULL) {
        *leaf = NULL;
        *leaf_len = 0;
    }
    while (i <= n) {
        int start_i = i, len;

        while (i <= n && name[i] != ':')
            i++;
        len = i - start_i;
        if (leaf != NULL && i > n && len > 0) {             /* dernier élément */
            if (len > 31)
                return bdNamErr;
            *leaf = name + start_i;
            *leaf_len = len;
            break;
        }
        if (len == 0) {                                     /* « :: » : parent */
            if (cur->id == kRootDirID)
                return dirNFErr;
            cur = node_by_id(cur->parent);
        } else {
            MambaNode *c;

            if (len > 31)
                return bdNamErr;
            c = child_by_name(cur->id, name + start_i, len);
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

static short resolve(const char *pb, int hfs, MambaNode **out)
{
    return resolve_path((const unsigned char *)rd32(pb + 18), base_dir(pb, hfs), out, NULL, NULL);
}

static void put_name(char *pb, const unsigned char *pname)
{
    unsigned char *out = (unsigned char *)rd32(pb + 18);

    if (out != NULL)
        memcpy(out, pname, (size_t)pname[0] + 1);
}

/* ---- FCB ------------------------------------------------------------- */

enum { kFCBWrite = 0x01, kFCBRsrc = 0x02, kFCBDirty = 0x80 };

static int16_t open_refnum(int32_t num)
{
    char *base = fcb_base();
    int16_t len = rd16(base), step = rd16((char *)kFSFCBLen), off;

    for (off = 2; off + step <= len; off += step)
        if (rd32(base + off) == num && rd32(base + off + 20) == (int32_t)&gVCB)
            return off;
    return 0;
}

/* Premier FCB ouvert en écriture sur ce fork, ou 0. */
static int16_t writer_refnum(int32_t num, int rsrc)
{
    char *base = fcb_base();
    int16_t len = rd16(base), step = rd16((char *)kFSFCBLen), off;

    for (off = 2; off + step <= len; off += step)
        if (rd32(base + off) == num && rd32(base + off + 20) == (int32_t)&gVCB &&
            ((base[off + 4] & kFCBRsrc) != 0) == rsrc && (base[off + 4] & kFCBWrite))
            return off;
    return 0;
}

/* Tous les FCB d'un fork reprennent sa longueur logique et physique
 * (comme AdjEOF dans HFS). */
static void sync_fcbs(const MambaNode *n, int rsrc)
{
    char *base = fcb_base();
    int16_t len = rd16(base), step = rd16((char *)kFSFCBLen), off;
    const MambaFork *f = &n->fork[rsrc];

    for (off = 2; off + step <= len; off += step) {
        char *fcb = base + off;

        if (rd32(fcb) != n->id || rd32(fcb + 20) != (int32_t)&gVCB ||
            ((fcb[4] & kFCBRsrc) != 0) != rsrc)
            continue;
        wr32(fcb + 8, f->eof);                              /* fcbEOF */
        wr32(fcb + 12, fork_phys(f));                       /* fcbPLen */
        if (rd32(fcb + 16) > f->eof)
            wr32(fcb + 16, f->eof);                         /* fcbCrPs */
        fcb[62] = (char)n->name[0];                         /* fcbCName */
        memcpy(fcb + 63, n->name + 1, n->name[0]);
        wr32(fcb + 58, n->parent);                          /* fcbDirID */
    }
}

static int node_open(const MambaNode *n)
{
    return open_refnum(n->id) != 0;
}

static short writable(void);

/* ---- Informations ---------------------------------------------------- */

/* Champs communs à GetFileInfo (bloc de 80 octets) et GetCatInfo (IM IV-122, IV-155). */
static void fill_file(char *pb, const MambaNode *n, int catalog)
{
    int16_t refnum = open_refnum(n->id);

    wr16(pb + 24, refnum);                                  /* ioFRefNum */
    pb[30] = (char)((n->fixed ? 0x01 : 0) | (refnum ? 0x80 : 0)); /* verrouillé, ouvert */
    pb[31] = 0;                                             /* ioACUser, voir fill_dir */
    memcpy(pb + 32, n->finder, 16);                         /* ioFlFndrInfo */
    wr32(pb + 48, n->id);                                   /* ioFlNum / ioDirID */
    wr16(pb + 52, 0);
    wr32(pb + 54, n->fork[0].eof);                          /* ioFlLgLen */
    wr32(pb + 58, fork_phys(&n->fork[0]));
    wr16(pb + 62, 0);
    wr32(pb + 64, n->fork[1].eof);                          /* ioFlRLgLen */
    wr32(pb + 68, fork_phys(&n->fork[1]));
    wr32(pb + 72, (int32_t)n->crdate);
    wr32(pb + 76, (int32_t)n->mddate);
    if (catalog) {
        wr32(pb + 80, 0);
        memcpy(pb + 84, n->finder + 16, 16);                /* ioFlXFndrInfo */
        wr32(pb + 100, n->parent);                          /* ioFlParID */
        wr32(pb + 104, 0);
    }
}

static void fill_dir(char *pb, const MambaNode *n)
{
    pb[30] = 0x10;                                          /* dossier */
    /* ioACUser (IM V-390) : privilèges AppleShare de l'utilisateur, lus par
     * Standard File sur un volume externe ; 0 = tous les droits. Laissé tel
     * quel, l'octet de l'appelant peut interdire l'écriture. */
    pb[31] = 0;
    memcpy(pb + 32, n->finder, 16);                         /* ioDrUsrWds (DInfo) */
    wr32(pb + 48, n->id);                                   /* ioDrDirID */
    wr16(pb + 52, (int16_t)child_count(n->id, 0));          /* ioDrNmFls : valence */
    memset(pb + 54, 0, 18);
    wr32(pb + 72, (int32_t)n->crdate);
    wr32(pb + 76, (int32_t)n->mddate);
    wr32(pb + 80, 0);
    memcpy(pb + 84, n->finder + 16, 16);                    /* ioDrFndrInfo (DXInfo) */
    wr32(pb + 100, n->id == kRootDirID ? 1 : n->parent);    /* ioDrParID */
}

/* GetCatInfo (IM IV-155) : index < 0, le dossier ioDirID lui-même ; index > 0,
 * le n-ième enfant du dossier de départ ; index 0, le nom résolu. */
static short get_cat_info(char *pb)
{
    int16_t index = rd16(pb + 28);
    MambaNode *n;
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
    MambaNode *n;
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

/* SetFileInfo : FInfo et dates. Permis sur un fichier verrouillé, comme les
 * positions d'icônes que le Finder y enregistre. */
static short set_file_info(char *pb)
{
    int hfs = (rd16(pb + 6) & kHFSBit) != 0;
    MambaNode *n;
    short err;

    if ((err = writable()) != noErr)
        return err;
    if ((err = resolve(pb, hfs, &n)) != noErr)
        return err;
    if (n->dir)
        return fnfErr;
    memcpy(n->finder, pb + 32, 16);
    n->crdate = (uint32_t)rd32(pb + 72);
    n->mddate = (uint32_t)rd32(pb + 76);
    gVCB.vcbLsMod = now();
    return noErr;
}

/* SetCatInfo : Finder Info complètes et dates, fichier ou dossier. */
static short set_cat_info(char *pb)
{
    MambaNode *n;
    short err;

    if ((err = writable()) != noErr)
        return err;
    if ((err = resolve(pb, 1, &n)) != noErr)
        return err;
    memcpy(n->finder, pb + 32, 16);
    memcpy(n->finder + 16, pb + 84, 16);
    n->crdate = (uint32_t)rd32(pb + 72);
    n->mddate = (uint32_t)rd32(pb + 76);
    gVCB.vcbLsMod = now();
    return noErr;
}

/* Volume modifiable (TFSVOL.a, CVFlgs) : verrou logiciel, vLckdErr ; verrou
 * matériel, wPrErr. */
static short writable(void)
{
    if (gVCB.vcbAtrb & 0x8000)
        return vLckdErr;
    if (gVCB.vcbAtrb & 0x0080)
        return wPrErr;
    return noErr;
}

/*
 * SetVolInfo (TFSVOL.a) : pour un volume externe, le File Manager rend
 * extFSErr avant de toucher au VCB (ExtOffLinCk) ; on fait ce que fait HFS :
 * dates, verrou logiciel seul, clump size, sauvegarde, numéro de séquence,
 * vcbFndrInfo (32 octets) et nom, coupé au premier « : » et à 27 octets.
 */
static short set_vol_info(char *pb)
{
    const unsigned char *name = (const unsigned char *)rd32(pb + 18);
    MambaNode *root = node_by_id(kRootDirID);
    short err = writable();

    if (err != noErr && err != vLckdErr)                    /* déverrouiller reste permis */
        return err;
    gVCB.vcbCrDate = (uint32_t)rd32(pb + 30);
    gVCB.vcbLsMod = (uint32_t)rd32(pb + 34);
    gVCB.vcbAtrb = (uint16_t)((gVCB.vcbAtrb & 0x7FFF) | (rd16(pb + 38) & 0x8000));
    gVCB.vcbClpSiz = rd32(pb + 52);
    gVCB.vcbVolBkUp = (uint32_t)rd32(pb + 72);
    gVCB.vcbVSeqNum = rd16(pb + 76);
    memcpy(gVCB.vcbFndrInfo, pb + 90, 32);
    if (name != NULL && name[0] > 0) {
        int len = 0;

        while (len < name[0] && len < 27 && name[len + 1] != ':')
            len++;
        if (len > 0) {
            set_name(root, name + 1, len);
            memcpy(gVCB.vcbVN, root->name, (size_t)len + 1);
        }
    }
    return noErr;
}

/* ---- Création, suppression, renommage, déplacement ------------------- */

static short check_leaf(const unsigned char *leaf, int len)
{
    int i;

    if (leaf == NULL || len == 0 || len > 31)
        return bdNamErr;
    for (i = 0; i < len; i++)
        if (leaf[i] == ':')
            return bdNamErr;
    return noErr;
}

/* Create et DirCreate (TFSDIR1.a, CreateCN) : nom existant, dupFNErr. */
static short create_node(char *pb, int dir)
{
    int hfs = dir || (rd16(pb + 6) & kHFSBit) != 0;
    const unsigned char *leaf;
    int len;
    MambaNode *parent, *n;
    short err;

    if ((err = writable()) != noErr)
        return err;
    err = resolve_path((const unsigned char *)rd32(pb + 18), base_dir(pb, hfs), &parent, &leaf,
                       &len);
    if (err != noErr)
        return err;
    if ((err = check_leaf(leaf, len)) != noErr)
        return err;
    if (child_by_name(parent->id, leaf, len) != NULL)
        return dupFNErr;
    if ((n = node_alloc()) == NULL)
        return dirFulErr;
    n->id = gNextCNID++;
    n->parent = parent->id;
    n->dir = (uint8_t)dir;
    set_name(n, leaf, len);
    n->crdate = n->mddate = now();
    touch(parent);
    if (dir)
        wr32(pb + 48, n->id);                               /* ioDirID */
    recount();
    return noErr;
}

static short delete_node(char *pb)
{
    int hfs = (rd16(pb + 6) & kHFSBit) != 0;
    MambaNode *n, *parent;
    short err;

    if ((err = writable()) != noErr)
        return err;
    if ((err = resolve(pb, hfs, &n)) != noErr)
        return err;
    if (n->id == kRootDirID || n->fixed)
        return fLckdErr;
    if (n->dir ? child_count(n->id, 0) != 0 : node_open(n))
        return fBsyErr;
    fork_set_blocks(&n->fork[0], 0);
    fork_set_blocks(&n->fork[1], 0);
    parent = node_by_id(n->parent);
    n->id = 0;
    if (parent != NULL)
        touch(parent);
    recount();
    return noErr;
}

/* Rename (IM II-105) : nouveau nom dans ioMisc ; sur la racine, le volume. */
static short rename_node(char *pb)
{
    int hfs = (rd16(pb + 6) & kHFSBit) != 0;
    const unsigned char *newname = (const unsigned char *)rd32(pb + 28);
    const unsigned char *leaf;
    MambaNode *n, *other;
    int len, j;
    short err;

    if ((err = writable()) != noErr)
        return err;
    if ((err = resolve(pb, hfs, &n)) != noErr)
        return err;
    if (newname == NULL)
        return bdNamErr;
    /* Dernier élément du nouveau nom (« Mamba:Nouveau » ou « Nouveau: »). */
    len = newname[0];
    while (len > 0 && newname[len] == ':')
        len--;
    for (j = len; j > 0 && newname[j] != ':'; j--)
        ;
    leaf = newname + j + 1;
    len -= j;
    if (n->id == kRootDirID) {
        if (len == 0 || len > 27)
            return bdNamErr;
        set_name(n, leaf, len);
        memcpy(gVCB.vcbVN, n->name, (size_t)len + 1);
        gVCB.vcbLsMod = now();
        return noErr;
    }
    if ((err = check_leaf(leaf, len)) != noErr)
        return err;
    if (n->fixed)
        return fLckdErr;
    other = child_by_name(n->parent, leaf, len);
    if (other != NULL && other != n)
        return dupFNErr;
    set_name(n, leaf, len);
    if (!n->dir) {
        sync_fcbs(n, 0);
        sync_fcbs(n, 1);
    }
    touch(node_by_id(n->parent));
    return noErr;
}

/* CatMove (IM IV-158) : ioNewName (28) et ioNewDirID (36) désignent le
 * dossier de destination ; refus de déplacer un dossier dans sa descendance. */
static short cat_move(char *pb)
{
    MambaNode *n, *dest, *p;
    short err;

    if ((err = writable()) != noErr)
        return err;
    if ((err = resolve(pb, 1, &n)) != noErr)
        return err;
    err = resolve_path((const unsigned char *)rd32(pb + 28),
                       rd32(pb + 36) != 0 ? rd32(pb + 36) : kRootDirID, &dest, NULL, NULL);
    if (err != noErr)
        return err == fnfErr ? dirNFErr : err;
    if (!dest->dir)
        return dirNFErr;
    if (n->id == kRootDirID || n->fixed)
        return fLckdErr;
    for (p = dest; p != NULL && p->id != kRootDirID; p = node_by_id(p->parent))
        if (p == n)
            return badMovErr;
    if (child_by_name(dest->id, n->name + 1, n->name[0]) != NULL)
        return dupFNErr;
    touch(node_by_id(n->parent));
    n->parent = dest->id;
    touch(dest);
    if (!n->dir) {
        sync_fcbs(n, 0);
        sync_fcbs(n, 1);
    }
    recount();
    return noErr;
}

/* SetFilLock, RstFilLock : sur les fichiers créés ; les nœuds de départ
 * restent verrouillés. */
static short set_lock(char *pb, int lock)
{
    int hfs = (rd16(pb + 6) & kHFSBit) != 0;
    MambaNode *n;
    short err;

    if ((err = writable()) != noErr)
        return err;
    if ((err = resolve(pb, hfs, &n)) != noErr)
        return err;
    if (n->dir)
        return fnfErr;
    if (n->id <= 24)                                        /* nœud de départ */
        return lock ? noErr : fLckdErr;
    n->fixed = (uint8_t)lock;
    touch(n);
    return noErr;
}

/* ---- Ouverture, lecture, écriture ------------------------------------ */

/*
 * Open, OpenRF (TFSDIR1.a, PermssnChk) : lecture (1) toujours accordée ;
 * fichier verrouillé, lecture seule pour ioPermssn 0, permErr sinon ; un
 * second écrivain sur le même fork reçoit opWrErr et le refnum du premier
 * (ioPermssn 0 : lecture seule). L'écriture partagée (fsRdWrShPerm) n'est
 * accordée que s'il n'y a pas d'autre écrivain.
 */
static short open_file(char *pb, int rsrc, char *f)
{
    int16_t step = rd16((char *)kFSFCBLen);
    unsigned char perm = (unsigned char)pb[27];
    int hfs = (rd16(pb + 6) & kHFSBit) != 0;
    int write = perm != fsRdPerm;
    MambaNode *n;
    short err;

    /* FCB libre choisi par le File Manager et passé dans D1 (FileOpen). */
    if (f == NULL)
        return tmfoErr;
    if ((err = resolve(pb, hfs, &n)) != noErr)
        return err;
    if (n->dir)
        return fnfErr;
    if (write && n->fixed) {
        if (perm != fsCurPerm) {
            wr16(pb + 24, 0);
            return permErr;
        }
        write = 0;
    }
    if (write) {
        int16_t other = writer_refnum(n->id, rsrc);

        if (other != 0) {
            if (perm != fsCurPerm) {
                wr16(pb + 24, other);
                return opWrErr;
            }
            write = 0;
        }
    }
    memset(f, 0, (size_t)step);
    wr32(f + 0, n->id);                                     /* fcbFlNum */
    f[4] = (char)((rsrc ? kFCBRsrc : 0) | (write ? kFCBWrite : 0)); /* fcbMdRByt */
    wr32(f + 20, (int32_t)&gVCB);                           /* fcbVPtr */
    wr32(f + 30, kBlock);                                   /* fcbClmpSize */
    memcpy(f + 50, n->finder, 4);                           /* fcbFType */
    wr16(pb + 24, (int16_t)(f - fcb_base()));               /* ioRefNum */
    sync_fcbs(n, rsrc);                                     /* EOF, PLen, nom, dossier */
    wr32(f + 16, 0);                                        /* fcbCrPs */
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

static MambaNode *fcb_node(const char *f, MambaFork **fork)
{
    MambaNode *n = node_by_id(rd32(f));

    if (n != NULL)
        *fork = &n->fork[(f[4] & kFCBRsrc) != 0];
    return n;
}

static short read_file(char *pb, char *f)
{
    int32_t pos = position(pb, f), req = rd32(pb + 36), n, i, eof;
    unsigned char *buf = (unsigned char *)rd32(pb + 32);
    MambaFork *fork = NULL;
    MambaNode *node = fcb_node(f, &fork);

    wr32(pb + 40, 0);
    if (pos < 0 || node == NULL)
        return posErr;
    eof = fork->eof;
    n = pos >= eof ? 0 : (req < eof - pos ? req : eof - pos);
    if (fork->content == kInBlocks)
        fork_copy(fork, pos, buf, n, 0);
    else
        for (i = 0; i < n; i++)
            buf[i] = generated_byte(fork->content, pos + i);
    wr32(pb + 40, n);                                       /* ioActCount */
    wr32(f + 16, pos + n);                                  /* fcbCrPs */
    wr32(pb + 46, pos + n);                                 /* ioPosOffset */
    return n < req ? eofErr : noErr;
}

/* Write (TFSRFN1.a, FileWrite) : permission d'écriture du FCB, puis
 * allocation ; si la place manque, écrit ce qui tient et rend dskFulErr. */
static short write_file(char *pb, char *f)
{
    int32_t pos = position(pb, f), req = rd32(pb + 36), end, n;
    unsigned char *buf = (unsigned char *)rd32(pb + 32);
    MambaFork *fork = NULL;
    MambaNode *node = fcb_node(f, &fork);
    short err = noErr;

    wr32(pb + 40, 0);
    if (!(f[4] & kFCBWrite))
        return wrPermErr;
    if (writable() != noErr)
        return writable();
    if (pos < 0 || node == NULL || req < 0)
        return posErr;
    /* Au-delà de l'EOF, HFS écrit à la position demandée (FileWrite : « extend
     * added to cur pos ») ; l'écart est rempli de zéros par l'allocation. Le
     * Resource Manager s'en sert pour écrire la carte d'un fichier. */
    end = pos + req;
    /* Une écriture ne fait que grandir le fork : après un Allocate, il peut
     * avoir plus de blocs que l'EOF n'en demande (réduire perdrait la carte
     * d'un fichier de ressources écrite plus loin). */
    if (phys(end) / kBlock > fork->blocks && !fork_set_blocks(fork, phys(end) / kBlock)) {
        fork_set_blocks(fork, fork->blocks + gFreeCount);   /* tout ce qui reste */
        end = (int32_t)fork->blocks * kBlock;
        if (end < pos)
            end = pos;
        err = dskFulErr;
    }
    if (pos > fork->eof && fork->eof < (int32_t)fork->blocks * kBlock) {
        static const unsigned char zero[kBlock];
        int32_t gap = pos - fork->eof, at = fork->eof;

        while (gap > 0) {                                   /* écart entre EOF et position */
            int32_t chunk = gap < kBlock ? gap : kBlock;

            fork_copy(fork, at, (unsigned char *)zero, chunk, 1);
            at += chunk;
            gap -= chunk;
        }
    }
    n = end - pos;
    fork_copy(fork, pos, buf, n, 1);
    if (end > fork->eof)
        fork->eof = end;
    wr32(pb + 40, n);                                       /* ioActCount */
    wr32(f + 16, pos + n);                                  /* fcbCrPs */
    wr32(pb + 46, pos + n);                                 /* ioPosOffset */
    f[4] |= (char)kFCBDirty;
    touch(node);
    sync_fcbs(node, (f[4] & kFCBRsrc) != 0);
    wr32(f + 16, pos + n);
    recount();
    return err;
}

/* SetEOF (ioMisc) : allonge avec des zéros ou raccourcit et libère. */
static short set_eof(char *pb, char *f)
{
    int32_t eof = rd32(pb + 28);
    MambaFork *fork = NULL;
    MambaNode *node = fcb_node(f, &fork);

    if (!(f[4] & kFCBWrite))
        return wrPermErr;
    if (writable() != noErr)
        return writable();
    if (node == NULL || eof < 0)
        return posErr;
    if (eof > (int32_t)fork->blocks * kBlock && !fork_set_blocks(fork, phys(eof) / kBlock))
        return dskFulErr;
    if (eof < fork->eof) {
        int32_t tail = phys(eof) - eof;

        fork_set_blocks(fork, phys(eof) / kBlock);
        if (tail > 0) {                                     /* zéros au-delà du nouvel EOF */
            static const unsigned char zero[kBlock];

            fork_copy(fork, eof, (unsigned char *)zero, tail, 1);
        }
    }
    fork->eof = eof;
    f[4] |= (char)kFCBDirty;
    touch(node);
    sync_fcbs(node, (f[4] & kFCBRsrc) != 0);
    recount();
    return noErr;
}

/* Allocate (ioReqCount) : réserve de la place sans changer l'EOF. */
static short allocate(char *pb, char *f)
{
    int32_t req = rd32(pb + 36), want;
    MambaFork *fork = NULL;
    MambaNode *node = fcb_node(f, &fork);
    short err = noErr;
    int16_t before;

    wr32(pb + 40, 0);
    if (!(f[4] & kFCBWrite))
        return wrPermErr;
    if (writable() != noErr)
        return writable();
    if (node == NULL || req < 0)
        return paramErr;
    before = fork->blocks;
    want = phys((int32_t)fork->blocks * kBlock + req) / kBlock;
    if (!fork_set_blocks(fork, want)) {
        fork_set_blocks(fork, fork->blocks + gFreeCount);
        err = dskFulErr;
    }
    wr32(pb + 40, (int32_t)(fork->blocks - before) * kBlock); /* ioActCount */
    sync_fcbs(node, (f[4] & kFCBRsrc) != 0);
    recount();
    return err;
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
    MambaNode *n;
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

/* SetupWDCB pour le volume SMB (MambaSMB.c), même convention qu'open_wd. */
short mamba_setup_wdcb(short vref, long proc_id, long dir_id, short *wd)
{
    short err;

    memset(&gWDPB, 0, sizeof(gWDPB));
    gWDPB.ioVRefNum = vref;
    gWDPB.ioWDProcID = proc_id;
    gWDPB.ioWDDirID = dir_id;
    err = hfs_dispatch((char *)&gWDPB, 0x0D);
    if (err == noErr)
        *wd = gWDPB.ioVRefNum;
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
    put_name(pb, node_by_id_root_name());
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
    case 0x03:                                              /* Write */
        if ((rd16(pb + 6) & kAsyncBit) && !gPending)
            gDeferNext = 1;
        return write_file(pb, f);
    case 0x10: return allocate(pb, f);                      /* Allocate */
    case 0x12: return set_eof(pb, f);                       /* SetEOF */
    case 0x08: return create_node(pb, 0);                   /* Create */
    case 0x09: return delete_node(pb);                      /* Delete */
    case 0x0B: return rename_node(pb);                      /* Rename */
    case 0x0D: return set_file_info(pb);                    /* SetFileInfo */
    case 0x41: return set_lock(pb, 1);                      /* SetFilLock */
    case 0x42: return set_lock(pb, 0);                      /* RstFilLock */
    case 0x11: wr32(pb + 28, rd32(f + 8)); return noErr;    /* GetEOF → ioMisc */
    case 0x18: wr32(pb + 46, rd32(f + 16)); return noErr;   /* GetFPos */
    case 0x44: return set_fpos(pb, f);                      /* SetFPos */
    case 0x0C: return get_file_info(pb);                    /* GetFileInfo */
    case 0x07: return get_vol_info(pb, a3);                 /* GetVolInfo, A3 = WDCB */
    case 0x13: case 0x45: return noErr;                     /* FlushVol, FlushFile */
    case 0x17: case 0x35:                                   /* Eject, Offline */
        /* Glisser le volume à la corbeille : le Finder ferme le Desktop,
         * appelle Eject, puis démonte (constaté sous Snow, comme sur le
         * volume SMB). Rien à éjecter : le volume reste monté et en ligne
         * jusqu'à UnmountVol. paramErr arrêtait le Finder avant. */
        return noErr;
    case 0x0E: return unmount();                            /* UnmountVol */
    case 0x60:                                              /* _HFSDispatch, D0 = selector */
        switch (d0) {
        case 9: return get_cat_info(pb);                    /* GetCatInfo */
        case 1: return open_wd(pb);                         /* OpenWD */
        case 2: return close_wd((char *)d1);                /* CloseWD, D1 = WDCB */
        case 7: return get_wd_info(pb, (char *)d1);         /* GetWDInfo, D1 = WDCB */
        case 5: return cat_move(pb);                        /* CatMove */
        case 6: return create_node(pb, 1);                  /* DirCreate */
        case 10: return set_cat_info(pb);                   /* SetCatInfo */
        case 11: return set_vol_info(pb);                   /* SetVolInfo */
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
    {
        short r;

        /* Volume servi par SMB (MambaSMB.c), ou MountVol sur son drive. */
        if (mamba_smb_handles(d0, pb, d1, a3, &r)) {
            record(d0, pb, ret, r);
            *result = r;
            return 1;
        }
    }
    /* MountVol sur notre drive : FindDrive a vu dQFSID non nul. */
    if (kMemoryVolume && d0 == kExtFSErr && (trap & 0xFF) == kMountVolTrap &&
        rd16(pb + 22) == gDriveNum && gDriveNum != 0) {
        if (!gMounted)
            mount();
        record(d0, pb, ret, noErr);
        *result = noErr;
        return 1;
    }
    if (kMemoryVolume && targets_us()) {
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
    "    movem.l %d1-%d2/%a0-%a1,-(%sp)\n"
    "    move.l %a0,-(%sp)\n"
    "    jsr mamba_drvr_status\n"
    "    addq.l #4,%sp\n"
    "    movem.l (%sp)+,%d1-%d2/%a0-%a1\n"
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
 * Uninstall : refusé tant qu'un volume (en mémoire ou SMB) est monté ou
 * qu'un CmdDone est en attente ; hors attente, la VBL task n'est pas
 * installée. Les deux drives sortent de la drive queue. Unhook (ancienne
 * valeur rendue à ToExtFS) seulement si MambaTrace est en tête de chaîne,
 * comme le NetBoot AppleTalk de la ROM (BootUtils.a) ; sinon le hook suivant garde notre adresse et MambaTrace
 * transmet désormais tout. Code et données restent résidents : un hook
 * chaîné au-dessus peut encore nous appeler.
 */
static short uninstall(char *pb)
{
    int unhooked = 0;

    if (gMounted || gPending || mamba_smb_mounted())
        return fBsyErr;
    if (!gUninstalled) {
        gUninstalled = 1;
        if (kMemoryVolume)
            Dequeue((QElemPtr)&gDrive.q, (QHdrPtr)kDrvQHdr);
        mamba_smb_uninstall();
    }
    if (*(volatile long *)kToExtFS == (long)mamba_hook) {
        *(volatile long *)kToExtFS = mamba_old_hook;
        unhooked = 1;
    }
    wr16(pb + 28, (int16_t)unhooked);                       /* csParam[0] */
    return noErr;
}

int mamba_drvr_status(char *pb)
{
    if (rd16(pb + 26) == kMambaCsTraceLog) {                /* csCode */
        wr32(pb + 28, (int32_t)&gLog);                      /* csParam */
        return noErr;
    }
    if (rd16(pb + 26) == kMambaCsSmbStats) {
        wr32(pb + 28, (int32_t)mamba_smb_stats());
        return noErr;
    }
    return statusErr;
}

static int16_t gEjects;                 /* Control ejectCode reçus (diagnostic) */

int mamba_drvr_control(char *pb)
{
    switch (rd16(pb + 26)) {                                /* csCode */
    case kMambaCsUninstall:
        return uninstall(pb);
    case kMambaCsConnect:                                   /* csParam : MambaConnect * */
        return mamba_smb_connect((MambaConnect *)rd32(pb + 28));
    case 21:                                                /* icône du support */
    case 22:                                                /* icône du drive */
        wr32(pb + 28, (int32_t)&gMediaIcon);                /* csParam */
        return noErr;
    case 1:                                                 /* killCode */
        return noErr;
    case 7:                                                 /* ejectCode (IM II-215) */
        gEjects++;
        return noErr;                                       /* rien à éjecter : volume réseau */
    case 65:                                                /* accRun, par SystemTask */
        if (!mamba_smb_idle())
            mamba_driver_need_time(0);
        return noErr;
    }
    return controlErr;
}

static DCtlHandle gDCE;

/* dNeedTime ($2000 de dCtlFlags) : SystemTask appelle alors le driver par
 * Control accRun (csCode 65) à chaque tour, en contexte application (IM
 * I-444, II-189). Mis seulement quand une libération attend. */
void mamba_driver_need_time(int on)
{
    if (gDCE == NULL)
        return;
    (*gDCE)->dCtlDelay = 0;
    if (on)
        (*gDCE)->dCtlFlags |= 0x2000;
    else
        (*gDCE)->dCtlFlags &= ~0x2000;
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
    gDCE = h;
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
    gLog.capacity = kMambaTraceMax;
    gLog.memory_volume = kMemoryVolume;
    if (kMemoryVolume) {
        /* Allocation blocks des forks modifiables, réservée pour toute la session. */
        gAllocBlocks = NewPtrSysClear((long)kAllocBlocks * kBlock);
        if (gAllocBlocks == NULL)
            return;
        alloc_blocks_init();
        nodes_init();
        gLog.alloc_blocks = (int32_t)gAllocBlocks;
        gLog.nodes = (int32_t)gNodes;
        gLog.next = (int32_t)gNext;
    }
    /* Client SMB : bloc de libsmb2 et pile privée. */
    gLog.smb_ready = (int16_t)mamba_smb_init(kSmbBlock, kSmbStack);
    gDrive.q.dQRefNum = install_driver(); /* 0 si l'installation échoue */
    if (kMemoryVolume) {
        gDriveNum = first_free_drive();
        gDrive.q.qType = 3; /* drvQType */
        gDrive.q.dQDrive = gDriveNum;
        gDrive.q.dQFSID = kMambaFSID;
        gLog.drive = gDriveNum;
        Enqueue((QElemPtr)&gDrive.q, (QHdrPtr)kDrvQHdr);
    }
    /* Drive du volume SMB, monté après la connexion (Control kMambaCsConnect). */
    mamba_smb_setup(first_free_drive(), gDrive.q.dQRefNum);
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
    if (kMemoryVolume) {
        ParamBlockRec pb;

        memset(&pb, 0, sizeof(pb));
        pb.volumeParam.ioVRefNum = gDriveNum;
        gLog.boot_mount = PBMountVol(&pb);
    }
}
