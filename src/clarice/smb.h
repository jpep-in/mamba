/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-2.0-or-later
 *
 * The `smb` command for Clarice (see smb.c): declarations shared by its
 * files. Output and input go through the Clarice Core exports; the work is
 * done by the resident .Mamba driver (mamba_api.h).
 */
#ifndef SMB_CLX_H
#define SMB_CLX_H

#include <Devices.h>

#include "mamba_api.h"
#include "smb_format.h"

enum { kExitOk = 0, kExitError = 1, kExitUsage = 2 };

/* Clarice Core exports (src/clx-imports.inc in Clarice). */
extern long cli_write(int fd, const void *data, unsigned long count);
extern long cli_read(int fd, void *data, unsigned long count);
extern int cli_isatty(int fd);

/* smb_output.c */
int out_text(int fd, const char *text);
int out_fmt(int fd, const char *format, ...) __attribute__((format(printf, 2, 3)));
/* Pascal string src as a C string in dst of size cap, truncated. */
void pstring_to_c(char *dst, long cap, const unsigned char *src);
/* One line of standard input without its end of line; its length, or -1 at
 * end of file, on error or if it does not fit (the rest of the line is
 * still read). */
long read_line(char *buffer, long cap);
int usage(const char *synopsis);

/* smb_driver.c */
OSErr mamba_open(short *ref);
const void *mamba_status(short ref, short code);
/* Control with up to two pointers in csParam. */
OSErr mamba_control(short ref, short code, void *first, void *second);
/* First line of `smb` and `smb status`: presence and version. */
OSErr report_mamba(short *ref);
/* Volume name of the n-th Mamba volume (from 0), as a C string, and its
 * volume reference number if vref is not NULL; 0 if found. */
int mamba_volume(int n, char *name, long cap, short *vref);
/* The Mamba volume a command names, "temoin", "/mnt/temoin" or
 * "/mnt/temoin/", without regard to case; the only one if given is NULL.
 * 0 if found; otherwise a message is written and -1 returned. */
int find_mamba_volume(const char *given, char *name, long cap, short *vref);

/* Commands */
int cmd_status(int argc, char **argv);
int cmd_stats(int argc, char **argv);
int cmd_info(int argc, char **argv);
int cmd_trace(int argc, char **argv);
int cmd_discover(int argc, char **argv);
int cmd_shares(int argc, char **argv);
int cmd_mount(int argc, char **argv);
int cmd_close(int argc, char **argv);
int cmd_umount(int argc, char **argv);
int cmd_uninstall(int argc, char **argv);
int cmd_servers(int argc, char **argv);

/* smb_saved.c: saved server n (from 1) of the Chooser entry, as C strings
 * of 32 bytes; 0 if found, otherwise a message has been written. */
int saved_server(int n, char *server, char *share, char *user);

#endif
