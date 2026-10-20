/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Writes into the RAM allocation blocks of MambaTrace. Every file created is
 * deleted at the end: the free space must come back exactly.
 */
#include <Files.h>

#include <string.h>

#include "file_helpers.h"
#include "ram_tests.h"
#include "read_semantics.h"
#include "test_report.h"

#define kNote "Mamba:Essais:Note"
#define kRenamedNote "Notes \x8Et\x8E"          /* accented */

static unsigned char gPattern[3000];

static unsigned char pattern_byte(long i) { return (unsigned char)(i * 7 + 3); }

static int matches_pattern(const unsigned char *buf, long offset, long count)
{
    long j;

    for (j = 0; j < count && buf[j] == pattern_byte(offset + j); j++)
        ;
    return j == count;
}

static void test_create(short vref, long *folder)
{
    HParamBlockRec hpb;
    OSErr err, err2, err3;

    err = create_file(vref, "Mamba:Brouillon");
    err2 = create_file(vref, "Mamba:brouillon");
    err3 = create_file(vref, "Mamba:" kMambaLongName "s");      /* 32 bytes */
    line("write: Create err=%d duplicate=%d 32 bytes=%d", err, err2, err3);
    check(err == noErr && err2 == dupFNErr && err3 == bdNamErr,
          "write Create, duplicate, name too long", err);

    err = create_folder(vref, "Mamba:Essais", folder);
    err2 = create_file(vref, kNote);
    file_info(vref, kNote, &hpb);
    hpb.fileParam.ioFlFndrInfo.fdType = 'TEXT';
    hpb.fileParam.ioFlFndrInfo.fdCreator = 'ttxt';
    hpb.fileParam.ioDirID = 0;
    err3 = PBHSetFInfoSync(&hpb);
    file_info(vref, kNote, &hpb);
    line("write: DirCreate err=%d dirID=%ld, Create err=%d, SetFInfo err=%d", err, *folder,
         err2, err3);
    check(err == noErr && *folder >= 100 && err2 == noErr && err3 == noErr &&
              hpb.fileParam.ioFlFndrInfo.fdType == 'TEXT' && hpb.fileParam.ioFlLgLen == 0,
          "write DirCreate, Create, SetFileInfo", err ? err : err2 ? err2 : err3);
}

/* 3,000 bytes over several blocks, read back by a second access path; a
 * second writer is refused. Returns the writer's refnum. */
static short test_write_and_share(short vref)
{
    unsigned char buf[100];
    long actual = 0, eof = 0, i;
    short writer, other, reader;
    OSErr err, err2, err3;
    int second_writer_refused;

    for (i = 0; i < (long)sizeof(gPattern); i++)
        gPattern[i] = pattern_byte(i);
    err = open_data_fork(vref, kNote, fsRdWrPerm, &writer);
    err2 = err ? err : write_at(writer, fsFromStart, 0, gPattern, sizeof(gPattern), &actual);
    err3 = open_data_fork(vref, kNote, fsRdWrPerm, &other);
    second_writer_refused = err3 == opWrErr && other == writer;
    err3 = open_data_fork(vref, kNote, fsRdPerm, &reader);
    second_writer_refused = second_writer_refused && err3 == noErr && reader != writer;
    memset(buf, 0, sizeof(buf));
    read_at(reader, fsFromStart, 1000, buf, 100, NULL);
    get_eof(reader, &eof);
    line("write: Write err=%d %ld bytes, second writer refused=%d, reader eof=%ld", err2, actual,
         second_writer_refused, eof);
    check(err == noErr && err2 == noErr && actual == 3000 && second_writer_refused &&
              eof == 3000 && matches_pattern(buf, 1000, 100),
          "write Write, opWrErr, read back through a second path", err ? err : err2);
    err = write_at(reader, fsFromStart, 0, buf, 1, NULL);
    check(err == wrPermErr, "write refused on a read-only path", err);
    close_file(reader);
    return writer;
}

/* SetEOF shortens, then extends with zeros; Allocate reserves blocks. */
static void test_eof_and_allocate(short refnum)
{
    static unsigned char buf[200];
    ParamBlockRec pb;
    long eof = 0, actual = 0, i;
    OSErr err, err2;
    int ok;

    err = set_eof(refnum, 1200);
    get_eof(refnum, &eof);
    err2 = read_at(refnum, fsFromStart, 1100, buf, 200, &actual);
    ok = err == noErr && eof == 1200 && err2 == eofErr && actual == 100;
    err = set_eof(refnum, 5000);
    memset(buf, 0xFF, sizeof(buf));
    read_at(refnum, fsFromStart, 1190, buf, 20, NULL);
    for (i = 10; i < 20 && buf[i] == 0; i++)
        ;
    ok = ok && err == noErr && matches_pattern(buf, 1190, 10) && i == 20;
    memset(&pb, 0, sizeof(pb));
    pb.ioParam.ioRefNum = refnum;
    pb.ioParam.ioReqCount = 2048;
    err = PBAllocateSync(&pb);
    actual = pb.ioParam.ioActCount;
    get_eof(refnum, &eof);
    line("write: SetEOF 1200 then 5000, zeros=%d, Allocate err=%d %ld bytes, eof=%ld", i == 20,
         err, actual, eof);
    check(ok && err == noErr && actual >= 2048 && eof == 5000, "write SetEOF and Allocate", err);
}

