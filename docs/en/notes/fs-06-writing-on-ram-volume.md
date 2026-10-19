# FS-06 · Writing on the RAM volume

[Français](../../fr/notes/fs-06-writing-on-ram-volume.md)

Bench: Snow v1.5.0, Plus with 4 MB and SE/30 with 8 MB, System 6.0.8, 6.0.7 and 7.0.1; real Finder on the Plus under 6.0.8. Status: run in emulation.

**Sources** (read-only): `OS/HFS/TFSRFN1.a` (`FileWrite`), `TFSRFN2.a` (`TstMod`, `RfNCall`, `FClose`), `TFSDIR1.a` (`PermssnChk`, `FileCreate`), `TFSVOL.a` (`SetVolInfo`, `CVFlgs`); `Toolbox/StandardFile/StandardFilePACK.a` (`SniffDisk`); Inside Macintosh II-105, IV-158, V-390.

- **Checks left to the external file system.** For a call by refnum, `TstMod` goes through `RfNCall`, which returns `ExtFSErr` before testing the FCB's write bit (`FCBWrtBit`, bit 0 of `fcbMdRByt`) and the lock (`CVFlgs`). The external file system must therefore itself return `wrPermErr`, `vLckdErr` (software lock, bit 15 of `vcbAtrb`) or `wPrErr` (hardware lock, bit 7).
- **Opening** (`PermssnChk`): reading is always granted. A locked file opened with `ioPermssn` = 0 gets read-only access; an explicit write request receives `permErr`. A second writer on the same fork receives `opWrErr`, with the first one's refnum in `ioRefNum`.
- **Creation** (`FileCreate`): an existing name returns `dupFNErr`, then the lock is checked.
- **Writing beyond the EOF** (`FileWrite`): the requested position is respected ("extend added to cur pos"); the Resource Manager relies on it to write the map of a resource file.
- **`SetVolInfo`**: `CVFlgs` is called before `ExtOffLinCk`. A volume locked by bit 15 therefore refuses every subsequent `SetVolInfo`, including the one that would unlock it, and this also holds for HFS. Otherwise the external file system receives the call and must itself copy the dates, software lock, clump size, backup date, sequence number, `vcbFndrInfo` and name.
- **`vcbFndrInfo` belongs to the Finder**, which writes it with `SetVolInfo`. MambaTrace's log marker, which was stored there, now goes through `Status` 128 of the `.Mamba` driver.
- **`ioACUser`** (byte 31 of the `GetCatInfo` block): the user's AppleShare privileges. Standard File consults them on an external volume. Left untouched by the external file system, the caller's byte greyed out Save and hid the files in the save dialog. MambaTrace writes 0, meaning all rights.

**Implementation**:
- The volume is unlocked. The initial nodes stay fixed: locked files, folders that cannot be renamed, moved or deleted; their Finder Info and dates remain modifiable, for icon positions.
- Created files and the Desktop's resource fork live in 128 allocation blocks of 512 bytes (64 KB), taken from the system heap at startup (`sysz` raised to 128 KB). A fork is a chain of blocks; the table holds at most 48 nodes.
- Operations served: `Create`, `DirCreate`, `Delete` (`fBsyErr` if the file is open or the folder not empty), `Rename` (file, folder, volume), `CatMove` (`badMovErr` into its own descendants), `SetFileInfo`, `SetCatInfo`, `SetFilLock`, `RstFilLock`, `Write`, `SetEOF`, `Allocate` and `SetVolInfo`.
- Disk full: what fits is written and the call returns `dskFulErr`. A full table returns `dirFulErr`. Nothing is truncated silently.
- An asynchronous `Write` is deferred like a `Read`.

**Defects found by the real Finder**:
1. **A write that shrank the fork.** The Finder performs an `Allocate` on the Desktop (64 blocks for 1,366 bytes), then the Resource Manager rewrites the header at the start of the fork. MambaTrace's `Write` then reduced the allocation to the EOF of that write and freed the blocks of the map. At the next restart, the Finder announced "The disk "Mamba" needs minor repairs". A write now only ever grows the fork. The diagnosis was made by dumping the allocation blocks and the node table ([scripts/ram-volume-forks.py](../../../scripts/ram-volume-forks.py), addresses published in the log header).
2. **`ioACUser`** left uninitialised (see above).

**Observed on 16 October 2026** (Snow):
- MambaTest, **51 checks** in the six cells of the matrix (Plus and SE/30 × 6.0.8, 6.0.7, 7.0.1):
  - creation, duplicate, 32-byte name refused; `DirCreate`;
  - write of 3,000 bytes over several blocks and read back through a second access path; `opWrErr`; `wrPermErr` on a read-only path;
  - `SetEOF` that shortens, then extends with zeros; `Allocate`; write at the start after `Allocate`; resource fork;
  - `Rename` with accents; `CatMove` and its refusals; locking a file; `Delete` refusals;
  - disk full at exactly the free space reported (56,832 bytes), space entirely given back;
  - renaming the volume; software lock by `SetVolInfo`.
- **Real 6.0.8 Finder on the Plus**:
  - New Folder (`DirCreate` "Empty Folder" then `Rename`) and Duplicate (`Create`, `SetCatInfo`, `Open`, `SetEOF`, asynchronous `Write`, `FlushFile`);
  - drag copy of TeachText 1.2 from the local disk to Mamba: resource fork of 19,052 bytes, 12 types, 28 resources, consistent map; Mamba's Desktop receives its `BNDL`, `FREF` and icons;
  - **TeachText launched from Mamba**, document saved on Mamba through the standard dialog ("Note", 13 bytes), Finder relaunched without an alert, "Note" reopened ("Bonjour Mamba") then copied back to the local disk, where it appears as "TeachText 1.2 document".

Limits:
- everything is in RAM and lost at restart; this is a bench for the contract, not storage;
- `FlushFile` and `FlushVol` have nothing to guarantee;
- shared writing (`fsRdWrShPerm`) is granted only in the absence of another writer;
- enumeration in table order, not HFS order;
- 64 KB of allocation blocks: the Finder alone reserves 32 KB of them for the Desktop;
- Finder tests under 6.0.8 on the Plus only.

## Revisions

| Date | Revision |
| --- | --- |
| 16 October 2026 | Written. |
| 18 October 2026 | Filed by topic as FS-06; links and file names updated. |
| 19 October 2026 | Bench memory corrected: the emulated SE/30 has 8 MB. |
