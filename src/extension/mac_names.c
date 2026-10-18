/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Macintosh file names (see mac_names.h). The MacRoman tables are those of
 * System 6, where $DB is the currency sign (U+00A4).
 */
#include <string.h>

#include "mac_names.h"

enum { kReplacement = '?', kMangleChar = '#', kMaxExtension = 5 };

/* U+00A0 to U+00FF; 0 when the character is absent from MacRoman. */
static const unsigned char kLatin1[96] = {
    0xCA, 0xC1, 0xA2, 0xA3, 0xDB, 0xB4, 0x00, 0xA4, 0xAC, 0xA9, 0xBB, 0xC7, 0xC2, 0x00, 0xA8, 0xF8,
    0xA1, 0xB1, 0x00, 0x00, 0xAB, 0xB5, 0xA6, 0xE1, 0xFC, 0x00, 0xBC, 0xC8, 0x00, 0x00, 0x00, 0xC0,
    0xCB, 0xE7, 0xE5, 0xCC, 0x80, 0x81, 0xAE, 0x82, 0xE9, 0x83, 0xE6, 0xE8, 0xED, 0xEA, 0xEB, 0xEC,
    0x00, 0x84, 0xF1, 0xEE, 0xEF, 0xCD, 0x85, 0x00, 0xAF, 0xF4, 0xF2, 0xF3, 0x86, 0x00, 0x00, 0xA7,
    0x88, 0x87, 0x89, 0x8B, 0x8A, 0x8C, 0xBE, 0x8D, 0x8F, 0x8E, 0x90, 0x91, 0x93, 0x92, 0x94, 0x95,
    0x00, 0x96, 0x98, 0x97, 0x99, 0x9B, 0x9A, 0xD6, 0xBF, 0x9D, 0x9C, 0x9E, 0x9F, 0x00, 0x00, 0xD8,
};

/* MacRoman characters beyond Latin-1. */
static const struct { uint16_t code; unsigned char mac; } kOthers[] = {
    {0x0131, 0xF5}, {0x0152, 0xCE}, {0x0153, 0xCF}, {0x0178, 0xD9}, {0x0192, 0xC4}, {0x02C6, 0xF6},
    {0x02C7, 0xFF}, {0x02D8, 0xF9}, {0x02D9, 0xFA}, {0x02DA, 0xFB}, {0x02DB, 0xFE}, {0x02DC, 0xF7},
    {0x02DD, 0xFD}, {0x03A9, 0xBD}, {0x03C0, 0xB9}, {0x2013, 0xD0}, {0x2014, 0xD1}, {0x2018, 0xD4},
    {0x2019, 0xD5}, {0x201A, 0xE2}, {0x201C, 0xD2}, {0x201D, 0xD3}, {0x201E, 0xE3}, {0x2020, 0xA0},
    {0x2021, 0xE0}, {0x2022, 0xA5}, {0x2026, 0xC9}, {0x2030, 0xE4}, {0x2039, 0xDC}, {0x203A, 0xDD},
    {0x2122, 0xAA}, {0x2202, 0xB6}, {0x2206, 0xC6}, {0x220F, 0xB8}, {0x2211, 0xB7}, {0x221A, 0xC3},
    {0x221E, 0xB0}, {0x222B, 0xBA}, {0x2248, 0xC5}, {0x2260, 0xAD}, {0x2264, 0xB2}, {0x2265, 0xB3},
    {0x25CA, 0xD7}, {0xFB01, 0xDE}, {0xFB02, 0xDF},
};

/* Base letter and combining mark of a decomposed sequence (NFD), and the
 * precomposed character, for the accented letters present in MacRoman. */
static const struct { char base; uint16_t mark, composed; } kCompositions[] = {
    {'A', 0x300, 0xC0}, {'A', 0x301, 0xC1}, {'A', 0x302, 0xC2}, {'A', 0x303, 0xC3}, {'A', 0x308, 0xC4},
    {'A', 0x30A, 0xC5}, {'a', 0x300, 0xE0}, {'a', 0x301, 0xE1}, {'a', 0x302, 0xE2}, {'a', 0x303, 0xE3},
    {'a', 0x308, 0xE4}, {'a', 0x30A, 0xE5}, {'C', 0x327, 0xC7}, {'c', 0x327, 0xE7}, {'E', 0x300, 0xC8},
    {'E', 0x301, 0xC9}, {'E', 0x302, 0xCA}, {'E', 0x308, 0xCB}, {'e', 0x300, 0xE8}, {'e', 0x301, 0xE9},
    {'e', 0x302, 0xEA}, {'e', 0x308, 0xEB}, {'I', 0x300, 0xCC}, {'I', 0x301, 0xCD}, {'I', 0x302, 0xCE},
    {'I', 0x308, 0xCF}, {'i', 0x300, 0xEC}, {'i', 0x301, 0xED}, {'i', 0x302, 0xEE}, {'i', 0x308, 0xEF},
    {'N', 0x303, 0xD1}, {'n', 0x303, 0xF1}, {'O', 0x300, 0xD2}, {'O', 0x301, 0xD3}, {'O', 0x302, 0xD4},
    {'O', 0x303, 0xD5}, {'O', 0x308, 0xD6}, {'o', 0x300, 0xF2}, {'o', 0x301, 0xF3}, {'o', 0x302, 0xF4},
    {'o', 0x303, 0xF5}, {'o', 0x308, 0xF6}, {'U', 0x300, 0xD9}, {'U', 0x301, 0xDA}, {'U', 0x302, 0xDB},
    {'U', 0x308, 0xDC}, {'u', 0x300, 0xF9}, {'u', 0x301, 0xFA}, {'u', 0x302, 0xFB}, {'u', 0x308, 0xFC},
    {'Y', 0x308, 0x178}, {'y', 0x308, 0xFF},
};

