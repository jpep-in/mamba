# FN-04 · Document types and an application launched from the share

[Français](../../fr/notes/fn-04-document-types-and-applications.md)

Bench: Snow v1.5.0, Plus with 4 MB and SE/30 with 8 MB, System 6.0.8, real Finder, witness Samba 4.19 (`temoin` share), diagnostic profile. Base revision `dd58255` plus this change. Status: run in emulation.

## Purpose

Until now, a single document of the share, a text file recognised by its extension, had been opened from the Finder, and only on a Plus ([SM-03](sm-03-smb-volume.md)). This note checks, on Plus and SE/30:

- a text document whose type and creator come from the server (`AFP_AfpInfo` stream);
- a document of another type, opened by another application;
- an application launched from the share, that is, whose code the Segment Loader loads from the resource fork served by Mamba;
- a document opened through that application's open dialog (Standard File).

## Applications and documents

The applications come from the user's MacPack image (`MacPack-20240825-RC1/boot.dsk`), extracted in MacBinary format into `build/snow/applications/`, outside Git:

| Application | Location in the image | Declared types (`FREF`) |
| --- | --- | --- |
| TeachText 1.2 | `:Utilities:Text/PDF:TeachText:` | `APPL`, `TEXT`, `ttro` |
| MacPaint 1.5 | `:Applications:Graphics:MacPaint:` | `APPL`, `PNTG` |

TeachText 1.2 does not declare the `PICT` type. A first attempt with a `PICT`/`ttxt` document on the share ended with the alert "TeachText cannot display this kind of document."; the graphics document kept is therefore a MacPaint document.

The `temoin` share receives two more files:

- **`Dessin`**, a MacPaint document written by [entrypoint.sh](../../../scripts/samba/entrypoint.sh): a 512-byte header of zeros, then 720 rows of 72 bytes each compressed separately by PackBits, white except for a 64-point black rectangle on rows 100 to 199 (2,352 bytes). Its Finder Info `PNTG`/`MPNT` is in the `AFP_AfpInfo` stream.
- **`TeachText 1.2`**, copied when the witness Samba starts by [share-application.py](../../../scripts/samba/share-application.py) when `build/snow/applications/TeachText-1.2.bin` exists: empty data fork, Finder Info `APPL`/`ttxt` in `AFP_AfpInfo` (`fInited` bit cleared), 19,052-byte resource fork in `AFP_Resource`. The application is part of neither the repository nor the container image.

The share root then holds ten visible items, in this listing order: `Archive.sit`, `Avec-ressources`, `Dossier-200`, `Dossier-400`, `Lisez-moi.txt`, `Noms`, `PHOTO.JPG`, `temoin-64k.txt`, `Dessin`, `TeachText 1.2`.

## Method

```bash
scripts/samba.sh start
```

**Run A**, TeachText and MacPaint on the startup disk. The Finder opens `Avec-ressources` (`TEXT`/`ttxt` from the server), then `Dessin`. After ⌘Q in TeachText, the volume window is reopened:

```bash
MAMBA_APPLICATIONS=build/snow/applications/TeachText-1.2.bin,build/snow/applications/MacPaint-1.5.bin MAMBA_FINDER=1 MAMBA_SECONDS=300 scripts/network-bench.sh --double-click 472,52,26000 --double-click 236,105,32000 --double-click 472,170,75000 --screenshot-at 105000 --double-click 148,105,110000 --click 113,167,150000 --click 149,219,170000 --screenshot-at 185000 --keys "190000,{cmd-Q}" --double-click 472,170,205000 --screenshot-at 220000 --double-click 208,165,225000 --click 113,167,265000 --screenshot-at 295000
```

**Run B**, no application on the startup disk. The Finder launches `TeachText 1.2` from the share; ⌘W closes the empty window, ⌘O opens the dialog, and `Lisez-moi.txt` is opened from it:

```bash
MAMBA_FINDER=1 MAMBA_SECONDS=215 scripts/network-bench.sh --double-click 472,52,26000 --double-click 112,105,32000 --double-click 472,170,75000 --screenshot-at 105000 --double-click 272,165,110000 --screenshot-at 145000 --keys "150000,{cmd-W}" --keys "155000,{cmd-O}" --screenshot-at 172000 --double-click 162,195,175000 --click 149,219,195000 --screenshot-at 210000
```

