# NT-02 · libsmb2 on MacTCP: first SMB session

[Français](../../fr/notes/nt-02-libsmb2-on-mactcp.md)

Bench: Snow v1.5.0, Plus with 4 MB and SE/30 with 8 MB, System 6.0.8, DaynaPORT SCSI/Link 1.2.2, MacTCP 2.0.6. Status: run in emulation; nothing was run on hardware.

## Integration

- **Submodule** `external/libsmb2`, pinned to `4cce7691d2281dc9ecf0e5fa4d8d2f4860031df2`, the probe's revision ([ST-02](st-02-libsmb2-probe.md)). `lib/` and `include/` are under LGPL 2.1 (the project's `COPYING` file), compatible with Mamba's GPL-3.0-or-later.
- **Build** ([CMakeLists.txt](../../../CMakeLists.txt)):
  - static library `smb2mac`, made of the 53 `lib/*.c` compiled as they are;
  - `-Os`, separate sections and `--gc-sections` at link time;
  - `printf` family redirected to newlib's integer versions, like the probe's reduced variant;
  - libsmb2 warnings hidden (`-w`).
- **Port without touching the sources** ([src/smb2port](../../../src/smb2port)): `config.h` taken from the probe, and `mamba_socket.h` (since renamed `socket_shim.h`), force-included, which declares the network types missing from the SDK and renames `socket`, `connect`, `readv`, `writev`, `poll`, `close`, `fcntl`, `getaddrinfo`… to their Mamba versions.
- **Patch** [patches/libsmb2/0002-max-vectors-configurable.patch](https://github.com/jpep-in/mamba/blob/bf42907/patches/libsmb2/0002-max-vectors-configurable.patch): `SMB2_MAX_VECTORS` made configurable, set to 32 by CMake instead of 256. Measurement and reason: [MF-01](mf-01-subfolders-and-metadata.md).
- **Patch** [patches/libsmb2/0001-portable-endian-big-endian.patch](https://github.com/jpep-in/mamba/blob/bf42907/patches/libsmb2/0001-portable-endian-big-endian.patch), applied by CMake to a copy of `portable-endian.h` in the build directory, placed before the submodule's headers.
  - Without a recognised platform, this file falls back on a "GCC" branch that assumes a little-endian processor: on the 68000, every SMB field went out reversed, and Samba closed the connection without answering the NEGOTIATE.
  - The patch adds a big-endian GCC branch selected by `__BYTE_ORDER__`. It can be proposed upstream.

## Socket adapter ([src/net/socket_shim.c](../../../src/net/socket_shim.c))

It relies on the asynchronous transport [tcp_stream](../../../src/net/tcp_stream.c). Each socket corresponds to a MacTCP stream:
- `connect` starts `TCPActiveOpen` asynchronously and returns `EINPROGRESS`; the result goes through `poll` (`POLLOUT`) then `getsockopt(SO_ERROR)`, as `smb2_service` expects;
- a `TCPRcv` receive is always in progress into a 4 KB buffer: `readv` draws from it, or returns `EAGAIN`;
- `writev` copies the data (8 KB at most) and starts an asynchronous `TCPSend`. During this send, which MacTCP completes only on acknowledgement, a second 8 KB buffer accumulates the following writes, sent together afterwards; `EAGAIN` only when it is full;
- `close` aborts the stream if calls are still in progress, waits for them to end, then releases it;
- `getaddrinfo` reads numeric IPv4 addresses only; no DNS.

**`mamba_socket_events` only observes the state of the operations**, without waiting. The caller's loop (MambaTest, later the resident code) alone bounds its waits.

## Session observed

MambaTest, under [scripts/network-bench.sh](../../../scripts/network-bench.sh), against the witness Samba (Samba 4.19.9, test account `mamba`):
1. `smb2_connect_share_async` in dialect 2.1 (NEGOTIATE, SESSION_SETUP NTLMSSP, TREE_CONNECT to the `temoin` share): successful;
2. `smb2_opendir_async` on the root: 5 entries (`temoin-64k.txt`, `Lisez-moi.txt`, `Dossier-200`, `.`, `..`);
3. `smb2_open_async`, then `smb2_read_async` in blocks of 16 KB: 65,536 bytes, `cksum` **1434117245**, the reference value;
4. `smb2_close_async`, then `smb2_disconnect_share_async`, and finally `smb2_destroy_context`.

**Result: 64 checks out of 64, on the Plus as on the SE/30.**

The test account is placed by the bench in the "Mamba Account" file of the throwaway disk copy; MambaTest never prints it.

**Size**: MambaTest, with libsmb2 and the adapter, is 219,520 bytes (MacBinary file).

**Memory**: 12.6 KB remain unreturned after the context is destroyed. These are the socket structures, kept for reuse (4 and 8 KB buffers); no libsmb2 leak is observed here.

## Durations: what Snow distorts

| Measurement (emulated ticks) | Plus | SE/30 |
| --- | ---: | ---: |
| Round trip of a 23-byte echo | 174 to 188 | 144 |
| 64 KB raw, stream buffer 8 / 32 / 64 KB | 1,032 / 369 / 306 | 707 / 228 / 192 |
| Connection to the share (NTLMSSP) | 826 | 521 |
| SMB read of 64 KB in blocks of 16 KB | 1,704 | 935 |

The `--pcap` capture, timestamped in the host's real time, explains these figures:
- a round trip takes about 0.33 s of real time;
- Snow's NAT acknowledges about 200 ms late, then forwards the reply about 100 ms later;
- emulation runs about 9 times faster than the hardware, including in the windowless runner's `--accurate` mode.

**Network durations under Snow therefore say nothing about the hardware.** Only two lessons can be drawn:
- **the receive window matters**: MacTCP's stream buffer goes to 32 KB for the SMB socket;
- **the number of round trips matters**: with 16 KB blocks instead of 4 KB, the read goes from 4,440 to 2,528 ticks (8 KB buffer).

The capture also shows that MacTCP announces an MSS of 536 bytes.

## Limits

- `smb2_disconnect_share_async` returns `-EIO`: Samba closes the connection at the end of the session, as in the host measurements ("Read from socket failed"). This has no effect on the data, but the end will have to be recognised cleanly.
- Dialect 2.1 without required signing; neither 3.x, nor encryption, nor mandatory signing has been tried on the 68000.
- The session runs in an application, with a stack raised to 48 KB; nothing in resident code.
- `NTLM_USER_FILE` (stdio) and newlib's `time()` are present but not exercised.
- No DNS; an IPv4 address and a port are supplied by the bench.

## Revisions

| Date | Revision |
| --- | --- |
| 17 October 2026 | Written. |
| 18 October 2026 | Filed by topic as NT-02; links and file names updated. |
| 19 October 2026 | Bench memory corrected: the emulated SE/30 has 8 MB. |
| 3 November 2026 | Bench paths updated: `scripts/samba.sh`, `scripts/samba/`, `scripts/netatalk/`; the libsmb2 probe is cited through ST-02. |
| 15 December 2026 | Patch taken up by libsmb2 upstream and removed from the repository: link to its last version in the history ([SM-14](sm-14-libsmb2-7.md)). |
