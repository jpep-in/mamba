/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include <Files.h>

#include <string.h>

#include "file_helpers.h"
#include "ram_tests.h"
#include "test_report.h"

static const char kSummer[] = "\x83t\x8E \x88 Cupertino";      /* "Été à Cupertino" */
static const char kSummerLower[] = "\x8Et\x8E \x88 cupertino"; /* "été à cupertino" */

static void test_paths(short vref)
{
    CInfoPBRec cpb;
    OSErr err = catalog_info(vref, 0, "Mamba:Dossier:Sous-dossier:Gros fichier", &cpb);

    line("tree: full path err=%d size=%ld parent=%ld", err, cpb.hFileInfo.ioFlLgLen,
         cpb.hFileInfo.ioFlParID);
    check(err == noErr && !(cpb.hFileInfo.ioFlAttrib & kAttribDirectory) &&
              cpb.hFileInfo.ioFlLgLen == kMambaBigSize &&
              cpb.hFileInfo.ioFlParID == kRamSubfolderID,
          "tree full path", err);

    err = catalog_info(vref, 0, "Mamba:Dossier", &cpb);
    check(err == noErr && (cpb.dirInfo.ioFlAttrib & kAttribDirectory) &&
              cpb.dirInfo.ioDrDirID == kRamDossierID && cpb.dirInfo.ioDrNmFls == 3 &&
              cpb.dirInfo.ioDrParID == 2,
          "tree folder by path", err);
}

static void test_enumeration(short vref)
{
    static const char *const expected[3] = { kSummer, kMambaLongName, "Sous-dossier" };
    CInfoPBRec cpb;
    unsigned char name[64];
    OSErr err = noErr;
    int ok = 1;
    short i;

    for (i = 1; i <= 4; i++) {
        memset(&cpb, 0, sizeof(cpb));
        name[0] = 0;
        cpb.hFileInfo.ioNamePtr = name;
        cpb.hFileInfo.ioVRefNum = vref;
        cpb.hFileInfo.ioFDirIndex = i;
        cpb.hFileInfo.ioDirID = kRamDossierID;
        err = PBGetCatInfoSync(&cpb);
        if (i == 4)
            ok = ok && err == fnfErr;
        else
            ok = ok && err == noErr && name[0] == strlen(expected[i - 1]) &&
                 memcmp(name + 1, expected[i - 1], name[0]) == 0 &&
                 (cpb.hFileInfo.ioFlParID == kRamDossierID ||
                  cpb.dirInfo.ioDrParID == kRamDossierID);
    }
    check(ok, "tree enumeration of Dossier (accented name, 31-byte name)", err);
}

static OSErr open_working_directory(short vref, unsigned char *name, long dir, short *wd)
{
    WDPBRec wpb;
    OSErr err;

    memset(&wpb, 0, sizeof(wpb));
    wpb.ioNamePtr = name;
    wpb.ioVRefNum = vref;
    wpb.ioWDProcID = 'MMBT';
    wpb.ioWDDirID = dir;
    err = PBOpenWDSync(&wpb);
    *wd = wpb.ioVRefNum;
    return err;
}

/* Working directory on "Dossier", reused for the same procID. */
static short test_working_directory(short vref)
{
    WDPBRec wpb;
    unsigned char name[64];
    short wd, wd2;
    OSErr err, err2;

    c2p(name, "Dossier");
    err = open_working_directory(vref, name, 2, &wd);
    err2 = open_working_directory(vref, NULL, kRamDossierID, &wd2);   /* the folder itself */
    memset(&wpb, 0, sizeof(wpb));
    wpb.ioVRefNum = wd;
    wpb.ioNamePtr = name;
    err2 = err2 ? err2 : PBGetWDInfoSync(&wpb);
    line("tree: OpenWD err=%d wd=%d reused=%d GetWDInfo err=%d vref=%d dir=%ld", err, wd, wd2,
         err2, wpb.ioWDVRefNum, wpb.ioWDDirID);
    check(err == noErr && err2 == noErr && wd <= -4096 && wd2 == wd &&
              wpb.ioWDVRefNum == vref && wpb.ioWDDirID == kRamDossierID,
          "tree OpenWD, reuse, GetWDInfo", err);
    return wd;
}