Each run is made once with `MAMBA_MACHINE=Plus` and once with `MAMBA_MACHINE=SE30`. The list of requests received by the hook adds `--dump-deref 3F2,-4,FD0` and is read with `scripts/trace-log.py`.

Coordinates, on the 512 × 342-point screen of both machines:

| Target | Run A | Run B |
| --- | --- | --- |
| MambaTest in the startup disk window | 236,105 | 112,105 |
| "temoin" volume icon on the desktop | 472,170 | 472,170 |
| `Avec-ressources`; `Lisez-moi.txt` | 148,105; 354,105 | — |
| `Dessin`; `TeachText 1.2` | 208,165; — | —; 272,165 |
| OK button of the Finder alert; of TeachText | 113,167; 149,219 | —; 149,219 |
| `Lisez-moi.txt` in the open dialog | — | 162,195 |

## Results

Both runs end with exit code 0 on both machines; the screenshots are identical from the Plus to the SE/30.

| Step | Plus | SE/30 |
| --- | --- | --- |
| Volume window: 10 items; TeachText document icon for the `TEXT` files, MacPaint document icon for `Dessin`, generic application icon for `TeachText 1.2` | observed | observed |
| A: `Avec-ressources` opened by TeachText, "Fichier avec ressources." | observed | observed |
| A: `Dessin` opened by MacPaint 1.5, black rectangle in place | observed | observed |
| B: TeachText launched from the share, "Untitled" window | observed | observed |
| B: open dialog on "temoin", listing only folders and `TEXT` files (`Avec-ressources`, `Lisez-moi.txt`, `temoin-64k.txt`) | observed | observed |
| B: `Lisez-moi.txt` opened from the dialog, "Fichier temoin Mamba." | observed | observed |

Observations:

- **Lock alerts.** On each opening from the Finder, the Finder first warns that the document is locked. TeachText then shows its own alert; MacPaint shows none.
- **Volume window not reopened.** After ⌘Q in TeachText, the Finder comes back without reopening the volume window: window state cannot be saved on a locked volume. A new double-click on the icon reopens it.
- **TeachText 1.2 menus.** "New" and "Open…" stay dimmed while a window is open: the application handles one document at a time.
- **`HSetVol` refused.** When TeachText is launched from the share, the MambaTrace log shows an `HSetVol` on the volume (`$A215`), to which Mamba answers `paramErr` (-50). In the sources (`TFSVOL.a`, `SetDir`), the HFS variant of `SetVol` goes through `FndFilName`, which hands the request to the external file system of a foreign volume. Neither the SMB volume nor the RAM volume serves this call. The launch succeeds despite this refusal, and the open dialog opens on the right volume. Both volumes now serve this call, and run B, repeated, shows it accepted ([FS-08](fs-08-hsetvol-default-directory.md)).

## Regression checks

Since the share root changed, the network bench was run again:

| Test | Result |
| --- | --- |
| Diagnostic profile, SE/30 | 111 checks out of 111, exit code 0 |
| Diagnostic profile, Plus | 1st pass: 2 failures, the resident client got no connection (`err=-36`, `result=-111`); 2nd and 3rd passes: 111 checks out of 111, exit code 0 |
| Production profile, Plus | 58 checks out of 58, exit code 0 |

The connection refusal of the first pass on the Plus came from Snow's NAT, which ignored the TCP open of a local port reused by MacTCP ([SM-10](sm-10-intermittent-connection-refusal.md)).

## Limits

- Run in emulation only; durations are not measurements.
- Only two third-party applications, and documents at the share root; a document opened from a subfolder remains to be tried.
- `HSetVol` was not served during this test; it has been since [FS-08](fs-08-hsetvol-default-directory.md). Since [FN-05](fn-05-list-view-by-name.md), the volume window opens as a list: the coordinates of run B now hold only for the icon view.
- The application on the share shows a generic icon: the synthesised Desktop does not contain its `BNDL`, `FREF` and icons.

## Revisions

| Date | Revision |
| --- | --- |
| 18 October 2026 | Written. |
| 19 October 2026 | Origin of the connection refusal on the Plus, from SM-10. |
| 19 October 2026 | `HSetVol` served: pointer to FS-08, which repeats run B. |
| 19 October 2026 | Bench memory corrected: the emulated SE/30 has 8 MB. |
| 3 November 2026 | Bench paths updated: `scripts/samba.sh`, `scripts/samba/`, `scripts/netatalk/`; the libsmb2 probe is cited through ST-02. |
