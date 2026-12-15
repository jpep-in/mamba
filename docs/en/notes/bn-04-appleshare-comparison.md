# BN-04 · Comparison with AppleShare

[Français](../../fr/notes/bn-04-appleshare-comparison.md)

Bench: Snow v1.5.0 in the `applehv` Podman machine (Fedora CoreOS 41, kernel `6.12.13-200.fc41.aarch64`), DaynaPORT card linked to a tap interface; Plus with 4 MB under English System 6.0.8, SE/30 with 8 MB under French System 6.0.7 (copy of the real SE/30's image); AppleTalk 58, EtherTalk Phase 2 2.5, SCSI/Link 1.2.2, MacTCP 2.0.6; Netatalk 4.6.1 (`a4c17ab`) and Samba 4.19.9 on one volume; production extension `Mamba.bin`, base revision `d64564e` plus this change. Status: measured in emulation, three runs per machine; the hardware attempt is interrupted, the Internet router not carrying AppleTalk.

## Purpose

Compare Mamba with the AppleShare workstation of System 6 on the same files, under the same conditions: same Macintosh, same network card, same server, same File Manager calls. Netatalk serves the volume over AFP on AppleTalk, Samba serves it over SMB2; one program times its reads on both volumes, mounted at the same time.

Under System 6, AppleShare speaks AFP only over AppleTalk, through ASP and ATP: AFP over TCP comes with AppleShare Client 3.7, which requires System 7.1 and Open Transport. The server must therefore be reached over EtherTalk.

## Emulated bench

Everything happens inside the Podman machine; no frame leaves it.

| Item | Role |
| --- | --- |
| Tap interface `snow0` | Common Ethernet link, addresses `10.0.0.1/24` and `192.168.1.175/24`: the first is the gateway of the network image's MacTCP ([NT-01](nt-01-mactcp-under-snow.md)), the second the server known to the real SE/30's MacTCP (`192.168.1.80`) |
| snow-runner, option `--tap snow0` | Snow links its DaynaPORT card to `snow0` through its Linux-only `TapBridge` mode, which also carries the multicast the Macintosh subscribes to; Snow's NAT, used so far, only carries IP |
| Container `mamba-afp` | `atalkd` on `snow0`, without seed, then `afpd`: server "Mamba-AFP", volume "Banc" read-only, guest access |
| Container `mamba-smb` | Samba on port 445 of the machine, share `banc` read-only, account `mamba` or guest ([CH-07](ch-07-guest-login.md)), signing not required |
| Volume `mamba-banc` | The bench files, served by both servers |

The Linux DDP stack only works in the initial network namespace: `mamba-afp` and snow-runner run with `--network host`. Fedora CoreOS does not ship the `appletalk` module, so `run.sh` loads the one from the `kernel-modules-extra` package of the same kernel build (Fedora Koji, signed by Fedora), without installing anything in the machine. Snow only opens `snow0` with SELinux labelling disabled for its container (`--security-opt label=disable`); otherwise, `Permission denied`.

**Bench files**, at the root of the volume:

| File | Content | cksum |
| --- | --- | --- |
| `Banc-1Mo` | 1,048,576 bytes, the line "Mamba banc 0123456789abcdef" repeated | `2100622641 1048576` |
| `Banc-8Mo` | 8,388,608 bytes, same pattern | `1130008226 8388608` |
| `Dossier-200` | 200 files "Fichier-1" to "Fichier-200", one line each | |

Samba reads the Finder Info and resource forks that Netatalk stores (`fruit:metadata = netatalk`, `fruit:resource = file`).

**EtherTalk and PRAM.** LocalTalk does not load under Snow, and the Network control panel then refuses to open: the AppleTalk link is chosen in PRAM, at `$E0`–`$E3`, the ID of the `atlk` resource in the low byte (NT-01).

| Emulated machine | `$E0`–`$E3` | Observed |
| --- | --- | --- |
| Plus | `00 00 00 0A` | The card is enabled and subscribes to `09:00:07:FF:FF:FF` |
| SE/30 | `00 00 00 0A` | "An error occurred while trying to start up your AppleTalk connection", fallback to LocalTalk |
| SE/30 | `80 00 00 0A` or `FF 00 00 0A` | The card is enabled and subscribes; `09`, `0E` or `0F` at `$E0` fail like `00` |

On the SE/30, the high bit of `$E0` seems to designate the `.ENET0` driver of the SCSI card, which the control panel shows as "EtherTalk Alternative"; this is deduced from these runs, not documented. The SE/30 ROM resets the PRAM that came from the Plus (no `NuMc` signature): the SE/30 therefore has its own PRAM, saved by a first run and then corrected at `$E0`–`$E3`.

**Measurement.** MambaTest has a bench mode, triggered by the "Mamba Bench" file of the System Folder ([bench_mode.c](../../../src/test_app/bench_mode.c)). It mounts the `banc` share through the extension, then, on every volume holding `Banc-1Mo`, times in ticks of emulated time: the listing of `Dossier-200` by indexed `PBGetCatInfo`, the full read of `Banc-1Mo` by 4 KB then 64 KB `FSRead` calls, and that of `Banc-8Mo` by 64 KB `FSRead` calls, each read checked by its cksum. A last read of `Banc-1Mo` by asynchronous 64 KB `PBRead` calls counts the turns of a loop while each read is in progress, against the same loop running idle for 120 ticks: this is the share of the processor left to the application during the transfer. Before MambaTest is opened, the bench clicks mount "Banc" from the Chooser, as guest.

**Commands.**

```bash
scripts/netatalk/run.sh start-emulated
```

Building snow-runner for Linux, once, in a Rust container of the machine:

```bash
podman run --rm -v "$PWD":"$PWD" -w "$PWD/tools/snow-runner" -e CARGO_TARGET_DIR="$PWD/build/snow-runner-linux" docker.io/library/rust:1.95-bookworm cargo build --release --features tap
```

Plus, network image of NT-01:

```bash
MAMBA_MACHINE=Plus MAMBA_SECONDS=560 scripts/netatalk/snow-bench.sh --drag 20,9,40,123,26000 --click 100,88,38000 --click 280,88,60000 --click 330,178,63000 --click 142,129,70000 --click 390,258,72000 --click 336,258,84000 --click 70,47,92000 --double-click 472,52,98000 --double-click 112,105,115000
```

SE/30, image of the real SE/30 copied to `build/netatalk/se30-607fr.hda`, outside Git:

```bash
MAMBA_IMAGE=build/netatalk/se30-607fr.hda MAMBA_HOST_IP=192.168.1.175 MAMBA_SECONDS=560 scripts/netatalk/snow-bench.sh --drag 20,9,40,171,45000 --click 65,92,55000 --click 240,92,66000 --click 293,184,68000 --click 142,129,74000 --click 390,258,76000 --click 325,254,88000 --click 33,52,95000 --double-click 474,52,100000 --double-click 112,160,115000
```

The clicks open the Chooser, choose AppleShare, the server, guest access and the volume, close the Chooser, open the startup disk, then MambaTest. Exit code 0 and 10 checks out of 10 for each of the six runs.

## Results

Ticks of emulated time (1/60 s), three runs; the throughput is that of the median run.

**Plus, 8 MHz:**

| Measurement | AppleShare | Mamba |
| --- | --- | --- |
| Listing of `Dossier-200` | 59, 62, 68 | 125, 125, 125 |
| `Banc-1Mo` by 4 KB | 5,259 to 5,273, 11 KB/s | 5,575 to 5,605, 10 KB/s |
| `Banc-1Mo` by 64 KB | 4,466 to 4,470, 13 KB/s | 5,251 to 5,261, 11 KB/s |
| `Banc-8Mo` by 64 KB | 35,668 to 35,728, 13.8 KB/s | 42,083 to 42,109, 11.9 KB/s |

**SE/30, 16 MHz:**

| Measurement | AppleShare | Mamba |
| --- | --- | --- |
| Listing of `Dossier-200` | 18, 18, 18 | 28, 28, 28 |
| `Banc-1Mo` by 4 KB | 1,134 to 1,135, 54 KB/s | 1,095 to 1,098, 56 KB/s |
| `Banc-1Mo` by 64 KB | 1,110 to 1,112, 55 KB/s | 1,089 to 1,090, 56 KB/s |
| `Banc-8Mo` by 64 KB | 8,796 to 8,807, 55.8 KB/s | 8,657 to 8,662, 56.7 KB/s |

## Requests exchanged

Capture of the DaynaPORT card (`--pcap`) during the first SE/30 run, broken down by command:

| Operation | AppleShare | Mamba |
| --- | --- | --- |
| Listing of `Dossier-200` | 16 FPEnumerate, 15,672 reply bytes | 3 QUERY_DIRECTORY, 26,177 reply bytes |
| Reads of `Banc-1Mo` (twice) and `Banc-8Mo`, 10 MB | 2,419 FPRead, 4,335 bytes on average | 320 READ of at most 32 KB |

Each FPEnumerate of AppleShare asks for 64 entries but limits the reply to 1,152 bytes, two ATP packets: the server fits 14 complete entries in it (attributes, dates, Finder Info, long name, file number, fork lengths), about 78 bytes per entry. Mamba asks for `FileIdBothDirectoryInformation` (class 37) with the AAPL extension, which carries the Finder Info in the short name field: about 131 bytes per entry, UTF-16 name included.

The AFP, ASP and ATP formats are described in *Inside AppleTalk* (second edition, 1990) and in the AFP technical notes, transcribed into Markdown by the [Inside-AppleTalk](https://github.com/ObsoleteMadness/Inside-AppleTalk) project ([site](https://obsoletemadness.github.io/Inside-AppleTalk/)). The figures above come from the capture, not from these documents.

## Processor left to the application

Asynchronous read of `Banc-1Mo` by 64 KB blocks, three runs per machine, MambaTest revision with 12 checks (12 out of 12 in each run):

| Emulated machine | AppleShare | Mamba |
| --- | --- | --- |
| SE/30 (10,860 loop turns per idle tick) | 1,105 to 1,108 ticks, 11 % of the processor | 1,089 to 1,090 ticks, 0 % |
| Plus (2,469 to 2,478 turns per idle tick) | 4,450 to 4,468 ticks, 3.8 to 3.9 % | 5,254 to 5,258 ticks, 0 % |

AppleShare returns control during the transfer; even so, receiving at 55 KB/s takes 89 % of the emulated SE/30's processor. Mamba serves an asynchronous request of the SMB volume to its end during the hook call ([Asynchronous calls](../how-it-works/asynchronous-calls.md)): the loop never runs. This 0 % measures that blocking, not Mamba's computation, part of which is waiting for MacTCP.

## Listing with another information class

To lighten the listing, a run forced Mamba's existing fallback, without the AAPL extension: QUERY_DIRECTORY in class 38 (`FileIdFullDirectoryInformation`, without the short name field), then Finder Info and resource fork length read file by file, in batches of 8. Same bench, emulated SE/30, three runs, 10 checks out of 10:

| Listing of `Dossier-200` | Ticks | QUERY_DIRECTORY | Replies in the window |
| --- | --- | --- | --- |
| Class 37 with AAPL (kept) | 28, 28, 28 | 26,049 bytes, 127.8 per entry | 6 replies, 26,489 bytes |
| Class 38 and metadata in batches | 451, 467, 475 | 21,201 bytes, 103.8 per entry | 1,006 replies, 103,241 bytes |

Only class 37 has room for the Finder Info that Samba puts there through AAPL; without it, the 402 CREATE, 200 READ and 401 CLOSE of the metadata cost sixteen times the listing time. The trial change is not kept. The remaining gap with AFP comes from the fixed 104-byte header of class 37 and the UTF-16 name aligned on 8 bytes; no SMB2 class that carries Finder Info is shorter.

## Lessons

- **Folder listing.** On the emulated SE/30, the ratio of the times (28 and 18 ticks) follows that of the bytes received (26,177 and 15,672): the listing mostly costs the volume transmitted, and the SMB2 entry format is heavier than AFP's. No shorter class fits (previous section).
- **Reads on the SE/30.** Both clients read at 55 or 56 KB/s, while AppleShare sends 4.3 KB requests one by one and Mamba 32 KB requests. One ceiling for such different requests points to the emulated path, Snow's DaynaPORT card and the tap interface, rather than to the protocol: on this bench, the SE/30 does not separate the two clients for reads. On the real SE/30, Fetch receives about 88 KB/s ([SM-11](sm-11-read-throughput.md)): the hardware ceiling is higher.
- **Read ceiling.** AppleShare has only 11 % of the processor left at 55 KB/s: the common ceiling is mostly computation, part of which falls to the SCSI/Link driver, which receives each byte over the SCSI bus; the cost of the driver alone is not measured.
- **Reads on the Plus.** The processor limits: Mamba takes 18 % more time than AppleShare on `Banc-8Mo`. The SMB client, with libsmb2, needs more computation per byte than AppleShare's AFP client.

## Limits

- Ticks of emulated time: Snow reproduces the processor, not the timing of the real DaynaPORT card or of the BlueSCSI.
- The two systems differ: English 6.0.8 on the Plus, French 6.0.7 on the SE/30. The comparison holds within one machine.
- The Samba of this bench does not require signing; with the macOS share, which does, Mamba also computes an HMAC-SHA256 per message (SM-11).
- MambaTest's `FSRead` is not the Finder's copy, whose read size is not recorded.

## Hardware attempt

A first setup targeted the real SE/30, linked over Wi-Fi by its BlueSCSI. It is interrupted; what was established remains useful to resume it.

- **Server.** Same containers, `mamba-afp` on a tap interface `atalk0` that takes the Ethernet address of the host's Wi-Fi card. [ethertalk-bridge.py](../../../scripts/ethertalk-bridge.py) reads and writes AppleTalk frames on `en0` through BPF, with `sudo`, and exchanges them with [tap-bridge.py](../../../scripts/netatalk/tap-bridge.py) through `podman exec -i`. The bridge subscribes `en0` to `09:00:07:FF:FF:FF` while it runs. Samba is reached through [tcp-relay.py](../../../scripts/tcp-relay.py) on port 2446 of the host. Commands: `scripts/netatalk/run.sh start`, `bridge`, `relay`.
- **SE/30.** The DaynaPORT Installer installs AppleTalk 58, Network and EtherTalk Phase 2; "EtherTalk Alternative" is the icon of the `.ENET0` driver. The choice first failed as under Snow, then held after several restarts.
- **Observed.** With `Debug=1` (`System=Mac` preset, the `MacPlus` preset forbidding the detailed log), the BlueSCSI shows that the SE/30 hands it about one 56-byte NBP lookup per second (2,173 WRITE commands), passed to Wi-Fi without error. None reaches the host, which does receive the SE/30's IP and broadcasts, even when subscribed to the AppleTalk multicast. The Internet router offers no multicast or isolation setting: it is the most likely cause, without direct proof.

## Revisions

| Date | Revision |
| --- | --- |
| 21 October 2026 | Written: comparison server, EtherTalk bridge, measurement protocol. |
| 21 October 2026 | Hardware attempt interrupted (AppleTalk multicast lost between the BlueSCSI and the host); emulated bench under Snow with a tap interface, SE/30 PRAM, measurements on Plus and SE/30, capture of the requests; processor left to the application, class 38 listing tried and set aside. |
| 3 November 2026 | Bench paths updated: `scripts/samba.sh`, `scripts/samba/`, `scripts/netatalk/`; the libsmb2 probe is cited through ST-02. |
| 3 November 2026 | Machine, account and Internet router names anonymised. |
| 15 December 2026 | Source added for the AFP, ASP and ATP formats: transcription of *Inside AppleTalk* by the Inside-AppleTalk project. |
