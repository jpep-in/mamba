# DV-04 · Session information and last transfer; `sysz` margin

[Français](../../fr/notes/dv-04-session-info-and-last-transfer.md)

Bench: Snow 85608d8 (snow-runner), Macintosh Plus, 4 MB, System 6.0.8 on the bench's network image (MacTCP, `--ethernet 3`); Clarice 0.9.1; Mamba in the production profile, `0.7.1d16 (2f2c1cf-dirty)`; the témoin Samba server through `scripts/tcp-relay.py` (port 1446). Revision `2f2c1cf` plus the working tree. Status: run in emulation; throughput computation tested on the host.

## Purpose

The `.Mamba` driver gets three codes, which Clarice's `smb` command uses:
- `Status` 131 (`kMambaCsSession`) returns a `MambaSession` structure: state, negotiated dialect, server, share, user, time the session opened, and the last file read on the SMB volume (`MambaTransfer`);
- `Control` 133 (`kMambaCsResetStats`) sets the counters and the last transfer back to zero;
- `Control` 134 (`kMambaCsClearTrace`) empties the trace log.

The note checks these codes and the measurement of the last transfer, and records the margin of the `sysz` resource the test brought to light.

## Measuring the last transfer

[smb_files.c](../../../src/extension/smb_volume/smb_files.c) keeps, for each fork open on the server, the time of its `Open`, the bytes given to the application and the ticks spent in its `Read` calls. At `Close`, if bytes were read, it copies these values, the name and the fork into `MambaTransfer`. The end-to-end time runs from the `Open` to the end of the `Close`. The clock is `Ticks`, to the sixtieth of a second, read in the hook without any Memory Manager call. Forks served from memory, the Desktop and `Icon\r`, are not counted.

`smb info` derives two throughputs from it in kilobytes (1,024 bytes) per second, computed in 32-bit integers ([smb_format.c](../../../src/clarice/smb_format.c)). libgcc's 64-bit division brought an `.eh_frame` section that Clarice's module packer refuses (`unsupported relocation 0`). The computation is exact for any size and duration that fit in 32 bits; `tests/host/test_smb_format.c` checks it, up to 4 GB in one second.

## Method

A copy of the network image gets the new Mamba, with one saved server, and the `smb.clx` module. Commands typed through `--keys`, outputs read back with `hcopy -t`:

```sh
snow-runner --rom MacPlus-v3.ROM --hdd 0=net7.img --work-dir fil5 --pram pram.bin \
  --ethernet 3 --datetime "2026-12-16 12:00:00" --seconds 600 --cycles 7300000000 …
```

Two runs: `x3` (the codes alone, `TeachText 1.2` for a resource fork) and `fil5`, the running example whose outputs the [command's README](../../../src/clarice/README.md) reproduces.

## Results

| Command | Observed output | Status |
| --- | --- | --- |
| `smb info`, share mounted | server, share `temoin`, user `mamba`, `SMB 2.1`, `replies checked`, connection time | 0 |
| `smb stats --reset` | `SMB counters reset.`; then 0 calls, 0 bytes | 0 |
| `smb trace --clear` | `Trace log cleared.`; sequence numbers start again from 0 | 0 |
| `cat temoin-64k.txt > /dev/null` then `smb info` | 65,536 bytes; end to end 1.8 s, 36.6 KB/s; in Mamba 1.6 s, 40.0 KB/s | 0 |
| `cp temoin-64k.txt copie.txt` then `smb info` | end to end 2.2 s, 28.9 KB/s; in Mamba 1.6 s, 40.9 KB/s | 0 |
| `cp 'TeachText 1.2' tt` then `smb status` | `last file: TeachText 1.2 (resource fork), 19052 bytes in 0.8 s, 23.8 KB/s` | 0 |
| `smb info autre` | `no Mamba volume has that name.` | 1 |
| `smb stats --bogus` | `Usage: smb stats [--reset]` | 2 |

The time spent in Mamba does not change between `cat` to `/dev/null` and `cp`; the 0.6 s gap with `cp` is the writing of the copy to the startup disk. These throughputs are Snow's and only serve to compare two tests.

## `sysz` margin

The first run of this version failed to mount: `the server could not be reached (error 0, MacTCP 0)`, and `smb stats` showed a libsmb2 block of 0 bytes. Reserving the 112 KB block, at startup and then at connection, had failed (`memFullErr`). The production profile's `sysz` resource asked for 384 KB of system heap. The code has grown since [MM-03](mm-03-production-profile.md), and about 2 KB more were enough to leave the block no room. Version `0.7.1d15` still reserved that block ([DV-03](dv-03-smb-commands-against-samba.md)): the margin left was therefore under 2 KB.

With `sysz` raised to 392 KB ([mamba_init.r](../../../src/extension/mamba_init.r)), `smb stats` shows at startup `libsmb2 block 0 in use, 0 at peak, 114684 bytes` and `memory reserved 126976 bytes`, and mounting succeeds. The cost of these 8 KB for applications has not been measured again. The resource was later brought down to 344 KB, once libsmb2 was stripped of the text of its error messages ([MM-04](mm-04-libsmb2-error-strings.md)).

`smb` reported this case with a misleading message: `memFullErr`, returned before any connection, passed for a network error. It now says that Mamba could not reserve its memory in the system heap; this message is compiled, not run.

## Limits

- Durations are measured to the sixtieth of a second: a file read in under a second gives an approximate throughput.
- Only the last file closed is kept; copying several files gives only the last one.
- Not tried: SE/30, System 7, hardware; a file larger than 64 KB; measuring the free space left in the system heap.

## Revisions

| Date | Revision |
| --- | --- |
| 16 December 2026 | Written. |
| 16 December 2026 | Pointer to MM-04: `sysz` brought down to 344 KB. |