/* After Allocate, a write at the start of the fork must not free the next
 * blocks (defect seen with the Finder's Desktop map). */
static void test_write_after_allocate(short refnum)
{
    unsigned char buf[100];
    OSErr err;

    write_at(refnum, fsFromStart, 4096, gPattern, 100, NULL);
    write_at(refnum, fsFromStart, 0, gPattern, 16, NULL);
    memset(buf, 0, sizeof(buf));
    err = read_at(refnum, fsFromStart, 4096, buf, 100, NULL);
    check(err == noErr && matches_pattern(buf, 0, 100),
          "write at the start after Allocate, following data intact", err);
}

static void test_resource_fork(short vref)
{
    HParamBlockRec hpb;
    long actual = 0;
    short refnum;
    OSErr err, err2;

    err = open_resource_fork(vref, kNote, fsRdWrPerm, &refnum);
    err2 = err ? err : write_at(refnum, fsFromStart, 0, gPattern, 600, &actual);
    close_file(refnum);
    file_info(vref, kNote, &hpb);
    check(err == noErr && err2 == noErr && hpb.fileParam.ioFlLgLen == 5000 &&
              hpb.fileParam.ioFlRLgLen == 600,
          "write resource fork", err ? err : err2);
}

/* Rename (accented name), move, refusals on the fixed nodes. */
static void test_rename_and_move(short vref, long folder)
{
    HParamBlockRec hpb;
    CInfoPBRec cpb;
    OSErr err, err2, err3, into_itself, fixed_move, fixed_rename;

    err = rename_path(vref, kNote, kRenamedNote);
    err2 = file_info(vref, kNote, &hpb);
    err3 = file_info(vref, "Mamba:Essais:notes \x8Et\x8E", &hpb);
    check(err == noErr && err2 == fnfErr && err3 == noErr && hpb.fileParam.ioFlLgLen == 5000,
          "write Rename (accented name)", err ? err : err3);
    err = move_path(vref, "Mamba:Essais:" kRenamedNote, kRamDossierID);
    err2 = catalog_info(vref, 0, "Mamba:Dossier:" kRenamedNote, &cpb);
    into_itself = move_path(vref, "Mamba:Essais", folder);
    fixed_move = move_path(vref, "Mamba:Dossier", folder);
    fixed_rename = rename_path(vref, "Mamba:Lisez-moi", "Autre");
    line("write: CatMove err=%d parent=%ld, into itself=%d, fixed=%d, Rename fixed=%d", err,
         cpb.hFileInfo.ioFlParID, into_itself, fixed_move, fixed_rename);
    check(err == noErr && err2 == noErr && cpb.hFileInfo.ioFlParID == kRamDossierID &&
              into_itself == badMovErr && fixed_move == fLckdErr && fixed_rename == fLckdErr,
          "write CatMove and refusals on the fixed nodes", err);
}

/* Lock of a created file, then refused deletions. */
static void test_lock_and_delete_refusals(short vref)
{
    short refnum;
    OSErr err, err2, err3, err4;

    err = lock_file(vref, "Mamba:Brouillon");
    err2 = open_data_fork(vref, "Mamba:Brouillon", fsRdWrPerm, &refnum);
    err3 = delete_path(vref, "Mamba:Brouillon");
    err4 = unlock_file(vref, "Mamba:Brouillon");
    check(err == noErr && err2 == permErr && err3 == fLckdErr && err4 == noErr,
          "write SetFilLock, RstFilLock", err ? err : err2);
    create_file(vref, "Mamba:Essais:Reste");
    err = delete_path(vref, "Mamba:Essais");
    open_data_fork(vref, "Mamba:Essais:Reste", fsRdWrPerm, &refnum);
    err2 = delete_path(vref, "Mamba:Essais:Reste");
    close_file(refnum);
    err3 = delete_path(vref, "Mamba:Lisez-moi");
    line("write: Delete non-empty folder=%d, open file=%d, fixed=%d", err, err2, err3);
    check(err == fBsyErr && err2 == fBsyErr && err3 == fLckdErr, "write Delete refusals", err);
}

