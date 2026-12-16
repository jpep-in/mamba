# Notes

[Français](../../fr/notes/README.md)

The notes record the studies, experiments and measurements on which the "how it works" pages and the roadmap rest. Each note carries a topic code, `XX-NN`, states the bench used and the certainty of its results, and ends with the log of its revisions. A note may be corrected or completed; each revision is dated in it.

## ST · Studies and overall decisions

Page: [Overview](../how-it-works/overview.md)

| Code | Note | Subject |
| --- | --- | --- |
| ST-01 | [Initial study of the options](st-01-initial-study.md) | Sources, precedents, hypotheses and validation matrix, before the first code |
| ST-02 | [Libsmb2 compilation probe](st-02-libsmb2-probe.md) | Size, dependencies and alignment of libsmb2; decision to adapt it rather than rewrite it |
| ST-03 | [SMB gateway through vendor-specific SCSI commands](st-03-scsi-smb-gateway.md) | BlueSCSI Toolbox and DaynaPORT, wifi_da; a device carrying the SMB client, risks and decisive experiment |

## BN · Test bench and overall checks

Page: [Test bench](../contributing/test-bench.md)

| Code | Note | Subject |
| --- | --- | --- |
| BN-01 | [Snow bench and MambaTest diagnostic](bn-01-snow-bench-and-diagnostic.md) | Choice of the emulator, first MambaTest report |
| BN-02 | [Other systems and the SE/30](bn-02-other-systems-and-se30.md) | 6.0.8, 6.0.7, 7.0.1 matrix on Plus and SE/30; defect revealed by the SE/30 |
| BN-03 | [Reorganising the code in English](bn-03-english-reorganisation.md) | New source layout and complete verification |
| BN-04 | [Comparison with AppleShare](bn-04-appleshare-comparison.md) | AppleShare and Mamba on the same files under Snow, tap interface, EtherTalk PRAM of the SE/30; hardware attempt interrupted |
| BN-05 | [Moving to Snow's main branch](bn-05-snow-main-branch.md) | v1.6.0's 5380 defect, port of snow-runner, relay and asynchronous echo fixed, full bench replayed |
| BN-06 | [LC 475 under Mac OS 8.1](bn-06-lc475-mac-os-8-1.md) | PDS Ethernet card under Open Transport, MambaTest and the real 8.1 Finder, 8.1 HFS difference on negative positions |

## FS · File Manager and RAM volume

Page: [Volume and File Manager](../how-it-works/file-manager.md)

| Code | Note | Subject |
| --- | --- | --- |
| FS-01 | [Observing `ToExtFS` under System 6](fs-01-toextfs-observation.md) | What the File Manager passes to an external file system, observed under Snow |
| FS-02 | [The external file system contract, from the sources](fs-02-external-file-system-contract.md) | Registers, results, drives, VCBs and FCBs according to the ROM sources |
| FS-03 | [Mount hang through `NoMacDskErr`](fs-03-mount-hang-nomacdskerr.md) | Failure of the first approach, abandoned for a drive of Mamba's own |
| FS-04 | [RAM volume served read-only (M1)](fs-04-ram-volume-read-only.md) | First Mamba volume mounted and read (M1) |
| FS-05 | [Tree and names](fs-05-tree-and-names.md) | WDCBs, pathnames, MacRoman names, volume signature, Finder Info |
| FS-06 | [Writing on the RAM volume](fs-06-writing-on-ram-volume.md) | Contract of the modifying operations, tests in the real Finder |
| FS-07 | [Uninstall and coexistence with AppleShare](fs-07-uninstall-and-appleshare.md) | Hook chaining, uninstall at the head or under another hook |
| FS-08 | [`HSetVol` and the default directory](fs-08-hsetvol-default-directory.md) | Default directory set through `SetupDef`, HFS rules, MambaTest checks |
| FS-09 | [`_Read` edge cases: count, position, newline mode](fs-09-read-edge-cases.md) | ROM checks an external file system must make, HFS reference under System 6.0.8, MambaTest checks |

## AS · Asynchronous calls

Page: [Asynchronous calls](../how-it-works/asynchronous-calls.md)

| Code | Note | Subject |
| --- | --- | --- |
| AS-01 | [Asynchronous read and deferred CmdDone](as-01-asynchronous-read.md) | Waiting for a reply without blocking the File Manager, in the manner of AppleShare |
| AS-02 | [Deterministic test of the FSQueue path](as-02-deterministic-async-test.md) | Both wake-up branches checked separately |

## DV · The .Mamba driver

Page: [`.Mamba` driver](../how-it-works/driver.md)

| Code | Note | Subject |
| --- | --- | --- |
| DV-01 | [Volume icon and information, `.Mamba` driver](dv-01-volume-icon-and-driver.md) | `.Mamba` driver, `Control` 21 and 22, `sysz` resource |
| DV-02 | [`smb` command in Clarice, version through `Status` 130](dv-02-smb-command-in-clarice.md) | CLX module, `kMambaCsVersion`, Mamba present and absent |
| DV-03 | [Clarice's `smb` commands against the bench's Samba server](dv-03-smb-commands-against-samba.md) | `discover`, `shares`, `mount`, `umount`, `trace`, `uninstall` under Snow |
| DV-04 | [Session information and last transfer; `sysz` margin](dv-04-session-info-and-last-transfer.md) | `Status` 131, `Control` 133 and 134, `smb info` throughputs, `sysz` raised to 392 KB |

## CH · Chooser

Page: [Chooser](../how-it-works/chooser.md)

| Code | Note | Subject |
| --- | --- | --- |
| CH-01 | [Chooser entry: contract and minimal experiment](ch-01-chooser-device-package.md) | `RDEV` file, `PACK` -4096, messages, building with Retro68 |
| CH-02 | [Connection from the Chooser](ch-02-chooser-connection.md) | Saved servers, dialog, `Control` 129, room kept for MacTCP |
| CH-03 | [A server's shares and server discovery](ch-03-shares-and-discovery.md) | srvsvc on `IPC$`, `TREE_CONNECT` in the same session, "Forget"; DNS, NBNS, mDNS study |
| CH-04 | [Server discovery](ch-04-server-discovery.md) | Unicast mDNS and NetBIOS questions over MacTCP UDP, two rounds, `.local` names, `Control` 132 |
| CH-05 | [First hardware test, broadcast discovery and simplified dialog](ch-05-broadcast-discovery-and-dialog.md) | Real Plus and SE/30, search by broadcast, dialog without a share field |
| CH-06 | [Extension and Chooser entry in a single file](ch-06-single-file.md) | Single `RDEV` file measured against two files: same memory, same behaviour |
| CH-07 | [Guest login](ch-07-guest-login.md) | "Guest" choice of the dialog, unsigned guest session (patch 0006), run against Samba |

## FN · Finder

Page: [Finder](../how-it-works/finder.md)

| Code | Note | Subject |
| --- | --- | --- |
| FN-01 | [The volume in the real Finder](fn-01-real-finder.md) | Desktop file, enumeration by the Finder, reading by TeachText |
| FN-02 | [Unmounting from the Finder: `Eject` before `UnmountVol`](fn-02-eject-before-unmountvol.md) | `Eject` before `UnmountVol` |
| FN-03 | [Folder opening performance](fn-03-folder-opening-performance.md) | AAPL `readdirattr`, icon positions |
| FN-04 | [Document types and an application launched from the share](fn-04-document-types-and-applications.md) | TeachText and MacPaint, Standard File, `HSetVol`, on Plus and SE/30 |
| FN-05 | [List view by name](fn-05-list-view-by-name.md) | `frView` values, positions kept, opening time |
| FN-06 | [Copies not locked](fn-06-copies-not-locked.md) | File lock bit removed, Finder copies unlocked |
| FN-07 | [Colour icon of the volume under System 7](fn-07-volume-colour-icon.md) | "Icon\r" file, `kHasCustomIcon`, Chooser "Other…" and icon; colour seen on the emulated LC |

## SM · SMB volume

Page: [SMB volume](../how-it-works/smb-volume.md)

| Code | Note | Subject |
| --- | --- | --- |
| SM-01 | [Where and when to run the SMB client](sm-01-smb-client-placement.md) | Decision: resident client, served in the hook |
| SM-02 | [Resident SMB client](sm-02-resident-client.md) | libsmb2 in the extension, private stack |
| SM-03 | [SMB volume](sm-03-smb-volume.md) | Volume mounted and read over SMB, opened in the Finder |
| SM-04 | [Chunked listing and read-ahead](sm-04-chunked-listing-and-read-ahead.md) | Listing memory, number of requests |
| SM-05 | [Node table eviction](sm-05-node-eviction.md) | Bounded table, stable identifiers |
| SM-06 | [Disconnection, release of the libsmb2 block and network loss](sm-06-disconnection-and-network-loss.md) | Releasing the block, behaviour after a cut |
| SM-07 | [Server discovery through NBNS](sm-07-nbns-discovery-proposal.md) | Proposal for milestone M7 |
| SM-08 | [Macintosh names of the server's files](sm-08-mac-names.md) | NFD, `:`, long names, characters absent from MacRoman, collisions |
| SM-09 | [macOS file sharing](sm-09-macos-file-sharing.md) | NT hash, signing, NTLMv2 timestamp (patch 0003), permissions, SFM characters |
| SM-10 | [Intermittent connection refusal on the Plus](sm-10-intermittent-connection-refusal.md) | Snow's NAT, local port reused by MacTCP, NTLMv2 checked on the host |
| SM-11 | [Read throughput](sm-11-read-throughput.md) | Gap with Fetch on hardware, READ capture, 32 KB read-ahead and READs sent together |
| SM-12 | [Folders refused by the server](sm-12-denied-folders.md) | Folders the account may not list, the Finder's access alert, macOS share ACL |
| SM-13 | [Unchecked replies, at the user's choice](sm-13-unchecked-replies.md) | Chooser check box, patch 0005, what the check protects |
| SM-14 | [Moving to libsmb2 7](sm-14-libsmb2-7.md) | Revisions `6923153` and `42ae6b4`, patches checked, three taken up upstream, random source, sizes, network benches |

## MF · Macintosh files

Page: [Macintosh files](../how-it-works/macintosh-files.md)

| Code | Note | Subject |
| --- | --- | --- |
| MF-01 | [Subfolders and Macintosh metadata](mf-01-subfolders-and-metadata.md) | WDCBs, Finder Info and resource forks read from Samba |
| MF-02 | [Extension table](mf-02-extension-table.md) | Type and creator from the extension, Basilisk II's rule |
| MF-03 | [Streams without AAPL and the AppleDouble fallback](mf-03-streams-without-aapl-and-appledouble.md) | Shares with named streams without AAPL and without named streams; `._name` files |

## NT · Transport

Page: [Transport](../how-it-works/transport.md)

| Code | Note | Subject |
| --- | --- | --- |
| NT-01 | [MacTCP under Snow: DaynaPORT, configuration and first exchanges](nt-01-mactcp-under-snow.md) | DaynaPORT, network configuration, asynchronous transport |
| NT-02 | [libsmb2 on MacTCP: first SMB session](nt-02-libsmb2-on-mactcp.md) | First SMB session from the emulated Macintosh |
| NT-03 | [Network under System 7.0.1 and 7.5.3 on the SE/30](nt-03-system-7-network.md) | Network bench under MacTCP and Open Transport, System 7 network images |
| NT-04 | [What MacTCP needs for Ethernet under System 6](nt-04-mactcp-ethernet-on-system-6.md) | DaynaPORT driver alone, AppleTalk 58 and EtherTalk Phase 2 |
| NT-05 | [AppleTalk, EtherTalk Phase 2 and Network versions shipped with System 7](nt-05-network-component-versions.md) | Network components of each System 7 and of Network Software Installer 1.4.5 |
| NT-06 | [Installing the network stack: Network Software Installer and Mamba's installer](nt-06-installing-the-network-stack.md) | Effects of NSI 1.4.5 and 1.5.1, `ROv#` lists, Mamba's full installer under 6.0.8 and 7.0.1 |
| NT-07 | [Version history of AppleTalk and MacTCP](nt-07-appletalk-and-mactcp-versions.md) | Phase 1 and Phase 2, AppleTalk versions by product, AppleTalk under System 6, MacTCP versions |
| NT-08 | [DaynaPORT SCSI/Link drivers 1.2.2f0 and 1.2.5f1](nt-08-daynaport-driver-versions.md) | 1.2.5f1's address error at startup on a 68000, additions for PowerBook and Power Macintosh, consequence for the installer |

## MM · Memory

Page: [Memory](../how-it-works/memory.md)

| Code | Note | Subject |
| --- | --- | --- |
| MM-01 | [Libsmb2 block](mm-01-libsmb2-block.md) | Allocator on a fixed block |
| MM-02 | [Memory on a 4 MB Plus](mm-02-memory-on-4mb-plus.md) | Cost of Mamba for applications |
| MM-03 | [Production profile](mm-03-production-profile.md) | Production profile: RAM volume removed, stack and block sized from measurements |
| MM-04 | [libsmb2 without the text of its error messages](mm-04-libsmb2-error-strings.md) | Cost per component, 50 KB less code and data, `sysz` from 392 to 344 KB, margin measured |
