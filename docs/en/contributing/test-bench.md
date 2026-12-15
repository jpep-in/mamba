# Test bench

[Français](../../fr/contributing/test-bench.md)

Mamba is tested in the Snow emulator, driven without a window, on a Macintosh Plus or an SE/30 emulated at hardware level. This page describes the bench's components, the scripts that automate it, how to read the results and the known pitfalls. The bench does not replace measurements on hardware, which remain to be made.

## Components

| Item | Location and version | Role |
| --- | --- | --- |
| Snow | revision `85608d8` of the main branch, `snow_core` core ([BN-05](../notes/bn-05-snow-main-branch.md)) | Emulation of the Plus, SE, SE/30 and LC, with 68000 address errors, a DaynaPORT card behind a NAT and a trap history |
| snow-runner | [tools/snow-runner](../../../tools/snow-runner/README.md), binary in `build/snow-runner/release/` | Windowless runner: disks, network, clicks, screenshots, memory dumps |
| Rust | 1.95.0, in `~/.cargo` | Building snow-runner; prefix `PATH="$HOME/.cargo/bin:$PATH"` |
| ROMs | `~/Documents/MacEmulator/ROMs/Old_World_Mac_Roms/` | Plus v3 `4D1F8172`, SE/30 `97221136` (with the video ROM `se30-video.rom`), LC `350EACF0` |
| System 6.0.8 image | `/Applications/Mini vMac/boot608.hda` | Reference image, never attached directly |
| 6.0.7, 7.0.1 and 7.5.3 images | `build/snow/systemes/` | [Infinite Mac](https://github.com/mihaip/infinite-mac) volumes, wrapped in a partition map |
| Network image | `build/snow/reseau/system608-reseau.hda`, PRAM `pram-reseau.bin` | System 6.0.8 with DaynaPORT SCSI/Link 1.2.2, AppleTalk and a configured MacTCP 2.0.6 |
| System 7 network images | `build/snow/reseau/se30-701-enet.hda` and `se30-753-ot.hda`, PRAM `pram-se30-701.bin` and `pram-se30-753.bin` | 7.0.1 with MacTCP, 7.5.3 with Open Transport, DaynaPORT driver added to the System ([NT-03](../notes/nt-03-system-7-network.md)); selected by `MAMBA_NETWORK_IMAGE` and `MAMBA_NETWORK_PRAM` |
| Emulated memory | — | Plus: 4 MB; SE/30: 8 MB, Snow's value for that model; another size the model allows with snow-runner's `--ram` (1, 2 or 4 MB on a Plus) |
| Podman | 5.4.1 | Container of the witness Samba |

ROMs, system images, MacTCP and the DaynaPORT driver are provided by the user and stay outside Git. Preparing the network image is described in the note [MacTCP under Snow](../notes/nt-01-mactcp-under-snow.md).

## Rebuilding what is outside Git

`build/` and `reference/` are ignored by Git and are rebuilt as follows:

```bash
git submodule update --init
```

```bash
cd tools/snow-runner && PATH="$HOME/.cargo/bin:$PATH" cargo build --release
```

```bash
python3 -I scripts/partition-image.py "/Applications/Mini vMac/boot608.hda" "build/snow/systemes/System 6.0.7 HD.dsk" build/snow/systemes/system6.0.7.hda
```

```bash
scripts/fetch-reference.sh libsmb2
```

The bench's base image, `build/snow/base/system608-mamba.img`, is `boot608.hda` without the Responder extension, which stops startup asking for a name, and without the LaserWriter, Personal LaserWriter SC, LQ ImageWriter and LQ AppleTalk ImageWriter printer drivers: this 2 MB volume otherwise has no room left for MambaTest and MambaTrace ([SM-14](../notes/sm-14-libsmb2-7.md)). `snow-bench.sh` derives it on first use; deleting the base image makes it derived again. The script stops if copying an application, an extension or a settings file fails.

## A simple run

```bash
scripts/snow-bench.sh
```

[snow-bench.sh](../../../scripts/snow-bench.sh) rebuilds MambaTest, copies the base image, installs MambaTest in place of the Finder, starts the emulated Macintosh without a window and prints what MambaTest writes on the modem port, up to the `MAMBA-END` marker. Additional options are passed to snow-runner.

| Variable | Effect |
| --- | --- |
| `MAMBA_ROM` | ROM used; Plus v3 by default |
| `MAMBA_SYSTEM` | Starting system image |
| `MAMBA_EXTENSIONS` | MacBinary extensions copied into the System Folder, separated by commas |
| `MAMBA_APPLICATIONS` | MacBinary applications copied to the root |
| `MAMBA_REMOVE` | Files removed from the copy's System Folder, for example `AppleShare` |
| `MAMBA_HOST`, `MAMBA_ACCOUNT`, `MAMBA_CONNECT` | Content of the "Mamba Host", "Mamba Account" and "Mamba Connect" files |
| `MAMBA_LOOP` | Number N left in the "Mamba Loop" file: MambaTest connects the resident client, unmounts the volume and waits for the block release, N times, then shuts the Macintosh down |
| `MAMBA_SECONDS` | Maximum duration of the run |

The `--finder` argument keeps the real Finder; the run then lasts `MAMBA_SECONDS` seconds.

## MambaTest's report

MambaTest writes its report on the modem port, between `MAMBA-BEGIN` and `MAMBA-END`: the environment (machine, memory, volumes, drives, drivers), one `PASS` or `FAIL` line per check, then `summary RAM volume: …` and `summary total: …`, and finally MambaTrace's trace log. The test groups are listed in [tests.h](../../../src/test_app/tests.h). The network tests run before those of the RAM volume, which end by uninstalling the extension.

## System matrix

```bash
scripts/snow-matrix.sh
```

[snow-matrix.sh](../../../scripts/snow-matrix.sh) runs MambaTest on Plus and SE/30, under 6.0.8, 6.0.7 and 7.0.1, AppleShare present, and prints the summary of each cell; the complete reports stay in `build/snow/matrix/`. It does not exercise the network.

## Network bench

```bash
scripts/network-bench.sh
```

[network-bench.sh](../../../scripts/network-bench.sh) prepares the network environment, runs MambaTest on the network image, then stops everything it started:

- the test servers of [test-servers.py](../../../scripts/test-servers.py), one behaviour per port: echo, fragmented echo, silent server, closing, refusal, bulk sending;
- the witness Samba, in a Podman container (`scripts/samba.sh start`), published on `127.0.0.1:1445`, with a test account created in `build/samba/test.env`, never committed. It carries three shares: `temoin` (`vfs_fruit` and AAPL), `temoin-flux` (named streams without AAPL) and `temoin-ad` (without named streams, AppleDouble files). For the discovery bench, it also runs `nmbd` (NBNS, UDP port 137 published on `127.0.0.1:1137`) and Avahi (mDNS, port 5353 published on `127.0.0.1:15353`) ([CH-03](../notes/ch-03-shares-and-discovery.md));
- the relay [tcp-relay.py](../../../scripts/tcp-relay.py), which makes this Samba reachable from the emulated Macintosh. Its control port simulates a network loss: "c" cuts the connections, "m" mutes them.

| Variable | Effect |
| --- | --- |
| `MAMBA_MACHINE` | `Plus` by default, `SE30`, `LC` or `LC475` (PDS Ethernet card, [BN-06](../notes/bn-06-lc475-mac-os-8-1.md)) |
| `MAMBA_INIT` | Extension installed: `build/retro68/MambaTrace.bin` by default, `build/retro68/Mamba.bin` for the production profile |
| `MAMBA_FINDER` | `1`: real Finder, MambaTest at the root in connect mode |
| `MAMBA_HOST_IP` | Host address as seen by Snow's NAT, if automatic detection fails |
| `MAMBA_NO_SAMBA` | `1`: without Samba |
| `MAMBA_SMB_PORT` | With `MAMBA_NO_SAMBA=1`: port of another SMB server of the host, `445` for macOS file sharing |
| `MAMBA_SMB_ACCOUNT` | File defining `MAMBA_SMB_USER` and `MAMBA_SMB_PASSWORD`, never committed; `build/samba/test.env` by default |
| `MAMBA_SHARE` | Share mounted in connect mode, left in the "Mamba Share" file of the System Folder; `temoin` by default |
| `MAMBA_DATETIME` | Clock of the emulated Macintosh, fixed by default |
| `MAMBA_CHOOSER` | `1`: real Finder, extension and Chooser entry, without MambaTest; the connection is typed in the Chooser by the bench's clicks and keys ([CH-02](../notes/ch-02-chooser-connection.md)) |
| `MAMBA_DISCOVERY` | Targets of the Chooser's discovery, `address port mdns|nbns` separated by commas, written to the "Mamba Discovery" file; under Snow, the Macintosh's subnet is the NAT's ([CH-04](../notes/ch-04-server-discovery.md)) |

> The relay makes the witness Samba reachable from the local network. It is active only during the run; do not leave it running.

## Comparison with AppleShare

[scripts/netatalk/run.sh](../../../scripts/netatalk/run.sh) serves the same files over AFP on AppleTalk (Netatalk) and over SMB2 (Samba), from the Podman machine. AppleShare only speaks AppleTalk under System 6, so the bench joins the DaynaPORT card to the server through a tap interface:

- **in emulation**, `run.sh start-emulated` then [snow-bench.sh](../../../scripts/netatalk/snow-bench.sh): Snow runs in the Podman machine, built with `--features tap`, and its card reaches Netatalk and Samba on the `snow0` interface; MambaTest, in bench mode, times the same reads on both volumes;
- **on hardware**, `run.sh start`, `bridge` and `relay`: a bridge, [ethertalk-bridge.py](../../../scripts/ethertalk-bridge.py), joins the Wi-Fi of the host to a tap interface of the machine; it asks for the administrator password (BPF). This attempt is interrupted, the Internet router not carrying AppleTalk.

Setup, commands, results and limits: [BN-04](../notes/bn-04-appleshare-comparison.md).

> The bridge and the relay make these servers reachable from the local network. They only run during the test.

## Tests in the real Finder

With `--finder` or `MAMBA_FINDER=1`, snow-runner drives the interface at instants of emulated time: `--click X,Y,MS`, `--double-click X,Y,MS`, `--drag X1,Y1,X2,Y2,MS`, `--keys MS,SEQUENCE`, and takes screenshots with `--screenshot-at MS`. TeachText 1.2 and MacPaint 1.5 serve as third-party applications; they are extracted into `build/snow/applications/` from the user's MacPack image and installed at the root of the startup disk by `MAMBA_APPLICATIONS`. When `build/snow/applications/TeachText-1.2.bin` exists, `samba-start` also copies TeachText onto the `temoin` share ([share-application.py](../../../scripts/samba/share-application.py)). The commands of the Finder tests and the icon coordinates are in the note [FN-04](../notes/fn-04-document-types-and-applications.md); they depend on the contents of the startup disk and of the share root. The tests on macOS file sharing and their test account are described in the note [SM-09](../notes/sm-09-macos-file-sharing.md).

## Reading the trace log and memory

MambaTrace's trace log keeps the calls received by the hook. It is dumped at the end of a run and decoded as follows:

```bash
scripts/snow-bench.sh --finder --dump-deref 3F2,-4,41D0
```

```bash
LC_ALL=C python3 -I scripts/trace-log.py build/snow/bench/run/memoire-deref-0003F2.bin
```

[ram-volume-forks.py](../../../scripts/ram-volume-forks.py) rebuilds the RAM volume's forks from `--dump` dumps, whose addresses are in the trace log header. [list-resources.py](../../../scripts/list-resources.py) lists the resources of a MacBinary file.

## Pitfalls

- **Disk images.** Snow writes to SCSI images through `mmap`: snow-runner attaches copies only. Never modify an image opened by an emulator.
- **hfsutils** keeps its current volume in `$HOME/.hcwd`: the scripts run `hmount` with `HOME` pointing to a folder in `build/`. `hls` returns 0 even for a missing path.
- **Snow revision.** snow-runner is pinned to an unpublished revision of Snow's main branch, in `Cargo.toml` and `Cargo.lock`. Snow v1.6.0 does not fit: the driver does not find its DaynaPORT card (`.ENET0` err −1). v1.5.0 sometimes loses the end of a reply in its NAT ([SM-11](../notes/sm-11-read-throughput.md)). Both defects are described in [BN-05](../notes/bn-05-snow-main-branch.md).
- **Networking under Snow.** AppleTalk does not load over LocalTalk: the PRAM must designate EtherTalk (`$E0`–`$E3` = `00 00 00 0A` on the Plus, `80 00 00 0A` on the SE/30, [BN-04](../notes/bn-04-appleshare-comparison.md)), and `--pram` keeps it. The SE/30 ROM resets a PRAM that came from the Plus: `MAMBA_MACHINE=SE30` is given with `MAMBA_NETWORK_IMAGE` and `MAMBA_NETWORK_PRAM`. MacTCP treats `127.0.0.1` as its own loopback: target the host's real address, with gateway `10.0.0.1`.
- **Snow's NAT and reused ports.** The NAT keeps a closed TCP connection for 45 seconds of host time, and during that delay ignores a SYN that reuses the same addresses and ports; MacTCP then fails with `openFailed`, which MambaTest shows as `err=-36 result=-111`, whereas a refused password shows as `err=-5023`. A capture (`--pcap`), read by [pcap-smb-check.py](../../../scripts/pcap-smb-check.py), shows the unanswered TCP open ([SM-10](../notes/sm-10-intermittent-connection-refusal.md)).
- **Durations.** Snow v1.5.0's NAT delayed each acknowledgement by about 200 ms, a value not measured again on the current revision, and emulation runs about nine times faster than the hardware: durations are only valid for comparing two runs.
- **SE/30.** A read at an uninitialised address succeeds on the Plus, which wraps addresses to 24 bits, but causes a bus error on the SE/30. snow-runner's instants are in emulated milliseconds, converted according to the model.
- **Mini vMac** does not emulate 68000 address errors, according to its sources: alignment defects do not show there.
- **Snow warnings.** An illegal instruction in ROM (`$00400594`) and an unimplemented SCC register are reported at startup, with no effect observed.
- **Coordinates.** Click positions depend on the content of the share; an item added to the witness Samba can shift the icons targeted.


## Notes

- [BN-01 · Snow bench and MambaTest diagnostic](../notes/bn-01-snow-bench-and-diagnostic.md)
- [BN-02 · Other systems and the SE/30](../notes/bn-02-other-systems-and-se30.md)
- [BN-03 · Reorganising the code in English](../notes/bn-03-english-reorganisation.md)
- [BN-04 · Comparison with AppleShare](../notes/bn-04-appleshare-comparison.md)
- [BN-05 · Moving to Snow's main branch](../notes/bn-05-snow-main-branch.md)
- [BN-06 · LC 475 under Mac OS 8.1](../notes/bn-06-lc475-mac-os-8-1.md)
