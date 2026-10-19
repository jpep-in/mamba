# SM-04 · Chunked listing and read-ahead

[Français](../../fr/notes/sm-04-chunked-listing-and-read-ahead.md)

Experiment of the note [Where and when to run the SMB client](sm-01-smb-client-placement.md). Bench: Snow v1.5.0, Plus with 4 MB and SE/30 with 8 MB, System 6.0.8, witness Samba 4.19. Status: run in emulation.

Same day, same bench.

- **Listing** through libsmb2's raw API, without modifying the library:
  - `smb2_cmd_create_async`, then `smb2_cmd_query_directory_async` with replies of at most 16 KB, then `smb2_cmd_close_async`;
  - each reply is decoded by `smb2_decode_fileidfulldirectoryinformation` directly into the node table, and freed with the PDU.
  - Before, `smb2_opendir` asked for 64 KB replies (`DEFAULT_OUTPUT_BUFFER_LENGTH`) and kept the whole list until `smb2_closedir`.
  - Entries now arrive in the server's order: `smb2_opendir` reversed them, adding each one at the head of the list. Positions in the Finder therefore change (`Dossier-200` second).
- **Read-ahead**:
  - a 16 KB buffer, taken from the libsmb2 block on first use, shared by the open files and invalidated when they are closed;
  - a shorter read fills it from its position; a longer one goes straight into the caller's buffer.

  | | Plus before | Plus after | SE/30 before | SE/30 after |
  | --- | ---: | ---: | ---: | ---: |
  | 64 KB read with 4 KB `FSRead` calls (ticks) | 4,180 | 1,483 | 1,926 | 896 |
  | SMB requests for the whole series | 19 | 14 | 19 | 14 |
  | libsmb2 block peak (bytes) | 110,972 | 72,572 | 110,972 | 72,572 |
  | Longest request in the hook (ticks) | 1,122 | 1,303 | 568 | 810 |

- **libsmb2 block peak.** Just after the connection, which includes listing the root at mount time, it is already 64,580 bytes. The MacTCP stream (32 KB buffer) and the socket buffers make up most of it. Listing `Dossier-200` now adds only about 8 KB: a larger folder is now bounded by the 512-node table, no longer by the libsmb2 block.
- **Longest request.** It is still the listing of `Dossier-200`, which now needs two QUERY_DIRECTORY replies instead of one; Snow's durations are only valid for comparison.
- MambaTest still passes 74 checks out of 74, on Plus and SE/30. In the real Finder, `Dossier-200` opens with its 200 items (double-click at 120,128).

## Revisions

| Date | Revision |
| --- | --- |
| 17 October 2026 | Written. |
| 18 October 2026 | Filed by topic as SM-04; links and file names updated. |
| 19 October 2026 | Bench memory corrected: the emulated SE/30 has 8 MB. |
