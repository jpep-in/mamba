# SM-03 · SMB volume

[Français](../../fr/notes/sm-03-smb-volume.md)

Experiment of the note [Where and when to run the SMB client](sm-01-smb-client-placement.md). Bench: Snow v1.5.0, Plus with 4 MB and SE/30 with 8 MB, System 6.0.8, witness Samba 4.19. Status: run in emulation.

Second volume, served over SMB: enumeration of the root, `Open` and `Read` of `temoin-64k.txt` by MambaTest, then display and opening by the Finder. Measure the longest wait in the hook and the stack used.

- **Result, 17 October 2026**, in emulation (Snow, Plus and SE/30, System 6.0.8, base revision 3d1196f plus this change). Nothing was run on hardware, nor under 6.0.7 or 7.0.1: the network bench has only a 6.0.8 image.
- **Volume** ([smb_volume](../../../src/extension/smb_volume)). After the connection (`Control` 129), MambaTrace mounts a second volume on its own drive (dQFSID `'MM'`):
  - `vRefNum` -78, signature `$4244`, locked (`vcbAtrb` `$8080`), named after the share;
  - the hook passes it `MountVol` on this drive and any request whose `ReqstVol` designates its VCB;
  - served: `GetCatInfo`, `GetFileInfo`, `Open`, `OpenRF`, `Read`, `GetEOF`, `GetFPos`, `SetFPos`, `Close`, `GetVolInfo`, `UnmountVol`, `OpenWD` of the root;
  - any write returns `wPrErr`.
- **Nodes**:
  - a table of 512 nodes, folders listed on demand by `smb2_opendir`;
  - UTF-8 names to MacRoman (ASCII and Latin-1). A name with `:` or longer than 31 bytes is skipped and counted, not truncated;
  - the UTF-8 name is kept, in the libsmb2 block, only if it differs from the MacRoman name;
  - table or block full: the partial list is removed and the folder returns `memFullErr`, rather than a false valence;
  - type and creator from the extension (`.txt` → `TEXT`/`ttxt`), pending `AFP_AfpInfo`;
  - the `Desktop` file the Finder requires on a locked volume is synthesised.
- **MambaTest** (`scripts/network-bench.sh`): 74 checks out of 74, on the Plus as on the SE/30. It checks:
  - the enumeration of the root, and the valence 200 of `Dossier-200`;
  - reading `temoin-64k.txt` with `FSRead` (4 KB blocks), `cksum` 1434117245;
  - the write refusal;
  - unmounting, refused while a file is open;
  - the uninstall refusal while the volume is mounted.
- **The network tests now run before those of the RAM volume**, which end with the uninstall. The uninstall also removes the SMB drive.
- **Real Finder.** `MAMBA_FINDER=1 scripts/network-bench.sh` keeps the real Finder and places MambaTest at the root, in connect-only mode ("Mamba Connect" file, in the manner of the Chooser). A double-click on MambaTest connects and mounts, then returns to the Finder; the "temoin" icon appears on the desktop. Then observed:
  - the volume's window: padlock, 3 items, TeachText icons;
  - `Dossier-200` opened with its 200 items;
  - `Lisez-moi.txt` opened by double-click. The Finder, then TeachText 1.2, warn that the document is locked, then TeachText displays "Fichier temoin Mamba.".

  Command of the latest run (18 October 2026; with seven items at the root of the share, `Lisez-moi.txt` is at 346,105):
  ```
  MAMBA_APPLICATIONS=build/snow/applications/TeachText-1.2.bin MAMBA_FINDER=1 MAMBA_SECONDS=205 scripts/network-bench.sh --double-click 472,52,26000 --double-click 112,105,32000 --double-click 472,170,75000 --double-click 346,105,125000 --click 113,167,165000 --click 149,219,185000 --screenshot-at 203000
  ```
- **Measurements**, through `Status` 129 of the `.Mamba` driver, after MambaTest's tests:

  | | Plus | SE/30 |
  | --- | ---: | ---: |
  | Private stack touched (of 32 KB) | 5,676 bytes | 5,756 bytes |
  | Longest request in the hook | 1,122 ticks | 568 ticks |
  | 64 KB read with `FSRead` | 4,180 ticks | 1,926 ticks |
  | libsmb2 block peak (of 128 KB) | 110,972 bytes | 110,972 bytes |

  The durations are Snow's, distorted by its NAT ([libsmb2 on MacTCP](nt-02-libsmb2-on-mactcp.md#durations-what-snow-distorts)); they are only valid for comparison. The longest request is the listing of `Dossier-200`. Reading with `FSRead` costs one SMB request per 4 KB block (read-ahead added in SM-04).
- **Limits observed**:
  - **block**: the peak comes from listing 200 entries, which libsmb2 keeps entirely in memory until `smb2_closedir` (solved by SM-04);
  - **deferred CmdDone**: the "put back in FSQueue" check depends on when the VBL task wakes up relative to MambaTest's calls. It failed once in five runs, once MacTCP was active;
  - **not done yet**: subfolder WDCBs (`OpenWD` outside the root returns `dirNFErr`), resource forks, server Finder Info, network loss, disconnection on unmount. A size of more than 2 GB is still reduced to `$7FFFFFFF`;
  - the capacity shown (32 MB) comes from fixed VCB values, not from the server.
- **`sysz`** raised to 512 KB for the SMB volume's code and its node table.

## Revisions

| Date | Revision |
| --- | --- |
| 17 October 2026 | Written. |
| 18 October 2026 | Filed by topic as SM-03; links and file names updated. |
| 18 October 2026 | The share root has changed since: the current coordinates of the Finder tests are in [FN-04](fn-04-document-types-and-applications.md). |
| 19 October 2026 | Bench memory corrected: the emulated SE/30 has 8 MB. |
