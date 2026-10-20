/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * SMB volume (vRefNum -78) served by the resident client of the extension,
 * through ordinary File Manager and Resource Manager calls, on the "temoin"
 * share of the bench (scripts/network-bench.sh).
 */
#include <Files.h>
#include <OSUtils.h>
#include <Resources.h>

#include <string.h>

#include "driver_client.h"
#include "file_helpers.h"
#include "read_semantics.h"
#include "test_report.h"
#include "tests.h"

enum { kSmbVRefNum = -78 };
#define kWitnessCksum 1434117245UL                  /* cksum of temoin-64k.txt */
#define kResourceText "Ressource temoin Mamba"      /* 'STR ' 128 of Avec-ressources */

static void test_root_listing(void)
{
    char text[64];
    unsigned char name[64];
    HParamBlockRec hpb;
    CInfoPBRec cpb;
    OSErr err;
    short i;
    int found = 0;

    memset(&hpb, 0, sizeof(hpb));
    hpb.volumeParam.ioNamePtr = name;
    hpb.volumeParam.ioVRefNum = kSmbVRefNum;
    err = PBHGetVInfoSync(&hpb);
    p2c(text, name, sizeof(text));
    line("smb volume: HGetVInfo err=%d name=%s files=%d folders=%ld sig=%04X atrb=%04X", err,
         text, hpb.volumeParam.ioVNmFls, (long)hpb.volumeParam.ioVDirCnt,
         (unsigned)hpb.volumeParam.ioVSigWord, (unsigned)hpb.volumeParam.ioVAtrb);
    for (i = 1; i <= 16; i++) {
        int folder;

        memset(&cpb, 0, sizeof(cpb));
        name[0] = 0;
        cpb.hFileInfo.ioNamePtr = name;
        cpb.hFileInfo.ioVRefNum = kSmbVRefNum;
        cpb.hFileInfo.ioFDirIndex = i;
        cpb.hFileInfo.ioDirID = 2;
        if ((err = PBGetCatInfoSync(&cpb)) != noErr)
            break;
        p2c(text, name, sizeof(text));
        folder = (cpb.hFileInfo.ioFlAttrib & kAttribDirectory) != 0;
        line("smb volume: %d %s %s %ld bytes type %.4s", i, text, folder ? "folder" : "file",
             folder ? 0L : cpb.hFileInfo.ioFlLgLen, (char *)&cpb.hFileInfo.ioFlFndrInfo.fdType);
        if (strcmp(text, "temoin-64k.txt") == 0)
            found = 1;
    }
    check(found && err == fnfErr, "smb volume: root listing", err);
}

/* Returns the dirID of Dossier-200, 0 if missing. */
static long test_large_folder(void)
{
    CInfoPBRec cpb;
    OSErr err = catalog_info(kSmbVRefNum, 0, "temoin:Dossier-200", &cpb);

    line("smb volume: Dossier-200 err=%d valence=%d", err, cpb.dirInfo.ioDrNmFls);
    check(err == noErr && (cpb.dirInfo.ioFlAttrib & kAttribDirectory) &&
              cpb.dirInfo.ioDrNmFls == 200,
          "smb volume: folder of 200 entries", err);
    return err == noErr ? cpb.dirInfo.ioDrDirID : 0;
}

/* Working directory on Dossier-200, reused for the same procID; valence
 * and names relative to it; CloseWD. */
