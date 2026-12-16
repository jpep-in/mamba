# `smb` command for Clarice

[Français](../../fr/how-it-works/clarice.md)

[Clarice](https://github.com/ClariceFromClarisWorks/Clarice) is a Unix-like command-line environment for 68k Macintosh computers running System 6 or 7: an application that offers a POSIX shell and utilities working on HFS files through the File Manager. Mamba provides for it a prototype `smb` command, loaded as an external module, which queries the extension through its `.Mamba` driver. This page describes that prototype, developed on the `clarice` branch.

## Macintosh concepts

**Driver and `Status` calls.** An application reaches a driver installed in the unit table with `OpenDriver`, which returns its reference number, then with the Device Manager's `Control` and `Status` calls, through a parameter block whose `csCode` selects the function and whose `csParam` carries the data (Inside Macintosh, volume II, Device Manager chapter). The `.Mamba` driver and its codes are described in the [`.Mamba` driver](driver.md) page.

**Volumes of an external file system.** `PBHGetVInfo`, called with a volume index, walks the mounted volumes; the parameter block's `ioVFSID` field holds the identifier of the file system that manages the volume, 0 for HFS (Inside Macintosh, volume IV, File Manager chapter). Mamba's volumes carry `kMambaFSID`.

## Mamba's design

**CLX module.** Clarice loads each external command as a CLX module: relocatable 68000 code whose undefined symbols are resolved, at load time, among the functions the Clarice Core exports (`src/clx-imports.inc` in Clarice). The entry point is `clarice_main(argc, argv)`, and its return value becomes the shell's exit status. Toolbox calls that are inline traps, such as `PBStatusSync` and `PBHGetVInfoSync`, need no import; `OpenDriver`, a glue routine, goes through the `OPENDRIVER` export.

**`smb` command without an argument.** It says whether Mamba is installed and, through `Status` `kMambaCsVersion`, gives its version in the form `0.7.1d2 (ec5a6a5)`, then shows a manual page: name, synopsis, description, commands, exit status. A Mamba older than that code answers `statusErr`: the command then says it is installed without giving its version. The exit status is 0 if Mamba is installed, 1 otherwise, which lets a script test its presence. `smb --help` shows the manual page alone.

**`smb status` command.** [smb.c](../../../src/clarice/smb.c) starts with the same presence and version line as `smb` alone, and returns 1 if Mamba is missing. It then lists the volumes whose `ioVFSID` is `kMambaFSID`, under their `/mnt/<volume>` path in Clarice, and reads the SMB client statistics with `Status` `kMambaCsSmbStats`: session, requests, bytes received, use of the libsmb2 block, last network error. The command contains no SMB code: everything stays in the resident extension. The driver is not closed, the extension keeps it open.

**Build.** [build-clarice-smb.sh](../../../scripts/build-clarice-smb.sh) compiles the module with the local Retro68 toolchain and the options of Clarice's modules (`-m68000 -Os`, separate sections), links it partially with libgcc, then packs it with `scripts/pack-command.py` from a Clarice checkout named by `CLARICE_DIR`, kept outside the repository. The packer checks the imports against that checkout; the module requires runtime 1.9, the one of Clarice 0.9.1.

```sh
CLARICE_DIR=/path/to/Clarice scripts/build-clarice-smb.sh
```

On the Macintosh, the module is installed from Clarice:

```sh
clarice check /tmp/smb.clx && clarice install /tmp/smb.clx smb
smb status
```

## Choices

**Going through the driver rather than linking an SMB client.** The command relays calls to the `.Mamba` driver instead of embedding libsmb2: the module stays small, only one SMB session exists on the machine, and a share mounted by the command would be the same volume as the Finder's. This choice would be reconsidered if Clarice had to work without the extension.

**Starting with a read-only command.** `smb status` only calls `Status` and `PBHGetVInfo`: it validates the build chain, the loading of the module and access to the driver without risk to a mounted volume. Connection (`kMambaCsConnect`) will follow, as an asynchronous call polled with `app_yield` so as not to freeze the terminal and to accept Command-period, and with a password read without echo from the terminal rather than as an argument.

**GPL-2.0-or-later licence.** Clarice links each module into its Core, which is GPL-2.0-only; in the FSF's reading, a module that calls its host's functions forms a single program with it, whose licences must be compatible. GPL-3.0 is not compatible with GPL-2.0-only. [smb.c](../../../src/clarice/smb.c) and [mamba_api.h](../../../src/extension/mamba_api.h) are therefore under GPL-2.0-or-later ([LICENSE-GPL-2.0](../../../LICENSE-GPL-2.0)): the module is distributed with Clarice under version 2, and `mamba_api.h` is included in the extension under version 3. The rest of Mamba stays under GPL-3.0: the module does not link with it, it talks to it through the Device Manager's `Control` and `Status` calls.

## Limits

- The module has been compiled and packed, but not yet run in Clarice, neither under Snow nor on hardware.
- Only `smb` and `smb status` exist: no connection, share listing or server discovery.
- The copy of `'vers'` at boot and `Status` code 130 have been compiled, but not yet run.
- The Clarice checkout used to build is not pinned in the repository; the packer and the import list come from the one `CLARICE_DIR` names.

## Notes

No note yet: the first trial in Clarice will be the subject of one.
