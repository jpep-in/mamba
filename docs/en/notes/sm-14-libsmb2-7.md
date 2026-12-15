# SM-14 · Moving to libsmb2 7

[Français](../../fr/notes/sm-14-libsmb2-7.md)

Bench: Snow 85608d8, 4 MB Plus and 8 MB SE/30, System 6.0.8, witness Samba 4.19. Revision `dc89ca8`. Status: compiled, run in emulation, not yet on hardware.

## Purpose

libsmb2 was pinned to `4cce769` (14 October 2026), a `master` revision later than release 6.2. Upstream has since published 6.3, 6.3.1 and 6.3.2 on the `libsmb2-6-branch` maintenance branch, then 7.0.0 on `master` on 19 November 2026. This note examines the 271 commits between `4cce769` and `6923153` (14 December 2026), checks the patches in `patches/libsmb2/` and records Mamba's runs on the new revision.

## Release line

The 7.0.0 release notes announce an API and ABI break: the share list becomes the `smb2_share_enum_*()` API, signalled by `LIBSMB2_SRVSVC_V2`. Observed in the sources: `4cce769` already defines `LIBSMB2_SRVSVC_V2`, and Mamba calls `smb2_share_enum_async` with `struct smb2_share_enum_reply`. `4cce769` is an ancestor of the `libsmb2-7.0.0` tag and shares with the 6.x line only what precedes 6.2: 430 of its commits are missing from `libsmb2-6.3.2`. The 6.x branch, maintained for security fixes, would therefore require rewriting the Chooser's share list. The other API changes of 7.0.0 (`smb2_set_seal`, `smb2_notify_change_filehandle_async`, a server's contexts, soname) do not concern Mamba, which links libsmb2 statically.

The chosen revision, `6923153`, adds to 7.0.0 fixes useful to Mamba: UTF-16 code units read without an unaligned access (`e732be8`), data kept as aligned as `calloc()` returns it (`76851db`), a receive buffer freed twice (`c8d4f05`), one element of a compound reply skipped instead of the chain (`6923153`), the connection closed when a PDU times out half written (`e839cf0`).

libdcerpc 1.0.0, published with 7.0.0, is a DCE/RPC library kept in the `libdcerpc/` folder of the same repository. Mamba does not compile it: `CMakeLists.txt` takes only `lib/*.c`, and `lib/smb2-share-enum.c` encodes the srvsvc call itself.

## Patches

Each patch, applied by `patch --dry-run` to `6923153`, applies. For the hunks applied with fuzz, the location was reread in the resulting file.

| Patch | Application | Still useful |
| --- | --- | --- |
| 0001 portable-endian | no offset | yes: file unchanged, still without a big-endian GCC branch |
| 0002 SMB2_MAX_VECTORS | fuzz 2, correct location | yes: still 256 without `#ifndef` |
| 0003 NTLMv2 timestamp | offsets only | yes: the client still reads its clock; `MsvAvTimestamp` is written by the server only |
| 0004 68000 SHA-256 | no offset | yes: file unchanged |
| 0005 unchecked replies | fuzz 2, correct location | yes: the upstream condition gained a server-only clause, Mamba's test fits in |
| 0006 unsigned guest | fuzz 2, correct location | yes: upstream reads `IS_GUEST` in its server only |

## Random source

Since commit `ce32473`, libsmb2 requires a system random source for authentication and encryption. Under Retro68 it knows none: compiling `lib/init.c` says so through a `#pragma message`, and `smb2_init_context()` fails with `ENOSYS`. The former revision fell back on `random()` seeded with `time(NULL) ^ getpid()`.

Mamba registers its own source through `smb2_set_random_provider()`, without a patch: [random_source.c](../../../src/smb2port/random_source.c). Each output is the SHA-256 of a 32-byte pool and a sample (Ticks, Time, RawMouse, high bytes of the counters of VIA timers 1 and 2, times of the receives, call counter); the pool takes a second hash, distinct from the output. Reading the high byte of a VIA counter does not clear its interrupt flag, unlike the low byte. This generator is a best effort, not a cryptographic one. With SMB 2.1 and NTLMSSP, libsmb2 draws from it only the NTLMv2 client challenge and the client GUID; the client does not negotiate `NTLMSSP_NEGOTIATE_KEY_EXCH`, and the signing key does not depend on these bytes.

## Announced signing

Since commit `2c50473`, a client that signs announces `SIGNING_ENABLED` and `SIGNING_REQUIRED` in NEGOTIATE and SESSION_SETUP. Mamba does not call `smb2_set_sign()`: its NEGOTIATE is unchanged. But libsmb2 sets `smb2->sign` when the NEGOTIATE reply requires signing, as macOS file sharing's does; SESSION_SETUP then announces `SIGNING_REQUIRED`. For an authenticated session this follows MS-SMB2. For a guest session (patch 0006, [CH-07](ch-07-guest-login.md)), a server might refuse it: not tried.

