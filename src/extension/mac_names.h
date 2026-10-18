/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Macintosh file names: conversion from the UTF-8 names of a server,
 * shortening with an identifier, and comparison as HFS does it (case
 * ignored, accents significant). Pure code, tested on the host
 * (tests/host/test_mac_names.c).
 */
#ifndef MAMBA_MAC_NAMES_H
#define MAMBA_MAC_NAMES_H

#include <stdint.h>

enum { kMacNameMax = 31 };

/* Converts a UTF-8 name to MacRoman into out, a Pascal string of up to 255
 * bytes. Decomposed sequences (NFD) are recomposed; ':' and U+F022 (SFM)
 * become '/'; any other character absent from MacRoman, or a control
 * character, becomes '?'. Returns 1 if a character had to be replaced, so
 * that the name no longer identifies the file on its own, 0 otherwise. */
int mac_name_from_utf8(const char *utf8, unsigned char *out);

/* Shortens a Pascal name to at most max bytes by inserting '#' and the
 * identifier in upper-case hexadecimal before the extension, as Netatalk
 * does for its AFP 2 clients (etc/afpd/mangle.c): "prefix#4A2F.txt". The
 * extension, dot included, is kept when it has at most 5 bytes. */
void mac_name_mangle(unsigned char *name, uint32_t id, int max);

/* Case folding of the HFS comparison: ASCII and MacRoman accented letters. */
unsigned char mac_fold_case(unsigned char c);

/* 1 if the Pascal name pname equals the len bytes at s, case ignored. */
int mac_names_equal(const unsigned char *pname, const unsigned char *s, int len);

#endif
