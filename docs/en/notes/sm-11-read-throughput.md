# SM-11 · Read throughput

[Français](../../fr/notes/sm-11-read-throughput.md)

Bench: real SE/30 under System 6.0.8, BlueSCSI v2 as a Wi-Fi DaynaPORT, MacTCP 2.0.6; Snow v1.5.0, Plus with 4 MB and SE/30 with 8 MB, System 6.0.8, witness Samba 4.19 behind the bench relay. Base revision `8baa7f7` plus this change. Status: gap measured on hardware; fixes run in emulation, not yet on hardware.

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

## Limits

- With a server that requires signing, the throughput is bounded by the HMAC-SHA256 computation; without signing, the gain on the real SE/30 is not measured.
- The size of the Finder's reads on a large file is not recorded.
- libsmb2's own time on the 68030 and the copy of the data out of MacTCP's buffer are not measured.

## Revisions

| Date | Revision |
| --- | --- |
| 20 October 2026 | Written. |
| 20 October 2026 | 8.1 MB copy on the real SE/30; cost of checking signatures. |
