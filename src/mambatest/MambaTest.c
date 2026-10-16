/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * MambaTest — application de diagnostic M0. Écrit en texte sur le port modem
 * (.AOut) l'environnement utile à l'external file system, puis un
 * marqueur de fin, et éteint la machine. Aucun hook n'est installé ; les
 * structures système sont seulement lues.
 *
 * Globales basses lues (Inside Macintosh III, résumé du File Manager et du
 * Device Manager ; IV-178 à IV-182) : ToExtFS $3F2, VCBQHdr $356,
 * DrvQHdr $308, UTableBase $11C, UnitNtryCnt $1D2, SysZone $2A6,
 * ApplZone $2AA, FSFCBLen $3F6, MemTop $108, BufPtr $10C.
 */
#include <Devices.h>
#include <Files.h>
#include <Memory.h>
#include <Multiverse.h>
#include <OSUtils.h>

#include "MambaTrace.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#define LM_LONG(addr) (*(volatile long *)(addr))
#define LM_WORD(addr) (*(volatile short *)(addr))

enum {
    kToExtFS = 0x3F2,
    kFSFCBLen = 0x3F6,
    kVCBQHdr = 0x356,
    kDrvQHdr = 0x308,
    kUTableBase = 0x11C,
    kUnitNtryCnt = 0x1D2,
    kSysZone = 0x2A6,
    kApplZone = 0x2AA,
    kMemTop = 0x108,
    kBufPtr = 0x10C,
    kDRAMBased = 0x0040 /* dCtlFlags : driver en mémoire, dCtlDriver est un handle */
};

static short gOut;

static void put(const char *s)
{
    long count = (long)strlen(s);

    if (gOut != 0)
        FSWrite(gOut, &count, s);
}

static void line(const char *fmt, ...) __attribute__((format(printf, 1, 2)));

static void line(const char *fmt, ...)
{
    char buf[160];
    va_list ap;

    va_start(ap, fmt);
    vsnprintf(buf, sizeof(buf) - 2, fmt, ap);
    va_end(ap);
    strcat(buf, "\r\n");
    put(buf);
}

/* Copie une chaîne Pascal en chaîne C bornée. */
static void p2c(char *dst, const unsigned char *src, int max)
{
    int n = src[0] < max - 1 ? src[0] : max - 1;

    memcpy(dst, src + 1, (size_t)n);
    dst[n] = '\0';
}

static void report_environment(void)
{
    SysEnvRec env;
    OSErr err = SysEnvirons(1, &env);

    line("sysenv err=%d machine=%d systeme=%04X processeur=%d fpu=%d couleur=%d",
         err, env.machineType, (unsigned)env.systemVersion, env.processor,
         env.hasFPU, env.hasColorQD);
    THz appl = GetZone();
    long sys_free;

    SetZone((THz)LM_LONG(kSysZone)); /* SystemZone() n'a pas de glue dans multiversal */
    sys_free = (long)FreeMem();
    SetZone(appl);
    MaxApplZone();
    line("memoire MemTop=%08lX BufPtr=%08lX libre_sys=%ld libre_appl=%ld",
         LM_LONG(kMemTop), LM_LONG(kBufPtr), sys_free, (long)FreeMem());
    line("zones sys=%08lX appl=%08lX", LM_LONG(kSysZone), LM_LONG(kApplZone));
    line("ToExtFS=%08lX FSFCBLen=%d", LM_LONG(kToExtFS), LM_WORD(kFSFCBLen));
}

static void report_volumes(void)
{
    VCB *vcb = (VCB *)((QHdr *)kVCBQHdr)->qHead;
    char name[32];

    for (; vcb != NULL; vcb = (VCB *)vcb->qLink) {
        p2c(name, vcb->vcbVN, sizeof(name));
        line("volume ref=%d fsid=%d sig=%04X nom=%s", vcb->vcbVRefNum, vcb->vcbFSID,
             (unsigned)vcb->vcbSigWord, name);
    }
}

static void report_drives(void)
{
    DrvQEl *drv = (DrvQEl *)((QHdr *)kDrvQHdr)->qHead;

    for (; drv != NULL; drv = (DrvQEl *)drv->qLink)
        line("drive num=%d unite=%d fsid=%d", drv->dQDrive, drv->dQRefNum, drv->dQFSID);
}

static void report_drivers(void)
{
    DCtlHandle *table = (DCtlHandle *)LM_LONG(kUTableBase);
    short count = LM_WORD(kUnitNtryCnt);
    char name[64];
    short unit;

    line("unites=%d", count);
    for (unit = 0; unit < count; unit++) {
        DCtlHandle h = table[unit];
        unsigned char *drvr;

        if (h == NULL || *h == NULL)
            continue;
        drvr = (unsigned char *)(*h)->dCtlDriver;
        if ((*h)->dCtlFlags & kDRAMBased)
            drvr = drvr != NULL ? *(unsigned char **)drvr : NULL;
        if (drvr == NULL)
            continue;
        /* drvrName commence à l'octet 18 de l'en-tête du driver. */
        p2c(name, drvr + 18, sizeof(name));
        line("driver unite=%d ref=%d nom=%s", unit, -(unit + 1), name);
    }
}

