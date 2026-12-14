# FN-07 · Colour icon of the volume under System 7

[Français](../../fr/notes/fn-07-volume-colour-icon.md)

Bench: Snow v1.5.0, SE/30 with 8 MB under System 7.0.1 (image `se30-701-enet.hda`) and Plus with 4 MB under System 6.0.8 (network image); then Snow v1.6.0 and revision `85608d8`, LC under 7.0.1 at 256 colours; real Finder, witness Samba 4.19, diagnostic profile (MambaTrace). Base revision `e492910` plus this change, version `0.7.0d26`. Status: run in emulation, on a black-and-white screen, then on the LC's colour screen.

## Purpose

The `.Mamba` driver gives the Finder only a black-and-white volume icon (`Control` 21 and 22, [DV-01](dv-01-volume-icon-and-driver.md)). Under System 7, the SMB volume also presents at its root an invisible "Icon\r" file, served from memory, whose resource fork holds the 'ICN#', 'icl8' and 'icl4' −16455, and sets `kHasCustomIcon` (`$0400`) in the `frFlags` of the root folder ([finder.md](../how-it-works/finder.md)). Under System 6, neither the file nor the flag is presented. In the same change, the Chooser's "New…" button becomes "Other…", and the icon of the connection dialogs is drawn by `PlotIconID` under System 7. This note checks that these three points work without regression.

## MambaTest checks

MambaTest checks, on the `temoin-flux` and `temoin-ad` shares ([smb_server_tests.c](../../../src/test_app/smb_server_tests.c)):

- the number of root items: five under System 7, four under System 6;
- under System 7, `kHasCustomIcon` on the root, and "Icon\r" invisible, of type `icon`, creator `MACS`, with a resource fork of 2,150 bytes; then the reading of the 'icl8' −16455 by the Resource Manager (`OpenRFPerm` then `Get1Resource`);
- under System 6, the absence of the flag and `fnfErr` for "Icon\r".

```bash
scripts/network-bench.sh
```

```bash
MAMBA_MACHINE=SE30 MAMBA_NETWORK_IMAGE=build/snow/reseau/se30-701-enet.hda MAMBA_NETWORK_PRAM=build/snow/reseau/pram-se30-701.bin scripts/network-bench.sh
```

| System | Exit code | Checks | Readings |
| --- | --- | --- | --- |
| 6.0.8, Plus | 0 | 203 of 203 | root `frFlags` `$0100`, "Icon\r" `fnfErr` (−43) |
| 7.0.1, SE/30 | 0 | 205 of 205 | root `frFlags` `$0500`, "Icon\r" found, 'icl8' −16455 of 1,024 bytes |

Before MambaTest was updated, the root item count failed three times under 7.0.1, since it expected four items: the added "Icon\r" file made the difference.

## Finder

The System 7.0.1 Finder was followed on the SE/30: opening the startup disk, launching MambaTest in connect mode, which mounts `temoin`, then opening the volume.

```bash
MAMBA_SECONDS=90 MAMBA_FINDER=1 MAMBA_MACHINE=SE30 MAMBA_NETWORK_IMAGE=build/snow/reseau/se30-701-enet.hda MAMBA_NETWORK_PRAM=build/snow/reseau/pram-se30-701.bin scripts/network-bench.sh --double-click 472,52,30000 --double-click 40,140,40000 --double-click 470,250,62000 --screenshot-at 85000
```

The requests received by the hook are captured by stopping the run just after the mount (`MAMBA_SECONDS=50`, without opening the volume) with `--dump-deref 3F2,-4,41D0`. The trace log keeps only 400 entries: beyond that, the Finder's repeated `GetVolInfo` calls cover the mount.

**Observed** (exit code 0):

- The `temoin` volume appears on the desktop with the Mamba icon. On a black-and-white screen, the 'ICN#' −16455 of "Icon\r" is the very image the driver returns: the screenshot therefore does not tell which of the two the Finder drew.
- The volume window lists the ten items of the share; neither "Icon\r" nor the Desktop appears.
- Just after the mount, the hook receives a `GetCatInfo` of the root, then two resource fork openings: the first, left open, is read twice; the second is read four times then closed. The trace log does not record the name passed to `OpenRF`. The first is probably the Desktop, the second "Icon\r", whose header, map and resources the Resource Manager reads, but the record does not prove it.

Under System 6.0.8, on the Plus, the same opening of the volume shows the same list, without "Icon\r":

