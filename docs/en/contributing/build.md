# Building

[Français](../../fr/contributing/build.md)

This page describes the tools needed, the project configuration, the targets produced and the host tests.

## Tools

| Item | Version used |
| --- | --- |
| [Retro68](https://github.com/autc04/Retro68) toolchain | GCC 12.2.0, checkout `83b9c8d2c5`, with the hfsutils (`hmount`, `hcopy`, `hls`…) in `toolchain/bin` |
| CMake and Ninja | CMake 4.3.3, Ninja 1.13.1 |
| Host compiler, for the tests | Apple clang 17.0.0 |

The toolchain does not provide `MacTCP.h`; Mamba declares what it uses of MacTCP itself (see [Transport](../how-it-works/transport.md)).

## Configuration

The shared `retro68` preset of `CMakePresets.json` sets the generator and the build directory. The toolchain path is specific to the workstation: it goes into an untracked `CMakeUserPresets.json`, which inherits from the shared preset.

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

```bash
git submodule update --init
```

```bash
cmake --preset retro68-local
```

```bash
cmake --build build/retro68
```

## Targets

| Target | Product | Content |
| --- | --- | --- |
| `Mamba_RDEV` | `build/retro68/Mamba.bin` | The delivered "Mamba" file: one `RDEV` file holding the Chooser entry and the production extension ([CH-06](../notes/ch-06-single-file.md)) |
| `MambaInit` | `build/retro68/MambaInit.bin` | Extension alone, production profile (`MAMBA_PRODUCTION`), copied into `Mamba.bin` |
| `MambaTrace` | `build/retro68/MambaTrace.bin` | Extension, diagnostic profile: RAM volume, large trace log |
| `MambaTest` | `build/retro68/MambaTest.bin`, `.dsk` | The bench's diagnostic application |
| `MambaChooser_RDEV` | `build/retro68/MambaChooser.bin` | Chooser entry alone, `RDEV` file, for the bench with `MambaTrace` |
| `MambaDisk` | `build/retro68/Mamba.dsk` | 800 KB distribution floppy: "Mamba" file and "Lisez-moi" document |
| `smb2mac` | static library | libsmb2 compiled for the 68000 |

The `.bin` files are in MacBinary format: they keep both forks, the type and the creator. The extensions are flat code resources (`--mac-flat`) turned into an `INIT` by Rez; the file [mamba_init.r](../../../src/extension/mamba_init.r) adds the profile's `sysz` resource. The version comes from `set(MAMBA_VERSION x.y.z)` in `CMakeLists.txt`. At each build, [make-version.py](../../../scripts/make-version.py) derives from it the `'vers'` 1 resource of the extension and of the Chooser entry, which the Finder's "Get Info" shows, and the disk's long version: `0.7.0 (ec5a6a5), © 2026 Jonathan Pepin, GPL-3.0`, where `d3` counts the commits since `MAMBA_VERSION` last changed. The numbering rule is in [.claude/rules/versioning.md](../../../.claude/rules/versioning.md).

The CMake option `MAMBA_GUEST_LOGIN`, off by default (`-DMAMBA_GUEST_LOGIN=ON` at configuration), adds the guest login to the Chooser dialog and to the driver ([CH-07](../notes/ch-07-guest-login.md)).

The distribution floppy is produced by [make-disk.py](../../../scripts/make-disk.py) with the hfsutils of the Retro68 toolchain. The "Lisez-moi", written in [src/disk/Lisez-moi.txt](../../../src/disk/Lisez-moi.txt), is converted there to MacRoman with CR line endings, of type `TEXT` and creator `ttxt`: TeachText or SimpleText opens it. Its version is what `git describe` returns at build time. The sources of `src/extension/` and `src/test_app/` are found by pattern: an added file requires running the CMake configuration again.

## Full installer

The full installer is an optional CMake target, built by the `add_installer()` function of retro68_makeinstaller: it depends on tools and files that are not in the repository.

- **Tools.** InstallerScript and MakeInstaller, built in the build folder of [retro68_makeinstaller](https://github.com/jpep-in/retro68_makeinstaller); the `MAKEINSTALLER_TOOLS` variable gives their location at configuration.
- **Components.** The `installer-kit/` folder, ignored by Git, holds the Apple, Dayna and Wi-Fi DA files that the image ships: the US Installer 4.0.3, MacTCP, EtherTalk Phase 2, the Network Resources of NSI 1.4.5 and of Dayna, Wi-Fi DA and its license, the floppies of both Network Software Installers, and a partitioned image whose SCSI driver is reused. The table below lists them.
- **Kit.** [installer/kit.yaml](../../../installer/kit.yaml) describes the packages, the bundles, the splash screen and the layout of the disk. [make-splash.sh](../../../installer/make-splash.sh) redraws, with ImageMagick, both splash screens from the icon in `assets/icon`: `Splash.pict` in black and white, and `Splash-colour.pict` in the colours of the system palette, which the Installer shows instead on a screen of 16 colours or more.

The following table gives the expected content of `installer-kit/`. The files are MacBinary unless noted, all in their English version (US or international).

| File | Content | Version | Origin |
| --- | --- | --- | --- |
| `Installer 4.0.3.bin` | Apple's Installer, US English | 4.0.3 | Installer 4.0.3 SDK |
| `AppleTalk.bin` | AppleTalk | 58.1.4 | Network Software Installer 1.4.5 floppy |
| `Network Resources NSI.bin` | AppleTalk's System resources (`INIT` 18, `atlk`, `ltlk`, `iopc`…) | 1.4.5 | same floppy |
| `EtherTalk Phase 2.bin` | EtherTalk Phase 2 (`adev`) | 2.5.6 | same floppy |
| `Network.bin` | Network control panel | 3.0.2 | same floppy |
| `Network Resources SCSI-Link.bin` | DaynaPORT driver, `DRVR` 62 `.ENET0` | 1.2.2 | DaynaPORT Installer 7.5.3 |
| `MacTCP.bin` | MacTCP control panel | 2.0.6 | MacTCP 2.0.6 floppy |
| `driver-template.hda` | partitioned System 6.0.8 image, of which only the SCSI driver is used (`--driver-from`) | 6.0.8 | the user's startup image |
| `Wi-Fi DA.bin` | BlueSCSI Wi-Fi desk accessory: the "Wi-Fi" suitcase, `DRVR` 12 and its owned resources -16000 to -15996 | 1.4 | `wifi_da-1.4.sit`, [amendhub.com/jcs/wifi_da](https://amendhub.com/jcs/wifi_da) |
| `Wi-Fi DA LICENSE.txt` | Wi-Fi DA's ISC license, shipped with it | 1.4 | same archive |
| `Network Software Installer 1.4.5.img` | Apple's NSI floppy, raw 1.4 MB HFS (AppleTalk 58.1.4, System 6 and 7) | ZM-1.4.5 | [NSI_ZM-1.4.5.sea.bin](https://download.info.apple.com/Apple_Support_Area/Apple_Software_Updates/English-North_American/Macintosh/Networking-Communications/Network_Software_Installer/NSI_ZM-1.4.5.sea.bin), Disk Copy 4.2 image less its 84-byte header |
| `Network Software Installer 1.5.1.img` | Apple's NSI floppy, raw 1.4 MB HFS (AppleTalk 58.1.5, System 7 only) | ZM-1.5.1 | [ZM-NSI_1.5.1.sea.bin](https://download.info.apple.com/Apple_Support_Area/Apple_Software_Updates/English-North_American/Macintosh/Networking-Communications/Network_Software_Installer/ZM-NSI_1.5.1.sea.bin), same treatment |

Apple's site also offers [MacTCP_2.0.6_Update.sea.bin](https://download.info.apple.com/Apple_Support_Area/Apple_Software_Updates/English-North_American/Macintosh/Networking-Communications/Other_N-C/MacTCP_2.0.6_Update.sea.bin), which updates MacTCP 2.0.4 to 2.0.6 but does not contain MacTCP itself.

```bash
cmake --preset retro68-local -DMAKEINSTALLER_TOOLS=<build folder of retro68_makeinstaller>
cmake --build build/retro68
```

The `MambaInstaller_INSTALLER` target writes into `build/retro68/` the Installer script, then the 4 MB `MambaInstaller.hda` disk, whose volume is named "Mamba Installer". It exists only when `MAKEINSTALLER_TOOLS` gives the tools and `installer-kit/` holds Apple's Installer; otherwise, the configuration says so and builds the rest. The disk is written again when `Mamba.bin`, the kit or one of the files it names changes. The kit's `folders` key copies each Network Software Installer floppy into its folder: the Installer, the script and the Read Me files at the first level, the floppy's folders in a subfolder named after the floppy, "Network Software Installer", where the Installer looks for its sources. NSI 1.5.1's script, which has that same name, is renamed "NSI 1.5.1 Script" by the `renamed-files` key. What the installer installs, and its trials, are in [NT-06](../notes/nt-06-installing-the-network-stack.md).

## libsmb2

libsmb2 is the `external/libsmb2` submodule, pinned to revision `42ae6b4` of `master`, later than release 7.0.0, whose API Mamba uses (share list through `smb2_share_enum_async`). Its sources are not modified:

- `src/smb2port/config.h` replaces the `config.h` usually produced by libsmb2's configuration;
- `src/smb2port/socket_shim.h`, force-included, renames the socket functions to Mamba's implementation;
- `src/smb2port/random_source.c` provides the random source libsmb2 does not know on the Macintosh: without it, `smb2_init_context()` fails with `ENOSYS`. Mamba registers it through `smb2_set_random_provider()` before each context; the compilation message of `init.c` reporting the lack of a native source is expected ([SM-14](../notes/sm-14-libsmb2-7.md));
- the patches in `patches/libsmb2/` are applied by CMake to copies of the files concerned, in a build folder emptied at every configuration: a patched header comes ahead of the submodule's, a patched source file replaces the original in the library.

| Patch | Effect |
| --- | --- |
| `0004-sha256-68k-block.patch` | SHA-256: input by whole blocks and compression of one block by [sha256_68k.s](../../../src/smb2port/sha256_68k.s), in 68000 assembly, when `MAMBA_SHA256_BLOCK` is defined ([SMB volume](../how-it-works/smb-volume.md)) |
| `0005-skip-reply-signature-check.patch` | Reply signature check skipped when `mamba_skip_reply_signatures` is set, for a mount chosen by the user ([SM-13](../notes/sm-13-unchecked-replies.md)) |
| `0006-guest-session-unsigned.patch` | Guest or anonymous session never signed, even when the server requires signing: libsmb2 ignored the `IS_GUEST` and `IS_NULL` flags of the SESSION_SETUP reply, and the server then rejected every signed request (MS-SMB2 3.2.5.3.1, [CH-07](../notes/ch-07-guest-login.md)) |
| `0007-no-error-strings.patch` | Two build options: `SMB2_NO_ERROR_STRINGS`, error messages copied without formatting, and `SMB2_NO_PASSWORD_FILE`, no reading of `NTLM_USER_FILE`. With [no_error_strings.h](../../../src/smb2port/no_error_strings.h), the production profile's `smb2mac_quiet` library loses the text of the messages and keeps the NT status ([MM-04](../notes/mm-04-libsmb2-error-strings.md)) |

Patches 0001 to 0003, taken up by libsmb2 upstream, have been removed ([SM-14](../notes/sm-14-libsmb2-7.md)). `SMB2_MAX_VECTORS` stays set to 32 in `CMakeLists.txt`, libsmb2's default since then, for the reason given in [Macintosh files](../how-it-works/macintosh-files.md).

libsmb2's `printf` family is redirected to newlib's integer versions, which avoids pulling in about 26 KB of floating-point code.

## Host tests

The pure parts of the code, without the Toolbox, are tested on the host, under AddressSanitizer and UndefinedBehaviorSanitizer:

```bash
tests/host/run.sh
```

| Test | Code tested |
| --- | --- |
| `test_block_allocator.c` | Allocator of the libsmb2 block: alignment, coalescing, clean failure, a thousand random operations |
| `test_file_types.c` | Extension → type and creator table |
| `test_mac_names.c` | Conversion of UTF-8 names to Macintosh names, shortening, comparison |
| `test_apple_double.c` | AppleDouble header |
| `test_discovery.c` | Discovery questions and answers, on real captured answers |

## Pitfalls

- Retro68's link map is translated according to the locale: set `LC_ALL=C` before analysing it.
- A GCC 12 warning about accesses to low-memory system globals is neutralised by `--param=min-pagesize=0`; do not remove this option.
