# BN-05 · Moving to Snow's main branch

[Français](../../fr/notes/bn-05-snow-main-branch.md)

Bench: Snow, revision `85608d8` of the main branch (8 December 2026), compared with v1.5.0 and v1.6.0; 4 MB Plus under System 6.0.8, 8 MB SE/30 under 6.0.8, 6.0.7 and 7.0.1, LC under 7.0.1; witness Samba 4.19. Base revision `67f1c79` plus this change, version `0.7.0d29`. Status: run in emulation; nothing was tried on hardware.

## Purpose

The bench relied on Snow v1.5.0, with a local fix to its NAT ([SM-11](sm-11-read-throughput.md)). Snow v1.6.0 adds the Macintosh LC and its built-in colour video, which shows System 7's colour icons ([FN-07](fn-07-volume-colour-icon.md)), and its rewritten NAT fixes the byte loss of SM-11. But v1.6.0 breaks the DaynaPORT card: under System 6.0.8, on the Plus, `OpenDriver(".ENET0")` returns −1, and MambaTest stops before the network. Reverting locally four commits of v1.6.0's 5380 SCSI controller (`31ba219`, `4b827dd`, `6b5c637`, `f4ced35`) gives the card back to the driver. This note establishes that the main branch fixes this defect with no local fix, describes the port of snow-runner and reports the full verification of the bench.

## Port of snow-runner

The main branch describes devices by a list of configurations: bus, slot, device model, ROM and function. [main.rs](../../../tools/snow-runner/src/main.rs) follows it:

- the SCSI disks, the DaynaPORT card (`DaynaPortScsiLink`, NAT or tap link) and the SE/30 video are given to `Emulator::new`; snow-runner refuses to start if Snow sets one of them aside;
- the floppy goes through `LoadMedia` on slot `1` of the SWIM bus;
- the network capture and the mouse name the adapter and the display;
- memory reads, which relied on `Disassemble` and the `NextCode` event, both gone, go through `MemoryExport` at logical addresses. Snow writes the range to a file during the tick that follows the command, and gives zeros for what it cannot read. Dumps (`--dump`, `--dump-deref`) and the record of breakpoint stops (`--break`, `--watch`) depend on it.

The NAT fix, the copy of Snow prepared by `prepare-snow.sh` and the `patches/snow` folder are removed: the main branch holds the upstream fix of SM-11.

**Verification of the port.** The same run, the real Finder under 6.0.8 on the Plus for 40 seconds with MambaTrace, was played with the old snow-runner (v1.5.0) and the new one:

```bash
MAMBA_SECONDS=40 MAMBA_EXTENSIONS=build/retro68/MambaTrace.bin scripts/snow-bench.sh --finder --dump-deref 3F2,-4,41D0 --dump 3F2,4 --watch 3F2 --break-max 3
```

| Reading | v1.5.0 | Main branch |
| --- | --- | --- |
| Exit code | 0 | 0 |
| Emulated cycles in 40 s | 2,865,981,542 | 6,507,889,248 |
| `--dump 3F2,4` | identical | identical |
| `--dump-deref` | `$0003F2 → $0242B8 → $065B94`, 16,848 bytes | same chain, same 16,848 bytes |
| Trace log decoded by `trace-log.py` | 19 entries, none lost | identical text |
| `--watch 3F2`, `arrets.log` | 3 stops | 3 stops at the same PCs and registers; the bytes under A0 differ at the last two, a stack area read at a different moment |

The main branch emulates 2.3 times as many cycles in the same real time.

## Two defects of the bench

On the main branch, the Plus network bench finds the card (`.ENET0` err 0) and plays its 203 checks, three of which fail. The same three fail with the locally fixed v1.6.0. They come from the bench, not from Snow or Mamba.

**Control relay.** The cut and mute checks send one byte to the control port of the [relay](../../../scripts/tcp-relay.py). The relay keeps in its list the connections the Macintosh has already closed. With the new NAT, those closes reach the host; macOS then refuses `SO_LINGER` on their socket (`EINVAL`), the exception ends the control thread, the cut does not happen, and the next command is refused (−23015). The relay now ignores this error: there is nothing to reset on a connection already closed.

**Asynchronous echo.** The check "tcp async echo, application not blocked" required MambaTest to count at least one loop while waiting for the receive. The main branch's NAT sends the echo back during the send, which is synchronous: the receive is over before the wait, and the count is zero. The check now verifies that the receive is still pending when `TCPRcv` gives control back ([tcp_tests.c](../../../src/test_app/tcp_tests.c)); the number of loops is only reported.

## Results

```bash
scripts/network-bench.sh
```

```bash
MAMBA_MACHINE=SE30 MAMBA_NETWORK_IMAGE=build/snow/reseau/se30-701-enet.hda MAMBA_NETWORK_PRAM=build/snow/reseau/pram-se30-701.bin scripts/network-bench.sh
```

```bash
scripts/snow-matrix.sh
```

| Run | Exit code | Result |
| --- | --- | --- |
| Network bench, Plus, 6.0.8 | 0 | 203 checks out of 203; receive still pending after `TCPRcv`; cut: error −36 in 1 tick; mute: error −36 after 902 ticks |
| Network bench, SE/30, 7.0.1 | 0 | 205 checks out of 205; cut: −36 in 0 ticks; mute: −36 after 900 ticks |
| Matrix, Plus and SE/30, 6.0.8, 6.0.7, 7.0.1 | 0 | 105 checks out of 105 in each of the six cases |
| LC, 7.0.1, 256 colours, real Finder and Chooser | 0 | icon of the `temoin` volume and icon of the "Other…" dialog in colour ([FN-07](fn-07-volume-colour-icon.md)) |

The mute delay is that of Snow v1.5.0 (902 ticks); the cut, seen after 57 ticks with v1.5.0, is now seen almost at once.

`MAMBA_MACHINE=SE30` used alone keeps the Plus image and PRAM: the SE/30 ROM resets that PRAM, AppleTalk no longer names EtherTalk, and `.ENET0` returns −1. The finding is the same with v1.5.0, the fixed v1.6.0 and the main branch; it is not a regression.

## Limits

- Revision `85608d8` is not a published release of Snow. It is pinned in [Cargo.toml](../../../tools/snow-runner/Cargo.toml) and `Cargo.lock`.
- The SE/30 network bench under 6.0.8 was not replayed: no SE/30 PRAM for the 6.0.8 image is kept.
- The NAT delays described in [test-bench.md](../contributing/test-bench.md), about 200 ms per acknowledgement and a 45-second guard after a close ([SM-10](sm-10-intermittent-connection-refusal.md)), were measured with v1.5.0 and not measured again.
- The LC PDS Ethernet card and the SE/30 DaynaPORT E/si30, added by the main branch, are not used.
- The production profile, System 7.5.3 and the AppleShare comparison bench ([BN-04](bn-04-appleshare-comparison.md)), whose tap interface only builds under Linux, were not replayed.

## Revisions

| Date | Revision |
| --- | --- |
| 14 December 2026 | Written. |
