# NT-05 · AppleTalk, EtherTalk Phase 2 and Network versions shipped with System 7

[Français](../../fr/notes/nt-05-network-component-versions.md)

Sources: French "Systèmes 1.0->7.6.1" CD, "International 7.1" and "International 7.1.1" CDs, System 7.1.1 Pro and System Update 3.0 floppies, LC 630 CD (System 7.1.2), an installed System 7.6.1 disk, the bench images `system7.0.1-mamba.img` and `system7.5.3-mamba.img` ([NT-03](nt-03-system-7-network.md)), Network Software Installer 1.4.5, DaynaPORT Installer 7.5.3. Status: observed in the files; nothing was installed or run in emulation or on hardware for this note.

## Purpose

The installation kit for the BlueSCSI as a Wi-Fi DaynaPORT installs AppleTalk, EtherTalk Phase 2 and the Network control panel ([NT-04](nt-04-mactcp-ethernet-on-system-6.md)). It must never replace a component newer than its own. This note records the versions of these three components shipped with each System 7, and those of Network Software Installer 1.4.5, the last version of that installer that runs under System 6.

## Method

Everything is read outside the emulator, on copies or read-only APFS clones of the images. HFS images are read with Retro68's hfsutils. HFS+ images are mounted read-only by `hdiutil`. The Disk Copy 4.2 images contained in the CDs are extracted by removing their 84-byte header.

- **EtherTalk Phase 2** (`adev`/`et20`) and **Network** (`cdev`/`atdv`, "Réseau" in French): `vers` resource 1 of the file.
- **AppleTalk**: version of the `.MPP` driver (`DRVR` 9). Its four bytes, in the format of the `vers` resource, follow the driver name at offset `$18`. On AppleTalk 58.1.4 they are `3A 14 80 00`, like the `vers` resource of the "AppleTalk" file. Each reading is confirmed by the version string the driver carries just after.
- **Compressed resources.** In Systems 7.0 to 7.5.5, the `.MPP` driver is compressed (header `A89F6572`).
  - Systems 7.0 to 7.1 use `dcmp` 2, decoded by a script written for this note, with the default word table taken from the `dcmp` 2 resource of System 7.1.
  - Systems 7.5 to 7.5.5 use `dcmp` 3. This decompressor is run as it is, without any system, on a 68040 emulated by `qemu-system-m68k`, from the `dcmp` 3 resource of System 7.5.
  - Decoding is validated by the `.MPP` name in its place in the driver header and by the version string that follows.

The reading scripts stayed outside the repository. No line of Apple's code is reproduced in it.

## Versions found

| System | AppleTalk | EtherTalk Phase 2 | Network ("Réseau") | Source |
| --- | --- | --- | --- | --- |
| 7.0 (800 KB and 1.44 MB) | 56.0.0 | 2.2.1 | 2.3.0 | installer |
| 7.0.1 | 56.0.0 | 2.2.1 | 2.3.1 | installer, and bench image |
| 7.1 | 57.0.4 | 2.3.1 | 2.3.3 | installer, and international CD |
| 7.1.1 Pro | 58.1.0 | 2.5.2 | 3.0.1 | "Installation 2" and "Installation 3" floppies |
| 7.1.2 (LC 630) | 58.1.3 | absent | absent | installed System on the CD |
| 7.5 | 58.1.3 | in a tome, not read | in a tome, not read | installer |
| 7.5.3 (Update 2.0) | 58.1.5 | 2.5.7 | absent; Open Transport's AppleTalk 1.1 control panel | installer for AppleTalk, bench image for the rest |
| 7.5.5 (Update 3.0) | 58.1.6 | not read | not read | update |
| 7.6 and 7.6.1 | 58.1.7 | absent | absent; Open Transport's AppleTalk 1.1 control panel | installer for AppleTalk, installed System 7.6.1 for the rest |

Other sources:

| Source | AppleTalk | EtherTalk Phase 2 | Network |
| --- | --- | --- | --- |
| Network Software Installer 1.4.5 | 58.1.4 | 2.5.6 | 3.0.2 |
| DaynaPORT Installer 7.5.3 (Network Software Installer 1.3) | 58.0.0 | 2.5 | 3.0 |
| Apple Remote Access Client 2.1, shipped with 7.6.1 | 58.1.5 | 2.5.7 | 3.0.3 |
| System Enabler 201 (PowerBook Duo 210 and 230) | 57.0.5 | — | — |

The versions in the DaynaPORT row were read by the user in ResEdit; those in the other rows were read by the scripts.

## Findings

- **Observed in the files.** Network Software Installer 1.4.5's AppleTalk 58.1.4 and EtherTalk Phase 2 2.5.6 are newer than those of System 7.0 to 7.5. AppleTalk is older from 7.5.3 on.
- **Observed in the files.** Updates change the versions: 7.1.1 Pro moves to AppleTalk 58.1.0, 7.5.3 to 58.1.5 and 7.5.5 to 58.1.6. System Enabler 201 contains its own `.MPP`.
- **Observed in the files.** On Systems 7.5.3 and 7.6.1 installed with Open Transport, the AppleTalk 1.1 control panel replaces Network.
- **Proposed.** The rules of the kit's installation script compare the `vers` resource of the component already installed with the kit's, rather than the System version. The kit does not replace AppleTalk from 7.5.3 on, and does not install Network when Open Transport is installed.

## Limits

- Systems 7.5, 7.5.1, 7.5.5 and 7.6 ship EtherTalk Phase 2 and Network in Installer 4 tomes, archives of type `idcp` and creator `kakc`. A tome's index can be read: it holds one 128-byte entry per file, with its name, type, creator and fork sizes. The data is compressed by another algorithm than `dcmp` 3 and was not decoded. The EtherTalk Phase 2 entry of 7.5 gives a resource fork of 15,250 bytes.
- System 7.5 Update 1.0 (7.5.1) only ships in tomes; its components are not recorded.
- System 7.1 Update 3.0 mentions neither AppleTalk, EtherTalk nor Network in its "Read Me" or its files; its archives were not opened.
- "Absent" means absent from the installed System that was read, not from every package of its installer.
- The history of the bench image `system7.5.3-mamba.img` is not known: another installer may have run on it after System 7.5.3's.
- Only the French editions and the international 7.1 were read.
- For 7.1.1 Pro and 7.1.2, Apple article 10151 gives AppleTalk 58.1.1, not the versions read here ([NT-07](nt-07-appletalk-and-mactcp-versions.md)).

## Revisions

| Date | Revision |
| --- | --- |
| 30 October 2026 | Written. |
| 2 November 2026 | Discrepancy with Apple article 10151 noted; reference to NT-07. |
