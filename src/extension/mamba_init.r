/* Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-3.0-or-later */
#include "Retro68.r"
#include "version.r"                   /* 'vers' 1, generated (scripts/make-version.py) */

type 'INIT' {
	RETRO68_CODE_TYPE
};

/* Loaded in the system heap and locked: the code stays in place after its
 * relocation, and its BSS is allocated in the system heap. */
#ifdef MAMBA_PRODUCTION
resource 'INIT' (128, sysheap, locked) {
	dontBreakAtEntry, $$read("MambaInit.flt");
};
#else
resource 'INIT' (128, sysheap, locked) {
	dontBreakAtEntry, $$read("MambaTrace.flt");
};
#endif

/* Free space to guarantee in the system heap before the INIT runs: one long,
 * ID 0 (Boot3.a in SuperMario, mechanism of January 1987). The System 6
 * system heap has only about 16 KB free without this request.
 * Diagnostic profile: code and data with libsmb2 (184 KB), BSS (69 KB,
 * mostly the SMB node table and the trace log), RAM volume allocation blocks
 * (64 KB), libsmb2 block (128 KB), private stack (32 KB), DCE and margin,
 * plus 24 KB kept for MacTCP's first opening (smb_session.c): 536 KB. */
#ifdef MAMBA_PRODUCTION
/* Production profile: code and data 151 KB (libsmb2 without the text of its
 * error messages), BSS 57 KB (32-entry trace log, node table, no RAM volume),
 * libsmb2 block 112 KB, private stack 12 KB, DCE and margin, plus 24 KB kept
 * for MacTCP's first opening: 344 KB (docs/en/notes/mm-04). */
data 'sysz' (0) {
	$"00056000"
};
#else
data 'sysz' (0) {
	$"00086000"
};
#endif
