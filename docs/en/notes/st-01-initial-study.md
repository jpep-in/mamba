# ST-01 · Initial study of the options

[Français](../../fr/notes/st-01-initial-study.md)

Documentary study and inventory of the workstation, before the first code. Requirement reference: [initial brief](https://github.com/jpep-in/mamba/blob/4673f40/Mamba_Codex_Brief.md). Status: found in the sources, proposed.

## Goal and state on 16 October 2026

Enable the Mac Plus and the SE/30 under **System 6** (base 6.0.8, 6.0.7 tried regularly, 7.0.1 as a check) to mount an SMB2/3 share as a Finder volume, with a client running on the Macintosh. A MacIP transport gateway remains possible on LocalTalk; AFP ↔ SMB translation is not part of this architecture.

This work produces the rules and the plan. The repository already had an initial commit (`535226f`, `Initial commit`) and a `LICENSE` file containing the GPLv3; the brief was untracked. No Mamba application, resident extension, proof of mounting or SMB integration was built or run during this study.

Statuses used: **observed** denotes a reading or an executed command; **proposed** denotes a direction to test; **to check** denotes an unknown. A milestone stays open as long as its acceptance criterion has not been run successfully.

**Order of work: M0 → M1 → M2 → M3 → M4 → M5 → M6 → M7 → M8.** SMB documentary research may inform M0; porting the protocol waits for the proof of the System 6 volume. Memory and responsiveness measurements start at M0 and continue at every milestone.

## What Shufflepuck lets us reuse

Targeted audit of the `../../shufflepuck-cybercafe` repository, observed at `7bbe988` with its working content present. The files were read; its build commands and installation scripts were not run.

| Item examined | Finding | Adaptation for Mamba |
| --- | --- | --- |
| `AGENTS.MD` | C/Toolbox, System 6/68000 priority, targeted changes, cost of frequent paths | Discipline kept; rules about game fidelity, projection, rendering and Ghidra set aside |
| `CMakePresets.json`, `CMakeUserPresets.json` | Ninja, shared preset and local Retro68 configuration | Reuse the separation; keep workstation paths in an untracked local preset |
| `CMakeLists.txt` | CMake 3.16 minimum, C, `-O2` in Release, separate code and packaging targets | Start with a diagnostic application; define Mamba's names and resources |
| Rez packaging | `Retro68APPL.r`, resources assembled separately, `.bin`, `.APPL`, `.dsk`, AppleDouble outputs | Preserve both forks; check the formats produced rather than inferring their validity from their extension |
| Finder/version resources | `BNDL`, `FREF`, icon and `vers`; build number computed by CMake | Reuse the method if useful, with Mamba's own IDs and minimal resources |
| `scripts/launch-minivmac.sh` | Runs `LaunchAPPL`, accepts several products, explicit configuration, temporary work area | Write a small independent Mamba launcher if this route works on the chosen target |
| `.LaunchAPPL.cfg` | Mac II, ROM `MacII.ROM`, `System_608.dsk`, System 6 autoquit | Working reference; add a **Mac Plus/6.0.7** profile before any compatibility claim |
| `scripts/minivmac-disks.sh` | Checks for open images, works on copies, copies MacBinary with `hcopy -m`, reads back forks and metadata | Reuse these safeguards, without the Alice/Bob disks, `Cyber` paths, profiles or game logs |
| Diagnostic options | Conditional telemetry sources, disabled by default | Memory/latency counters and deferred log; no recursive File Manager write from a hook |
| Hardware tests | No complete deployment procedure for a real Mac found in the files examined | Establish and run a Mamba procedure; the presence of a `.dsk` is not a hardware result |

The Shufflepuck README also contains old installation instructions and a Boost procedure to be checked again. They do not justify rebuilding the existing toolchain. The game's architecture, its AppleTalk networking, its assets and its rendering optimisations are not Mamba components.

### Environment observed

| Check run from the Mamba root | Actual result |
| --- | --- |
| `rtk --version` | RTK 0.46.0 |
| `rtk proxy cmake --version` | CMake 4.3.3 |
| `rtk proxy ninja --version` | Ninja 1.13.1 |
| `rtk proxy ../Retro68-build/toolchain/bin/m68k-apple-macos-gcc --version` | GCC 12.2.0, command successful |
| Inspection of the toolchain file used by Shufflepuck | Present in `../Retro68-build/toolchain/m68k-apple-macos/cmake/retro68.toolchain.cmake` |
| Check of `toolchain/bin/Rez` and `toolchain/bin/LaunchAPPL` | Files present and executable; launch not tested |
| GCC preprocessor, command below | `short` 2 bytes; `int`, `long`, `size_t`, pointer 4 bytes; big-endian; macro `__mc68000__` |
| Search for `ToExtFS`, `FSFCBLen`, `vcbFSID` in `multiversal/CIncludes/Multiverse.h` | Definitions present; this validates neither the conventions nor mounting under System 6 |
| Targeted inventory of `MacTCP.h` in Retro68/InterfacesAndLibraries, the installed toolchain and multiversal | No file found; availability of the MacTCP interfaces to be resolved before M3 |

The ABI survey was made by a Python script running exactly this command, then filtering the size, endianness and CPU macros:

```sh
rtk proxy ../Retro68-build/toolchain/bin/m68k-apple-macos-gcc -dM -E -x c /dev/null
```

These are the compiler's default options, without headers or additional target options. Repeat the check with the final configuration and verify the Toolbox conventions. The local Retro68 checkout is at `83b9c8d2c5`; this alone does not prove the exact provenance of the installed binary. Record this provenance during M0.

## Sources analysed: contribution and limits

The upstream links below were consulted on the date of the study. The `master`/`main` branches are moving documentary references: record a SHA and the exact licences before any integration. The analysis targets the blocking points; it is not an exhaustive audit of these projects. The upstream repositories useful to the study are catalogued in [`scripts/fetch-reference.sh`](../../../scripts/fetch-reference.sh) and cloned on demand into `reference/`, outside Git; the script prints the cloned revision, to be cited with any conclusion drawn from it.

Local complement of 16 October 2026: five manuals from the user's library were selected and copied into `docs/references/manuals/`. Their [reading index](../../references/manuals/README.md) gives the useful pages, version limits and checksums. The PDFs stay local and are excluded from Git.

### Historical File Manager

- **[Inside Macintosh II, section "Using an External File System", II-129](https://puyoman.net/documentation/Inside_Macintosh.pdf)**: the indexed excerpt describes how `ToExtFS`, the drive queue, the VCB queue and FCBs fit together. It is an old starting point, earlier than the HFS of the targets. The tool could not retrieve the complete PDF; registers, structures and returns remain to be documented from a complete source.
- **Inside Macintosh IV, local copy** (`Inside_Macintosh_Volume_IV_1986.pdf`, outside Git, see the [reference manuals](../../references/manuals/README.md)): the complete PDF is now available; the relevant pages have been read and IV-182 / PDF page 192 checked visually. "Using an External File System" confirms that the interface of the 128K ROM version requires a separate Apple document. The in-memory structures are in IV-176–182 and the Chooser in IV-216 and following. **Finding the Apple complement is part of M0**, rather than inferring the HFS interface from volume II alone. The [upstream link](https://vintageapple.org/inside_o/pdf/Inside_Macintosh_Volume_IV_1986.pdf) remains a provenance reference.
- **Inside Macintosh III** and **Inside Macintosh V** (`Inside_Macintosh_Volume_III_1985.pdf` and `Inside_Macintosh_Volume_V_1986.pdf`, outside Git): local copies useful respectively for the historical File Manager summaries and for the sharing/AppleShare extensions. Volume V, V-376 / PDF page 381, makes the extensions it describes conditional on the presence of the AppleShare software. Their availability must therefore be checked on the actual configuration.
- **[Inside Macintosh: Files, 1992](https://vintageapple.org/inside_r/pdf/Files_1992.pdf)**: sections 2-76 and following on in-memory structures, 2-80 on `vcbFSID`, summary 2-301 on `ToExtFS`. The book warns that internal structures vary and also covers interfaces later than System 6. Use these descriptions with a version check, not as a general guarantee of availability.
- **[Basilisk II, `extfs.cpp`, `InstallExtFS`](https://github.com/cebix/macemu/blob/master/BasiliskII/src/extfs.cpp)**: checks for FSM at version 1.2 or later, uses VCB management services and operations specific to the emulator. Its structure can help list the operations; its installation is not a native solution for Mamba.

**Research conclusion:** the historical external route deserves a prototype, but the exact HFS/System 6 contract and AppleShare chaining are not established. None of these documents, on its own, closes M0 or M1.

### Transport and SMB library

- **[MacTCP Cookbook, develop no. 6, spring 1991, printed pages 46–69](https://vintageapple.org/develop/pdf/develop-06_9104_Spring_1991.pdf)**: describes MacTCP through `PBControl`, the `TCPiopb` blocks, creating and releasing streams and asynchronous commands. The brief's [HTML mirror](https://preserve.mactech.com/articles/develop/issue_06/p46-69_Falkenburg_text_.html) could not be opened; the useful passages were consulted in the PDF. Turn this model into a bounded, testable transport, without automatically reusing the article's convenience layer.
- **[Retro68](https://github.com/autc04/Retro68)** and its local copy: `LaunchAPPL/Server/MacTCPStream.{h,cc}` gives a concrete example of `TCPCreate`, `TCPPassiveOpen`, `TCPRcv` and `TCPSend`. The local file mixes asynchronous reads, synchronous sends and a busy wait on destruction. Use the calls as landmarks; design client opening, errors, cancellation and progress outside the application separately.
- **[libsmb2, README](https://github.com/sahlberg/libsmb2/blob/master/README)**: recommends its asynchronous API and documents NTLMSSP, optional Kerberos, signing and encryption. It is the first candidate; no MacTCP/68000 compatibility has been shown. Connecting to a known share will come before discovery and share enumeration.
- **[libsmb2, event interface](https://github.com/sahlberg/libsmb2/blob/master/include/smb2/libsmb2.h)** and **[`socket.c` transport](https://github.com/sahlberg/libsmb2/blob/master/lib/socket.c)**: the functions `smb2_get_fd`, `smb2_which_events`, `smb2_service` work with descriptors; the transport uses sockets, address resolution and vectored I/O, among others. **Deduction:** replacing `poll()` alone is not enough. Evaluate a localised MacTCP backend or a restricted compatibility layer, without rewriting the protocol.
- **[smb2fs, AmigaOS 3 README](https://github.com/salass00/smb2fs/blob/master/README-OS3)**: depends on AmiTCP and filesysbox, offers read-only access and handles connection loss. Its configuration indicates a 65,536-byte stack. It is a comparison point for porting and error handling; Mamba's memory needs must be measured independently. The general README also targets AmigaOS 4 and must not be confused with this port.
- **[Microsoft, MS-SMB2 specification](https://learn.microsoft.com/en-us/openspecs/windows_protocols/ms-smb2/5606ad47-5ee0-437a-817e-70c366052962)**: official index, checked, useful to select the protocol revision and the sections to consult during M4. The full body of the specification was not analysed in this work.
- **[libsmb2, COPYING](https://github.com/sahlberg/libsmb2/blob/master/COPYING)**: describes LGPL 2.1 for the library and separate licences for other parts. The [smb2fs](https://github.com/salass00/smb2fs) repository shows GPL-2.0. Check the files actually reused and the redistribution conditions, especially with static linking; no third-party source is imported here.

## Lessons from the AppleTalk / SMB note

The local note provided, `../mac68k-rpi-circle/archive-fr/research_notes/appletalk_smb_gateway_projects.md` from the workstation's repository root, is a summary of options. The roles kept below were checked against the upstream sources. This path to the neighbouring repository serves to find the note on the workstation; external sources are linked directly so that the plan remains usable elsewhere.

| Option | Lesson for Mamba | Proposed use and limit |
| --- | --- | --- |
| [macipgw / Netatalk](https://netatalk.io/manual/en/macipgw.8) | Provides the IP path through AppleTalk; [the old repository](https://github.com/jasonking3/macipgw) announces its integration into Netatalk v4 | Candidate for the Mac Plus/LocalTalk bench. Check routing, MacTCP configuration and passage of TCP 445; the Mac remains the SMB client |
| [TashTalk / tashtalkd](https://github.com/lampmerchant/tashtalk) | LocalTalk interface and bridge to LToUDP | Connect a real Mac to the modern bench; does not replace a MacIP gateway |
| [TashRouter](https://github.com/lampmerchant/tashrouter) | Routes AppleTalk between TashTalk, LToUDP and EtherTalk | Candidate topology and test tool between emulation and hardware; its AppleTalk routing does not make IP reachable |
| Netatalk / AppleShare | The note identifies an AFP comparison environment | Test coexistence with an AppleShare volume and tell a network fault from a Mamba fault; no AFP dependency in the client |
| [Samba `vfs_fruit`](https://www.samba.org/samba/docs/current/man-html/vfs_fruit.8.html) | Documents `AFP_AfpInfo`, `AFP_Resource`, AppleDouble and different metadata storages | Build witness files with forks; compare what macOS, Samba and NAS expose, without imposing a single configuration |
| [TailTalk](https://github.com/FeralFirmware/TailTalk) | Modern AppleTalk stack in Rust/Tokio | Possible host-side tool; no reason to port it to the Macintosh for M0–M5 |
| MacIPRpi, Netatalk Client, WebOne, WRP, TimeLord | The note also covers distribution, AFP client and Web/time services | Peripheral options, not re-evaluated individually here; no dependency on Mamba's critical path |

Two bench paths are **proposed**, without assuming the hardware is available:

```text
SE/30 with Ethernet → MacTCP/IP → test SMB2/3 server

Mac Plus → MacTCP/MacIP → LocalTalk → AppleTalk interface/bridge/router
         → macipgw → IP → test SMB2/3 server
```

TashTalk, tashtalkd and TashRouter are possibilities depending on the links chosen, not a chain necessarily made of all three. Also check the network features of the exact Mini vMac version: the emulator's name does not guarantee LToUDP or network access.

**Architectural lesson:** reuse the transport infrastructure and the witness files. An AFP mount through Netatalk validates neither a native SMB mount nor Mamba's File Manager interface. Re-announcing machines and shares across protocols, considered in the note, is not a prerequisite.

## Hypotheses, experiments and decisions to make

| Priority | Unknown | Targeted experiment or research | Condition for going on |
| --- | --- | --- | --- |
| P0 | HFS external contract under 6.0.7 | Find the Apple document cited in IV-182; compare headers, documentation and call traces on a system copy | Document registers, stack, errors, entries covered and Plus/SE/30 differences |
| P0 | Complete mount | Prototype without network: drive/volume, references, catalog and one file; calls from the Finder and a third-party application | Volume actually enumerated and file actually read, not just a hook called |
| P0 | AppleShare chaining | Before/after installation, reversed installation orders, local and AFP volumes active | No interception of foreign requests and no change to local data |
| P0 | Residence and I/O progress | Launch another application, quit the mounting tool, trigger a slow read and a cancellation | Valid code/data; execution strategy shown outside the diagnostic loop |
| P0 | Memory in a resident context | Observed in Retro68: `libretro/malloc.c` calls `NewPtr` in the current zone, so in the calling application's heap; `libretro/relocate.c` requires a locked code resource and allocates the BSS in the system heap only if the code is below `ApplZone`. Proposed: fixed block in the system heap (`sysz`), allocator substituted at link time, counter of Memory Manager calls during File Manager calls | No memory movement during a File Manager call: an application may pass a dereferenced handle as a buffer |
| P0 | "Shared environment" calls and `PBGetVolParms` | IM V-386: under System 6, these calls are installed by an INIT patch of `HFSDispatch` contained in the AppleShare file and serve only external volumes. Compare the Finder with and without AppleShare; choose the `vMAttrib` bits (IM V-392: `bExtFSVol`, `bNoSysDir`, `bNoBootBlks`, `bHasNewDesk`…) and the handling of the Desktop file | Behaviour documented in both configurations; decision on a Mamba `HFSDispatch` patch and its coexistence with AppleShare's |
| P0 | Observing AppleShare | Tracer chained in front of `ToExtFS` and `HFSDispatch`, log in RAM, while the Finder uses an AFP volume (Netatalk); `boot608.hda` contains the 1989 AppleShare client; complement with Snow's trap history | Actual sequence of calls, register conventions, synchronous and asynchronous, recorded in [the observation note](fs-01-toextfs-observation.md). First findings of 16 October 2026: `ToExtFS` initialised to `$FFFFFFFF` by the ROM, installed by AppleShare, called with `D0 = extFSErr` on a non-Macintosh disk |
| P1 | Retro68 / Toolbox / callback ABI | Check signatures, sizes/offsets and small assembly entry points where needed. Retro68 code resources (`--mac-flat`) are relocated in place: their globals are addressed absolutely, without A5 (deduced from the sources, to be run) | Tests on 68000; no implicit dependency on the application's A5 |
| P1 | Available MacTCP and network interfaces | `MacTCP.h` is absent from the toolchain: multiversal has no MacTCP definitions and `universal/CIncludes` contains only 6 stub files. Choose between Apple's Universal Interfaces, not redistributable, and Mamba's own declarations; inventory MacTCP versions, cards, gateway and emulation profiles | Documented configuration and reproducible minimal TCP exchange |
| P1 | Snow bench networking | Observed in `nat/src/lib.rs` (v1.5.0): the NAT opens on the host a socket to the exact address targeted by the guest; the gateway `10.0.0.1` is not translated. Try MacTCP to `127.0.0.1`, otherwise publish the witness Samba on the Mac's local address. DaynaPORT driver under System 6: Snow's documentation tests 7.5.3, BlueSCSI users use 1.2.2 under 6.0.8 | Reproducible TCP exchange between the guest and the witness Samba |
| P1 | Identifier mapping | HFS dirIDs and file numbers are 32-bit; SMB works with paths and 64-bit `FileId`s. Bounded table, stable during a mount; establish who manages working directories for an external volume | No identifier reused during a mount; memory ceiling of the table set |
| P1 | Enumeration in the Finder | The Finder enumerates by index (`PBGetCatInfo`, `ioFDirIndex`): a folder cache is mandatory. Finder Info costs one request per file without the AAPL extension (`fruit:aapl`, macOS); compound requests otherwise. Estimate: 200 files at a 100 ms round trip over MacIP, about 20 s | Time to open a witness folder measured on Snow, per server |
| P1 | System 6 limits | HFS volume of at most 2 GB and 16-bit block counters: cap the size and free space reported; files over 2 GB refused or explicitly hidden. Dates: FILETIME UTC to seconds since 1904 in local time, 64-bit division in software (no `DIVU.L` on the 68000), source of the time zone to be found | No overflow in the Finder; date conversion tested on the host |
| P1 | Portability and cost of libsmb2 | Compilation probe done ([libsmb2 probe](st-02-libsmb2-probe.md)); host measurement of peak memory, allocations and size linked by Retro68; then measurement on target after M1/M2 | Resident budget set before M4 and met on the smallest target |
| P1 | Server security | Record the dialect, authentication, signing and encryption actually required. On 30 January 2026 Microsoft announced that network NTLM would be disabled by default in the next major version of Windows Server and the associated clients, with IAKerb and Local KDC; Kerberos is heavy on a 68000 | Success with the policy kept, or limit explicitly documented; macOS and Samba first, Windows without a long-term guarantee |
| P1 | Remote forks and names | Witness files, MacRoman, collisions, long names, forks and dates on every server. Names: 31 characters with a stable suffix, `:` ↔ U+F022 (SFM convention, to check), NFC and NFD forms to MacRoman. Metadata: `AFP_AfpInfo` and `AFP_Resource` streams like the macOS client, AppleDouble as a fallback | Reliable reading in M5; complete round trip before validating M6 |
| P2 | Safety at startup | Disabling Mamba with a key at startup, MacsBug in the bench images, from M1 on | A startup without Mamba remains possible after a faulty installation |
| P2 | Messages and deferred execution | Availability on the Plus of the Deferred Task Manager, documented in IM V for slot interrupts, and of the Notification Manager for errors reported by resident code | Mechanisms checked under System 6.0.7 on the Plus, or an alternative chosen |

The resident architecture remains an open decision: a mounting application can serve as a launcher, but its heap and event loop are not a solution to the volume's life cycle. The choice of INIT/driver/other mechanism must follow from the System 6 experiments.

If the native interface remains unusable, record the evidence and look for another native route compatible with the brief. Do not silently turn Mamba into an AFP gateway or a transfer application. A block driver with an HFS image could serve as a control experiment; it does not automatically solve the representation of SMB files.

### Precedents and directions

Review of the options, 16 October 2026.

**Precedents, found in the sources cited:**
- Apple technical note [NW16](https://developer.apple.com/library/archive/technotes/nw/nw_16.html) (September 1992) describes the AppleShare client as an external file system: File Manager, then the AppleShare external file system, then the `.XPP` driver.
- InterCon NFS/Share mounted NFS volumes over MacTCP under Finder 6.0.7 ([sun-managers, 1993](https://www.cs.toronto.edu/sunmanagers/1993/0450.html)); it was considered slow compared with EtherShare ([1995](https://sunmanagers.org/1995/0444.html)). A third-party TCP network file system therefore existed under System 6.
- Microsoft announcement on NTLM: [BleepingComputer, 30 January 2026](https://www.bleepingcomputer.com/news/microsoft/microsoft-to-disable-ntlm-by-default-in-future-windows-releases/).

**Proposed directions:**
- **To keep.** The native external file system remains the only route consistent with the brief. The block driver with an HFS image on the share serves as a control and fallback. FSM 1.2 will be a second attachment layer for System 7.5 and later: Mamba's File Manager layer must stay separable from the rest.
- **References to read.** executor (MIT licence) and supermario (unlicensed Apple code, read-only reading authorised by the user on 16 October 2026, without reusing code); Okapia's copy is in `../mac68k-rpi-circle/reference/supermario`.
- **SMB.** Dialects 2.0.2 and 2.1 with HMAC-SHA256 signing first, then 3.0.2 and 3.1.1; encryption only after measurement, on the SE/30. No oplocks or leases at first, so that no server request has to be handled at rest. Reconnection on demand rather than periodic session keep-alive.
- **To set aside.** AFP ↔ SMB gateway, SMB1, Kerberos on the 68000 for now, multicast DNS-SD discovery before manual entry. TailTalk, WebOne, WRP, MacIPRpi and Netatalk Client stay off the critical path.
- **Benches.** Snow is the main bench ([M0](bn-01-snow-bench-and-diagnostic.md)). Mini vMac remains a fallback without network, QEMU `q800` serves System 7, and BlueSCSI or ZuluSCSI in DaynaPORT Wi-Fi mode the real Plus.

## Validation matrix to build

All execution rows below are **not run for Mamba** as of 16 October 2026.

| Axis | Priority cases | Expected evidence |
| --- | --- | --- |
| Host | Clean builds, name transformations, conversions, metadata parsers and size limits | Command, relevant assertions, exit code; does not validate the Toolbox |
| Emulation | Mac Plus and SE/30 under 6.0.8 (base), 6.0.7 and 7.0.1 as checks, declared memory | Capture, scenario and exact version; trace the useful File Manager operations |
| Hardware | Plus and SE/30, RAM and network inventoried | Actual read, latency and memory; identify the cases not available |
| Coexistence | Local disk, AppleShare, Mamba; mounts/unmounts and installation order | Same local and AFP content before/after, consistent errors and references |
| Servers | macOS, Windows, Samba/NAS, versions and policies recorded | Negotiated dialect/authentication/signing/encryption, result per server |
| Failures | Network lost, silent host, access refused, insufficient memory, busy volume | Bounded timeout, single completion, no access after release |
| Files | Text, document with resources, accented names, folders, file too large | Exact comparison; explicit behaviour for unsupported limits |

For each result: date, commit and diff if any, exact command, build options, product used, target configuration, scenario, expected/observed result and limitation. Captures and images stay outside Git if they contain ROMs, Apple systems, private data or secrets.

## Planned sequence of work

The current state and the detailed next step are kept up to date in REPRISE.md (since distributed into the [roadmap](../roadmap.md) and the contributing pages); progress by milestone in the [roadmap](../roadmap.md). The sequence below is the one of 16 October 2026, kept for the record.

1. Create the diagnostic skeleton and its presets, without installing a hook.
2. Run configuration, compilation and verification of the products; record any real toolchain blockers.
3. Prepare a copy of the Plus/System 6.0.7 profile and run the diagnostic; establish the transfer to a real machine.
4. Complete the HFS external contract from the missing Apple document and targeted experiments; decide on the residence mode.
5. Build the M1 RAM volume and its coexistence tests before starting the SMB transport.

The exact names of Mamba's CMake targets and scripts remain to be defined in this sequence. Shufflepuck's commands are not presented as already available in Mamba.

## Limits of this study and traceability

The local tools were queried without configuration or application build. The Shufflepuck and Retro68 sources and the mac68k-rpi-circle note were read without changes. No ROM, system image, third-party dependency or server configuration was installed.

The initial Web consultation provided the technical passages indicated. Some links failed: complete historical PDF, volume IV PDF too large, MacTCP HTML mirror and some direct accesses to upstream files. Volume IV was later obtained from the user's local library and its relevant passages consulted; the access limit on this volume is lifted. For the other sources concerned, the conclusions remain limited to the excerpts explicitly indicated. An attempt `rtk proxy curl -fsSL https://vintageapple.org/inside_o/` returned code 6 (DNS resolution unavailable from the shell); the useful Web consultations used the dedicated tool.

The decisive proof, **a native Mamba volume mounted and read under System 6**, has been provided in emulation (base 6.0.8, then the 6.0.7 and 7.0.1 matrix; see M1 and M5 in the [roadmap](../roadmap.md)). Validation on hardware is missing. This document organises the experiments that must provide it; it does not presuppose it.

## Revisions

| Date | Revision |
| --- | --- |
| 16 October 2026 | Written. |
| 18 October 2026 | Filed by topic as ST-01; links and file names updated. |
| 21 October 2026 | Links to the PDFs outside Git and to the neighbouring repository replaced by their file names: they were broken in any fresh checkout and in worktrees. |
| 3 November 2026 | Initial brief removed from the repository, cited at revision `4673f40`; workstation paths replaced by paths relative to the repository. |
