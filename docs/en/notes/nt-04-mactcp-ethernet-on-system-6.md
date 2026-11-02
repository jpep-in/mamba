# NT-04 · What MacTCP needs for Ethernet under System 6

[Français](../../fr/notes/nt-04-mactcp-ethernet-on-system-6.md)

Bench: Snow v1.5.0, 4 MB Plus, English System 6.0.8, MacTCP 2.0.6, emulated DaynaPORT card, witness Samba 4.19, production extension `Mamba.bin`, revision `57a2e01`. Status: run in emulation; nothing has been tried on hardware.

## Purpose

An installation kit for the BlueSCSI as a Wi-Fi DaynaPORT should install as few files as possible: each extension takes room in the system heap, and the Plus's is already too tight for MacTCP ([CH-05](ch-05-broadcast-discovery-and-dialog.md)). Mamba only uses TCP and UDP. This note finds out whether MacTCP 2.0.6 reaches the DaynaPORT card with its driver alone, without AppleTalk 58 or EtherTalk Phase 2.

## What the DaynaPORT Installer installs

The "DaynaPORT Script" of the "DaynaPORT Installer" image (Installer 3.4, DaynaPORT 7.5.3), read outside the emulator with hfsutils and [list-resources.py](../../../scripts/list-resources.py):

