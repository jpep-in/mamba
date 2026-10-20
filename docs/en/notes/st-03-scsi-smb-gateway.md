# ST-03 · SMB gateway through vendor-specific SCSI commands

[Français](../../fr/notes/st-03-scsi-smb-gateway.md)

Study. Status: BlueSCSI and wifi_da sources read; architecture proposed, nothing compiled or run.

## Problem

On a Macintosh Plus, Mamba's network traffic already goes through the SCSI bus: MacTCP talks to a DaynaPORT adapter, emulated by Snow or by a BlueSCSI ([Transport](../how-it-works/transport.md)). The 68000 then carries the TCP stack, the DaynaPORT driver, NTLMv2 authentication and the SMB2/3 client, in the resident memory measured in [MM-02](mm-02-memory-on-4mb-plus.md). SMB3 signing and encryption remain out of reach of an 8 MHz 68000.

Question studied: can a SCSI device with its own processor take over the whole network layer up to SMB, the Macintosh keeping only the external file system and a dialogue in vendor-specific SCSI commands?

## Sources read

**BlueSCSI v2**, repository `BlueSCSI/BlueSCSI-v2`, branch `main` at commit `5e64e3b`, on 18 October 2026: `src/BlueSCSI_Toolbox.cpp`, `src/BlueSCSI_Toolbox.h`, `lib/SCSI2SD/src/firmware/network.c` and `network.h`. The BlueSCSI v2 is built on an RP2040 microcontroller, or a Pico W for the Wi-Fi variant, with no operating system.

- **Toolbox.** Opcodes `0xD0` to `0xDA`, handled by the disk target: listing (`0xD0`) and count (`0xD2`) of the files in a directory of the SD card, `/shared` by default; reading a file in 4 KB blocks (`0xD1`), identified by its index in the listing; writing in three steps (`0xD3` open, `0xD4` data, `0xD5` close); CD image switching (`0xD7`, `0xD8`, `0xDA`); `0xD9` groups subcommands, among them `GET_CAPABILITIES`, which returns an API version (0) and capability flags. A listing entry is 40 bytes, names are limited to 32 characters, 100 files at most, a single directory level. The write offset of `0xD4` is applied with `seekCur`, so it is relative to the current position. The protocol has no network command.
- **Emulated DaynaPORT.** The network target answers INQUIRY as a Dayna adapter and accepts the DaynaPORT driver's commands: `0x08` packet read, `0x0A` write, `0x09` MAC address, `0x0C`, `0x0D` and `0x0E` for mode and filter. In `0x08`, `cdb[5]` tells polled mode (`0x80`, a single packet, old SCSI Manager or virtual memory present) from blind mode (`0xC0`, several packets). Maximum packet size: 1,520 bytes, 1,524 with the SCSI header; queue of 20 packets.
- **Wi-Fi commands.** Opcode `0x1C` on the DaynaPORT target, subcommand in `cdb[1]`: `SCAN` (1), `COMPLETE` (2), `SCAN_RESULTS` (3), `INFO` (4), `JOIN` (5). The network list holds 10 entries at most.

**wifi_da**, desk accessory by joshua stein, `amendhub.com/jcs/wifi_da`, file `scsi.c` read on 18 October 2026 (version not recorded). The DA walks IDs 0 to 7 with INQUIRY (`0x12`) and keeps the target whose vendor starts with `Dayna` and which answers `INFO`. It uses the old SCSI Manager, available under System 6: `SCSIGet`, `SCSISelect`, `SCSICmd`, `SCSIRead` with a TIB, `SCSIComplete` with a 300-tick timeout. A network scan follows a three-step pattern: `SCAN` starts the operation, `COMPLETE` is polled until it returns 1, `SCAN_RESULTS` reads the result into a 2,048-byte buffer.

Lessons:

1. A SCSI target can mix standard and vendor-specific commands; INQUIRY is enough to identify it.
2. The target cannot notify the Macintosh. A long operation is split into start, polling and result read, each transaction staying short.
3. The choice between polled and blind depends on the Macintosh's context and must be part of the protocol.

Not verified: PiSCSI, which runs Linux on a Raspberry Pi, is said to include a "host bridge" that already gives the X68000 a remote file system over SCSI. This recollection has not been checked in its sources.

## Proposed architecture

