# Contributor guide

[Français](../../fr/contributing/guide.md)

This guide summarises Mamba's working method: how to establish a result, where to record it, and which conventions the code and the documentation follow. The instructions shared by agents are in [AGENTS.md](../../../AGENTS.md); the detailed rules by area, in `.claude/rules/`, and the writing and testing procedures, in `.claude/skills/`.

## Priorities

In order: integrity of data and of the system, System 6 compatibility, responsiveness and memory, features, modern style. The target Macintosh is a 4 MB Plus; every addition is weighed against what it costs on that machine.

## Establishing a result

A result always states its degree of certainty:

| Term | Meaning |
| --- | --- |
| Found in the sources | Read in an Apple document, ROM sources or a third-party project's code |
| Proposed | Direction to be tested |
| Built | The code builds; nothing has run yet |
| Run in emulation | Tried under Snow, with the command and configuration recorded |
| Validated on hardware | Tried on a real Macintosh |

A significant test is recorded with the exact command, its exit code, the revision, the emulated or real machine, the system, the memory, the expected result and the observed result. What was not run is stated explicitly.

## Where to record

| Information | Place |
| --- | --- |
| Measurement, test, observed behaviour | A [note](../notes/README.md), `notes/xx-nn-subject.md`, coded by topic and ending with the log of its revisions |
| Design choice | The "Choices" section of the component's [how it works](../README.md#technical-design) page, with a link to the note holding the measurement |
| Description of the behaviour | The same page, updated in the same change as the code |
| Progress | The [roadmap](../roadmap.md): a box is ticked only with a link to its evidence |
| Workstation prerequisites | [Building](build.md) and [test bench](test-bench.md) |

A measured figure appears only in its note and in the "how it works" page that uses it, its owning page; other pages describe it qualitatively and link to that page, so that a new measurement is reported in one place only.

Every page is modified in French and in English in the same change; the `docs/fr/` and `docs/en/` trees keep the same paths.

## Conventions

**Languages.** Code, identifiers, comments, scripts and program messages are in English. The documentation is written in French and in English. Apple's technical terms stay those of Inside Macintosh, untranslated: hook, parameter block, VCB, driver, system heap… The names of test data ("temoin", "Lisez-moi", "Dossier-200") stay as they are.

**Documentation style.** That of a technical manual: a neutral, precise tone, complete sentences, headings that name their subject. Macintosh concepts are explained in the "how it works" pages, to the extent that they shed light on Mamba's design. Mermaid diagrams may illustrate a sequence of calls.

**Code.** Plain C, close to Toolbox usage, runnable on a 68000 without an FPU. Short files with a single responsibility, functions whose name states their intent, no anticipated abstraction. Protocol fields are decoded explicitly, never by casting a buffer to a structure. An unsupported operation returns an explicit Macintosh error; no stub reports a fictitious success.

**Third-party components.** A compiled component becomes a submodule in `external/`, pinned to a tag or a SHA; its changes are minimal patches in `patches/<component>/`. Study sources are cloned on demand into `reference/`, outside Git, by `scripts/fetch-reference.sh`, and stay read-only. Apple's ROM sources are read without reusing any line.

**Git.** Targeted commits, on a working branch. No password, session secret or authentication hash in the repository or in the logs. ROMs and system images stay outside Git.
