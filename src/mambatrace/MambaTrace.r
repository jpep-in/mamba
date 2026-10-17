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
 * Code et données avec libsmb2 (158 Ko), BSS (23 Ko), arène du volume
 * (64 Ko), arène de libsmb2 (128 Ko), pile privée (32 Ko), DCE et marge :
 * 448 Ko. Le system heap de System 6 n'a qu'environ 16 Ko libres sans cette
 * demande. */
data 'sysz' (0) {
	$"00070000"
};
