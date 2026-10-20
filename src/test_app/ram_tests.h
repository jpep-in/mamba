/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Tests of the RAM volume of the diagnostic profile (MambaTrace), run in
 * this order by test_ram_volume (ram_volume_tests.c). Its catalog is fixed:
 * root 2 holds Desktop, "Dossier" (20) and the witness file; "Dossier" holds
 * an accented name, a 31-byte name and "Sous-dossier" (22), which holds
 * "Gros fichier" (mamba_api.h).
 */
#ifndef MAMBA_RAM_TESTS_H
#define MAMBA_RAM_TESTS_H

#include "mamba_api.h"

enum { kRamDossierID = 20, kRamSubfolderID = 22 };

/* Paths, working directories, MacRoman names, limits, large file. */
void test_ram_tree(short vref);
/* Create, write, EOF, Read edge cases in allocation blocks, permissions,
 * rename, move, delete, disk full. */
void test_ram_writes(short vref);
/* Desktop resource fork, the witness file read to its end, and the Read
 * edge cases on the witness. */
void test_ram_reads(short vref, short witness_refnum);
/* Async calls with a deferred CmdDone; log may be NULL. */
void test_deferred_completion(short witness_refnum, const MambaTraceLog *log);
/* Eject, unmount, uninstall, and coexistence with other hooks. */
void test_ram_lifecycle(short vref, const MambaTraceLog *log);

#endif
