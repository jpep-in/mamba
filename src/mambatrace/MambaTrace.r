/* Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-3.0-or-later */
#include "Retro68.r"

type 'INIT' {
	RETRO68_CODE_TYPE
};

/* Chargée en system heap et verrouillée : le code reste en place après sa
 * relocation et son BSS est alloué en system heap. */
resource 'INIT' (128, sysheap, locked) {
	dontBreakAtEntry, $$read("MambaTrace.flt");
};

/* Place libre à garantir dans le system heap avant l'exécution de l'INIT :
 * un long, identifiant 0 (Boot3.a de SuperMario, mécanisme de janvier 1987).
 * Code (environ 20 Ko), BSS (environ 10 Ko), arène de 64 Ko pour les forks
 * modifiables, DCE et marge : 128 Ko. Le system heap de System 6 n'a
 * qu'environ 16 Ko libres sans cette demande. */
data 'sysz' (0) {
	$"00020000"
};
