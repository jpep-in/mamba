# FS-09 · `_Read` edge cases: count, position, newline mode

[Français](../../fr/notes/fs-09-read-edge-cases.md)

Bench: Snow v1.5.0, Plus with 4 MB and SE/30 with 8 MB, System 6.0.8 (network image), witness Samba 4.19, diagnostic profile (MambaTrace). Base revision `364b8c9` plus this change. Status: run in emulation; not tried on hardware, nor under 6.0.7 or 7.0.1.

## Purpose

For a file open on an external volume, the File Manager hands `_Read` to `ToExtFS` before positioning the request. The checks that HFS makes at that point therefore fall to the external file system. Before this change, according to its code, Mamba made none of them correctly: a negative `ioReqCount` gave `noErr` with 0 bytes, a read past the EOF left the mark past the EOF, and newline mode was ignored. This note establishes the expected behaviour from the ROM, measures it on an HFS file under System 6.0.8, and checks Mamba's two volumes against that reference.

## Sources

Read in the commented disassembly of the Plus ROM ([jonathanschilling/mac_rom](https://github.com/jonathanschilling/mac_rom), `plus/os/file_mgr_io.s`: `Seek`, `FileRead`, `RFNCall`; `plus/os/file_mgr.s`: `CkExtFS`), read-only; no line is copied from it. Found in the sources:

- **Order.** `FileRead` waits its turn in the FSQueue, then calls `RFNCall` through a low-memory vector (`$790`). `RFNCall` validates the refnum, stores the FCB's VCB in `ReqstVol` and calls `CkExtFS`, which returns `extFSErr` for a VCB whose `vcbFSID` is non-zero. `FileRead` then leaves for `CmdDone` without calling `Seek`, and `CmdDone` calls `ToExtFS`.
- **`Seek`.** Clears `ioActCount`; a negative `ioReqCount` gives `paramErr` before any position is computed. The position follows the low two bits of `ioPosMode` (at mark, from start, from the EOF, relative to the mark). A negative position gives `posErr`. A position past the EOF is replaced by the EOF and written into the FCB mark.
- **End of `FileRead`.** On every exit after `RFNCall`, the register holding the position is written into the FCB mark and `ioPosOffset`, errors from `Seek` included. A position past the EOF gives `eofErr`, even for a count of zero.
- **Newline mode.** Bit 7 of `ioPosMode` enables it, and the high byte of `ioPosMode` holds the character (Inside Macintosh II-84). The loop copies byte by byte and stops after the character, which `ioActCount` counts. It then returns `noErr`, even when fewer bytes were read than requested. Without the character, the read ends at the count (`noErr`) or at the EOF (`eofErr`). A count of zero after the EOF clamp returns before the loop.
- **`SetFPos` and `GetFPos`.** In the ROM, `SetFPos` clears `ioReqCount` and joins `FileRead`: it is a read of zero bytes. `GetFPos` also clears the mode byte of `ioPosMode` before joining it.

The vector at `$790` lets the system replace `RFNCall`, so the ROM alone does not settle what System 6.0.8 does. The HFS measurement below settles it.

## Method

MambaTest ([read_semantics_tests.c](../../../src/test_app/read_semantics_tests.c)) runs the same sequence on an open file whose content is the witness pattern (`Mamba temoin 0123456789abcdef` followed by a line feed, 30 bytes, repeated):

| Scope | File | Size |
| --- | --- | --- |
| HFS | "Mamba read reference", written in the default folder of the boot disk, then deleted | 2,000 bytes |
| RAM witness | "Lisez-moi" of the RAM volume, content computed from the position | 2,000 bytes |
| RAM blocks | "Lignes", written in the RAM volume's allocation blocks, then deleted | 2,000 bytes |
| SMB volume | `temoin-64k.txt` of the witness Samba | 65,536 bytes |

The checks: a count of -1 (mark set to 40 beforehand); a `Read` and a `SetFPos` at -10, then `GetFPos`; a read at EOF + 100, reads of 0 bytes at EOF + 1 and at the EOF, a read of 10 bytes at the EOF, a `SetFPos` at EOF + 100; in newline mode, a line feed from 0, a space at the mark, a character absent with the count reached, a character absent up to the EOF, the character on the last byte, and the character in the high byte without bit 7. On the SMB volume, two more checks cover a newline read of 40,000 bytes, longer than the 32 KB read-ahead buffer. After each read, a sentinel byte checks that nothing was written past `ioActCount`.

Command, for each machine (exit code 0 for both):

```bash
RETRO68_ROOT=../Retro68-build/toolchain scripts/network-bench.sh
RETRO68_ROOT=../Retro68-build/toolchain MAMBA_MACHINE=SE30 scripts/network-bench.sh
```

## Results

HFS reference under System 6.0.8, identical on the Plus and the SE/30:

| Request | Result | `ioActCount` | Mark and `ioPosOffset` after |
| --- | --- | --- | --- |
| `Read`, count -1, mark at 40 | `paramErr` | 0 | 0 on the first run, 1 on the three that followed |
| `Read` at -10 | `posErr` | 0 | -10 |
| `SetFPos` at -10 | `posErr` | | -10 |
| `GetFPos` with the mark at -10 | `noErr` | | -10 |
| `Read` of 10 bytes at EOF + 100 | `eofErr` | 0 | EOF |
| `Read` of 0 bytes at EOF + 1 | `eofErr` | 0 | EOF |
| `Read` of 0 bytes at the EOF | `noErr` | 0 | EOF |
| `SetFPos` at EOF + 100 | `eofErr` | | EOF |
| Newline line feed from 0, count 100 | `noErr` | 30 | 30 |
| Newline on the last byte, count 100 | `noErr` | 1 | EOF |
| Newline absent from EOF - 5, count 100 | `eofErr` | 5 | EOF |

Two results depart from a literal reading of the ROM. On a negative count, the mark receives a register that `Seek` has not loaded yet: the value changed from one run to the next. And `GetFPos` on a negative mark gives `noErr`, where the ROM path through `Seek` would give `posErr`: System 6.0.8 does not handle `GetFPos` the way the Plus ROM listing does.

Mamba, after this change: 201 checks out of 201 on the Plus and on the SE/30, of which 15 for each of HFS, RAM witness and RAM blocks, and 17 for the SMB volume. The code before this change was not run on the bench: its defects come from reading it. The first run of the new checks showed one more defect, which had been there before: `SetFPos` past the EOF on the SMB volume returned `noErr`, because the code compared the requested position with `ioPosOffset` after overwriting it.

## Implementation

- [file_manager.c](../../../src/extension/file_manager.c): `request_newline` reads bit 7 and the high byte of `ioPosMode`; `newline_span` bounds a copy at the character. `set_file_position` and `get_file_position` serve `SetFPos` and `GetFPos` for both volumes.
- [ram_files.c](../../../src/extension/ram_volume/ram_files.c) and [smb_files.c](../../../src/extension/smb_volume/smb_files.c): `paramErr` first, then `posErr` with the negative position written to the mark, then the EOF clamp, then the newline bound before the copy.
- RAM volume: `fork_newline_span` ([ram_forks.c](../../../src/extension/ram_volume/ram_forks.c)) searches the allocation blocks before the copy.
- SMB volume: in newline mode, the bytes go through the read-ahead buffer and are searched there, so that no byte past the character reaches the caller's buffer. Only when that buffer could not be allocated is a direct READ searched after the fact. In that case the bytes past the character may be overwritten, within `ioReqCount`.
- The register written to the mark on a negative count is not reproduced: Mamba leaves the mark unchanged, since no program can rely on an undefined value.

## Limitations

- Run in emulation only, under System 6.0.8; 6.0.7 and 7.0.1 have not been measured, and their HFS may differ, as `GetFPos` shows. The Mac OS 8.1 HFS differs on the negative position: `posErr`, but the previous mark is kept; on the startup disk, MambaTest accepts both behaviours ([BN-06](bn-06-lc475-mac-os-8-1.md)).
- Bit 6 of `ioPosMode` (read-verify) is still ignored: Mamba copies where HFS compares.
- `_Write` goes through the same `Seek` in the ROM; its negative count still returns `posErr` on the RAM volume, not `paramErr`.

## Revisions

| Date | Revision |
| --- | --- |
| 21 October 2026 | Written. |
| 14 December 2026 | Negative position under the Mac OS 8.1 HFS, link to BN-06. |