static void test_working_directory(long dir)
{
    unsigned char name[64];
    WDPBRec wpb;
    HParamBlockRec hpb;
    ParamBlockRec fpb;
    short wd, wd2;
    OSErr err, err2;

    memset(&wpb, 0, sizeof(wpb));
    c2p(name, "Dossier-200");
    wpb.ioNamePtr = name;
    wpb.ioVRefNum = kSmbVRefNum;
    wpb.ioWDProcID = 'MMBT';
    wpb.ioWDDirID = 2;
    err = PBOpenWDSync(&wpb);
    wd = wpb.ioVRefNum;
    memset(&wpb, 0, sizeof(wpb));
    wpb.ioVRefNum = kSmbVRefNum;
    wpb.ioWDProcID = 'MMBT';
    wpb.ioWDDirID = dir;
    err2 = PBOpenWDSync(&wpb);
    wd2 = wpb.ioVRefNum;
    memset(&wpb, 0, sizeof(wpb));
    wpb.ioVRefNum = wd;
    err2 = err2 ? err2 : PBGetWDInfoSync(&wpb);
    line("smb volume: OpenWD err=%d wd=%d reused=%d GetWDInfo err=%d vref=%d dir=%ld", err, wd,
         wd2, err2, wpb.ioWDVRefNum, wpb.ioWDDirID);
    check(err == noErr && err2 == noErr && wd <= -4096 && wd2 == wd &&
              wpb.ioWDVRefNum == kSmbVRefNum && wpb.ioWDDirID == dir,
          "smb volume: OpenWD, reuse, GetWDInfo", err);

    memset(&hpb, 0, sizeof(hpb));
    hpb.volumeParam.ioVRefNum = wd;
    err = PBHGetVInfoSync(&hpb);
    err2 = flat_file_info(wd, "Fichier-150.txt", &fpb);
    line("smb volume: HGetVInfo WD err=%d files=%d, GetFInfo through the WD err=%d size=%ld",
         err, hpb.volumeParam.ioVNmFls, err2, fpb.fileParam.ioFlLgLen);
    check(err == noErr && hpb.volumeParam.ioVNmFls == 200 && err2 == noErr &&
              fpb.fileParam.ioFlLgLen == 12,
          "smb volume: valence and name relative to the WD", err2);

    memset(&wpb, 0, sizeof(wpb));
    wpb.ioVRefNum = wd;
    err = PBCloseWDSync(&wpb);
    memset(&wpb, 0, sizeof(wpb));
    wpb.ioVRefNum = wd;
    err2 = PBGetWDInfoSync(&wpb);
    check(err == noErr && err2 != noErr, "smb volume: CloseWD releases the WDCB", err);
}

/* Default directory after HSetVol, read back by HGetVol and GetVol. */
static int default_is(long dir)
{
    unsigned char name[64];
    short def, volume, def2;
    long current;

    if (get_default_folder(&def, &volume, &current) != noErr ||
        get_default_volume(&def2, name) != noErr)
        return 0;
    line("smb volume: HGetVol vref=%d volume=%d dir=%ld, GetVol vref=%d", def, volume,
         current, def2);
    return def == kSmbVRefNum && volume == kSmbVRefNum && current == dir &&
           def2 == kSmbVRefNum && name[0] == 6 && memcmp(name + 1, "temoin", 6) == 0;
}

/* HSetVol (TFSVOL.a, SetDir), as the Finder calls it when it launches an
 * application from the share: to the root, to Dossier-200 by name and by
 * dirID; a relative name with ioVRefNum 0 then opens in the folder. */
static void test_hsetvol(long dir)
{
    SavedDefault saved;
    char buf[32];
    short refnum;
    long actual = 0;
    OSErr err, err2;
    int ok;

    save_default(&saved);
    err = set_default_folder(kSmbVRefNum, 2, NULL);
    check(err == noErr && default_is(2), "smb volume: HSetVol to the root", err);

    err = set_default_folder(kSmbVRefNum, 2, "Dossier-200");
    ok = err == noErr && default_is(dir);
    err2 = set_default_folder(kSmbVRefNum, dir, NULL);
    ok = ok && err2 == noErr && default_is(dir);
    err2 = err2 ? err2 : open_data_fork(0, "Fichier-150.txt", fsRdPerm, &refnum);
    if (err2 == noErr) {
        err2 = read_at(refnum, fsAtMark, 0, buf, sizeof(buf), &actual);
        close_file(refnum);
    }
    line("smb volume: HSetVol Dossier-200 err=%d, Open by relative name err=%d read=%ld", err,
         err2, actual);
    check(ok && err2 == eofErr && actual == 12 && memcmp(buf, "Fichier 150\r", 12) == 0,
          "smb volume: HSetVol to a folder, file opened by relative name", err ? err : err2);

    err = set_default_folder(kSmbVRefNum, 2, "temoin-64k.txt");
    check(err == dirNFErr && default_is(dir), "smb volume: HSetVol on a file refused", err);
    restore_default(&saved);
}

