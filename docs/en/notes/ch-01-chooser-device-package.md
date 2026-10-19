# CH-01 · Chooser entry: contract and minimal experiment

[Français](../../fr/notes/ch-01-chooser-device-package.md)

Bench: Snow v1.5.0, Plus with 4 MB and SE/30 with 8 MB, System 6.0.8 (Chooser 3.6) and 7.0.1 (Chooser 7.1), real Finder. Base revision `2db22e5` plus this change. Status: run in emulation.

## Purpose

M7 must allow a share to be mounted without MambaTest or settings files, before the hardware tests. This note establishes, from Inside Macintosh, how a Chooser entry is built and called, then checks under System 6.0.8 and 7.0.1 that a "Mamba" entry built with Retro68 appears, fills its list and receives the expected messages.

## What the sources say

Inside Macintosh IV-216 to IV-222 and V-428 to V-430; constants checked in `Devices.h` and `SysEqu.a` of the reference sources.

- **File.** A Chooser entry is a file of type `RDEV` in the System Folder (in the Extensions folder under System 7). Its icon comes from its bundle (`BNDL`, `FREF`, `ICN#`). The Chooser reads the list title in `STR ` -4091 and the button titles in `STR ` -4093 (left) and -4092 (right).
- **Device package.** The code is the `PACK` -4096 resource. Its first 16 bytes form a header: `BRA.S` to offset `$10`, device number, `'PACK'`, `$F000`, version, then a long word of flags. The flags declare an AppleTalk device or not, the buttons used and the messages accepted.
- **Call.** The Chooser calls the package as the Pascal function `Device(message, caller: INTEGER; objName, zoneName: StringPtr; p1, p2: LONGINT): OSErr`. Messages: `newSel` (12), `fillList` (13), `getSel` (14), `select` (15), `deselect` (16), `terminate` (17), `button` (19). The package ignores the other messages from 0 to 127 and returns `noErr`.
- **List.** `p1` is the handle of the List Manager list, which the package fills on `fillList` (column 0, names without a length byte). `select` and `deselect` must not call the List Manager.
- **Data.** The package has no data of its own. It can keep its data in columns of the list, from column 1 on, or in a resource of its file, which is the current resource file during the call. Inside Macintosh recommends recording the user's choices there, with resource IDs from -4080 to -4065 for a standard type. The Chooser calls `UpdateResFile` on that file when it is deactivated.

## Building with Retro68

[chooser.c](../../../src/chooser/chooser.c) and [mamba_chooser.r](../../../src/chooser/mamba_chooser.r) give `build/retro68/MambaChooser.bin`, an `RDEV`/`Mmbc` file.

- The package is a flat code resource (`--mac-flat`). Retro68's link script places the `.rsrcheader` section at the start of the resource, before its entry trampoline: the 16-byte header is declared there as a constant structure, and the `BRA.S` jumps to the trampoline, at offset `$10`.
- Retro68 gives a `pascal` function an upper-case symbol: the entry is `-eMAMBA_CHOOSER`.
- The List Manager is declared only in `Multiverse.h`; the package includes it directly.
- The experiment accepts `fillList`, `getSel`, `select`, `deselect` and `terminate`, and a left button "Connect". It places one fixed row, "Mamba experiment", in the list, and appends the number of each message received to the `'MbLg'` -4080 resource of its file.

## Method

The entry is copied into the System Folder by `MAMBA_EXTENSIONS`. The Chooser is opened from the Apple menu, then the Mamba entry, its row and the button are clicked; the Chooser is closed with its close box:

```bash
MAMBA_EXTENSIONS=build/retro68/MambaChooser.bin MAMBA_SECONDS=60 scripts/snow-bench.sh --finder --drag 20,9,40,123,26000 --click 98,250,38000 --click 300,86,44000 --screenshot-at 47000 --click 295,178,48000 --click 66,47,53000
```

The `'MbLg'` resource is read back from a copy of the test's disk: `hcopy -m ":System Folder:MambaChooser"`, then reading of the resource fork. Under 7.0.1, the command adds `MAMBA_SYSTEM=build/snow/systemes/system7.0.1.hda`, a click on the QuickTime alert shown at the Plus's startup, and later instants: the Chooser takes about 50 seconds to show its icons.

## Results

| Machine, system | Entry in the Chooser | List and button | Messages received |
| --- | --- | --- | --- |
| Plus, 6.0.8 | "MambaChoo…" with the Mamba icon | "Select an SMB server:", "Mamba experiment", "Connect" dimmed, then active after the selection | `fillList`, `getSel`, `select`, `button`, `terminate` |
| SE/30, 6.0.8 | same | same | 5 messages, in the same order (read back: 5 bytes) |
| Plus, 7.0.1 | "MambaChooser", found in the Extensions folder | same | not read back |

The order of the messages matches Inside Macintosh's description: `fillList` when the icon is selected, `getSel` to mark the selection, `select` on the click on the row, `button` on the click on "Connect", `terminate` on closing.

## Consequences for what follows

- An `RDEV` entry works under System 6 and 7 without version-specific code. It is kept for M7.
- Saved servers will be stored in a resource of the entry's file, without a password. The Chooser's list will present them.
- The "Connect" button will open a dialog (share, user, password), then pass the request to the `.Mamba` driver through its `Control` 129. The password will never be written to disk.
- Points still to check: the Dialog Manager called from the package, the connection time (about 30 seconds on the Plus) during which the Chooser is blocked, and the behaviour under 6.0.7.

## Revisions

| Date | Revision |
| --- | --- |
| 19 October 2026 | Written. |
| 19 October 2026 | Bench memory corrected: the emulated SE/30 has 8 MB. |
