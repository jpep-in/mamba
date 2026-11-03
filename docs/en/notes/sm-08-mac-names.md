# SM-08 · Macintosh names of the server's files

[Français](../../fr/notes/sm-08-mac-names.md)

Bench: Snow v1.5.0, Plus with 4 MB and SE/30 with 8 MB, System 6.0.8, witness Samba 4.19. Base revision `e406805` plus this change. Status: run in emulation.

## Purpose

An SMB server names its files in Unicode, with no practical length limit and, on most Unix file systems, with significant case. An HFS name is at most 31 bytes in MacRoman, ignores case and cannot contain `:`. Until now, Mamba hid any file whose name did not convert exactly. This note sets the rules that make every file visible, and checks them.

## Rules adopted

The [mac_names.c](../../../src/extension/mac_names.c) module converts the server's UTF-8 name:

| Server-side name | Macintosh name |
| --- | --- |
| Letter followed by a combining accent (decomposed Unicode, NFD) | Precomposed accented letter, if MacRoman has it |
| U+F022, the form in which macOS and Samba `catia` transmit `:` (SFM convention) | `/`, as in the macOS Finder |
| MacRoman character beyond Latin-1 (`œ`, `–`, `™`…) | Its System 6 MacRoman code, where `$DB` is the currency sign `¤` |
| Character absent from MacRoman, control character | `?` |

The name then receives the suffix `#` followed by the file's Macintosh identifier in upper-case hexadecimal, inserted before an extension of at most 5 bytes, in three cases: a character was replaced by `?`; the name exceeds 31 bytes; another item in the same folder already has this name, case ignored. This is Netatalk's format for its AFP 2 clients (`etc/afpd/mangle.c` and `mangle.h`: `MANGLE_CHAR` `#`, identifier in `%X`, `MAX_EXT_LENGTH` 5), found in the sources of the `main` branch on 18 October 2026. Since Mamba's identifiers are stable and unique ([SM-05](sm-05-node-eviction.md)), the shortened name is too.

The original UTF-8 name is kept and used for requests to the server. Name comparison follows HFS (case ignored, accents significant), now shared by the RAM volume and the SMB volume.

## Method

Host tests, under AddressSanitizer and UndefinedBehaviorSanitizer:

```bash
tests/host/run.sh
```

The witness share receives a `Noms` folder of six files: `été.txt` in NFD, `a:b.txt`, a 49-byte name, `日本.txt`, `Casse.txt` and `casse.txt`. The witness Samba receives `catia:mappings = 0x3a:0xf022`. MambaTest resolves the lossless names by pathname, enumerates the folder, then opens and reads each file by its shortened name.

```bash
scripts/samba.sh start
```

```bash
scripts/network-bench.sh
```

Then `MAMBA_MACHINE=SE30`, `MAMBA_INIT=build/retro68/Mamba.bin`, and `scripts/snow-matrix.sh`.

## Results

Host tests: `mac names: 0 failure(s)`.

Enumeration of the `Noms` folder on the Plus:

| Server-side name | Macintosh name observed |
| --- | --- |
| `Casse.txt` | `Casse.txt` |
| `Un nom de fichier vraiment beaucoup trop long.txt` | `Un nom de fichier v#DF748D9.txt` (31 bytes) |
| `a:b.txt` | `a/b.txt` |
| `casse.txt` | `casse#34C461F5.txt` |
| `été.txt` (NFD) | `été.txt` |
| `日本.txt` | `??#4BF0678.txt` |

All six files are visible, no name exceeds 31 bytes, and the three renamed files open and read under their Macintosh name.

| Test | Result (exit code 0) |
| --- | --- |
| Network bench, diagnostic profile, Plus and SE/30 | 95 checks out of 95 |
| Network bench, production profile, Plus and SE/30 | 42 checks out of 42 |
| System matrix, RAM volume | 53 checks out of 53 in all six cells |

A transient connection failure to the TCP throughput test server appeared once on the Plus, unrelated to names; it did not happen again.

## Lessons

- Samba never transmits `:`: without a `catia` mapping, it replaces the whole name with an 8.3 short name (`A4WTMA~A.TXT` on the bench). Mamba's handling of `:` therefore concerns U+F022 only.
- A file that carries U+F022 directly on the disk of a server configured with `catia` is not transmitted; this case does not occur on a real server and is no longer among the witness files.
- The suffix depends only on the identifier; for two colliding names, which one receives it depends on the listing order.

## Limits

- Only the combining accents that give a MacRoman letter are recomposed; any other combining accent turns into `?` through the suffix.
- A shortened name cannot be modified: the volume is read-only. Writing will have to define the name sent to the server for a name typed on the Macintosh.
- Tried against Samba only.

## Revisions

| Date | Revision |
| --- | --- |
| 18 October 2026 | Written. |
| 19 October 2026 | Bench memory corrected: the emulated SE/30 has 8 MB. |
| 3 November 2026 | Bench paths updated: `scripts/samba.sh`, `scripts/samba/`, `scripts/netatalk/`; the libsmb2 probe is cited through ST-02. |
