# SM-11 · Read throughput

[Français](../../fr/notes/sm-11-read-throughput.md)

Bench: real SE/30 under French System 6.0.7, BlueSCSI v2 as a Wi-Fi DaynaPORT, MacTCP 2.0.6; Snow v1.5.0, Plus with 4 MB and SE/30 with 8 MB, System 6.0.8, witness Samba 4.19 behind the bench relay. Base revision `8baa7f7` plus this change. Status: gap measured on hardware; fixes run in emulation, not yet on hardware.

## Purpose

On the real SE/30, Mamba reads about four times slower than Fetch on the same hardware ([CH-05](ch-05-broadcast-discovery-and-dialog.md)). This note looks for where the time goes and describes two changes to reading: a larger read-ahead, and READ requests sent together.

## Gap on hardware

| Transfer, real SE/30 | Throughput |
| --- | --- |
| Fetch 3, passive FTP, 10 MB | about 88 KB/s |
| Mamba, 38 MB copy in the Finder, revision `0e1bd53` | about 21 KB/s |

## Where the time goes

**Under Snow, the same gap.** In MambaTest, 64 KB of raw TCP arrive in 235 to 281 ticks; the same 64 KB read through libsmb2, in 16 KB requests, in 1,100 ticks. The gap lies below the File Manager.

**Capture.** A capture of the emulated DaynaPORT card (`snow-runner --pcap`) shows, for each 16 KB READ:

| Step, from the sending of the READ | Time |
| --- | --- |
| First byte of the reply | 0.32 s |
| Reply received, except the last segment | 0.36 s |
| Last segment, sent only after the Macintosh's acknowledgement | 0.46 s |
| Next READ | 0.50 s |

Each request therefore pays a fixed cost, latency and the wait for the last segment, larger than the transfer of its data. Under Snow, the NAT and the bench relay inflate that cost; on hardware, it is not measured.

**The Finder's reads.** A breakpoint on the `_Read` trap, while the Plus's Finder copies a 64 KB file, shows an asynchronous read and a 64 KB read; the parameter block could not be recorded, its address carrying a high bit. The Finder therefore seems to read in large blocks: the direct read path, without read-ahead, is what matters for a copy.

## Changes

| Element | Before | After |
| --- | --- | --- |
| Read-ahead, for a read shorter than it | 16 KB | 32 KB |
| Long read | READs of at most 32 KB, one after the other | READs of at most 60 KB, up to four sent together, of equal sizes in multiples of 4 KB |

The READs sent together overlap: while one reply arrives, the others are already at the server, and the last segment of one leaves with the start of the next. Each READ below 64 KB costs only one SMB 2.1 credit. All replies are awaited before returning: no request stays pending with the caller's buffer ([smb_files.c](../../../src/extension/smb_volume/smb_files.c)).

**Memory.** The libsmb2 block peak goes from 73,752 to 90,140 bytes, out of 114,688 in production. A 64 KB read-ahead would not fit the production block.

## Results in emulation

```bash
MAMBA_MACHINE=SE30 scripts/network-bench.sh
```

MambaTest adds a check: the 64 KB file read in a single `FSRead`.

| 64 KB read, Mamba volume | SE/30, before | SE/30, after | Plus, before | Plus, after |
| --- | --- | --- | --- | --- |
| 4 KB `FSRead`s (read-ahead) | 955 ticks | 682 ticks | 1,531 ticks | 1,174 ticks |
| A single 64 KB `FSRead` (direct read) | 613 ticks | 514 to 533 ticks | not measured | 712 to 811 ticks |

Under Snow, the gain of READs sent together is small: the NAT and the relay impose their own wait. Only the hardware will tell the real gain.

## Message signing

After these changes, the real SE/30 copied an 8.1 MB file from the macOS share in 5 minutes 30, that is about 25 KB/s, against 21 before.

The macOS share requires signing. Once signing is in effect, libsmb2 computes again and compares the signature of every message received, READ replies included: in SMB 2.1, an HMAC-SHA256 over the whole message ([socket.c](../../../external/libsmb2/lib/socket.c)). The witness Samba does not require it: the bench did not pay for that computation. MambaTest now measures an HMAC-SHA256 of 64 KB through libsmb2's code ([signing_cost.c](../../../src/test_app/signing_cost.c)):