/* Next code point of a UTF-8 string; malformed bytes give 0xFFFD. */
static uint32_t next_code_point(const unsigned char **s)
{
    const unsigned char *p = *s;
    uint32_t c = *p++;
    int more = 0;

    if (c >= 0xF0 && c < 0xF8) {
        c &= 0x07;
        more = 3;
    } else if (c >= 0xE0) {
        c &= 0x0F;
        more = 2;
    } else if (c >= 0xC0) {
        c &= 0x1F;
        more = 1;
    } else if (c >= 0x80) {
        c = 0xFFFD;
    }
    while (more-- > 0) {
        if ((*p & 0xC0) != 0x80) {
            c = 0xFFFD;
            break;
        }
        c = c << 6 | (*p++ & 0x3F);
    }
    *s = p;
    return c;
}

static int is_combining_mark(uint32_t c)
{
    return c >= 0x300 && c <= 0x36F;
}

static uint32_t compose(uint32_t base, uint32_t mark)
{
    size_t i;

    for (i = 0; i < sizeof(kCompositions) / sizeof(kCompositions[0]); i++)
        if ((uint32_t)(unsigned char)kCompositions[i].base == base && kCompositions[i].mark == mark)
            return kCompositions[i].composed;
    return 0;
}

/* MacRoman byte of a code point, 0 if absent. */
static unsigned char to_macroman(uint32_t c)
{
    size_t i;

    /* Characters forbidden by Windows, which the macOS SMB server and Samba
     * catia send in the private use area (SFM convention): " * : < > ? \ |
     * from U+F020 to U+F027. ':' is the path separator of the Macintosh. */
    if (c >= 0xF020 && c <= 0xF027)
        c = (uint32_t)(unsigned char)"\"*:<>?\\|"[c - 0xF020];
    if (c == ':')
        return '/';
    if (c >= 0x20 && c < 0x7F)
        return (unsigned char)c;
    if (c >= 0xA0 && c <= 0xFF)
        return kLatin1[c - 0xA0];
    for (i = 0; i < sizeof(kOthers) / sizeof(kOthers[0]); i++)
        if (kOthers[i].code == c)
            return kOthers[i].mac;
    return 0;
}

int mac_name_from_utf8(const char *utf8, unsigned char *out)
{
    const unsigned char *s = (const unsigned char *)utf8;
    int n = 0, replaced = 0;

    while (*s && n < 255) {
        uint32_t c = next_code_point(&s), composed;
        unsigned char mac;

        while (*s) {                                        /* NFD: base then marks */
            const unsigned char *look = s;
            uint32_t mark = next_code_point(&look);

            if (!is_combining_mark(mark))
                break;
            s = look;
            if ((composed = compose(c, mark)) != 0)
                c = composed;
            else
                replaced = 1;                               /* mark without MacRoman form */
        }
        if ((mac = to_macroman(c)) == 0) {
            mac = kReplacement;
            replaced = 1;
        }
        out[1 + n++] = mac;
    }
    if (*s)
        replaced = 1;                                       /* longer than a Pascal string */
    if (n == 0) {
        out[1 + n++] = kReplacement;
        replaced = 1;
    }
    out[0] = (unsigned char)n;
    return replaced;
}

void mac_name_mangle(unsigned char *name, uint32_t id, int max)
{
    unsigned char suffix[10], extension[kMaxExtension];
    int len = name[0], ext_len = 0, suffix_len = 0, prefix_len, i;
    uint32_t digits = id;

    for (i = len; i > 1; i--)                               /* last dot, not the first byte */
        if (name[i] == '.') {
            if (len - i + 1 <= kMaxExtension)
                ext_len = len - i + 1;
            break;
        }
    memcpy(extension, name + 1 + len - ext_len, (size_t)ext_len);
    suffix[suffix_len++] = kMangleChar;
    do {
        suffix_len++;
        digits >>= 4;
    } while (digits != 0);
    for (i = suffix_len - 1, digits = id; i > 0; i--, digits >>= 4)
        suffix[i] = (unsigned char)"0123456789ABCDEF"[digits & 15];
    prefix_len = len - ext_len;
    if (prefix_len > max - suffix_len - ext_len)
        prefix_len = max - suffix_len - ext_len;
    memcpy(name + 1 + prefix_len, suffix, (size_t)suffix_len);
    memcpy(name + 1 + prefix_len + suffix_len, extension, (size_t)ext_len);
    name[0] = (unsigned char)(prefix_len + suffix_len + ext_len);
}

/* Lower-case letters $87 to $9F and their upper case. */
unsigned char mac_fold_case(unsigned char c)
{
    static const unsigned char upper[25] = {
        0xE7, 0xCB, 0xE5, 0x80, 0xCC, 0x81, 0x82, 0x83, 0xE9, 0xE6, 0xE8, 0xEA, 0xED, /* $87-$93 */
        0xEB, 0xEC, 0x84, 0xEE, 0xF1, 0xEF, 0x85, 0xCD, 0xF2, 0xF4, 0xF3, 0x86,       /* $94-$9F */
    };

    if (c >= 'a' && c <= 'z')
        return (unsigned char)(c - 32);
    if (c >= 0x87 && c <= 0x9F)
        return upper[c - 0x87];
    if (c == 0xBE) return 0xAE; /* æ */
    if (c == 0xBF) return 0xAF; /* ø */
    if (c == 0xCF) return 0xCE; /* œ */
    return c;
}

int mac_names_equal(const unsigned char *pname, const unsigned char *s, int len)
{
    int j;

    if (pname[0] != len)
        return 0;
    for (j = 0; j < len && mac_fold_case(s[j]) == mac_fold_case(pname[j + 1]); j++)
        ;
    return j == len;
}
