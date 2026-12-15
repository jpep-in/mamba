# NT-08 · DaynaPORT SCSI/Link drivers 1.2.2f0 and 1.2.5f1

[Français](../../fr/notes/nt-08-daynaport-driver-versions.md)

Bench: macOS host, Retro68's `m68k-apple-macos-objdump` (GNU Binutils 2.39), revision `bf42907`. Status: observed in the files, by reading the disassembled code; neither driver was run for this note.

## Purpose

A December 2026 thread on the 68kMLA forum reports an address error at startup on a Macintosh Classic (68000, 4 MB, System 6.0.8) with a BlueSCSI, as soon as the DaynaPORT driver is installed. The [ecliptik/daynaport-68000-fix](https://github.com/ecliptik/daynaport-68000-fix) repository traces this crash to the SCSI/Link driver 1.2.5f1 and fixes it with a binary patch. Mamba's installer ships version 1.2.2f0. This note compares the two versions, establishes whether Mamba's is affected, and draws the consequences for the installer.

## Sources

| Driver | Origin | Resource | Size | SHA-1 of the resource body |
| --- | --- | --- | --- | --- |
| 1.2.2f0 | DaynaPORT Installer 7.5.3 (`daynaport-installer-753.hqx`), file "Network Resources SCSI/Link"; same body in `installer-kit/` and in the System of the bench's network image | `DRVR` 62 `.ENET0` | 11,882 bytes | `1c269a189d3f0d51bedab58e15aff2f708f1c952` |
| 1.2.5f1 | DaynaPORT Installer 7.7.2, 800 KB floppy image | `DRVR` `.ENET0` | 12,512 bytes | `6e906f07f43ac9dff22f4dec77cb1455e883f6a6` |

For SCSI/Link, installer 7.5.3 only contains version 1.2.2f0; its other `.ENET0` drivers (1.3.2f0, 4.3.2f0) belong to other Dayna products. Installer 7.7.2 contains 1.2.5f1, along with drivers 1.3.3f0 and 4.3.2f0 for other products. None of the bench's system images contains 1.2.5f1.

## Method

The body of each `DRVR` is extracted by reading the resource map: that of the MacBinary file's resource fork for 1.2.2f0, and the one found in the raw image for 1.2.5f1, on a copy of the image. The version is read from the four bytes that follow the driver's name, in the format of a `vers` resource. The extraction of 1.2.5f1 is checked against the two sites that ecliptik/daynaport-68000-fix patches: at offsets `$060E` and `$19F8`, the original bytes it expects are present.

Each body is then disassembled:

```sh
m68k-apple-macos-objdump -D -b binary -m m68k:68000 enet0.bin
```

The two versions are compared by their strings, their trap calls, and the code around the differences.

## Results

| | 1.2.2f0 | 1.2.5f1 |
| --- | --- | --- |
| Copyright string | Apple Computer, Inc. 1991-1993 | Dayna Communications, Inc. 1991-1996; an internal string still reads "v1.2.5b2" |
| Stack check | reads the system global `CurStackBase` ($0908) itself | reads the value at the address that `CurStackBase` holds |
| PowerBook | nothing | if Gestalt `powr` reports a Power Manager, installs a sleep procedure (`SleepQInstall`) and removes it on close (`SleepQRemove`) |
| Power Macintosh | nothing | if Gestalt `sysa` reports a PowerPC, sets an internal parameter from Gestalt `cput`: one value for the 601, another for the 603 and 604 |
| Debugging code | none | two `DebugStr` calls, in a routine that the sleep procedure appears to call |

**Stack check.** Before working, the driver's control and timer routines check the free stack space, through `_StackSpace` and through `CurStackBase`. 1.2.2f0 reads the `CurStackBase` global, at an even address: the read cannot fault, even when the global does not yet hold a useful value. 1.2.5f1 reads the value that `CurStackBase` points to. At startup, before the first application is launched, `CurStackBase` is `$FFFFFFFF`: reading a long word at that odd address is an address error on the 68000, which a 68020 or 68030 tolerates. The driver is opened at startup only when the Network control panel selects EtherTalk; this last condition comes from ecliptik/daynaport-68000-fix and was not checked here.

**What 1.2.5f1 adds.** The visible additions concern PowerBooks, through sleep, and Power Macintosh computers, through a setting specific to the PowerPC processor. What this parameter controls is not established. None of these additions concerns a Plus, SE, Classic or SE/30.

## Findings

- **Observed in the files.** The 1.2.2f0 that Mamba ships does not have 1.2.5f1's defect. The network bench also starts a Plus with 1.2.2f0 and EtherTalk selected, in emulation ([BN-04](bn-04-appleshare-comparison.md)).
- **Observed in the files.** 1.2.5f1 crashes a 68000 Macintosh at startup when EtherTalk is selected. DaynaPORT Installer 7.7.2, which installs it, should therefore be avoided on a Plus, SE or Classic; installer 7.5.3 installs 1.2.2f0 and removes any other `.ENET0` ([NT-04](nt-04-mactcp-ethernet-on-system-6.md)).
- **Observed in the kit.** Mamba's installer only replaces a component with a newer version ([NT-06](nt-06-installing-the-network-stack.md)). It therefore leaves an already installed 1.2.5f1 in place. On a 68000, the crash can occur after Mamba is installed: it is enough for the user to select EtherTalk, which Mamba's installer has just installed.
- **Proposed.** This case is narrow: a Macintosh that has started up with 1.2.5f1 and EtherTalk is not a 68000. The installer fix is postponed until PowerPC is addressed, when the choice of driver by processor will arise: 1.2.2f0 on the 68000, probably 1.2.5f1 on PowerPC. The MakeInstaller kit format cannot currently replace a newer version, and the processor test through `checkGestalt` applies to the machine running the Installer, not to the one that will start up from the target disk.

## Limits

- **Nothing was run.** 1.2.5f1's address error was not reproduced under Snow; it is established by reading the code, and observed by ecliptik/daynaport-68000-fix under Snow and on a real Plus.
- **Partial comparison.** Only the differences visible through strings, traps and the surrounding code were read; finer fixes may have been missed.
- **Not tried:** 1.2.5f1 on the SE/30; 1.2.2f0 on a Power Macintosh, which Snow does not emulate.
- The installer's version 7.7.2 is the one given by its image's name; its content was not compared with other copies.

## Revisions

| Date | Revision |
| --- | --- |
| 15 December 2026 | Written. |
