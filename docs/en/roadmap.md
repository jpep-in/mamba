# Roadmap

[Français](../fr/roadmap.md)

This page tracks Mamba's progress by milestone, as of 18 October 2026. Each milestone is broken down into criteria; a criterion is ticked once the result that satisfies it is established, and the box links to the document that establishes it. Reasoning and measurements are in those documents, not on this page (in French until they are translated).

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
| M5 | Read-only SMB volume | in progress: volume mounted, read by the Finder and TeachText; other servers and names open |
| M6 | Writing and metadata | not started on SMB; write contract exercised on the RAM volume |
| M7 | Chooser and discovery | not started |
| M8 | Performance, compatibility and installation | not started; first memory measurements done |

## M0 — Infrastructure and feasibility

- [x] Read the brief and adapt the Shufflepuck rules in [AGENTS.md](../../AGENTS.md).
- [x] Audit Shufflepuck's build, resources and scripts, without changes.
- [x] Check the repository and local tools; record their versions.
- [x] Write the plan with sources and unknowns ([initial study](../ROADMAP.md)).
- [x] C/Retro68/CMake skeleton, ignored build products, project README ([README](../../README.md), 18 October 2026).
- [x] Toolbox diagnostic application built and run under System 6, report on the modem port, no hook (16 October 2026, [M0 findings](../ROADMAP.md#m0--infrastructure-et-faisabilité)).
- [ ] Minimal window: deliberately set aside, the serial report is enough for the bench. Reopen if a user interface is needed before M7.
- [x] Build application, resources and disk; run on Plus and SE/30 (16 October 2026, [other systems and SE/30](../notes/interface-externe-system6.md#autres-systèmes-et-se30)).
- [ ] Document the bench: ROM and system owned locally, emulated model, RAM, emulator version, transfer to hardware. Pieces are scattered in [REPRISE](../REPRISE.md) and [snow-runner](../../tools/snow-runner/README.md); contributor page to write, transfer to hardware not established.
- [x] Sourced System 6 external file system note: ABI, mounting, chaining ([note](../notes/interface-externe-system6.md), 16 October 2026).

**Acceptance:** reproducible build with commands and outputs kept, diagnostic started under System 6.0.8, deployment method described, mounting hypothesis precise enough to code M1.

## M1 — RAM volume, no network

- [x] Smallest reversible installation: INIT in the system heap, `.Mamba` driver, uninstall by `Control` 128 (16 October 2026, [uninstall](../notes/interface-externe-system6.md#uninstall-et-coexistence-avec-appleshare)).
- [x] "Mamba" volume mounted with a witness file and consistent metadata ([M1](../notes/interface-externe-system6.md#m1--volume-en-mémoire-servi-en-lecture-seule)).
- [x] Enumerate, open, read, EOF, close; write refused on a read-only access path.
- [x] Witness opened by TeachText 1.2 from the real Finder ([real Finder](../notes/interface-externe-system6.md#finder-réel)).
- [x] Unmount, unmount refused with a file open, Finder `Eject` ([unmount](../notes/interface-externe-system6.md#démontage-depuis-le-finder--eject-avant-unmountvol)).
- [x] Coexistence with AppleShare's hook: foreign request passed on, uninstall under a chained hook ([uninstall](../notes/interface-externe-system6.md#uninstall-et-coexistence-avec-appleshare)).
- [ ] Repeated mount of the RAM volume.
- [ ] Low memory at boot and at mount.
- [ ] AFP volume mounted by AppleShare at the same time (Netatalk).
- [ ] Validated on hardware (Plus, SE/30).

**Acceptance:** volume visible and readable under System 6.0.8, calls traced, life cycle understood, local volumes intact. First feasibility gate, passed in emulation.

## M2 — File Manager contract and stability

- [x] Witness tree: folders, WDCBs, full and partial pathnames, case-insensitive MacRoman names, 8 MB file (16 October 2026, [tree](../notes/interface-externe-system6.md#arborescence-et-noms)).
- [x] Volume and file references, working directories, catalog, positions and errors: 53 checks in the six matrix cells (18 October 2026).
- [x] Write contract on the RAM volume: create, write, EOF, rename, move, delete, locks, disk full; copy and save by the Finder and TeachText ([writing](../notes/interface-externe-system6.md#écriture-sur-le-volume-en-mémoire)).
- [x] Asynchronous `Read`: deferred CmdDone, completion routine called once, parameter block taken off the FSQueue while waiting, put back at the head or the tail on wake-up ([async](../notes/interface-externe-system6.md#appel-asynchrone-et-cmddone-différé)).
- [ ] Other asynchronous calls and cancellation.
- [ ] Chosen third-party applications (beyond TeachText), documents opened from a subfolder.
- [ ] Catalog search.
- [ ] Resident memory, stack and read cost after repeated mounts.
- [ ] Errors and delays injected at the File Manager level (network loss on the SMB volume is done, see M5).
- [ ] Validated on hardware.

**Acceptance:** document read by a third-party application, expected errors, no growing leak, no local damage; progress of a slow request shown before coupling SMB.

## M3 — MacTCP transport

- [x] Mamba's own MacTCP interfaces, `.IPP` driver opened, create, open, send, receive, close, release cycle (17 October 2026, [MacTCP under Snow](../notes/mactcp-snow.md)).
- [x] IPv4, address and port given by the bench, against a controlled echo server; bytes compared.
- [x] Partial read, connection cut, silent host, timeout, abort, refusal, release after error ([asynchronous transport](../notes/mactcp-snow.md#transport-asynchrone-et-banc-automatique)).
- [ ] Responsiveness during an operation, outside the test application, and idle cost.
- [x] Run on Plus and SE/30 through DaynaPORT (emulation).
- [ ] MacIP path on the Plus (LocalTalk): not tested.
- [ ] Validated on hardware.

**Acceptance:** reproducible TCP exchange, identical bytes, timeouts and cleanup checked, transport independent of the File Manager.

## M4 — Minimal libsmb2 port

- [x] libsmb2 as a pinned submodule, changes in `patches/libsmb2/` (17 October 2026, [libsmb2 on MacTCP](../notes/libsmb2-mactcp.md)).
- [x] Socket adapter on asynchronous MacTCP and the libsmb2 block ([adapter](../notes/libsmb2-mactcp.md#adaptateur-sockets-srcnetsocket_shimc)).
- [x] Known share: SMB 2.1 negotiation, NTLMSSP, folder listing, 64 KB file read and checked by cksum, on Plus and SE/30 ([session](../notes/libsmb2-mactcp.md#session-constatée)).
- [ ] Unaligned UTF-16 reads and refusal of an odd offset sent by a server.
- [ ] Full review: time, encodings, 64-bit arithmetic, buffer limits.
- [ ] Signing, 3.x dialects and encryption depending on the server.
- [ ] Size, peak memory, stack, CPU and latency measured on real 68000 and 68030.
- [ ] Share enumeration, manual entry kept.
- [ ] Validated on hardware.

**Acceptance:** the test application reads one file exactly from a contemporary server with an identified policy; measurements documented before going further if memory or CPU are prohibitive.

## M5 — Read-only SMB volume

- [x] File Manager contract linked to the resident SMB client, on a private stack, with a bounded node table and block (17 October 2026, [E3](../notes/m5-conception.md#expériences)).
- [x] Folders, references, EOF and remote errors; writing refused.
- [x] Finder Info and resource forks read from `AFP_AfpInfo` and `AFP_Resource` (Samba `vfs_fruit`), resource read by the Resource Manager (E4).
- [x] Node eviction, stable IDs, open file kept (E6).
- [x] Network loss (cut and silence), disconnection and block release on unmount (E7).
- [x] Memory measured on a 4 MB Plus; production profile with a 360 KB `sysz` (E8, E9).
- [x] Document on the share opened by TeachText from the real Finder, on the Plus (18 October 2026, [REPRISE](../REPRISE.md#organisation-des-sources)).
- [ ] Several document types opened from the Finder, on Plus and SE/30.
- [ ] Servers other than Samba: macOS share, Samba without AAPL, NAS; AppleDouble fallback.
- [ ] Names: `:`, more than 31 bytes, decomposed Unicode (NFD), collisions.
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

- [ ] Conventions of a System 6 compatible Chooser module, without moving the client into it.
- [ ] Server, share and account entry; mount and unmount with understandable errors, no secret in the logs.
- [ ] DNS resolution, DNS-SD `_smb._tcp`, share discovery; MacTCP multicast capabilities.
- [ ] Unicast NBNS sweep of the subnet (proposed, [analysis](../ROADMAP.md#m7--chooser-et-découverte); to check on Windows, macOS and Samba).
- [ ] Validated on hardware.

**Acceptance:** mount from the Chooser with no development tool; discovery stays optional while manual entry is reliable.

## M8 — Performance, compatibility and installation

- [ ] Profile on an 8 MHz Plus and an SE/30 over the Ethernet and MacIP paths actually available.
- [ ] Budgets set from measurements: resident, peak, stack, blocks, catalog, operation time, idle cost.
- [ ] Optimisations only once the dominant costs are known.
- [ ] Separate System 7 profile, differences documented without raising the System 6 minimum.
- [ ] Install, uninstall, recovery after failure; restart with AppleShare.
- [ ] Validated on hardware, long runs.

**Acceptance:** long runs on hardware, measurements published with their configuration, reproducible install and uninstall.

## System criterion

Revised on 17 October 2026. The base is **System 6.0.8**.

- 6.0.7 is no longer a separate acceptance condition: on the "6.0.8" image, `SysEnvirons` reports `$0607`, and the tests give the same results on both.
- 6.0.7 and 7.0.1 stay regular regression checks.
- Validation on hardware stays separate from emulation.
