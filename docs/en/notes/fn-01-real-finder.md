# FN-01 · The volume in the real Finder

[Français](../../fr/notes/fn-01-real-finder.md)

Bench: Snow v1.5.0, Macintosh Plus, 4 MB, "6.0.8" image (`SysEnvirons`: `$0607`). Without AppleShare, real Finder. Status: run in emulation.

## What the sources say

- **`OpenWD`** (`TFSVOL.a`, `OpenWDTrap`) goes through `FndFilName`: on an external volume, the request reaches the hook with `ExtFSErr` (selector 1 of `_HFSDispatch`). For the root, HFS returns the volume's `vRefNum` without creating a WDCB; MambaTrace does the same. `CloseWD` and `GetWDInfo` return `ExtFSErr` when the WDCB targets a volume with a non-zero `vcbFSID`, with `ReqstVol` filled and D1 on the WDCB.
- **Desktop file** (Inside Macintosh IV-243): on a hierarchical volume, the Finder keeps the list of applications and the comments in the "Desktop" resource file; the rest comes from the File Manager.

## Observed under Snow

On 16 October 2026, Plus, "6.0.8" image, without AppleShare, real Finder, log read from the host:

```bash
MAMBA_REMOVE=AppleShare MAMBA_EXTENSIONS=build/retro68/MambaTrace.bin MAMBA_SECONDS=30 scripts/snow-bench.sh --finder --dump-deref 3F2,-4,FD0
```

```bash
python3 -I scripts/trace-log.py build/snow/banc/execution/memoire-deref-0003F2.bin
```

MambaTrace mounts the volume from its INIT at startup (`PBMountVol` outside the hook). Three successive versions of the volume:

| Volume served | Finder requests | Result |
| --- | --- | --- |
| No Desktop file | `FlushVol` ×3; `OpenRF` "Desktop" (-43); `RstFilLock` and `Delete` "Desktop" (-44); `OpenRF` (-43); `Create` "Desktop" (-44) | Alert "Please unlock the disk "Mamba" and try again. The desktop file couldn't be created." |
| Invisible Desktop, valid empty resource fork (286 bytes) | `OpenRF`, `GetEOF`, `Read` ×2, `Close` | Alert "The disk "Mamba" needs minor repairs. Do you want to repair it?" |
| Desktop whose resource fork holds `STR ` 0 = "Finder 1.0" (322 bytes) | `OpenRF`, `GetEOF`, `Read` ×4; `GetFileInfo` by index: Desktop, Lisez-moi, then -43; `SetEOF` and `Allocate` on Desktop (-44) | **"Mamba" icon on the desktop, no alert** |

The content kept reproduces the first resource of a Desktop created by the Finder on the startup volume (`STR ` 0 of 11 bytes, "Finder 1.0"). That Desktop also holds `APPL` 0, copied `BNDL`, `FREF` and `ICN#` resources and one signature resource per application; none is needed to display the volume.

Lessons:
- On a locked volume, the System 6 Finder **requires** an existing Desktop file; it does not build one in memory. It considers a resource file without `STR ` 0 as "needing repair".
- It **tries to write** to the Desktop (`SetEOF`, `Allocate`) and tolerates `wPrErr`.
- It enumerates the root with **indexed `GetFileInfo`** (`$A00C`), not `GetCatInfo`, as long as the window is not open.
- `FlushVol` first arrives with the drive number (9) as `vRefNum`.

## Volume window and opening the witness file

snow-runner now sends clicks, double-clicks and keystrokes at given instants of emulated time (`--click`, `--double-click`, `--keys`, `--screenshot-at`). Observed on 16 October 2026, same bench:

```bash
MAMBA_REMOVE=AppleShare MAMBA_EXTENSIONS=build/retro68/MambaTrace.bin MAMBA_SECONDS=20 scripts/snow-bench.sh --finder --double-click 472,103,25000 --double-click 120,123,30000 --screenshot-at 29000 --screenshot-at 33000 --dump-deref 3F2,-4,FD0
```

| Action | Screen | Requests received by MambaTrace |
| --- | --- | --- |
| Typing "Mamba" then ⌘O on the desktop | Opens the startup disk, selected by default: typing does not select the icon at desktop level | none |
| Double-click on the "Mamba" icon | "Mamba" window: "1 item", padlock, "0K available", "Lisez-moi" with a generic document icon; Desktop invisible | **none** |
| Typing "L" then ⌘O in the window | Nothing opens: typing does not select an icon in this Finder | none |
| Double-click on "Lisez-moi" (creator `ttxt`) | Alert "The file "Lisez-moi" could not be opened/printed (the application is busy or missing)" | none |

Lessons:
- The System 6 Finder **asks for nothing when the window opens**: it reuses the `GetFileInfo` enumeration made at mount time. No `OpenWD`, no `GetCatInfo`.
- It looks for the document's application in its in-memory lists (`APPL` list of the Desktop files) without querying the volume.
- In this Finder, selecting an icon by typing does not work; the mouse is still needed, the keyboard serving for commands (⌘O).

## Opening the witness file with TeachText

TeachText 1.2 (30 April 1988, `APPL`/`ttxt`), extracted from the user's MacPack image (`MacPack-20240825-RC1/boot.dsk`, `:Utilities:Text/PDF:TeachText:`) into `build/snow/applications/`, outside Git, and installed at the root of the startup disk by `MAMBA_APPLICATIONS`. Observed on 16 October 2026:

```bash
MAMBA_APPLICATIONS=build/snow/applications/TeachText-1.2.bin MAMBA_REMOVE=AppleShare MAMBA_EXTENSIONS=build/retro68/MambaTrace.bin MAMBA_SECONDS=25 scripts/snow-bench.sh --finder --double-click 472,103,25000 --double-click 120,123,30000 --click 113,167,38000 --click 149,219,44000 --screenshot-at 50000 --dump-deref 3F2,-4,FD0
```

| Step | Requests to the volume | Screen |
| --- | --- | --- |
| Double-click on "Lisez-moi" (Finder) | `FlushVol` ×2, `Close` of the Desktop | Finder alert "The document "Lisez-moi" is locked; you will not be able to save any changes." |
| TeachText launched | `GetFileInfo` "Lisez-moi"; `Open` for writing (-44) | TeachText alert "This document or its disk is locked…" |
| Open for reading | `Open` (`ioRefNum` 378), `GetEOF`, **a single `Read`** of the whole file | "Lisez-moi" window with the witness text |
| Document resources | `OpenRF`, `GetEOF` (0), `Close`, twice | — |

The text displays correctly; the LF line ends of the pattern appear as boxes, the Macintosh expecting CR. The Finder closes its Desktop file before launching the application, and every `Close` goes through the System 6 code in RAM (return `$E21C`).

**M1 is therefore observed end to end in emulation:** volume mounted at startup, displayed and opened by the Finder, document read by a 1988 third-party application through the normal File Manager calls.

## Revisions

| Date | Revision |
| --- | --- |
| 16 October 2026 | Written. |
| 18 October 2026 | Filed by topic as FN-01; links and file names updated. |
