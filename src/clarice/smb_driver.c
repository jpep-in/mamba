/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-2.0-or-later
 *
 * Calls to the .Mamba driver (mamba_api.h) and the Mamba volumes.
 */
#include <Files.h>

#include <string.h>

#include "smb.h"

/* OpenDriver finds .Mamba in the unit table, where the INIT installed it
 * at boot; the driver stays open for the extension, so it is not closed.
 * Without the extension, OpenDriver returns fnfErr (-43) under 6.0.8. */
OSErr mamba_open(short *ref)
{
    return OpenDriver("\p.Mamba", ref);
}

/* Status call whose csParam returns one pointer; NULL on error. */
const void *mamba_status(short ref, short code)
{
    CntrlParam cp;
    const void *result;

    memset(&cp, 0, sizeof(cp));
    cp.ioCRefNum = ref;
    cp.csCode = code;
    if (PBStatusSync((ParmBlkPtr)&cp) != noErr)
        return NULL;
    memcpy(&result, cp.csParam, sizeof(result));
    return result;
}

/* The driver serves each Control to its end before returning: a
 * connection holds the shell until it succeeds or fails. */
OSErr mamba_control(short ref, short code, void *first, void *second)
{
    CntrlParam cp;

    memset(&cp, 0, sizeof(cp));
    cp.ioCRefNum = ref;
    cp.csCode = code;
    memcpy(&cp.csParam[0], &first, sizeof(first));
    memcpy(&cp.csParam[2], &second, sizeof(second));
    return PBControlSync((ParmBlkPtr)&cp);
}

/* Version as "0.7.1d2 (ec5a6a5)": the long version up to its first comma,
 * which keeps the copyright sign out of the terminal. */
static void format_version(char *out, long cap, const MambaVersion *version)
{
    const unsigned char *s = version->long_version[0] ? version->long_version
                                                       : version->short_version;
    long n = 0;

    while (n < s[0] && n < cap - 1 && s[1 + n] != ',') {
        out[n] = (char)s[1 + n];
        n++;
    }
    out[n] = 0;
}

OSErr report_mamba(short *ref)
{
    char number[48];
    const MambaVersion *version;
    OSErr err = mamba_open(ref);

    if (err != noErr) {
        out_fmt(1, "Mamba is not installed (.Mamba: %d).\n", (int)err);
        return err;
    }
    version = mamba_status(*ref, kMambaCsVersion);
    if (version == NULL) {
        out_text(1, "Mamba is installed; it does not report its version.\n");
        return noErr;
    }
    format_version(number, sizeof(number), version);
    out_fmt(1, "Mamba %s is installed.\n", number);
    return noErr;
}

/* Mamba volumes are recognised by their file system ID (vcbFSID). */
int mamba_volume(int n, char *name, long cap, short *vref)
{
    HParamBlockRec pb;
    Str31 pname;
    short index;

    for (index = 1;; index++) {
        memset(&pb, 0, sizeof(pb));
        pb.volumeParam.ioNamePtr = pname;
        pb.volumeParam.ioVolIndex = index;
        if (PBHGetVInfoSync(&pb) != noErr)
            return -1;
        if (pb.volumeParam.ioVFSID != kMambaFSID)
            continue;
        if (n-- == 0) {
            pstring_to_c(name, cap, pname);
            if (vref != NULL)
                *vref = pb.volumeParam.ioVRefNum;
            return 0;
        }
    }
}

static int same_name(const char *a, const char *b, size_t length)
{
    size_t i;

    if (strlen(b) != length)
        return 0;
    for (i = 0; i < length; i++) {
        char x = a[i], y = b[i];

        if (x >= 'A' && x <= 'Z')
            x = (char)(x - 'A' + 'a');
        if (y >= 'A' && y <= 'Z')
            y = (char)(y - 'A' + 'a');
        if (x != y)
            return 0;
    }
    return 1;
}

int find_mamba_volume(const char *given, char *name, long cap, short *vref)
{
    size_t length = 0;
    int n;

    if (given != NULL) {
        if (strncmp(given, "/mnt/", 5) == 0)
            given += 5;
        length = strlen(given);
        if (length > 0 && given[length - 1] == '/')
            length--;
    }
    for (n = 0; mamba_volume(n, name, cap, vref) == 0; n++)
        if (given == NULL || same_name(given, name, length))
            return 0;
    out_text(2, given ? "smb: no Mamba volume has that name.\n"
                      : "smb: no Mamba volume is mounted.\n");
    return -1;
}