/* Finder Info from the AFP_AfpInfo stream, on a file without extension;
 * else the type from the extension. */
static void test_file_types(void)
{
    CInfoPBRec cpb, sit, jpg;
    FInfo *info = &cpb.hFileInfo.ioFlFndrInfo, *sit_info, *jpg_info;
    OSErr err = catalog_info(kSmbVRefNum, 0, "temoin:Avec-ressources", &cpb), e1, e2;

    line("smb volume: Avec-ressources err=%d type %.4s creator %.4s resources %ld bytes", err,
         (char *)&info->fdType, (char *)&info->fdCreator, cpb.hFileInfo.ioFlRLgLen);
    check(err == noErr && info->fdType == 'TEXT' && info->fdCreator == 'ttxt',
          "smb volume: Finder Info read from AFP_AfpInfo", err);

    e1 = catalog_info(kSmbVRefNum, 0, "temoin:Archive.sit", &sit);
    e2 = catalog_info(kSmbVRefNum, 0, "temoin:PHOTO.JPG", &jpg);
    sit_info = &sit.hFileInfo.ioFlFndrInfo;
    jpg_info = &jpg.hFileInfo.ioFlFndrInfo;
    line("smb volume: without Finder Info, Archive.sit %.4s/%.4s, PHOTO.JPG %.4s/%.4s",
         (char *)&sit_info->fdType, (char *)&sit_info->fdCreator, (char *)&jpg_info->fdType,
         (char *)&jpg_info->fdCreator);
    check(e1 == noErr && e2 == noErr && sit_info->fdType == 'SIT!' &&
              sit_info->fdCreator == 'SITx' && jpg_info->fdType == 'JPEG' &&
              jpg_info->fdCreator == 'ogle',
          "smb volume: type from the extension (Basilisk II table)", e1 ? e1 : e2);
}

/* Resource fork from the AFP_Resource stream, by the File Manager then the
 * Resource Manager. */
static void test_resource_fork(void)
{
    static unsigned char buf[400];
    unsigned char name[64];
    CInfoPBRec cpb;
    long count = sizeof(buf);
    short refnum = 0, file;
    Handle h;
    OSErr err, err2;

    catalog_info(kSmbVRefNum, 0, "temoin:Avec-ressources", &cpb);
    err = open_resource_fork(kSmbVRefNum, "temoin:Avec-ressources", fsRdPerm, &refnum);
    if (err == noErr) {
        err = FSRead(refnum, &count, buf);
        FSClose(refnum);
    }
    check((err == noErr || err == eofErr) && cpb.hFileInfo.ioFlRLgLen == 333 && count == 333 &&
              buf[3] == 0 && buf[2] == 1 && memcmp(buf + 261, kResourceText, 22) == 0,
          "smb volume: resource fork read from AFP_Resource", err);

    c2p(name, "Avec-ressources");
    file = OpenRFPerm(name, kSmbVRefNum, fsRdPerm);
    err = ResError();
    h = file != -1 ? Get1Resource('STR ', 128) : NULL;
    err2 = ResError();
    if (h != NULL)
        p2c((char *)buf, (unsigned char *)*h, sizeof(buf));
    else
        buf[0] = 0;
    line("smb volume: Resource Manager OpenRFPerm err=%d STR 128 err=%d: %s", err, err2,
         (char *)buf);
    check(file != -1 && h != NULL && strcmp((char *)buf, kResourceText) == 0,
          "smb volume: resource read by the Resource Manager", err2);
    if (file != -1)
        CloseResFile(file);
}

