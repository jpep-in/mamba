# NT-03 · Network under System 7.0.1 and 7.5.3 on the SE/30

[Français](../../fr/notes/nt-03-system-7-network.md)

Bench: Snow v1.5.0, SE/30 with 8 MB, System 7.0.1 with MacTCP 2.0.6, System 7.5.3 with Open Transport, emulated DaynaPORT card, witness Samba 4.19. Base revision `1609494` plus this change. Status: run in emulation; nothing was tried on hardware.

## Purpose

Until now, the network had only been tried under System 6.0.8. This note reports the full network bench, MambaTest and the SMB volume, run on the SE/30 under System 7.0.1 with MacTCP, then under System 7.5.3 with Open Transport and its MacTCP compatibility. It describes the preparation of both images and the two discrepancies found in MambaTest.

## Results

| Test | 7.0.1, MacTCP | 7.5.3, Open Transport |
| --- | --- | --- |
| Network bench, diagnostic profile | 124 checks out of 124 | 124 checks out of 124 |
| Network bench, production profile | 67 checks out of 67 | 67 checks out of 67 |
| libsmb2 session on the `temoin` share | 610 ticks | 739 ticks |
| 64 KB read through the File Manager, Mamba volume | 984 ticks | 828 ticks |
| Discovery by MambaTest: mDNS to the bench's Mac, NetBIOS to the witness Samba | both servers found, 135 and 143 ticks | both servers found, 243 and 242 ticks |
| Free system heap at startup, production | 109,328 bytes | 302,120 bytes |

Both systems serve the SMB volume as under 6.0.8: UDP discovery, listing, reading, resource fork read by the Resource Manager, Macintosh names, node eviction, network loss, reconnection and release of the block after unmount. The `.Mamba` driver and MacTCP open with no change to the extension's code. Under System 7, the system heap grows on demand: the room kept for MacTCP ([CH-02](ch-02-chooser-connection.md)) is not needed there, but does no harm.

## Network images

Both images stay outside Git, in `build/snow/reseau/`, and start from [Infinite Mac](https://github.com/mihaip/infinite-mac) volumes wrapped by [partition-image.py](../../../scripts/partition-image.py). The PRAM designates EtherTalk (`$E0`–`$E3` = `00 00 00 0A`), as under 6.0.8 ([NT-01](nt-01-mactcp-under-snow.md)).

**7.0.1: `se30-701-enet.hda`, PRAM `pram-se30-701.bin`.** MacTCP 2.0.6, MacTCP Prep and MacTCP DNR are copied into the System Folder. The DaynaPORT 7.5.3 installer ends without error but adds nothing to the System: its driver list stays that of the original, and the MacTCP control panel shows no Ethernet connection; MambaTest then gets `-43` when opening `.IPP`. Two resources were taken from the System 6.0.8 in which the same installer had succeeded, then added to the System 7.0.1 with Rez:

| Resource | Origin | Role |
| --- | --- | --- |
| `DRVR` 62 `.ENET0` | DaynaPORT SCSI/Link 1.2.2f0 | Driver of the card |
| `DRVR` 127 `.ENET` | Ethernet Shell 127.0.5, Apple | Replaces the 7.0.1 shell, 127.0.1 |

Both were added together: adding `.ENET0` alone under the 127.0.1 shell was not tried. MacTCP then finds the card; its address and gateway (`10.0.0.2`, `10.0.0.1`) are those of the 6.0.8 image.

**7.5.3: `se30-753-ot.hda`, PRAM `pram-se30-753.bin`.** The image contains Open Transport 68K, ENET Compatibility and the TCP/IP control panel, but not MacTCP. Only `DRVR` 62 `.ENET0` is added: the 7.5.3 Ethernet shell, 127.2, finds it. The TCP/IP control panel, opened in the emulator, then offers "Alternate Ethernet"; it is set by hand, since Snow's NAT offers no DHCP server:

| Field | Value |
| --- | --- |
| Connect via | Alternate Ethernet |
| Configure | Manually |
| IP Address | `10.0.0.2` |
| Subnet mask | `255.255.255.0` |
| Router address | `10.0.0.1` |

## Commands

```bash
MAMBA_MACHINE=SE30 MAMBA_NETWORK_IMAGE=build/snow/reseau/se30-701-enet.hda MAMBA_NETWORK_PRAM=build/snow/reseau/pram-se30-701.bin scripts/network-bench.sh
```

```bash
MAMBA_SECONDS=300 MAMBA_MACHINE=SE30 MAMBA_NETWORK_IMAGE=build/snow/reseau/se30-753-ot.hda MAMBA_NETWORK_PRAM=build/snow/reseau/pram-se30-753.bin scripts/network-bench.sh
```

`MAMBA_INIT=build/retro68/Mamba.bin` selects the production profile. Under 7.5.3, startup takes about 80 emulated seconds, hence the 300-second limit.

## Installation from the distribution floppy

The three files of `Mamba.dsk` ([build](../contributing/build.md)) were copied into a folder of the 7.5.3 image, which did not contain Mamba; the ROM ejects a floppy with no System, hence this copy. In the Finder, under the emulator:

| Step | Observation |
| --- | --- |
| Double-click on "Lisez-moi" | SimpleText opens it; accents and version correct |
| Mamba dragged onto the System Folder icon | the Finder offers to put it in Extensions; "OK" puts it there |
| MambaChooser dragged likewise | same dialog, same result |
| Restart, Chooser | the MambaChooser icon appears; a click shows "Select an SMB server:", empty list since there is no server on the NAT's subnet |

## Discrepancies found

**Time given to the driver.** After unmount, the libsmb2 block is given back to the system heap by the `.Mamba` driver's `accRun`. Under 7.0.1, MambaTest's wait loop, which only called `SystemTask`, never got that `accRun`: three checks failed, with a release counter at zero. With `GetNextEvent`, empty mask, in the same loop, the block is given back. MambaTest now initialises the Toolbox so as to call it; without that initialisation, `GetNextEvent` blocked the test. The Finder calls the event routines in its main loop: the release should therefore happen there, but it was not observed under the System 7 Finder.

**Open Transport's MacTCP compatibility.** Two behaviours differ from MacTCP:

| Test | MacTCP | Open Transport 7.5.3 |
| --- | --- | --- |
| Connection refused by the host | `openFailed` (-23015) | `connectionTerminated` (-23012) |
| 64 KB received in an 8 KB stream buffer | received | 8,760 bytes, then nothing until the timeout, in all three runs |
| 64 KB received with a 32 or 64 KB buffer | received | received |

The refusal check accepts both codes. The 8 KB buffer is now only measured: Mamba's sockets use 32 KB ([transport](../how-it-works/transport.md)). This removal takes the diagnostic bench from 125 to 124 checks, and the production one from 68 to 67.

## Limits

- Connecting through the Chooser was tried neither under 7.0.1 nor under 7.5.3; under 7.5.3, only the display of the entry was.
- Installing the DaynaPORT driver with Rez replaces the installer; on hardware, the installer or an already equipped System remains to be tried.
- The release of the block under the System 7 Finder was not observed.

## Revisions

| Date | Revision |
| --- | --- |
| 19 October 2026 | Written. |
