# Roadmap

[Français](../fr/roadmap.md)

This page tracks Mamba's progress by milestone, as of 18 October 2026. Each milestone is broken down into criteria; a criterion is ticked once the result that satisfies it is established, and the box links to the document that establishes it. Reasoning and measurements are in those documents, not on this page.

## Conventions

A ticked box means the criterion is met **in emulation**, under Snow, on a Macintosh Plus and an SE/30 with 4 MB of memory. The date and the reference of the evidence accompany the box.

An empty box denotes an open criterion; the line states what remains to be done.

Validation **on hardware** has a separate box in every milestone. None is ticked so far: no test has been run on a real Macintosh.

The reference system is **System 6.0.8**. Versions 6.0.7 and 7.0.1 serve as regression checks (`scripts/snow-matrix.sh`) and are not separate criteria (see [system criterion](#system-criterion)).

## Milestones

| | Milestone | State |
| --- | --- | --- |
| M0 | Infrastructure and feasibility | almost done: bench to document, minimal window set aside |
| M1 | RAM volume, no network | **done in emulation** (16 October 2026); repeated mount, low memory and a simultaneous AFP volume remain |
| M2 | File Manager contract and stability | in progress: tree, WDCBs and async done; third-party applications and cancellation open |
| M3 | MacTCP transport | **done in emulation** (17 October 2026); MacIP and hardware open |
| M4 | Minimal libsmb2 port | in progress: full session done; signing, 3.x and measurements open |
| M5 | Read-only SMB volume | in progress: volume mounted, documents of several types and an application opened from the Finder on Plus and SE/30, three Samba configurations and a macOS share; `HSetVol` served ([FS-08](notes/fs-08-hsetvol-default-directory.md)); NAS and hardware open |
| M6 | Writing and metadata | not started on SMB; write contract exercised on the RAM volume |
| M7 | Chooser and discovery | **done in emulation**: connection through the Chooser, shares, server discovery and `.local` names on Plus and SE/30; real sweep and hardware open |
| M8 | Performance, compatibility and installation | not started; first memory measurements done |
| M9 | Network activity indicator | not started; behaviour observed under AppleShare |

## Next steps

In order of priority, as of 19 October 2026:

1. **Hardware**: the distribution floppy installs, and a real SE/30 mounted a volume from the Chooser; on a real Plus, MacTCP lacks room at its first opening ([CH-05](notes/ch-05-broadcast-discovery-and-dialog.md)). After the fix, the search by broadcast is fast on the real SE/30, and a 38 MB copy succeeded. Fetch receives about four times faster than Mamba on the same SE/30. Remaining: find where Mamba loses that time, measure the Plus's system heap, then validate M1, M3 and M5.
2. **Chooser**: duration of the sweep on a real subnet; connection through the Chooser under 7.0.1, 7.5.3 and 6.0.7 ([CH-04](notes/ch-04-server-discovery.md)). The network bench already passes on the SE/30 under 7.0.1 with MacTCP and under 7.5.3 with Open Transport ([NT-03](notes/nt-03-system-7-network.md)).
3. **Coexistence with AppleShare**: mount an AFP volume (Netatalk server) while the Mamba volume is served. In emulation, an AppleShare volume and the Mamba volume are mounted together and read by the same calls ([BN-04](notes/bn-04-appleshare-comparison.md)); on hardware, the Internet router does not carry AppleTalk. Lightening the SMB2 listing entries, heavier than AFP's, remains.
4. **NAS**: try one if one is available, to close M5.

## Pending decisions

- Publish the `etat-initial` working branch and merge it into `main`.
- Set the resident memory budget targeted on the Mac Plus, and the place of Windows among the targeted servers.
- Choose the DaynaPORT SCSI/Link driver by processor, when PowerPC is addressed: 1.2.2f0 on the 68000, where 1.2.5f1 causes an address error at startup; probably 1.2.5f1 on PowerPC, for its setting specific to that processor. Mamba's installer currently leaves an already installed 1.2.5f1 in place. 1.2.2f0 must first be tried on a real Power Macintosh, 1.2.5f1 on the SE/30, and MakeInstaller must be able to replace a newer version ([NT-08](notes/nt-08-daynaport-driver-versions.md)).

## M0 — Infrastructure and feasibility

- [x] Read the brief and adapt the Shufflepuck rules in [AGENTS.md](../../AGENTS.md).
- [x] Audit Shufflepuck's build, resources and scripts, without changes.
- [x] Check the repository and local tools; record their versions.
- [x] Write the plan with sources and unknowns ([initial study](notes/st-01-initial-study.md)).
- [x] C/Retro68/CMake skeleton, ignored build products, project README ([README](../../README.md), 18 October 2026).
- [x] Toolbox diagnostic application built and run under System 6, report on the modem port, no hook (16 October 2026, [M0 findings](notes/bn-01-snow-bench-and-diagnostic.md)).
- [ ] Minimal window: deliberately set aside, the serial report is enough for the bench. Reopen if a user interface is needed before M7.
- [x] Build application, resources and disk; run on Plus and SE/30 (16 October 2026, [other systems and SE/30](notes/bn-02-other-systems-and-se30.md)).
- [ ] Document the bench: ROM and system owned locally, emulated model, RAM, emulator version, transfer to hardware. ROMs, systems, emulated models, memory and emulator version are described in the [test bench](contributing/test-bench.md) (18 October 2026); the transfer to hardware is not established.
- [x] Sourced System 6 external file system note: ABI, mounting, chaining ([note](notes/fs-01-toextfs-observation.md), 16 October 2026).

**Acceptance:** reproducible build with commands and outputs kept, diagnostic started under System 6.0.8, deployment method described, mounting hypothesis precise enough to code M1.

## M1 — RAM volume, no network

- [x] Smallest reversible installation: INIT in the system heap, `.Mamba` driver, uninstall by `Control` 128 (16 October 2026, [uninstall](notes/fs-07-uninstall-and-appleshare.md)).
- [x] "Mamba" volume mounted with a witness file and consistent metadata ([M1](notes/fs-04-ram-volume-read-only.md)).
- [x] Enumerate, open, read, EOF, close; write refused on a read-only access path.
- [x] Witness opened by TeachText 1.2 from the real Finder ([real Finder](notes/fn-01-real-finder.md)).
- [x] Unmount, unmount refused with a file open, Finder `Eject` ([unmount](notes/fn-02-eject-before-unmountvol.md)).
- [x] Coexistence with AppleShare's hook: foreign request passed on, uninstall under a chained hook ([uninstall](notes/fs-07-uninstall-and-appleshare.md)).
- [ ] Repeated mount of the RAM volume.
- [ ] Low memory at boot and at mount.
- [ ] AFP volume mounted by AppleShare at the same time (Netatalk).
- [ ] Validated on hardware (Plus, SE/30).

**Acceptance:** volume visible and readable under System 6.0.8, calls traced, life cycle understood, local volumes intact. First feasibility gate, passed in emulation.

## M2 — File Manager contract and stability

- [x] Witness tree: folders, WDCBs, full and partial pathnames, case-insensitive MacRoman names, 8 MB file (16 October 2026, [tree](notes/fs-05-tree-and-names.md)).
- [x] Volume and file references, working directories, catalog, positions and errors: 53 checks in the six matrix cells (18 October 2026).
- [x] Write contract on the RAM volume: create, write, EOF, rename, move, delete, locks, disk full; copy and save by the Finder and TeachText ([writing](notes/fs-06-writing-on-ram-volume.md)).
- [x] Asynchronous `Read`: deferred CmdDone, completion routine called once, parameter block taken off the FSQueue while waiting, put back at the head or the tail on wake-up ([async](notes/as-01-asynchronous-read.md)).
- [ ] Other asynchronous calls and cancellation.
- [ ] Chosen third-party applications (beyond TeachText), documents opened from a subfolder.
- [ ] Catalog search.
- [ ] Resident memory, stack and read cost after repeated mounts.
- [ ] Errors and delays injected at the File Manager level (network loss on the SMB volume is done, see M5).
- [ ] Validated on hardware.

**Acceptance:** document read by a third-party application, expected errors, no growing leak, no local damage; progress of a slow request shown before coupling SMB.

## M3 — MacTCP transport

- [x] Mamba's own MacTCP interfaces, `.IPP` driver opened, create, open, send, receive, close, release cycle (17 October 2026, [MacTCP under Snow](notes/nt-01-mactcp-under-snow.md)).
- [x] IPv4, address and port given by the bench, against a controlled echo server; bytes compared.
- [x] Partial read, connection cut, silent host, timeout, abort, refusal, release after error ([asynchronous transport](notes/nt-01-mactcp-under-snow.md#asynchronous-transport-and-automatic-bench)).
- [ ] Responsiveness during an operation, outside the test application, and idle cost.
- [x] Run on Plus and SE/30 through DaynaPORT (emulation).
- [ ] MacIP path on the Plus (LocalTalk): not tested.
- [ ] Validated on hardware.

**Acceptance:** reproducible TCP exchange, identical bytes, timeouts and cleanup checked, transport independent of the File Manager.

## M4 — Minimal libsmb2 port

- [x] libsmb2 as a pinned submodule, changes in `patches/libsmb2/` (17 October 2026, [libsmb2 on MacTCP](notes/nt-02-libsmb2-on-mactcp.md)).
- [x] Socket adapter on asynchronous MacTCP and the libsmb2 block ([adapter](notes/nt-02-libsmb2-on-mactcp.md#socket-adapter-srcnetsocket_shimc)).
- [x] Known share: SMB 2.1 negotiation, NTLMSSP, folder listing, 64 KB file read and checked by cksum, on Plus and SE/30 ([session](notes/nt-02-libsmb2-on-mactcp.md#session-observed)).
- [ ] Unaligned UTF-16 reads and refusal of an odd offset sent by a server.
- [ ] Full review: time, encodings, 64-bit arithmetic, buffer limits.
- [ ] Signing, 3.x dialects and encryption depending on the server.
- [ ] Size, peak memory, stack, CPU and latency measured on real 68000 and 68030.
- [ ] Share enumeration, manual entry kept.
- [ ] Validated on hardware.

**Acceptance:** the test application reads one file exactly from a contemporary server with an identified policy; measurements documented before going further if memory or CPU are prohibitive.

## M5 — Read-only SMB volume

- [x] File Manager contract linked to the resident SMB client, on a private stack, with a bounded node table and block (17 October 2026, [SM-03](notes/sm-01-smb-client-placement.md)).
- [x] Folders, references, EOF and remote errors; writing refused.
- [x] Finder Info and resource forks read from `AFP_AfpInfo` and `AFP_Resource` (Samba `vfs_fruit`), resource read by the Resource Manager (MF-01).
- [x] Node eviction, stable IDs, open file kept (SM-05).
- [x] Network loss (cut and silence), disconnection and block release on unmount (SM-06).
- [x] Memory measured on a 4 MB Plus; lighter production profile (MM-02, MM-03).
- [x] Document on the share opened by TeachText from the real Finder, on the Plus (18 October 2026, [reorganisation](notes/bn-03-english-reorganisation.md)).
- [x] Several document types opened from the Finder, and TeachText launched from the share, on Plus and SE/30 (18 October 2026, [FN-04](notes/fn-04-document-types-and-applications.md)).
- [x] Samba without AAPL (named streams only) and without named streams, with the AppleDouble fallback (18 October 2026, [MF-03](notes/mf-03-streams-without-aapl-and-appledouble.md)).
- [x] macOS file sharing: Standard account ticked for Windows sharing, signing required, server NTLMv2 timestamp (18 October 2026, [SM-09](notes/sm-09-macos-file-sharing.md)).
- [x] Intermittent connection refusal on the Plus explained: Snow's NAT and a local port reused by MacTCP; local port chosen by Mamba (19 October 2026, [SM-10](notes/sm-10-intermittent-connection-refusal.md)).
- [ ] NAS.
- [x] Names: `:`, more than 31 bytes, decomposed Unicode (NFD), characters absent from MacRoman, collisions; no file hidden (18 October 2026, [SM-08](notes/sm-08-mac-names.md)).
- [ ] Validated on hardware.

**Acceptance:** document on the SMB share opened under System 6.0.8 by an application other than Mamba, on Plus and SE/30; metadata limits and tested servers documented, without generalising to every NAS.

## M6 — Writing and metadata

- [ ] Supported representations chosen and documented (AppleDouble, named streams), with a server matrix.
- [ ] Create, modify, rename, delete on SMB; save through a temporary file and replacement.
- [ ] Flush, close and result after network loss: no success reported before confirmation.
- [ ] Cuts between data fork, resource fork and metadata; real guarantees documented.
- [ ] Exact round trip of both forks, type/creator, Finder Info, dates; MacRoman/Unicode names and collisions.
- [ ] Validated on hardware.

**Acceptance:** a complete Macintosh document modified then reopened, forks and metadata compared; failures without silent corruption.

## M7 — Chooser and discovery

- [x] Conventions of a System 6 compatible Chooser module, without moving the client into it: minimal `RDEV` entry under 6.0.8 and 7.0.1, in emulation (19 October 2026, [CH-01](notes/ch-01-chooser-device-package.md)).
- [x] Server, share and account entry; mount and unmount with understandable errors, no secret in the logs (19 October 2026, in emulation on Plus and SE/30, [CH-02](notes/ch-02-chooser-connection.md)).
- [x] Discovery of a server's shares, connected in the same session (19 October 2026, in emulation on Plus and SE/30, [CH-03](notes/ch-03-shares-and-discovery.md)).
- [x] Server discovery without multicast: unicast mDNS `_smb._tcp` and NetBIOS questions, two rounds; Mac found by mDNS, Samba by NetBIOS (19 October 2026, in emulation on Plus and SE/30, [CH-04](notes/ch-04-server-discovery.md)).
- [x] `.local` names resolved by the discovery answers (19 October 2026, [CH-04](notes/ch-04-server-discovery.md)). Classic DNS names are dropped in favour of discovery.
- [ ] Validated on hardware.

**Acceptance:** mount from the Chooser with no development tool; discovery stays optional while manual entry is reliable.

## M8 — Performance, compatibility and installation

- [ ] Profile on an 8 MHz Plus and an SE/30 over the Ethernet and MacIP paths actually available.
- [ ] Budgets set from measurements: resident, peak, stack, blocks, catalog, operation time, idle cost.
- [ ] Optimisations only once the dominant costs are known.
- [ ] Asynchronous calls of the SMB volume: return at once and finish through the deferred completion ([Asynchronous calls](how-it-works/asynchronous-calls.md)), libsmb2 progressing from MacTCP's completion routines. Today the hook serves the request to its end: the application gets no processor during a read, against 11 % with AppleShare on the emulated SE/30 ([BN-04](notes/bn-04-appleshare-comparison.md)). Does not prevent use; reopens decision [SM-01](notes/sm-01-smb-client-placement.md). First measure the share of waiting in the `tcp_stream.c` loop.
- [ ] Separate System 7 profile, differences documented without raising the System 6 minimum.
- [x] Full installer: Mamba, MacTCP, EtherTalk, Ethernet shell, DaynaPORT driver and Wi-Fi DA, with Apple's Network Software Installers on the same disk; tried in emulation on a Plus with 6.0.8 and an SE/30 with 7.0.1, network bench included (2 November 2026, [NT-06](notes/nt-06-installing-the-network-stack.md)).
- [ ] Install, uninstall, recovery after failure; restart with AppleShare.
- [ ] Validated on hardware, long runs.

**Acceptance:** long runs on hardware, measurements published with their configuration, reproducible install and uninstall.

## M9 — Network activity indicator

During an AppleShare transfer, two opposite arrows blink to the left of the Apple menu, for as long as the request takes. Mamba shows nothing of the kind. This milestone first establishes how the AppleShare workstation produces this indicator, then gives Mamba an equivalent.

- [ ] Disassembly of the System 6.0.8 AppleShare file: resource and routine that draw the indicator; execution context (Time Manager, VBL, `jGNEFilter` or other); trigger threshold and rate; direct screen memory writes or QuickDraw calls; protection of the cursor and the menu bar. The findings are recorded in a note that describes the behaviour without taking any Apple code or resource.
- [ ] Frame-by-frame capture under Snow of the AppleShare indicator, on Plus and SE/30: position, size, display time depending on the request.
- [ ] Mamba's own drawing, shown during a long SMB request, leaving no trace after a menu bar redraw and no conflict with the cursor, under 6.0.8 and 7.0.1.
- [ ] Coexistence with an AppleShare volume mounted at the same time.
- [ ] Validated on hardware.

**Acceptance:** the indicator appears during long requests and only then, without degrading the screen, responsiveness or available memory; the study note comes before the code.

## System criterion

Revised on 17 October 2026. The base is **System 6.0.8**.

- 6.0.7 is no longer a separate acceptance condition: on the "6.0.8" image, `SysEnvirons` reports `$0607`, and the tests give the same results on both.
- 6.0.7 and 7.0.1 stay regular regression checks.
- Validation on hardware stays separate from emulation.
