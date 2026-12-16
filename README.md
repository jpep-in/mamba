# Mamba

[Français](README.fr.md)

![Mamba icon](assets/icon/mamba.svg)

Mamba is a native SMB2/3 client for the classic Macintosh. This System 6 extension mounts an SMB file share as a Finder volume: the share appears on the desktop next to the startup disk, and applications open its documents through ordinary File Manager calls. The Macintosh talks to the server directly, over MacTCP, with no gateway or translation server.

Mamba is built on [libsmb2](https://github.com/sahlberg/libsmb2), Ronnie Sahlberg's SMB2/3 client library, which implements the protocol: negotiation, NTLMv2 authentication, signing, and every request to the server go through it. Mamba compiles it for the 68000 with four small patches ([patches/libsmb2](patches/libsmb2)), gives it a MacTCP transport and its memory, and turns its replies into a Finder volume.

Targets: Macintosh Plus (68000, 8 MHz) and Mac SE/30, under **System 6.0.8**; System 6.0.7 and 7.0.1 serve as controls, and System 7.5.3 is tried with Open Transport.

## Why Mamba

Your classic Macintosh opens the shared folders of today's Mac, as one more disk on its desktop, with no gateway, no AppleTalk, through an ordinary internet box.

- **A floppy in a few seconds.** Tested in real conditions on a Mac SE/30 linked over Wi-Fi by a BlueSCSI emulating a DaynaPORT card: the content of a 1.4 MB floppy arrives in about 12 seconds, about 115 KB/s, while Fetch tops out at 88 KB/s over FTP on the same machine ([SM-13](docs/en/notes/sm-13-unchecked-replies.md)). That throughput is a trusted network's, with "Speed over safety" ticked.
- **Macs of the 80s and 90s meet today's.** macOS 15 file sharing and Samba are tried, in emulation as on the real Mac SE/30.
- **Where AppleTalk no longer goes.** Today's internet boxes and Wi-Fi access points do not always carry AppleTalk: on the bench network, AppleShare never saw its server through the box ([BN-04](docs/en/notes/bn-04-appleshare-comparison.md)). Mamba only needs TCP/IP.
- **Nothing to install on the server.** Mamba speaks SMB directly: no Netatalk, no Raspberry Pi gateway. A Mac's file sharing or a Samba server is enough.
- **Like AppleShare.** The Chooser looks for servers, asks for the user and the password, and the share appears on the desktop. Types, creators and resource forks are preserved: period applications open their documents.
- **One file, one floppy.** `Mamba.dsk` holds the "Mamba" file: drag it into the System Folder and restart.

The volume is read-only for now; on a Mac Plus, the throughput is limited far more by the processor.

## User guide

Mamba comes on a floppy disk, `Mamba.dsk`, downloaded from the [releases](https://github.com/jpep-in/mamba/releases) ([release notes](docs/en/release-notes.md)), holding the "Mamba" file: the extension and its Chooser entry. It needs MacTCP, or Open Transport under System 7.5, already working with an Ethernet card. For a BlueSCSI over Wi-Fi, a full installer also installs MacTCP, EtherTalk, the DaynaPORT driver and the Wi-Fi desk accessory, with Apple's Network Software Installers on the same disk ([guide](docs/en/user-guide.md#with-the-full-installer)). Once installed, connecting happens in the Chooser: choose "Mamba", a server, then a share, which appears on the desktop like a disk. The floppy and the full installer are published on the [Releases](https://github.com/jpep-in/mamba/releases) page.

![The System 6 Chooser with the Mamba entry and a saved server; the "temoin" share is mounted on the desktop](docs/images/chooser-servers.png)

The [user guide](docs/en/user-guide.md) describes the requirements, network preparation, installation, connecting, using the volume in the Finder and troubleshooting.

## Status

Mamba is under development. The volume is **read-only**. Most results come from emulation (Snow, Mac Plus and Mac SE/30); the first hardware tests were run on a real Mac SE/30 with a BlueSCSI as a Wi-Fi DaynaPORT.

- An SMB share, from Samba or macOS file sharing, mounts from the Chooser as a Finder volume. The Finder opens its folders, and applications read their documents from it.
- The Chooser entry looks for the network's servers (Bonjour, NetBIOS), keeps the servers already used and presents the shares.
- Finder Info (type, creator) and resource forks are read from the server, stored by `vfs_fruit`, in named streams or in AppleDouble files.
- Network loss, unmounting and memory release are handled. The memory cost is described in the [Memory](docs/en/how-it-works/memory.md) page.
- On a real Mac SE/30, server search, connection, mount and the copy of a large file succeeded ([CH-05](docs/en/notes/ch-05-broadcast-discovery-and-dialog.md)). Mamba also works on a real Mac Plus, where the throughput is limited far more by the processor.
- Still to do, among others: writing, and a run against a NAS.

Milestones and evidence: [roadmap](docs/en/roadmap.md).

## Technical design

The "Mamba" file is an `RDEV` file: it carries the INIT, loaded at startup, and the code of the Chooser entry. At startup, the INIT stays in the system heap and installs three things: a drive in the drive queue, a `.Mamba` driver, and a hook on `ToExtFS`, the File Manager's entry for external file systems. The Chooser entry asks the driver for the connection. When the File Manager then gets a request for the Mamba volume, the hook answers it: it runs libsmb2 on a private stack, inside a block reserved in the system heap, over an asynchronous MacTCP stream. Requests for other volumes are passed on to the next handler, so AppleShare keeps working.

## Repository

| Path | Content |
| --- | --- |
| `src/extension/` | The INIT: installation, hook, driver, RAM volume (diagnostic) and SMB volume |
| `src/net/`, `src/memory/` | MacTCP transport and sockets for libsmb2; the libsmb2 block |
| `src/test_app/` | MambaTest, the diagnostic application of the test bench |
| `external/libsmb2`, `patches/` | libsmb2 as a pinned submodule, and its patches |
| `scripts/`, `tools/snow-runner/` | Test bench under the Snow emulator; witness Samba (`scripts/samba/`) and AppleShare comparison server (`scripts/netatalk/`) |
| `installer/` | Description of the full installer, its splash screens, Read Me and build scripts |
| `tests/host/` | Pure tests on the host |
| [assets/](assets/README.md) | Adopted volume and extension icons, pixel sources, builder and exports |
| `docs/` | Documentation, [English](docs/en/README.md) and [French](docs/fr/README.md) |

## Building

You need the [Retro68](https://github.com/autc04/Retro68) toolchain, CMake and Ninja. Create a local `CMakeUserPresets.json` (not tracked) that points at your toolchain:

```json
{
  "version": 3,
  "configurePresets": [{
    "name": "retro68-local",
    "inherits": "retro68",
    "cacheVariables": {
      "CMAKE_TOOLCHAIN_FILE": "/path/to/Retro68-build/toolchain/m68k-apple-macos/cmake/retro68.toolchain.cmake"
    }
  }]
}
```

Then:

```bash
git submodule update --init
```

```bash
cmake --preset retro68-local
```

```bash
cmake --build build/retro68
```

This produces `build/retro68/Mamba.bin` (the extension, production profile) and `MambaTrace.bin` (diagnostic profile, with a RAM volume and a large trace log). It also produces `MambaTest.bin`, the test application. The `.bin` files are MacBinary. Copy the extension into the System Folder and restart; the build also produces the distribution floppy, `Mamba.dsk`.

To run the tests under emulation, see the [test bench](docs/en/contributing/test-bench.md) (ROMs and System images are not provided).

## Developer documentation

For curious developers and future contributors, the [documentation index](docs/en/README.md) presents Mamba's technical design, component by component, with the System 6 mechanisms it relies on, then building, the test bench and the measurement notes.

## License

GPL-3.0-or-later, see [LICENSE](LICENSE). The driver interface ([mamba_api.h](src/extension/mamba_api.h)) and the command for Clarice ([src/clarice](src/clarice)) are under GPL-2.0-or-later ([LICENSE-GPL-2.0](LICENSE-GPL-2.0)). [libsmb2](https://github.com/sahlberg/libsmb2) is under LGPL-2.1 (see its `COPYING`).