- **Observed in the files.** "Network Resources SCSI/Link" holds only `DRVR` 62 `.ENET0`, 11,882 bytes: that is the whole SCSI/Link driver.
- **Read in the script.** The fields of the `inpk`, `inra` and `infa` resources are interpreted, not documented. The "DaynaPORT SCSI/Link" package of "Customize" groups four packages: `DRVR` 62 `.ENET0` after removing any other `.ENET0`; `DRVR` 127 `.ENET` (Apple's "Ethernet Shell"); the Network control panel; EtherTalk Phase 2, after removing older versions of EtherTalk. AppleTalk 58 is a separate package, for System 6 and for System 7.

On the Plus, `DRVR` 127 cannot be installed at its number and MacTCP does without it ([NT-01](nt-01-mactcp-under-snow.md)).

## Images

All derive from `build/snow/reseau/system608-reseau.hda` ([NT-01](nt-01-mactcp-under-snow.md)), whose MacTCP is set to `10.0.0.2`, gateway `10.0.0.1`. Its System differs from `System-avant.bin`, a copy taken before the Installer, only by the Installer's additions: `DRVR` 62 and 127, `INIT` 18, `atlk` 1 and 3, `ltlk` 0 to 3, `iopc` 127 and 128, a larger `ROv#` 1660, and the removal of `DRVR` 40 `.XPP`.

| Image | System | Files removed from the System Folder |
| --- | --- | --- |
| `kit-enet0.hda` | `System-avant.bin` plus `DRVR` 62 alone | AppleTalk, EtherTalk Phase 2, Network, Responder |
| `kit-et2.hda` | same System | AppleTalk, Network, Responder |
| `kit-at58.hda` | the Installer's | EtherTalk Phase 2, Network |
| `kit-sans-network.hda` | the Installer's | Network |

The System of `kit-enet0.hda` is produced by Retro68's Rez: `Rez --copy System-avant.bin --data <original data fork> -t ZSYS -c MACS`, with `DRVR` 62 described as `data` with its `sysheap, locked` attributes. The original's Finder flags are then copied into the MacBinary header. The images stay outside Git.

## Results

**Network bench.** Command, with `IMAGE` and `PRAM` varying from row to row:

```bash
MAMBA_NETWORK_IMAGE=build/snow/reseau/IMAGE MAMBA_NETWORK_PRAM=build/snow/reseau/PRAM MAMBA_INIT=build/retro68/Mamba.bin scripts/network-bench.sh
```

| Image | PRAM | Exit code | Observed |
| --- | --- | --- | --- |
| `system608-reseau.hda` | `pram-reseau.bin` (EtherTalk) | 0 | 113 checks, 0 failures |
| `kit-sans-network.hda` | `pram-reseau.bin` | 0 | 113 checks, 0 failures |
| `kit-sans-network.hda` | `pram-kit-et-inactive.bin`: EtherTalk, AppleTalk inactive (`$13` = `$20`) | 0 | 113 checks, 0 failures; `$13` is still `$20` at the end of the run; system heap before the network identical to the previous row: 707,378 bytes, 11,300 free |
| `kit-enet0.hda` | `pram-reseau.bin` | 2 | `.ENET0` opens; `OpenDriver .IPP` does not return before the timeout |
| `kit-enet0.hda` | `$E0`–`$E3` zeroed (LocalTalk) | 2 | same hang |
| `kit-enet0.hda` | AppleTalk inactive (`$13` = `$20`) | 2 | same hang |
| `kit-enet0.hda` | blank, 256 zero bytes | 2 | same hang; the ROM reset the PRAM to its defaults (`$10` = `$A8`) |
| `kit-at58.hda` | `pram-reseau.bin`, then blank | 2 | same hang |

**Interfaces offered by MacTCP.** The control panel is opened in the real Finder, through the Control Panel:

```bash
MAMBA_CHOOSER=1 MAMBA_SECONDS=60 MAMBA_NETWORK_IMAGE=build/snow/reseau/IMAGE MAMBA_INIT=build/retro68/Mamba.bin scripts/network-bench.sh --drag 20,9,40,139,26000 --click 140,195,45000 --screenshot-at 56000
```

| Image | What MacTCP shows |
| --- | --- |
| `kit-enet0.hda` | LocalTalk only |
| `kit-et2.hda` | LocalTalk only |
| `kit-at58.hda` | alert at startup, "A driver for the selected AppleTalk connection could not be found. The built-in LocalTalk port will be used instead." |
| `kit-sans-network.hda` | "Ethernet Built-In", under the EtherTalk icon |

## Findings

- **Observed in emulation.** Under System 6.0.8, MacTCP 2.0.6 only offers Ethernet when both AppleTalk 58 and EtherTalk Phase 2 are installed. The `.ENET0` driver alone is not enough, with any of the PRAMs tried.
- **Inferred.** MacTCP finds the Ethernet interface through the EtherTalk `adev`, loaded by AppleTalk 58's LAP Manager (`INIT` 18). The Plus's ROM AppleTalk, phase 1, only knows LocalTalk and does not load that `adev`.
- **Observed in emulation.** The Network control panel is not needed: without it, the whole bench passes. Its usual role, choosing EtherTalk as the link, is played here by the PRAM.
- **Observed in emulation.** MacTCP over EtherTalk works when AppleTalk is inactive in the Chooser, which agrees with Eric Behr's MacTCP guide for direct Ethernet. AppleTalk 58 must be installed, but not active. The system heap measured before the network opens is the same in both cases: making AppleTalk inactive frees nothing at that point.
- **Proposed.** A kit for System 6 therefore installs `DRVR` 62, AppleTalk 58, EtherTalk Phase 2, MacTCP and Mamba. Under System 7.5.3 with Open Transport, `DRVR` 62 is enough ([NT-03](nt-03-system-7-network.md)).

## Limits

- The hang when `.IPP` opens is observed under Snow, which does not emulate LocalTalk. On a real Macintosh, MacTCP would probably open LocalTalk, without seeing Ethernet any better; not tried.
- Without the Network control panel, how to choose EtherTalk on a real Macintosh remains to be established: keep Network, or write the PRAM from the installer.
- The log does not show whether `.MPP` is open: AppleTalk being inactive is established by the PRAM, not by the driver's state. The system heap is not measured after `.IPP` opens.
- Only AppleTalk 58 has been tried; phase 2 appears with AppleTalk 53, and versions 53 to 57 have not been tried ([NT-07](nt-07-appletalk-and-mactcp-versions.md)).
- Only MacTCP 2.0.6 has been tried; neither the unofficial versions 2.0.7 to 2.1 nor System 6.0.7 have.
- The reading of the DaynaPORT Script is an interpretation of its resources.

## Revisions

| Date | Revision |
| --- | --- |
| 30 October 2026 | Written. |
| 30 October 2026 | Run with AppleTalk inactive over EtherTalk. |
| 2 November 2026 | Reference to NT-07 for versions 53 to 57. |
