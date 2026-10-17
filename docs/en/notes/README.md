# Dated notes

[Français](../../fr/notes/README.md)

The notes record studies, experiments and measurements, in the order in which they were carried out. Each states its date, the bench used and the certainty of its results. A note is not modified once written: a later result that completes or contradicts it is recorded in a new note.

## 16 October 2026

| Note | Subject |
| --- | --- |
| [Initial study of the options](2026-10-16-initial-study.md) | Sources, precedents, hypotheses and validation matrix, before the first code |
| [libsmb2 compilation probe](2026-10-16-libsmb2-probe.md) | Size, dependencies and alignment of libsmb2; decision to adapt it rather than rewrite it |
| [Snow bench and MambaTest diagnostic](2026-10-16-snow-bench-and-diagnostic.md) | Choice of the emulator, first MambaTest report |
| [Observing `ToExtFS`](2026-10-16-toextfs-observation.md) | What the File Manager passes to an external file system, observed under Snow |
| [The external file system contract](2026-10-16-external-file-system-contract.md) | Registers, results, drives, VCBs and FCBs according to the ROM sources |
| [Mount hang through `NoMacDskErr`](2026-10-16-mount-hang-nomacdskerr.md) | Failure of the first approach, abandoned in favour of a drive of Mamba's own |
| [RAM volume served read-only](2026-10-16-ram-volume-read-only.md) | First Mamba volume mounted and read (M1) |
| [The volume in the real Finder](2026-10-16-real-finder.md) | Desktop file, enumeration by the Finder, reading by TeachText |
| [Volume icon and information](2026-10-16-volume-icon-and-driver.md) | `.Mamba` driver, `Control` 21 and 22, `sysz` resource |
| [Asynchronous read and deferred CmdDone](2026-10-16-asynchronous-read.md) | Waiting for a reply without blocking the File Manager, in the manner of AppleShare |
| [Uninstall and coexistence with AppleShare](2026-10-16-uninstall-and-appleshare.md) | Hook chaining, uninstall at the head or under another hook |
| [Tree and names](2026-10-16-tree-and-names.md) | WDCBs, pathnames, MacRoman names, volume signature, Finder Info |
| [Other systems and the SE/30](2026-10-16-other-systems-and-se30.md) | 6.0.8, 6.0.7, 7.0.1 matrix on Plus and SE/30; defect revealed by the SE/30 |
| [Writing on the RAM volume](2026-10-16-writing-on-ram-volume.md) | Contract of the modifying operations, tests in the real Finder |

## 17 October 2026

| Note | Subject |
| --- | --- |
| [Deterministic test of the FSQueue path](2026-10-17-deterministic-async-test.md) | Both wake-up branches checked separately |
| [Unmounting from the Finder](2026-10-17-eject-before-unmountvol.md) | `Eject` before `UnmountVol` |
| [MacTCP under Snow](2026-10-17-mactcp-under-snow.md) | DaynaPORT, network configuration, asynchronous transport |
| [libsmb2 on MacTCP](2026-10-17-libsmb2-on-mactcp.md) | First SMB session from the emulated Macintosh |
| [Where and when to run the SMB client](2026-10-17-smb-client-placement.md) | Decision: resident client, pumped in the hook; experiments E1 to E9 |
| [E1: libsmb2 block](2026-10-17-e1-libsmb2-block.md) | Allocator on a fixed block |
| [E2: resident SMB client](2026-10-17-e2-resident-client.md) | libsmb2 in the extension, private stack |
| [E3: SMB volume](2026-10-17-e3-smb-volume.md) | Volume mounted and read over SMB, opened in the Finder |
| [E3 bis: chunked listing and read-ahead](2026-10-17-e3b-chunked-listing-and-read-ahead.md) | Listing memory, number of requests |
| [E4: subfolders and metadata](2026-10-17-e4-subfolders-and-metadata.md) | WDCBs, Finder Info and resource forks read from Samba |
| [E4 bis: extension table](2026-10-17-e4b-extension-table.md) | Type and creator from the extension, Basilisk II's rule |
| [E5: opening a folder](2026-10-17-e5-folder-opening-performance.md) | AAPL `readdirattr`, icon positions |
| [E6: node eviction](2026-10-17-e6-node-eviction.md) | Bounded table, stable identifiers |
| [E7: disconnection and network loss](2026-10-17-e7-disconnection-and-network-loss.md) | Releasing the block, behaviour after a cut |
| [E8: memory on a 4 MB Plus](2026-10-17-e8-memory-on-4mb-plus.md) | Cost of Mamba for applications |
| [E9: production profile](2026-10-17-e9-production-profile.md) | Extension reduced to a 360 KB `sysz` |
| [Server discovery through NBNS](2026-10-17-nbns-discovery-proposal.md) | Proposal for milestone M7 |

## 18 October 2026

| Note | Subject |
| --- | --- |
| [Reorganising the code in English](2026-10-18-english-reorganisation.md) | New source layout and complete verification |
