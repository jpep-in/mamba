# FS-01 · Observing `ToExtFS` under System 6

[Français](../../fr/notes/fs-01-toextfs-observation.md)

Bench: Snow v1.5.0, Macintosh Plus, 4 MB, "6.0.8" image (`SysEnvirons`: `$0607`). Inside Macintosh IV-182 refers to a separate Apple document that could not be found; this note and the next one reconstruct it from observation and from period sources. Status: run in emulation; some conclusions are deduced from disassembled code, as indicated.

## Bench and method

Snow v1.5.0 driven by [snow-runner](../../../tools/snow-runner/README.md), Mac Plus (ROM v3 `4D1F8172`) and SE, 4 MB, `boot608.hda` image without Responder; `SysEnvirons` reports system `$0607` on it. [MambaTest](../../../src/test_app) writes its diagnostic on the modem port; [scripts/snow-bench.sh](../../../scripts/snow-bench.sh) installs it as the Finder and accepts `MAMBA_REMOVE` to remove files from the System Folder. Tracing breakpoints (`--break`, `--watch`) record the registers, the block pointed to by A0 and the top of the stack, then resume execution; `--dump` dumps a memory area, disassembled with `m68k-apple-macos-objdump -b binary -m m68k:68000`.

Typical command for observing the hook:

```bash
scripts/snow-bench.sh build/retro68/MambaTest.bin --floppy build/snow/banc/non-mac-800k.dsk --floppy-after attente-disquette --break 3F8482
```

The floppy image is a file of 819,200 zero bytes (`head -c 819200 /dev/zero`).

## Findings

| Subject | Observation | Status |
| --- | --- | --- |
| Initial value | The ROM writes `$FFFFFFFF` into `ToExtFS` (`$3F2`) at startup (access at `$0040035C`) | Observed |
| No external file system | Without the AppleShare file, `ToExtFS` stays `$FFFFFFFF` and `.AFPTranslator` is absent | Observed |
| Installation by AppleShare | With AppleShare, `ToExtFS` = `$003F8482`, in an area reserved at the top of memory: `BufPtr` goes from `$3FA700` to `$3F7E82` (10,366 bytes). Two consecutive accesses to `$3F2` while INITs load (`$20970`, `$20974`, `A2 = $003F8482`): reading the old value, then writing | Observed; chaining to the old value is deduced |
| Read on every call | System 6 code in RAM, system heap, `$E1CE`–`$E258`: reads `ToExtFS` again on every File Manager request (252 accesses during one run) | Observed |
| "No system" condition | `move.l $3F2,D2 ; ble`: a zero or negative value means no external file system is installed | Observed in the disassembled code |
| Current request | A0 = `FSQHead` (`$362`); the code requires `qType` = 5 at offset 4 | Observed in the disassembled code |
| Internal chained hook | Before `ToExtFS`, the same code calls an address stored at `$E1CA` if it is positive; it was `$FFFFFFFF` | Observed; role to be established |
| Non-Macintosh disk | If HFS returns `noMacDskErr` (-57), `ToExtFS` is called with `D0 = extFSErr` (-58) and `$3EE` cleared; if `D0` comes back as -58, error -57 is restored | Observed in the code; checked by the call below |
| External `_Close` | If the result is -58 and `ioTrap` = `$A001` (`_Close`), `ToExtFS` is called; an answer of -124 (`volGoneErr`) leads to processing of the FCB (`FCBSPtr` + `ioRefNum`) | Observed in the code, not executed |
| Actual call observed | `PBMountVol` on drive 1 holding a floppy of zeros: entry at `$3F8482` with `D0 = -58`, A0 = block (`qType` 5, `ioTrap` `$A00F`, `ioCmdAddr` `$00402E4C` in ROM, `ioResult` 1, `ioVRefNum` 1), return to `$E202`, A7 = `$3F7032`. AppleShare declines (-58); the application receives -57 | Observed |
| Stack during the call | A7 is at the top of memory (`$3F7032`), not on the application stack: the File Manager works on its own stack | Observed; available size to be measured |
| Calls that do not reach the hook | Nonexistent volume (-35), missing file (-43), `PBMountVol` on an empty drive (-65), `PBHGetVolParms` on the local volume (-50, with or without AppleShare): no pass through `$3F8482` | Observed |

