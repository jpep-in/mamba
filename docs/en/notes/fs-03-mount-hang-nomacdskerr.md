# FS-03 · Mount hang through `NoMacDskErr`

[Français](../../fr/notes/fs-03-mount-hang-nomacdskerr.md)

Bench: Snow v1.5.0, Macintosh Plus, 4 MB, "6.0.8" image (`SysEnvirons`: `$0607`). Status: run in emulation; cause not proven.

Observed on 16 October 2026 with the version of MambaTrace that serves the volume (M1, not validated): `PBMountVol` on the marked floppy enters the hook, which reads block 0 with `_Read`, then inserts its VCB and returns `noErr`; the Mac then loops in ROM (`$403010`), on an aberrant link address (`$60C860C8`), with no further trap. The older observation version also hangs with the current MambaTest: the fault does not come from the M1 service.

Main hypothesis, not proven: the System 6 code at `$E1CE` stores its return address in a single location (`$E1C6`); the nested read made in the hook, in the middle of CmdDone, overwrites it. On the first pass of the loop, A1 is `$E1C6` and D0 holds instruction bytes (`$4EF90002`), which is consistent.

**Revised design, validated (see [the RAM volume](fs-04-ram-volume-read-only.md)):** stop diverting `NoMacDskErr` and do no nested input/output in the hook. MambaTrace will enter its own drive with `dQFSID` = `'MM'`, and `PBMountVol` on that drive will mount the M1 RAM volume without a floppy. `Open` will use the FCB provided in D1.

## Revisions

| Date | Revision |
| --- | --- |
| 16 October 2026 | Written. |
| 18 October 2026 | Filed by topic as FS-03; links and file names updated. |
