/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * config.h de libsmb2 pour Retro68 (newlib, 68000) : seuls les en-têtes présents
 * dans le SDK sont déclarés. Les types et prototypes réseau viennent de
 * net_stub.h, inclus de force ; aucun en-tête système réseau n'est simulé.
 */
#include <stdint.h> /* aes.h utilise uint8_t sans inclure <stdint.h> (révision 4cce769) */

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