```bash
MAMBA_SECONDS=100 MAMBA_FINDER=1 scripts/network-bench.sh --double-click 472,52,26000 --double-click 112,105,32000 --screenshot-at 70000 --double-click 472,170,75000 --screenshot-at 95000
```

## Chooser

The Mamba entry is chosen in the Chooser, then "Other…" opens the connection dialog.

```bash
MAMBA_CHOOSER=1 MAMBA_SECONDS=55 scripts/network-bench.sh --drag 20,9,40,123,26000 --click 98,250,38000 --screenshot-at 44000 --click 385,178,46000 --screenshot-at 53000
```

```bash
MAMBA_CHOOSER=1 MAMBA_SECONDS=70 MAMBA_MACHINE=SE30 MAMBA_NETWORK_IMAGE=build/snow/reseau/se30-701-enet.hda MAMBA_NETWORK_PRAM=build/snow/reseau/pram-se30-701.bin scripts/network-bench.sh --drag 20,9,40,110,30000 --click 85,128,46000 --click 414,267,58000 --screenshot-at 66000
```

**Observed** (exit code 0, under 6.0.8 and 7.0.1): the button reads "Other…" and opens the server, user and password dialog. The Mamba icon is at the top left, with the version `v0.7.0d26` at the bottom right. In the Apple menu of the 7.0.1 image, the Chooser is at height 110.

## Colour screen: LC

Snow v1.6.0 adds the Macintosh LC, whose built-in video shows up to 256 colours with 512 KB of VRAM. The SE/30's 7.0.1 image starts on it with ROM `350EACF0`, and the PRAM `pram-lc-701.bin` designates EtherTalk. The depth chosen in the Monitors control panel is not kept from one run to the next: each run sets it by clicks, 256 colours.

Mount by MambaTest, then switch to 256 colours with the volume already mounted:

```bash
MAMBA_SECONDS=150 MAMBA_FINDER=1 MAMBA_MACHINE=LC MAMBA_NETWORK_IMAGE=build/snow/reseau/se30-701-enet.hda MAMBA_NETWORK_PRAM=build/snow/reseau/pram-lc-701.bin scripts/network-bench.sh --double-click 600,52,30000 --double-click 40,140,40000 --screenshot-at 78000 --drag 20,9,40,126,82000 --double-click 366,140,100000 --click 116,105,118000 --click 176,119,122000 --click 113,51,126000 --click 13,36,130000 --screenshot-at 145000
```

Switch to 256 colours, then "Other…" in the Chooser:

```bash
MAMBA_CHOOSER=1 MAMBA_SECONDS=125 MAMBA_MACHINE=LC MAMBA_NETWORK_IMAGE=build/snow/reseau/se30-701-enet.hda MAMBA_NETWORK_PRAM=build/snow/reseau/pram-lc-701.bin scripts/network-bench.sh --drag 20,9,40,126,30000 --double-click 366,140,50000 --click 116,105,68000 --click 176,119,72000 --click 113,51,76000 --click 13,36,80000 --drag 20,9,40,110,86000 --click 148,163,100000 --click 478,302,112000 --screenshot-at 120000
```

**Observed** (exit code 0, with Snow v1.6.0 fixed locally, then with revision `85608d8`, [BN-05](bn-05-snow-main-branch.md)):

- At 256 colours, the `temoin` volume shows the colour icon of "Icon\r", whether the volume was mounted before or after the change of depth. MambaTrace's "Mamba" RAM volume keeps its driver's black-and-white icon, as expected: it presents no "Icon\r" file.
- In the first run, the icon of the connection dialog stayed black and white. `GetNewDialog` opens a dialog in a colour graphics port only if a `'dctb'` of the same ID exists; without one, the port is black and white, and `PlotIconID` draws the `ICN#` there. An empty `'dctb'` (the default colours) is added to the connection and share dialogs ([mamba_chooser.r](../../../src/chooser/mamba_chooser.r)); the Dialog Manager ignores it without Color QuickDraw (Inside Macintosh V-278). The dialog icon is then in colour.

## Limits

- The colour rendering has only been seen in emulation, on the LC; it remains to be seen on a real Macintosh with a colour screen.
- The hook record does not name the file whose resource fork is read after the mount.
- System 7.5 and the real SE/30 have not been tried.

## Revisions

| Date | Revision |
| --- | --- |
| 14 December 2026 | Written. |
| 14 December 2026 | LC colour screen: volume and dialog icons seen in colour, dialog `'dctb'` added. |
