# MF-02 · Extension table

[Français](../../fr/notes/mf-02-extension-table.md)

Experiment of the note [Where and when to run the SMB client](sm-01-smb-client-placement.md). Bench: Snow v1.5.0, Plus with 4 MB and SE/30 with 8 MB, System 6.0.8, witness Samba 4.19. Status: run in emulation.

A file coming from a modern system, or from a share whose server keeps no Mac metadata, has no Finder Info.

- Mamba therefore adopts Basilisk II's rule on a macOS host ([file_types.c](../../../src/extension/file_types.c)):
  1. the server's Finder Info if type and creator are non-zero;
  2. otherwise, the extension → type/creator table;
  3. otherwise, `????`.
- The table is Basilisk II's, copied in full: 57 entries, same order, the first match wins. Source: the `e2t_translation` array of [extfs_unix.cpp](https://github.com/cebix/macemu/blob/master/BasiliskII/src/Unix/extfs_unix.cpp), (C) 1997-2008 Christian Bauer, GPL-2.0-or-later. Last commit of the file: `e1693eb92bcf13101f55da460b315fd48028c4ed`, 29 July 2016.
- Only difference: the comparison ignores ASCII case, for ".JPG" or ".TXT", common on a share. Basilisk uses `strcmp`.
- Checked:
  - host tests (`tests/host/test_file_types.c`);
  - MambaTest: `Archive.sit` → `SIT!`/`SITx`, `PHOTO.JPG` → `JPEG`/`ogle`, two witness files without Finder Info added to the Samba; 81 checks out of 81.
- **Mamba's additions**, consulted after Basilisk II's table (38 entries):
  - text formats common today, opened by TeachText: `.md`, `.json`, `.xml`, `.csv`, `.log`, `.yml`, `.py`, `.sh`, `READ.ME`…;
  - Macintosh formats of the period: Compact Pro `.cpt`, Disk Copy 4.2 `.image`, MacPaint `.mac`.
  - `.a` is set aside: it is mostly a static library.
  - Checked by the host tests only; not yet run again in emulation.
  - **Limits**: TeachText stops at 32 KB of text, and Mamba does not convert line ends: a file with LF line ends is displayed on a single line.

## Revisions

| Date | Revision |
| --- | --- |
| 17 October 2026 | Written. |
| 18 October 2026 | Filed by topic as MF-02; links and file names updated. |
| 19 October 2026 | Bench memory corrected: the emulated SE/30 has 8 MB. |
