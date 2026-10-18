# FN-05 · List view by name

[Français](../../fr/notes/fn-05-list-view-by-name.md)

Bench: Snow v1.5.0, Macintosh Plus, 4 MB, System 6.0.8, real Finder, witness Samba 4.19 and macOS file sharing. Base revision `58a4744` plus this change. Status: run in emulation.

## Purpose

Until now, Mamba gave every folder the icon view. In a folder of a hundred items, such as the root of the "Mac Classic" share ([SM-09](sm-09-macos-file-sharing.md)), the icon grid forces scrolling the window both ways, and long names are cut in it. This note establishes the `frView` value that gives the list view by name, then compares the opening time of a 200-file folder in both views.

## `frView` values

Inside Macintosh and the available interfaces describe `frView` only as a word ("folder view") and give no constant. The values were tried on the root of "Mac Classic":

| `frView` | Window shown by the System 6.0.8 Finder |
| --- | --- |
| `$0100` | icons (value used until now) |
| `$0200` | list sorted by name ("Name" column underlined) |
| `$0300` | list sorted by date ("Last Modified" column underlined) |

Mamba now gives `$0200` to every folder of the SMB volume ([smb_volume.c](../../../src/extension/smb_volume/smb_volume.c)). The RAM volume is not changed.

## Icon positions

In list view, the Finder does not use `fdLocation`. Mamba nevertheless keeps providing the `fInited` bit and the grid computed from the rank ([FN-03](fn-03-folder-opening-performance.md)): the "View" menu can switch back to icons, and the locked volume does not keep that choice. Without these positions, the Finder would compute the layout again at every opening. Their cost is one calculation per item, with no request and no extra memory.

## Opening time

Opening `Dossier-200` of the `temoin` share, TeachText 1.2 on the startup disk, screenshots every 2 seconds of emulated time after the double-click:

```bash
MAMBA_APPLICATIONS=build/snow/applications/TeachText-1.2.bin MAMBA_FINDER=1 MAMBA_SECONDS=150 scripts/network-bench.sh --double-click 472,52,26000 --double-click 112,105,32000 --double-click 472,170,75000 --double-click 120,135,105000 --screenshot-at 112000 --screenshot-at 114000
```

The complete command adds a screenshot every 2 seconds up to 146,000 ms. In icon view, the double-click is at 208,105.

| View | Window open | Contents drawn |
| --- | ---: | ---: |
| List by name (`$0200`) | 31 s | 33 s |
| Icons (`$0100`) | 29 to 31 s | 31 s |

Both views take the same time. The "Kind" column shows "TeachText 1.2 document" with no visible delay. These durations are three times longer than the 8 to 15 seconds measured with icons in FN-03; the difference was not analysed here.

## Limits

- Run in emulation, on the Plus only.
- The System 7 Finder was not tried with these values.
- The opening time of a 200-file folder has tripled since FN-03; its origin remains to be measured.

## Revisions

| Date | Revision |
| --- | --- |
| 18 October 2026 | Written. |