/* Full read checked by cksum, then a refused write. */
static void test_read_witness(void)
{
    static unsigned char buf[4096];
    unsigned long crc = 0;
    long total = 0, count, ticks = (long)TickCount();
    short refnum = 0;
    OSErr err = open_data_fork(kSmbVRefNum, "temoin:temoin-64k.txt", fsRdPerm, &refnum);

    while (err == noErr) {
        count = sizeof(buf);
        err = FSRead(refnum, &count, buf);
        crc = cksum_update(crc, buf, count);
        total += count;
    }
    crc = cksum_final(crc, (unsigned long)total);
    ticks = (long)TickCount() - ticks;
    line("smb volume: read temoin-64k.txt %ld bytes in %ld ticks, cksum %lu, end %d", total,
         ticks, crc, err);
    check(err == eofErr && total == 65536 && crc == kWitnessCksum,
          "smb volume: read through the File Manager (cksum)", err);
    if (refnum != 0) {
        long one = 1;

        err = FSWrite(refnum, &one, buf);
        check(err == wrPermErr || err == wPrErr, "smb volume: write refused", err);
        FSClose(refnum);
    }
}

/* The same file in a single FSRead, as a copy with a large buffer reads it:
 * the extension splits it into SMB2 READs sent together. */
static void test_read_whole(void)
{
    Ptr buf = NewPtr(65536);
    long count = 65536, ticks = (long)TickCount();
    unsigned long crc;
    short refnum = 0;
    OSErr err;

    if (buf == NULL) {
        check(0, "smb volume: whole file in one FSRead", memFullErr);
        return;
    }
    err = open_data_fork(kSmbVRefNum, "temoin:temoin-64k.txt", fsRdPerm, &refnum);
    if (err == noErr)
        err = FSRead(refnum, &count, buf);
    ticks = (long)TickCount() - ticks;
    crc = cksum_final(cksum_update(0, (unsigned char *)buf, count), (unsigned long)count);
    line("smb volume: one FSRead of 65536 bytes: %ld bytes in %ld ticks, cksum %lu, err %d",
         count, ticks, crc, err);
    check(err == noErr && count == 65536 && crc == kWitnessCksum,
          "smb volume: whole file in one FSRead (cksum)", err);
    if (refnum != 0)
        FSClose(refnum);
    DisposePtr(buf);
}

/* Read edge cases on the witness, which has the pattern of the RAM one. */
static void test_smb_read_semantics(void)
{
    short refnum = 0;
    OSErr err = open_data_fork(kSmbVRefNum, "temoin:temoin-64k.txt", fsRdPerm, &refnum);

    check(err == noErr, "smb volume: open for the read checks", err);
    if (err != noErr)
        return;
    test_read_semantics("smb volume", refnum);
    FSClose(refnum);
}

/* Files are not reported locked: the Finder would copy the lock with the
 * file. The volume stays read-only through its own lock. */
static void test_files_not_locked(void)
{
    CInfoPBRec cpb;
    OSErr err = catalog_info(kSmbVRefNum, 0, "temoin:Lisez-moi.txt", &cpb);

    line("smb volume: Lisez-moi.txt ioFlAttrib=%02X", (unsigned char)cpb.hFileInfo.ioFlAttrib);
    check(err == noErr && (cpb.hFileInfo.ioFlAttrib & 0x01) == 0,
          "smb volume: files not locked, so that copies are not", err);
}

/* Folder "Prive" (700, root): Samba refuses to list it to the account. It
 * stays in its parent's listing; named directly, it and its contents give
 * afpAccessDenied, never an empty folder. */
static void test_denied_folder(void)
{
    CInfoPBRec cpb;
    OSErr err = catalog_info(kSmbVRefNum, 0, "temoin:Prive", &cpb);
    OSErr err2 = catalog_info(kSmbVRefNum, 0, "temoin:Prive:Secret.txt", &cpb);

    line("smb volume: Prive err=%d, Prive:Secret.txt err=%d", err, err2);
    check(err == -5000 && err2 == -5000, "smb volume: folder refused by the server shown as denied",
          err);
}

/* Server names that HFS cannot hold as they are (folder "Noms" of the share):
 * decomposed accents are recomposed, ':' (U+F022 on the wire) becomes '/', and a name
 * that lost characters, is too long or collides gets '#' and its ID. Every
 * file stays visible and readable under its Macintosh name. */
