# Chooser

[Français](../../fr/how-it-works/chooser.md)

The Chooser is the desk accessory through which a Macintosh user chooses a printer or an AppleShare server. Mamba adds an entry to it to choose an SMB server and mount a share, without MambaTest or settings files. This page describes the contract of a Chooser entry and the state of Mamba's, at the experiment stage.

## Macintosh concepts

**Device file.** Each Chooser entry is a resource file in the System Folder, or in the Extensions folder under System 7. A file of type `RDEV` designates a device other than a printer. The Chooser shows the icon of its bundle, titles the list with the `STR ` -4091 resource and names its buttons with `STR ` -4093 and -4092 (Inside Macintosh IV-216, V-430).

**Device package.** The entry's code is the `PACK` -4096 resource. A 16-byte header precedes it: a branch to offset `$10`, the device number, `'PACK'`, `$F000`, a version and flags. The flags declare the messages the package accepts and the buttons it uses (IV-217).

**Messages.** The Chooser calls the package as a Pascal function, with a message: `fillList` to fill the List Manager list, `getSel` to mark the current choices in it, `select` and `deselect` when the user chooses a row, `button` for a click on a button, `terminate` when the user leaves the entry or closes the Chooser (IV-217 to IV-219).

**Data.** The package has no global variables. It keeps its data in columns of the list or in a resource of its own file, which is the current resource file during the call; Inside Macintosh recommends recording the user's choices there (IV-221).

## Mamba's design

The "Mamba" entry is built in [chooser.c](../../../src/chooser/chooser.c) and [mamba_chooser.r](../../../src/chooser/mamba_chooser.r): an `RDEV` file with creator `Mmbc`, with the Mamba volume icon. Its package is a Retro68 flat code resource; the header is placed in the `.rsrcheader` section, which Retro68's link script puts at the start of the resource, ahead of the entry trampoline.

At the current stage, the package places one fixed row in the list and enables a "Connect" button, with no effect other than a beep. It records every message received in the `'MbLg'` -4080 resource of its file, to check the sequence of calls after a test.

## Choices

**An `RDEV` entry rather than a connection application.** It is the mechanism AppleShare and printers use, known to users, and the same file works under System 6.0.8 and 7.0.1 ([CH-01](../notes/ch-01-chooser-device-package.md)). To be reconsidered if the connection dialog or the connection time turn out to be incompatible with the Chooser's calling context.

**SMB client outside the package.** The package does not contain libsmb2: it will pass the connection request to the `.Mamba` driver, whose `Control` 129 already connects and mounts the volume. The Chooser code stays small and is loaded only while it is in use.

## Limits

- The entry is only an experiment: no saved servers, no connection dialog, no call to the driver.
- Tried in emulation on Plus and SE/30 under 6.0.8 and on Plus under 7.0.1; not yet under 6.0.7 nor on hardware.
- A connection takes about 30 seconds on a Plus; the Chooser will stay blocked during that time as long as it is synchronous.

## Notes

- [CH-01 · Chooser entry: contract and minimal experiment](../notes/ch-01-chooser-device-package.md)
