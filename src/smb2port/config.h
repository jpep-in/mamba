/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * libsmb2 config.h for Retro68 (newlib, 68000), taken from the probe in
 * experiments/libsmb2/m68k: only headers present in the SDK are declared.
 * Network types and functions: socket_shim.h, force-included.
 */
#include <stdint.h> /* aes.h uses uint8_t without including <stdint.h> (revision 4cce769) */

#define HAVE_ERRNO_H 1
#define HAVE_FCNTL_H 1
#define HAVE_INTTYPES_H 1
#define HAVE_STDINT_H 1
#define HAVE_STDIO_H 1
#define HAVE_STDLIB_H 1
#define HAVE_STRINGS_H 1
#define HAVE_STRING_H 1
#define HAVE_SYS_ERRNO_H 1
#define HAVE_SYS_FCNTL_H 1
#define HAVE_SYS_STAT_H 1
#define HAVE_SYS_TIME_H 1
#define HAVE_SYS_TYPES_H 1
#define HAVE_SYS_UNISTD_H 1
#define HAVE_TIME_H 1
#define HAVE_UNISTD_H 1
#define STDC_HEADERS 1
#define HAVE_SOCKADDR_STORAGE 1
#define HAVE_LINGER 1