| Machine, under Snow | HMAC-SHA256 of 64 KB | Computation throughput |
| --- | --- | --- |
| SE/30 | 154 ticks | 25.5 KB/s |
| Plus | 660 ticks | 6.0 KB/s |

The computation throughput on the SE/30 is that of the copy on the real SE/30: checking the signatures bounds reading from a server that requires them. Compiled with `-O2` instead of `-Os`, libsmb2's code gains only 3% (150 ticks); that change is not kept.

## SHA-256 in 68000 assembly

Signing is kept: the computation is made faster. libsmb2 patch 0004 replaces the byte-by-byte input of `SHA256Input` with a copy by whole blocks, and the compression of one block with [sha256_68k.s](../../../src/smb2port/sha256_68k.s). The code stays valid on the 68000: the rotations are made of `SWAP` and shifts of at most 7 bits; the SE/30's floating-point FPU is of no use here.

| Version, under Snow | HMAC-SHA256 of 64 KB, SE/30 | Plus |
| --- | --- | --- |
| libsmb2's C, `-Os` | 154 ticks, 25.5 KB/s | 660 ticks, 6.0 KB/s |
| Assembly, variables in memory, 8 rounds unrolled | 114 ticks | 411 ticks |
| Assembly, variables in registers, 8 rounds unrolled | 106 ticks | 379 ticks |
| Assembly, variables in registers, one round per loop (kept) | **88 ticks, 44.7 KB/s** | **397 ticks, 9.9 KB/s** |

The compression alone takes 111 of the first version's 114 ticks: the input and the HMAC around it cost almost nothing. The one-round loop fits the 68030's 256-byte instruction cache, unlike the eight unrolled rounds; it loses 5% on the Plus, which has no cache.

**Checks.** MambaTest compares SHA-256 of "abc" (FIPS 180), RFC 4231 case 1, a message at an odd address and 64 KB of zeros with digests computed on the host. A second libsmb2 session requires signing from the witness Samba and reads the 64 KB file again: the cksum is right, every reply having passed the HMAC check.

| libsmb2 session, 64 KB file, under Snow | SE/30 | Plus |
| --- | --- | --- |
| Without signing | 1,042 ticks | 1,621 ticks |
| With signing | 1,211 ticks | 2,087 ticks |
| Network bench, diagnostic | 131 checks out of 131 | 131 checks out of 131 |
| Network bench, production | 74 checks out of 74 | 74 checks out of 74 |

The macOS share could not be replayed under Snow: the `mamba` account's test password is now refused there.

## Share of the whole-block input

Patch 0004 combines two changes: the whole-block input of `SHA256Input`, in C, and the compression in assembly. Only the input could be proposed to libsmb2 upstream, and its own gain had not been measured. Measurement of 15 December 2026, libsmb2 `42ae6b4`, Mamba `1aba5d8`, with three variants built outside the repository: without patch 0004, with only its input hunks (`MAMBA_SHA256_BLOCK` defined, compression in C), and the whole patch. The first two replace `MambaTest.bin` and `MambaTrace.bin` in `build/retro68` for the length of a run, restored afterwards; each run is `scripts/network-bench.sh`, and `MAMBA_MACHINE=SE30` for the SE/30, with exit code 0 and 203 checks of 203, MambaTest's digests included.

| HMAC-SHA256 of 64 KB, under Snow | SE/30 | Plus |
| --- | --- | --- |
| libsmb2's C, byte-by-byte input | 95 ticks | 661 ticks |
| Whole-block input, compression in C | 78 ticks (−18%) | 561 ticks (−15%) |
| Whole patch 0004, compression in assembly | 60 ticks (−37%) | 397 ticks (−40%) |

The whole-block input thus gives on its own nearly half of the gain on both machines. The SE/30 time without the patch, 95 ticks, differs from October's 154 ticks: the bench has since used Snow's main branch ([BN-05](bn-05-snow-main-branch.md)). Durations compare only within one series.

