# User guide

[Français](../fr/user-guide.md)

This guide describes how to install Mamba on a classic Macintosh, connect to a share and use the volume in the Finder. Mamba is under development: connecting still goes through the MambaTest test application, and the volume is read-only. The guide describes the current state, without anticipating features to come; those are tracked in the [roadmap](roadmap.md).

> All tests have been run in emulation, under Snow. None has yet been run on a real Macintosh.

## Requirements

| Item | Configuration tried |
| --- | --- |
| Macintosh | Macintosh Plus or SE/30, 4 MB of memory |
| System | System 6.0.8 |
| Network | MacTCP 2.0.6, DaynaPORT SCSI Ethernet card with the SCSI/Link 1.2.2 driver, AppleTalk over EtherTalk |
| Server | Samba 4.19: with the `vfs_fruit` module, with named streams only, or without named streams (AppleDouble `._name` files); macOS file sharing, with an account ticked in "Options…", "Windows File Sharing"; SMB dialect 2.1, NTLMv2 authentication, signing accepted |

MacTCP must be configured in its control panel: IP address, mask and gateway. The server must be reachable by its IPv4 address; Mamba does not resolve names.

At startup the extension reserves part of the memory, taken from that of applications; the [Memory](how-it-works/memory.md) page gives its measurement on a 4 MB Plus.

## Installation

1. Decode the `Mamba.bin` file (MacBinary) produced by the build, so as to obtain the "Mamba" extension, of type `INIT`.
2. Place the extension in the System Folder.
3. Restart.

The extension shows nothing at startup: no volume appears before connecting. The diagnostic profile, `MambaTrace.bin`, additionally mounts a "Mamba" RAM volume; it is intended for testing.

To uninstall Mamba, remove the extension from the System Folder and restart.

## Connecting to a share

Mamba has no Chooser module yet. The connection is made by the MambaTest application, in connect mode, from three text files placed in the System Folder:

| File | Content |
| --- | --- |
| "Mamba Host" | One line: the server's IPv4 address, a port not used here, then the SMB port. Example: `192.168.1.10 7777 445` |
| "Mamba Account" | Two lines: user name, then password |
| "Mamba Connect" | Empty file; its presence turns MambaTest into a mere connection tool |

Double-clicking MambaTest connects the extension to the share named `temoin` on the server, mounts the volume, then returns to the Finder; the volume's icon appears on the desktop.

> The "Mamba Account" file holds the password in clear text. This mode is reserved for testing, with an account of no value. The extension wipes the password from its memory as soon as the connection is established.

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

To connect again, launch MambaTest in connect mode again.

## Problems

| Symptom | Probable cause | Remedy |
| --- | --- | --- |
| No volume appears after launching MambaTest | Server unreachable, wrong port, account refused, MacTCP misconfigured | Check the address and port in "Mamba Host", the account in "Mamba Account", the gateway in the MacTCP control panel |
| I/O error when opening a file, while the volume is still shown | Connection lost (server stopped, cable unplugged) | Drag the volume to the Trash, then connect again |
| A wait of several seconds, then an error | The server no longer answers; Mamba waits for its reply during a bounded delay before declaring the connection lost | Same remedy |
| Connection refused for lack of memory | The system heap no longer has room to reserve the SMB client's memory | Restart |

## Current limits

- Read-only.
- A single share, named `temoin`, and a connection through the test application.
- Only a Samba server has been tried.
- No automatic reconnection after a network loss.
- During a request to the server, the application that issued it waits for the reply and does not respond; other volumes wait as well.
