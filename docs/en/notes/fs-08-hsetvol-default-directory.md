# FS-08 · `HSetVol` and the default directory

[Français](../../fr/notes/fs-08-hsetvol-default-directory.md)

Bench: Snow v1.5.0, Plus with 4 MB and SE/30 with 8 MB, System 6.0.8; 6.0.7 and 7.0.1 as controls. Base revision `0d59620` plus this change. Status: run in emulation.

## Purpose

When TeachText is launched from the share, the Finder calls `HSetVol` on the SMB volume, and Mamba used to answer `paramErr` ([FN-04](fn-04-document-types-and-applications.md)). This note establishes from the sources what an external file system must do with this call, then checks Mamba's answer on the RAM volume and on the SMB volume.

## Sources

Read in `OS/HFS/TFSVOL.a`, `TFSDIR3.a`, `TFS.a` and the `FSEqu.a`, `FSPrivate.a` headers of the study repository, read-only; no line is copied from them. Found in the sources:

- **Routing.** `SetVolTrap` branches to `SetDir` when the trap's HFS bit is set; `SetDir` is also selector 3 of `_HFSDispatch`. The non-HFS variant (`SetVol`) is handled entirely by the File Manager and never reaches an external volume.
- **Resolution.** `SetDir` calls `FndFilName`. It determines the volume through `DtrmV3` (volume name, else `ioVRefNum`: drive, vRefNum, WD refnum, or 0 for the default WDCB), keeps the dirID of the WDCB if any, or `ioDirID` if the name carries no volume prefix. Then `ExtOffLinCk` stores the VCB in `ReqstVol` and returns `extFSErr` for a volume whose `vcbFSID` is non-zero, before any catalog access. `CmdDone` then calls `ToExtFS`: the external volume receives the request with the pathname unresolved.
- **Expected effect** (`SetDefDir`, `SetDefWDCB`): a folder, else `dirNFErr`; `DefVRefNum` (`$384`, `FSPrivate.a`) receives the volume's vRefNum, never the WD refnum supplied, since the folder may have been reached by a pathname relative to that WD; `DefVCBPtr` (`$352`, `FSEqu.a`) receives the VCB; the default WDCB, at offset 2 of the `WDCBsPtr` array, receives `WDVCBPtr`, `WDDirID`, `WDCatHint` set to 0 and `WDProcID` copied from `ioWDProcID` (offsets 0, 4, 8, 12 according to `FSEqu.a`).
- **Call provided for the external file system.** `SetupDef`, selector `$0E` of `_HFSDispatch`, added on 26 September 1985 "for external FS support" alongside `SetupWDCB` (`$0D`). It does not go through `FSQueue`, accepts only `ioVRefNum`, `ioDirID` and `ioWDProcID`, and has exactly the effect above. Mamba uses it, as it already uses `SetupWDCB` for `OpenWD`, rather than writing low memory itself.
- **Answer.** No convention of its own: the hook returns its result in D0 and `CmdDone` posts it. `HGetVol` (`GetDir`) and `GetVol` read only `DefVRefNum` and the default WDCB; they do not reach the external volume.

## Implementation

[smb_volume.c](../../../src/extension/smb_volume/smb_volume.c) and [ram_catalog_calls.c](../../../src/extension/ram_volume/ram_catalog_calls.c) serve trap `$15` (HFS variant) and selector 3: the folder is resolved by the same routine as the other calls by name, a file gives `dirNFErr`, then `set_default_directory` ([file_manager.c](../../../src/extension/file_manager.c)) calls `SetupDef` on a static parameter block of the extension, with the volume's vRefNum, the dirID found and the caller's `ioWDProcID`.

