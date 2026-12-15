# NT-06 · Installing the network stack: Network Software Installer and Mamba's installer

[Français](../../fr/notes/nt-06-installing-the-network-stack.md)

Bench: Snow v1.5.0 through `snow-runner`, Mamba revision `c1023ed`. Machines:
- Macintosh Plus with 4 MB, System 6.0.8 in English;
- SE/30 with 8 MB, System 7.0.1 in English.

Tools from [retro68_makeinstaller](https://github.com/jpep-in/retro68_makeinstaller), branch `develop`, with the changes of its note 25. Status: run in emulation; nothing was tried on hardware. Date: 2 November 2026.

## Purpose

Mamba's full installer must put on a Plus or an SE/30 what it takes to reach an SMB server through the BlueSCSI Wi-Fi:
- Mamba;
- MacTCP;
- EtherTalk Phase 2 and AppleTalk 58, which MacTCP needs under System 6 ([NT-04](nt-04-mactcp-ethernet-on-system-6.md));
- the Ethernet shell;
- the DaynaPORT driver;
- the Wi-Fi desk accessory.

It never replaces a newer component. This note measures what Apple's network installers do, explains why Mamba's installer leaves AppleTalk to them, then reports the trials of that installer.

## Apple's network installers

Two versions of Network Software Installer (NSI), in international English:

| Version | Installer | Systems | AppleTalk | EtherTalk Phase 2 | Network |
| --- | --- | --- | --- | --- | --- |
| 1.4.5 | 3.4.3, script in format 3.4.3 | 6.0.4 to 7.x | 58.1.4 | 2.5.6 | 3.0.2 |
| 1.5.1 | 4.0.3, script in format 4 | 7.0 and later | 58.1.5 | 2.5.7 | 3.0.2 |

**Method.** Both 1.4 MB floppies are copied into the HFS partition of a partitioned image ([floppy-to-hda.py](../../../installer/floppy-to-hda.py)), attached at SCSI 2. The Plus's internal drive does not read these floppies. NSI is opened from the Finder, in Easy Install, on a copy of the target attached at SCSI 1. The target is read back after the Macintosh is shut down, with hfsutils, and its System is compared, resource by resource, with the one before.

| Trial | Offered by Easy Install | Changes in the System and the folders |
| --- | --- | --- |
| NSI 1.4.5, Plus, fresh 6.0.8 target | AppleTalk 58.1.4 | AppleTalk, Network and Responder files; `INIT` 18, `atlk` 1 and 3, `ltlk` 0 to 5, `iopc` 127 and 128 added; `DRVR` 40 `.XPP` removed; `ROv#` 1660 changed, `ROv#` 1917 added. No EtherTalk |
| NSI 1.4.5, SE/30, the bench's 7.0.1 network image | AppleTalk 58.1.4, EtherTalk Software Update | `.MPP`, `.ATP`, `.XPP`, `.DSP`, `lmgr`, `AINI`, `atlk`, `ltlk`, `iopc` and `STR#` -16408 replaced; `drvr` 9 added; `AINI` 20 removed; `.XPP` removed from `ROv#` 376, 630 and 890; `ROv#` 1660 rebuilt; `ROv#` 1917 added; EtherTalk 2.5.6 and Network 3.0.2 |
| NSI 1.5.1, SE/30, the bench's 7.0.1 network image | AppleTalk 58.1.5, EtherTalk Software Update | the same, plus `ltlk` 6 and 7, and the `DRVR` 127 `.ENET` shell replaced (1,640 → 2,346 bytes, 127.2); EtherTalk 2.5.7 and Network 3.0.2 |

**What the `ROv#` changes touch.** An `ROv#` resource is the list of System resources that replace those of the ROM; its ID is the ROM version: 117 for the Plus, 376 for the SE/30. Under System 6, NSI only changes lists 1660 and 1917, which neither the Plus nor the SE/30 uses. Under System 7, it removes `.XPP` from list 376, the SE/30's. These changes are made by Apple's code, the script's `FROV`, `FFMP` and `SGBL` actions, called by action atoms (`inaa`) in format 0. No Installer atom removes an entry from a list.

**NSI 1.4.5's 3.4.3 script under Installer 4.0.3.** Installer 4.0.3 starts up in place of the Finder, with that script in the System Folder under 7.0.1. It shows NSI's welcome screen, then quits without a message, about 38 s after startup. The script has no `invs` resource. Its rules call `CHKA` and `CHKD` functions that the script does not hold. NSI 1.5.1 calls the same format 0 actions from a format 4 script that Installer 4.0.3 runs.

**Mamba on NSI's AppleTalk.** The network bench, diagnostic profile, passes on the bench's 7.0.1 image updated by each NSI:

```bash
MAMBA_MACHINE=SE30 MAMBA_NETWORK_IMAGE=build/snow/reseau/se30-701-nsi145.hda MAMBA_NETWORK_PRAM=build/snow/reseau/pram-se30-701.bin scripts/network-bench.sh
MAMBA_MACHINE=SE30 MAMBA_NETWORK_IMAGE=build/snow/reseau/se30-701-nsi151.hda MAMBA_NETWORK_PRAM=build/snow/reseau/pram-se30-701.bin scripts/network-bench.sh
```

| Image | Exit code | Observed |
| --- | --- | --- |
| 7.0.1 and NSI 1.4.5 | 0 | 201 checks, 0 failures |
| 7.0.1 and NSI 1.5.1 | 0 | 201 checks, 0 failures |

The log shows `OpenDriver .ENET err=-21`, already present on the image before NSI, then `.ENET0` and `.IPP` open.

## What Mamba's installer installs

Updating AppleTalk takes Apple's `ROv#` changes. Mamba's installer therefore leaves AppleTalk and Network to the two NSIs, shipped as they are on its disk, in the folders "NSI 1.4.5 for System 6" and "NSI 1.5.1 for System 7" (section "Network Software Installer from Mamba's disk"). It installs each item only where it is missing or older:

| Package | Contents | Condition |
| --- | --- | --- |
| Mamba | the "Mamba" file, in Extensions (the System Folder under System 6) | — |
| MacTCP | MacTCP 2.0.6 | not with "Open Transport Library" in Extensions |
| EtherTalk Phase 2 | EtherTalk 2.5.6 | same |
| Ethernet Shell | `DRVR` 127 `.ENET` 127.2 | same |
| DaynaPORT driver | `DRVR` 62 `.ENET0` 1.2.2, replacing any `.ENET0` | — |
| Wi-Fi desk accessory | Wi-Fi DA 1.4: in the System under System 6, in Apple Menu Items under System 7 | — |

Under System 6, without the AppleTalk 58 file in the System Folder, the installer shows "System 6 needs AppleTalk 58 first: open the Installer in the folder “NSI 1.4.5 for System 6” on this disk, install, then run this Installer again." and dims Install. Under System 7, nothing is required: each System 7 holds a Phase 2 AppleTalk ([NT-07](nt-07-appletalk-and-mactcp-versions.md)). The bundles' information text and the splash screen recommend NSI 1.5.1 from 7.0 to 7.5.2. Easy Install installs the "Mamba for BlueSCSI Wi-Fi" bundle. The kit is [installer/kit.yaml](../../../installer/kit.yaml), built by CMake ([build](../contributing/build.md#full-installer)).

## Trials of Mamba's installer

The "Mamba Installer" disk is attached at SCSI 2 and the installer opened from the Finder, then:
- "Continue" on the splash screen;
- "Switch Disk" until the target: twice under 6.0.8, the first one stopping on the installer's disk;
- "Install", then "Quit";
- Shut Down.

| Target | Easy Install | Target after |
| --- | --- | --- |
| Plus, fresh 6.0.8: no AppleTalk file, only the ROM's Phase 1 AppleTalk 19 ([NT-07](nt-07-appletalk-and-mactcp-versions.md)) | the AppleTalk 58 message, Install dimmed | unchanged |
| Plus, the bench's 6.0.8 network image (DaynaPORT Installer 7.5.3 already run: AppleTalk 58.0, EtherTalk 2.5) | the bundle; "MacTCP is up to date", "DaynaPORT driver is up to date" | Mamba added; EtherTalk 2.5 → 2.5.6; `.ENET` shell replaced; Wi-Fi as `DRVR` 21 with its owned resources |
| SE/30, the bench's 7.0.1 network image | same | Mamba and Wi-Fi added; EtherTalk 2.2.1 → 2.5.6; shell replaced; the System's AppleTalk 56 unchanged |

Then the network bench, with no extension added by the bench (`MAMBA_INIT=","`), so that MambaTest uses the installed Mamba:

```bash
MAMBA_INIT="," MAMBA_NETWORK_IMAGE=build/snow/reseau/kit-608-installed.hda scripts/network-bench.sh
MAMBA_INIT="," MAMBA_MACHINE=SE30 MAMBA_NETWORK_IMAGE=build/snow/reseau/kit-701-installed.hda MAMBA_NETWORK_PRAM=build/snow/reseau/pram-se30-701.bin scripts/network-bench.sh
```

| Image | Exit code | Observed |
| --- | --- | --- |
| 6.0.8 installed by Mamba's installer | 0 | 113 checks, 0 failures; `.Mamba` driver loaded, libsmb2 session opened |
| 7.0.1 installed by Mamba's installer | 0 | 113 checks, 0 failures; EtherTalk 2.5.6 works with 7.0.1's AppleTalk 56 |

The 113 checks are those of the production profile, without the RAM volume.

## Network Software Installer from Mamba's disk

**Layout.** The scripts of both NSIs name their sources with their floppy's name, "Network Software Installer:AppleTalk Files:…". Away from the floppy, the Installer looks for them in a folder of that name beside it (note 02 of retro68_makeinstaller). The kit's `folders` key therefore copies each floppy as follows:

```
NSI 1.4.5 for System 6:Installer, Network Software Script, Read Me…
NSI 1.4.5 for System 6:Network Software Installer:AppleTalk Files, NSI International Files
NSI 1.5.1 for System 7:Installer, NSI 1.5.1 Script, Read Me…
NSI 1.5.1 for System 7:Network Software Installer:AppleTalk Files
```

NSI 1.5.1's script bears the floppy's name: it is renamed "NSI 1.5.1 Script", which becomes its window's title. The Finder's Desktop files are left out. Read back with hfsutils, the 215 files of 1.4.5 and the 19 of 1.5.1 have the same forks, type, creator and creation date as on the floppies; only the `isOnDesk` flag, which hfsutils clears, differs. The disk grows to 4 MB.

Since 4 November 2026, MakeInstaller makes this copy itself, from the kit (note 27 of retro68_makeinstaller), instead of a script with hfsutils. Compared file by file with the disk of these trials, the new disk holds the same 243 files at the same paths, with the same forks, type, creator and dates, and the same layout at the first level of each folder; only Mamba and its script, rebuilt from a later revision, differ. The files and folders deeper in each floppy now also keep their positions and windows, which hfsutils lost. The trials below were not run again on this disk.

**Trials.** The "Mamba Installer" disk is attached at SCSI 2 and each Installer launched from its folder, in Easy Install, on the target at SCSI 1:

| Machine, target | Installer | Screens | Target after |
| --- | --- | --- | --- |
| Plus, fresh 6.0.8 | "NSI 1.4.5 for System 6:Installer" | NSI 1.4.5's welcome; "AppleTalk version 58.1.4" on Cible; "Installation on “Cible” was successful." | AppleTalk 58.1.4 file, Network, Responder; `INIT` 18 in the System |
| SE/30, 7.0.1 | "NSI 1.5.1 for System 7:Installer" | ZM-1.5.1's welcome; "AppleTalk version 58.1.5" on Cible; "Installation was successful." | `.MPP` 58.1.5 in the System |
| Plus, the target of the first row | Mamba's "Installer" | on the startup disk without AppleTalk, the new message; on Cible, the whole bundle; "Installation was successful." | Mamba, MacTCP, EtherTalk Phase 2, shell, DaynaPORT driver, Wi-Fi |

**Network bench on the sequence.** The target of the last row, copied to `build/snow/reseau/kit-608-chain.hda`, is prepared for the bench:
- the "MacTCP Prep" file of `system608-reseau.hda` is copied to it, for the address `10.0.0.2`;
- the boot blocks of that same image are copied to it: the target used from the start was never a startup disk;
- the "Installer Temp" folder, which held a copy of the System dated 16 October, older than these trials, is removed to make room for MambaTest.

```bash
MAMBA_INIT="," MAMBA_NETWORK_IMAGE=build/snow/reseau/kit-608-chain.hda scripts/network-bench.sh
```

Exit code 0: 113 checks, 0 failures.

## Lessons

- **Run in emulation.** Both NSIs update AppleTalk by changing the `ROv#` lists with their own code, under System 7 down to the SE/30's list. An installer that only copies does not reproduce their effect.
- **Run in emulation.** Installer 4.0.3 does not run NSI 1.4.5's script.
- **Run in emulation.** Mamba works under 7.0.1 with the System's AppleTalk, with NSI 1.4.5's and with NSI 1.5.1's.
- **Run in emulation.** Mamba's installer installs a working stack on a Plus with 6.0.8 that already has AppleTalk 58, and on an SE/30 with 7.0.1.
- **Run in emulation.** Both NSIs run from their folder on Mamba's disk. On a fresh Plus with 6.0.8, NSI 1.4.5 then Mamba's installer give a stack that passes the network bench.

## Limits

- **Nothing was tried on hardware.**
- **Not tried:**
  - setting MacTCP in its control panel after the sequence on the Plus: the bench was given another image's "MacTCP Prep" file;
  - Mamba's installer after NSI 1.5.1 on the SE/30;
  - NSI 1.5.1 under System 7.1 to 7.5.2;
  - Mamba's installer on a System with Open Transport: the detection of "Open Transport Library" was only checked on the host;
  - System 6.0.7;
  - a System 6 target with AppleTalk 56 or 57, which the requirement refuses although these versions might do ([NT-07](nt-07-appletalk-and-mactcp-versions.md)).
- **Machines of the IIci family.** NSI 1.4.5 changes their `ROv#` 1660 list under System 6. Mamba's installer does not install AppleTalk and does not touch it.
- **DaynaPORT driver 1.2.5f1.** Newer than the kit's 1.2.2f0, an already installed 1.2.5f1 stays in place; on a 68000, it causes an address error at startup when EtherTalk is selected ([NT-08](nt-08-daynaport-driver-versions.md)).

## Revisions

| Date | Revision |
| --- | --- |
| 2 November 2026 | Written. |
| 2 November 2026 | Fresh 6.0.8 target made precise: the ROM's Phase 1 AppleTalk; reference to NT-07. |
| 2 November 2026 | NSI in two folders of Mamba's disk; trials from these folders; whole sequence on the Plus and network bench. |
| 4 November 2026 | Floppies copied by MakeInstaller from the kit, built by CMake; comparison with the disk of the trials. |
| 15 December 2026 | Limit: DaynaPORT driver 1.2.5f1 left in place; reference to NT-08. |