On the host (Apple M4, clang, `-O2` and `-Os`), a program outside the repository links `sha224-256.c` with libsmb2's `sha1.c`, `sha384-512.c`, `usha.c` and `hmac.c`. It hashes 600 messages of 0 to 300,000 bytes, fed in pieces of random size, and compares the digests with those of Python's `hashlib`: no difference, with and without the whole-block input. The throughput over 64 KB, over three series, goes from about 240 MB/s to about 410 MB/s for SHA-256 as for HMAC-SHA256.

## Intermittent stall under Snow

About once in ten runs under Snow, the SE/30 production bench failed: of the two 32 KB READs of one 64 KB `FSRead`, the second got no reply within 15 s, the connection was declared lost and nine later checks failed (`32768 bytes in 1242 ticks ... err -36`).

**Capture.** On the failing run, the bench relay passed 164,260 bytes from Samba toward the Macintosh; the capture of the DaynaPORT card shows only 164,092 delivered. Sequence numbers are continuous and nothing is retransmitted. The stream stops inside the second READ reply, of 32,848 bytes, 168 bytes short of its end. The Macintosh acknowledged everything it received and its window stayed open, at about 22 KB: nothing more was sent to it. Neither Mamba, MacTCP nor libsmb2 holds these bytes.

**Cause.** Snow v1.5.0's NAT (`snow_nat`, `forward_tcp_os_to_smoltcp`) reads up to 64 KB from the host socket as soon as smoltcp's transmit buffer has any room, then `send_slice` accepts only what fits: the rest is lost without a message. A single 32 KB reply almost always fits in this 64 KB buffer; two replies sent together, about 65.7 KB, can exceed it. On the real SE/30, without this NAT, copies did not show this stall.

**Bench fix.** Reading at most the buffer's free room (`send_capacity() - send_queue()`) removes the loss. With a snow-runner fixed this way, 20 consecutive runs of the SE/30 production bench pass, 79 checks out of 79 each, the 64 KB `FSRead` in 462 to 547 ticks (once 187), with no truncated SMB stream in the captures. Another series exposed a second defect, unrelated to reading: the relay's "mute" command left from a local port MacTCP had reused, and Snow's NAT ignored its SYN ([SM-10](sm-10-intermittent-connection-refusal.md)). Once that port is chosen by Mamba, 20 new consecutive runs, built from the repository, pass: 79 checks out of 79 each, the 64 KB `FSRead` in 417 to 550 ticks. Mamba's read code does not change: the defect is in Snow's NAT, not in Mamba. The fix was a local patch of the NAT, `0001-nat-tcp-read-only-what-fits`, applied to a copy of Snow before snow-runner was built. Snow v1.6.0's rewritten NAT fixes the defect upstream; the patch is removed since the bench uses Snow's main branch ([BN-05](bn-05-snow-main-branch.md)).

## Limits

- With a server that requires signing, the throughput stays bounded by the HMAC-SHA256 computation, now around 45 KB/s on the SE/30 under Snow; the gain on the real SE/30 is not measured.
- The size of the Finder's reads on a large file is not recorded.
- libsmb2's own time on the 68030 and the copy of the data out of MacTCP's buffer are not measured.

## Revisions

| Date | Revision |
| --- | --- |
| 20 October 2026 | Written. |
| 20 October 2026 | 8.1 MB copy on the real SE/30; cost of checking signatures. |
| 20 October 2026 | SHA-256 in 68000 assembly, signed session checked. |
| 20 October 2026 | Intermittent stall under Snow: bytes lost by Snow's NAT, cause established by capture. |
| 20 October 2026 | Snow NAT fix added to the bench (`patches/snow`), not reported upstream; 20 consecutive runs. |
| 21 October 2026 | System of the real SE/30 corrected: French System 6.0.7, not 6.0.8. |
| 14 December 2026 | NAT patch removed: defect fixed upstream, bench on Snow's main branch ([BN-05](bn-05-snow-main-branch.md)). |
| 15 December 2026 | Share of the whole-block input, measured alone under Snow and on the host. |
