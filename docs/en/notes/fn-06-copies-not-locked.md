# FN-06 · Copies not locked

[Français](../../fr/notes/fn-06-copies-not-locked.md)

Bench: real SE/30 under French System 6.0.7, macOS file sharing; Snow v1.5.0, Plus with 4 MB and SE/30 with 8 MB, System 6.0.8, real Finder, witness Samba 4.19. Base revision `0af0b98` plus this change. Status: defect observed on hardware; fix run in emulation, not yet on hardware.

## Purpose

A file copied by the Finder from the Mamba volume arrived locked on the destination disk; it had to be unlocked through "Get Info". This note gives the cause and the fix.

## Cause

`GetCatInfo` and `GetFileInfo` returned every file of the volume with bit 0 of `ioFlAttrib`, locked. The Finder carries that attribute over to the copy. It protected nothing more: the volume is locked (bit 15 of `vcbAtrb`), and `Open` already refuses any request for writing with `permErr` ([smb_files.c](../../../src/extension/smb_volume/smb_files.c)).

## Fix

The bit is no longer set ([smb_volume.c](../../../src/extension/smb_volume/smb_volume.c)); the volume stays read-only through its own lock.

| Test, under Snow | Result |
| --- | --- |
| MambaTest: `ioFlAttrib` of `Lisez-moi.txt` | `00`, check passed on Plus and SE/30 |
| The Plus's Finder: `temoin-64k.txt` dragged onto the startup disk | copy `f` in `hls -l`, not locked; a file locked by `hattrib +l` shows `F` there |
| TeachText: opening `Lisez-moi.txt` | same alert as before: "This document or its disk is locked. You can open the document, but you won't be able to modify it." |
| Network bench, diagnostic | 136 checks out of 136, Plus and SE/30 |
| Network bench, production | 79 checks out of 79, Plus and SE/30 |

```bash
MAMBA_FINDER=1 MAMBA_SECONDS=200 scripts/network-bench.sh --double-click 472,52,26000 --double-click 112,105,32000 --double-click 472,170,75000 --drag 80,248,482,48,108000 --screenshot-at 170000
```

## Limits

- The copy has not been redone on hardware.

## Revisions

| Date | Revision |
| --- | --- |
| 20 October 2026 | Written. |
| 21 October 2026 | System of the real SE/30 corrected: French System 6.0.7, not 6.0.8. |
