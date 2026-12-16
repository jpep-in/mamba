/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-2.0-or-later
 *
 * The `smb` command for Clarice, a Unix-like shell for 68k Macintosh
 * (https://github.com/ClariceFromClarisWorks/Clarice). Clarice loads it as
 * a CLX module: relocatable 68000 code whose undefined symbols are resolved
 * against the functions the Clarice Core exports (src/clx-imports.inc in
 * Clarice). The command talks to the resident .Mamba driver (mamba_api.h)
 * and never links any SMB code itself.
 *
 * Clarice links the module into its Core, which is GPL-2.0-only: the module
 * and mamba_api.h are GPL-2.0-or-later (LICENSE-GPL-2.0), and the module
 * is distributed with Clarice under version 2 (docs/en/how-it-works/clarice.md).
 *
 * This file holds the entry point, the manual page and the overview shown
 * by `smb` alone; each group of commands has its own file.
 */
#include <string.h>

#include "smb.h"

/* Manual page, lines of at most 64 columns. */
static const char manual[] =
    "NAME\n"
    "    smb - use the Mamba SMB extension from Clarice\n"
    "\n"
    "SYNOPSIS\n"
    "    smb\n"
    "    smb status | info [VOLUME]\n"
    "    smb stats [--reset] | trace [-n COUNT | --clear]\n"
    "    smb discover [-t SECONDS] [ADDRESS[:PORT][/mdns|/nbns]...]\n"
    "    smb shares SERVER [-u USER --password-stdin]\n"
    "    smb mount SERVER [SHARE] [-u USER --password-stdin]\n"
    "              [--no-reply-check]\n"
    "    smb mount -s N [--password-stdin] [--no-reply-check]\n"
    "    smb umount [VOLUME]\n"
    "    smb servers | close | uninstall | --help\n"
    "\n"
    "DESCRIPTION\n"
    "    Mamba mounts a shared folder of an SMB server as a volume\n"
    "    in the Finder. Its volumes appear under /mnt, where every\n"
    "    Clarice command can read them. smb drives the extension\n"
    "    through its .Mamba driver. Without an argument, it reports\n"
    "    whether Mamba is installed, its version, and this page.\n"
    "\n"
    "COMMANDS\n"
    "    status    The driver, the mounted SMB volumes and a\n"
    "              summary of the SMB client.\n"
    "    info      The session of a mounted share and the last\n"
    "              file read, with its size, time and throughput.\n"
    "    stats     Every statistic of the SMB client; --reset\n"
    "              sets the counters back to zero.\n"
    "    trace     The last File Manager calls Mamba served,\n"
    "              16 unless -n is given; --clear empties the log.\n"
    "    discover  Search the subnet, or the addresses given, for\n"
    "              SMB servers, by mDNS (Bonjour) and NetBIOS,\n"
    "              waiting 2 seconds for replies unless -t is given.\n"
    "    shares    List the disk shares of a server.\n"
    "    mount     Mount a share; without SHARE, choose it from\n"
    "              the list. SERVER is an IPv4 address, with :PORT\n"
    "              if not 445, or a name that discover finds.\n"
    "    umount    Unmount a Mamba volume, the only one if VOLUME\n"
    "              is omitted; Clarice's umount takes HFS only.\n"
    "    servers   The servers saved in the Chooser.\n"
    "    close     End a share listing left open, by the Chooser\n"
    "              for instance; mounted shares are not touched.\n"
    "    uninstall Turn Mamba off until the next restart: no share\n"
    "              can be mounted any more, from smb or the Chooser.\n"
    "\n"
    "OPTIONS\n"
    "    -u USER   Registered user; without it, a guest.\n"
    "    --password-stdin\n"
    "              Read the password from the first line of\n"
    "              standard input. To type it hidden:\n"
    "              stty -echo && smb mount ... --password-stdin\n"
    "    --no-reply-check\n"
    "              Do not check the signatures of the server's\n"
    "              replies: faster, on a trusted network only.\n"
    "    -s N      Saved server N, as smb servers numbers it.\n"
    "\n"
    "EXIT STATUS\n"
    "    0 success, 1 failure or Mamba not installed, 2 usage.\n"
    "\n"
    "SEE ALSO\n"
    "    mount, umount, ls -l, cp, ftp\n";

/* Shown by `smb` when the extension is missing, instead of the manual page:
 * what Mamba is and where to get it. Lines of at most 64 columns. */
static const char missing[] =
    "Mamba is a System extension that mounts a shared\n"
    "folder of an SMB server (macOS, Windows or Samba) as a volume\n"
    "in the Finder. It requires MacTCP, or Open Transport starting\n"
    "with System 7.5. smb needs it to work.\n"
    "\n"
    "Download the Mamba floppy disk from a modern computer:\n"
    "    https://github.com/jpep-in/mamba/releases\n"
    "Drag the Mamba file onto the System Folder, or run the\n"
    "Installer, then restart.\n";

/* `smb` alone: presence and version, then the manual page, or, without
 * Mamba, what it is and where to download it. */
static int overview(void)
{
    short ref;
    OSErr err = report_mamba(&ref);

    out_text(1, "\n");
    if (out_text(1, err == noErr ? manual : missing) < 0)
        return kExitError;
    return err == noErr ? kExitOk : kExitError;
}

static const struct {
    const char *name;
    int (*run)(int, char **);
} commands[] = {
    { "status", cmd_status },     { "info", cmd_info },
    { "stats", cmd_stats },       { "trace", cmd_trace },
    { "discover", cmd_discover }, { "shares", cmd_shares },   { "mount", cmd_mount },
    { "umount", cmd_umount },     { "servers", cmd_servers }, { "close", cmd_close },
    { "uninstall", cmd_uninstall },
};

int clarice_main(int argc, char **argv)
{
    unsigned i;

    if (argc <= 1)
        return overview();
    if (argc == 2 && strcmp(argv[1], "--help") == 0)
        return out_text(1, manual) < 0 ? kExitError : kExitOk;
    for (i = 0; i < sizeof(commands) / sizeof(commands[0]); i++)
        if (strcmp(argv[1], commands[i].name) == 0)
            return commands[i].run(argc, argv);
    out_fmt(2, "smb: unknown command: %s\n", argv[1]);
    out_text(2, "Usage: smb [status | info | stats | trace | discover | shares |\n"
                "            mount | umount | servers | close | uninstall | --help]\n");
    return kExitUsage;
}
