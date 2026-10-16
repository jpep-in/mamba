/* Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-3.0-or-later */
#include "Retro68.r"

type 'INIT' {
	RETRO68_CODE_TYPE
};

/* Chargée en tas système et verrouillée : le code reste en place après sa
 * relocation et son BSS est alloué en tas système. */
resource 'INIT' (128, sysheap, locked) {
	dontBreakAtEntry, $$read("MambaTrace.flt");
};
