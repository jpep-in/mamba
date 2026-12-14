# NT-01 · MacTCP under Snow: DaynaPORT, configuration and first exchanges

[Français](../../fr/notes/nt-01-mactcp-under-snow.md)

Bench: Snow v1.5.0, Plus with 4 MB and SE/30 with 8 MB, System 6.0.8. Status: run in emulation; nothing was tried on hardware.

## Images and installation

Everything stays outside Git, in `build/snow/reseau/`; the steps are rebuilt as follows.

1. **20 MB image.** `boot608.hda` (2 MB) has no room for MacTCP. [scripts/grow-image.py](../../../scripts/grow-image.py) produces `system608-20m.hda`: new HFS volume, boot blocks and System Folder of the original, partition map and driver of the original.
2. **MacTCP 2.0.6**, taken from `build/snow/applications/MacTCP-2-0.6.dsk` (provided by the user), is copied into the System Folder, along with the **DaynaPORT 7.5.3** archive (`daynaport-installer-753.hqx`, PiSCSI wiki, SHA-256 `aa574ab8…`) at the root: `installation.hda`.
3. **Extraction** of the archive in the emulator (StuffIt Installer Maker, System 6 compatible): "DaynaPORT 7.5.3 folder", with an Apple Installer 3.4 and its "DaynaPORT Script".
4. **Installation.** Installer 3.4 refuses to install onto its own disk: the folder is copied to a second SCSI disk (`dayna.hda`, ID 1). The emulated Ethernet card is on ID 3, as Snow's documentation recommends. The Installer detects the card and offers **DaynaPORT SCSI/Link 1.2.2** and AppleTalk 58 on "System 6.0.8"; installation successful (`etape2.hda`).
   Additions observed: AppleTalk, Network and EtherTalk Phase 2 files; in System, `DRVR` 62 `.ENET0` (the SCSI/Link driver), `DRVR` 127 `.ENET` (Apple's "Ethernet Shell"), `INIT` 18 (AppleTalk 58 loader), `atlk`, `ltlk` and `iopc` resources. List obtained with [scripts/list-resources.py](../../../scripts/list-resources.py).

## What prevented networking

- **AppleTalk on LocalTalk.** INIT 18 loads AppleTalk's `lmgr` manager, which opens the link chosen in extended PRAM; LocalTalk by default, which does not load under Snow. The Network control panel, the only ordinary way to change it, then refuses to open ("AppleTalk did not load at startup").
- **Remedy: PRAM.** The LAP Manager returns the current link with the ID of the `atlk` resource in the low-order byte and the slot in the high-order byte; EtherTalk Phase 2 is 10 ([Apple sample](https://developer.apple.com/library/archive/samplecode/Get_LAP_Connection/Listings/GetCurrentLapConnection_c.html)). Writing `00 00 00 0A` at `$E0`–`$E3` is enough.
  - **Observed**: the driver subscribes to the AppleTalk multicast 09:00:07:FF:FF:FF, and MacTCP no longer returns `memFullErr` when opened.
  - **Hypothesis**: the exact format of these bytes is not documented in the sources consulted.
- **PRAM kept.** snow-runner now saves it in a file (`--pram`, `persist_pram` of `snow_core`).
- **`.ENET`.** DRVR 127 cannot be installed at its number: the unit table has only 96 entries under 6.0.8 on the Plus, hence `badUnitErr`. MacTCP works without it, through `.ENET0`. A copy of System with `.ENET` renumbered to 63 gave `openErr` (the shell finds no card in a slot); this change is not kept.
- **MacTCP**, set in its control panel:
  - "Ethernet Built-In", obtained "Manually", class A, address `10.0.0.2`, gateway `10.0.0.1` (Snow's NAT);
  - in "Server" mode, Snow's RARP does give `10.0.0.2` and the mask, but no gateway: the connection to the host then failed (`openFailed`).

## Mamba's MacTCP interface

The toolchain does not provide `MacTCP.h`. [src/net/mactcp_defs.h](../../../src/net/mactcp_defs.h) declares the `csCode`s and offsets used; the parameter block is read and written byte by byte.
- **Validated by testing**: `ipctlGetAddr`, `TCPCreate`, `TCPActiveOpen`, `TCPSend` (WDS), `TCPRcv`, `TCPClose` and `TCPRelease`.
- **Correction observed**: IP control calls have no stream field, and their parameters start at 28, not 32.
- **Cross-check** with Apple's headers from the MacTCP kit, `TCPPB.h` and `MacTCPCommonTypes.h` ("© 1984-1993 Apple Computer, all rights reserved"). They are not in THINK C 5.0.2, nor in MPW 2.0.2 (1987, earlier than MacTCP) of the MacPack image, but in the sources of Cloud 7 0.5.4 (`:Utilities:Network:Cloud 7 0.5.4:DRVR:`), next to `DNR.c` and `AddressXlation.h`; extracted outside Git into `build/snow/macpack/entetes/`.
  - The TCP `csCode`s, the offsets of `TCPCreatePB`, `TCPOpenPB`, `TCPSendPB`, `TCPReceivePB` and `TCPClosePB` with `mac68k` alignment, and the error codes used are identical to those of `mactcp_defs.h`.
  - Their licence forbids redistribution: they remain a reading reference, like SuperMario.

## Exchanges observed

[MambaTest](../../../src/test_app) reads `"address echo_port [smb_port]"` from the "Mamba Host" file in the System Folder, placed there by `MAMBA_HOST` in [scripts/snow-bench.sh](../../../scripts/snow-bench.sh). MacTCP treats `127.0.0.1` as its own loopback: the emulated Mac therefore targets the host's real address, which Snow's NAT opens on the host side.

- **TCP echo** ([scripts/tcp-echo.py](../../../scripts/tcp-echo.py)): connection to `192.168.1.175:7777`, 23 bytes sent and returned identical, close and release without error.
- **SMB2 NEGOTIATE** to the witness Samba (`scripts/samba.sh start`, published on `127.0.0.1:1445`).
  - Samba is reached through [scripts/tcp-relay.py](../../../scripts/tcp-relay.py), which listens on the host's address and is active only for the duration of the test.
  - Request written by hand (MS-SMB2 2.2.3), dialects 2.0.2 and 2.1: 108 bytes sent.
  - 206-byte reply: `FE 'SMB'`, status 0, **dialect 2.1**, signing possible but not required.

Command of the complete test, with the echo server and the relay started separately:

```bash
MAMBA_HOST="192.168.1.175 7777 1446" MAMBA_SYSTEM=build/snow/reseau/etape5.hda MAMBA_EXTENSIONS=build/retro68/MambaTrace.bin scripts/snow-bench.sh build/retro68/MambaTest.bin --ethernet 3 --pram $PWD/build/snow/reseau/pram-essai.bin
```

Result: **54 checks out of 54** (the 51 of the volume, plus the IP address, the echo and the NEGOTIATE).

## Asynchronous transport and automatic bench

**Transport** ([src/net/tcp_stream.c](../../../src/net/tcp_stream.c)):
- calls go through `PBControlAsync`;
- MacTCP calls the completion routine as a C function, with the parameter block passed on the stack (`TCPIOCompletionProc`, `kCStackBased` in `TCPPB.h`), not in A0 as the Device Manager does. The routine touches only the operation (`MambaNetOp`, since renamed `TcpCall`), whose parameter block is the first field, with no dependency on A5;
- every wait is bounded by `TickCount`. Past our delay, `TCPAbort` ends the connection, and therefore the call in progress, whose completion we wait for before giving the buffer back;
- **observed**: on error, MacTCP leaves `rcvBuffLen` at the requested value. A receive in error therefore counts no bytes.

**Bench** ([scripts/network-bench.sh](../../../scripts/network-bench.sh)):
- starts the servers of [scripts/test-servers.py](../../../scripts/test-servers.py), one behaviour per port: echo, echo fragmented by 3 bytes, silent, closing, refused;
- starts the witness Samba and the relay, runs MambaTest, then stops servers and relay whatever happens;
- `MAMBA_MACHINE=SE30` selects the SE/30.

Image `system608-reseau.hda`: the installed image (`etape2.hda`, original System file) plus the configured MacTCP; PRAM `pram-reseau.bin` (EtherTalk at `$E0`–`$E3`).

**Observed on 17 October 2026, Plus and SE/30 (System 6.0.8): 58 checks out of 58.**

| Test | Plus | SE/30 |
| --- | --- | --- |
| Echo, asynchronous receive | 23 bytes, 13,025 MambaTest loops during the wait | 23 bytes, 55,921 loops |
| Fragmented echo | reassembled in 4 `TCPRcv` | same |
| Silent host, 3 s delay | `commandTimeout` after 180 ticks, abort, stream released | same |
| Close by the server | `connectionClosing` (-23005), 0 bytes, stream released | same |
| Connection refused | `openFailed` in 1 to 12 ticks, no stream left | `openFailed` in 1 tick |
| SMB2 NEGOTIATE | dialect 2.1, status 0 | same |

These loops were counted under Snow v1.5.0. The NAT of Snow's main branch sends the echo back during the synchronous send, and the count drops to zero: the check now verifies that the receive is still pending when `TCPRcv` gives control back ([BN-05](bn-05-snow-main-branch.md)).

## Limits

- Bounded busy wait in the test application; in the extension, the end of a call will have to start the next one (deferred CmdDone), without a loop.
- No reconnection after a cut; no notification (`notifyProc`) used.
- `EGetInfo` on `.ENET0` returns a zero Ethernet address, although the emulated card has one; not explained.
- MacTCP settings entered by hand in the control panel; PRAM modified byte by byte.
- Network tried on Plus and SE/30 under 6.0.8 only; neither 6.0.7, nor 7.0.1, nor MacIP.

## Revisions

| Date | Revision |
| --- | --- |
| 17 October 2026 | Written. |
| 18 October 2026 | Filed by topic as NT-01; links and file names updated. |
| 19 October 2026 | Bench memory corrected: the emulated SE/30 has 8 MB. |
| 3 November 2026 | Bench paths updated: `scripts/samba.sh`, `scripts/samba/`, `scripts/netatalk/`; the libsmb2 probe is cited through ST-02. |
| 14 December 2026 | Asynchronous echo check changed with Snow's main branch ([BN-05](bn-05-snow-main-branch.md)). |
