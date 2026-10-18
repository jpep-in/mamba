/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Host tests of the Macintosh file names (src/extension/mac_names.c).
 * Usage: tests/host/run.sh
 */
#include <stdio.h>
#include <string.h>

#include "mac_names.h"

static int failures;

static void pstr(unsigned char *out, const char *s)
{
    out[0] = (unsigned char)strlen(s);
    memcpy(out + 1, s, out[0]);
}

static void expect_name(const char *utf8, const char *mac, int replaced)
{
    unsigned char got[256];
    int r = mac_name_from_utf8(utf8, got);

    if (r != replaced || got[0] != strlen(mac) || memcmp(got + 1, mac, got[0]) != 0) {
        printf("FAIL convert \"%s\": expected \"%s\" (%d), got \"%.*s\" (%d)\n", utf8, mac, replaced,
               got[0], (const char *)got + 1, r);
        failures++;
    }
}

static void expect_mangled(const char *name, unsigned id, const char *mangled)
{
    unsigned char got[256];

    pstr(got, name);
    mac_name_mangle(got, id, kMacNameMax);
    if (got[0] != strlen(mangled) || memcmp(got + 1, mangled, got[0]) != 0 || got[0] > kMacNameMax) {
        printf("FAIL mangle \"%s\" #%X: expected \"%s\", got \"%.*s\"\n", name, id, mangled, got[0],
               (const char *)got + 1);
        failures++;
    }
}

static void expect_equal(const char *a, const char *b, int equal)
{
    unsigned char pa[256];

    pstr(pa, a);
    if (mac_names_equal(pa, (const unsigned char *)b, (int)strlen(b)) != equal) {
        printf("FAIL equal \"%s\" \"%s\": expected %d\n", a, b, equal);
        failures++;
    }
}

int main(void)
{
    expect_name("Lisez-moi.txt", "Lisez-moi.txt", 0);
    expect_name("\xC3\xA9t\xC3\xA9", "\x8Et\x8E", 0);                   /* été, NFC */
    expect_name("e\xCC\x81t\x65\xCC\x81", "\x8Et\x8E", 0);              /* été, NFD */
    expect_name("A\xCC\x8A" "B", "\x81" "B", 0);                        /* Å decomposed */
    expect_name("a:b", "a/b", 0);                                       /* ':' from Linux */
    expect_name("a\xEF\x80\xA2" "b", "a/b", 0);                         /* U+F022, SFM */
    expect_name("1\xEF\x80\xA1" "4.webp", "1*4.webp", 0);              /* U+F021, '*' */
    expect_name("\xEF\x80\xA0" "q\xEF\x80\xA5" "\xEF\x80\xA7", "\"q?|", 0); /* U+F020, F025, F027 */
    expect_name("\xC5\x93uvre \xE2\x80\x93 \xE2\x84\xA2", "\xCFuvre \xD0 \xAA", 0); /* œ – ™ */
    expect_name("\xC2\xA4", "\xDB", 0);                                 /* System 6 currency */
    expect_name("\xE6\x97\xA5\xE6\x9C\xAC.txt", "??.txt", 1);           /* 日本.txt */
    expect_name("\xF0\x9F\x90\x8D snake", "? snake", 1);                /* emoji */
    expect_name("Y\xCC\x81", "Y", 1);                                   /* Ý absent from MacRoman */
    expect_name("tab\there", "tab?here", 1);
    expect_name("bad\xC3", "bad?", 1);                                  /* truncated sequence */
    expect_name("", "?", 1);

    expect_mangled("Un nom de fichier vraiment trop long.txt", 0x4A2F,
                   "Un nom de fichier vrai#4A2F.txt");
    expect_mangled("Sans extension mais beaucoup trop longue", 0x40000001,
                   "Sans extension mais be#40000001");
    expect_mangled("??.txt", 0x12, "??#12.txt");
    expect_mangled("archive.tar.gzipped", 0x7, "archive.tar.gzipped#7");  /* extension too long */
    expect_mangled(".profile", 0xAB, ".profile#AB");                    /* leading dot */

    expect_equal("Lisez-moi", "LISEZ-MOI", 1);
    expect_equal("\x8Et\x8E", "\x83T\x83", 1);                          /* été / ÉTÉ */
    expect_equal("\x8Et\x8E", "ete", 0);                                /* accents significant */
    expect_equal("a", "ab", 0);

    printf("mac names: %d failure(s)\n", failures);
    return failures != 0;
}
