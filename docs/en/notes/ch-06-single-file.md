# CH-06 · Extension and Chooser entry in a single file

[Français](../../fr/notes/ch-06-single-file.md)

Bench: Snow v1.5.0, Plus with 4 MB and SE/30 with 8 MB, System 6.0.8 and 7.0.1, witness Samba 4.19, production profile. Base revision `81523f7`. Status: run in emulation; merge adopted in the build (`Mamba.bin`).

## Purpose

Mamba ships as two files: the "Mamba" extension (`INIT`) and the "MambaChooser" entry (`RDEV`). The system does not require that split: at startup, it runs the `INIT` resources of files of type `INIT`, but also `RDEV` and `cdev`, as AppleShare does. This note measures a single file of type `RDEV` against the two files.

## Single file

The resources of the two files overlap only through `'vers'` 1, identical. The single file is built with Rez, by copying the extension's resources into the Chooser entry:

```bash
cd build/retro68 && ../../../Retro68-build/toolchain/bin/Rez -I../../../Retro68-build/toolchain/RIncludes -I. ../../src/chooser/mamba_chooser.r --copy Mamba.bin -o MambaMerged.bin -t RDEV -c Mmbc
```

It contains `INIT` 128, `sysz` 0, `PACK` -4096, the dialogs, the bundle and `'vers'` 1: 212.6 KB.

## Measurements

```bash
MAMBA_INIT=build/retro68/MambaMerged.bin MAMBA_MACHINE=SE30 scripts/network-bench.sh
```

| Test | Two files | Single file |
| --- | --- | --- |
| Plus, 6.0.8: free system heap at startup | 11,300 bytes | 11,300 bytes |
| Plus: after MacTCP opened; after the block release | 9,176; 136,120 bytes | 9,176; 136,120 bytes |
| SE/30, 6.0.8: at startup; after MacTCP | 18,476; 424 bytes | 18,476; 424 bytes |
| SE/30, 7.0.1, put in Extensions: at startup | 109,328 bytes | 109,328 bytes |
| Production bench, Plus and SE/30 under 6.0.8 | 79 checks out of 79 | 79 checks out of 79 |
| Production bench, SE/30 under 7.0.1 | 79 checks out of 79 | 79 checks out of 79 |
| The Plus's Chooser: icon of the single file, connection, "temoin" mounted and saved | observed | observed |

The single file changes neither memory, nor loading, nor the Chooser entry. The `sysz` is honoured likewise in an `RDEV` file.

**Unrelated intermittent failure.** One SE/30 run with the single file failed on the 64 KB read in a single `FSRead`: the second of the two READ requests sent together stayed unanswered for 15 seconds, and the connection was declared lost. Six following runs, three per configuration, passed. The defect belongs to the READs sent together ([SM-11](sm-11-read-throughput.md)), not to the merge; its cause is not established.

## Limits

- Not tried under 7.5.3 nor on hardware.
- The single file's name serves as its label in the Chooser: it would be called "Mamba".

## Revisions

| Date | Revision |
| --- | --- |
| 20 October 2026 | Written. |
| 20 October 2026 | Merge adopted: `Mamba.bin` is the single delivered file. Build `ce1af91` checked: 79 checks out of 79 on Plus and SE/30; "Mamba" icon in the Plus's Chooser, "temoin" mounted. |
| 21 October 2026 | Correction: since `50738ff` the production target is named `MambaInit`, but `mamba_init.r` still read `Mamba.flt`. `Mamba.bin` therefore carried a stale INIT built at `81523f7`, without `f493401`; the check of `ce1af91` concerns that code. `mamba_init.r` now reads `MambaInit.flt`: corrected build, 79 checks out of 79 on the Plus under 6.0.8; SE/30 not rerun. |
