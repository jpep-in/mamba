/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * MambaTest — application de diagnostic M0. Écrit en texte sur le port modem
 * (.AOut) l'environnement utile au système de fichiers externe, puis un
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
    kDRAMBased = 0x0040 /* dCtlFlags : pilote en mémoire, dCtlDriver est un handle */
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
        line("lecteur num=%d unite=%d fsid=%d", drv->dQDrive, drv->dQRefNum, drv->dQFSID);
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
        /* drvrName commence à l'octet 18 de l'en-tête du pilote. */
        p2c(name, drvr + 18, sizeof(name));
        line("pilote unite=%d ref=%d nom=%s", unit, -(unit + 1), name);
    }
}

/* Volume d'un système externe (vcbFSID non nul), ou NULL. */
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

    line("trace ancien_crochet=%08lX entrees=%d perdues=%d", (long)log->old_hook, log->count,
         log->lost);
    for (i = 0; i < log->count && i < kMambaTraceMax; i++) {
        const MambaTraceEntry *e = &log->entries[i];

        line("trace %u trap=%04X d0=%ld ret=%08lX pb=%08lX qtype=%d iores=%d vref=%d ref=%d "
             "reponse=%d nom=%s",
             e->seq, (unsigned)(uint16_t)e->trap, (long)e->d0, (long)e->ret, (long)e->pb,
             e->qtype, e->ioresult, e->vref, e->refnum, e->answer, e->name);
    }
}

/* Appels sur le volume réclamé par MambaTrace, puis lecture de son journal. */
static void external_probes(void)
{
    VCB *vcb = external_vcb();
    const MambaTraceLog *log;
    HParamBlockRec hpb;
    CInfoPBRec cpb;
    unsigned char parms[32];
    unsigned char name[64];
    short vref;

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

    memset(&hpb, 0, sizeof(hpb));
    hpb.volumeParam.ioVRefNum = vref;
    line("sonde externe HGetVInfo");
    line("  err=%d", PBHGetVInfoSync(&hpb));

    memset(&hpb, 0, sizeof(hpb));
    memset(parms, 0, sizeof(parms));
    hpb.ioParam.ioVRefNum = vref;
    hpb.ioParam.ioBuffer = (Ptr)parms;
    hpb.ioParam.ioReqCount = sizeof(parms);
    line("sonde externe GetVolParms");
    line("  err=%d", PBHGetVolParmsSync(&hpb));

    memset(&cpb, 0, sizeof(cpb));
    name[0] = 0;
    cpb.hFileInfo.ioNamePtr = name;
    cpb.hFileInfo.ioVRefNum = vref;
    cpb.hFileInfo.ioFDirIndex = 1;
    cpb.hFileInfo.ioDirID = 2;
    line("sonde externe GetCatInfo index=1");
    line("  err=%d", PBGetCatInfoSync(&cpb));

    memset(&hpb, 0, sizeof(hpb));
    hpb.ioParam.ioNamePtr = (StringPtr)"\pLisez-moi";
    hpb.ioParam.ioVRefNum = vref;
    hpb.ioParam.ioPermssn = fsRdPerm;
    line("sonde externe HOpen Lisez-moi");
    line("  err=%d", PBHOpenSync(&hpb));

    memset(&hpb, 0, sizeof(hpb));
    hpb.ioParam.ioVRefNum = vref;
    line("sonde externe FlushVol");
    line("  err=%d", PBFlushVolSync((ParmBlkPtr)&hpb));

    memset(&hpb, 0, sizeof(hpb));
    hpb.ioParam.ioVRefNum = vref;
    line("sonde externe UnmountVol");
    line("  err=%d", PBUnmountVol((ParmBlkPtr)&hpb));

    if (log != NULL)
        dump_trace(log);
    else
        line("trace : journal introuvable");
}

/*
 * Sondes en lecture seule : appels File Manager dont on veut savoir s'ils
 * passent par ToExtFS. Chaque sonde est annoncée avant l'appel pour être
 * rapprochée de la trace des points d'arrêt.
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

    /* Lecteur interne : le banc peut y insérer une disquette après ce message
     * (snow-runner --floppy-after). Attente bornée à environ 5 s. */
    line("sonde MountVol lecteur=1 attente-disquette");
    for (int i = 0; i < 10; i++) {
        long ticks;

        memset(&pb, 0, sizeof(pb));
        pb.volumeParam.ioVRefNum = 1;
        err = PBMountVol(&pb);
        if (err != offLinErr)
            break;
        Delay(30, &ticks);
    }
    line("  err=%d vref=%d", err, pb.volumeParam.ioVRefNum);
    if (err == noErr)
        external_probes();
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
