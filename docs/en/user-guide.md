# User guide

[Français](../fr/user-guide.md)

This guide describes how to install Mamba on a classic Macintosh, connect to a share and use the volume in the Finder. Mamba is under development: the volume is read-only. The guide describes the current state, without anticipating features to come; those are tracked in the [roadmap](roadmap.md).

> All tests have been run in emulation, under Snow. None has yet been run on a real Macintosh.

## Requirements

| Item | Configuration tried |
| --- | --- |
| Macintosh | Macintosh Plus or SE/30, 4 MB of memory |
| System | System 6.0.8; System 7.0.1 and 7.5.3 on the SE/30 ([NT-03](notes/nt-03-system-7-network.md)) |
| Network | MacTCP 2.0.6 (6.0.8 and 7.0.1) or Open Transport (7.5.3), DaynaPORT SCSI Ethernet card with the SCSI/Link 1.2.2 driver, AppleTalk over EtherTalk |
| Server | Samba 4.19: with the `vfs_fruit` module, with named streams only, or without named streams (AppleDouble `._name` files); macOS file sharing, with an account ticked in "Options…", "Windows File Sharing"; SMB dialect 2.1, NTLMv2 authentication, signing accepted |

MacTCP, or Open Transport's TCP/IP control panel, must be configured: IP address, mask and gateway. The server is designated by its IPv4 address or its `.local` name; Mamba does not resolve classic DNS names.

At startup the extension reserves part of the memory, taken from that of applications; the [Memory](how-it-works/memory.md) page gives its measurement on a 4 MB Plus.

## Installation

Mamba is distributed on an 800 KB floppy, `Mamba.dsk`, produced by the build ([build](contributing/build.md)). It contains the "Mamba" extension, the "MambaChooser" Chooser entry and a "Lisez-moi" document that repeats this installation.

1. Under System 6, drag Mamba and MambaChooser into the System Folder. Under System 7, drag them onto the System Folder icon: the Finder offers to put them in the Extensions folder, click "OK".
2. Restart.

The extension shows nothing at startup: no volume appears before connecting. The diagnostic profile, `MambaTrace.bin`, additionally mounts a "Mamba" RAM volume; it is intended for testing.

To uninstall Mamba, remove Mamba and MambaChooser from the System Folder, or from the Extensions folder under System 7, and restart.

## Connecting to a share

The connection is made in the Chooser, through the MambaChooser entry installed with the extension.

1. Open the Chooser from the Apple menu and choose the "MambaChooser" icon. Mamba then looks for the network's servers, for about two seconds: the list shows the servers already used, then those it found.
2. Choose a server in the list and click "Connect". For a server missing from the list, click "New…".
3. In the dialog, the address of a server found is already filled in. Otherwise, give its IPv4 address or its `.local` name (`john-mbpro.local`), followed by `:port` if needed (445 by default). Give the user and the password, then click "Connect". If the server offers several shares, Mamba presents their list: choose the share and click "Connect". If it offers only one, it is mounted directly.

To remove a server from the Chooser's list, choose it, click "Connect", then "Forget".

The cursor shows a watch during the connection, which takes about 30 seconds on a Plus. The volume's icon then appears on the desktop, and the server is added to the Chooser's list. The password is never saved: it is asked for at each connection, and the extension wipes it from its memory as soon as the connection is established.

On failure, an alert gives the reason: extension missing, name or password refused, server unreachable with the MacTCP error, MacTCP without room in the system heap, or volume not mounted. The dialog then opens again with the server and the user: only the password needs typing again.

## Using the volume in the Finder

The volume bears the share's name and a network disk icon. It is locked: the window shows a padlock, and no file can be created, modified or deleted.

- **Windows.** The volume's windows open as a list sorted by name. The "View" menu can switch to icons, but that choice is not kept: the volume is locked.
- **Opening documents.** Double-clicking opens a document with its application. The type and creator come from the server when it keeps them; otherwise Mamba deduces them from the name's extension (`.txt` → TeachText, `.sit` → StuffIt…). An application usually warns that the document is locked, then opens it read-only. An application stored on the share can also be launched by a double-click.
- **Resource forks.** Macintosh applications and documents copied to the share from a modern Mac keep their resource fork, if the server keeps it.
- **Names.** Every file appears. A `:` in the server-side name is shown as `/`. A name that is too long, has characters absent from MacRoman or equals another one up to case is shortened and followed by `#` and a number specific to the file, for example `Un nom de fichier v#DF748D9.txt`.
- **Text files.** Mamba does not convert line ends. A text file coming from a modern system is shown on a single line in TeachText, which is also limited to 32 KB of text.
- **Large folders.** A folder of several hundred files opens normally; Mamba reads again, when needed, the files it forgot to make room.
- **Capacity shown.** The volume's size and free space do not reflect the server's capacity.

## Disconnecting

Drag the volume's icon to the Trash. The volume disappears from the desktop, the session is closed and the memory reserved for the SMB client is given back to the system heap. Unmounting is refused while a file on the volume is open.

To connect again, choose the server in the Chooser's list and click "Connect".

## Problems

| Symptom | Probable cause | Remedy |
| --- | --- | --- |
| "The server could not be reached" | Server stopped, wrong address or port, MacTCP misconfigured | Check the server's address and port, then the gateway in the MacTCP control panel |
| "The server refused the user name or the password" | Unknown account or wrong password; on a Mac server, account not ticked for Windows file sharing | Check the account and the password |
| I/O error when opening a file, while the volume is still shown | Connection lost (server stopped, cable unplugged) | Drag the volume to the Trash, then connect again |
| A wait of several seconds, then an error | The server no longer answers; Mamba waits for its reply during a bounded delay before declaring the connection lost | Same remedy |
| Connection refused for lack of memory | The system heap no longer has room to reserve the SMB client's memory | Restart |

## Current limits

- Read-only.
- A single share, named `temoin`, and a connection through the test application.
- Only a Samba server has been tried.
- No automatic reconnection after a network loss.
- During a request to the server, the application that issued it waits for the reply and does not respond; other volumes wait as well.