/* GetVolInfo on the WD gives the folder valence; then names relative to it. */
static void test_calls_through_working_directory(short wd)
{
    HParamBlockRec hpb;
    ParamBlockRec pb;
    OSErr err, err2;

    memset(&hpb, 0, sizeof(hpb));
    hpb.volumeParam.ioVRefNum = wd;
    err = PBHGetVInfoSync(&hpb);
    line("tree: HGetVInfo WD err=%d files=%d sig=%04X fsid=%04X", err, hpb.volumeParam.ioVNmFls,
         (unsigned)hpb.volumeParam.ioVSigWord, (unsigned)hpb.volumeParam.ioVFSID);
    check(err == noErr && hpb.volumeParam.ioVNmFls == 3 &&
              hpb.volumeParam.ioVSigWord == 0x4244 && hpb.volumeParam.ioVFSID == kMambaFSID,
          "tree GetVolInfo on a WD (valence)", err);

    err = flat_file_info(wd, kSummerLower, &pb);
    check(err == noErr && pb.fileParam.ioFlLgLen == 23,
          "tree case-insensitive MacRoman name through WD", err);
    err = flat_file_info(wd, ":Sous-dossier:Gros fichier", &pb);
    err2 = flat_file_info(wd, "::Lisez-moi", &pb);
    check(err == noErr && err2 == noErr && pb.fileParam.ioFlLgLen == kMambaWitnessSize,
          "tree relative and parent paths through WD", err ? err : err2);
}

/* Default volume set to the WD: ioVRefNum 0 goes through the default WDCB. */
static void test_default_volume(short wd)
{
    static const char content[] = "\x83t\x8E \x88 Cupertino, 1987.\r";
    HParamBlockRec hpb;
    ParamBlockRec pb;
    unsigned char name[64], buf[100];
    short previous, refnum;
    long actual = 0;
    OSErr err, err2;

    memset(&hpb, 0, sizeof(hpb));
    PBGetVolSync((ParmBlkPtr)&hpb);
    previous = hpb.volumeParam.ioVRefNum;
    memset(&hpb, 0, sizeof(hpb));
    hpb.volumeParam.ioVRefNum = wd;
    err = PBSetVolSync((ParmBlkPtr)&hpb);
    memset(&pb, 0, sizeof(pb));
    c2p(name, kSummer);
    pb.ioParam.ioNamePtr = name;
    pb.ioParam.ioVRefNum = 0;
    pb.ioParam.ioPermssn = fsRdPerm;
    err2 = err ? err : PBOpenSync(&pb);
    refnum = pb.ioParam.ioRefNum;
    memset(buf, 0, sizeof(buf));
    if (err2 == noErr) {
        err2 = read_at(refnum, fsAtMark, 0, buf, sizeof(buf), &actual);
        FSClose(refnum);
    }
    memset(&hpb, 0, sizeof(hpb));
    hpb.volumeParam.ioVRefNum = previous;
    PBSetVolSync((ParmBlkPtr)&hpb);
    line("tree: SetVol WD err=%d, Open by default volume err=%d read=%ld", err, err2, actual);
    check(err == noErr && err2 == eofErr && actual == 23 && memcmp(buf, content, 23) == 0,
          "tree default volume on a WD", err ? err : err2);
}

/* Default directory after HSetVol, read back by HGetVol and GetVol. */
static int default_is(short vref, long dir, const char *volume_name)
{
    unsigned char name[64];
    short def, volume, def2;
    long current;

    if (get_default_folder(&def, &volume, &current) != noErr ||
        get_default_volume(&def2, name) != noErr)
        return 0;
    line("tree: HGetVol vref=%d volume=%d dir=%ld, GetVol vref=%d", def, volume, current, def2);
    return def == vref && volume == vref && current == dir && def2 == vref &&
           name[0] == strlen(volume_name) && memcmp(name + 1, volume_name, name[0]) == 0;
}

/* HSetVol (TFSVOL.a, SetDir): to the root, to a folder by name, to a folder
 * relative to a WD. DefVRefNum is always the volume's vRefNum; a relative
 * name with ioVRefNum 0 then opens in the folder. Errors leave the default
 * directory as it was. */
