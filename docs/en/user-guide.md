# User guide

[Français](../fr/user-guide.md)

This guide describes how to install Mamba on a classic Macintosh, connect to a share and use the volume in the Finder. Mamba is under development: the volume is read-only. The guide describes the current state, without anticipating features to come; those are tracked in the [roadmap](roadmap.md).

> Most tests have been run in emulation, under Snow. The first tests on a real Macintosh, a Plus under System 6.0.8 and an SE/30 under System 6.0.7, with a BlueSCSI as a Wi-Fi DaynaPORT, are described in [CH-05](notes/ch-05-broadcast-discovery-and-dialog.md): on the SE/30, the server search, the connection, the mount and the copy of a large file succeeded.

## Requirements

| Item | Configuration tried |
| --- | --- |
| Macintosh | Macintosh Plus or SE/30, 4 MB of memory |
| System | System 6.0.8; System 6.0.7 on the real SE/30; System 7.0.1 and 7.5.3 on the SE/30 ([NT-03](notes/nt-03-system-7-network.md)) |
| Network | MacTCP 2.0.6 (6.0.8 and 7.0.1) or Open Transport (7.5.3), DaynaPORT SCSI Ethernet card with the SCSI/Link 1.2.2 driver, AppleTalk over EtherTalk: emulated by Snow and, on hardware, by a BlueSCSI v2 over Wi-Fi. Native Ethernet cards not tried |
| Server | Samba 4.19: with the `vfs_fruit` module, with named streams only, or without named streams (AppleDouble `._name` files); macOS file sharing, with an account ticked in "Options…", "Windows File Sharing"; SMB dialect 2.1, NTLMv2 authentication, signing accepted |

MacTCP, or Open Transport's TCP/IP control panel, must be configured: IP address, mask and gateway. The server is designated by its IPv4 address or its `.local` name; Mamba does not resolve classic DNS names.

At startup the extension reserves part of the memory, taken from that of applications; the [Memory](how-it-works/memory.md) page gives its measurement on a 4 MB Plus.

## Installation

Mamba is distributed in two ways, both produced by the build ([build](contributing/build.md)) and published on the repository's [Releases](https://github.com/jpep-in/mamba/releases) page:

- **the full installer**, the "Mamba Installer" disk for a BlueSCSI: the simplest way, which also installs what the network needs. It holds Apple's two Network Software Installers, as they are, each in its folder: "NSI 1.4.5 for System 6" and "NSI 1.5.1 for System 7";
- **the 800 KB floppy `Mamba.dsk`**, which contains the "Mamba" file alone, holding the extension and its Chooser entry ([CH-06](notes/ch-06-single-file.md)), and a "Lisez-moi" document that repeats this installation. It suits a Macintosh whose network already works.

### With the full installer

