/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * MambaTrace — le plus petit système de fichiers externe de Mamba, pour
 * l'observation (M0 → M1). Extension (INIT) qui se chaîne à ToExtFS, note
 * chaque appel que le File Manager lui transmet, et réclame une disquette
 * dont le bloc 0 commence par « MAMBA-DISQUE » en insérant un VCB verrouillé.
 * Les autres requêtes sur ce volume reçoivent extFSErr : il s'agit de voir ce
 * qui arrive, pas encore de servir les appels.
 *
 * Contrat observé (docs/notes/interface-externe-system6.md) : appel avec
 * D0 = code, A0 = bloc de paramètres, retour du résultat dans D0 ;
 * extFSErr (-58) signifie « pas pour moi ». Tout le reste des registres est
 * préservé. Aucune allocation ni appel au File Manager dans le crochet : la
 * mémoire est réservée au démarrage, la disquette est lue par son pilote.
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

enum {
    kToExtFS = 0x3F2,
    kVCBQHdr = 0x356,
    kDrvQHdr = 0x308,
    kExtFSErr = -58,
    kMountVolTrap = 0x0F, /* octet bas de _MountVol ($A00F) */
    kMambaFSID = 0x4D4D,  /* 'MM' */
    kMambaVRefNum = -77
};

static const char kMark[] = "MAMBA-DISQUE";

/* Données résidentes : dans le BSS, alloué en tas système par la relocation
 * Retro68 puisque l'INIT y est chargée (attribut sysheap). */
static MambaTraceLog gLog;
static VCB gVCB;
static int gMounted;
static unsigned char gBlock[512];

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
    "mamba_hook:\n"
    "    subq.l #4,%sp\n"                  /* case de saut */
    "    movem.l %d0-%d7/%a0-%a6,-(%sp)\n" /* 60 octets */
    "    subq.l #4,%sp\n"                  /* résultat */
    "    move.l %sp,-(%sp)\n"              /* &résultat */
    "    move.l 72(%sp),-(%sp)\n"          /* adresse de retour de l'appelant */
    "    move.l %a0,-(%sp)\n"              /* bloc de paramètres */
    "    move.l %d0,-(%sp)\n"              /* code reçu */
    "    jsr mamba_hook_c\n"
    "    lea 16(%sp),%sp\n"
    "    move.l (%sp)+,%d1\n"              /* résultat ; pile : registres, case, retour */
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
    "    rts\n");

static int16_t rd16(const char *p) { return *(const int16_t *)p; }
static int32_t rd32(const char *p) { return *(const int32_t *)p; }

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

static short driver_of(short drive)
{
    DrvQEl *q = (DrvQEl *)((QHdr *)kDrvQHdr)->qHead;

    for (; q != NULL; q = (DrvQEl *)q->qLink)
        if (q->dQDrive == drive)
            return q->dQRefNum;
    return 0;
}

/* Lit le bloc 0 par le pilote du lecteur (Device Manager, pas File Manager). */
static int disk_marked(short drive, short dref)
{
    ParamBlockRec pb;

    if (dref == 0)
        return 0;
    memset(&pb, 0, sizeof(pb));
    pb.ioParam.ioRefNum = dref;
    pb.ioParam.ioVRefNum = drive;
    pb.ioParam.ioBuffer = (Ptr)gBlock;
    pb.ioParam.ioReqCount = sizeof(gBlock);
    pb.ioParam.ioPosMode = fsFromStart;
    pb.ioParam.ioPosOffset = 0;
    if (PBReadSync(&pb) != noErr)
        return 0;
    return memcmp(gBlock, kMark, sizeof(kMark) - 1) == 0;
}

static void mount(short drive, short dref)
{
    static const unsigned char name[] = "\pMamba";

    memset(&gVCB, 0, sizeof(gVCB));
    gVCB.qType = 5; /* fsQType */
    gVCB.vcbSigWord = kMambaFSID;
    gVCB.vcbAtrb = 0x8080; /* verrouillé par logiciel et par matériel */
    gVCB.vcbNmAlBlks = 1;
    gVCB.vcbAlBlkSiz = 512;
    gVCB.vcbClpSiz = 512;
    memcpy(gVCB.vcbVN, name, (size_t)name[0] + 1);
    gVCB.vcbDrvNum = drive;
    gVCB.vcbDRefNum = dref;
    gVCB.vcbFSID = kMambaFSID;
    gVCB.vcbVRefNum = kMambaVRefNum;
    /* Repère pour MambaTest : signature et adresse du journal. */
    gVCB.vcbFndrInfo[0] = kMambaTraceMagic;
    gVCB.vcbFndrInfo[1] = (LONGINT)&gLog;
    Enqueue((QElemPtr)&gVCB, (QHdrPtr)kVCBQHdr);
    gMounted = 1;
}

int mamba_hook_c(long d0, char *pb, long ret, long *result)
{
    short trap = rd16(pb + 6);

    if (d0 == kExtFSErr && (trap & 0xFF) == kMountVolTrap && !gMounted) {
        short drive = rd16(pb + 22);
        short dref = driver_of(drive);

        if (disk_marked(drive, dref)) {
            mount(drive, dref);
            record(d0, pb, ret, noErr);
            *result = noErr;
            return 1;
        }
    }
    if (gMounted && (rd16(pb + 22) == kMambaVRefNum || gVCB.vcbDrvNum == rd16(pb + 22))) {
        record(d0, pb, ret, kExtFSErr);
        *result = kExtFSErr;
        return 1;
    }
    record(d0, pb, ret, 1); /* 1 : transmis à l'ancien crochet */
    return 0;
}

extern void mamba_hook(void);

void _start(void)
{
    Handle self;

    RETRO68_RELOCATE();
    /* Rester résident : le système libérerait sinon la ressource après l'appel. */
    self = Get1Resource('INIT', 128);
    if (self != NULL)
        DetachResource(self);
    gLog.magic = kMambaTraceMagic;
    mamba_old_hook = *(volatile long *)kToExtFS;
    gLog.old_hook = mamba_old_hook;
    *(volatile long *)kToExtFS = (long)mamba_hook;
}
