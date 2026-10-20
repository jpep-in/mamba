/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * _Read and _SetFPos edge cases, compared between HFS and Mamba's volumes
 * (read_semantics_tests.c).
 */
#ifndef MAMBA_READ_SEMANTICS_H
#define MAMBA_READ_SEMANTICS_H

#include <Files.h>

/* Checks on refnum, an open file holding the witness pattern from offset 0
 * (mamba_witness_byte) over at least 64 bytes; scope prefixes each line. */
void test_read_semantics(const char *scope, short refnum);

/* The same checks on a file written in the default folder of the boot disk,
 * then deleted: the reference behaviour of HFS under the running system. */
void test_hfs_read_semantics(void);

/* Creates path (replacing it) and writes size witness bytes to it; the file
 * stays open for writing in *refnum. */
OSErr write_witness_file(short vref, const char *path, long size, short *refnum);

#endif
