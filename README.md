# Mamba

[Français](README.fr.md)

![Mamba icon](assets/icon/mamba.svg)

Mamba is a native SMB2/3 client for the classic Macintosh. This System 6 extension mounts an SMB file share as a Finder volume: the share appears on the desktop next to the startup disk, and applications open its documents through ordinary File Manager calls. The Macintosh talks to the server directly, over MacTCP, with no gateway or translation server.

Targets: Macintosh Plus (68000, 8 MHz) and SE/30, under **System 6.0.8**. System 7 comes later.

## Status

Mamba is under development. The results below were obtained **in emulation** (Snow, Plus and SE/30, 4 MB); no test has been run on hardware yet.

- A Samba share mounts as a **read-only volume**. The Finder opens its folders, and TeachText reads a document from it.
- Finder Info (type, creator) and resource forks are read from the server, as macOS stores them on Samba (`vfs_fruit`).
- Network loss, unmounting and memory release are handled. The memory cost for applications is measured and described in the [Memory](docs/en/how-it-works/memory.md) page.
- There is no Chooser module yet: the connection is made by the test application.

Milestones and evidence: [roadmap](docs/en/roadmap.md).

## How it works

At startup, the `Mamba` INIT stays in the system heap and installs three things: a drive in the drive queue, a `.Mamba` driver, and a hook on `ToExtFS`, the File Manager's entry for external file systems. When the File Manager gets a request for the Mamba volume, the hook answers it. It runs libsmb2 on a private stack, inside a block reserved in the system heap, over an asynchronous MacTCP stream. Requests for other volumes are passed on to the next handler, so AppleShare keeps working.

## Repository

| Path | Content |
| --- | --- |
| `src/extension/` | The INIT: installation, hook, driver, RAM volume (diagnostic) and SMB volume |
| `src/net/`, `src/memory/` | MacTCP transport and sockets for libsmb2; the libsmb2 block |
| `src/test_app/` | MambaTest, the diagnostic application of the test bench |
| `external/libsmb2`, `patches/` | libsmb2 as a pinned submodule, and its patches |
| `scripts/`, `tools/snow-runner/` | Test bench under the Snow emulator |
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

This produces `build/retro68/Mamba.bin` (the extension, production profile) and `MambaTrace.bin` (diagnostic profile, with a RAM volume and a large trace log). It also produces `MambaTest.bin`, the test application. The `.bin` files are MacBinary. Copy the extension into the System Folder and restart.

To run the tests under emulation, see the [test bench](docs/en/contributing/test-bench.md) (ROMs and System images are not provided). Installing and using the extension are described in the [user guide](docs/en/user-guide.md).

## Documentation

The [documentation index](docs/en/README.md) presents the user guide, how Mamba works, and the System 6 mechanisms it relies on.

## License

GPL-3.0-or-later, see [LICENSE](LICENSE). libsmb2 is under LGPL-2.1 (see its `COPYING`).
