# Publishing a release

[Français](../../fr/contributing/release.md)

A Mamba release is published on GitHub by [release.sh](../../../scripts/release.sh). The script builds from `main`, runs the release tests, prepares two archives and the release notes, then tags, pushes and creates the release. Binaries never go into Git: they are only attached to the release.

## Version number

The number follows the versioning rule ([versioning.md](../../../.claude/rules/versioning.md)): a single source, the `set(MAMBA_VERSION x.y.zS)` line of `CMakeLists.txt`, from which the `'vers'` 1 resource, shown by "Get Info", and the floppy's Read Me derive. `S` is the stage letter: `d` for development, `a` for an alpha, `b` for a beta, nothing for a final version. The `'vers'` format bounds the number: major from 0 to 99, minor and fix from 0 to 9; the non-release number, in BCD, goes up to 99. The country code is France's.

Between two releases, the line carries stage `d`. The release commit changes it, with the release notes. `scripts/release.sh 0.7.0` publishes the final version `0.7.0`, under tag `v0.7.0`; its long message keeps the commit hash, `0.7.0 (ec5a6a5)`. With a stage, the non-release number, which counts the commits since that change, that commit included, is 1: `scripts/release.sh 0.7.1b` publishes `0.7.1b1`, marked "pre-release" on GitHub. After the release, a separate commit sets the line back to stage `d`: the next fix after a final version (`0.7.1d`), the same number after an alpha or a beta.

## Prerequisites

- The Retro68 toolchain and the full installer configured ([Building](build.md)): `MAKEINSTALLER_TOOLS` and the `installer-kit/` folder.
- The bench images, ROMs and PRAMs ([Test bench](test-bench.md)), and Podman for the witness Samba.
- The GitHub CLI, `gh`, into which the maintainer has logged in themselves with `gh auth login`.
- A `## Next version` section at the top of the release notes, in French and English ([Release notes](../release-notes.md)), describing the changes since the previous version.

## Checking without publishing

```bash
scripts/release.sh --check
```

The script builds `HEAD`, runs the tests, prepares the archives and the notes in `build/release/VERSION/`, and publishes nothing. It requires a clean working tree, on `main`, and no emulator running.

## Publishing

```bash
scripts/release.sh 0.7.0
```

In order:

1. **Conditions**: branch `main`, clean tree, `main` identical to `origin/main`, `gh` logged in, tag free, `MAMBA_VERSION` line different from the version asked for, "Next version" sections present.
2. **Release commit** `release: 0.7.0`: the `MAMBA_VERSION` line, and the "Next version" sections renamed with the number and the date. `scripts/check-docs.py` must pass.
3. **Build** of every target, the full installer included. The script stops if the installer was not rebuilt, if the version carries `-dirty` or if it differs from the one expected.
4. **Tests**, each of which must pass with no failure; the logs stay in `build/release/VERSION/tests/`.
5. **Archives and notes**.
6. Annotated **tag** `v0.7.0`, **push** of `main` and the tag, **release** created by `gh release create` with both archives.

If a step fails after the release commit, nothing has been pushed: the script reminds the command that undoes this local commit.

## Release tests

| Test | Command | Expected |
| --- | --- | --- |
| Host tests | `tests/host/run.sh` | exit code 0 |
| System matrix | `scripts/snow-matrix.sh` | six cases with no failure |
| Network bench, Plus, 6.0.8, diagnostic profile | `scripts/network-bench.sh` | no failure |
| Network bench, Plus, 6.0.8, production profile | `MAMBA_INIT=build/retro68/Mamba.bin scripts/network-bench.sh` | no failure |
| Network bench, SE/30, 7.0.1 | `MAMBA_MACHINE=SE30` with the 7.0.1 image and PRAM | no failure |

These tests run in emulation. They cover neither the full installer, whose installation is checked by hand ([NT-06](../notes/nt-06-installing-the-network-stack.md)), nor the colour rendering on the LC ([FN-07](../notes/fn-07-volume-colour-icon.md)), nor hardware. Before a version is announced, the versioning rule asks for a check of "Get Info" under System 6.

## Archives

| Archive | Content |
| --- | --- |
| `mamba-VERSION-floppy.zip` | `Mamba.dsk`, the 800 KB distribution floppy: the "Mamba" file and the Read Me |
| `mamba-VERSION-installer-and-binaries.zip` | `MambaInstaller.hda`, the full installer; `Mamba.bin`; the diagnostic extension `MambaTrace.bin` and the Chooser entry alone `MambaChooser.bin`; MambaTest as `.bin` and `.dsk`; the license and a `README.txt` |

The full installer contains third-party software: Apple's Installer, MacTCP, AppleTalk and EtherTalk, Dayna's DaynaPORT driver, and Wi-Fi DA under the ISC license. They remain their authors' property; their presence in the release is the maintainer's decision.

The release notes take the version's section in both languages, then the list of archives with their SHA-256 digest.
