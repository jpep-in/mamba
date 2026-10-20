/* Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * "Mamba" device resource file for the Chooser (type RDEV, Inside
 * Macintosh IV-216): device package, list label, button title, icon. */
#include "Retro68.r"
#include "Types.r"
#include "version.r"                   /* 'vers' 1, generated (scripts/make-version.py) */

/* Device package: flat code resource, header in .rsrcheader (chooser.c). */
/* Locked: Retro68 code resources must not move once relocated. */
data 'PACK' (-4096, locked) {
	$$read("MambaChooser.flt")
};

resource 'STR ' (-4091, purgeable) {
	"Select an SMB server:"
};

resource 'STR ' (-4093, purgeable) {
	"Connect"
};

resource 'STR ' (-4092, purgeable) {
	"New\0xC9"
};

/* Connection dialog; the password field shows bullets (chooser.c). */
resource 'DLOG' (-4080, purgeable) {
	{70, 96, 220, 416}, dBoxProc, visible, noGoAway, 0x0, -4080, "", noAutoCenter
};

/* No share field: "Connect" lists the server's shares (chooser.c). */
resource 'DITL' (-4080, purgeable) {
	{
		{120, 230, 140, 300}, Button { enabled, "Connect" };
		{120, 140, 140, 210}, Button { enabled, "Cancel" };
		{15, 15, 31, 95}, StaticText { disabled, "Server:" };
		{15, 100, 31, 300}, EditText { enabled, "" };
		{45, 15, 61, 95}, StaticText { disabled, "User:" };
		{45, 100, 61, 300}, EditText { enabled, "" };
		{75, 15, 91, 95}, StaticText { disabled, "Password:" };
		{75, 100, 91, 300}, EditText { enabled, "" };
		{120, 15, 140, 85}, Button { enabled, "Forget" }
	}
};

/* Share choice: the list is drawn in the user item (chooser.c). */
/* The check box turns the signature check of the server's replies off for
 * this mount only (chooser.c, docs/en/notes/sm-13-unchecked-replies.md). */
resource 'DLOG' (-4078, purgeable) {
	{60, 96, 282, 426}, dBoxProc, visible, noGoAway, 0x0, -4078, "", noAutoCenter
};

resource 'DITL' (-4078, purgeable) {
	{
		{190, 250, 210, 320}, Button { enabled, "Connect" };
		{190, 160, 210, 230}, Button { enabled, "Cancel" };
		{30, 20, 148, 295}, UserItem { enabled };
		{8, 20, 24, 310}, StaticText { disabled, "Choose a share:" };
		{158, 20, 176, 320}, CheckBox { enabled, "Speed over safety (trusted network)" }
	}
};

/* Connection errors: message and code, through ParamText. */
resource 'ALRT' (-4079, purgeable) {
	{100, 100, 215, 412}, -4079,
	{ OK, visible, sound1; OK, visible, sound1; OK, visible, sound1; OK, visible, sound1 },
	noAutoCenter
};

resource 'DITL' (-4079, purgeable) {
	{
		{85, 230, 105, 300}, Button { enabled, "OK" };
		{10, 60, 76, 300}, StaticText { disabled, "^0 ^1^2." }
	}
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