static void test_name_mapping(void)
{
    static const char *const exact[2] = { "temoin:Noms:\x8Et\x8E.txt", "temoin:Noms:a/b.txt" };
    static unsigned char buf[16];
    char text[40], path[64];
    unsigned char name[64];
    CInfoPBRec cpb;
    OSErr err = noErr;
    int i, found = 0, mangled = 0, readable = 0, too_long = 0;
    short count;

    long dir;

    for (i = 0; i < 2; i++)
        found += catalog_info(kSmbVRefNum, 0, exact[i], &cpb) == noErr && cpb.hFileInfo.ioFlLgLen == 6;
    check(found == 2, "smb volume: NFD and ':' (U+F022 on the wire) names mapped without loss", noErr);
    err = catalog_info(kSmbVRefNum, 0, "temoin:Noms", &cpb);
    dir = cpb.dirInfo.ioDrDirID;
    for (count = 1; err == noErr && count <= 16; count++) {
        short refnum;
        long n = sizeof(buf);

        memset(&cpb, 0, sizeof(cpb));
        name[0] = 0;
        cpb.hFileInfo.ioNamePtr = name;
        cpb.hFileInfo.ioVRefNum = kSmbVRefNum;
        cpb.hFileInfo.ioFDirIndex = count;
        cpb.hFileInfo.ioDirID = dir;
        if ((err = PBGetCatInfoSync(&cpb)) != noErr)
            break;
        p2c(text, name, sizeof(text));
        line("smb volume: Noms %d \"%s\" (%d bytes)", count, text, name[0]);
        too_long += name[0] > 31;
        if (strchr(text, '#') == NULL)
            continue;
        mangled++;
        strcpy(path, "temoin:Noms:");
        strcat(path, text);
        if (open_data_fork(kSmbVRefNum, path, fsRdPerm, &refnum) == noErr) {
            err = FSRead(refnum, &n, buf);                 /* 6 bytes: eofErr expected */
            readable += (err == noErr || err == eofErr) && n == 6 && memcmp(buf, "Nom ", 4) == 0;
            err = noErr;
            FSClose(refnum);
        }
    }
    line("smb volume: Noms %d entries, %d with '#', %d of them read", count - 1, mangled, readable);
    check(count - 1 == 6 && err == fnfErr && too_long == 0 && mangled == 3 && readable == 3,
          "smb volume: long, non-MacRoman and colliding names shortened with their ID", err);
}

static void report_client_stats(void)
{
    const MambaSmbStats *st = mamba_smb_stats();

    if (st != NULL) {
        line("smb volume: %lu calls, %lu SMB requests, %lu bytes, read ahead %lu, longest wait "
             "%lu ticks, stack %lu/%lu, block peak %lu/%lu, names mangled %lu, overflows %lu",
             (unsigned long)st->calls, (unsigned long)st->requests, (unsigned long)st->bytes,
             (unsigned long)st->cached, (unsigned long)st->max_ticks,
             (unsigned long)st->stack_used, (unsigned long)st->stack_size,
             (unsigned long)st->block_peak, (unsigned long)st->block_size,
             (unsigned long)st->mangled, (unsigned long)st->overflows);
        line("smb volume: Finder Info kept %lu, AAPL readdirattr %ld",
             (unsigned long)st->finder_infos, (long)st->aapl);
    }
    check(st != NULL && st->stack_used < st->stack_size, "smb volume: private stack large enough",
          noErr);
}

/* Eviction: the root, Dossier-200 and Dossier-400 exceed the 512 nodes. An
 * open file of Dossier-200 stays readable, and its files keep their ID when
 * the folder is listed again. */
