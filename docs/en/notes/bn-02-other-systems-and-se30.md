# BN-02 · Other systems and the SE/30

[Français](../../fr/notes/bn-02-other-systems-and-se30.md)

Bench: Snow v1.5.0, Plus with 4 MB and SE/30 with 8 MB, System 6.0.8, 6.0.7 and 7.0.1, AppleShare present. Status: run in emulation.

**Bench** (16 October 2026):
- "System 6.0.7 HD" and "System 7.0.1 HD" images from the [Infinite Mac](https://github.com/mihaip/infinite-mac/tree/main/Images) repository (SHA-256 `4a0c33fc…` and `b0132804…`). These are bare HFS volumes, which [scripts/partition-image.py](../../../scripts/partition-image.py) wraps in the partition map and driver of `boot608.hda`, since Snow requires a partitioned SCSI disk.
- SE/30: ROM `97221136`, option `--model SE30` and video ROM `se30-video.rom` (32 KB, same repository), which Snow requires for this model.
- [scripts/snow-matrix.sh](../../../scripts/snow-matrix.sh) runs MambaTest on Plus and SE/30 × 6.0.8, 6.0.7 and 7.0.1, AppleShare present.
- Under System 7, `snow-bench.sh` copies the extension into `System Folder:Extensions`.

**Observed**:
- **36 checks out of 36 in all six cells.**
- Under 7.0.1, `ToExtFS` stays `$FFFFFFFF` even with AppleShare in Extensions; the image also contains the File System Manager and File Sharing.
- The 7.0.1 Finder displays the volume with the driver's icon and opens its window: "2 items", "8 MB in disk", "zero K available", padlock. On the Plus, this image's QuickTime extension first shows an alert (machine not supported).
- On the SE/30 under 6.0.8, Finder navigation and Get Info are identical to the Plus.
- On the SE/30, a `Close` of a Mamba file arrives through the System 6 code in RAM (`$143BE`).

**Defect found by the SE/30**: bus error, format B exception frame, PC in MambaTrace's `record()`. The log copied the name pointed to by `ioNamePtr`, which `FSClose` leaves uninitialised (`$6BC4007F`). On the Plus, the address wraps around in 24 bits and the read succeeds; on the SE/30 it causes a bus error. The log no longer reads `ioNamePtr` for calls by refnum, nor beyond `MemTop`.

**Bench defect**: snow-runner converted milliseconds into cycles at 7.83 MHz. On the SE/30 (15.67 MHz), clicks, keys and screenshots arrived twice too early and presses were too short for ADB. The conversion now depends on the model.

## Revisions

| Date | Revision |
| --- | --- |
| 16 October 2026 | Written. |
| 18 October 2026 | Filed by topic as BN-02; links and file names updated. |
| 19 October 2026 | Bench memory corrected: the emulated SE/30 has 8 MB. |