1. Launch Installer at the root of the "Mamba Installer" disk, then click "Continue" on the splash screen.

   ![The installer's splash screen: the two installations, then what System 6 and System 7 need](../images/installer-splash.png)

2. Easy Install offers the "Mamba for BlueSCSI Wi-Fi" bundle: Mamba, MacTCP, EtherTalk Phase 2, the Ethernet Driver Shell, the DaynaPORT SCSI/Link driver and the Wi-Fi DA desk accessory. Choose the disk with "Switch Disk", then click "Install".

   ![Easy Install on a disk with Open Transport: MacTCP, EtherTalk and the shell are not installed](../images/installer-easy-install.png)

3. Restart, then set MacTCP up ([Setting MacTCP](#setting-mactcp)).

An item is installed only where it is missing or older; with Open Transport, MacTCP, EtherTalk and the shell are not installed. Custom Install offers "Mamba for other Ethernet cards" (Mamba, MacTCP and EtherTalk), for an Ethernet card whose driver is already installed, or each item alone.

**Under System 6, without AppleTalk 58**, the installer shows a message and dims "Install". Then open the "NSI 1.4.5 for System 6" folder, launch its Installer, click "OK", choose the disk with "Switch Disk", click "Install" and restart; then launch Mamba's installer again.

**Under System 7.0 to 7.5.2, without Open Transport**, the Installer in the "NSI 1.5.1 for System 7" folder updates AppleTalk to 58.1.5: it is recommended, not required, before or after Mamba. Every System 7 already holds a suitable AppleTalk ([NT-07](notes/nt-07-appletalk-and-mactcp-versions.md)).

### From the floppy

1. Under System 6, drag Mamba into the System Folder. Under System 7, drag it onto the System Folder icon: the Finder offers to put it in the Extensions folder, click "OK".
2. Restart.

The full installer was only tried in emulation ([NT-06](notes/nt-06-installing-the-network-stack.md)).

The extension shows nothing at startup: no volume appears before connecting. The diagnostic profile, `MambaTrace.bin`, additionally mounts a "Mamba" RAM volume; it is intended for testing.

To uninstall Mamba, remove the Mamba file from the System Folder, or from the Extensions folder under System 7, and restart. The installed version shows in the Finder's "Get Info", and in the bottom right corner of Mamba's dialogs.

## Preparing the network

Mamba only uses MacTCP, or Open Transport under System 7.5.3, which must already work with an Ethernet interface. Any interface whose driver MacTCP knows should do: native card (NuBus, SE/30 PDS), SCSI Ethernet card, or SCSI card emulated by a BlueSCSI. Only the DaynaPORT SCSI card has been tried, emulated by Snow and, on hardware, by a BlueSCSI v2 over Wi-Fi; no native card has been.

### Native Ethernet card

Install the driver supplied by the card's maker, following its documentation, then set MacTCP ([Setting MacTCP](#setting-mactcp)). Nothing is specific to Mamba.

### DaynaPORT SCSI card, real or emulated

Mamba's full installer ([Installation](#installation)) installs the DaynaPORT driver, Apple's Ethernet shell, EtherTalk Phase 2 and MacTCP. Under System 6, MacTCP only reaches Ethernet with AppleTalk 58 and EtherTalk Phase 2 ([NT-04](notes/nt-04-mactcp-ethernet-on-system-6.md)): AppleTalk 58 is installed first, with Network Software Installer 1.4.5, supplied on the disk of Mamba's installer.

Dayna's Installer from the "DaynaPORT 7.5.3" archive also does. It looks for its files on a volume named exactly "DaynaPORT Installer": copy the folder's contents to the root of a disk or floppy of that name, launch the Installer, choose "Customize" then "DaynaPORT SCSI/Link".

### BlueSCSI v2 over Wi-Fi

A BlueSCSI v2 with a Pico W presents a DaynaPORT SCSI card linked over Wi-Fi ([BlueSCSI documentation](https://bluescsi.com/docs/WiFi-DaynaPORT)). Besides the DaynaPORT driver above, it needs:

- at the root of its SD card, an empty `NE4.hda` file, which creates the network card at SCSI ID 4, which must be free;
- in `bluescsi.ini`, `[SCSI]` section, the Wi-Fi network: `WiFiSSID=` and `WiFiPassword=`. The Pico W only knows the 2.4 GHz band. The network can also be chosen in the Wi-Fi DA desk accessory, but the connection proved less steady that way than with the `bluescsi.ini` file.

### Setting MacTCP

MacTCP goes at the root of the System Folder under System 6, in Control Panels under System 7. In its control panel, select the Ethernet interface's icon, which must appear in black: "Ethernet Built-In" for a DaynaPORT card. Through "More…", choose "Manually" and give the mask and the gateway; then type the Macintosh's IP address. Restart: MacTCP only takes its settings at startup.

With the BlueSCSI, the "Ethernet Built-In" icon does not always appear when the control panel opens; closing and reopening it brings it back. The saved choice stays valid.

## Connecting to a share

The connection is made in the Chooser, through the Mamba entry.

1. Open the Chooser from the Apple menu and choose the "Mamba" icon. Mamba then looks for the network's servers, for about two seconds: the list shows the servers already used, then those it found. The servers found are those of the same subnet that announce themselves through Bonjour (Macs, NAS devices, Linux with Avahi) or NetBIOS (Samba with `nmbd`).
2. Choose a server in the list and click "Connect". For a server missing from the list, click "Other…".

   ![The Chooser with the Mamba entry and a saved server; the "temoin" volume is mounted on the desktop](../images/chooser-servers.png)
3. In the dialog, the address of a server found is already filled in. Otherwise, give its IPv4 address or its `.local` name (`macbook-01.local`), followed by `:port` if needed (445 by default). Give the user and the password, then click "Connect". Mamba presents the list of the server's shares: choose the share and click "Connect".

   ![Connection dialog: server, user and password; Mamba icon at the top left, version at the bottom right](../images/connection-registered.png)

   ![Share choice, with the "Speed over safety" box](../images/share-choice.png)

**Speed over safety (trusted network).** This box of the share choice speeds up reading from a server that requires signing, such as a Mac, by no longer checking the signature of its replies. A machine on the same network able to modify the traffic could then alter the files read without Mamba noticing: tick it only on a trusted network. It applies to that mount only ([SM-13](notes/sm-13-unchecked-replies.md)).

To remove a server from the Chooser's list, choose it, click "Connect", then "Forget".

The cursor shows a watch during the connection, which takes about 30 seconds on a Plus. The volume's icon then appears on the desktop, and the server is added to the Chooser's list. The password is never saved: it is asked for at each connection, and the extension wipes it from its memory as soon as the connection is established.

![Error message for a refused password, with Mamba's version at the bottom left](../images/error-login-refused.png)

On failure, a message gives the reason: extension missing, name or password refused, server unreachable with the MacTCP error, MacTCP without room in the system heap, or volume not mounted. The dialog then opens again with the server and the user: only the password needs typing again.

## Using the volume in the Finder

The volume bears the share's name and a network disk icon. It is locked: the window shows a padlock, and no file can be created, modified or deleted.

- **Windows.** The volume's windows open as a list sorted by name. The "View" menu can switch to icons, but that choice is not kept: the volume is locked.
- **Opening documents.** Double-clicking opens a document with its application. The type and creator come from the server when it keeps them; otherwise Mamba deduces them from the name's extension (`.txt` → TeachText, `.sit` → StuffIt…). An application usually warns that the document is locked, then opens it read-only. An application stored on the share can also be launched by a double-click.
- **Resource forks.** Macintosh applications and documents copied to the share from a modern Mac keep their resource fork, if the server keeps it.
- **Names.** Every file appears. A `:` in the server-side name is shown as `/`. A name that is too long, has characters absent from MacRoman or equals another one up to case is shortened and followed by `#` and a number specific to the file, for example `Un nom de fichier v#DF748D9.txt`.
- **Text files.** Mamba does not convert line ends. A text file coming from a modern system is shown on a single line in TeachText, which is also limited to 32 KB of text.
- **Large folders.** A folder of several hundred files opens normally; Mamba reads again, when needed, the files it forgot to make room.
- **Capacity shown.** The volume's size and free space do not reflect the server's capacity.
- **Throughput.** On an SE/30 linked through a BlueSCSI over Wi-Fi, a copy to the local disk proceeds at a few tens of kilobytes per second: allow half an hour for a few tens of megabytes ([CH-05](notes/ch-05-broadcast-discovery-and-dialog.md)). With a native Ethernet card, the throughput is not measured.

## Disconnecting

Drag the volume's icon to the Trash. The volume disappears from the desktop, the session is closed and the memory reserved for the SMB client is given back to the system heap. Unmounting is refused while a file on the volume is open.

To connect again, choose the server in the Chooser's list and click "Connect".

## Problems

| Symptom | Probable cause | Remedy |
| --- | --- | --- |
| "The server could not be reached" | Server stopped, wrong address or port, MacTCP misconfigured | Check the server's address and port, then the gateway in the MacTCP control panel |
| "MacTCP has no room in the system heap" (MacTCP -108) | At its first opening, MacTCP does not find enough room in the system heap; observed on a Plus | Restart and connect before opening other applications; or open MacTCP right at startup, for example with MacTCP Ping |
| Empty Chooser list | No server answers the search: network not linked (Ethernet interface not selected in MacTCP, cable unplugged, BlueSCSI Wi-Fi disconnected), or a server that announces itself neither through Bonjour nor NetBIOS | Check MacTCP and the link; otherwise, "Other…" and the server's address |
| MacTCP only offers LocalTalk | Card driver missing, or card not found at startup; with a BlueSCSI, `NE4.hda` missing or SCSI ID already taken | See [Preparing the network](#preparing-the-network) |
| "The server refused the user name or the password" | Unknown account or wrong password; on a Mac server, account not ticked for Windows file sharing | Check the account and the password |
| "The folder/disk … couldn't be opened (access privileges error)", or, when copying a file under System 7, "You do not have enough access privileges" | The account may not read this folder or file on the server: on a Mac server, an item only its owner may read (permissions `600` or `700`). The access given to the shared folder does not extend by itself to the items it contains. The alert is the Finder's | On the Mac server: "Get Info" on the shared folder, account as read only, then "Apply to enclosed items" ([SM-12](notes/sm-12-denied-folders.md)) |
| I/O error when opening a file, while the volume is still shown | Connection lost (server stopped, cable unplugged) | Drag the volume to the Trash, then connect again |
| A wait of several seconds, then an error | The server no longer answers; Mamba waits for its reply during a bounded delay before declaring the connection lost | Same remedy |
| Connection refused for lack of memory | The system heap no longer has room to reserve the SMB client's memory | Restart |

## Current limits

- Read-only.
- A single Mamba volume mounted at a time.
- Servers tried: Samba and macOS file sharing; neither Windows nor a NAS.
- Modest throughput; the search by broadcast and the new dialog have only been tried on the real SE/30.
- No automatic reconnection after a network loss.
- During a request to the server, the application that issued it waits for the reply and does not respond; other volumes wait as well.