static void test_eviction(void)
{
    static unsigned char text[16];
    const MambaSmbStats *st;
    CInfoPBRec cpb;
    long id_before, id_after, count = 12;
    short refnum = 0;
    OSErr e1, e2, e3, err;

    e1 = catalog_info(kSmbVRefNum, 0, "temoin:Dossier-200:Fichier-150.txt", &cpb);
    id_before = cpb.hFileInfo.ioDirID;
    e2 = open_data_fork(kSmbVRefNum, "temoin:Dossier-200:Fichier-1.txt", fsRdPerm, &refnum);
    e3 = catalog_info(kSmbVRefNum, 0, "temoin:Dossier-400", &cpb);
    line("smb volume: Dossier-400 err=%d valence=%d", e3, cpb.dirInfo.ioDrNmFls);
    st = mamba_smb_stats();
    check(e1 == noErr && e2 == noErr && e3 == noErr && cpb.dirInfo.ioDrNmFls == 400 &&
              st != NULL && st->evictions > 0,
          "smb volume: 609 entries for 512 nodes, eviction", e3);
    err = e2 == noErr ? FSRead(refnum, &count, text) : e2;
    check(err == noErr && count == 12 && memcmp(text, "Fichier 001\r", 12) == 0,
          "smb volume: open file kept during eviction", err);
    if (e2 == noErr)
        FSClose(refnum);
    e3 = catalog_info(kSmbVRefNum, 0, "temoin:Dossier-200", &cpb);
    e1 = catalog_info(kSmbVRefNum, 0, "temoin:Dossier-200:Fichier-150.txt", &cpb);
    id_after = cpb.hFileInfo.ioDirID;
    st = mamba_smb_stats();
    if (st != NULL)
        line("smb volume: Fichier-150 id %ld then %ld, evictions %lu, nodes forgotten %lu, "
             "collisions %lu, lazy valences %lu",
             id_before, id_after, (unsigned long)st->evictions, (unsigned long)st->evicted,
             (unsigned long)st->id_collisions, (unsigned long)st->lazy_valences);
    check(e1 == noErr && e3 == noErr && id_after == id_before,
          "smb volume: stable ID after eviction and new listing", e1);
}

/* Unmount: refused with a file open, then accepted; the volume leaves the
 * VCB queue and the libsmb2 block is given back. */
static void test_unmount(void)
{
    const MambaSmbStats *st;
    HParamBlockRec hpb;
    unsigned long before;
    short refnum;
    OSErr err, busy;

    err = open_data_fork(kSmbVRefNum, "temoin:Lisez-moi.txt", fsRdPerm, &refnum);
    busy = unmount_volume(kSmbVRefNum);
    check(err == noErr && busy == fBsyErr, "smb volume: unmount refused, file open", busy);
    if (err == noErr)
        FSClose(refnum);
    st = mamba_smb_stats();
    before = st != NULL ? st->block_used : 0;
    err = unmount_volume(kSmbVRefNum);
    memset(&hpb, 0, sizeof(hpb));
    hpb.volumeParam.ioVRefNum = kSmbVRefNum;
    check(err == noErr && PBHGetVInfoSync(&hpb) == nsvErr, "smb volume: unmount", err);
    st = mamba_smb_stats();
    if (st != NULL)
        line("smb volume: block in use %lu before unmount, %lu after", before,
             (unsigned long)st->block_used);
    check(st != NULL && st->block_used < before, "smb volume: unmount gives the block back", err);
}

void test_smb_volume(void)
{
    long dir;

    test_root_listing();
    dir = test_large_folder();
    test_working_directory(dir);
    test_hsetvol(dir);
    test_file_types();
    test_resource_fork();
    test_read_witness();
    test_read_whole();
    test_smb_read_semantics();
    test_denied_folder();
    test_files_not_locked();
    test_name_mapping();
    report_client_stats();
    test_eviction();
    test_unmount();
}

void test_resident_smb(uint32_t host, uint16_t port, const char *share, int run_volume_tests)
{
    OSErr mount = mamba_connect_share(host, port, share, "resident");
    const MambaSmbStats *st = mamba_smb_stats();

    check(mount != kConnectFailed, "resident: libsmb2 inside the extension, share connected",
          mount);
    if (st != NULL)
        line("resident: block after connection, peak %lu/%lu", (unsigned long)st->block_peak,
             (unsigned long)st->block_size);
    check(mount == noErr, "resident: SMB volume mounted", mount);
    if (mount == noErr && run_volume_tests) {
        test_smb_volume();
        test_smb_resilience(host, port);
        test_metadata_shares(host, port);
        test_share_list(host, port);
    }
}
