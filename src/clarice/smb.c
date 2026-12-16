/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-2.0-or-later
 *
 * Prototype of an `smb` command for Clarice, a Unix-like shell for 68k
 * Macintosh (https://github.com/ClariceFromClarisWorks/Clarice). Clarice
 * loads it as a CLX module: relocatable 68000 code whose undefined symbols
 * are resolved against the functions the Clarice Core exports
 * (src/clx-imports.inc in Clarice). The command talks to the resident .Mamba
 * driver (mamba_api.h) and never links any SMB code itself.
 *
 * Clarice links the module into its Core, which is GPL-2.0-only: the module
 * and mamba_api.h are GPL-2.0-or-later (LICENSE-GPL-2.0), and the module
 * is distributed with Clarice under version 2 (docs/en/how-it-works/clarice.md).
 */
#include <Devices.h>
#include <Files.h>

#include <stdio.h>
#include <string.h>

#include "mamba_api.h"

/* Clarice Core exports (src/clx-imports.inc in Clarice). */
extern long cli_write(int fd, const void *data, unsigned long count);

enum { kExitOk = 0, kExitError = 1, kExitUsage = 2 };

/* Manual page, lines of at most 64 columns. */
static const char manual[] =
    "NAME\n"
    "    smb - use the Mamba SMB extension from Clarice\n"
    "\n"
    "SYNOPSIS\n"
    "    smb\n"
    "    smb status\n"
    "    smb --help\n"
    "\n"
    "DESCRIPTION\n"
    "    Mamba mounts a shared folder of an SMB server as a volume\n"
    "    in the Finder. Its volumes appear under /mnt, where every\n"
    "    Clarice command can read them. smb queries the extension\n"
    "    through its .Mamba driver. Without an argument, it reports\n"
    "    whether Mamba is installed, its version, and this page.\n"
    "\n"
    "COMMANDS\n"
    "    status    The driver, the mounted SMB volumes and the\n"
    "              statistics of the SMB client.\n"
    "\n"
    "EXIT STATUS\n"
    "    0 success, 1 Mamba not installed, 2 usage error.\n"
    "\n"
    "SEE ALSO\n"
    "    mount, umount, ls -l, cp\n";

static int write_text(int fd, const char *text)
{
    unsigned long length = strlen(text);

    return cli_write(fd, text, length) == (long)length ? 0 : -1;
}

/* One formatted line, at most 127 characters. */
static int write_line(const char *format, unsigned long a, unsigned long b)
{
    char line[128];

    snprintf(line, sizeof(line), format, a, b);
    return write_text(1, line);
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

/* OpenDriver finds .Mamba in the unit table, where the INIT installed it
 * at boot; the driver stays open for the extension, so it is not closed. */
static OSErr mamba_driver(short *ref)
{
    return OpenDriver("\p.Mamba", ref);
}

/* NULL if this Mamba predates Status kMambaCsVersion. */
static const MambaVersion *mamba_version(short ref)
{
    CntrlParam cp;
    const MambaVersion *version;

    memset(&cp, 0, sizeof(cp));
    cp.ioCRefNum = ref;
    cp.csCode = kMambaCsVersion;
    if (PBStatusSync((ParmBlkPtr)&cp) != noErr)
        return NULL;
    memcpy(&version, cp.csParam, sizeof(version));
    return version;
}

/* First line of `smb` and `smb status`; returns the OpenDriver result. */
static OSErr report_mamba(short *ref)
{
    char line[96], number[48];
    const MambaVersion *version;
    OSErr err = mamba_driver(ref);

    if (err != noErr) {
        snprintf(line, sizeof(line), "Mamba is not installed (.Mamba: %d).\n", (int)err);
        write_text(1, line);
        return err;
    }
    version = mamba_version(*ref);
    if (version == NULL) {
        write_text(1, "Mamba is installed; it does not report its version.\n");
        return noErr;
    }
    format_version(number, sizeof(number), version);
    snprintf(line, sizeof(line), "Mamba %s is installed.\n", number);
    write_text(1, line);
    return noErr;
}

static const MambaSmbStats *smb_stats(short ref)
{
    CntrlParam cp;
    const MambaSmbStats *stats;

    memset(&cp, 0, sizeof(cp));
    cp.ioCRefNum = ref;
    cp.csCode = kMambaCsSmbStats;
    if (PBStatusSync((ParmBlkPtr)&cp) != noErr)
        return NULL;
    memcpy(&stats, cp.csParam, sizeof(stats));
    return stats;
}

/* Mamba volumes are recognised by their file system ID (vcbFSID). */
static int list_volumes(void)
{
    HParamBlockRec pb;
    Str31 name;
    char line[96];
    short index;
    int found = 0;

    for (index = 1;; index++) {
        memset(&pb, 0, sizeof(pb));
        pb.volumeParam.ioNamePtr = name;
        pb.volumeParam.ioVolIndex = index;
        if (PBHGetVInfoSync(&pb) != noErr)
            break;
        if (pb.volumeParam.ioVFSID != kMambaFSID)
            continue;
        snprintf(line, sizeof(line), "volume: /mnt/%.*s\n", (int)name[0], (const char *)&name[1]);
        if (write_text(1, line))
            return -1;
        found++;
    }
    if (found == 0)
        return write_text(1, "volume: none mounted\n");
    return 0;
}

static int report_stats(const MambaSmbStats *stats)
{
    if (stats == NULL)
        return write_text(1, "client: no statistics\n");
    if (write_text(1, stats->connected ? "session: connected\n" : "session: none\n"))
        return -1;
    if (write_line("requests: %lu File Manager, %lu SMB\n", stats->calls, stats->requests))
        return -1;
    if (write_line("received: %lu bytes, %lu from read-ahead\n", stats->bytes, stats->cached))
        return -1;
    if (write_line("block: %lu of %lu bytes at peak\n", stats->block_peak, stats->block_size))
        return -1;
    if (stats->net_error != 0 &&
        write_line("last network error: %ld\n", (unsigned long)stats->net_error, 0))
        return -1;
    return 0;
}

static int status_command(void)
{
    const MambaSmbStats *stats;
    short ref;

    if (report_mamba(&ref) != noErr)
        return kExitError;
    if (write_line("driver: .Mamba, refnum %ld\n", (unsigned long)(long)ref, 0) < 0)
        return kExitError;
    if (list_volumes() < 0)
        return kExitError;
    stats = smb_stats(ref);
    return report_stats(stats) < 0 ? kExitError : kExitOk;
}

/* `smb` alone: presence, version, then the manual page. */
static int overview_command(void)
{
    short ref;
    OSErr err = report_mamba(&ref);

    write_text(1, "\n");
    if (write_text(1, manual) < 0)
        return kExitError;
    return err == noErr ? kExitOk : kExitError;
}

int clarice_main(int argc, char **argv)
{
    if (argc <= 1)
        return overview_command();
    if (argc == 2 && strcmp(argv[1], "status") == 0)
        return status_command();
    if (argc == 2 && strcmp(argv[1], "--help") == 0)
        return write_text(1, manual) < 0 ? kExitError : kExitOk;
    write_text(2, "Usage: smb [status | --help]\n");
    return kExitUsage;
}
