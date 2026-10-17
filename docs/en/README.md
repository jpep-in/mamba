# Mamba documentation

[Français](../fr/README.md)

Mamba is a native SMB2/3 client for the classic Macintosh. It takes the form of a System 6 extension that mounts an SMB file share as a Finder volume, on a Macintosh Plus or an SE/30. This documentation describes how to use it, how it works, and the methods used to build and verify it.

It is written in French and in English. The `docs/fr/` and `docs/en/` trees are parallel: a page has the same path in both languages, and each page links to its translation.

Progress, milestone by milestone, is tracked separately in the [roadmap](roadmap.md).

> **Reorganisation in progress.** Only this index and the roadmap have been written. Pages marked *coming* do not exist yet; their content is in the working documents listed at the end of this page (in French).

## Use *(coming)*

Installing the extension, connecting to a share, behaviour of the volume in the Finder, known limits and troubleshooting. Mamba has no user interface yet: the connection is made by the MambaTest test application.

## How Mamba works *(coming)*

Each page covers one component of Mamba. It first presents the Macintosh mechanisms needed to understand it, with Inside Macintosh's vocabulary and references to the relevant volumes. These explanations are limited to what accounts for Mamba's design and serve to illustrate it. The page then describes the design adopted, the choices made with the measurements that justify them, and the known limits. Mermaid diagrams accompany call sequences and data structures where they make them easier to follow.

| Page | Mamba component | Macintosh concepts presented |
| --- | --- | --- |
| Overview | Layers, production and diagnostic profiles, repository layout | Place of an extension in System 6 |
| Installation | INIT loading, memory reservation, uninstall | Startup sequence, INITs, system heap, `sysz` resource |
| Volume and File Manager | Hook, drive, VCB, answers to calls | Parameter blocks, `ToExtFS`, drive queue, VCB, FCB, WDCB |
| Asynchronous calls | Waiting for a network reply without blocking the system | FSQueue, `FSBusy`, CmdDone, completion routines, VBL tasks |
| `.Mamba` driver | Connection, statistics, periodic time | Device Manager, DCE, unit table, `Control`, `Status`, accRun |
| Finder | Volume icon, Desktop file, unmounting | Desktop file, Finder Info, `Eject` then `UnmountVol` |
| SMB volume | Session, catalog, identifiers, read-ahead | HFS catalog, dirIDs, MacRoman names |
| Macintosh files | Data fork, resource fork, type and creator read from the server | Forks, resource map, Finder Info |
| Transport | Asynchronous TCP stream, sockets for libsmb2 | MacTCP: `.IPP` driver, streams, parameter blocks |
| Memory | libsmb2 block, private stack, release | Nonrelocatable blocks, application stack, temporary memory |

## Contributing *(coming)*

Building (Retro68 toolchain, targets, libsmb2 submodule and patches), test bench under Snow (snow-runner, network bench, system matrix), host tests, code and documentation conventions.

## Dated notes *(coming)*

Reports of experiments and measurements, filed by date. A note is not modified once written; a result that contradicts it is recorded in a later note that refers to it.

## Organisation of the information

Information is distributed according to its nature, and any given piece of information is written in one place only.

A measurement or an observed behaviour is recorded in a dated note. The note gives the exact command, the revision, the emulated or real machine, the system, the memory, the expected result and the observed result.

A design choice appears in the page describing the component concerned, under the heading "Choices". It is stated there with its justification, the note containing the measurement, its consequence, and what would lead to reconsidering it.

The description of the current behaviour is in the same page; it cites the choices and notes it relies on.

Progress is tracked in the [roadmap](roadmap.md). A box is ticked only with a link to the note or page that establishes the result.

Working rules, for contributors and agents, are gathered in [AGENTS.md](../../AGENTS.md).

The certainty of a result is always stated with one of the following terms: **found in the sources**, **proposed**, **built**, **run in emulation**, **validated on hardware**.

## Working documents being migrated

These documents remain the reference until they are distributed into the new organisation. They are in French.

| Document | Content | Destination |
| --- | --- | --- |
| [REPRISE.md](../REPRISE.md) | State, test loop, workstation prerequisites, pitfalls | Contributing, limits of the "how it works" pages |
| [ROADMAP.md](../ROADMAP.md) | Initial study of the options, sources, hypotheses, findings by milestone | Dated notes, choices of the "how it works" pages |
| [System 6 external interface](../notes/interface-externe-system6.md) | M0 to M2 experiments | Dated notes; installation, volume, asynchronous calls, Finder |
| [MacTCP under Snow](../notes/mactcp-snow.md) | Network setup of the bench, transport | Dated notes; transport, contributing |
| [libsmb2 on MacTCP](../notes/libsmb2-mactcp.md) | First SMB session | Dated notes; transport, SMB volume |
| [M5 design](../notes/m5-conception.md) | Resident client, experiments E1 to E9 | Dated notes; SMB volume, memory |
| [Reference manuals](../references/manuals/README.md) | Index of Apple manuals | References of the "how it works" pages |
| [Initial brief](../../Mamba_Codex_Brief.md) | Original request | Kept as is |
