# MF-03 · Streams without AAPL and the AppleDouble fallback

[Français](../../fr/notes/mf-03-streams-without-aapl-and-appledouble.md)

Bench: Snow v1.5.0, Plus with 4 MB and SE/30 with 8 MB, System 6.0.8, witness Samba 4.19. Base revision `4604192` plus this change. Status: run in emulation.

## Purpose

Until now, Mamba had only been tried against a Samba with `vfs_fruit` and the AAPL extension, which returns the Finder Info in the listing. Two other situations occur on real servers: named streams without AAPL, and no named streams at all. In the latter case, a modern Macintosh stores the metadata of a file `name` in a hidden file `._name` in AppleDouble format. This note checks both situations.

## AppleDouble

An AppleDouble file begins with a header: the signature `$00051607`, a version, 16 filler bytes, the number of entries, then one 12-byte entry per item (identifier, offset, length), big-endian. Entry 9 designates the Finder Info (32 bytes, including the 16 of the `FInfo`), entry 2 the resource fork. The `._name` file holds these data after the header; the data fork stays in `name`.

## Design

- [apple_double.c](../../../src/extension/apple_double.c) reads the header. An entry lying outside the bytes read is ignored, except the resource fork, read later; an entry whose offset and length overflow is refused.
- When listing, a `._name` name is not presented to the Macintosh; at the end of the listing, the file `name` in the same folder is marked.
- The metadata of a marked file is read through one compound request on `._name`: CREATE, read of the first 512 bytes, CLOSE, in place of the two `AFP_AfpInfo` and `AFP_Resource` chains. It goes out in the same batches of eight files.
- `OpenRF` on a marked file opens `._name`; every read is shifted by the resource fork offset given by the header.
- The AAPL extension state is now reset at each connection: it otherwise kept the previous server's.

## Method

Two shares are added to the witness Samba ([smb.conf](../../../scripts/samba/smb.conf)), each with `Lisez-moi.txt`, `Avec-ressources` and `Archive.sit`:

| Share | Configuration | Metadata of `Avec-ressources` |
| --- | --- | --- |
| `temoin-flux` | `vfs objects = streams_xattr`, without `fruit` | `AFP_AfpInfo` and `AFP_Resource` streams |
| `temoin-ad` | empty `vfs objects` | `._Avec-ressources` file: 82-byte header, Finder Info `TEXT`/`ttxt`, 333-byte resource fork |

On each, MambaTest mounts the share, counts the root items, reads the Finder Info and the resource fork of `Avec-ressources` through the File Manager then the Resource Manager (`'STR '` 128), checks the type of `Archive.sit` from its extension and the absence of `readdirattr`, then unmounts.

```bash
scripts/samba.sh start
```

```bash
scripts/network-bench.sh
```

Then `MAMBA_MACHINE=SE30`, `MAMBA_INIT=build/retro68/Mamba.bin`, `scripts/snow-matrix.sh` and `tests/host/run.sh`.

## Results

| Share | Root | `Avec-ressources` | Resource Manager | AAPL | Cumulative SMB requests |
| --- | --- | --- | --- | --- | ---: |
| `temoin-flux` | 4 items, no `._` | `TEXT`/`ttxt`, 333 bytes | "Ressource temoin Mamba" | refused (-1) | 67 |
| `temoin-ad` | 4 items, no `._` | `TEXT`/`ttxt`, 333 bytes | "Ressource temoin Mamba" | refused (-1) | 80 |

The root counts the synthesised Desktop and the three files.

| Test | Result (exit code 0) |
| --- | --- |
| Host tests (allocator, extensions, names, AppleDouble) | pass |
| Network bench, diagnostic profile, Plus and SE/30 | 111 checks out of 111 |
| Network bench, production profile, Plus and SE/30 | 58 checks out of 58 |
| System matrix, RAM volume | 53 checks out of 53 in all six cells |

## Memory

The batch buffers (512 bytes per file) and the two fields added to each node enlarge the BSS. Measurements on the 4 MB Plus, network image:

| Profile | BSS | Free for applications | System heap free at startup |
| --- | ---: | ---: | ---: |
| Production (`Mamba`) | 56,660 bytes | 3,108,132 bytes | 12,778 bytes |
| Diagnostic (`MambaTrace`) | 77,480 bytes | 2,965,206 bytes | 19,240 bytes |

Compared with the machine without Mamba (3,477,506 bytes free, [MM-02](mm-02-memory-on-4mb-plus.md)), the costs for applications become about 361 KB for production and 500 KB for diagnostics. The `sysz` resource still covers the extension: in production, the system heap keeps exactly the free space it had without Mamba.

## Limits

- Both configurations are Samba; a macOS share and a NAS remain to be tried.
- A folder's Finder Info, which macOS stores in `._folder`, is not read.
- Only the first 512 bytes of `._name` are read: a Finder Info lying beyond is ignored, and the type is then deduced from the extension.

## Revisions

| Date | Revision |
| --- | --- |
| 18 October 2026 | Written. |
| 19 October 2026 | The costs measured here grew with the room kept for MacTCP: see [CH-02](ch-02-chooser-connection.md). |
| 19 October 2026 | Bench memory corrected: the emulated SE/30 has 8 MB. |
| 3 November 2026 | Bench paths updated: `scripts/samba.sh`, `scripts/samba/`, `scripts/netatalk/`; the libsmb2 probe is cited through ST-02. |