## Sizes

Compiled with Mamba's options (`-m68000 -Os`, `SMB2_MAX_VECTORS=32`), without execution:

| Measure | `4cce769` | `6923153` |
| --- | --- | --- |
| `sizeof(struct smb2_context)` | 1372 bytes | 1512 bytes |
| `sizeof(struct smb2_pdu)` | 992 bytes | 1004 bytes |
| `.text` of `libsmb2mac.a` | 180,109 bytes | 196,754 bytes |
| `Mamba.bin` | 223,360 bytes | 230,912 bytes |

The `6923153` column is measured before `random_source.c` was added.

## Runs

Commands, each with exit code 0:

```bash
scripts/network-bench.sh
MAMBA_MACHINE=SE30 scripts/network-bench.sh
MAMBA_INIT=build/retro68/Mamba.bin scripts/network-bench.sh
```

| Machine | Profile | Checks | Peak of the libsmb2 block |
| --- | --- | --- | --- |
| Plus, 4 MB | diagnostic | 203 of 203 | 60,408 bytes |
| SE/30, 8 MB | diagnostic | 203 of 203 | 60,408 bytes |
| Plus, 4 MB | production | 115 of 115 | 60,408 bytes |

Expected and observed in each run: NTLMSSP connection to the `temoin` share, listing of its root, reading of `temoin-64k.txt` with cksum `1434117245` unsigned, signed with every reply's HMAC checked, and signed without checking ([SM-13](sm-13-unchecked-replies.md)); the whole session inside the libsmb2 block; reading through the File Manager. A bench of 3 November 2026, on an earlier Mamba revision, gave a peak of 60,248 bytes; the 160-byte difference agrees with the growth of `smb2_context`, without a comparison at the same Mamba revision.

## System matrix

Command: `scripts/snow-matrix.sh`, revision `730923e` plus the bench fix described here.

A first pass failed in both System 6.0.8 cells, at the check "HFS: reference file written on the boot disk", with error −34 (`dskFulErr`). The 2 MB volume derived from `boot608.hda` had only 485,888 bytes free; MambaTest and MambaTrace, which each grow by about 8 KB with libsmb2 7, no longer fitted together. `hcopy` of `MambaTrace.bin` had failed ("volume full") without stopping `snow-bench.sh`, a command in the middle of an `&&` list escaping `set -e`. The same cell on the Plus, with the binaries of `main`, passed 105 checks of 105.

Bench fix: `snow-bench.sh` removes the System 6 printer drivers from the base image and stops when a copy fails ([Test bench](../contributing/test-bench.md)). Second pass, exit code 0:

| Machine | 6.0.8 | 6.0.7 | 7.0.1 |
| --- | --- | --- | --- |
| Plus | 105 of 105 | 105 of 105 | 105 of 105 |
| SE/30 | 105 of 105 | 105 of 105 | 105 of 105 |

## Patches taken up upstream

Patches 0001, 0002 and 0003 were proposed to libsmb2 and merged by the maintainer on 15 December 2026: [sahlberg/libsmb2#559](https://github.com/sahlberg/libsmb2/pull/559), [#560](https://github.com/sahlberg/libsmb2/pull/560) and [#561](https://github.com/sahlberg/libsmb2/pull/561), commits `1d2fd37`, `eb25fe7` and `42ae6b4`. The maintainer then made 32 the default `SMB2_MAX_VECTORS` (`736b9eb`) and narrowed the comment of patch 0001 to Retro68 alone (`cf5ca28`): the PR wrongly named AmigaOS 3 and 4, which `portable-endian.h` handles in a branch of their own.

The submodule moves to `42ae6b4`, and the three patches leave `patches/libsmb2/`. CMake now empties the folder of patched copies at every configuration: otherwise the copy of `portable-endian.h` or `libsmb2-private.h` left by a removed patch still shadowed the submodule's file. `CMakeLists.txt` keeps `SMB2_MAX_VECTORS=32` explicit, as the libsmb2 block is sized for that value.

Runs on `42ae6b4`, revision `a4db1ba` plus this change, each with exit code 0: network benches (same commands as above) on the Plus and the SE/30 in the diagnostic profile, 203 checks of 203, and on the Plus in the production profile, 115 of 115, peak of the libsmb2 block at 60,408 bytes; `scripts/snow-matrix.sh`, 105 checks of 105 in each of the six cells.

## Limits

- Not run: the macOS server, a guest session against a server that requires signing, real hardware.
- The quality of the random source has not been measured.

## Revisions

| Date | Revision |
| --- | --- |
| 15 December 2026 | Written. |
| 15 December 2026 | System matrix, after fixing the System 6.0.8 bench disk. |
| 15 December 2026 | Patches 0001 to 0003 taken up upstream; revision `42ae6b4` and new runs. |