**Macintosh side.** Mamba's File Manager layer is kept: external file system hook, FSQueue reinsertion described in [Asynchronous calls](../how-it-works/asynchronous-calls.md), node table, Macintosh names. The lower layer (libsmb2, MacTCP transport, NTLM) is replaced by a client of vendor-specific SCSI commands.

**Device side.** Preferably a PiSCSI under Linux, with an added device type. The device opens the SMB session with a full client (the kernel's `cifs` module or libsmb2), keeps the account credentials, and serves Macintosh-level objects: catalog by stable node identifier, Finder Info, data fork and resource fork. Reading through AAPL, named streams or AppleDouble ([MF-03](mf-03-streams-without-aapl-and-appledouble.md)) then happens on the device. A BlueSCSI v2 fits less well: an SMB2/3 client within the memory of an RP2040 remains to be shown.

**Protocol.**

- Identification by INQUIRY, with its own vendor and product, then a capabilities command that returns the protocol version.
- A single vendor-specific opcode with a subcommand, outside `0xD0`–`0xDA` (Toolbox) and `0x1C` (Wi-Fi) in case BlueSCSI's firmware is to host it one day.
- Each request follows wifi_da's pattern: `SUBMIT` (data out, with a request number), `POLL` (pending or done, and response length), `FETCH` (data in). Waiting for the SMB server happens on the device, between two transactions, and the bus stays free.
- Polled or blind mode is carried by the CDB, as with the DaynaPORT's `0x08`.
- A write is confirmed to the Macintosh only after the SMB server's response. The request number lets a lost command be replayed without running it twice.

This transport would be added next to the MacTCP path without replacing it: an SE/30 with an Ethernet card does not need it, and Mamba remains a native SMB client wherever the hardware allows.

## Expected gains

These gains are assumed, not measured.

- No TCP stack, DaynaPORT driver, MD4 or HMAC-MD5 on the 68000; smaller resident memory.
- SMB3 signing and encryption, servers that require them, discovery and reconnection handled by the device.
- Fewer bytes per read on the bus: no Ethernet, IP, TCP and SMB headers, no checksums computed by the Macintosh.
- No password in the Macintosh's memory.

## Risks

1. **SCSI Manager calling context.** Mamba resumes an asynchronous request from a VBL task, hence at interrupt level, and the hook can be called from `CmdDone` in that same context. It remains to be established, in Inside Macintosh and by experiment, whether the old SCSI Manager may be called at that level, and what `SCSIGet` returns when the startup disk's driver or the DaynaPORT driver holds the bus. This question decides feasibility.
2. **Bus sharing.** During each transaction the startup disk waits. Transfer sizes must be bounded and waiting for the server must stay off the bus.
3. **Blind transfers on the Plus.** The Plus's controller expects the target to keep up with the pace it sets. A slow target in blind mode can lose data. The mode must be chosen per machine and verified.
4. **Integrity.** A device that restarts in the middle of a write must never let the Macintosh believe the write succeeded. Hence confirmation after the server's response and request numbers.
5. **Hardware dependency and scope.** A specific device is required, with software maintained beside the extension. The protocol has to be designed and versioned.
6. **Test bench.** Snow emulates a DaynaPORT but not a vendor-specific target. It would have to be modified, or tests run on hardware.

To rule out: presenting the share to the Macintosh as an HFS disk image served by the device. The device and the Macintosh would both write into the same HFS volume, which would corrupt it.

## Decisive experiment

**E1, calling context (under Snow).** From Mamba's hook, in each of its contexts (synchronous call, asynchronous call resumed by the VBL task), send INQUIRY to a free SCSI ID while the startup disk is reading. Record the code returned by `SCSIGet` and `SCSISelect`, and check the disk's integrity after the test. Expected result: a context where the call succeeds without disturbing the disk, or proof that transactions must be deferred away from interrupt level.

**E2, throughput (on a real Plus, System 6.0.8).** A minimal PiSCSI target that answers a vendor-specific read command with N bytes, N from 512 bytes to 32 KB, in polled then blind mode. Compare with Mamba's read throughput over DaynaPORT on the same Plus.

Criterion: E1 must establish a safe context, otherwise the option is dropped. E2 then decides whether a second transport is worth its maintenance.

## Revisions

| Date | Revision |
| --- | --- |
| 18 October 2026 | Written. |
