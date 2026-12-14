# BN-06 · LC 475 under Mac OS 8.1

[Français](../../fr/notes/bn-06-lc475-mac-os-8-1.md)

Bench: Snow, revision `85608d8` of the main branch; Macintosh LC 475 with 36 MB, Apple Ethernet LC Twisted-Pair Card in the PDS slot; Mac OS 8.1 with Open Transport; Samba 4.19 witness. Revision `d6e64f9` plus the snow-runner and `network-bench.sh` changes described below; Mamba's code is that of `d6e64f9`, diagnostic profile (`MambaTrace.bin`). Status: run in emulation on 14 December 2026; nothing was tried on hardware.

## Purpose

Earlier tests stopped at System 7.5.3 ([NT-03](nt-03-system-7-network.md)). This note establishes that Mamba loads, mounts an SMB share and reads it under Mac OS 8.1, on a 68040 Macintosh, and that the 8.1 Finder shows the volume.

## Machine and image

Snow emulates the LC 475 with ROM `FF7439EE` (LC 475, 575, Quadra 605, Performa 475 to 578), at 25 MHz. The PDS slot holds the Apple Ethernet LC Twisted-Pair Card: Snow builds its declaration ROM, which has no driver, and Open Transport supplies the Ethernet driver. The DaynaPORT card of the other benches is not used.

The starting image is a bare 100 MB HFS volume, "Mac OS 8.1 HD.dsk", from Infinite Mac, kept outside the repository. It is never modified. Preparing the working copy:

1. `python3 -I scripts/partition-image.py "/Applications/Mini vMac/boot608.hda" "Mac OS 8.1 HD.dsk" build/snow/systemes/macos81.hda` adds the partition map and the SCSI driver Snow requires.
2. Boot under snow-runner with `--pds-ethernet`, then set the TCP/IP control panel in the emulator:

   | Field | Value |
   | --- | --- |
   | Connect via | Ethernet |
   | Configure | Manually |
   | IP Address | `10.0.0.2` |
   | Subnet mask | `255.255.255.0` |
   | Router address | `10.0.0.1` |

   Snow's NAT offers no DHCP server. The AppleTalk control panel also offers "Ethernet"; it stays on "Printer Port".
3. The image and its PRAM are kept as `build/snow/reseau/lc475-81-ot.hda` and `pram-lc475-81.bin`.
4. The Stickies alias is removed from "Startup Items", in this copy and in the bench's base copy (`build/snow/base/lc475-81-ot-mamba.img`): its welcome notes covered the desktop.

## Bench changes

- snow-runner: option `--pds-ethernet`, which puts the Apple Ethernet LC Twisted-Pair Card behind the NAT in the PDS slot of an LC, LC II, LC III or LC 475. `cycles_per_ms` gives 25 MHz to the LC III, LC 475 and Quadra 700, and 33.3 MHz to the Quadra 800; these models used to take the Plus's rate, and the instants of `--click`, `--keys` and `--screenshot-at` fell three times too early.
- `network-bench.sh`: `MAMBA_MACHINE=LC475` selects the LC 475 ROM and the PDS card.

## Test with MambaTest

    MAMBA_MACHINE=LC475 MAMBA_NETWORK_IMAGE=build/snow/reseau/lc475-81-ot.hda \
      MAMBA_NETWORK_PRAM=build/snow/reseau/pram-lc475-81.bin scripts/network-bench.sh

Exit code 0; MambaTest reaches its end marker in 37 s of real time.

| Part | Result |
| --- | --- |
| Summary | 205 checks, 3 failures, all on the HFS startup disk |
| TCP | `.IPP` opened by Open Transport, local address `10.0.0.2`; echo, fragments, silent host, close by the server and refusal as expected |
| Raw TCP throughput | 64 KB in 10 to 11 ticks, 357 to 393 KB/s |
| SMB | dialect 2.1, share `temoin`; `temoin-64k.txt` read in 28 ticks |
| SMB volume | mounted by the extension; root listing, folder of 200 entries, working directories, Finder Info, resource fork and read contract as expected |

`OpenDriver(".ENET")` returns −21 and `OpenDriver(".ENET0")` −43: MambaTest looks for the DaynaPORT driver, absent here. Open Transport goes through the PDS card.

The three failures concern a negative position in a file of the startup disk:

| Check | Expected | Observed under 8.1 HFS |
| --- | --- | --- |
| `Read` at −10 | `posErr`, position −10 | `posErr`, position left at 40 |
| `SetFPos` to −10 | `posErr`, position −10 | `posErr`, position left at 40 |
| `GetFPos` on a negative position | `noErr`, −10 | `noErr`, 40 |

The expectation comes from the HFS of System 6 and 7, which keeps the negative position ([FS-09](fs-09-read-edge-cases.md)). The Mac OS 8.1 HFS refuses it and keeps the previous one. Mamba's volume and the RAM volume follow the expectation and pass. The difference lies in the system, not in Mamba.

### Check corrected

On the startup disk, MambaTest now accepts either behaviour, the same one for the three checks, chosen from the position the read at −10 returns; Mamba's volumes are still held to −10 ([read_semantics_tests.c](../../../src/test_app/read_semantics_tests.c)). Version `0.7.1d4`, revision `d742413` plus this correction:

| Run | Result |
| --- | --- |
| LC 475, Mac OS 8.1, same command | exit 0; 205 checks, 0 failures; the three HFS checks pass with "mark kept (Mac OS 8)" |
| `scripts/snow-matrix.sh` | exit 0; Plus and SE/30 under 6.0.8, 6.0.7 and 7.0.1: 105 checks, 0 failures each; HFS keeps −10 there |

## Test in the real Finder

    MAMBA_FINDER=1 MAMBA_SECONDS=185 MAMBA_MACHINE=LC475 \
      MAMBA_NETWORK_IMAGE=build/snow/reseau/lc475-81-ot.hda \
      MAMBA_NETWORK_PRAM=build/snow/reseau/pram-lc475-81.bin \
      scripts/network-bench.sh --double-click 592,52,58000 --keys "72000,Mamba{cmd-o}" \
      --click 300,300,140000 --double-click 592,172,145000 --screenshot-at 180000

The 8.1 Finder starts; the bench opens "Macintosh HD" and launches MambaTest in connect mode, which leaves the volume mounted. Exit code 0.

| Point | Observed |
| --- | --- |
| Connection | `connect err=0` in 90 to 96 ticks, password wiped |
| Desktop | `temoin` under "Macintosh HD", network volume icon; "Mamba", the RAM volume of the diagnostic profile, beside it |
| Window | opened by double-click, in list view: 11 items, modification dates, expandable folders, read-only volume padlock, "zero K available" |

## Limits

- No document of the share opened in an application under 8.1.
- Diagnostic profile only; the production profile (`MAMBA_INIT=build/retro68/Mamba.bin`) and the Chooser were not tried under 8.1.
- No real LC 475 tried, nor the DaynaPORT card under 8.1.

## Revisions

| Date | Revision |
| --- | --- |
| 14 December 2026 | Written. |
| 14 December 2026 | Negative-position check corrected in MambaTest, runs replayed. |
