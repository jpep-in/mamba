# `smb` command for Clarice

[Français](../../fr/how-it-works/clarice.md)

[Clarice](https://github.com/ClariceFromClarisWorks/Clarice) is a Unix-like command-line environment for 68k Macintosh computers running System 6 or 7: an application that offers a POSIX shell and utilities working on HFS files through the File Manager. Mamba provides for it a prototype `smb` command, loaded as an external module, which queries the extension through its `.Mamba` driver. This page describes that prototype, developed on the `clarice` branch.

## Macintosh concepts

**Driver and `Status` calls.** An application reaches a driver installed in the unit table with `OpenDriver`, which returns its reference number, then with the Device Manager's `Control` and `Status` calls, through a parameter block whose `csCode` selects the function and whose `csParam` carries the data (Inside Macintosh, volume II, Device Manager chapter). The `.Mamba` driver and its codes are described in the [`.Mamba` driver](driver.md) page.

**Volumes of an external file system.** `PBHGetVInfo`, called with a volume index, walks the mounted volumes; the parameter block's `ioVFSID` field holds the identifier of the file system that manages the volume, 0 for HFS (Inside Macintosh, volume IV, File Manager chapter). Mamba's volumes carry `kMambaFSID`.

## Mamba's design

**CLX module.** Clarice loads each external command as a CLX module: relocatable 68000 code whose undefined symbols are resolved, at load time, among the functions the Clarice Core exports (`src/clx-imports.inc` in Clarice). The entry point is `clarice_main(argc, argv)`, and its return value becomes the shell's exit status. Toolbox calls that are inline traps, such as `PBStatusSync` and `PBHGetVInfoSync`, need no import; `OpenDriver`, a glue routine, goes through the `OPENDRIVER` export. The Core exports neither `calloc` nor `strcasecmp`: the module does without them. The code is split by group of commands: [smb.c](../../../src/clarice/smb.c) (entry point, manual page), [smb_driver.c](../../../src/clarice/smb_driver.c) (driver access, volumes), [smb_report.c](../../../src/clarice/smb_report.c) (`status`, `info`, `stats`, `trace`), [smb_session.c](../../../src/clarice/smb_session.c) (`discover`, `shares`, `mount`, `umount`, `close`, `uninstall`), [smb_saved.c](../../../src/clarice/smb_saved.c) (`servers`) and [smb_output.c](../../../src/clarice/smb_output.c) (writing, reading a line).

**`smb` command without an argument.** It says whether Mamba is installed and, through `Status` `kMambaCsVersion`, gives its version in the form `0.7.1d2 (ec5a6a5)`, then shows a manual page: name, synopsis, description, commands, exit status. If Mamba is missing, the manual page gives way to a presentation of Mamba and the link to its download page, `https://github.com/jpep-in/mamba/releases`, to be opened from a modern computer, with how to install it. A Mamba older than that code answers `statusErr`: the command then says it is installed without giving its version. The exit status is 0 if Mamba is installed, 1 otherwise, which lets a script test its presence. `smb --help` shows the manual page alone.

**`smb status` command.** It starts with the same presence and version line as `smb` alone, and returns 1 if Mamba is missing. It then lists the volumes whose `ioVFSID` is `kMambaFSID`, under their `/mnt/<volume>` path in Clarice, and reads the SMB client statistics with `Status` `kMambaCsSmbStats`: session, requests, bytes received, use of the libsmb2 block, last network error. No command contains SMB code: everything stays in the resident extension. The driver is never closed, the extension keeps it open.

**Diagnosis.** `smb stats` shows every field of `MambaSmbStats`, and `smb stats --reset` sets them back to zero through `Control` 133. `smb info` reads the session and the last file read through `Status` 131, and computes two throughputs in integers, without floating point ([smb_format.c](../../../src/clarice/smb_format.c), tested on the host): from opening to closing the file, and inside Mamba's reads only ([DV-04](../notes/dv-04-session-info-and-last-transfer.md)). `smb trace --clear` empties the log through `Control` 134. `smb trace [-n N]` reads the hook's log with `Status` `kMambaCsTraceLog` and shows its last N entries, 16 by default, from oldest to newest: sequence number, trap, the hook's answer, result, volume, reference number and name.

**Servers and shares.** `smb discover` sends `Control` `kMambaCsDiscover`: without an argument, on the subnet; with addresses, to each by mDNS and NetBIOS, or by the one protocol a `/mdns` or `/nbns` suffix names. `smb shares SERVER` lists the disk shares through `kMambaCsListShares`, then closes the session. A `SERVER` is an IPv4 address, followed by `:port` when not port 445, or a name `discover` finds, with or without `.local`. `smb servers` reads the servers the Chooser saved, the `'MbSv'` -4080 resource of the Mamba file, read-only; the command refuses if that file is open, by the Chooser for instance.

**Mounting.** `smb mount SERVER SHARE` sends `kMambaCsConnect`; without `SHARE`, the command lists the shares and asks for a number on standard input. `smb mount -s N` takes saved server N. Without `-u`, the connection is a guest one. With `-u USER`, the password is read from the first line of standard input (`--password-stdin`, like Clarice's `ftp`), never as an argument: it does not appear in the shell's history. The driver wipes the password once connected, and the command wipes its copy. `smb umount [VOLUME]` calls `UnmountVol`, because Clarice's `umount` accepts HFS volumes only. `smb close` closes a session left open without a volume, that of a share listing, and `smb uninstall` sends `kMambaCsUninstall`: the hook becomes transparent, but the driver stays in memory and refuses any connection afterwards.

**Session already open.** Mamba has a single SMB session. Before opening one, `smb shares` and `smb mount` read the statistics: a session open without a Mamba volume is that of a share listing in progress, most likely in the Chooser's dialog, and the command refuses rather than replace it. A session held by a mounted volume is refused by the driver itself (`-EISCONN`). `smb shares` closes the session it opened for the listing, and only that one.

**Durations.** Durations are shown in seconds to the tenth, and `smb discover -t` takes seconds; the driver counts in ticks, sixtieths of a second.

**User documentation.** The [command's README](../../../src/clarice/README.md) describes each subcommand with its real output, taken from one running example.

**Build.** [build-clarice-smb.sh](../../../scripts/build-clarice-smb.sh) compiles the module with the local Retro68 toolchain and the options of Clarice's modules (`-m68000 -Os`, separate sections), links it partially with libgcc, then packs it with `scripts/pack-command.py` from a Clarice checkout named by `CLARICE_DIR`, kept outside the repository. The packer checks the imports against that checkout; the module requires runtime 1.9, the one of Clarice 0.9.1.

```sh
CLARICE_DIR=/path/to/Clarice scripts/build-clarice-smb.sh
```

On the Macintosh, the module is installed from Clarice:

```sh
clarice check /tmp/smb.clx && clarice install /tmp/smb.clx smb
smb discover
stty -echo && smb mount 192.168.1.10 Public -u jean --password-stdin
```

## Choices

**Going through the driver rather than linking an SMB client.** The command relays calls to the `.Mamba` driver instead of embedding libsmb2: the module stays small, only one SMB session exists on the machine, and a share mounted by the command would be the same volume as the Finder's. This choice would be reconsidered if Clarice had to work without the extension.

**Synchronous calls.** The commands call the driver synchronously, as the Chooser does: connecting, listing shares and discovering servers freeze the terminal until they end. An asynchronous call polled with `app_yield` would let Clarice respond and accept Command-period, but the driver serves these three calls in one go, before returning; this would be reconsidered if the driver became asynchronous for the Chooser too.

**Password on standard input.** The password is never an argument: an argument stays in the shell's history and shows on screen. The `--password-stdin` convention is that of Clarice's `ftp`; `stty -echo &&` hides the input at the terminal.

**GPL-2.0-or-later licence.** Clarice links each module into its Core, which is GPL-2.0-only; in the FSF's reading, a module that calls its host's functions forms a single program with it, whose licences must be compatible. GPL-3.0 is not compatible with GPL-2.0-only. [smb.c](../../../src/clarice/smb.c) and [mamba_api.h](../../../src/extension/mamba_api.h) are therefore under GPL-2.0-or-later ([LICENSE-GPL-2.0](../../../LICENSE-GPL-2.0)): the module is distributed with Clarice under version 2, and `mamba_api.h` is included in the extension under version 3. The rest of Mamba stays under GPL-3.0: the module does not link with it, it talks to it through the Device Manager's `Control` and `Status` calls.

## Limits

- The module has been run in Clarice 0.9.1 under Snow, on a 4 MB Plus with System 6.0.8, with and without Mamba ([DV-02](../notes/dv-02-smb-command-in-clarice.md)), then against the bench's Samba server ([DV-03](../notes/dv-03-smb-commands-against-samba.md)); not on an SE/30, under other systems or on hardware.
- Not tried: `--no-reply-check`, a server name instead of an address, the subnet search on a real network, the refusal while the Chooser lists shares, a server list saved by the Chooser itself, a Mamba older than code 130.
- The terminal stays frozen during a connection, and Command-period does not interrupt it.
- Mamba mounts one share at a time; a second `smb mount` is refused.
- The Clarice checkout used to build is not pinned in the repository; the packer and the import list come from the one `CLARICE_DIR` names.

## Notes

- [DV-02 · `smb` command in Clarice, version through `Status` 130](../notes/dv-02-smb-command-in-clarice.md)
- [DV-03 · Clarice's `smb` commands against the bench's Samba server](../notes/dv-03-smb-commands-against-samba.md)
- [DV-04 · Session information and last transfer; `sysz` margin](../notes/dv-04-session-info-and-last-transfer.md)