## External volume claimed: MambaTrace

[MambaTrace](../../../src/extension), a 5.1 KB extension, chains itself to `ToExtFS` at startup, records every call and claims the floppy whose block 0 begins with `MAMBA-DISQUE`. It reads that block through the drive's driver, then inserts a VCB prepared in advance: volume "Mamba", `vRefNum` -77, `vcbFSID` `'MM'`, locked. Any other request on this volume receives `extFSErr`. The log is published in `vcbFndrInfo` and read back by MambaTest.

```bash
MAMBA_REMOVE=AppleShare MAMBA_EXTENSIONS=build/retro68/MambaTrace.bin scripts/snow-bench.sh build/retro68/MambaTest.bin --floppy build/snow/banc/disque-mamba-800k.dsk --floppy-after attente-disquette
```

The floppy is an 819,200-byte file beginning with `MAMBA-DISQUE`, the rest zero. Observed on 16 October 2026, on the Plus, without AppleShare (old hook `$FFFFFFFF`):

| Application call | Arrival in the hook | Return to the application |
| --- | --- | --- |
| `PBMountVol` drive 1 | `_MountVol` (`$A00F`), `D0` = -58, return `$E202` (System 6 code in RAM); claimed | `noErr`; the VCB is in the VCB queue |
| `PBHGetVInfo` on -77 | **none**: the File Manager answers from the VCB | `noErr` |
| `PBHGetVolParms` on -77 | **none** | `paramErr` (-50): call absent without AppleShare's patch (IM V-386) |
| `PBGetCatInfo` index 1, folder 2 | `_HFSDispatch` (`$A260`), **`D0` = 9, the selector**, return `$00402A26` (ROM) | -58, our answer unchanged |
| `PBHOpen` "Lisez-moi" | `$A200`, `D0` = -58, return `$00402A26`, name present in the block | -58 |
| `PBFlushVol` | `$A013`, `D0` = -58, return `$00402A26` | -58 |
| `PBUnmountVol` | `$A00E`, `D0` = -58, return `$00402A26` | -58; the VCB stays queued |

In every case, A0 designates the caller's block: `qType` 5, `ioResult` 1 (in progress), `ioVRefNum` as passed (-77).

Lessons:
- Requests aimed at an external volume go through a common point in the ROM (return `$00402A26`), distinct from the System 6 code in RAM, which only handles mounting a non-Macintosh disk and closing.
- `D0` carries -58 for ordinary traps and the **selector** for `_HFSDispatch`: the external file system must decode both.
- Some requests never reach it: `GetVInfo` is served from the VCB. The VCB fields (file count, blocks, dates, attributes) are therefore part of the interface.
- The result returned in `D0` reaches the application unchanged, for the synchronous calls observed.

## Consequences for Mamba

- Install Mamba by chaining the old value of `ToExtFS`, and hand back control with `D0 = extFSErr` for any request that does not concern it, as AppleShare does.
- The code called runs on the File Manager's stack and inside its queue processing: no reentry into the File Manager, no Memory Manager allocation.
- AppleShare's residence above `BufPtr` is a model to evaluate for Mamba's resident code, the system heap having only 16 to 19 KB free.

## To check

- ROM code around `$00402A26`: dispatch table, registers passed besides D0 and A0, handling of a result other than -58.
- Asynchronous calls: provoke the fallback (requests queued behind the deferred call), try a wait while the Finder copies a local file, check the dispatch and `$402A26` on the SE/30 and System 6.0.7 ROMs.
- Coexistence with an AFP volume actually mounted by AppleShare (Netatalk server) while the Mamba volume is served.
- Calls not passed on: full list of what the File Manager serves itself from the VCB or the FCBs.
- Role of `$3EE`, of the internal hook at `$E1CA`, and exact origin of the code at `$E1CE` (resource of the System file).
- Expected preserved registers and differences on a real System 6.0.7, the SE/30 and System 7.

## Revisions

| Date | Revision |
| --- | --- |
| 16 October 2026 | Written. |
| 18 October 2026 | Filed by topic as FS-01; links and file names updated. |