static void test_hsetvol(short vref, short wd)
{
    static const char content[] = "\x83t\x8E \x88 Cupertino, 1987.\r";
    SavedDefault saved;
    unsigned char buf[100];
    short refnum, def, volume;
    long actual = 0, dir;
    OSErr err, err2;
    int ok;

    save_default(&saved);
    err = set_default_folder(vref, 2, NULL);
    check(err == noErr && default_is(vref, 2, "Mamba"), "tree HSetVol to the root", err);

    err = set_default_folder(vref, 2, "Dossier");
    ok = err == noErr && default_is(vref, kRamDossierID, "Mamba");
    err2 = err ? err : open_data_fork(0, kSummer, fsRdPerm, &refnum);
    if (err2 == noErr) {
        err2 = read_at(refnum, fsAtMark, 0, buf, sizeof(buf), &actual);
        close_file(refnum);
    }
    line("tree: HSetVol Dossier err=%d, Open by relative name err=%d read=%ld", err, err2,
         actual);
    check(ok && err2 == eofErr && actual == 23 && memcmp(buf, content, 23) == 0,
          "tree HSetVol to a folder, file opened by relative name", err ? err : err2);

    err = set_default_folder(wd, 0, "Sous-dossier");
    check(err == noErr && default_is(vref, kRamSubfolderID, "Mamba"),
          "tree HSetVol relative to a WD gives the vRefNum", err);

    err = set_default_folder(vref, 2, kMambaWitnessName);
    err2 = set_default_folder(vref, 2, "Absent");
    get_default_folder(&def, &volume, &dir);
    line("tree: HSetVol file err=%d missing err=%d, dir=%ld", err, err2, dir);
    check(err == dirNFErr && err2 == fnfErr && dir == kRamSubfolderID,
          "tree HSetVol errors keep the default directory", err);
    restore_default(&saved);
}

/* Name limits and path errors, without truncation. */
static void test_path_errors(short vref)
{
    char too_long[40];
    CInfoPBRec cpb;
    OSErr err, err2, err3;

    err = catalog_info(vref, kRamDossierID, kMambaLongName, &cpb);
    strcpy(too_long, kMambaLongName);
    strcat(too_long, "s");                                  /* 32 bytes */
    err2 = catalog_info(vref, kRamDossierID, too_long, &cpb);
    check(err == noErr && err2 == bdNamErr, "tree 31-byte name, 32 refused", err ? err : err2);
    err = catalog_info(vref, 0, "Mamba:Lisez-moi:x", &cpb);
    err2 = catalog_info(vref, 0, "Mamba:Dossier:Absent", &cpb);
    err3 = catalog_info(vref, 0, "Mamba:Absent:x", &cpb);
    line("tree: errors file-as-folder=%d missing=%d missing-folder=%d", err, err2, err3);
    check(err == dirNFErr && err2 == fnfErr && err3 == dirNFErr, "tree path errors", err);
}

static int matches_big_file(const unsigned char *buf, long offset, long count)
{
    long j;

    for (j = 0; j < count && buf[j] == mamba_big_byte(offset + j); j++)
        ;
    return j == count;
}

/* Large file: read beyond 4 MB, then up to the end of file. */
static void test_large_file(short vref)
{
    unsigned char name[64], buf[300];
    HParamBlockRec hpb;
    long actual = 0;
    short refnum;
    OSErr err, err2 = noErr;
    int ok;

    memset(&hpb, 0, sizeof(hpb));
    c2p(name, "Gros fichier");
    hpb.ioParam.ioNamePtr = name;
    hpb.ioParam.ioVRefNum = vref;
    hpb.ioParam.ioPermssn = fsRdPerm;
    hpb.fileParam.ioDirID = kRamSubfolderID;
    err = PBHOpenSync(&hpb);
    refnum = hpb.ioParam.ioRefNum;
    ok = err == noErr;
    if (ok) {
        err = read_at(refnum, fsFromStart, 6000000L, buf, 256, NULL);
        ok = err == noErr && matches_big_file(buf, 6000000L, 256);
        err2 = read_at(refnum, fsFromLEOF, -100, buf, 300, &actual);
        ok = ok && err2 == eofErr && actual == 100 &&
             matches_big_file(buf, kMambaBigSize - 100, 100);
        FSClose(refnum);
    }
    line("tree: large file err=%d end=%d read=%ld", err, err2, actual);
    check(ok, "tree large file beyond 4 MB", err);
}

/* CloseWD releases the WDCB: the WD refnum is no longer valid. */
static void test_close_working_directory(short wd)
{
    WDPBRec wpb;
    OSErr err, err2;

    memset(&wpb, 0, sizeof(wpb));
    wpb.ioVRefNum = wd;
    err = PBCloseWDSync(&wpb);
    memset(&wpb, 0, sizeof(wpb));
    wpb.ioVRefNum = wd;
    err2 = PBGetWDInfoSync(&wpb);
    line("tree: CloseWD err=%d then GetWDInfo err=%d", err, err2);
    check(err == noErr && err2 != noErr, "tree CloseWD releases the WDCB", err);
}

void test_ram_tree(short vref)
{
    short wd;

    test_paths(vref);
    test_enumeration(vref);
    wd = test_working_directory(vref);
    test_calls_through_working_directory(wd);
    test_default_volume(wd);
    test_hsetvol(vref, wd);
    test_path_errors(vref);
    test_large_file(vref);
    test_close_working_directory(wd);
}
