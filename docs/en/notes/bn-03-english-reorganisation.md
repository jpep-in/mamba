# BN-03 · Reorganising the code in English

[Français](../../fr/notes/bn-03-english-reorganisation.md)

Base revision `4a8eb84`, change published as `ded907d`. Bench: Snow v1.5.0, Plus with 4 MB and SE/30 with 8 MB. Status: run in emulation.

## Purpose

Code, comments, scripts and program messages move to English, and files that were too long are split by responsibility. Behaviour was not meant to change; this note records the verification.

## Resulting organisation

- `src/extension/`: the INIT, split into installation, hook, `.Mamba` driver, deferred CmdDone, trace log and File Manager calls. `ram_volume/` holds the RAM volume of the diagnostic profile, `smb_volume/` the SMB volume (session, catalog, listing, metadata, files).
- `src/net/`: MacTCP transport (`tcp_stream.c`) and sockets for libsmb2 (`socket_shim.c`).
- `src/memory/`: the libsmb2 block (`block_allocator.c`) and the `malloc` redirection.
- `src/smb2port/`: libsmb2 configuration.
- `src/test_app/`: MambaTest, previously a single 2,438-line file, now one module per test group; `tests.h` lists them.
- `scripts/`: scripts renamed and translated (`snow-bench.sh`, `network-bench.sh`, `snow-matrix.sh`, `trace-log.py`…); `tests/host/`.

MambaTest's report is written between `MAMBA-BEGIN` and `MAMBA-END`, with one `PASS` or `FAIL` line per check, then `summary RAM volume: …` and `summary total: …`. The files the bench places in the System Folder are named "Mamba Host", "Mamba Account" and "Mamba Connect"; the corresponding variables are `MAMBA_HOST`, `MAMBA_ACCOUNT` and `MAMBA_CONNECT`.

## Verification

| Test | Command | Result |
| --- | --- | --- |
| Build | `cmake --build build/retro68` | three targets, no warnings |
| Host tests | `tests/host/run.sh` | allocator and extension table pass |
| Matrix | `scripts/snow-matrix.sh` | 53/53 in all six cells (Plus and SE/30 × 6.0.8, 6.0.7, 7.0.1) |
| Network bench, diagnostic | `scripts/network-bench.sh`, then `MAMBA_MACHINE=SE30` | 93/93 on the Plus and on the SE/30, under 6.0.8 |
| Network bench, production | `MAMBA_INIT=build/retro68/Mamba.bin scripts/network-bench.sh` | 40/40 on the Plus and on the SE/30, under 6.0.8 |
| Real Finder | `MAMBA_FINDER=1`, Plus, command of [SM-03](sm-03-smb-volume.md) with `Lisez-moi.txt` at 346,105 | "temoin" volume mounted, window of 7 items, `Dossier-400` opened, `Lisez-moi.txt` read by TeachText |

The results are identical to those obtained before the reorganisation.

## Limits

Not translated: `tools/snow-runner`, which still writes `serie-a.log` and `ecran-MS.png`, the `experiments/` folder, and the local folders `build/snow/reseau` and `build/snow/systemes`, kept so as not to move the workstation's images.

## Revisions

| Date | Revision |
| --- | --- |
| 18 October 2026 | Written. |
| 19 October 2026 | Bench memory corrected: the emulated SE/30 has 8 MB. |
