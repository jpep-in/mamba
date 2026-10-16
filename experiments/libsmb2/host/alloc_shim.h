/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Inclus de force dans chaque source libsmb2 (-include) pour compter ses
 * allocations sans toucher aux sources amont. Les en-têtes système sont lus
 * avant les macros afin que leurs déclarations restent intactes.
 */
#ifndef MAMBA_ALLOC_SHIM_H
#define MAMBA_ALLOC_SHIM_H

#include <stdarg.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void *mamba_malloc(size_t size);
void *mamba_calloc(size_t count, size_t size);
void *mamba_realloc(void *ptr, size_t size);
void mamba_free(void *ptr);
char *mamba_strdup(const char *s);
int mamba_vasprintf(char **strp, const char *fmt, va_list ap);
int mamba_asprintf(char **strp, const char *fmt, ...);

#define malloc mamba_malloc
#define calloc mamba_calloc
#define realloc mamba_realloc
#define free mamba_free
#define strdup mamba_strdup
/* Définies comme macros, elles écartent aussi les versions de include/asprintf.h. */
#define vasprintf mamba_vasprintf
#define asprintf mamba_asprintf

#endif
