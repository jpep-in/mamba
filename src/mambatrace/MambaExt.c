/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Type et créateur d'après l'extension (voir MambaExt.h).
 *
 * Table reprise telle quelle de Basilisk II, tableau e2t_translation de
 * BasiliskII/src/Unix/extfs_unix.cpp (Basilisk II (C) 1997-2008 Christian
 * Bauer, GPL-2.0-or-later), dépôt https://github.com/cebix/macemu, dernier
 * commit du fichier e1693eb92bcf13101f55da460b315fd48028c4ed (29 juillet
 * 2016). Mêmes entrées, dans le même ordre ; la première qui correspond
 * l'emporte. Seule différence : la comparaison ignore la casse ASCII
 * (Basilisk : strcmp), parce qu'un partage distant porte souvent « .JPG »
 * ou « .TXT ». Les entrées « .C » et « .S », que Basilisk distingue de
 * « .c » et « .s », sont gardées : elles donnent le même résultat.
 *
 * Ajouts de Mamba, consultés après la table de Basilisk II : formats texte
 * courants aujourd'hui, ouverts par TeachText (TEXT/ttxt), et quelques
 * formats Macintosh d'époque. TeachText s'arrête à 32 Ko de texte, et
 * aucune fin de ligne n'est convertie : un fichier en LF s'affiche sur une
 * seule ligne.
 */
#include <string.h>

#include "MambaExt.h"

typedef struct ExtType {
    const char *ext;
    char type_creator[9];              /* type puis créateur, 4 + 4 octets */
} ExtType;

static const ExtType kTable[] = {
    { ".Z",    "ZIVMLZIV" },
    { ".gz",   "GzipGzip" },
    { ".hqx",  "TEXTSITx" },
    { ".bin",  "TEXTSITx" },
    { ".pdf",  "PDF CARO" },
    { ".ps",   "TEXTttxt" },
    { ".sit",  "SIT!SITx" },
    { ".tar",  "TARFTAR " },
    { ".uu",   "TEXTSITx" },
    { ".uue",  "TEXTSITx" },
    { ".zip",  "ZIP ZIP " },
    { ".8svx", "8SVXSNDM" },
    { ".aifc", "AIFCTVOD" },
    { ".aiff", "AIFFTVOD" },
    { ".au",   "ULAWTVOD" },
    { ".mid",  "MIDITVOD" },
    { ".midi", "MIDITVOD" },
    { ".mp2",  "MPG TVOD" },
    { ".mp3",  "MPG TVOD" },
    { ".wav",  "WAVETVOD" },
    { ".bmp",  "BMPfogle" },
    { ".gif",  "GIFfogle" },
    { ".lbm",  "ILBMGKON" },
    { ".ilbm", "ILBMGKON" },
    { ".jpg",  "JPEGogle" },
    { ".jpeg", "JPEGogle" },
    { ".pict", "PICTogle" },
    { ".png",  "PNGfogle" },
    { ".sgi",  ".SGIogle" },
    { ".tga",  "TPICogle" },
    { ".tif",  "TIFFogle" },
    { ".tiff", "TIFFogle" },
    { ".htm",  "TEXTMOSS" },
    { ".html", "TEXTMOSS" },
    { ".txt",  "TEXTttxt" },
    { ".rtf",  "TEXTMSWD" },
    { ".c",    "TEXTR*ch" },
    { ".C",    "TEXTR*ch" },
    { ".cc",   "TEXTR*ch" },
    { ".cpp",  "TEXTR*ch" },
    { ".cxx",  "TEXTR*ch" },
    { ".h",    "TEXTR*ch" },
    { ".hh",   "TEXTR*ch" },
    { ".hpp",  "TEXTR*ch" },
    { ".hxx",  "TEXTR*ch" },
    { ".s",    "TEXTR*ch" },
    { ".S",    "TEXTR*ch" },
    { ".i",    "TEXTR*ch" },
    { ".mpg",  "MPEGTVOD" },
    { ".mpeg", "MPEGTVOD" },
    { ".mov",  "MooVTVOD" },
    { ".fli",  "FLI TVOD" },
    { ".avi",  "VfW TVOD" },
    { ".qxd",  "XDOCXPR3" },
    { ".hfv",  "DDimddsk" },
    { ".dsk",  "DDimddsk" },
    { ".img",  "rohdddsk" },
};

static const ExtType kMamba[] = {
    /* Texte */
    { ".md",       "TEXTttxt" },
    { ".markdown", "TEXTttxt" },
    { ".json",     "TEXTttxt" },
    { ".xml",      "TEXTttxt" },
    { ".csv",      "TEXTttxt" },
    { ".tsv",      "TEXTttxt" },
    { ".log",      "TEXTttxt" },
    { ".ini",      "TEXTttxt" },
    { ".cfg",      "TEXTttxt" },
    { ".conf",     "TEXTttxt" },
    { ".yml",      "TEXTttxt" },
    { ".yaml",     "TEXTttxt" },
    { ".toml",     "TEXTttxt" },
    { ".css",      "TEXTttxt" },
    { ".js",       "TEXTttxt" },
    { ".py",       "TEXTttxt" },
    { ".sh",       "TEXTttxt" },
    { ".pl",       "TEXTttxt" },
    { ".rb",       "TEXTttxt" },
    { ".java",     "TEXTttxt" },
    { ".pas",      "TEXTttxt" },
    { ".p",        "TEXTttxt" },
    { ".asm",      "TEXTttxt" },
    { ".r",        "TEXTttxt" },
    { ".bas",      "TEXTttxt" },
    { ".tex",      "TEXTttxt" },
    { ".diff",     "TEXTttxt" },
    { ".patch",    "TEXTttxt" },
    { ".nfo",      "TEXTttxt" },
    { ".me",       "TEXTttxt" },               /* READ.ME */
    { ".1st",      "TEXTttxt" },               /* README.1ST */
    /* Macintosh d'époque */
    { ".cpt",      "PACTCPCT" },               /* Compact Pro */
    { ".image",    "dImgdCpy" },               /* Disk Copy 4.2 */
    { ".dc42",     "dImgdCpy" },
    { ".mac",      "PNTGMPNT" },               /* MacPaint */
    { ".pntg",     "PNTGMPNT" },
    { ".pct",      "PICTogle" },
    { ".tgz",      "GzipGzip" },
};

/* Première entrée de table[0..n) qui termine name, ou NULL. */
static const ExtType *match(const ExtType *table, size_t n, const char *name, size_t len);

static unsigned char lower(unsigned char c)
{
    return c >= 'A' && c <= 'Z' ? (unsigned char)(c + 32) : c;
}

static const ExtType *match(const ExtType *table, size_t n, const char *name, size_t len)
{
    size_t i, k;

    for (i = 0; i < n; i++) {
        size_t el = strlen(table[i].ext);
        const char *tail = name + len - el;

        if (len <= el)                                      /* « .txt » seul : pas d'extension */
            continue;
        for (k = 0; k < el && lower((unsigned char)tail[k]) == lower((unsigned char)table[i].ext[k]);
             k++)
            ;
        if (k == el)
            return &table[i];
    }
    return NULL;
}

int mamba_ext_type(const char *name, unsigned char finfo[8])
{
    size_t len = strlen(name);
    const ExtType *e = match(kTable, sizeof(kTable) / sizeof(kTable[0]), name, len);

    if (e == NULL)
        e = match(kMamba, sizeof(kMamba) / sizeof(kMamba[0]), name, len);
    if (e == NULL)
        return 0;
    memcpy(finfo, e->type_creator, 8);
    return 1;
}
