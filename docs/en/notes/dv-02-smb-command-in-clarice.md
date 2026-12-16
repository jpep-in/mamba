# DV-02 · `smb` command in Clarice, version through `Status` 130

[Français](../../fr/notes/dv-02-smb-command-in-clarice.md)

Bench: Snow 85608d8 (snow-runner), Macintosh Plus, 4 MB, System 6.0.8 on the bench's 20 MB image (`system608-20m-mamba.img`), without a network stack; Clarice 0.9.1 (build 2026112112); Mamba in the production profile (`Mamba.bin`). Revision `033b39d` plus the message without Mamba: the extension binaries were built from the working tree just before that commit, hence the version `0.7.1d14 (73c1977-dirty)` in `'vers'`. Status: run in emulation.

## Purpose

Check that the `smb` command of the [`smb` command for Clarice](../how-it-works/clarice.md) page, built as a CLX module, installs and runs in Clarice, that it reaches the `.Mamba` driver, and that the new `Status` code 130 (`kMambaCsVersion`) returns the version copied at boot from the `'vers'` 1 resource. The case without Mamba is checked too.

## Method

The official installer `Clarice-2112-Installer.bin` (SHA-256 `b18b76e7…d384`, matching `SHA256SUMS.txt` of the v0.9.1 release), `Mamba.bin` and `smb.clx` are copied with hfsutils onto a copy of the image: the installer, decoded, and `smb.clx`, data fork only, at the root; `Mamba` in the System Folder. Under snow-runner, with the real Finder, a double-click opens the disk, another launches "Install Clarice", a click chooses "Install/Upgrade" with the default locations; the installation completes and opens Clarice. The resulting image is the starting point of the following trials.

Each trial double-clicks Clarice, then types the commands with `--keys`, with outputs and statuses redirected into `/home`:

```sh
build/snow-runner/release/snow-runner --rom "$ROM" --hdd "0=step1.img" --work-dir run7 \
  --datetime "2026-12-16 12:00:00" --seconds 120 --cycles 1150000000 \
  --double-click 472,52,26000 --double-click 109,105,33000 \
  --keys '55000,clarice install /mnt/Sys*/smb.clx smb > i.txt 2>&1; echo $? >> i.txt{return}' \
  --keys '75000,smb > o1.txt; echo $? >> o1.txt{return}' \
  --keys '85000,smb --help > o2.txt; echo $? >> o2.txt{return}' \
  --keys '95000,smb status > o3.txt; echo $? >> o3.txt{return}' \
  --keys '105000,smb bogus > o4.txt 2>&1; echo $? >> o4.txt{return}' \
  --keys '112000,smb status{return}' --screenshot-at 124000 \
  --keys '126000,exit{return}'
```

The files are then read from the working copy with `hcopy -t`. The final `exit` is needed: without it, emulation stops before the File Manager has written the catalog, and the output files are missing from the image; only `bin:smb`, for which `clarice install` calls `FlushVol`, was there after the first pass. On quitting, Clarice closes its history and calls `FlushVol` on the default volume.

## Results

| Command | With Mamba | Without Mamba (file removed from the System Folder) |
| --- | --- | --- |
| `clarice install …/smb.clx smb` | `appinstall: complete`, status 0; `bin:smb` of type `CLX1`, creator `CLRC`, 3,460 bytes in the data fork (3,040 in the first pass, before the message without Mamba) | same |
| `smb` | `Mamba 0.7.1d14 (73c1977-dirty) is installed.` then the manual page, status 0 | `Mamba is not installed (.Mamba: -43).`, then the presentation of Mamba and the link `https://github.com/jpep-in/mamba/releases`, status 1 (see below) |
| `smb --help` | manual page alone, status 0 | not tried |
| `smb status` | see below, status 0 | `Mamba is not installed (.Mamba: -43).`, status 1 |
| `smb bogus` | `Usage: smb [status \| --help]`, status 2; the code writes it to standard error, merged here with standard output | not tried |

Output of `smb status` with Mamba, no share mounted:

```
Mamba 0.7.1d14 (73c1977-dirty) is installed.
driver: .Mamba, refnum -13
volume: none mounted
session: none
requests: 0 File Manager, 0 SMB
received: 0 bytes, 0 from read-ahead
block: 0 of 114684 bytes at peak
```

Output of `smb` without Mamba:

```
Mamba is not installed (.Mamba: -43).

Mamba is a System extension that mounts a shared
folder of an SMB server (macOS, Windows or Samba) as a volume
in the Finder. It requires MacTCP, or Open Transport starting
with System 7.5. smb needs it to work.

Download the Mamba floppy disk from a modern computer:
    https://github.com/jpep-in/mamba/releases
Drag the Mamba file onto the System Folder, or run the
Installer, then restart.
```

## Lessons

- The build chain is enough: a module compiled by the local Retro68 toolchain and packed by Clarice's packer passes `clarice install` and loads without error in the 0.9.1 Core.
- The copy of `'vers'` at boot and `Status` 130 work: the version shown is that of the installed file, hash and `-dirty` mark included.
- Without the extension, `OpenDriver(".Mamba")` returns `fnfErr` (-43) under System 6.0.8.
- The driver reference, -13, is the one [DV-01](dv-01-volume-icon-and-driver.md) already recorded on the bench.

## Limits

- Not run: `smb` against a Mamba older than code 130 (`statusErr` answer expected), `smb status` with an SMB share mounted, SE/30, System 6.0.7 and 7.0.1, real hardware.
- Clarice was installed without MultiFinder, under the Finder alone.

## Revisions

| Date | Revision |
| --- | --- |
| 16 December 2026 | Written. |
| 16 December 2026 | Without Mamba, `smb` presents Mamba and gives the download link instead of the manual page; both cases rerun with that module. |
