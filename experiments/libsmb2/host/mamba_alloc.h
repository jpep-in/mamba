/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Compteurs des allocations de libsmb2, découpés en phases de session.
 */
#ifndef MAMBA_ALLOC_H
#define MAMBA_ALLOC_H

void mamba_alloc_phase_begin(const char *name);
void mamba_alloc_phase_end(void);
void mamba_alloc_report(void);
long mamba_alloc_live_blocks(void);

#endif