/* Disk full: write until refused, without silent truncation. */
static void test_disk_full(short vref)
{
    long total = 0, actual = 0, eof = 0, before;
    short refnum;
    OSErr err;

    create_file(vref, "Mamba:Plein");
    open_data_fork(vref, "Mamba:Plein", fsRdWrPerm, &refnum);
    before = volume_free_bytes(vref);
    do {
        err = write_at(refnum, fsAtMark, 0, gPattern, sizeof(gPattern), &actual);
        total += actual;
    } while (err == noErr && total < 200000L);
    get_eof(refnum, &eof);
    line("write: disk full err=%d written=%ld free before=%ld after=%ld eof=%ld", err, total,
         before, volume_free_bytes(vref), eof);
    check(err == dskFulErr && total == before && volume_free_bytes(vref) == 0 && eof == total,
          "write disk full (dskFulErr)", err);
    close_file(refnum);
}

static void test_cleanup(short vref, long initial_free)
{
    OSErr err = delete_path(vref, "Mamba:Plein");
    OSErr err2 = delete_path(vref, "Mamba:Essais:Reste");
    OSErr err3 = delete_path(vref, "Mamba:Essais");
    OSErr err4 = delete_path(vref, "Mamba:Dossier:" kRenamedNote);
    OSErr err5 = delete_path(vref, "Mamba:Brouillon");

    line("write: cleanup %d %d %d %d %d, free=%ld", err, err2, err3, err4, err5,
         volume_free_bytes(vref));
    check(err == noErr && err2 == noErr && err3 == noErr && err4 == noErr && err5 == noErr &&
              volume_free_bytes(vref) == initial_free,
          "write Delete and space returned", err);
}

static void test_rename_volume(short vref)
{
    HParamBlockRec hpb;
    unsigned char name[32];
    OSErr err, err2;
    int renamed;

    err = rename_path(vref, "Mamba:", "Serpent");
    memset(&hpb, 0, sizeof(hpb));
    hpb.volumeParam.ioNamePtr = name;
    hpb.volumeParam.ioVRefNum = vref;
    PBHGetVInfoSync(&hpb);
    renamed = name[0] == 7 && memcmp(name + 1, "Serpent", 7) == 0;
    err2 = rename_path(vref, "Serpent:", "Mamba");
    check(err == noErr && renamed && err2 == noErr, "write Rename of the volume",
          err ? err : err2);
}

/* Software lock by SetVolInfo (bit 15 of ioVAtrb). As with HFS, the File
 * Manager then refuses every SetVolInfo (CVFlgs before the call reaches the
 * external file system): the lock lasts until the next mount. */
static void test_software_lock(short vref)
{
    HParamBlockRec hpb;
    OSErr err, err2, err3;

    memset(&hpb, 0, sizeof(hpb));
    hpb.volumeParam.ioVRefNum = vref;
    PBHGetVInfoSync(&hpb);
    hpb.volumeParam.ioNamePtr = NULL;
    hpb.volumeParam.ioVAtrb |= 0x8000;
    err = PBSetVInfoSync(&hpb);
    err2 = create_file(vref, "Mamba:Verrou");
    hpb.volumeParam.ioVAtrb &= 0x7FFF;
    err3 = PBSetVInfoSync(&hpb);
    line("write: SetVolInfo lock err=%d, Create=%d, unlock=%d", err, err2, err3);
    check(err == noErr && err2 == vLckdErr && err3 == vLckdErr,
          "write software lock by SetVolInfo (kept until mount)", err ? err : err2);
}

/* Read edge cases on a file held in allocation blocks (the witness file is
 * computed); before the software lock, which lasts until the next mount. */
static void test_read_semantics_in_blocks(short vref)
{
    static const char kPath[] = "Lignes";
    short refnum = 0;
    OSErr err = write_witness_file(vref, kPath, kMambaWitnessSize, &refnum);

    check(err == noErr, "write: file written for the read checks", err);
    if (err == noErr)
        test_read_semantics("RAM blocks", refnum);
    if (refnum != 0)
        close_file(refnum);
    delete_path(vref, kPath);
}

void test_ram_writes(short vref)
{
    long initial_free = volume_free_bytes(vref), folder = 0;
    short writer;

    line("write: %ld bytes free", initial_free);
    check(initial_free > 60000L, "write free space reported", 0);
    test_create(vref, &folder);
    writer = test_write_and_share(vref);
    test_eof_and_allocate(writer);
    test_write_after_allocate(writer);
    close_file(writer);
    test_resource_fork(vref);
    test_read_semantics_in_blocks(vref);
    test_rename_and_move(vref, folder);
    test_lock_and_delete_refusals(vref);
    test_disk_full(vref);
    test_cleanup(vref, initial_free);
    test_rename_volume(vref);
    test_software_lock(vref);
}
