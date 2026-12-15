# NT-07 · Version history of AppleTalk and MacTCP

[Français](../../fr/notes/nt-07-appletalk-and-mactcp-versions.md)

Sources: Apple documents cited below, the Read Me of Network Software Installer 1.5.1, the "DaynaPORT ReadMe File" and "DaynaPORT Script" of DaynaPORT Installer 7.5.3, BlueSCSI's documentation, an English System 6.0.8 from before any network installer (`build/snow/reseau/System-avant.bin`, [NT-04](nt-04-mactcp-ethernet-on-system-6.md)). Status: observed in the sources and in the files; nothing was installed or run for this note. Date: 2 November 2026.

## Purpose

Under System 6, Mamba's installer requires the "AppleTalk" file at version 58 or later ([NT-06](nt-06-installing-the-network-stack.md)). Only AppleTalk 58 was tried ([NT-04](nt-04-mactcp-ethernet-on-system-6.md)). This note records the version history of AppleTalk and MacTCP in Apple's documents, to find which older versions might do and what a System 6 holds before any network installer.

A literature search by the user was the starting point. Each fact kept in the tables is read again in the primary source cited; what could not be is set apart.

## Sources

| Key | Document | Date |
| --- | --- | --- |
| NW13 | Technote NW13, *AppleTalk: The Rest of the Story*, section "AppleTalk Version Information" ([copy](https://leopard-adc.pepas.com/technotes/nw/nw_13.html)) | 1 February 1994 |
| KB 10151 | Apple article 10151, *System 7.x.x: AppleTalk and ADSP Versions* ([copy](https://savagetaylor.com/til/KB010151.html)) | 1992, revised 17 October 1995 |
| KB 16524 | Apple article 16524, *AppleTalk 1.1 and TCP/IP 2.0.4 Connection for Macintosh* ([copy](https://savagetaylor.com/til/KB016524.html)) | 1994 |
| NSI 1.5.1 | Read Me of Network Software Installer 1.5.1 | — |
| MacTCP 1988 | Apple's *MacTCP* product sheet, M6045 ([copy](https://retro.kab00m.ru/Abandonware%20Archives/fsck.technology/documentation/Apple/Product%20Data%20%28Information%20Exchange%29%20-%201990/connectivity/mactcp-8808.pdf)) | August 1988 |
| mactcp.net | Glenn Anderson's patch page ([mactcp.net](https://www.mactcp.net/mactcp.html)) | revised in 2023 |
| Apple, downloads | Network_Software_Installer folder of Apple's download site, still online but not listed: text sheets of [NSI 1.4.4](https://download.info.apple.com/Apple_Support_Area/Apple_Software_Updates/English-North_American/Macintosh/Networking-Communications/Network_Software_Installer/NSI_1.4.4.txt), [ZM-1.4.5](https://download.info.apple.com/Apple_Support_Area/Apple_Software_Updates/English-North_American/Macintosh/Networking-Communications/Network_Software_Installer/NSI_ZM-1.4.5.txt), [ZM-1.5](https://download.info.apple.com/Apple_Support_Area/Apple_Software_Updates/English-North_American/Macintosh/Networking-Communications/Network_Software_Installer/NSI_ZM-1.5.txt) and [ZM-1.5.1](https://download.info.apple.com/Apple_Support_Area/Apple_Software_Updates/English-North_American/Macintosh/Networking-Communications/Network_Software_Installer/ZM-NSI_1.5.1.txt) | files of 22 February 2002 |
| 68kMLA | Thread [Looking for Apple Network Software Installers prior to 1.4.4](https://68kmla.org/bb/threads/looking-for-apple-network-software-installers-prior-to-1-4-4.24250/) on the 68k Macintosh Liberation Army forum | November and December 2011 |
| Inside AppleTalk | *Inside AppleTalk*, second edition, with the Phase 2 addendum and specification, transcribed into Markdown by the [Inside-AppleTalk](https://github.com/ObsoleteMadness/Inside-AppleTalk) project ([site](https://obsoletemadness.github.io/Inside-AppleTalk/)); EtherTalk in chapter 3 of the second edition. The repository gives no licence | 1990 |

## AppleTalk: Phase 1 and Phase 2

NW13 separates two generations of drivers:

- **Phase 1, versions 19 to 52.** No LAP Manager: NW13 states that calling `LAPAddATQ` under version 52 or earlier crashes the system. The RAM-based drivers 49 to 52 were installed by dragging a file.
- **Phase 2, versions 53 to 58.** The LAP Manager appears with version 53; it is what loads `adev` files such as EtherTalk Phase 2. These drivers are installed only by an Installer script, which copies files and System resources.

**AppleTalk versions and the products that use them, from NW13.** The `.MPP` and `.ATP` versions follow AppleTalk's from 51 on; before, `.ATP` may be older.

| AppleTalk | Phase | Products |
| --- | --- | --- |
| 19 | 1 | Macintosh Plus ROM |
| 48 | 1 | Macintosh SE and Classic ROM |
| 48.1 | 1 | AppleShare File Server 1.0 |
| 49 | 1 | Macintosh II, IIcx and SE/30 ROM |
| 50 | 1 | AppleShare File Server 1.1 |
| 51 | 1 | AppleShare Print Server 2.0 |
| 52 | 1 | AppleShare File Server 2.0; IIx, IIci, Portable and PowerBook 100 ROM |
| 53 | 2 | first Phase 2 products; AppleTalk Internet Router 2.0; EtherTalk NB and TokenTalk NB 2.0 cards |
| 54 | 2 | IIfx; LC, LC II and IIsi |
| 55 | 2 | Apple Ethernet LC card (for the LC) |
| 56 | 2 | System 7.0 and 7.0.1; Classic II; PowerBook 100, 140 and 170; Quadra 700, 900 and 950 |
| 57.0.1 | 2 | AppleTalk Remote Access; Token Ring 4/16 NB and Ethernet NB cards |
| 57.0.3 | 2 | Apple Ethernet LC card (for the LC II) |
| 57.0.4 | 2 | System 7.1; MacTCP 1.1.1; MacTCP Token Ring Extension 1.0; Duo 210 and 230, IIvi, IIvx, Color Classic, LC II, PowerBook 145 to 180c, Quadra 800, Centris 610 and 650 |
| 58 | 2 | Apple Internet Router 3.0; Mac SNMP |
| 58.0.2 | 2 | AppleShare File Server 4.0 |
| 58.0.3 | 2 | Quadra 840AV, Centris 660AV |
| 58.1 | 2 | PowerTalk |
| 58.1.1 | 2 | Ethernet NB Twisted Pair |

**Later versions, from KB 10151, KB 16524 and NSI 1.5.1.**

| AppleTalk | Shipped by | Changes noted by Apple |
| --- | --- | --- |
| 58.1.1 | Network Software Installer 1.4.1; System 7 Pro and 7.1.2 according to KB 10151 | bus error in LocalTalk's SNMP byte count; PowerBook Duo wake-up; the LAP Manager only intercepts SAPs `$AA` and `$00` |
| 58.1.3 | System 7.5 | — |
| 58.1.4 | Network Software Installer 1.4.5; AppleTalk Connection 1.1 (KB 16524) | TEST and XID packets corrupted by the LAP Manager under heavy traffic |
| 58.1.5 | Network Software Installer 1.5.1 | slow address mapping on EtherTalk and TokenTalk; corrupted length passed to multinode clients; hangs under virtual memory; two LocalTalk defects on Power Macintosh |
| 58.1.6 | PowerBook 190 and 5300 | built-in infrared (IRTalk) |

**Changes of the 57 versions, from KB 10151.**
- 57.0.1: several DDP addresses on one computer; NBP and ATP timers suited to slow links; LocalTalk reliability and performance improved on the Macintosh Plus.
- 57.0.3: smaller system heap footprint; ADSP and ASP support AppleTalk Remote Access; an ATP defect that could hang an AppleShare client or server.
- 57.0.4: an ATP defect that dropped GetRequests carrying a DDP checksum; better performance under virtual memory and for AppleShare over LocalTalk.
- 58: SNMP instrumentation.

ADSP is part of the stack from version 56 on (KB 10151).

## AppleTalk under System 6

- **System 6.0.5 and later.** NW13: AppleTalk 56 and later is compatible with System 6.0.5, unless the release notes say otherwise; so is version 57, which Network Software Installer 1.1 ships with EtherTalk Phase 2 2.3.
- **`adev`.** NW13: a version 3 `adev` is required with AppleTalk 57 or later.
- **Last installer for System 6.** The Read Me of NSI 1.5.1 restricts that installer to System 7 and names version 1.4.5 as the last one to support System 6. AppleTalk 58.1.4 is therefore the last version from Apple that installs under System 6.
- **System 6.0.8 before any network installer.** Its System holds no `DRVR` 9 `.MPP`, no `atlk`, no `ltlk` and no `INIT` 18, only `DRVR` 40 `.XPP`, observed in `System-avant.bin`. AppleTalk there is the ROM's: 19 on the Plus, 49 on the SE/30, both Phase 1.

## Network Software Installer versions

The dates are the creation dates of each installer's "Network Resources" file, recorded by a member of the 68kMLA forum; they are not release dates. The "Network Resources" file of DaynaPORT Installer 7.5.3 is dated 23 November 1992 on the image read for [NT-04](nt-04-mactcp-ethernet-on-system-6.md), which matches the 1.3 row up to the time zone.

| NSI | "Network Resources" date (68kMLA) | AppleTalk | Source of the AppleTalk version |
| --- | --- | --- | --- |
| 1.1 | — | 57 | NW13 |
| 1.2 | 17 March 1992 | not recorded | — |
| 1.3 | 22 November 1992 | 58.0.0 | DaynaPORT Installer 7.5.3 ([NT-05](nt-05-network-component-versions.md)) |
| 1.3.2 | 3 June 1993 | not recorded | — |
| 1.3.3 | 22 June 1993 | not recorded | — |
| 1.4 | 23 August 1993 | not recorded | — |
| 1.4.1 | 30 September 1993 | 58.1.1 | KB 10151 |
| 1.4.2 | 24 January 1994 | not recorded | — |
| 1.4.3 | 22 February 1994 | a new version, which KB 10151's history does not name | KB 10151 |
| 1.4.4 | 24 March 1994 | 58.1.3 | Apple's sheet: System 6.0.5 and later, or System 7; Installer 3.4.4 |
| ZM-1.4.5 | — | 58.1.4 | Apple's sheet; [NT-06](nt-06-installing-the-network-stack.md). The image Mamba uses is now the one in Apple's archive, ZM edition (`vers` 2 of the script "NSI ZM-1.4.5"). The floppy image used before, and for NT-06's trials, held the same files, both forks; only the volume layout and its modification date differed |
| ZM-1.5 | — | 58.1.5 | Apple's sheet: System 7 only; Installer 4.0.3 |
| ZM-1.5.1 | — | 58.1.5 | NSI 1.5.1; Apple's sheet, released 16 May 1995. The image Mamba uses is this ZM edition: it is identical, byte for byte, to the image in Apple's archive |

Other indications from the 68kMLA thread, not checked here:
- Apple only offered versions 1.4.4 and later for download.
- The NSI copies included in AppleShare installers are incomplete: driver resources were removed from them. They carry "ZM" names, such as "Network Software Installer ZM-1.4", "ZM" meaning a multi-country edition according to Apple's Read Me files.
- Several online copies of these installers lost their resource fork, which makes them unusable.

**Copies available, recorded on 2 November 2026.** Only Apple's text sheets and the ZM-1.4.5 and ZM-1.5.1 archives were downloaded. The Disk Copy 4.2 images they hold, extracted with `unar`, were compared with those Mamba uses, less their 84-byte header.
- **Apple** still serves, in the folder cited, NSI 1.4.4, ZM-1.4.5, ZM-1.5 and ZM-1.5.1, each as a self-extracting archive of a 1,440 KB Disk Copy image. According to the Wayback Machine's index, this folder never held a version older than 1.4.4.
- **The University of Nebraska archive** cited in the 68kMLA thread (`software.unl.edu`) no longer answers: its name does not resolve. Its July 2010 copy in the Wayback Machine lists folders 1.4, 1.4.2, 1.4.3, 1.4.5 and 1.5.1, plus PCI Network Installer 1.0. Folder 1.4 holds a "Network Software Installer.img" image and two Disk Copy scripts. According to the thread, versions 1.4 and 1.4.2 of that archive are incomplete ZM editions.

None of these copies carries AppleTalk 57: they all date from after NSI 1.3, which already installs 58.0. NSI 1.1 and 1.2, which would carry it, were not found.

## What DaynaPORT and BlueSCSI ask for

**DaynaPORT Installer 7.5.3.** Its "DaynaPORT ReadMe File" gives no minimum version of AppleTalk, nor of the System. Its "DaynaPORT Script" was read outside the emulator, on a copy of the image ([NT-04](nt-04-mactcp-ethernet-on-system-6.md)); the fields of the rules are interpreted, not documented:
- **Packages.** It offers "AppleTalk v58.0 for System 6" and "AppleTalk v58.0 for System 7". These are updates to its own version 58.0, not conditions.
- **Under System 6.** The script's `CHKA` function, named "CheckATalkVersion6", looks for the "AppleTalk" file in the System Folder. It offers the update if the file is missing or if its `vers` 1 resource is older than the package's. This is the same mark as the requirement of Mamba's installer.
- **Under System 7.** The `CHKD` function reads the version of the `DRVR` 9 `.MPP` in the System and compares it with 58.0.

The script therefore refuses no AppleTalk version: it replaces what is older with 58.0.

**BlueSCSI.** BlueSCSI's [WiFi DaynaPORT](https://bluescsi.com/docs/WiFi-DaynaPORT) page gives no minimum either. It asks for the DaynaPORT 7.5.3 drivers and MacTCP 2.1 under System 6. If Easy Install fails with an overwrite error, it advises a Custom Install of "DaynaPORT SCSI/Link" alone. That package does not hold AppleTalk 58 ([NT-04](nt-04-mactcp-ethernet-on-system-6.md)): on a fresh System 6, this path leaves the target without Phase 2 AppleTalk.

## MacTCP

| Version | Source | Fact recorded |
| --- | --- | --- |
| first version | MacTCP 1988 | site-licensed to developers; for the Macintosh 512K Enhanced, Plus, SE and II; Ethernet and LocalTalk; runs alongside AppleTalk; over LocalTalk, it needs a router with AppleTalk and TCP/IP such as Kinetics' FastPath |
| 1.1.1 | NW13 | listed among the products of AppleTalk 57.0.4 |
| 2.0.6 | [NT-01](nt-01-mactcp-under-snow.md), [NT-04](nt-04-mactcp-ethernet-on-system-6.md) | the version Mamba was tried with |
| 2.0.7, 2.0.8, 2.0.9, 2.1 | mactcp.net | Glenn Anderson's unofficial patches; 2.1 allows a classless subnet mask |

## Unconfirmed claims

The starting search also put forward the following. No primary source read for this note establishes them:
- the release years of AppleTalk 53 (1989), 56 (1991) and 58 (1993);
- AppleTalk 60.1 with Open Transport 1.1, 60.3 with Open Transport 1.3, 61 under Mac OS 9.2.2;
- the dates of MacTCP 1.0 to 2.0.6, and internal versions 2.0.3 and 2.0.5;
- after Eric Behr's MacTCP guide, an overload of the Macintosh Plus with AppleTalk 56 or later and MacTCP 1.1.

## Discrepancy with NT-05

KB 10151 gives AppleTalk 58.1.1 for System 7 Pro and System 7.1.2. [NT-05](nt-05-network-component-versions.md) read 58.1.0 on the French 7.1.1 Pro floppies, and 58.1.3 on the System 7.1.2 installed from the LC 630's French CD. The difference may come from the edition or the machine; it is not explained.

## Lessons

- **Observed in the files.** A fresh System 6.0.8 has no Phase 2 AppleTalk: neither an "AppleTalk" file nor a LAP Manager. "Without AppleTalk 58" there means "without Phase 2 AppleTalk".
- **Observed in the sources.** EtherTalk Phase 2 needs the LAP Manager, hence AppleTalk 53 at least. Apple declares AppleTalk 56 and 57 compatible with System 6.0.5 and later.
- **Observed in the sources.** Neither Dayna nor BlueSCSI sets a minimum AppleTalk version. The DaynaPORT installer updates any older AppleTalk to 58.0, and finds System 6's through the "AppleTalk" file, as Mamba's installer does.
- **Deduced.** The bound does not come from MacTCP, which also works with the ROM's Phase 1 AppleTalk, over LocalTalk. It comes from EtherTalk Phase 2, through which MacTCP reaches Ethernet ([NT-04](nt-04-mactcp-ethernet-on-system-6.md)): it takes a Phase 2 AppleTalk that accepts EtherTalk 2.5.6.
- **Observed in emulation, under System 7.** EtherTalk 2.5.6 and MacTCP work with System 7.0.1's AppleTalk 56 ([NT-06](nt-06-installing-the-network-stack.md)).
- **Proposed.** Under System 6, AppleTalk 56 or 57 might be enough for MacTCP and EtherTalk 2.5.6. The requirement of Mamba's installer could then be lowered, on two conditions: that a trial shows it, and that these versions also install an "AppleTalk" file whose `vers` 1 resource carries their version, since that is what the requirement reads.

## Limits

- No installer of AppleTalk 53 to 57 for System 6 is at hand; nothing was tried with these versions. Network Software Installer 1.1 or 1.2 would be one, but no copy of either was found (section "Network Software Installer versions").
- Whether Network Software Installer 1.1 to 1.4.1 put an "AppleTalk" file in the System Folder is not known. Network Software Installer 1.3, the one in DaynaPORT Installer 7.5.3, puts one at 58.0 ([NT-04](nt-04-mactcp-ethernet-on-system-6.md)).
- The version 3 of an `adev` was not read in EtherTalk Phase 2 2.5.6.
- The copies of Apple's documents are mirrors; their text was not compared with an original.

## Revisions

| Date | Revision |
| --- | --- |
| 2 November 2026 | Written. |
| 2 November 2026 | What DaynaPORT Installer 7.5.3 and BlueSCSI ask for. |
| 2 November 2026 | Network Software Installer versions, from the 68kMLA forum. |
| 2 November 2026 | Apple's sheets for NSI 1.4.4 to ZM-1.5.1; available copies. |
| 2 November 2026 | The 1.4.5 and 1.5.1 images Mamba uses compared with Apple's archives. |
| 3 November 2026 | Direct links to Apple's text sheets: the folder is not listed. |
| 15 December 2026 | Source added: transcription of *Inside AppleTalk* by the Inside-AppleTalk project. |
