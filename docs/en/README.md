# Mamba documentation

[Français](../fr/README.md)

Mamba is a native SMB2/3 client for the classic Macintosh. It takes the form of a System 6 extension that mounts an SMB file share as a Finder volume, on a Macintosh Plus or an SE/30. This documentation addresses two audiences: the user, who finds in the user guide what is needed to install Mamba and mount a share; the curious developer or future contributor, who finds in the developer documentation Mamba's technical design and the methods used to build and verify it.

It is written in French and in English. The `docs/fr/` and `docs/en/` trees are parallel: a page has the same path in both languages, and each page links to its translation.

Progress, milestone by milestone, is tracked separately in the [roadmap](roadmap.md).

## For users

### [User guide](user-guide.md)

Requirements, preparing the network, installing the extension, connecting to a share through the Chooser, behaviour of the volume in the Finder, known limits and troubleshooting.

### [Release notes](release-notes.md)

What each published version changes, and where to download its archives.

## Developer documentation

This part addresses curious developers and future contributors. It assumes some knowledge of the classic Macintosh and refers to Inside Macintosh.

### Technical design

Each page covers one component of Mamba. It first presents the Macintosh mechanisms needed to understand it, with Inside Macintosh's vocabulary and references to the relevant volumes. These explanations are limited to what accounts for Mamba's design and serve to illustrate it. The page then describes the design adopted, the choices made with the measurements that justify them, and the known limits. Mermaid diagrams accompany call sequences and data structures where they make them easier to follow.

| Page | Mamba component | Macintosh concepts presented |
| --- | --- | --- |
| [Overview](how-it-works/overview.md) | Layers, production and diagnostic profiles, repository layout | Place of an extension in System 6 |
| [Installation](how-it-works/installation.md) | INIT loading, memory reservation, uninstall | Startup sequence, INITs, system heap, `sysz` resource |
| [Volume and File Manager](how-it-works/file-manager.md) | Hook, drive, VCB, answers to calls | Parameter blocks, `ToExtFS`, drive queue, VCB, FCB, WDCB |
| [Asynchronous calls](how-it-works/asynchronous-calls.md) | Waiting for a network reply without blocking the system | FSQueue, `FSBusy`, CmdDone, completion routines, VBL tasks |
| [`.Mamba` driver](how-it-works/driver.md) | Connection, statistics, periodic time | Device Manager, DCE, unit table, `Control`, `Status`, accRun |
| [Chooser](how-it-works/chooser.md) | "Mamba" Chooser entry: saved servers, connection dialog | `RDEV` file, `PACK` -4096 device package, Chooser messages |
| [Finder](how-it-works/finder.md) | Volume icon, Desktop file, unmounting | Desktop file, Finder Info, `Eject` then `UnmountVol` |
| [SMB volume](how-it-works/smb-volume.md) | Session, catalog, identifiers, read-ahead | HFS catalog, dirIDs, MacRoman names |
| [Macintosh files](how-it-works/macintosh-files.md) | Data fork, resource fork, type and creator read from the server | Forks, resource map, Finder Info |
| [Transport](how-it-works/transport.md) | Asynchronous TCP stream, sockets for libsmb2 | MacTCP: `.IPP` driver, streams, parameter blocks |
| [Memory](how-it-works/memory.md) | libsmb2 block, private stack, release | Nonrelocatable blocks, application stack, temporary memory |
| [`smb` command for Clarice](how-it-works/clarice.md) | Prototype CLX module that queries the `.Mamba` driver | `OpenDriver`, `Status`, `ioVFSID` of `PBHGetVInfo` |

### Contributing

| Page | Content |
| --- | --- |
| [Contributor guide](contributing/guide.md) | Priorities, establishing a result, where information goes, conventions |
| [Building](contributing/build.md) | Retro68 toolchain, configuration, targets, libsmb2 and its patches, host tests |
| [Test bench](contributing/test-bench.md) | Snow and snow-runner, images, bench scripts, network bench, reading the trace log, pitfalls |
| [Publishing a release](contributing/release.md) | Version number, release tests, archives, tag and GitHub release |

### [Notes](notes/README.md)

Reports of studies, experiments and measurements, filed by topic. Each note carries a code, such as `FS-01` or `SM-05`, whose two letters designate the topic and the "how it works" page that cites it. A note may be corrected or completed; each revision is recorded in the log that ends it.

### Organisation of the information

Information is distributed according to its nature, and any given piece of information is written in one place only.

A measurement or an observed behaviour is recorded in a [note](notes/README.md), filed by topic. The note gives the exact command, the revision, the emulated or real machine, the system, the memory, the expected result and the observed result.

A design choice appears in the page describing the component concerned, under the heading "Choices". It is stated there with its justification, the note containing the measurement, its consequence, and what would lead to reconsidering it.

The description of the current behaviour is in the same page; it cites the choices and notes it relies on.

Progress is tracked in the [roadmap](roadmap.md). A box is ticked only with a link to the note or page that establishes the result.

Working rules, for contributors and agents, are gathered in [AGENTS.md](../../AGENTS.md).

The certainty of a result is always stated with one of the following terms: **found in the sources**, **proposed**, **built**, **run in emulation**, **validated on hardware**.

### Other documents

These documents are in French.

| Document | Content |
| --- | --- |
| [Reference manuals](../references/manuals/README.md) | Index of the Apple manuals used, useful pages and version limits |
| [snow-runner](../../tools/snow-runner/README.md) | Options of Snow's windowless runner |
| [libsmb2 measurements](https://github.com/jpep-in/mamba/blob/4673f40/experiments/libsmb2/README.md) | Compilation probe and host sessions, removed from the repository (revision `4673f40`) |
| [Initial brief](https://github.com/jpep-in/mamba/blob/4673f40/Mamba_Codex_Brief.md) | Original request, removed from the repository (revision `4673f40`) |
