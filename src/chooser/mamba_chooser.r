/* Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * "Mamba" device resource file for the Chooser (type RDEV, Inside
 * Macintosh IV-216): device package, list label, button title, icon. */
#include "Retro68.r"
#include "Types.r"

/* Device package: flat code resource, header in .rsrcheader (chooser.c). */
data 'PACK' (-4096, purgeable) {
	$$read("MambaChooser.flt")
};

resource 'STR ' (-4091, purgeable) {
	"Select an SMB server:"
};

resource 'STR ' (-4093, purgeable) {
	"Connect"
};

/* Icon shown by the Chooser: the image of the Mamba volume icon
 * (scripts/volume-icon.py), through the file's bundle. */
data 'Mmbc' (0, purgeable) {
	$"00"
};

resource 'BNDL' (128) {
	'Mmbc', 0,
	{
		'ICN#', { 0, 128 };
		'FREF', { 0, 128 }
	}
};

resource 'FREF' (128) {
	'RDEV', 0, ""
};

data 'ICN#' (128) {
		$"00000000000000000000000000000000"
		$"00000000000000001FFFFFF82000000C"
		$"2000000C200C06CC201209EC220100CC"
		$"2120900C20C0600C2000000C2000000C"
		$"23FFF98C2000000C2000000C3FFFFFFC"
		$"1FFFFFF8000180000001800000018000"
		$"00018000080180100FFFFFF00FFFFFF0"
		$"08000010000000000000000000000000"
		$"00000000000000000000000000000000"
		$"00000000000000001FFFFFF83FFFFFFC"
		$"3FFFFFFC3FFFFFFC3FFFFFFC3FFFFFFC"
		$"3FFFFFFC3FFFFFFC3FFFFFFC3FFFFFFC"
		$"3FFFFFFC3FFFFFFC3FFFFFFC3FFFFFFC"
		$"1FFFFFF8000180000001800000018000"
		$"00018000080180100FFFFFF00FFFFFF0"
		$"08000010000000000000000000000000"
};