/* Volume d'un external file system (vcbFSID non nul), ou NULL. */
static VCB *external_vcb(void)
{
    VCB *vcb = (VCB *)((QHdr *)kVCBQHdr)->qHead;

    for (; vcb != NULL; vcb = (VCB *)vcb->qLink)
        if (vcb->vcbFSID != 0)
            return vcb;
    return NULL;
}

static void dump_trace(const MambaTraceLog *log)
{
    int i;

    line("trace ancien_hook=%08lX entrees=%d perdues=%d differes=%d hors_file=%d en_fsqueue=%d",
         (long)log->old_hook, log->count, log->lost, log->deferred, log->released, log->queued);
    for (i = 0; i < log->count && i < kMambaTraceMax; i++) {
        const MambaTraceEntry *e = &log->entries[i];

        line("trace %u trap=%04X d0=%ld ret=%08lX pb=%08lX qtype=%d iores=%d vref=%d ref=%d "
             "reponse=%d nom=%s",
             e->seq, (unsigned)(uint16_t)e->trap, (long)e->d0, (long)e->ret, (long)e->pb,
             e->qtype, e->ioresult, e->vref, e->refnum, e->answer, e->name);
    }
}

static int gChecks, gFailures;
static volatile int gCompletions;
static volatile short gCompletionResult;

/* Completion routine d'E/S : appelée avec A0 = bloc, souvent à niveau
 * d'interruption ; ne fait que noter l'appel. */
static void read_done(void)
{
    ParmBlkPtr pb;

    __asm__ volatile("move.l %%a0,%0" : "=g"(pb));
    gCompletionResult = pb->ioParam.ioResult;
    gCompletions++;
}

/* Hook de test chaîné au-dessus de MambaTrace : saute à l'ancien hook,
 * rangé dans le long qui le précède, sans toucher pile ni registres. */
__asm__(
    "    .text\n"
    "    .align 2\n"
    "    .globl test_hook_old\n"
    "test_hook_old:\n"
    "    .long 0\n"
    "    .globl test_hook\n"
    "test_hook:\n"
    "    move.l test_hook_old(%pc),-(%sp)\n"
    "    rts\n");
extern void test_hook(void);
extern long test_hook_old;

/* Drive étranger : dQFSID ni nul ni 'MM', sans driver. */
static struct {
    char flags[4];
    DrvQEl q;
} gForeign;

/* MountVol sur le drive étranger : FindDrive rend extFSErr et la requête
 * parcourt la chaîne ToExtFS, que personne ne revendique. */
static OSErr foreign_mount(void)
{
    ParamBlockRec pb;
    OSErr err;

    gForeign.q.qType = 3;
    gForeign.q.dQDrive = 30;
    gForeign.q.dQFSID = 0x5858; /* 'XX' */
    Enqueue((QElemPtr)&gForeign.q, (QHdrPtr)kDrvQHdr);
    memset(&pb, 0, sizeof(pb));
    pb.volumeParam.ioVRefNum = gForeign.q.dQDrive;
    err = PBMountVol(&pb);
    Dequeue((QElemPtr)&gForeign.q, (QHdrPtr)kDrvQHdr);
    return err;
}

/* Control kMambaCsUninstall au driver .Mamba ; *unhooked reçoit csParam[0]. */
static OSErr mamba_uninstall(short *unhooked)
{
    CntrlParam cp;
    short ref;
    OSErr err;

    *unhooked = -1;
    err = OpenDriver("\p.Mamba", &ref);
    if (err != noErr)
        return err;
    memset(&cp, 0, sizeof(cp));
    cp.ioCRefNum = ref;
    cp.csCode = kMambaCsUninstall;
    err = PBControlSync((ParmBlkPtr)&cp);
    *unhooked = cp.csParam[0];
    return err;
}

/* Drive Mamba encore inscrit dans la drive queue ? */
static int mamba_drive_present(void)
{
    DrvQEl *q = (DrvQEl *)((QHdr *)kDrvQHdr)->qHead;

    for (; q != NULL && q->dQFSID != kMambaFSID; q = (DrvQEl *)q->qLink)
        ;
    return q != NULL;
}

static void check(int ok, const char *what, OSErr err)
{
    gChecks++;
    if (!ok)
        gFailures++;
    line("%s %s err=%d", ok ? "OK" : "ECHEC", what, err);
}

/* CRC de cksum(1) POSIX, comme experiments/libsmb2. */
static unsigned long cksum_update(unsigned long crc, const unsigned char *p, long n)
{
    int i;

    while (n-- > 0) {
        crc ^= (unsigned long)*p++ << 24;
        for (i = 0; i < 8; i++)
            crc = (crc & 0x80000000UL) ? (crc << 1) ^ 0x04C11DB7UL : crc << 1;
        crc &= 0xFFFFFFFFUL;
    }
    return crc;
}

static unsigned long cksum_final(unsigned long crc, unsigned long len)
{
    unsigned char b;

    for (; len; len >>= 8) {
        b = (unsigned char)(len & 0xff);
        crc = cksum_update(crc, &b, 1);
    }
    return ~crc & 0xFFFFFFFFUL;
}

/* Service en lecture seule du volume réclamé par MambaTrace (M1), puis journal. */
static void pstr(unsigned char *dst, const char *src)
{
    dst[0] = (unsigned char)strlen(src);
    memcpy(dst + 1, src, dst[0]);
}

