# Mamba documentation

[Français](../fr/README.md)

Mamba is a native SMB2/3 client for the classic Macintosh: a System 6 extension that mounts a modern file share as a real Finder volume, on a Mac Plus or an SE/30. This tree explains how to use it, how it works, and how the Macintosh it extends works.

The documentation exists in French and in English, in two parallel trees: `docs/fr/` and `docs/en/` share the same paths, and every page links to its translation at the top.

> **Reorganisation in progress.** Phase 1 is done: this index, the [roadmap](project/roadmap.md) and the [project README](../../README.md). Pages marked *coming* do not exist yet; their content still lives in the working documents listed at the bottom (in French).

## Reading paths

**You want to try it.** The [project README](../../README.md), then the user guide *(coming)*. Mamba has no user interface yet: connecting goes through the test application.

**You want to understand the Macintosh.** The "The Macintosh" part explains, in the manner of Apple's manuals, the System 6 mechanisms Mamba relies on: memory, startup, File Manager, Device Manager, Finder, MacTCP.

**You want to contribute.** Vision → architecture → decisions → roadmap → building and test bench, then the technical page of the area you touch.

**You are an agent.** [AGENTS.md](../../AGENTS.md) sets the rules for every session. Then read the roadmap and the page of the area, especially its pitfalls.

## Map

### Project

| Page | What it answers |
| --- | --- |
| [Roadmap](project/roadmap.md) | Milestones M0 to M8, boxes ticked with their evidence |
| Vision *(coming)* | What Mamba is, what it is not, its targets |
| Decisions *(coming)* | What is settled, why, on which measurement, and what would reopen it |
| Architecture *(coming)* | Layers, profiles, memory, repository layout |
| Glossary *(coming)* | The vocabulary of the Macintosh, SMB and Mamba |

### Using Mamba *(coming)*

Installing the extension, connecting to a share, what works, known limits, troubleshooting.

### The Macintosh *(coming)*

Teaching pages, one per mechanism, written with Inside Macintosh's vocabulary and page references. They explain in their own words; they do not copy the manuals.

| Page | Subject |
| --- | --- |
| Memory | Heap zones, system heap, relocatable and nonrelocatable blocks, `sysz`, temporary memory |
| Startup | Boot blocks, INIT loading, reservations, installation order |
| File Manager | Parameter blocks, VCB, FCB, WDCB, drive queue, asynchronous calls, FSQueue, CmdDone |
| External file systems | `ToExtFS`, hook chaining, AppleShare as a precedent |
| Device Manager | Drivers, DCE, unit table, `Control` and `Status`, accRun, VBL tasks |
| Finder | Desktop file, icons and Finder Info, opening, `Eject` and unmounting |
| Resource Manager and files | Data fork, resource fork, resource map, type and creator |
| MacTCP | `.IPP` driver, TCP streams, parameter blocks, completion routines |

### How Mamba works *(coming)*

One page per component: the extension (installation, hook, driver), the RAM volume, the SMB volume (session, catalog, metadata, read-ahead), the transport, memory (libsmb2 block, private stack, profiles), the libsmb2 integration. Every page has the same outline: role, how it works, status, pitfalls, references.

### Contributing *(coming)*

Building (Retro68 toolchain, targets, submodule and patches), test bench (Snow, snow-runner, network bench, matrix), host tests, code and documentation conventions.

### Notes

Dated notes and studies, kept for the reasoning behind a result. They are not rewritten afterwards: a wrong note is corrected by a newer one.

## Where each piece of information lives

Every fact has one home; other pages link to it.

| Information | Home | Rule |
| --- | --- | --- |
| Measurement, test, observed behaviour | Dated note, `notes/YYYY-MM-DD-subject.md` *(coming)* | Exact command, revision, machine, system, memory, expected, observed. Never edited once written. |
| Decision | Decisions *(coming)* | Decision, why, evidence (link to the note), consequence, what would reopen it. Status: proposed, run in emulation, validated on hardware. |
| Current behaviour | Technical page of the component | Describes what is true today; cites the decision and the note that prove it. |
| Progress | [Roadmap](project/roadmap.md) | One box per criterion, ticked with a link to the evidence. |
| Working rules | [AGENTS.md](../../AGENTS.md) | Rules, no project state. |

A result therefore travels: experiment → dated note → decision (if it settles something) → technical page updated → roadmap box ticked.

Statuses used everywhere: **found in the sources**, **proposed**, **built**, **run in emulation**, **validated on hardware**.

## Working documents being migrated

They stay the source until the phase that distributes them (all in French).

| Document | Content | Destination |
| --- | --- | --- |
| [REPRISE.md](../REPRISE.md) | State, test loop, workstation prerequisites, pitfalls | Architecture, contributing, pitfalls of the technical pages |
| [ROADMAP.md](../ROADMAP.md) | Initial study of the options, sources, hypotheses | Vision, decisions, notes |
| [System 6 external interface](../notes/interface-externe-system6.md) | M0 to M2 experiments | Dated notes, File Manager, extension |
| [MacTCP under Snow](../notes/mactcp-snow.md) | Network setup of the bench, transport | Dated notes, MacTCP, contributing |
| [libsmb2 on MacTCP](../notes/libsmb2-mactcp.md) | First SMB session | Dated notes, libsmb2 integration |
| [M5 design](../notes/m5-conception.md) | Resident client, experiments E1 to E9 | Decisions, dated notes, SMB volume, memory |
| [Reference manuals](../references/manuals/README.md) | Index of Apple manuals | References |
| [Initial brief](../../Mamba_Codex_Brief.md) | Original request | Kept as is |
