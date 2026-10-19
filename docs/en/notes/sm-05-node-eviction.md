# SM-05 · Node table eviction

[Français](../../fr/notes/sm-05-node-eviction.md)

Experiment of the note [Where and when to run the SMB client](sm-01-smb-client-placement.md). Bench: Snow v1.5.0, Plus with 4 MB and SE/30 with 8 MB, System 6.0.8, witness Samba 4.19. Status: run in emulation.

Same day, same bench; 85 checks out of 85, on the Plus and on the SE/30.

- **The problem**: 512 nodes for the whole volume, reserved at startup, never removed. Once they were all used, the next folder returned `memFullErr`.
- **LRU eviction**:
  - each folder carries a date of use, a counter updated on every `list_dir`;
  - when the table is full, the files of the least recently listed folder are forgotten, and it will be read again on demand;
  - never evicted: folders (their dirIDs are in WDCBs, Finder windows and Standard File), open files (FCBs), the Desktop, and the folder being listed.
  - On rereading, the children kept are recognised by FileId, or by name, and reused.
- **Stable IDs**:
  - derived from the 64-bit FileId;
  - **Samba returns zero FileIds to an AAPL client** (observed; probably `fruit:zero_file_id`, not checked in the sources). In that case the ID is a 32-bit FNV-1a hash of the parent dirID and the server-side name, therefore stable from one reading to the next, except after a rename;
  - a collision switches to a fallback numbering above `$40000000`, and is counted.
- **Index by ID**: `node_by_id`, called on every request, goes from a scan of the 512 nodes to a hash table of 256 chains.
- **Lazy valences**:
  - SMB does not give the number of items in a folder without listing it;
  - `fill_dir` therefore listed every subfolder met in its parent's enumeration: opening the root read `Dossier-200` and `Dossier-400` in full, and caused two needless evictions;
  - now a subfolder never read returns a valence of 0 in its parent's enumeration, and is listed only if designated directly;
  - in the real Finder, `Dossier-200` still opens with its 200 items.
- **Unmount**: the table is emptied, and the UTF-8 names and the read-ahead buffer go back to the libsmb2 block (71 → 55 KB in use). The table stays in the INIT's BSS and the libsmb2 block in the system heap, which System 6 does not give back to applications. Releasing the libsmb2 block and the MacTCP buffers belongs to disconnection, the next step.
- **Closing a Finder window**: the File Manager knows nothing of it, since indexed enumeration is stateless. The LRU takes its place: a folder no longer displayed is no longer queried, and ages.
- **MambaTest**, with the witness `Dossier-400` added to the Samba:
  - 609 entries for 512 nodes;
  - an open file of `Dossier-200` stays readable during eviction;
  - `Fichier-150.txt` keeps its ID after rereading;
  - the libsmb2 block comes back on unmount.

  MambaTest series: 2 evictions, 599 nodes forgotten (4 and 1,199 before lazy valences), 18 SMB requests instead of 30, longest request 1,683 → 1,114 ticks (Plus).
- **Memory**: MambaTrace's BSS grows to 70 KB; the table is now about 47 KB (nodes of about 92 bytes). Code and data take 186 KB. The margin left in the 512 KB `sysz` is about 30 KB, to be watched.

## Revisions

| Date | Revision |
| --- | --- |
| 17 October 2026 | Written. |
| 18 October 2026 | Filed by topic as SM-05; links and file names updated. |
| 19 October 2026 | Bench memory corrected: the emulated SE/30 has 8 MB. |
