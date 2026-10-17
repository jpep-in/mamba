/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Type and creator from a file name extension (see file_types.h).
 *
 * Table copied as is from Basilisk II, array e2t_translation of
 * BasiliskII/src/Unix/extfs_unix.cpp (Basilisk II (C) 1997-2008 Christian
 * Bauer, GPL-2.0-or-later), repository https://github.com/cebix/macemu,
 * last commit of the file e1693eb92bcf13101f55da460b315fd48028c4ed (29 July
 * 2016). Same entries, same order; the first match wins. One difference:
 * the comparison ignores ASCII case (Basilisk: strcmp), because a remote
 * share often has ".JPG" or ".TXT". The ".C" and ".S" entries, which
 * Basilisk tells apart from ".c" and ".s", are kept: they give the same
 * result.
 *
 * Mamba's additions, looked up after the Basilisk II table: text formats
 * common today, opened by TeachText (TEXT/ttxt), and a few period Macintosh
 * formats. TeachText stops at 32 KB of text, and no line ending is
 * converted: a file with LF line endings shows as a single line.
 */
#include <string.h>

#include "file_types.h"

typedef struct ExtType {
    const char *ext;
    char type_creator[9];              /* type then creator, 4 + 4 bytes */
} ExtType;

static const ExtType kBasiliskTable[] = {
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

static const ExtType kMambaAdditions[] = {
    /* Text */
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
    /* Period Macintosh formats */
    { ".cpt",      "PACTCPCT" },               /* Compact Pro */
    { ".image",    "dImgdCpy" },               /* Disk Copy 4.2 */
    { ".dc42",     "dImgdCpy" },
    { ".mac",      "PNTGMPNT" },               /* MacPaint */
    { ".pntg",     "PNTGMPNT" },
    { ".pct",      "PICTogle" },
    { ".tgz",      "GzipGzip" },
};

/* First entry of table[0..n) that ends name, or NULL. */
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

        if (len <= el)                                      /* ".txt" alone: no extension */
            continue;
        for (k = 0; k < el && lower((unsigned char)tail[k]) == lower((unsigned char)table[i].ext[k]);
             k++)
            ;
        if (k == el)
            return &table[i];
    }
    return NULL;
}

int mamba_file_type(const char *name, unsigned char finfo[8])
{
    size_t len = strlen(name);
    const ExtType *e = match(kBasiliskTable, sizeof(kBasiliskTable) / sizeof(kBasiliskTable[0]),
                             name, len);

    if (e == NULL)
        e = match(kMambaAdditions, sizeof(kMambaAdditions) / sizeof(kMambaAdditions[0]),
                  name, len);
    if (e == NULL)
        return 0;
    memcpy(finfo, e->type_creator, 8);
    return 1;
}