/* GetCatInfo par nom (index 0) depuis vref/dirID. */
static OSErr cat_by_name(short vref, long dir, const char *path, CInfoPBRec *cpb)
{
    static unsigned char name[256];

    pstr(name, path);
    memset(cpb, 0, sizeof(*cpb));
    cpb->hFileInfo.ioNamePtr = name;
    cpb->hFileInfo.ioVRefNum = vref;
    cpb->hFileInfo.ioDirID = dir;
    return PBGetCatInfoSync(cpb);
}

/* GetFileInfo non HFS (sans dirID) : seul ioVRefNum, éventuellement un WD
 * refnum, donne le dossier de départ. */
static OSErr finfo(short vref, const char *path, ParamBlockRec *pb)
{
    static unsigned char name[256];

    pstr(name, path);
    memset(pb, 0, sizeof(*pb));
    pb->fileParam.ioNamePtr = name;
    pb->fileParam.ioVRefNum = vref;
    return PBGetFInfoSync(pb);
}

/* Arborescence : chemins, WDCB, noms MacRoman, limites et gros fichier. */
static void tree_probes(short vref)
{
    static const char summer[] = "\x83t\x8E \x88 Cupertino";      /* « Été à Cupertino » */
    static const char summer_lower[] = "\x8Et\x8E \x88 cupertino"; /* « été à cupertino » */
    static const char *const want[3] = { summer, kMambaLongName, "Sous-dossier" };
    CInfoPBRec cpb;
    ParamBlockRec pb;
    HParamBlockRec hpb;
    WDPBRec wpb;
    unsigned char name[64], buf[300];
    short wd, wd2, oldvol, refnum;
    long i, j;
    OSErr err, err2;
    int ok;

    err = cat_by_name(vref, 0, "Mamba:Dossier:Sous-dossier:Gros fichier", &cpb);
    line("arbre : chemin complet err=%d taille=%ld parent=%ld", err, cpb.hFileInfo.ioFlLgLen,
         cpb.hFileInfo.ioFlParID);
    check(err == noErr && !(cpb.hFileInfo.ioFlAttrib & 0x10) &&
              cpb.hFileInfo.ioFlLgLen == kMambaBigSize && cpb.hFileInfo.ioFlParID == 22,
          "arbre chemin complet", err);

    err = cat_by_name(vref, 0, "Mamba:Dossier", &cpb);
    check(err == noErr && (cpb.dirInfo.ioFlAttrib & 0x10) && cpb.dirInfo.ioDrDirID == 20 &&
              cpb.dirInfo.ioDrNmFls == 3 && cpb.dirInfo.ioDrParID == 2,
          "arbre dossier par chemin", err);

    ok = 1;
    for (i = 1; i <= 4; i++) {
        memset(&cpb, 0, sizeof(cpb));
        name[0] = 0;
        cpb.hFileInfo.ioNamePtr = name;
        cpb.hFileInfo.ioVRefNum = vref;
        cpb.hFileInfo.ioFDirIndex = (short)i;
        cpb.hFileInfo.ioDirID = 20;
        err = PBGetCatInfoSync(&cpb);
        if (i == 4)
            ok = ok && err == fnfErr;
        else
            ok = ok && err == noErr && name[0] == strlen(want[i - 1]) &&
                 memcmp(name + 1, want[i - 1], name[0]) == 0 &&
                 (cpb.hFileInfo.ioFlParID == 20 || cpb.dirInfo.ioDrParID == 20);
    }
    check(ok, "arbre enumeration Dossier (nom accentue, nom de 31 octets)", err);

    /* Working directory sur « Dossier », recyclé pour le même procID. */
    memset(&wpb, 0, sizeof(wpb));
    pstr(name, "Dossier");
    wpb.ioNamePtr = name;
    wpb.ioVRefNum = vref;
    wpb.ioWDProcID = 'MMBT';
    wpb.ioWDDirID = 2;
    err = PBOpenWDSync(&wpb);
    wd = wpb.ioVRefNum;
    memset(&wpb, 0, sizeof(wpb));
    wpb.ioNamePtr = NULL;                                   /* le dossier 20 lui-même */
    wpb.ioVRefNum = vref;
    wpb.ioWDProcID = 'MMBT';
    wpb.ioWDDirID = 20;
    err2 = PBOpenWDSync(&wpb);
    wd2 = wpb.ioVRefNum;
    memset(&wpb, 0, sizeof(wpb));
    wpb.ioVRefNum = wd;
    wpb.ioNamePtr = name;
    err2 = err2 ? err2 : PBGetWDInfoSync(&wpb);
    line("arbre : OpenWD err=%d wd=%d recycle=%d GetWDInfo err=%d vref=%d dir=%ld", err, wd,
         wd2, err2, wpb.ioWDVRefNum, wpb.ioWDDirID);
    check(err == noErr && err2 == noErr && wd <= -4096 && wd2 == wd &&
              wpb.ioWDVRefNum == vref && wpb.ioWDDirID == 20,
          "arbre OpenWD, recyclage, GetWDInfo", err);

    /* GetVolInfo sur le WD : valence du dossier, fournie par MambaTrace. */
    memset(&hpb, 0, sizeof(hpb));
    hpb.volumeParam.ioVRefNum = wd;
    err = PBHGetVInfoSync(&hpb);
    line("arbre : HGetVInfo WD err=%d fichiers=%d sig=%04X fsid=%04X", err,
         hpb.volumeParam.ioVNmFls, (unsigned)hpb.volumeParam.ioVSigWord,
         (unsigned)hpb.volumeParam.ioVFSID);
    check(err == noErr && hpb.volumeParam.ioVNmFls == 3 && hpb.volumeParam.ioVSigWord == 0x4244 &&
              hpb.volumeParam.ioVFSID == kMambaFSID,
          "arbre GetVolInfo sur un WD (valence)", err);

    /* Par le WD refnum : nom accentué en minuscules, chemin relatif, parent. */
    err = finfo(wd, summer_lower, &pb);
    check(err == noErr && pb.fileParam.ioFlLgLen == 23, "arbre nom MacRoman sans casse via WD",
          err);
    err = finfo(wd, ":Sous-dossier:Gros fichier", &pb);
    err2 = finfo(wd, "::Lisez-moi", &pb);
    check(err == noErr && err2 == noErr && pb.fileParam.ioFlLgLen == kMambaWitnessSize,
          "arbre chemins relatifs et parent via WD", err ? err : err2);

    /* Volume par défaut sur le WD : ioVRefNum 0 passe par le WDCB par défaut. */
    memset(&hpb, 0, sizeof(hpb));
    PBGetVolSync((ParmBlkPtr)&hpb);
    oldvol = hpb.volumeParam.ioVRefNum;
    memset(&hpb, 0, sizeof(hpb));
    hpb.volumeParam.ioVRefNum = wd;
    err = PBSetVolSync((ParmBlkPtr)&hpb);
    memset(&pb, 0, sizeof(pb));
    pstr(name, summer);
    pb.ioParam.ioNamePtr = name;
    pb.ioParam.ioVRefNum = 0;
    pb.ioParam.ioPermssn = fsRdPerm;
    err2 = err ? err : PBOpenSync(&pb);
    refnum = pb.ioParam.ioRefNum;
    memset(buf, 0, sizeof(buf));
    if (err2 == noErr) {
        memset(&pb, 0, sizeof(pb));
        pb.ioParam.ioRefNum = refnum;
        pb.ioParam.ioBuffer = (Ptr)buf;
        pb.ioParam.ioReqCount = 100;
        err2 = PBReadSync(&pb);
        FSClose(refnum);
    }
    memset(&hpb, 0, sizeof(hpb));
    hpb.volumeParam.ioVRefNum = oldvol;
    PBSetVolSync((ParmBlkPtr)&hpb);
    line("arbre : SetVol WD err=%d, Open \"Ete\" par defaut err=%d lu=%ld", err, err2,
         (long)pb.ioParam.ioActCount);
    check(err == noErr && err2 == eofErr && pb.ioParam.ioActCount == 23 &&
              memcmp(buf, "\x83t\x8E \x88 Cupertino, 1987.\r", 23) == 0,
          "arbre volume par defaut sur un WD", err ? err : err2);

    /* Limites et erreurs de chemin, sans troncature. */
    err = cat_by_name(vref, 20, kMambaLongName, &cpb);
    {
        char too_long[40];

        strcpy(too_long, kMambaLongName);
        strcat(too_long, "s");                              /* 32 octets */
        err2 = cat_by_name(vref, 20, too_long, &cpb);
    }
    check(err == noErr && err2 == bdNamErr, "arbre nom de 31 octets, 32 refuse", err ? err : err2);
    err = cat_by_name(vref, 0, "Mamba:Lisez-moi:x", &cpb);
    err2 = cat_by_name(vref, 0, "Mamba:Dossier:Absent", &cpb);
    i = cat_by_name(vref, 0, "Mamba:Absent:x", &cpb);
    line("arbre : erreurs fichier-dossier=%d absent=%d dossier-absent=%ld", err, err2, i);
    check(err == dirNFErr && err2 == fnfErr && i == dirNFErr, "arbre erreurs de chemin", err);

    /* Gros fichier : lecture au-delà de 4 Mo et fin de fichier. */
    memset(&hpb, 0, sizeof(hpb));
    pstr(name, "Gros fichier");
    hpb.ioParam.ioNamePtr = name;
    hpb.ioParam.ioVRefNum = vref;
    hpb.ioParam.ioPermssn = fsRdPerm;
    hpb.fileParam.ioDirID = 22;
    err = PBHOpenSync(&hpb);
    refnum = hpb.ioParam.ioRefNum;
    ok = err == noErr;
    if (ok) {
        memset(&pb, 0, sizeof(pb));
        pb.ioParam.ioRefNum = refnum;
        pb.ioParam.ioBuffer = (Ptr)buf;
        pb.ioParam.ioReqCount = 256;
        pb.ioParam.ioPosMode = fsFromStart;
        pb.ioParam.ioPosOffset = 6000000L;
        err = PBReadSync(&pb);
        for (j = 0; j < 256 && buf[j] == mamba_big_byte(6000000L + j); j++)
            ;
        ok = err == noErr && j == 256;
        memset(&pb, 0, sizeof(pb));
        pb.ioParam.ioRefNum = refnum;
        pb.ioParam.ioBuffer = (Ptr)buf;
        pb.ioParam.ioReqCount = 300;
        pb.ioParam.ioPosMode = fsFromLEOF;
        pb.ioParam.ioPosOffset = -100;
        err2 = PBReadSync(&pb);
        for (j = 0; j < 100 && buf[j] == mamba_big_byte(kMambaBigSize - 100 + j); j++)
            ;
        ok = ok && err2 == eofErr && pb.ioParam.ioActCount == 100 && j == 100;
        FSClose(refnum);
    }
    line("arbre : gros fichier err=%d fin=%d lu=%ld", err, err2, (long)pb.ioParam.ioActCount);
    check(ok, "arbre gros fichier au-dela de 4 Mo", err);

    /* CloseWD libère le WDCB : le WD refnum n'est plus valable. */
    memset(&wpb, 0, sizeof(wpb));
    wpb.ioVRefNum = wd;
    err = PBCloseWDSync(&wpb);
    memset(&wpb, 0, sizeof(wpb));
    wpb.ioVRefNum = wd;
    err2 = PBGetWDInfoSync(&wpb);
    line("arbre : CloseWD err=%d puis GetWDInfo err=%d", err, err2);
    check(err == noErr && err2 != noErr, "arbre CloseWD libere le WDCB", err);
}

