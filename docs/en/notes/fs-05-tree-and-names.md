# FS-05 · Tree and names

[Français](../../fr/notes/fs-05-tree-and-names.md)

Bench: Snow v1.5.0, Macintosh Plus, 4 MB, "6.0.8" image (`SysEnvirons`: `$0607`). Status: run in emulation.

**Sources** (read-only): `OS/HFS/TFSVOL.a` (`DtrmV1`, `OpenWDTrap`, `PickWDCB`, `CloseWDTrap`, `GetWDInfoTrap`, `GetVolInfo`, `SetUpWDCB`), `TFS.a` (`_HFSDispatch` table), `FSEqu.a`, `FSPrivate.a`, Inside Macintosh IV-99 and IV-155.

- **WDCB**: array pointed to by `WDCBsPtr` (`$372`), a size word then 16-byte blocks (`WDVCBPtr`, `WDDirID`, `WDCatHint`, `WDProcID`). WD refnum = offset in the array + `WDRfnMin` (-32767), up to `WDRfnMax` (-4096). The block at offset 2 is the default WDCB: `DtrmV1` takes it when `ioVRefNum` is 0.
- **`OpenWD`**: on an external volume, the request reaches the hook; HFS returns the vRefNum for the root and creates a WDCB for any other folder, reusing the one with the same volume, folder and `ioWDProcID`.
- **`SetupWDCB`** (selector `$0D` of `_HFSDispatch`, with `SetupDef` `$0E` and `ReadWDCB` `$0F`): "raw" calls, added in September and October 1985 "for external file system support". They do not go through `FSQueue` and can therefore be made from the hook. Given `ioVRefNum`, `ioWDDirID` and `ioWDProcID`, `SetupWDCB` picks or reuses a WDCB and returns the WD refnum.
- **`CloseWD`**: the File Manager calls the external file system with D1 = WDCB "WITHOUT clearing WDCB"; it is up to the external file system to set `WDVCBPtr` to zero.
- **`GetWDInfo`**: the File Manager itself copies the vRefNum, dirID, procID and volume name, then calls the external file system (D1 = WDCB, or 0 for a vRefNum).
- **`GetVolInfo`**: `TFSVCBTst` compares `vcbSigWord` with `$4244`. For a volume with an HFS signature, the File Manager fills the block from the VCB, then calls the external file system; A3 designates the WDCB if the call targets a WD, and the HFS variant has already put the volume's vRefNum back into `ioVRefNum`. HFS would replace `ioVNmFls` by the folder's valence; on an external volume it skips this step, which the external file system must perform.

**Volume signature, observed under Snow**: with `vcbSigWord` = `'MM'`, the System 6 Finder treats the volume as flat. It enumerates it only with indexed `GetFileInfo`, which does not see folders, and the window shows only the files of the root. With `$4244`, it asks for `GetVolInfo`, then enumerates with `GetCatInfo` and sees the folders. `vcbFSID` = `'MM'` is enough to route requests to the hook.

**Finder Info, observed under Snow**:
- without the `fInited` bit (`$0100`) of `fdFlags` and `frFlags`, the Finder arranges the icons itself and ignores `fdLocation`;
- with this bit, it respects the positions; it then also reads `frView`, 0 giving a "by Name" list and `$0100` the icon view;
- `frRect` sets the folder's window.

**Implementation**: read-only node table (CNID, parent, MacRoman name, sizes, type/creator, position).
- Starting folder: non-zero `ioDirID` in an HFS call (bit `$0200` of `ioTrap`, or `_HFSDispatch`), otherwise the WDCB designated by `ioVRefNum` or the default WDCB, otherwise the root.
- Pathnames: simple name, partial (`:a:b`, `::` for the parent) or full (`Mamba:a:b`). An element longer than 31 bytes returns `bdNamErr`; nothing is truncated.
- Names compared as by HFS: case ignored, accents significant (MacRoman lowercase `$87`–`$9F`, æ, ø, œ mapped to their uppercase).
- `GetCatInfo` enumerates files and folders, `GetFileInfo` files only.
- `OpenWD` goes through `SetupWDCB` with a parameter block of MambaTrace's own; `CloseWD` releases the WDCB; `GetWDInfo` leaves the File Manager's values; `GetVolInfo` corrects the valence for a WD.
- Witness tree: root (Desktop, Dossier, Lisez-moi); Dossier ("Été à Cupertino", 31-byte name, Sous-dossier); Sous-dossier ("Gros fichier", 8 MB computed from the position).

**Observed on 16 October 2026** (Snow, Plus, "6.0.8" image):
- MambaTest, **33 checks** with and without AppleShare: full pathname down to the large file, enumeration of Dossier, `OpenWD` and reuse of the WD refnum (-32717), `GetWDInfo`, `GetVolInfo` on the WD (valence 3), accented name in lowercase through the WD, partial pathnames and `::`, default volume on a WD, 31-byte name accepted and 32-byte name refused (`bdNamErr`), `dirNFErr` and `fnfErr` errors, read at 6,000,000 and end of file of the large file, `CloseWD` then WD refnum invalid;
- real Finder: "Mamba" window with two items, "Dossier" as icons at the given positions with "Été à Cupertino" displayed correctly, "Sous-dossier", Get Info of "Gros fichier": "8,388,608 bytes used, 8,192K on disk", dates of 16 October 2026, Locked;
- the Finder never calls `OpenWD` while navigating: it uses `GetCatInfo` with dirIDs.

Limits: fixed tree compiled into the INIT; "Where:" shows "Mamba, Mamba", the volume then the driver's string; enumeration in table order, not HFS order; no third-party application has yet opened a file in a subfolder.

## Revisions

| Date | Revision |
| --- | --- |
| 16 October 2026 | Written. |
| 18 October 2026 | Filed by topic as FS-05; links and file names updated. |
