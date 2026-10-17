/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Host tests of the extension table (src/extension/file_types.c).
 * Usage: tests/host/run.sh
 */
#include <stdio.h>
#include <string.h>

#include "file_types.h"

static int failures;

static void expect(const char *name, const char *want)
{
    unsigned char got[9] = { 0 };
    int found = mamba_file_type(name, got);

    if (want == NULL ? found : !found || memcmp(got, want, 8) != 0) {
        printf("FAIL %s: expected %s, got %s\n", name, want ? want : "(none)",
               found ? (char *)got : "(none)");
        failures++;
    }
}

int main(void)
{
    expect("Lisez-moi.txt", "TEXTttxt");
    expect("PHOTO.JPG", "JPEGogle");                       /* case ignored */
    expect("photo.jpeg", "JPEGogle");
    expect("Archive.sit", "SIT!SITx");
    expect("Disque.dsk", "DDimddsk");
    expect("Image.img", "rohdddsk");
    expect("paquet.tar.gz", "GzipGzip");                   /* last extension */
    expect("source.C", "TEXTR*ch");
    expect("prog.cs", NULL);                               /* neither ".c" nor ".s" */
    expect("film.mov", "MooVTVOD");
    expect("doc.pdf", "PDF CARO");
    expect("README.md", "TEXTttxt");                       /* Mamba additions */
    expect("package.JSON", "TEXTttxt");
    expect("READ.ME", "TEXTttxt");
    expect("Utilitaire.cpt", "PACTCPCT");
    expect("Systeme.image", "dImgdCpy");
    expect("Dessin.mac", "PNTGMPNT");
    expect("lib.a", NULL);                                 /* static library */
    expect("rapport.sitx", NULL);
    expect("Sans extension", NULL);
    expect(".txt", NULL);                                  /* name reduced to the extension */
    expect("", NULL);
    printf("extension table: %d failure(s)\n", failures);
    return failures != 0;
}