static void external_probes(void)
{
    VCB *vcb = external_vcb();
    const MambaTraceLog *log;
    HParamBlockRec hpb;
    ParamBlockRec pb;
    CInfoPBRec cpb;
    unsigned char name[64], buf[300];
    unsigned long crc = 0, expect = 0;
    long total = 0, i;
    short vref, refnum = 0;
    OSErr err;

    if (vcb == NULL) {
        line("externe : aucun volume a vcbFSID non nul");
        return;
    }
    vref = vcb->vcbVRefNum;
    log = vcb->vcbFndrInfo[0] == kMambaTraceMagic ? (const MambaTraceLog *)vcb->vcbFndrInfo[1]
                                                   : NULL;
    p2c((char *)name, vcb->vcbVN, sizeof(name));
    line("externe vref=%d fsid=%04X drive=%d nom=%s", vref, (unsigned)vcb->vcbFSID,
         vcb->vcbDrvNum, name);

    memset(&cpb, 0, sizeof(cpb));
    cpb.dirInfo.ioNamePtr = name;
    cpb.dirInfo.ioVRefNum = vref;
    cpb.dirInfo.ioFDirIndex = -1;
    cpb.dirInfo.ioDrDirID = 2;
    err = PBGetCatInfoSync(&cpb);
    check(err == noErr && (cpb.dirInfo.ioFlAttrib & 0x10) && cpb.dirInfo.ioDrNmFls == 3 &&
              cpb.dirInfo.ioDrParID == 1,
          "racine GetCatInfo index=-1", err);

    memset(&cpb, 0, sizeof(cpb));
    name[0] = 0;
    cpb.hFileInfo.ioNamePtr = name;
    cpb.hFileInfo.ioVRefNum = vref;
    cpb.hFileInfo.ioFDirIndex = 1;
    cpb.hFileInfo.ioDirID = 2;
    err = PBGetCatInfoSync(&cpb);
    check(err == noErr && name[0] == 7 && memcmp(name + 1, "Desktop", 7) == 0 &&
              (cpb.hFileInfo.ioFlFndrInfo.fdFlags & 0x4000) &&
              cpb.hFileInfo.ioFlRLgLen == 322,
          "Desktop invisible GetCatInfo index=1", err);

    memset(&cpb, 0, sizeof(cpb));
    name[0] = 0;
    cpb.hFileInfo.ioNamePtr = name;
    cpb.hFileInfo.ioVRefNum = vref;
    cpb.hFileInfo.ioFDirIndex = 3;
    cpb.hFileInfo.ioDirID = 2;
    err = PBGetCatInfoSync(&cpb);
    check(err == noErr && name[0] == strlen(kMambaWitnessName) &&
              memcmp(name + 1, kMambaWitnessName, name[0]) == 0 &&
              cpb.hFileInfo.ioFlLgLen == kMambaWitnessSize &&
              cpb.hFileInfo.ioFlFndrInfo.fdType == 'TEXT',
          "fichier GetCatInfo index=3", err);

    cpb.hFileInfo.ioFDirIndex = 4;
    cpb.hFileInfo.ioDirID = 2;
    err = PBGetCatInfoSync(&cpb);
    check(err == fnfErr, "fin du dossier GetCatInfo index=4", err);

    tree_probes(vref);

    /* Resource fork du fichier Desktop : fichier de ressources avec 'STR ' 0. */
    memset(&hpb, 0, sizeof(hpb));
    hpb.ioParam.ioNamePtr = (StringPtr)"\pDesktop";
    hpb.ioParam.ioVRefNum = vref;
    hpb.ioParam.ioPermssn = fsRdPerm;
    err = PBHOpenRFSync(&hpb);
    if (err == noErr) {
        short rf = hpb.ioParam.ioRefNum;

        memset(&pb, 0, sizeof(pb));
        pb.ioParam.ioRefNum = rf;
        pb.ioParam.ioBuffer = (Ptr)buf;
        pb.ioParam.ioReqCount = 16;
        pb.ioParam.ioPosMode = fsFromStart;
        err = PBReadSync(&pb);
        check(err == noErr && buf[2] == 1 && buf[7] == 16 && buf[15] == 50,
              "Desktop resource fork valide", err);
        memset(&pb, 0, sizeof(pb));
        pb.ioParam.ioRefNum = rf;
        PBCloseSync(&pb);
    } else {
        check(0, "Desktop OpenRF", err);
    }

    memset(&hpb, 0, sizeof(hpb));
    hpb.ioParam.ioNamePtr = (StringPtr)"\pLisez-moi";
    hpb.ioParam.ioVRefNum = vref;
    hpb.ioParam.ioPermssn = fsRdWrPerm;
    err = PBHOpenSync(&hpb);
    check(err == wPrErr, "ouverture en ecriture refusee", err);

    memset(&hpb, 0, sizeof(hpb));
    hpb.ioParam.ioNamePtr = (StringPtr)"\pNouveau";
    hpb.ioParam.ioVRefNum = vref;
    err = PBHCreateSync(&hpb);
    check(err == wPrErr, "creation refusee", err);

    memset(&hpb, 0, sizeof(hpb));
    hpb.ioParam.ioNamePtr = (StringPtr)"\pLisez-moi";
    hpb.ioParam.ioVRefNum = vref;
    hpb.ioParam.ioPermssn = fsRdPerm;
    err = PBHOpenSync(&hpb);
    refnum = hpb.ioParam.ioRefNum;
    check(err == noErr && refnum > 0, "ouverture en lecture", err);
    if (err != noErr)
        goto trace;

    memset(&pb, 0, sizeof(pb));
    pb.ioParam.ioRefNum = refnum;
    err = PBGetEOFSync(&pb);
    check(err == noErr && (long)pb.ioParam.ioMisc == kMambaWitnessSize, "GetEOF", err);

    do {
        memset(&pb, 0, sizeof(pb));
        pb.ioParam.ioRefNum = refnum;
        pb.ioParam.ioBuffer = (Ptr)buf;
        pb.ioParam.ioReqCount = sizeof(buf);
        pb.ioParam.ioPosMode = fsAtMark;
        err = PBReadSync(&pb);
        crc = cksum_update(crc, buf, pb.ioParam.ioActCount);
        total += pb.ioParam.ioActCount;
    } while (err == noErr);
    for (i = 0; i < kMambaWitnessSize; i++) {
        unsigned char c = mamba_witness_byte(i);
        expect = cksum_update(expect, &c, 1);
    }
    line("lecture %ld octets cksum %lu attendu %lu", total,
         cksum_final(crc, (unsigned long)total), cksum_final(expect, kMambaWitnessSize));
    check(err == eofErr && total == kMambaWitnessSize &&
              cksum_final(crc, (unsigned long)total) == cksum_final(expect, kMambaWitnessSize),
          "lecture complete jusqu'a eofErr", err);

    memset(&pb, 0, sizeof(pb));
    pb.ioParam.ioRefNum = refnum;
    pb.ioParam.ioBuffer = (Ptr)buf;
    pb.ioParam.ioReqCount = 10;
    pb.ioParam.ioPosMode = fsFromStart;
    pb.ioParam.ioPosOffset = 1234;
    err = PBReadSync(&pb);
    for (i = 0; i < 10 && buf[i] == mamba_witness_byte(1234 + i); i++)
        ;
    check(err == noErr && pb.ioParam.ioActCount == 10 && i == 10 &&
              pb.ioParam.ioPosOffset == 1244,
          "lecture positionnee a 1234", err);

    /* Lecture asynchrone : CmdDone différé par MambaTrace. */
    {
        long start, waited;
        short pending;

        memset(&pb, 0, sizeof(pb));
        memset(buf, 0, sizeof(buf));
        pb.ioParam.ioRefNum = refnum;
        pb.ioParam.ioBuffer = (Ptr)buf;
        pb.ioParam.ioReqCount = 100;
        pb.ioParam.ioPosMode = fsFromStart;
        pb.ioParam.ioPosOffset = 0;
        pb.ioParam.ioCompletion = (ProcPtr)read_done;
        gCompletions = 0;
        start = TickCount();
        err = PBReadAsync(&pb);
        pending = pb.ioParam.ioResult;
        /* Pendant l'attente, MambaTrace a sorti le parameter block de la file
         * et libéré FSBusy : une requête sur le startup volume passe tout de
         * suite, de même qu'un appel synchrone et un second appel async sur
         * Mamba, servis sans attente (un seul appel différé à la fois). */
        {
            HParamBlockRec vpb;
            CInfoPBRec lpb;
            ParamBlockRec epb, apb;
            unsigned char lname[32];
            unsigned char abuf[16];
            OSErr local, lcat, eof_err, a_err;
            long local_ticks;
            short during, a_result;

            memset(&vpb, 0, sizeof(vpb));
            local = PBHGetVInfoSync(&vpb);
            memset(&lpb, 0, sizeof(lpb));
            pstr(lname, "System Folder");
            lpb.dirInfo.ioNamePtr = lname;
            lpb.dirInfo.ioVRefNum = vpb.volumeParam.ioVRefNum;
            lpb.dirInfo.ioDrDirID = 2;
            lcat = PBGetCatInfoSync(&lpb);
            local_ticks = TickCount() - start;
            during = pb.ioParam.ioResult;
            memset(&epb, 0, sizeof(epb));
            epb.ioParam.ioRefNum = refnum;
            eof_err = PBGetEOFSync(&epb);
            memset(&apb, 0, sizeof(apb));
            apb.ioParam.ioRefNum = refnum;
            apb.ioParam.ioBuffer = (Ptr)abuf;
            apb.ioParam.ioReqCount = sizeof(abuf);
            apb.ioParam.ioPosMode = fsFromStart;
            apb.ioParam.ioPosOffset = 0;
            a_err = PBReadAsync(&apb);
            a_result = apb.ioParam.ioResult;
            line("asynchrone : pendant l'attente, local err=%d/%d en %ld ticks, Mamba=%d, "
                 "GetEOF=%d, second async err=%d ioResult=%d",
                 local, lcat, local_ticks, during, eof_err, a_err, a_result);
            check(local == noErr && lcat == noErr && local_ticks < 25 && during == 1,
                  "requete locale servie pendant l'attente", local ? local : lcat);
            check(eof_err == noErr && a_err == noErr && a_result == noErr &&
                      pb.ioParam.ioResult == 1 && abuf[0] == mamba_witness_byte(0),
                  "appels Mamba servis pendant l'attente", eof_err ? eof_err : a_err);
        }
        /* Attente occupée par des appels locaux continus : le réveil de
         * MambaTrace tombe souvent pendant l'un d'eux (FSBusy pris) et doit
         * alors être reporté, puis remettre le parameter block en file. */
        {
            HParamBlockRec vpb;
            long calls = 0;
            OSErr lerr = noErr;

            while (pb.ioParam.ioResult > 0 && TickCount() - start < 600) {
                memset(&vpb, 0, sizeof(vpb));
                lerr = lerr ? lerr : PBHGetVInfoSync(&vpb);
                calls++;
            }
            line("asynchrone : %ld appels locaux pendant l'attente, err=%d", calls, lerr);
            check(lerr == noErr && calls > 0, "appels locaux continus pendant l'attente", lerr);
        }
        waited = TickCount() - start;
        for (i = 0; i < 100 && buf[i] == mamba_witness_byte(i); i++)
            ;
        line("asynchrone : appel err=%d ioResult initial=%d final=%d attente=%ld ticks "
             "routine=%d (%d) octets=%ld",
             err, pending, pb.ioParam.ioResult, waited, gCompletions, gCompletionResult,
             (long)pb.ioParam.ioActCount);
        check(err == noErr && pending == 1 && pb.ioParam.ioResult == noErr && waited >= 25 &&
                  waited <= 40 && gCompletions == 1 && gCompletionResult == noErr &&
                  pb.ioParam.ioActCount == 100 && i == 100,
              "lecture asynchrone a fin differee", pb.ioParam.ioResult);

        /* Seconde lecture, attente au repos : au réveil, le File Manager est
         * libre et MambaTrace remet le parameter block en tête lui-même. */
        memset(&pb, 0, sizeof(pb));
        memset(buf, 0, sizeof(buf));
        pb.ioParam.ioRefNum = refnum;
        pb.ioParam.ioBuffer = (Ptr)buf;
        pb.ioParam.ioReqCount = 50;
        pb.ioParam.ioPosMode = fsFromStart;
        pb.ioParam.ioPosOffset = 1000;
        pb.ioParam.ioCompletion = (ProcPtr)read_done;
        gCompletions = 0;
        start = TickCount();
        err = PBReadAsync(&pb);
        while (pb.ioParam.ioResult > 0 && TickCount() - start < 600)
            ;
        waited = TickCount() - start;
        for (i = 0; i < 50 && buf[i] == mamba_witness_byte(1000 + i); i++)
            ;
        line("asynchrone au repos : err=%d final=%d attente=%ld routine=%d, compteurs "
             "differes=%d hors_file=%d en_fsqueue=%d",
             err, pb.ioParam.ioResult, waited, gCompletions, log ? log->deferred : -1,
             log ? log->released : -1, log ? log->queued : -1);
        check(err == noErr && pb.ioParam.ioResult == noErr && waited >= 25 && waited <= 40 && gCompletions == 1 &&
                  i == 50 && log != NULL && log->deferred == 2 && log->released == 2 &&
                  log->queued == 1,
              "fin differee, PB remis en tete ou en FSQueue", pb.ioParam.ioResult);
    }

    memset(&pb, 0, sizeof(pb));
    pb.ioParam.ioRefNum = refnum;
    pb.ioParam.ioBuffer = (Ptr)buf;
    pb.ioParam.ioReqCount = 1;
    err = PBWriteSync(&pb);
    check(err == wPrErr, "ecriture refusee", err);

    memset(&hpb, 0, sizeof(hpb));
    hpb.ioParam.ioVRefNum = vref;
    err = PBUnmountVol((ParmBlkPtr)&hpb);
    check(err == fBsyErr, "demontage refuse fichier ouvert", err);

    memset(&pb, 0, sizeof(pb));
    pb.ioParam.ioRefNum = refnum;
    err = PBCloseSync(&pb);
    check(err == noErr, "fermeture", err);

    {
        short unhooked;

        err = mamba_uninstall(&unhooked);
        check(err == fBsyErr && mamba_drive_present(), "uninstall refuse volume monte", err);
    }

    memset(&hpb, 0, sizeof(hpb));
    hpb.ioParam.ioVRefNum = vref;
    err = PBUnmountVol((ParmBlkPtr)&hpb);
    check(err == noErr && external_vcb() == NULL, "demontage", err);

    /* Coexistence : requête étrangère transmise à l'ancien hook. */
    if (log != NULL) {
        short before = log->count;

        err = foreign_mount();
        line("etranger : MountVol err=%d, reponse journalisee=%d", err,
             log->count > before ? log->entries[log->count - 1].answer : 0);
        check(err == extFSErr && log->count == before + 1 &&
                  log->entries[log->count - 1].answer == 1,
              "requete etrangere transmise", err);
    }

    /* Uninstall sous un hook chaîné au-dessus : pas d'unhook, MambaTrace reste transparent. */
    {
        long mamba_entry = LM_LONG(kToExtFS), after;
        short unhooked, before = log != NULL ? log->count : 0;
        ParamBlockRec mpb;
        OSErr mount_err, fe;

        test_hook_old = mamba_entry;
        LM_LONG(kToExtFS) = (long)test_hook;
        err = mamba_uninstall(&unhooked);
        memset(&mpb, 0, sizeof(mpb));
        mpb.volumeParam.ioVRefNum = 9;
        mount_err = PBMountVol(&mpb);
        fe = foreign_mount();
        after = LM_LONG(kToExtFS);
        line("uninstall sous hook : err=%d unhook=%d ToExtFS=%08lX drive=%d "
             "MountVol(9)=%d etranger=%d",
             err, unhooked, after, mamba_drive_present(), mount_err, fe);
        check(err == noErr && unhooked == 0 && after == (long)test_hook &&
                  !mamba_drive_present() && mount_err == nsDrvErr && fe == extFSErr &&
                  (log == NULL || log->count == before + 1),
              "uninstall sous un hook chaine, transmission", err);

        /* Le hook de test s'enlève, puis MambaTrace se unhook. */
        LM_LONG(kToExtFS) = mamba_entry;
        err = mamba_uninstall(&unhooked);
        after = LM_LONG(kToExtFS);
        before = log != NULL ? log->count : 0;
        fe = foreign_mount();
        line("uninstall en tete : err=%d unhook=%d ToExtFS=%08lX etranger=%d", err, unhooked,
             after, fe);
        check(err == noErr && unhooked == 1 && log != NULL && after == log->old_hook &&
                  fe == extFSErr && log->count == before,
              "uninstall en tete de chaine", err);
    }

trace:
    line("bilan M1 %d controles, %d echecs", gChecks, gFailures);
    if (log != NULL)
        dump_trace(log);
    else
        line("trace : journal introuvable");
}

