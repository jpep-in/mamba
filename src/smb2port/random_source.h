/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Random source for libsmb2, which knows none on the Macintosh: since
 * libsmb2 7, smb2_init_context() fails with ENOSYS unless the application
 * registers one with smb2_set_random_provider().
 */
#ifndef MAMBA_RANDOM_SOURCE_H
#define MAMBA_RANDOM_SOURCE_H

#include <stddef.h>

/* smb2_random_provider: fills buf, returns 0. */
int mamba_random_bytes(void *buf, size_t len);

/* Adds the timing of an event (a network receive) to the pool. Not at
 * interrupt level. */
void mamba_random_stir(void);

#endif
