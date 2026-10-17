/* Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-3.0-or-later */
#include "Retro68.r"

type 'INIT' {
	RETRO68_CODE_TYPE
};

/* Chargée en system heap et verrouillée : le code reste en place après sa
 * relocation et son BSS est alloué en system heap. */
#ifdef MAMBA_PRODUCTION
resource 'INIT' (128, sysheap, locked) {
	dontBreakAtEntry, $$read("Mamba.flt");
};
#else
resource 'INIT' (128, sysheap, locked) {
	dontBreakAtEntry, $$read("MambaTrace.flt");
};
#endif

/* Place libre à garantir dans le system heap avant l'exécution de l'INIT :
 * un long, identifiant 0 (Boot3.a de SuperMario, mécanisme de janvier 1987).
 * Profil de diagnostic : code et données avec libsmb2 (184 Ko), BSS
 * (69 Ko, dont la table des nœuds du volume SMB et le journal), allocation
 * blocks du volume en mémoire (64 Ko), bloc de libsmb2 (128 Ko), pile privée
 * (32 Ko), DCE et marge : 512 Ko. Le system heap de System 6
 * n'a qu'environ 16 Ko libres sans cette demande. */
#ifdef MAMBA_PRODUCTION
/* Profil de production : code et données 168 Ko, BSS 48 Ko (journal de 32
 * entrées, sans volume en mémoire), bloc de libsmb2 112 Ko, pile privée
 * 12 Ko, DCE et marge : 360 Ko. */
data 'sysz' (0) {
	$"0005A000"
};
#else
data 'sysz' (0) {
	$"00080000"
};
#endif
