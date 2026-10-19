# FN-03 · Folder opening performance

[Français](../../fr/notes/fn-03-folder-opening-performance.md)

Experiment of the note [Where and when to run the SMB client](sm-01-smb-client-placement.md). Bench: Snow v1.5.0, Plus with 4 MB and SE/30 with 8 MB, System 6.0.8, witness Samba 4.19. Status: run in emulation.

Same day, same bench. Three changes, each one measured.

- **AAPL `readdirattr`.** The connection's first CREATE, the listing of the root at mount time, carries a 24-byte `AAPL` create context:
  - command `SERVER_QUERY`;
  - bitmap `SERVER_CAPS`;
  - client capability `SUPPORTS_READ_DIR_ATTR`.

  Format taken from Samba 4.19: `libcli/smb/smb2_create_ctx.h`, `vfs_fruit.c` (`check_aapl`), `smb2_trans2.c` (`smbd_marshall_dir_entry`). If the server returns this bit, listings switch to `FILE_ID_BOTH_DIRECTORY_INFORMATION`, decoded by Mamba. The short-name area then carries:
  - the size of the resource fork (8 bytes);
  - 16 bytes of compressed Finder Info: type, creator, flags, then extended flags and date.

  There is no longer a request per file. A server without AAPL keeps the batches. Samba accepts: `readdirattr 1`, on Plus and SE/30. MambaTest series: **40 → 18 SMB requests**, libsmb2 block peak **98 → 73 KB**, longest request 1,280 → 1,055 ticks.
- **Linear enumeration.** `child_at` resumes after the last index served (cursor invalidated whenever the table changes), and `node_new` starts from a free-slot index. Enumerating 200 files by index no longer walks the 512-node table 200 times.
- **Icon positions.** The volume is locked, so the Finder cannot write the positions it computes, and starts again at every opening. Mamba now provides `fInited`, a grid of 6 columns with a 64-point pitch based on the rank in the listing, an icon view (`frView` $0100) and a window rectangle.

  | Opening `Dossier-200` in the Finder (Plus, emulated time after the double-click) | Duration | Traffic after the double-click |
  | --- | ---: | --- |
  | Finder Info batches (MF-01) | 175 to 290 s | 25 batches of 8 files |
  | AAPL, without positions | 80 to 100 s | none: the listing took place when the root was opened |
  | AAPL and positions | **8 to 15 s** | none |

  The `--pcap` capture showed that with AAPL there is no traffic at all after the double-click. The remaining time was local computation. Snow's trap history did not identify its author: the same `_UnionRect` pattern appears in the Finder's idle loop. The measurement with and without positions settles it.
- TeachText still opens `Lisez-moi.txt`; MambaTest passes 81 checks out of 81.
- The raw throughput test silently ignored a connection failure (one test missing from the summary, observed once). It is now counted as a failure.
- **Still to measure**: the share of the opening due to Mamba (enumeration in the hook) and to the Finder (drawing 200 icons), preferably on hardware.

## Revisions

| Date | Revision |
| --- | --- |
| 17 October 2026 | Written. |
| 18 October 2026 | Filed by topic as FN-03; links and file names updated. |
| 19 October 2026 | Bench memory corrected: the emulated SE/30 has 8 MB. |
