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
	"Other\0xC9"
};

/* Connection dialog; the password field shows bullets (chooser.c). No
 * share field: "Connect" lists the server's shares. Items 10 to 12 are user
 * items drawn by chooser.c: the Mamba icon, the outline of the default
 * button (its rectangle enlarged by 4), and the version. With
 * MAMBA_GUEST_LOGIN (CMake option, CH-07), items 13 and 14 choose Guest or
 * Registered User, and Guest hides the user name and password (5 to 8). */
#ifdef MAMBA_GUEST_LOGIN
resource 'DLOG' (-4080, purgeable) {
	{60, 74, 265, 439}, dBoxProc, visible, noGoAway, 0x0, -4080, "", noAutoCenter
};

resource 'DITL' (-4080, purgeable) {
	{
		{150, 275, 170, 345}, Button { enabled, "Connect" };
		{150, 185, 170, 255}, Button { enabled, "Cancel" };
		{15, 60, 31, 140}, StaticText { disabled, "Server:" };
		{15, 145, 31, 345}, EditText { enabled, "" };
		{75, 60, 91, 140}, StaticText { disabled, "User:" };
		{75, 145, 91, 345}, EditText { enabled, "" };
		{105, 60, 121, 140}, StaticText { disabled, "Password:" };
		{105, 145, 121, 345}, EditText { enabled, "" };
		{150, 60, 170, 130}, Button { enabled, "Forget" };
		{10, 10, 42, 42}, UserItem { disabled };
		{146, 271, 174, 349}, UserItem { disabled };
		{189, 249, 201, 359}, UserItem { disabled };
		{45, 60, 61, 140}, RadioButton { enabled, "Guest" };
		{45, 145, 61, 300}, RadioButton { enabled, "Registered User" }
	}
};
#else
resource 'DLOG' (-4080, purgeable) {
	{70, 74, 245, 439}, dBoxProc, visible, noGoAway, 0x0, -4080, "", noAutoCenter
};

resource 'DITL' (-4080, purgeable) {
	{
		{120, 275, 140, 345}, Button { enabled, "Connect" };
		{120, 185, 140, 255}, Button { enabled, "Cancel" };
		{15, 60, 31, 140}, StaticText { disabled, "Server:" };
		{15, 145, 31, 345}, EditText { enabled, "" };
		{45, 60, 61, 140}, StaticText { disabled, "User:" };
		{45, 145, 61, 345}, EditText { enabled, "" };
		{75, 60, 91, 140}, StaticText { disabled, "Password:" };
		{75, 145, 91, 345}, EditText { enabled, "" };
		{120, 60, 140, 130}, Button { enabled, "Forget" };
		{10, 10, 42, 42}, UserItem { disabled };
		{116, 271, 144, 349}, UserItem { disabled };
		{159, 249, 171, 359}, UserItem { disabled }
	}
};
#endif

/* Share choice: the list is drawn in the user item (chooser.c). */
/* The check box turns the signature check of the server's replies off for
 * this mount only (chooser.c, docs/en/notes/sm-13-unchecked-replies.md). */
resource 'DLOG' (-4078, purgeable) {
	{60, 68, 307, 443}, dBoxProc, visible, noGoAway, 0x0, -4078, "", noAutoCenter
};

/* Icon, default outline and version as in DITL -4080. */
resource 'DITL' (-4078, purgeable) {
	{
		{190, 295, 210, 365}, Button { enabled, "Connect" };
		{190, 205, 210, 275}, Button { enabled, "Cancel" };
		{30, 65, 148, 340}, UserItem { enabled };
		{8, 65, 24, 355}, StaticText { disabled, "Choose a share:" };
		{158, 65, 176, 365}, CheckBox { enabled, "Speed over safety (trusted network)" };
		{10, 10, 42, 42}, UserItem { disabled };
		{186, 291, 214, 369}, UserItem { disabled };
		{231, 259, 243, 369}, UserItem { disabled }
	}
};

/* Dialog colour tables of the connection and share dialogs: with a 'dctb'
 * of its ID, GetNewDialog opens the dialog in a colour graphics port, where
 * PlotIconID draws the colour icon (chooser.c); without one, the port is
 * black and white and PlotIconID draws the 'ICN#'. The table is empty
 * (ctSeed 0, ctFlags 0, ctSize -1): the default colours. Without Color
 * QuickDraw, the Dialog Manager ignores it (Inside Macintosh V-278). */
data 'dctb' (-4080, purgeable) {
	$"0000 0000 0000 FFFF"
};

data 'dctb' (-4078, purgeable) {
	$"0000 0000 0000 FFFF"
};

/* Connection errors: message and code, through ParamText. A dialog, not
 * an alert, so that chooser.c draws the version in a small font in the
 * bottom left corner, and the outline of OK. */
resource 'DLOG' (-4079, purgeable) {
	{100, 100, 225, 412}, dBoxProc, visible, noGoAway, 0x0, -4079, "", noAutoCenter
};

resource 'DITL' (-4079, purgeable) {
	{
		{85, 230, 105, 300}, Button { enabled, "OK" };
		{10, 60, 76, 300}, StaticText { disabled, "^0 ^1^2." };
		{10, 20, 42, 52}, Icon { disabled, 0 };
		{81, 226, 109, 304}, UserItem { disabled };
		{109, 10, 121, 150}, UserItem { disabled }
	}
};

/* Icon of the file, shown by the Finder and the Chooser through the
 * bundle: the volume icon of assets/icon, 'ICN#' 128 with its mask,
 * generated (scripts/make-icons.py). */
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

#include "file_icon.r"
