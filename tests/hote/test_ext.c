/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Tests sur l'hôte de la table d'extensions (src/mambatrace/MambaExt.c).
 * Usage : tests/hote/run.sh
 */
#include <stdio.h>
#include <string.h>

#include "MambaExt.h"

static int failures;

static void expect(const char *name, const char *want)
{
    unsigned char got[9] = { 0 };
    int found = mamba_ext_type(name, got);

    if (want == NULL ? found : !found || memcmp(got, want, 8) != 0) {
        printf("ECHEC %s : attendu %s, obtenu %s\n", name, want ? want : "(aucun)",
               found ? (char *)got : "(aucun)");
        failures++;
    }
}

int main(void)
{
    expect("Lisez-moi.txt", "TEXTttxt");
    expect("PHOTO.JPG", "JPEGogle");                       /* casse ignorée */
    expect("photo.jpeg", "JPEGogle");
    expect("Archive.sit", "SIT!SITx");
    expect("Disque.dsk", "DDimddsk");
    expect("Image.img", "rohdddsk");
    expect("paquet.tar.gz", "GzipGzip");                   /* dernière extension */
    expect("source.C", "TEXTR*ch");
    expect("prog.cs", NULL);                               /* ni « .c » ni « .s » */
    expect("film.mov", "MooVTVOD");
    expect("doc.pdf", "PDF CARO");
    expect("README.md", "TEXTttxt");                       /* ajouts de Mamba */
    expect("package.JSON", "TEXTttxt");
    expect("READ.ME", "TEXTttxt");
    expect("Utilitaire.cpt", "PACTCPCT");
    expect("Systeme.image", "dImgdCpy");
    expect("Dessin.mac", "PNTGMPNT");
    expect("lib.a", NULL);                                 /* bibliothèque statique */
    expect("rapport.sitx", NULL);
    expect("Sans extension", NULL);
    expect(".txt", NULL);                                  /* nom réduit à l'extension */
    expect("", NULL);
    printf("table d'extensions : %d echec(s)\n", failures);
    return failures != 0;
}
