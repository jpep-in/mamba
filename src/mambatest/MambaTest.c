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
#include <Resources.h>

#include "MambaTrace.h"
#include "MambaNet.h"
#include "MambaBlock.h"
#include "mamba_socket.h"

#include <fcntl.h>
#include <smb2/smb2.h>
#include <smb2/libsmb2.h>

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

/* System heap : taille, place libre totale et plus grand bloc libre (les
 * blocs non relogeables d'un INIT ou d'un driver ne peuvent s'y loger que
 * d'un seul tenant). */
static void report_sysheap(const char *when)
{
    THz appl = GetZone(), sys = (THz)LM_LONG(kSysZone);
    long size = (long)((char *)sys->bkLim - (char *)sys), free_bytes, max_block;

    SetZone(sys);
    free_bytes = (long)FreeMem();
    max_block = (long)MaxBlock();
    SetZone(appl);
    line("system heap %s : taille %ld, libre %ld, plus grand bloc %ld", when, size, free_bytes,
         max_block);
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
    report_sysheap("au demarrage");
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

    line("table des unites : %d entrees", count);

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

static OSErr open_sys(ConstStr255Param name, short *ref);

static void dump_trace(const MambaTraceLog *log)
{
    int i;

    line("trace ancien_hook=%08lX entrees=%d perdues=%d differes=%d hors_file=%d en_fsqueue=%d",
         (long)log->old_hook, log->count, log->lost, log->deferred, log->released, log->queued);
    for (i = 0; i < log->count && i < log->capacity; i++) {
        /* Journal circulaire : la plus ancienne entrée gardée d'abord. */
        const MambaTraceEntry *e =
            &log->entries[(uint16_t)(log->lost + i) % log->capacity];

        line("trace %u trap=%04X d0=%ld ret=%08lX pb=%08lX qtype=%d iores=%d vref=%d ref=%d "
             "reponse=%d nom=%s",
             e->seq, (unsigned)(uint16_t)e->trap, (long)e->d0, (long)e->ret, (long)e->pb,
             e->qtype, e->ioresult, e->vref, e->refnum, e->answer, e->name);
    }
}

static int gChecks, gFailures;

/* Appels journalisés, conservés ou écrasés (journal circulaire). */
static short logged(const MambaTraceLog *log) { return (short)(log->count + log->lost); }

/* Réponse du dernier appel journalisé, toujours conservé. */
static short last_answer(const MambaTraceLog *log)
{
    return log->entries[(uint16_t)(logged(log) - 1) % log->capacity].answer;
}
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

/* Journal de MambaTrace, par Status kMambaCsTraceLog du driver .Mamba. */
static const MambaTraceLog *trace_log(void)
{
    CntrlParam cp;
    short ref;
    const MambaTraceLog *log;

    if (OpenDriver("\p.Mamba", &ref) != noErr)
        return NULL;
    memset(&cp, 0, sizeof(cp));
    cp.ioCRefNum = ref;
    cp.csCode = kMambaCsTraceLog;
    if (PBStatusSync((ParmBlkPtr)&cp) != noErr)
        return NULL;
    memcpy(&log, cp.csParam, sizeof(log));
    return log != NULL && log->magic == kMambaTraceMagic ? log : NULL;
}

/* Statistiques du client SMB résident (Status kMambaCsSmbStats). */
static const MambaSmbStats *smb_stats(void)
{
    CntrlParam cp;
    short ref;
    const MambaSmbStats *st;

    if (OpenDriver("\p.Mamba", &ref) != noErr)
        return NULL;
    memset(&cp, 0, sizeof(cp));
    cp.ioCRefNum = ref;
    cp.csCode = kMambaCsSmbStats;
    if (PBStatusSync((ParmBlkPtr)&cp) != noErr)
        return NULL;
    memcpy(&st, cp.csParam, sizeof(st));
    return st;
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

/* Création d'un fichier ou d'un dossier par chemin ; *dir reçoit le dirID. */
static OSErr make(short vref, const char *path, int folder, long *dir)
{
    static unsigned char name[256];
    HParamBlockRec hpb;
    OSErr err;

    pstr(name, path);
    memset(&hpb, 0, sizeof(hpb));
    hpb.fileParam.ioNamePtr = name;
    hpb.fileParam.ioVRefNum = vref;
    err = folder ? PBDirCreateSync(&hpb) : PBHCreateSync(&hpb);
    if (dir != NULL)
        *dir = hpb.fileParam.ioDirID;
    return err;
}

static OSErr open_path(short vref, const char *path, int rsrc, char perm, short *refnum)
{
    static unsigned char name[256];
    HParamBlockRec hpb;
    OSErr err;

    pstr(name, path);
    memset(&hpb, 0, sizeof(hpb));
    hpb.ioParam.ioNamePtr = name;
    hpb.ioParam.ioVRefNum = vref;
    hpb.ioParam.ioPermssn = perm;
    err = rsrc ? PBHOpenRFSync(&hpb) : PBHOpenSync(&hpb);
    *refnum = hpb.ioParam.ioRefNum;
    return err;
}

static OSErr rw(short refnum, int write, short mode, long offset, void *buf, long count,
                long *actual)
{
    ParamBlockRec pb;
    OSErr err;

    memset(&pb, 0, sizeof(pb));
    pb.ioParam.ioRefNum = refnum;
    pb.ioParam.ioBuffer = (Ptr)buf;
    pb.ioParam.ioReqCount = count;
    pb.ioParam.ioPosMode = mode;
    pb.ioParam.ioPosOffset = offset;
    err = write ? PBWriteSync(&pb) : PBReadSync(&pb);
    if (actual != NULL)
        *actual = pb.ioParam.ioActCount;
    return err;
}

static OSErr eof_of(short refnum, long *eof)
{
    ParamBlockRec pb;
    OSErr err;

    memset(&pb, 0, sizeof(pb));
    pb.ioParam.ioRefNum = refnum;
    err = PBGetEOFSync(&pb);
    *eof = (long)pb.ioParam.ioMisc;
    return err;
}

static OSErr set_eof_to(short refnum, long eof)
{
    ParamBlockRec pb;

    memset(&pb, 0, sizeof(pb));
    pb.ioParam.ioRefNum = refnum;
    pb.ioParam.ioMisc = (Ptr)eof;
    return PBSetEOFSync(&pb);
}

static OSErr close_ref(short refnum)
{
    ParamBlockRec pb;

    memset(&pb, 0, sizeof(pb));
    pb.ioParam.ioRefNum = refnum;
    return PBCloseSync(&pb);
}

static OSErr file_info(short vref, const char *path, HParamBlockRec *hpb)
{
    static unsigned char name[256];

    pstr(name, path);
    memset(hpb, 0, sizeof(*hpb));
    hpb->fileParam.ioNamePtr = name;
    hpb->fileParam.ioVRefNum = vref;
    return PBHGetFInfoSync(hpb);
}

static OSErr path_op(short vref, const char *path, int op)
{
    static unsigned char name[256];
    HParamBlockRec hpb;

    pstr(name, path);
    memset(&hpb, 0, sizeof(hpb));
    hpb.fileParam.ioNamePtr = name;
    hpb.fileParam.ioVRefNum = vref;
    switch (op) {
    case 0: return PBHDeleteSync(&hpb);
    case 1: return PBHSetFLockSync(&hpb);
    default: return PBHRstFLockSync(&hpb);
    }
}

static OSErr rename_path(short vref, const char *path, const char *to)
{
    static unsigned char name[256], newname[256];
    HParamBlockRec hpb;

    pstr(name, path);
    pstr(newname, to);
    memset(&hpb, 0, sizeof(hpb));
    hpb.ioParam.ioNamePtr = name;
    hpb.ioParam.ioVRefNum = vref;
    hpb.ioParam.ioMisc = (Ptr)newname;
    return PBHRenameSync(&hpb);
}

static OSErr move_path(short vref, const char *path, long dest)
{
    static unsigned char name[256];
    CMovePBRec mpb;

    pstr(name, path);
    memset(&mpb, 0, sizeof(mpb));
    mpb.ioNamePtr = name;
    mpb.ioVRefNum = vref;
    mpb.ioNewDirID = dest;
    return PBCatMoveSync((CMovePBPtr)&mpb);
}

static long free_bytes(short vref)
{
    HParamBlockRec hpb;

    memset(&hpb, 0, sizeof(hpb));
    hpb.volumeParam.ioVRefNum = vref;
    if (PBHGetVInfoSync(&hpb) != noErr)
        return -1;
    return (long)hpb.volumeParam.ioVFrBlk * hpb.volumeParam.ioVAlBlkSiz;
}

static unsigned char pattern(long i) { return (unsigned char)(i * 7 + 3); }

/* Écriture dans les allocation blocks en RAM de MambaTrace : création, écriture, EOF,
 * permissions, renommage, déplacement, suppression, disque plein. */
static void write_probes(short vref)
{
    static unsigned char big[3000];
    unsigned char buf[300];
    HParamBlockRec hpb;
    CInfoPBRec cpb;
    long free0, essais, actual = 0, eof, i, j;
    short ref, ref2;
    OSErr err, err2, err3;
    int ok;

    free0 = free_bytes(vref);
    line("ecriture : %ld octets libres", free0);
    check(free0 > 60000L, "ecriture espace libre annonce", 0);

    err = make(vref, "Mamba:Brouillon", 0, NULL);
    err2 = make(vref, "Mamba:brouillon", 0, NULL);
    err3 = make(vref, "Mamba:" kMambaLongName "s", 0, NULL); /* 32 octets */
    line("ecriture : Create err=%d doublon=%d 32 octets=%d", err, err2, err3);
    check(err == noErr && err2 == dupFNErr && err3 == bdNamErr, "ecriture Create, doublon, nom trop long",
          err);

    err = make(vref, "Mamba:Essais", 1, &essais);
    err2 = make(vref, "Mamba:Essais:Note", 0, NULL);
    file_info(vref, "Mamba:Essais:Note", &hpb);
    hpb.fileParam.ioFlFndrInfo.fdType = 'TEXT';
    hpb.fileParam.ioFlFndrInfo.fdCreator = 'ttxt';
    hpb.fileParam.ioDirID = 0;
    err3 = PBHSetFInfoSync(&hpb);
    file_info(vref, "Mamba:Essais:Note", &hpb);
    line("ecriture : DirCreate err=%d dirID=%ld, Create err=%d, SetFInfo err=%d", err, essais, err2,
         err3);
    check(err == noErr && essais >= 100 && err2 == noErr && err3 == noErr &&
              hpb.fileParam.ioFlFndrInfo.fdType == 'TEXT' && hpb.fileParam.ioFlLgLen == 0,
          "ecriture DirCreate, Create, SetFileInfo", err ? err : err2 ? err2 : err3);

    /* Écriture de 3 000 octets sur plusieurs blocs, relecture, permissions. */
    for (i = 0; i < (long)sizeof(big); i++)
        big[i] = pattern(i);
    err = open_path(vref, "Mamba:Essais:Note", 0, fsRdWrPerm, &ref);
    err2 = err ? err : rw(ref, 1, fsFromStart, 0, big, sizeof(big), &actual);
    {
        short other;

        err3 = open_path(vref, "Mamba:Essais:Note", 0, fsRdWrPerm, &other);
        ok = err3 == opWrErr && other == ref;
        err3 = open_path(vref, "Mamba:Essais:Note", 0, fsRdPerm, &ref2);
        ok = ok && err3 == noErr && ref2 != ref;
    }
    memset(buf, 0, sizeof(buf));
    rw(ref2, 0, fsFromStart, 1000, buf, 100, NULL);
    for (j = 0; j < 100 && buf[j] == pattern(1000 + j); j++)
        ;
    eof_of(ref2, &eof);
    line("ecriture : Write err=%d %ld octets, second ecrivain refuse=%d, lecteur eof=%ld relu=%ld", err2,
         actual, ok, eof, j);
    check(err == noErr && err2 == noErr && actual == 3000 && ok && eof == 3000 && j == 100,
          "ecriture Write, opWrErr, relecture par un second acces", err ? err : err2);
    err = rw(ref2, 1, fsFromStart, 0, buf, 1, NULL);
    check(err == wrPermErr, "ecriture refusee sur l'acces en lecture", err);
    close_ref(ref2);

    /* SetEOF : raccourcir, rallonger (zéros), Allocate. */
    err = set_eof_to(ref, 1200);
    eof_of(ref, &eof);
    err2 = rw(ref, 0, fsFromStart, 1100, buf, 200, &actual);
    ok = err == noErr && eof == 1200 && err2 == eofErr && actual == 100;
    err = set_eof_to(ref, 5000);
    memset(buf, 0xFF, sizeof(buf));
    rw(ref, 0, fsFromStart, 1190, buf, 20, NULL);
    for (j = 0; j < 10 && buf[j] == pattern(1190 + j); j++)
        ;
    for (i = 10; i < 20 && buf[i] == 0; i++)
        ;
    ok = ok && err == noErr && j == 10 && i == 20;
    {
        ParamBlockRec pb;

        memset(&pb, 0, sizeof(pb));
        pb.ioParam.ioRefNum = ref;
        pb.ioParam.ioReqCount = 2048;
        err = PBAllocateSync(&pb);
        actual = pb.ioParam.ioActCount;
    }
    eof_of(ref, &eof);
    line("ecriture : SetEOF 1200 puis 5000, zeros=%d, Allocate err=%d %ld octets, eof=%ld", i == 20,
         err, actual, eof);
    check(ok && err == noErr && actual >= 2048 && eof == 5000, "ecriture SetEOF et Allocate", err);

    /* Après Allocate, une écriture en début de fork ne doit pas libérer les
     * blocs suivants (défaut constaté avec la carte du Desktop du Finder). */
    rw(ref, 1, fsFromStart, 4096, big + 4096 - 4096, 100, NULL);
    rw(ref, 1, fsFromStart, 0, big, 16, NULL);
    memset(buf, 0, sizeof(buf));
    err = rw(ref, 0, fsFromStart, 4096, buf, 100, NULL);
    for (j = 0; j < 100 && buf[j] == pattern(j); j++)
        ;
    check(err == noErr && j == 100, "ecriture en tete apres Allocate, donnees suivantes intactes", err);
    close_ref(ref);

    /* Resource fork, puis tailles des deux forks. */
    err = open_path(vref, "Mamba:Essais:Note", 1, fsRdWrPerm, &ref);
    err2 = err ? err : rw(ref, 1, fsFromStart, 0, big, 600, &actual);
    close_ref(ref);
    file_info(vref, "Mamba:Essais:Note", &hpb);
    check(err == noErr && err2 == noErr && hpb.fileParam.ioFlLgLen == 5000 &&
              hpb.fileParam.ioFlRLgLen == 600,
          "ecriture resource fork", err ? err : err2);

    /* Renommage (nom accentué), déplacement, refus sur les nœuds fixes. */
    err = rename_path(vref, "Mamba:Essais:Note", "Notes \x8Et\x8E");
    err2 = file_info(vref, "Mamba:Essais:Note", &hpb);
    err3 = file_info(vref, "Mamba:Essais:notes \x8Et\x8E", &hpb);
    check(err == noErr && err2 == fnfErr && err3 == noErr && hpb.fileParam.ioFlLgLen == 5000,
          "ecriture Rename (nom accentue)", err ? err : err3);
    err = move_path(vref, "Mamba:Essais:Notes \x8Et\x8E", 20);
    err2 = cat_by_name(vref, 0, "Mamba:Dossier:Notes \x8Et\x8E", &cpb);
    err3 = move_path(vref, "Mamba:Essais", essais);
    i = move_path(vref, "Mamba:Dossier", essais);
    j = rename_path(vref, "Mamba:Lisez-moi", "Autre");
    line("ecriture : CatMove err=%d parent=%ld, dans lui-meme=%d, fixe=%ld, Rename fixe=%ld", err,
         cpb.hFileInfo.ioFlParID, err3, i, j);
    check(err == noErr && err2 == noErr && cpb.hFileInfo.ioFlParID == 20 && err3 == badMovErr &&
              i == fLckdErr && j == fLckdErr,
          "ecriture CatMove et refus sur les noeuds fixes", err);

    /* Verrouillage d'un fichier créé, puis suppressions. */
    err = path_op(vref, "Mamba:Brouillon", 1);
    err2 = open_path(vref, "Mamba:Brouillon", 0, fsRdWrPerm, &ref);
    err3 = path_op(vref, "Mamba:Brouillon", 0);
    i = path_op(vref, "Mamba:Brouillon", 2);
    check(err == noErr && err2 == permErr && err3 == fLckdErr && i == noErr,
          "ecriture SetFilLock, RstFilLock", err ? err : err2);
    make(vref, "Mamba:Essais:Reste", 0, NULL);
    err = path_op(vref, "Mamba:Essais", 0);
    open_path(vref, "Mamba:Essais:Reste", 0, fsRdWrPerm, &ref);
    err2 = path_op(vref, "Mamba:Essais:Reste", 0);
    close_ref(ref);
    err3 = path_op(vref, "Mamba:Lisez-moi", 0);
    line("ecriture : Delete dossier non vide=%d, fichier ouvert=%d, fixe=%d", err, err2, err3);
    check(err == fBsyErr && err2 == fBsyErr && err3 == fLckdErr, "ecriture refus de Delete", err);

    /* Disque plein : écrire jusqu'au refus, sans troncature silencieuse. */
    make(vref, "Mamba:Plein", 0, NULL);
    open_path(vref, "Mamba:Plein", 0, fsRdWrPerm, &ref);
    {
        long total = 0, before = free_bytes(vref);

        do {
            err = rw(ref, 1, fsAtMark, 0, big, sizeof(big), &actual);
            total += actual;
        } while (err == noErr && total < 200000L);
        eof_of(ref, &eof);
        line("ecriture : disque plein err=%d ecrits=%ld libres avant=%ld apres=%ld eof=%ld", err, total,
             before, free_bytes(vref), eof);
        check(err == dskFulErr && total == before && free_bytes(vref) == 0 && eof == total,
              "ecriture disque plein (dskFulErr)", err);
    }
    close_ref(ref);

    /* Nettoyage : tout l'espace revient. */
    err = path_op(vref, "Mamba:Plein", 0);
    err2 = path_op(vref, "Mamba:Essais:Reste", 0);
    err3 = path_op(vref, "Mamba:Essais", 0);
    i = path_op(vref, "Mamba:Dossier:Notes \x8Et\x8E", 0);
    j = path_op(vref, "Mamba:Brouillon", 0);
    line("ecriture : nettoyage %d %d %d %ld %ld, libres=%ld", err, err2, err3, i, j, free_bytes(vref));
    check(err == noErr && err2 == noErr && err3 == noErr && i == noErr && j == noErr &&
              free_bytes(vref) == free0,
          "ecriture Delete et espace rendu", err);

    /* Renommage du volume, puis retour. */
    err = rename_path(vref, "Mamba:", "Serpent");
    memset(&hpb, 0, sizeof(hpb));
    {
        unsigned char vname[32];

        hpb.volumeParam.ioNamePtr = vname;
        hpb.volumeParam.ioVRefNum = vref;
        PBHGetVInfoSync(&hpb);
        ok = vname[0] == 7 && memcmp(vname + 1, "Serpent", 7) == 0;
    }
    err2 = rename_path(vref, "Serpent:", "Mamba");
    check(err == noErr && ok && err2 == noErr, "ecriture Rename du volume", err ? err : err2);

    /* Verrou logiciel par SetVolInfo (bit 15 de ioVAtrb). Comme sous HFS, le
     * File Manager refuse ensuite tout SetVolInfo (CVFlgs avant l'appel à
     * l'external file system) : le verrou tombe au prochain montage. */
    memset(&hpb, 0, sizeof(hpb));
    hpb.volumeParam.ioVRefNum = vref;
    PBHGetVInfoSync(&hpb);
    hpb.volumeParam.ioNamePtr = NULL;
    hpb.volumeParam.ioVAtrb |= 0x8000;
    err = PBSetVInfoSync(&hpb);
    err2 = make(vref, "Mamba:Verrou", 0, NULL);
    hpb.volumeParam.ioVAtrb &= 0x7FFF;
    err3 = PBSetVInfoSync(&hpb);
    line("ecriture : SetVolInfo verrou err=%d, Create=%d, deverrouillage=%d", err, err2, err3);
    check(err == noErr && err2 == vLckdErr && err3 == vLckdErr,
          "ecriture verrou logiciel par SetVolInfo (definitif jusqu'au montage)", err ? err : err2);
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
    log = trace_log();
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
    write_probes(vref);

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
    check(err == permErr, "ouverture en ecriture d'un fichier verrouille refusee", err);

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
        short pending, q_before = log != NULL ? log->queued : 0;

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
        /* File Manager occupé au réveil, de façon déterministe : deux
         * lectures asynchrones du fichier System restent toujours en file.
         * Quand l'une finit, l'autre attend déjà : le File Manager enchaîne
         * sans redevenir libre (FSBusy tenu), et le réveil de MambaTrace
         * doit remettre le parameter block en queue de FSQueue. Avec des
         * appels synchrones en boucle, le réveil tombait parfois dans le
         * creux entre deux appels (échec intermittent, octobre 2026). */
        {
            static ParamBlockRec lr[2];
            static char lbuf[2][16384];
            long calls = 0;
            short sref = 0;
            OSErr lerr = open_sys("\pSystem", &sref);
            int k;

            for (k = 0; k < 2; k++)
                lr[k].ioParam.ioResult = 0;
            while (lerr == noErr && pb.ioParam.ioResult > 0 && TickCount() - start < 600) {
                for (k = 0; k < 2; k++) {
                    if (lr[k].ioParam.ioResult > 0)
                        continue;                           /* encore en file */
                    if (lr[k].ioParam.ioResult < 0 && lr[k].ioParam.ioResult != eofErr) {
                        lerr = lr[k].ioParam.ioResult;
                        break;
                    }
                    memset(&lr[k], 0, sizeof(lr[k]));
                    lr[k].ioParam.ioRefNum = sref;
                    lr[k].ioParam.ioBuffer = lbuf[k];
                    lr[k].ioParam.ioReqCount = sizeof(lbuf[k]);
                    lr[k].ioParam.ioPosMode = fsFromStart;
                    lr[k].ioParam.ioPosOffset = (long)(calls % 16) * sizeof(lbuf[k]);
                    PBReadAsync(&lr[k]);
                    calls++;
                }
            }
            for (k = 0; k < 2; k++)                         /* fin des lectures en vol */
                while (lr[k].ioParam.ioResult > 0)
                    ;
            if (sref != 0)
                FSClose(sref);
            line("asynchrone : %ld lectures locales en file pendant l'attente, err=%d", calls, lerr);
            check(lerr == noErr && calls > 2, "lectures locales continues pendant l'attente", lerr);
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
        /* Sous charge réelle, la branche prise au réveil dépend de l'instant :
         * le driver SCSI de System 6 est synchrone et les lectures du cache
         * finissent pendant l'appel, le File Manager est donc libre entre
         * deux appels. Information seulement ; les deux branches sont
         * vérifiées ci-dessous de façon déterministe. */
        line("asynchrone : sous charge, reveil %s",
             log == NULL ? "?" : log->queued > q_before ? "File Manager occupe (FSQueue)"
                                                        : "File Manager libre (tete)");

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
        q_before = log != NULL ? log->queued : 0;
        {
            short d_before = log != NULL ? log->deferred : 0, r_before = log != NULL ? log->released : 0;

            err = PBReadAsync(&pb);
            while (pb.ioParam.ioResult > 0 && TickCount() - start < 600)
                ;
            waited = TickCount() - start;
            for (i = 0; i < 50 && buf[i] == mamba_witness_byte(1000 + i); i++)
                ;
            line("asynchrone au repos : err=%d final=%d attente=%ld routine=%d, differes +%d "
                 "hors_file +%d en_fsqueue +%d",
                 err, pb.ioParam.ioResult, waited, gCompletions,
                 log ? log->deferred - d_before : -1, log ? log->released - r_before : -1,
                 log ? log->queued - q_before : -1);
            check(err == noErr && pb.ioParam.ioResult == noErr && waited >= 25 && waited <= 40 &&
                      gCompletions == 1 && i == 50 && log != NULL &&
                      log->deferred == d_before + 1 && log->released == r_before + 1 &&
                      log->queued == q_before,
                  "fin differee, File Manager libre : PB remis en tete", pb.ioParam.ioResult);
        }

        /* Troisième lecture, File Manager occupé au réveil, de façon
         * déterministe : MambaTest pose lui-même FSBusy ($360) juste avant le
         * réveil (simulation). MambaTrace doit alors ajouter le parameter
         * block en queue de FSQueue avec ioCmdAddr = son stub. MambaTest
         * relâche ensuite FSBusy et fait un appel local : le File Manager
         * dépile la FSQueue dans l'ordre, et notre parameter block, le plus
         * ancien, passe le premier. */
        memset(&pb, 0, sizeof(pb));
        memset(buf, 0, sizeof(buf));
        pb.ioParam.ioRefNum = refnum;
        pb.ioParam.ioBuffer = (Ptr)buf;
        pb.ioParam.ioReqCount = 50;
        pb.ioParam.ioPosMode = fsFromStart;
        pb.ioParam.ioPosOffset = 1500;
        pb.ioParam.ioCompletion = (ProcPtr)read_done;
        gCompletions = 0;
        q_before = log != NULL ? log->queued : 0;
        start = TickCount();
        err = PBReadAsync(&pb);
        {
            HParamBlockRec vpb;
            short still, lerr;

            while (TickCount() - start < 20)
                ;
            LM_WORD(0x360) = 1;                             /* FSBusy, simulé */
            while (TickCount() - start < 45)                /* réveil à 30 ticks */
                ;
            still = pb.ioParam.ioResult;                    /* en file, pas fini */
            LM_WORD(0x360) = 0;
            memset(&vpb, 0, sizeof(vpb));
            lerr = PBHGetVInfoSync(&vpb);                   /* dépile la FSQueue */
            while (pb.ioParam.ioResult > 0 && TickCount() - start < 600)
                ;
            for (i = 0; i < 50 && buf[i] == mamba_witness_byte(1500 + i); i++)
                ;
            line("asynchrone FSBusy simule : err=%d en file au reveil=%d, appel local %d, final=%d "
                 "routine=%d, en_fsqueue +%d", err, still, lerr, pb.ioParam.ioResult, gCompletions,
                 log ? log->queued - q_before : -1);
            check(err == noErr && still == 1 && lerr == noErr && pb.ioParam.ioResult == noErr &&
                      gCompletions == 1 && i == 50 && log != NULL && log->queued == q_before + 1,
                  "fin differee, File Manager occupe : PB remis en queue de FSQueue",
                  pb.ioParam.ioResult);
        }
    }

    memset(&pb, 0, sizeof(pb));
    pb.ioParam.ioRefNum = refnum;
    pb.ioParam.ioBuffer = (Ptr)buf;
    pb.ioParam.ioReqCount = 1;
    err = PBWriteSync(&pb);
    check(err == wrPermErr, "ecriture sur un acces en lecture refusee", err);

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

    /* Eject, que le Finder appelle avant UnmountVol quand on glisse le
     * volume à la corbeille : réussi, le volume reste monté. */
    memset(&hpb, 0, sizeof(hpb));
    hpb.ioParam.ioVRefNum = vref;
    err = PBEject((ParmBlkPtr)&hpb);
    check(err == noErr && external_vcb() != NULL, "eject accepte, volume encore monte", err);

    memset(&hpb, 0, sizeof(hpb));
    hpb.ioParam.ioVRefNum = vref;
    err = PBUnmountVol((ParmBlkPtr)&hpb);
    check(err == noErr && external_vcb() == NULL, "demontage", err);

    /* Coexistence : requête étrangère transmise à l'ancien hook. */
    if (log != NULL) {
        short before = log->count + log->lost;

        err = foreign_mount();
        line("etranger : MountVol err=%d, reponse journalisee=%d", err,
             logged(log) > before ? last_answer(log) : 0);
        check(err == extFSErr && logged(log) == before + 1 && last_answer(log) == 1,
              "requete etrangere transmise", err);
    }

    /* Uninstall sous un hook chaîné au-dessus : pas d'unhook, MambaTrace reste transparent. */
    {
        long mamba_entry = LM_LONG(kToExtFS), after;
        short unhooked, before = log != NULL ? logged(log) : 0;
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
                  (log == NULL || logged(log) == before + 1),
              "uninstall sous un hook chaine, transmission", err);

        /* Le hook de test s'enlève, puis MambaTrace se unhook. */
        LM_LONG(kToExtFS) = mamba_entry;
        err = mamba_uninstall(&unhooked);
        after = LM_LONG(kToExtFS);
        before = log != NULL ? logged(log) : 0;
        fe = foreign_mount();
        line("uninstall en tete : err=%d unhook=%d ToExtFS=%08lX etranger=%d", err, unhooked,
             after, fe);
        check(err == noErr && unhooked == 1 && log != NULL && after == log->old_hook &&
                  fe == extFSErr && logged(log) == before,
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
        /* Comme Standard File (SniffDisk) : HGetVInfo par numéro de drive. */
        memset(&hpb, 0, sizeof(hpb));
        hpb.volumeParam.ioVRefNum = drv->dQDrive;
        line("sonde HGetVInfo drive=%d err=%d atrb=%04X", drv->dQDrive, PBHGetVInfoSync(&hpb),
             (unsigned)hpb.volumeParam.ioVAtrb);
        if (err == noErr || err == volOnLinErr)
            external_probes();
    }
}

/* Sonde réseau : driver Ethernet (IM V-199) et MacTCP (.IPP). EGetInfo
 * (csCode 252) rend l'adresse Ethernet de la carte. */
static void net_probes(void)
{
    static const char *const names[] = { ".ENET", ".ENET0" };
    int k;

    for (k = 0; k < 2; k++) {
        unsigned char name[16];
        short ref = 0;
        OSErr err;

        pstr(name, names[k]);
        err = OpenDriver(name, &ref);
        line("reseau : OpenDriver %s err=%d ref=%d", names[k], err, ref);
        if (err == noErr) {
            CntrlParam cp;
            unsigned char info[78];

            memset(&cp, 0, sizeof(cp));
            memset(info, 0, sizeof(info));
            cp.ioCRefNum = ref;
            cp.csCode = 252;                                /* EGetInfo */
            {
                Ptr ep = (Ptr)info;

                memcpy(&cp.csParam[0], &ep, sizeof(ep));    /* ePointer */
            }
            cp.csParam[2] = sizeof(info);                   /* eBuffSize */
            err = PBControlSync((ParmBlkPtr)&cp);
            line("reseau : EGetInfo err=%d adresse=%02X:%02X:%02X:%02X:%02X:%02X", err, info[0],
                 info[1], info[2], info[3], info[4], info[5]);
        }
    }
}

/* Fichier du System Folder (sysVRefNum de SysEnvirons, un WDCB) : MambaTest
 * lancé par le Finder a pour volume par défaut son propre dossier. */
static OSErr open_sys(ConstStr255Param name, short *ref)
{
    SysEnvRec env;

    if (SysEnvirons(1, &env) != noErr)
        env.sysVRefNum = 0;
    return FSOpen(name, env.sysVRefNum, ref);
}

/* Serveur de l'hôte : fichier texte « Mamba Reseau » du dossier système,
 * « a.b.c.d port_echo [port_smb] », écrit par scripts/banc-snow.sh
 * (MAMBA_HOTE). */
static int read_host(uint32_t *host, uint16_t *echo_port, uint16_t *smb_port)
{
    char text[64];
    short ref;
    long n = sizeof(text) - 1;
    unsigned long v[6] = { 0 };
    int k = 0;
    char *p;

    if (open_sys("\pMamba Reseau", &ref) != noErr)
        return 0;
    FSRead(ref, &n, text);
    FSClose(ref);
    text[n] = 0;
    for (p = text; *p && k < 6; p++) {
        if (*p >= '0' && *p <= '9')
            v[k] = v[k] * 10 + (unsigned long)(*p - '0');
        else if (p > text && p[-1] >= '0' && p[-1] <= '9')
            k++;
    }
    if (k < 4)
        return 0;
    *host = (uint32_t)(v[0] << 24 | v[1] << 16 | v[2] << 8 | v[3]);
    *echo_port = (uint16_t)v[4];
    *smb_port = (uint16_t)v[5];
    return 1;
}

static void le16(unsigned char *p, uint16_t v) { p[0] = (unsigned char)v; p[1] = (unsigned char)(v >> 8); }
static uint16_t rle16(const unsigned char *p) { return (uint16_t)(p[0] | p[1] << 8); }
static uint32_t rle32(const unsigned char *p) { return (uint32_t)rle16(p) | (uint32_t)rle16(p + 2) << 16; }

/*
 * SMB2 NEGOTIATE (MS-SMB2 2.2.3) vers le Samba témoin, sans libsmb2 :
 * en-tête de transport direct (4 octets, longueur gros-boutiste), en-tête
 * SMB2 de 64 octets, corps de 36 octets et deux dialectes, 2.0.2 et 2.1.
 * Champs SMB en petit-boutiste, encodés un à un.
 */
static void smb_negotiate(uint32_t host, uint16_t port, Ptr rcvbuf)
{
    static unsigned char req[4 + 64 + 40], resp[512];
    unsigned char *h = req + 4, *b = req + 68;
    uint32_t stream;
    long got, len;
    OSErr err;

    memset(req, 0, sizeof(req));
    req[3] = 64 + 40;                                       /* longueur du message */
    h[0] = 0xFE; h[1] = 'S'; h[2] = 'M'; h[3] = 'B';        /* ProtocolId */
    le16(h + 4, 64);                                        /* StructureSize */
    le16(h + 12, 0);                                        /* Command : NEGOTIATE */
    le16(h + 14, 1);                                        /* CreditRequest */
    le16(b + 0, 36);                                        /* StructureSize */
    le16(b + 2, 2);                                         /* DialectCount */
    le16(b + 4, 1);                                         /* SecurityMode : signature possible */
    memcpy(b + 12, "MAMBA-SE-ou-PLUS", 16);                 /* ClientGuid */
    le16(b + 36, 0x0202);                                   /* Dialects */
    le16(b + 38, 0x0210);

    err = mnet_connect(host, port, rcvbuf, 8192, &stream);
    line("smb : connexion port %u err=%d", port, err);
    if (err != noErr) {
        check(0, "smb connexion au Samba temoin", err);
        return;
    }
    err = mnet_send(stream, req, sizeof(req), 15 * 60L);
    got = 0;
    while (err == noErr && got < 4) {                       /* en-tête de transport */
        unsigned short n;

        err = mnet_recv(stream, resp + got, (unsigned short)(4 - got), 10, 15 * 60L, &n);
        got += n;
    }
    len = (long)resp[1] << 16 | (long)resp[2] << 8 | resp[3];
    while (err == noErr && len >= 64 + 8 && len + 4 <= (long)sizeof(resp) && got < len + 4) {
        unsigned short n;

        err = mnet_recv(stream, resp + got, (unsigned short)(len + 4 - got), 10, 15 * 60L, &n);
        got += n;
    }
    line("smb : reponse err=%d longueur=%ld protocole=%02X%c%c%c commande=%u statut=%08lX "
         "dialecte=%04X securite=%04X",
         err, len, resp[4], resp[5], resp[6], resp[7], rle16(resp + 4 + 12),
         (unsigned long)rle32(resp + 4 + 8), rle16(resp + 68 + 4), rle16(resp + 68 + 2));
    check(err == noErr && resp[4] == 0xFE && memcmp(resp + 5, "SMB", 3) == 0 &&
              rle16(resp + 16) == 0 && rle32(resp + 12) == 0 &&
              (rle16(resp + 72) == 0x0202 || rle16(resp + 72) == 0x0210),
          "smb NEGOTIATE accepte par le Samba temoin", err);
    line("smb : fermeture err=%d", mnet_close_release(stream));
}

/* Reçoit exactement len octets ; *calls compte les TCPRcv (lectures partielles). */
static OSErr recv_all(uint32_t stream, unsigned char *buf, long len, long *got, int *calls)
{
    OSErr err = noErr;

    *got = 0;
    *calls = 0;
    while (err == noErr && *got < len) {
        unsigned short n;

        err = mnet_recv(stream, buf + *got, (unsigned short)(len - *got), 10, 15 * 60L, &n);
        *got += n;
        (*calls)++;
    }
    return err;
}

static void print_ip(const char *what, uint32_t a, uint16_t port)
{
    line("tcp : %s %lu.%lu.%lu.%lu:%u", what, (unsigned long)(a >> 24),
         (unsigned long)(a >> 16 & 255), (unsigned long)(a >> 8 & 255), (unsigned long)(a & 255),
         port);
}

/* ---- Session libsmb2 sur MacTCP (src/mactcp/MambaSocket.c) ------------ */

/* Compte de test : fichier « Mamba Compte » (utilisateur, puis mot de passe)
 * déposé par scripts/banc-reseau.sh sur la copie jetable du disque. Le mot
 * de passe n'est jamais affiché. */
static int read_account(char *user, size_t ulen, char *pass, size_t plen)
{
    char text[160];
    short ref;
    long n = sizeof(text) - 1;
    char *nl;

    if (open_sys("\pMamba Compte", &ref) != noErr)
        return 0;
    FSRead(ref, &n, text);
    FSClose(ref);
    text[n] = 0;
    /* hcopy -t convertit les fins de ligne en retours chariot (Mac). */
    if ((nl = strpbrk(text, "\r\n")) == NULL)
        return 0;
    *nl++ = 0;
    if (strlen(text) >= ulen || strlen(nl) >= plen)
        return 0;
    strcpy(user, text);
    strcpy(pass, nl);
    if ((nl = strpbrk(pass, "\r\n")) != NULL)
        *nl = 0;
    return user[0] != 0;
}

typedef struct SmbWait {
    volatile int done;
    int status;
    void *data;
} SmbWait;

static void smb_cb(struct smb2_context *smb2, int status, void *command_data, void *cb_data)
{
    SmbWait *w = (SmbWait *)cb_data;

    (void)smb2;
    w->status = status;
    w->data = command_data;
    w->done = 1;
}

/* Fait tourner libsmb2 jusqu'au rappel ou au délai (ticks) : les événements
 * prêts viennent de l'état des opérations MacTCP, sans poll bloquant. */
static int smb_run(struct smb2_context *smb2, SmbWait *w, long ticks, long *services)
{
    unsigned long deadline = TickCount() + (unsigned long)ticks;

    while (!w->done && TickCount() < deadline) {
        short events = (short)smb2_which_events(smb2);
        short ready = mamba_socket_events(smb2_get_fd(smb2), events);

        if (ready != 0) {
            (*services)++;
            if (smb2_service(smb2, ready) < 0)
                return -EIO;
        }
    }
    return w->done ? w->status : -ETIMEDOUT;
}

/* Session SMB2 complète par libsmb2 : connexion au partage « temoin »
 * (NEGOTIATE, SESSION_SETUP NTLMSSP, TREE_CONNECT), énumération de la
 * racine, lecture de temoin-64k.txt contrôlée par cksum, fermeture,
 * déconnexion. */
static void smb_session(uint32_t host, uint16_t port)
{
    static char server[32], user[32], pass[96];
    static uint8_t block[16384];
    struct smb2_context *smb2;
    struct smb2dir *dir;
    struct smb2dirent *ent;
    struct smb2fh *fh;
    SmbWait w;
    unsigned long crc = 0;
    long services = 0, total = 0, t0, start = TickCount(), mem0 = FreeMem();
    int st, entries = 0, found = 0;

    if (!read_account(user, sizeof(user), pass, sizeof(pass))) {
        line("smb2 : pas de fichier « Mamba Compte », session omise");
        return;
    }
    sprintf(server, "%lu.%lu.%lu.%lu:%u", (unsigned long)(host >> 24),
            (unsigned long)(host >> 16 & 255), (unsigned long)(host >> 8 & 255),
            (unsigned long)(host & 255), port);
    smb2 = smb2_init_context();
    if (smb2 == NULL) {
        check(0, "smb2 contexte libsmb2", memFullErr);
        return;
    }
    smb2_set_user(smb2, user);
    smb2_set_password(smb2, pass);
    memset(pass, 0, sizeof(pass));
    smb2_set_security_mode(smb2, SMB2_NEGOTIATE_SIGNING_ENABLED);
    smb2_set_version(smb2, SMB2_VERSION_0210);

    memset(&w, 0, sizeof(w));
    t0 = TickCount();
    st = smb2_connect_share_async(smb2, server, "temoin", user, smb_cb, &w);
    if (st == 0)
        st = smb_run(smb2, &w, 60 * 60L, &services);
    line("smb2 : connexion au partage temoin %d en %ld ticks (%ld services) %s", st,
         TickCount() - t0, services, st ? smb2_get_error(smb2) : "");
    check(st == 0, "smb2 libsmb2 connexion au partage (NTLMSSP)", (OSErr)st);
    if (st != 0)
        goto fin;

    memset(&w, 0, sizeof(w));
    st = smb2_opendir_async(smb2, "", smb_cb, &w);
    if (st == 0)
        st = smb_run(smb2, &w, 30 * 60L, &services);
    if (st == 0) {
        dir = (struct smb2dir *)w.data;
        while ((ent = smb2_readdir(smb2, dir)) != NULL) {
            line("smb2 : entree %s (%lu octets)", ent->name, (unsigned long)ent->st.smb2_size);
            entries++;
            if (strcmp(ent->name, "temoin-64k.txt") == 0)
                found = 1;
        }
        smb2_closedir(smb2, dir);
    }
    check(st == 0 && found, "smb2 enumeration de la racine du partage", (OSErr)st);

    memset(&w, 0, sizeof(w));
    t0 = TickCount();
    st = smb2_open_async(smb2, "temoin-64k.txt", O_RDONLY, smb_cb, &w);
    if (st == 0)
        st = smb_run(smb2, &w, 30 * 60L, &services);
    fh = (struct smb2fh *)w.data;
    while (st == 0) {
        memset(&w, 0, sizeof(w));
        st = smb2_read_async(smb2, fh, block, sizeof(block), smb_cb, &w);
        if (st == 0)
            st = smb_run(smb2, &w, 30 * 60L, &services);
        if (st <= 0)
            break;
        crc = cksum_update(crc, block, st);
        total += st;
        st = 0;
    }
    t0 = TickCount() - t0;
    crc = cksum_final(crc, (unsigned long)total);
    line("smb2 : lecture temoin-64k.txt %ld octets en %ld ticks, cksum %lu, fin %d", total, t0,
         crc, st);
    check(total == 65536 && crc == 1434117245UL, "smb2 lecture 64 Ko verifiee (cksum)",
          (OSErr)st);
    if (fh != NULL) {
        memset(&w, 0, sizeof(w));
        if (smb2_close_async(smb2, fh, smb_cb, &w) == 0)
            smb_run(smb2, &w, 10 * 60L, &services);
    }

    memset(&w, 0, sizeof(w));
    st = smb2_disconnect_share_async(smb2, smb_cb, &w);
    if (st == 0)
        st = smb_run(smb2, &w, 10 * 60L, &services);
    line("smb2 : deconnexion %d", st);
fin:
    smb2_destroy_context(smb2);
    line("smb2 : session %ld ticks, %ld services, memoire libre avant %ld apres %ld (plus grand "
         "bloc %ld)",
         TickCount() - start, services, mem0, FreeMem(), MaxBlock());
    {
        const MambaBlockStats *a = mamba_block_stats();
        int coherent = mamba_block_check();

        line("bloc : %lu octets, utilises %lu, pic %lu, plus grand libre %lu, %lu allocations, "
             "%lu liberations, %lu echecs, coherence %d",
             (unsigned long)a->size, (unsigned long)a->used, (unsigned long)a->peak,
             (unsigned long)a->largest_free, a->allocs, a->frees, a->failures, coherent);
        check(coherent == 0 && a->failures == 0, "smb2 session entierement dans le bloc", 0);
    }
}

/* Volume servi par SMB (vRefNum -78), par les appels ordinaires du File
 * Manager : énumération de la racine, valence d'un dossier, lecture complète
 * d'un fichier vérifiée par cksum, refus d'écriture. */
static void smb_volume_probes(void)
{
    static unsigned char buf[4096];
    CInfoPBRec cpb;
    HParamBlockRec hpb;
    unsigned char name[64];
    short vref = -78, ref;
    long total = 0, t0, n;
    unsigned long crc = 0;
    int i, found = 0;
    OSErr err;

    memset(&hpb, 0, sizeof(hpb));
    hpb.volumeParam.ioNamePtr = name;
    hpb.volumeParam.ioVRefNum = vref;
    err = PBHGetVInfoSync(&hpb);
    p2c((char *)buf, name, sizeof(buf));
    line("volume smb : HGetVInfo err=%d nom=%s fichiers=%d dossiers=%ld sig=%04X atrb=%04X", err,
         buf, hpb.volumeParam.ioVNmFls, (long)hpb.volumeParam.ioVDirCnt,
         (unsigned)hpb.volumeParam.ioVSigWord, (unsigned)hpb.volumeParam.ioVAtrb);
    for (i = 1; i <= 16; i++) {
        memset(&cpb, 0, sizeof(cpb));
        name[0] = 0;
        cpb.hFileInfo.ioNamePtr = name;
        cpb.hFileInfo.ioVRefNum = vref;
        cpb.hFileInfo.ioFDirIndex = (short)i;
        cpb.hFileInfo.ioDirID = 2;
        if ((err = PBGetCatInfoSync(&cpb)) != noErr)
            break;
        p2c((char *)buf, name, sizeof(buf));
        line("volume smb : %d %s %s %ld octets type %.4s", i, buf,
             (cpb.hFileInfo.ioFlAttrib & 0x10) ? "dossier" : "fichier",
             (cpb.hFileInfo.ioFlAttrib & 0x10) ? 0L : cpb.hFileInfo.ioFlLgLen,
             (char *)&cpb.hFileInfo.ioFlFndrInfo.fdType);
        if (strcmp((char *)buf, "temoin-64k.txt") == 0)
            found = 1;
    }
    check(found && err == fnfErr, "volume smb : enumeration de la racine", err);

    err = cat_by_name(vref, 0, "temoin:Dossier-200", &cpb);
    line("volume smb : Dossier-200 err=%d valence=%d", err, cpb.dirInfo.ioDrNmFls);
    check(err == noErr && (cpb.dirInfo.ioFlAttrib & 0x10) && cpb.dirInfo.ioDrNmFls == 200,
          "volume smb : dossier de 200 entrees", err);

    /* Working directory sur Dossier-200, recyclé pour le même procID. */
    {
        WDPBRec wpb;
        ParamBlockRec fpb;
        long dir = cpb.dirInfo.ioDrDirID;
        short wd, wd2;
        OSErr err2;

        memset(&wpb, 0, sizeof(wpb));
        pstr(name, "Dossier-200");
        wpb.ioNamePtr = name;
        wpb.ioVRefNum = vref;
        wpb.ioWDProcID = 'MMBT';
        wpb.ioWDDirID = 2;
        err = PBOpenWDSync(&wpb);
        wd = wpb.ioVRefNum;
        memset(&wpb, 0, sizeof(wpb));
        wpb.ioVRefNum = vref;
        wpb.ioWDProcID = 'MMBT';
        wpb.ioWDDirID = dir;
        err2 = PBOpenWDSync(&wpb);
        wd2 = wpb.ioVRefNum;
        memset(&wpb, 0, sizeof(wpb));
        wpb.ioVRefNum = wd;
        err2 = err2 ? err2 : PBGetWDInfoSync(&wpb);
        line("volume smb : OpenWD err=%d wd=%d recycle=%d GetWDInfo err=%d vref=%d dir=%ld", err,
             wd, wd2, err2, wpb.ioWDVRefNum, wpb.ioWDDirID);
        check(err == noErr && err2 == noErr && wd <= -4096 && wd2 == wd &&
                  wpb.ioWDVRefNum == vref && wpb.ioWDDirID == dir,
              "volume smb : OpenWD, recyclage, GetWDInfo", err);

        memset(&hpb, 0, sizeof(hpb));
        hpb.volumeParam.ioVRefNum = wd;
        err = PBHGetVInfoSync(&hpb);
        err2 = finfo(wd, "Fichier-150.txt", &fpb);
        line("volume smb : HGetVInfo WD err=%d fichiers=%d, GetFInfo par le WD err=%d taille=%ld",
             err, hpb.volumeParam.ioVNmFls, err2, fpb.fileParam.ioFlLgLen);
        check(err == noErr && hpb.volumeParam.ioVNmFls == 200 && err2 == noErr &&
                  fpb.fileParam.ioFlLgLen == 12,
              "volume smb : valence et nom relatifs au WD", err2);

        memset(&wpb, 0, sizeof(wpb));
        wpb.ioVRefNum = wd;
        err = PBCloseWDSync(&wpb);
        memset(&wpb, 0, sizeof(wpb));
        wpb.ioVRefNum = wd;
        err2 = PBGetWDInfoSync(&wpb);
        check(err == noErr && err2 != noErr, "volume smb : CloseWD libere le WDCB", err);
    }

    /* Finder Info du flux AFP_AfpInfo et resource fork du flux AFP_Resource,
     * sur un fichier sans extension. */
    {
        static unsigned char rbuf[400];
        long n2 = sizeof(rbuf);
        short rref = 0, res;
        Handle h;
        OSErr err2;

        err = cat_by_name(vref, 0, "temoin:Avec-ressources", &cpb);
        line("volume smb : Avec-ressources err=%d type %.4s createur %.4s ressources %ld octets",
             err, (char *)&cpb.hFileInfo.ioFlFndrInfo.fdType,
             (char *)&cpb.hFileInfo.ioFlFndrInfo.fdCreator, cpb.hFileInfo.ioFlRLgLen);
        check(err == noErr && cpb.hFileInfo.ioFlFndrInfo.fdType == 'TEXT' &&
                  cpb.hFileInfo.ioFlFndrInfo.fdCreator == 'ttxt',
              "volume smb : Finder Info lu dans AFP_AfpInfo", err);
        {
            CInfoPBRec sit, jpg;
            OSErr e1 = cat_by_name(vref, 0, "temoin:Archive.sit", &sit);
            OSErr e2 = cat_by_name(vref, 0, "temoin:PHOTO.JPG", &jpg);

            line("volume smb : sans Finder Info, Archive.sit %.4s/%.4s, PHOTO.JPG %.4s/%.4s",
                 (char *)&sit.hFileInfo.ioFlFndrInfo.fdType,
                 (char *)&sit.hFileInfo.ioFlFndrInfo.fdCreator,
                 (char *)&jpg.hFileInfo.ioFlFndrInfo.fdType,
                 (char *)&jpg.hFileInfo.ioFlFndrInfo.fdCreator);
            check(e1 == noErr && e2 == noErr && sit.hFileInfo.ioFlFndrInfo.fdType == 'SIT!' &&
                      sit.hFileInfo.ioFlFndrInfo.fdCreator == 'SITx' &&
                      jpg.hFileInfo.ioFlFndrInfo.fdType == 'JPEG' &&
                      jpg.hFileInfo.ioFlFndrInfo.fdCreator == 'ogle',
                  "volume smb : type d'apres l'extension (table de Basilisk II)", e1 ? e1 : e2);
        }
        err = open_path(vref, "temoin:Avec-ressources", 1, fsRdPerm, &rref);
        if (err == noErr) {
            err = FSRead(rref, &n2, rbuf);
            FSClose(rref);
        }
        check((err == noErr || err == eofErr) && cpb.hFileInfo.ioFlRLgLen == 333 && n2 == 333 &&
                  rbuf[3] == 0 && rbuf[2] == 1 && memcmp(rbuf + 261, "Ressource temoin Mamba", 22) == 0,
              "volume smb : resource fork lue dans AFP_Resource", err);

        pstr(name, "Avec-ressources");
        res = OpenRFPerm(name, vref, fsRdPerm);
        err = ResError();
        h = res != -1 ? Get1Resource('STR ', 128) : NULL;
        err2 = ResError();
        if (h != NULL)
            p2c((char *)rbuf, (unsigned char *)*h, sizeof(rbuf));
        else
            rbuf[0] = 0;
        line("volume smb : Resource Manager OpenRFPerm err=%d STR 128 err=%d : %s", err, err2,
             (char *)rbuf);
        check(res != -1 && h != NULL && strcmp((char *)rbuf, "Ressource temoin Mamba") == 0,
              "volume smb : ressource lue par le Resource Manager", err2);
        if (res != -1)
            CloseResFile(res);
    }

    t0 = TickCount();
    err = open_path(vref, "temoin:temoin-64k.txt", 0, fsRdPerm, &ref);
    while (err == noErr) {
        n = sizeof(buf);
        err = FSRead(ref, &n, buf);
        crc = cksum_update(crc, buf, n);
        total += n;
    }
    crc = cksum_final(crc, (unsigned long)total);
    t0 = TickCount() - t0;
    line("volume smb : lecture temoin-64k.txt %ld octets en %ld ticks, cksum %lu, fin %d", total,
         t0, crc, err);
    check(err == eofErr && total == 65536 && crc == 1434117245UL,
          "volume smb : lecture par le File Manager (cksum)", err);
    if (ref != 0) {
        long one = 1;

        err = FSWrite(ref, &one, buf);
        check(err == wrPermErr || err == wPrErr, "volume smb : ecriture refusee", err);
        FSClose(ref);
    }

    {
        const MambaSmbStats *st = smb_stats();

        if (st != NULL)
            line("volume smb : %lu appels, %lu requetes SMB, %lu octets, anticipes %lu, "
                 "attente max %lu ticks, pile %lu/%lu, bloc pic %lu/%lu, noms ecartes %lu, debordements %lu",
                 (unsigned long)st->calls, (unsigned long)st->requests, (unsigned long)st->bytes,
                 (unsigned long)st->cached,
                 (unsigned long)st->max_ticks, (unsigned long)st->stack_used,
                 (unsigned long)st->stack_size, (unsigned long)st->block_peak,
                 (unsigned long)st->block_size, (unsigned long)st->skipped,
                 (unsigned long)st->overflows);
        if (st != NULL)
            line("volume smb : Finder Info retenus %lu, AAPL readdirattr %ld",
                 (unsigned long)st->finder_infos, (long)st->aapl);
        check(st != NULL && st->stack_used < st->stack_size, "volume smb : pile privee suffisante",
              noErr);
    }

    /* Éviction : la racine, Dossier-200 et Dossier-400 dépassent les 512
     * nœuds. Un fichier ouvert de Dossier-200 reste lisible, et ses
     * fichiers gardent leur ID quand le dossier est relu. */
    {
        static unsigned char text[16];
        long id_before, id_after, n2 = 12;
        short fref = 0;
        const MambaSmbStats *st;
        OSErr e1, e2, e3;

        e1 = cat_by_name(vref, 0, "temoin:Dossier-200:Fichier-150.txt", &cpb);
        id_before = cpb.hFileInfo.ioDirID;
        e2 = open_path(vref, "temoin:Dossier-200:Fichier-1.txt", 0, fsRdPerm, &fref);
        e3 = cat_by_name(vref, 0, "temoin:Dossier-400", &cpb);
        line("volume smb : Dossier-400 err=%d valence=%d", e3, cpb.dirInfo.ioDrNmFls);
        st = smb_stats();
        check(e1 == noErr && e2 == noErr && e3 == noErr && cpb.dirInfo.ioDrNmFls == 400 &&
                  st != NULL && st->evictions > 0,
              "volume smb : 609 entrees pour 512 noeuds, eviction", e3);
        err = e2 == noErr ? FSRead(fref, &n2, text) : e2;
        check(err == noErr && n2 == 12 && memcmp(text, "Fichier 001\r", 12) == 0,
              "volume smb : fichier ouvert garde pendant l'eviction", err);
        if (e2 == noErr)
            FSClose(fref);
        e3 = cat_by_name(vref, 0, "temoin:Dossier-200", &cpb);
        e1 = cat_by_name(vref, 0, "temoin:Dossier-200:Fichier-150.txt", &cpb);
        id_after = cpb.hFileInfo.ioDirID;
        st = smb_stats();
        if (st != NULL)
            line("volume smb : Fichier-150 id %ld puis %ld, evictions %lu, noeuds oublies %lu, "
                 "collisions %lu, valences differees %lu", id_before, id_after,
                 (unsigned long)st->evictions, (unsigned long)st->evicted,
                 (unsigned long)st->id_collisions, (unsigned long)st->lazy_valences);
        check(e1 == noErr && e3 == noErr && id_after == id_before,
              "volume smb : ID stable apres eviction et relecture", e1);
    }

    /* Démontage : refusé fichier ouvert, puis accepté ; le volume sort de la
     * VCB queue, et l'uninstall des essais M1 peut ensuite retirer le drive. */
    err = open_path(vref, "temoin:Lisez-moi.txt", 0, fsRdPerm, &ref);
    memset(&hpb, 0, sizeof(hpb));
    hpb.ioParam.ioVRefNum = vref;
    n = PBUnmountVol((ParmBlkPtr)&hpb);
    check(err == noErr && n == fBsyErr, "volume smb : demontage refuse fichier ouvert", (OSErr)n);
    if (err == noErr)
        FSClose(ref);
    {
        const MambaSmbStats *st = smb_stats();
        unsigned long before = st != NULL ? st->block_used : 0;

        memset(&hpb, 0, sizeof(hpb));
        hpb.ioParam.ioVRefNum = vref;
        err = PBUnmountVol((ParmBlkPtr)&hpb);
        memset(&hpb, 0, sizeof(hpb));
        hpb.volumeParam.ioVRefNum = vref;
        check(err == noErr && PBHGetVInfoSync(&hpb) == nsvErr, "volume smb : demontage", err);
        st = smb_stats();
        if (st != NULL)
            line("volume smb : bloc occupe %lu avant demontage, %lu apres", before,
                 (unsigned long)st->block_used);
        check(st != NULL && st->block_used < before, "volume smb : demontage rend le bloc", err);
    }
}

/* Connexion du client SMB résident (MambaTrace) par Control kMambaCsConnect
 * du driver .Mamba : libsmb2 tourne dans l'extension, sur sa pile privée. */
static OSErr resident_connect(uint32_t host, uint16_t port, const char *what);

/* Après le démontage : SystemTask donne au driver .Mamba son accRun, qui
 * rend le bloc de libsmb2 et la pile privée au system heap. */
static const MambaSmbStats *wait_release(void)
{
    const MambaSmbStats *st = smb_stats();
    long t0 = TickCount();

    while (st != NULL && st->reserved != 0 && TickCount() - t0 < 120) {
        SystemTask();
        st = smb_stats();
    }
    return st;
}

/* Ordre au relais du banc (port SMB + 1) : « c » coupe, « m » rend muet. */
static OSErr relay_command(uint32_t host, uint16_t port, char cmd)
{
    static char buf[4096];                                  /* minimum de MacTCP (invalidLength) */
    uint32_t stream;
    OSErr err = mnet_connect(host, (uint16_t)(port + 1), buf, sizeof(buf), &stream);

    if (err == noErr) {
        err = mnet_send(stream, &cmd, 1, 10 * 60L);
        mnet_close_release(stream);
    }
    return err;
}

/* Démontage du volume SMB (-78), puis attente de la libération. */
static OSErr smb_unmount(void)
{
    HParamBlockRec hpb;

    memset(&hpb, 0, sizeof(hpb));
    hpb.ioParam.ioVRefNum = -78;
    return PBUnmountVol((ParmBlkPtr)&hpb);
}

/* Perte réseau : le relais coupe (RST) ou devient muet. La première
 * opération réseau échoue (aussitôt ou après son délai), les suivantes
 * aussitôt ; les métadonnées déjà lues restent servies ; le démontage
 * reste possible. */
static void loss_case(uint32_t host, uint16_t port, char cmd, const char *what)
{
    const MambaSmbStats *st;
    CInfoPBRec cpb;
    short ref = 0;
    long t1, t2;
    OSErr e0, e1, e2, e3, e4;

    e0 = relay_command(host, port, cmd);
    t1 = TickCount();
    e1 = open_path(-78, "temoin:Lisez-moi.txt", 0, fsRdPerm, &ref);
    t1 = TickCount() - t1;
    t2 = TickCount();
    if (e1 == noErr)
        FSClose(ref);                                       /* échec du test, pas du démontage */
    e2 = open_path(-78, "temoin:temoin-64k.txt", 0, fsRdPerm, &ref);
    t2 = TickCount() - t2;
    if (e2 == noErr)
        FSClose(ref);
    e3 = cat_by_name(-78, 0, "temoin:Archive.sit", &cpb);
    st = smb_stats();
    line("%s : relais %d, ouverture %d en %ld ticks puis %d en %ld ticks, catalogue %d, "
         "pertes %lu, connectee %ld", what, e0, e1, t1, e2, t2, e3,
         st ? (unsigned long)st->losses : 0UL, st ? (long)st->connected : -1L);
    check(e0 == noErr && e1 == ioErr && e2 == ioErr && t2 < 30 && e3 == noErr && st != NULL &&
              !st->connected,
          cmd == 'c' ? "perte reseau : coupure, erreurs immediates ensuite"
                     : "perte reseau : muet, delai puis erreurs immediates", e1);
    e4 = smb_unmount();
    st = wait_release();
    check(e4 == noErr && st != NULL && st->reserved == 0,
          "perte reseau : demontage et bloc rendu", e4);
}

static void smb_loss_probes(uint32_t host, uint16_t port)
{
    const MambaSmbStats *st = wait_release();
    OSErr mount;

    /* Le démontage de smb_volume_probes a déconnecté : bloc rendu. */
    if (st != NULL)
        line("deconnexion : connectee %ld, reserve %lu, liberations %lu", (long)st->connected,
             (unsigned long)st->reserved, (unsigned long)st->releases);
    report_sysheap("apres liberation du bloc");
    check(st != NULL && !st->connected && st->reserved == 0 && st->releases >= 1,
          "deconnexion au demontage, bloc rendu au system heap", noErr);

    mount = resident_connect(host, port, "reconnexion");
    st = smb_stats();
    check(mount == noErr && st != NULL && st->reserved != 0 && st->connected,
          "reconnexion apres liberation", mount);
    report_sysheap("apres nouvelle reservation");
    if (mount == noErr)
        loss_case(host, port, 'c', "coupure");
    mount = resident_connect(host, port, "reconnexion");
    if (mount == noErr)
        loss_case(host, port, 'm', "muet");
    else
        check(0, "reconnexion apres coupure", mount);
}

/* Control kMambaCsConnect : connexion du client résident et montage du
 * volume SMB ; rend le résultat du montage, ou 1 si la connexion échoue. */
static OSErr resident_connect(uint32_t host, uint16_t port, const char *what)
{
    static MambaConnect c;
    CntrlParam cp;
    short ref;
    OSErr err;
    MambaConnect *pc = &c;

    memset(&c, 0, sizeof(c));
    if (!read_account(c.user, sizeof(c.user), c.password, sizeof(c.password)))
        return 1;
    sprintf(c.server, "%lu.%lu.%lu.%lu:%u", (unsigned long)(host >> 24),
            (unsigned long)(host >> 16 & 255), (unsigned long)(host >> 8 & 255),
            (unsigned long)(host & 255), port);
    strcpy(c.share, "temoin");
    if (OpenDriver("\p.Mamba", &ref) != noErr)
        return 1;
    memset(&cp, 0, sizeof(cp));
    cp.ioCRefNum = ref;
    cp.csCode = kMambaCsConnect;
    memcpy(&cp.csParam[0], &pc, sizeof(pc));
    err = PBControlSync((ParmBlkPtr)&cp);
    line("%s : connexion err=%d resultat=%ld en %ld ticks, mot de passe efface=%d, montage %d",
         what, err, (long)c.result, (long)c.ticks, c.password[0] == 0, c.mount);
    if (err != noErr || c.result != 0)
        return 1;
    return c.mount;
}

static void smb_resident(uint32_t host, uint16_t port, int probes)
{
    OSErr mount = resident_connect(host, port, "resident");

    check(mount != 1, "resident : libsmb2 dans l'extension, connexion au partage", mount);
    {
        const MambaSmbStats *st = smb_stats();

        if (st != NULL)
            line("resident : bloc apres connexion, pic %lu/%lu", (unsigned long)st->block_peak,
                 (unsigned long)st->block_size);
    }
    check(mount == noErr, "resident : volume SMB monte", mount);
    if (mount == noErr && probes) {
        smb_volume_probes();
        smb_loss_probes(host, port);
    }
}

/* Mode connexion, pour les essais dans le vrai Finder : le fichier « Mamba
 * Connexion » du System Folder fait de MambaTest un simple déclencheur, à la
 * manière du Chooser : connexion et montage du volume SMB, puis retour au
 * Finder, qui affiche le volume. */
static int connect_only(void)
{
    uint32_t host;
    uint16_t base, smb_port;
    short ref;

    if (open_sys("\pMamba Connexion", &ref) != noErr)
        return 0;
    FSClose(ref);
    line("mode connexion : volume SMB laisse monte pour le Finder");
    if (read_host(&host, &base, &smb_port) && smb_port != 0)
        smb_resident(host, smb_port, 0);
    else
        line("mode connexion : pas de serveur SMB dans « Mamba Reseau »");
    return 1;
}

/* Transport MacTCP asynchrone (MambaNet) contre les serveurs de
 * scripts/serveur-essais.py : écho et non-blocage, lectures partielles,
 * hôte muet (délai puis abandon), coupure, refus ; puis SMB2 NEGOTIATE. */
static void tcp_probes(void)
{
    static const char message[] = "MAMBA-ECHO 0123456789\r\n";
    static unsigned char reply[64];
    static MambaNetOp op;
    unsigned char *pb;
    uint32_t host, stream, addr, mask;
    uint16_t base, smb_port;
    Ptr rcvbuf;
    long got = 0, spins = 0, t0;
    int calls = 0;
    OSErr err, err2;

    if (!read_host(&host, &base, &smb_port)) {
        line("tcp : pas de fichier « Mamba Reseau » (MAMBA_HOTE du banc), essai omis");
        return;
    }
    err = mnet_open();
    line("tcp : OpenDriver .IPP err=%d", err);
    if (err != noErr)
        return;
    pb = mnet_prepare(&op, 0);
    err = mnet_call(&op, ipctlGetAddr, 600);
    addr = tcp_r32(pb, 28);                                 /* ourAddress */
    mask = tcp_r32(pb, 32);                                 /* ourNetMask */
    print_ip("adresse locale", addr, 0);
    check(err == noErr && addr != 0 && mask != 0, "tcp adresse IP", err);
    rcvbuf = NewPtr(8192);
    if (rcvbuf == NULL)
        return;
    print_ip("hote", host, base);

    /* 1. Écho : la réception est lancée en asynchrone ; MambaTest compte ses
     * propres tours pendant l'attente. */
    err = mnet_connect(host, base, rcvbuf, 8192, &stream);
    if (err == noErr) {
        pb = mnet_prepare(&op, stream);
        pb[32] = 10;                                        /* commandTimeoutValue (s) */
        tcp_w32(pb, 36, (uint32_t)reply);                   /* rcvBuff */
        tcp_w16(pb, 40, sizeof(message) - 1);               /* rcvBuffLen */
        err = mnet_start(&op, TCPRcv);
        err2 = mnet_send(stream, message, sizeof(message) - 1, 15 * 60L);
        if (err == noErr)
            err = mnet_wait(&op, 15 * 60L, &spins);
        got = tcp_r16(pb, 40);
        while (err == noErr && got < (long)sizeof(message) - 1) {
            unsigned short n;

            err = mnet_recv(stream, reply + got, (unsigned short)(sizeof(message) - 1 - got), 10,
                            15 * 60L, &n);
            got += n;
        }
        line("tcp : echo asynchrone err=%d envoi=%d recus=%ld tours pendant l'attente=%ld", err,
             err2, got, spins);
        check(err == noErr && err2 == noErr && got == (long)sizeof(message) - 1 &&
                  memcmp(reply, message, (size_t)got) == 0 && spins > 0,
              "tcp echo asynchrone, application non bloquee", err);
        {
            int r;
            long rtt[5];

            for (r = 0; r < 5 && err == noErr; r++) {
                long t1 = TickCount();

                err = mnet_send(stream, message, sizeof(message) - 1, 15 * 60L);
                if (err == noErr)
                    err = recv_all(stream, reply, sizeof(message) - 1, &got, &calls);
                rtt[r] = TickCount() - t1;
            }
            line("tcp : aller-retour echo (ticks) %ld %ld %ld %ld %ld err=%d", rtt[0], rtt[1],
                 rtt[2], rtt[3], rtt[4], err);
        }
        line("tcp : fermeture err=%d", mnet_close_release(stream));
    } else {
        check(0, "tcp connexion echo", err);
    }

    /* 2. Lectures partielles : l'écho revient par 3 octets. */
    err = mnet_connect(host, (uint16_t)(base + 1), rcvbuf, 8192, &stream);
    if (err == noErr) {
        memset(reply, 0, sizeof(reply));
        err = mnet_send(stream, message, sizeof(message) - 1, 15 * 60L);
        if (err == noErr)
            err = recv_all(stream, reply, sizeof(message) - 1, &got, &calls);
        line("tcp : fragments err=%d recus=%ld en %d TCPRcv", err, got, calls);
        check(err == noErr && got == (long)sizeof(message) - 1 &&
                  memcmp(reply, message, (size_t)got) == 0 && calls > 1,
              "tcp lectures partielles reassemblees", err);
        mnet_close_release(stream);
    } else {
        check(0, "tcp connexion fragments", err);
    }

    /* 3. Hôte muet : délai de MacTCP nul, notre délai de 3 s, puis abandon. */
    err = mnet_connect(host, (uint16_t)(base + 2), rcvbuf, 8192, &stream);
    if (err == noErr) {
        unsigned short n = 0;

        mnet_send(stream, message, sizeof(message) - 1, 15 * 60L);
        t0 = TickCount();
        err = mnet_recv(stream, reply, sizeof(reply), 0, 3 * 60L, &n);
        t0 = TickCount() - t0;
        err2 = mnet_close_release(stream);
        line("tcp : hote muet err=%d apres %ld ticks, liberation err=%d", err, t0, err2);
        check(err == commandTimeout && t0 >= 170 && t0 < 400 && err2 == noErr,
              "tcp hote muet : delai, abandon et liberation", err);
    } else {
        check(0, "tcp connexion muet", err);
    }

    /* 4. Coupure : le serveur ferme sans répondre. */
    err = mnet_connect(host, (uint16_t)(base + 3), rcvbuf, 8192, &stream);
    if (err == noErr) {
        unsigned short n = 0;

        mnet_send(stream, message, sizeof(message) - 1, 15 * 60L);
        err = mnet_recv(stream, reply, sizeof(reply), 10, 15 * 60L, &n);
        err2 = mnet_close_release(stream);
        line("tcp : coupure err=%d recus=%u liberation err=%d", err, n, err2);
        check(err != noErr && err != commandTimeout && n == 0 && err2 == noErr,
              "tcp coupure par le serveur detectee", err);
    } else {
        check(0, "tcp connexion coupure", err);
    }

    /* 5. Connexion refusée : rien n'écoute. */
    t0 = TickCount();
    err = mnet_connect(host, (uint16_t)(base + 4), rcvbuf, 8192, &stream);
    t0 = TickCount() - t0;
    line("tcp : refus err=%d apres %ld ticks flux=%08lX", err, t0, (unsigned long)stream);
    check(err == openFailed && stream == 0 && t0 < 20 * 60L, "tcp connexion refusee", err);

    /* 6. Débit brut : 64 Ko envoyés d'un bloc par l'hôte, reçus jusqu'à la
     * fermeture ; contenu vérifié octet par octet. */
    {
    static const long sizes[3] = { 8192, 32768, 65536 };
    int k;

    for (k = 0; k < 3; k++) {
    Ptr big = NewPtr(sizes[k]);

    if (big == NULL) {
        check(0, "tcp debit brut 64 Ko : tampon de flux", memFullErr);
        break;
    }
    err = mnet_connect(host, (uint16_t)(base + 5), big, sizes[k], &stream);
    line("tcp : tampon de flux %ld octets", sizes[k]);
    if (err == noErr) {
        static unsigned char chunk[4096];
        long ok = 1, n = 0, recvs = 0;

        t0 = TickCount();
        for (;;) {
            unsigned short got16;

            err = mnet_recv(stream, chunk, sizeof(chunk), 30, 40 * 60L, &got16);
            if (err != noErr || got16 == 0)
                break;
            for (got = 0; got < got16; got++)
                ok = ok && chunk[got] == (unsigned char)((n + got) * 7 + 3);
            n += got16;
            recvs++;
        }
        t0 = TickCount() - t0;
        line("tcp : debit %ld octets en %ld ticks (%ld octets/s), %ld TCPRcv, fin %d", n, t0,
             t0 > 0 ? n * 60 / t0 : 0, recvs, err);
        check(n == 65536 && ok, "tcp debit brut 64 Ko", err);
        mnet_close_release(stream);
    } else {
        check(0, "tcp debit brut 64 Ko : connexion", err);  /* jamais ignorée en silence */
    }
    DisposePtr(big);
    }
    }

    if (smb_port != 0)
        smb_negotiate(host, smb_port, rcvbuf);
    DisposePtr(rcvbuf);
    if (smb_port != 0)
        smb_session(host, smb_port);
    if (smb_port != 0)
        smb_resident(host, smb_port, 1);
}

int main(void)
{
    /* Pile de 48 Ko : libsmb2 a des cadres de plus de 2 Ko (sonde
     * experiments/libsmb2), la pile par défaut d'une application en a 8. */
    SetApplLimit((Ptr)(LM_LONG(0x130) - 40 * 1024L));    /* ApplLimit */
    MaxApplZone();

    if (OpenDriver("\p.AOut", &gOut) != noErr)
        gOut = 0;

    line("MAMBA-DEBUT MambaTest 0.1");
    if (connect_only()) {
        line("MAMBA-FIN");
        return 0;                                           /* ExitToShell : retour au Finder */
    }
    report_environment();
    report_volumes();
    report_drives();
    report_drivers();
    /* Réseau d'abord : les essais M1 finissent par l'uninstall de MambaTrace. */
    net_probes();
    tcp_probes();
    probes();
    line("bilan total %d controles, %d echecs", gChecks, gFailures);
    line("MAMBA-FIN");

    ShutDwnPower();
    return 0;
}
