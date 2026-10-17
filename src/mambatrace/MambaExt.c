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

static unsigned char lower(unsigned char c)
{
    return c >= 'A' && c <= 'Z' ? (unsigned char)(c + 32) : c;
}

int mamba_ext_type(const char *name, unsigned char finfo[8])
{
    size_t len = strlen(name), i, k;

    for (i = 0; i < sizeof(kTable) / sizeof(kTable[0]); i++) {
        size_t el = strlen(kTable[i].ext);
        const char *tail = name + len - el;

        if (len <= el)                                      /* « .txt » seul : pas d'extension */
            continue;
        for (k = 0; k < el && lower((unsigned char)tail[k]) == lower((unsigned char)kTable[i].ext[k]);
             k++)
            ;
        if (k == el) {
            memcpy(finfo, kTable[i].type_creator, 8);
            return 1;
        }
    }
    return 0;
}