/*
 * Sondes en lecture seule : appels File Manager dont on veut savoir s'ils
 * passent par ToExtFS. Chaque sonde est annoncée avant l'appel pour être
 * rapprochée de la trace des breakpoints.
 */
static void probes(void)
{
    HParamBlockRec hpb;
    ParamBlockRec pb;
    unsigned char parms[32];
    OSErr err;

    memset(&hpb, 0, sizeof(hpb));
    memset(parms, 0, sizeof(parms));
    hpb.ioParam.ioVRefNum = -1;
    hpb.ioParam.ioBuffer = (Ptr)parms;
    hpb.ioParam.ioReqCount = sizeof(parms);
    line("sonde GetVolParms volume=-1");
    err = PBHGetVolParmsSync(&hpb);
    line("  err=%d version=%u attributs=%02X%02X%02X%02X", err,
         (unsigned)(parms[0] << 8 | parms[1]), parms[2], parms[3], parms[4], parms[5]);

    memset(&hpb, 0, sizeof(hpb));
    hpb.volumeParam.ioVRefNum = 12345;
    line("sonde HGetVInfo volume=12345");
    line("  err=%d", PBHGetVInfoSync(&hpb));

    memset(&hpb, 0, sizeof(hpb));
    hpb.ioParam.ioNamePtr = (StringPtr)"\pMambaAbsent";
    hpb.ioParam.ioVRefNum = -1;
    hpb.ioParam.ioPermssn = fsRdPerm;
    line("sonde HOpen fichier absent");
    err = PBHOpenSync(&hpb);
    line("  err=%d", err);
    if (err == noErr)
        FSClose(hpb.ioParam.ioRefNum);

    memset(&pb, 0, sizeof(pb));
    pb.volumeParam.ioVRefNum = 1; /* internal floppy drive, vide */
    line("sonde MountVol drive=1");
    line("  err=%d", PBMountVol(&pb));

    /* Drive inscrit par MambaTrace : dQFSID = 'MM' (sans driver). */
    {
        DrvQEl *drv = (DrvQEl *)((QHdr *)kDrvQHdr)->qHead;

        for (; drv != NULL && drv->dQFSID != kMambaFSID; drv = (DrvQEl *)drv->qLink)
            ;
        if (drv == NULL) {
            line("sonde MountVol Mamba : aucun drive a dQFSID 'MM'");
            return;
        }
        memset(&pb, 0, sizeof(pb));
        pb.volumeParam.ioVRefNum = drv->dQDrive;
        line("sonde MountVol drive=%d (Mamba)", drv->dQDrive);
        err = PBMountVol(&pb);
        line("  err=%d%s", err, err == volOnLinErr ? " (deja monte au demarrage)" : "");
        if (err == noErr || err == volOnLinErr)
            external_probes();
    }
}

int main(void)
{
    if (OpenDriver("\p.AOut", &gOut) != noErr)
        gOut = 0;

    line("MAMBA-DEBUT MambaTest 0.1");
    report_environment();
    report_volumes();
    report_drives();
    report_drivers();
    probes();
    line("MAMBA-FIN");

    ShutDwnPower();
    return 0;
}
