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

/* ---- Service en lecture seule du volume Mamba (M1) ------------------- */

enum {
    kFCBSPtr = 0x34E,
    kFSFCBLen = 0x3F6,
    kRootDirID = 2,
    kWitnessFileNum = 16,
    kBusyBit = 0x0040 /* vcbAtrb : fichiers ouverts */
};

static void wr16(char *p, int16_t v) { *(int16_t *)p = v; }
static void wr32(char *p, int32_t v) { *(int32_t *)p = v; }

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

/* Dernier élément d'un chemin (« Mamba:Lisez-moi » → « Lisez-moi »). */
static int is_witness(const unsigned char *name)
{
    static const char want[] = kMambaWitnessName;
    int n, i, start = 1;

    if (name == NULL)
        return 0;
    for (i = 1; i <= name[0]; i++)
        if (name[i] == ':')
            start = i + 1;
    n = name[0] - start + 1;
    if (n != (int)sizeof(want) - 1)
        return 0;
    for (i = 0; i < n; i++) {
        unsigned char c = name[start + i], w = (unsigned char)want[i];
        if (c >= 'a' && c <= 'z') c = (unsigned char)(c - 32);
        if (w >= 'a' && w <= 'z') w = (unsigned char)(w - 32);
        if (c != w)
            return 0;
    }
    return 1;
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

/* Champs communs à GetFileInfo (bloc de 80 octets) et GetCatInfo. */
static void fill_file(char *pb, int catalog)
{
    int16_t refnum = 0;
    char *base = fcb_base();
    int16_t len = rd16(base), step = rd16((char *)kFSFCBLen), off;

    for (off = 2; off + step <= len; off += step)
        if (rd32(base + off) == kWitnessFileNum && rd32(base + off + 20) == (int32_t)&gVCB)
            refnum = off;
    wr16(pb + 24, refnum);                                  /* ioFRefNum */
    pb[30] = (char)(0x01 | (refnum ? 0x80 : 0));            /* verrouillé, ouvert */
    memset(pb + 32, 0, 16);                                 /* ioFlFndrInfo */
    memcpy(pb + 32, "TEXTttxt", 8);
    wr32(pb + 48, kWitnessFileNum);                         /* ioFlNum / ioDirID */
    wr16(pb + 52, 0);
    wr32(pb + 54, kMambaWitnessSize);                       /* ioFlLgLen */
    wr32(pb + 58, (kMambaWitnessSize + 511) & ~511L);       /* ioFlPyLen */
    wr16(pb + 62, 0);
    wr32(pb + 64, 0);
    wr32(pb + 68, 0);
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
    wr16(pb + 52, 1);                                       /* ioDrNmFls */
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
    if (index > 1 || (index == 0 && !is_witness(name)))
        return fnfErr;
    fill_file(pb, 1);
    if (index > 0)
        put_name(pb, kMambaWitnessName);
    return noErr;
}

static short get_file_info(char *pb)
{
    int16_t index = rd16(pb + 28);
    const unsigned char *name = (const unsigned char *)rd32(pb + 18);

    if (index > 1 || (index <= 0 && !is_witness(name)))
        return fnfErr;
    fill_file(pb, 0);
    if (index > 0)
        put_name(pb, kMambaWitnessName);
    return noErr;
}

static short open_witness(char *pb, int rsrc)
{
    static const unsigned char cname[] = "\p" kMambaWitnessName;
    char *base = fcb_base();
    int16_t len = rd16(base), step = rd16((char *)kFSFCBLen), off;
    unsigned char perm = (unsigned char)pb[27];
    char *f;

    if (!is_witness((const unsigned char *)rd32(pb + 18)))
        return fnfErr;
    if (perm == fsWrPerm || perm == fsRdWrPerm || perm == fsRdWrShPerm)
        return wPrErr;
    for (off = 2; off + step <= len; off += step)
        if (rd32(base + off) == 0)
            break;
    if (off + step > len)
        return tmfoErr;
    f = base + off;
    memset(f, 0, (size_t)step);
    wr32(f + 0, kWitnessFileNum);                           /* fcbFlNum */
    f[4] = (char)(rsrc ? 0x02 : 0x00);                      /* fcbMdRByt : lecture seule */
    wr32(f + 8, rsrc ? 0 : kMambaWitnessSize);              /* fcbEOF */
    wr32(f + 12, rsrc ? 0 : (kMambaWitnessSize + 511) & ~511L);
    wr32(f + 16, 0);                                        /* fcbCrPs */
    wr32(f + 20, (int32_t)&gVCB);                           /* fcbVPtr */
    wr32(f + 30, 512);                                      /* fcbClmpSize */
    memcpy(f + 50, "TEXT", 4);                              /* fcbFType */
    wr32(f + 58, kRootDirID);                               /* fcbDirID */
    memcpy(f + 62, cname, (size_t)cname[0] + 1);            /* fcbCName */
    wr16(pb + 24, off);                                     /* ioRefNum */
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

static short read_witness(char *pb, char *f)
{
    int32_t pos = position(pb, f), eof = rd32(f + 8), req = rd32(pb + 36), n, i;
    unsigned char *buf = (unsigned char *)rd32(pb + 32);

    wr32(pb + 40, 0);
    if (pos < 0)
        return posErr;
    n = pos >= eof ? 0 : (req < eof - pos ? req : eof - pos);
    for (i = 0; i < n; i++)
        buf[i] = mamba_witness_byte(pos + i);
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

static short serve(long d0, char *pb)
{
    int low = rd16(pb + 6) & 0xFF;
    char *f = by_refnum(low) ? our_fcb(rd16(pb + 24)) : NULL;

    if (by_refnum(low) && f == NULL)
        return rfNumErr;
    switch (low) {
    case 0x00: return open_witness(pb, 0);                  /* Open */
    case 0x0A: return open_witness(pb, 1);                  /* OpenRF */
    case 0x01:                                              /* Close */
        memset(f, 0, (size_t)rd16((char *)kFSFCBLen));
        if (!any_open())
            gVCB.vcbAtrb &= ~kBusyBit;
        return noErr;
    case 0x02: return read_witness(pb, f);                  /* Read */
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
        case 5: case 6: case 10:                            /* CatMove, DirCreate, SetCatInfo */
            return wPrErr;
        }
        return paramErr;
    }
    return paramErr;                                        /* non pris en charge, explicite */
}

static int targets_us(char *pb)
{
    int low = rd16(pb + 6) & 0xFF;
    int16_t vref = rd16(pb + 22);

    if (!gMounted)
        return 0;
    if (by_refnum(low))
        return our_fcb(rd16(pb + 24)) != NULL;
    return vref == kMambaVRefNum || vref == gVCB.vcbDrvNum;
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
    if (targets_us(pb)) {
        *result = serve(d0, pb);
        record(d0, pb, ret, (short)*result);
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
