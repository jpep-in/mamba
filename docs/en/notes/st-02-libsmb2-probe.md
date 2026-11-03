# ST-02 · Libsmb2 compilation probe

[Français](../../fr/notes/st-02-libsmb2-probe.md)

Trial compilation outside the repository, then measurements on the host. Status: built; sessions run on the host, not on the Macintosh.

Trial compilation of 16 October 2026, outside the repository and **without execution**: libsmb2 `4cce7691d2281dc9ecf0e5fa4d8d2f4860031df2`, Retro68's GCC 12, `-m68000 -Os -ffunction-sections -fdata-sections`, upstream sources unchanged.

| Measurement | Result | Status |
| --- | --- | --- |
| Compiling the 53 `lib/*.c` | 49/53 without additions; 53/53 with a header of about 110 lines of declarations. Initial failures: `socket.c`, `sync.c`, `libsmb2.c` (sockets and `poll` absent from the SDK), `aes.c` (`aes.h` does not include `<stdint.h>`) | Observed |
| Total size | Code 127,104 bytes, constant data 38,377 bytes, MacsBug names 14,240 bytes, `.data` 208 bytes, `.bss` 24 bytes | Observed, with the generic m68k linker script, not Retro68's |
| Read-only client | 120.7 KB unchanged; 96.4 KB with the server and write commands neutralised by `--wrap`; 74 KB without the NT error table | Observed on non-executable measurement binaries |
| Objects and stack | `struct smb2_context` 4,060 bytes; `struct smb2_pdu` 6,368 bytes per request in flight; up to 2,164 bytes of stack in `smb2_read_data` | Observed statically |
| Symbols to provide | 15 network/POSIX functions missing; 10 are enough for read-only use: `socket`, `connect`, `getsockopt`, `setsockopt`, `fcntl`, `close`, `readv`, `writev`, `getaddrinfo`, `freeaddrinfo`. The 64-bit libgcc helpers are present | Observed |
| Allocations | About 265 sites (`malloc` 71, `calloc` 120, `strdup` 30, `realloc` 1, `smb2_alloc_*` 42), all through the libc and therefore replaceable at link time | Observed; substitution not tried |
| Alignment | No `packed` structure; 13 UTF-16 reads through a `uint16_t *` computed from the received buffer, 9 of them on the client side. An odd offset sent by the server would cause an address error on the 68000; three functions to fix | Deduced from the code, not run |
| Retro68 `--mac-flat` link, read-only API | Flat resource of 174,002 bytes; 137,541 bytes with newlib's integer `printf` and without MacsBug names, sources unchanged. libsmb2 objects: 82,308 bytes of code and 30,840 bytes of constant data, 23,168 bytes of which for the NT error table | Observed, resource not executable ([details](https://github.com/jpep-in/mamba/blob/4673f40/experiments/libsmb2/README.md#résultats-du-16-octobre-2026)) |
| libc dependencies | `asprintf`, `sprintf`, `snprintf`, `vsnprintf` pull in newlib's floating-point `printf` (about 26 KB of code); `init.c` reads `NTLM_USER_FILE` with `fopen`/`fgets`, hence stdio, to be neutralised for a File Manager hook | Observed in the link map |
| Host sessions, Samba 4.19.9 | Dialects 2.02, 2.10, 3.02 and 3.1.1, with and without signing: exact read of 64 KB, no leak. Transient peaks dominated by requests in progress (four during a `stat`); `smb2_opendir` loads the whole folder (202 entries: 73.6 KB on the host, plus a contiguous block of 22.5 KB); Finder Info read through `AFP_AfpInfo`; refused allocation handled cleanly | Observed on the 64-bit host ([details](https://github.com/jpep-in/mamba/blob/4673f40/experiments/libsmb2/README.md#sessions-hôte-contre-le-samba-témoin--constaté)) |

**Decision: an adapted libsmb2 is the main route.** Upstream sources intact as a submodule, MacTCP adapter for the ten transport functions on the `smb2_net_*` model already used by libsmb2 for Wii/GameCube/NDS, allocator on a fixed block substituted at link time, minimal alignment and pruning fixes in `patches/libsmb2/`. Reasons: libsmb2's value lies in its encoders and decoders, NTLMSSP, signing, credits and compound requests, tested against real servers; the brief rules out a premature reimplementation of the protocol; the size measured seems compatible with a 4 MB Mac Plus.

**Fallback: a reduced fork.** Reuse the self-contained primitives (MD4, MD5, HMAC, SHA, AES, ASN.1, UTF-16, timestamps, about 15.5 KB) and the encoding of the useful commands with a memory model of our own, only if the measurement on target exceeds the resident budget or if the adapter requires rewriting beyond the role of `socket.c`. The probe, which recommended this fork as the main route, estimated a minimal client at 22–32 KB of code; this estimate is not a measurement.

**Estimate to be confirmed, without commitment:** 110–160 KB of code and constant data, 20–30 KB of context and requests, 8–16 KB of MacTCP stream buffer, i.e. 150–250 KB resident excluding caches. A 1 or 2.5 MB Mac Plus would then not be a target.

Constraints valid whatever the implementation: the SMB client runs only at task level; a File Manager hook runs on the calling application's stack, hence a probable private stack; no Memory Manager call during a File Manager call, since an application may pass a dereferenced handle as a buffer.

The size linked by Retro68 and the host sessions against Samba are measured. Consequences for the adaptation: bring `SMB2_MAX_VECTORS` down to a low value, enumerate folders as a stream through the low-level API rather than `smb2_opendir`, call `smb2_set_sign()` to sign (announcing `SIGNING_REQUIRED` is not enough). Sessions against macOS and a NAS remain, then measuring the fixes. Procedure and results: [experiments/libsmb2](https://github.com/jpep-in/mamba/blob/4673f40/experiments/libsmb2/README.md). The probe left the repository on 3 November 2026; it can be rebuilt from revision `4673f40`, and the witness Samba is now in [scripts/samba](../../../scripts/samba/).

## Revisions

| Date | Revision |
| --- | --- |
| 16 October 2026 | Written. |
| 18 October 2026 | Filed by topic as ST-02; links and file names updated. |
| 3 November 2026 | Probe removed from the repository: its files remain at revision `4673f40`; witness Samba moved to `scripts/samba`. |
