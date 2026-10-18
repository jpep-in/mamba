# FN-02 · Unmounting from the Finder: `Eject` before `UnmountVol`

[Français](../../fr/notes/fn-02-eject-before-unmountvol.md)

Bench: Snow v1.5.0, Macintosh Plus, 4 MB, System 6.0.8, real Finder. Status: run in emulation.

Observed under Snow on 17 October 2026 (Plus, System 6.0.8). When the volume is dragged to the Trash, the Finder:
1. closes the Desktop;
2. calls **`Eject`** (A017);
3. unmounts (`UnmountVol`), only if `Eject` succeeded.

Both Mamba volumes returned `paramErr` to `Eject`: the Finder reopened the Desktop and kept the volume. `Eject` and `Offline` now succeed without changing anything. There is nothing to eject, and the volume stays mounted and online until `UnmountVol`.

Command: `MAMBA_REMOVE=AppleShare MAMBA_EXTENSIONS=build/retro68/MambaTrace.bin MAMBA_SECONDS=40 scripts/snow-bench.sh --finder --drag 470,100,470,305,26000 --dump-deref 3F2,-4,41D0`. The log shows `Eject` 0 then `UnmountVol` 0, and "Mamba" disappears from the desktop. MambaTest checks that `Eject` succeeds and leaves the volume mounted.

To read the decoded log with `grep`, set `LC_ALL=C`: MacRoman names are not UTF-8.

## Revisions

| Date | Revision |
| --- | --- |
| 17 October 2026 | Written. |
| 18 October 2026 | Filed by topic as FN-02; links and file names updated. |