MambaTest checks, on each volume: `HSetVol` to the root, then to a named folder; after each, `HGetVol` returns the volume's vRefNum in `ioVRefNum` and `ioWDVRefNum` and the expected dirID, `GetVol` the same vRefNum and the volume name; a file opened by its name alone with `ioVRefNum` 0 is read in that folder. On the RAM volume, `HSetVol` relative to a WD also returns the vRefNum and not the WD refnum, and a file or a missing name are refused (`dirNFErr`, `fnfErr`) without changing the default directory. On the SMB volume, the folder is also named by its dirID alone, and a file is refused. The original default directory is restored after each group.

## Results

System matrix (`scripts/snow-matrix.sh`, RAM volume, diagnostic profile): exit code 0 in all six cells, 57 checks out of 57 in each.

| Machine | 6.0.8 | 6.0.7 | 7.0.1 |
| --- | --- | --- | --- |
| Plus | 57/57 | 57/57 | 57/57 |
| SE/30 | 57/57 | 57/57 | 57/57 |

Log, identical in the six cells: `HGetVol vref=-77 volume=-77 dir=2` after the root, `dir=20` after `Dossier`, `dir=22` after `Sous-dossier` relative to the WD, `GetVol vref=-77` each time; open by relative name, 23 bytes read; file refused with -120, missing name with -43, dirID unchanged.

Network bench (`scripts/network-bench.sh`, witness Samba): exit code 0 in all four runs. The three new SMB checks pass everywhere: `HGetVol` returns `-78` and the dirID of `Dossier-200` after `HSetVol` by name and by dirID, `Fichier-150.txt` is read by its name alone (12 bytes), a file is refused with -120.

| Profile | Plus | SE/30 |
| --- | --- | --- |
| Diagnostic (`MambaTrace.bin`) | 118/118 | 118/118 |
| Production (`Mamba.bin`) | 61/61 | 61/61 |

Before this change, these profiles counted 111 and 58 checks ([FN-04](fn-04-document-types-and-applications.md)); the difference is the seven checks of the diagnostic profile and the three of the production profile.

**Real Finder.** Run B of FN-04 was repeated on the Plus and the SE/30, with the hook log. Since the volume window now opens as a list by name ([FN-05](fn-05-list-view-by-name.md)), `TeachText 1.2` is double-clicked on its row, at 100,216, instead of 272,165; the log is taken over `41D0` bytes, since `FD0` holds only its first 95 entries:

```bash
MAMBA_FINDER=1 MAMBA_SECONDS=215 scripts/network-bench.sh --double-click 472,52,26000 --double-click 112,105,32000 --double-click 472,170,75000 --screenshot-at 105000 --double-click 100,216,110000 --screenshot-at 145000 --keys "150000,{cmd-W}" --keys "155000,{cmd-O}" --screenshot-at 172000 --double-click 162,195,175000 --click 149,219,195000 --screenshot-at 210000 --dump-deref 3F2,-4,41D0
```

| Finding | Plus | SE/30 |
| --- | --- | --- |
| Exit code | 0 | 0 |
| `A215 SetVol`, vRefNum -78, just before the `OpenRF` of `TeachText 1.2`: answer | 0 (entry 85) | 0 (entry 86) |
| TeachText launched from the share, "Untitled" window | observed | observed |
| Open dialog on "temoin", `Lisez-moi.txt` opened, "Fichier temoin Mamba." | observed | observed |

The other negative answers in the log do not come from this change: `GetVolParms` (-50, call not served), `GetCatInfo` of `TeachText 1.2` outside its folder (-43), `Open` of `Lisez-moi.txt` for writing (-54, then opened read-only), `OpenRF` of "Untitled" (-43).

## Limitations

- Run in emulation only.
- No application tried depends on the default directory set by the Finder: TeachText already launched despite the refusal.
- `HSetVol` on a Mamba volume follows the HFS rule: after an `HSetVol` to a folder, `GetVol` returns the volume's vRefNum, and a `SetVol` on that value brings the default directory back to the root. This is HFS behaviour, which older applications often do not expect.

## Revisions

| Date | Revision |
| --- | --- |
| 19 October 2026 | Written. |
| 19 October 2026 | Bench memory corrected: the emulated SE/30 has 8 MB. |
