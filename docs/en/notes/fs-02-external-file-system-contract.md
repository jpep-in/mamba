# FS-02 · The external file system contract, from the sources

[Français](../../fr/notes/fs-02-external-file-system-contract.md)

Reading of the SuperMario ROM sources (9 February 1994) and of Inside Macintosh II, without reusing any code. Status: found in the sources.

Read on 16 October 2026, read-only and without reusing code: SuperMario ROM sources of 9 February 1994 (`reference/supermario` of Okapia, unlicensed Apple code) and Inside Macintosh II, "Using an External File System" (II-128 to II-129). The 1994 ROM is later than the Plus's; its comments nevertheless describe a contract stable since 1985–1987.

- **Call point** (`OS/HFS/TFS.a`, `cd_CkExtFS`): in **`CmdDone`**, if the result is `ExtFSErr`, or `NoMacDskErr` for `_MountVol` after `ReqstVol` (`$3EE`) has been cleared. The hook is called by `jsr`: the return address is the rest of CmdDone, which then posts `D0` into `ioResult`, removes the request from the queue and calls the completion routine. The System 6 code at `$E1CE` is a replacement for this passage.
- **Inputs** (`OS/HFS/FileMgrHooks.a`, `ExtFSHookPatch`): `D0.w` = `ExtFSErr` or the selector for `$Ax60`, A0 = caller's block, **D1 = free FCB prepared by the File Manager, for `Open` only**, A3 = WDCB if any. The `ioTrap` word is restored before the call.
- **Registers**: according to the unpublished chapter 21 of Inside Macintosh IV quoted by this comment, an external file system may modify only **D1, D2, A0 and A1**.
- **Result**: 0 if the call is handled, `ExtFSErr` if it is not; any other error is returned as is.
- **Drives**: `FindDrive` (`OS/HFS/TFSVOL.a`) returns `ExtFSErr` when **`dQFSID`** is non-zero; Inside Macintosh II asks the external file system to enter its drives in the drive queue. `MountVol` on such a drive therefore reaches the hook without HFS reading the disk or allocating a VCB.
- **Structures** (IM II): the external file system provides its VCB, linked into the VCB queue, and one FCB per access path; `SetVol`, `GetVol` and `GetVolInfo` are served by the File Manager.
- **Asynchrony and reentrancy** (`FileMgrHooks.a`): for an asynchronous call, AppleShare saves the return address, removes the block from the queue, releases `FSBusy`, then later jumps to the saved address. CmdDone must therefore stay reentrant.

## Mounting, opening and refnums

Read in `TFSVOL.a`, `TFSDIR1.a`, `TFSDIR3.a` and `TFSRFN2.a` (SuperMario, 1994):

- **`FindDrive`**: returns `ExtFSErr` if the drive's `dQFSID` is non-zero (change of 1 June 1983, thus earlier than the Plus ROMs). `MountVol` then goes into CmdDone without reading the disk or allocating a VCB.
- **Target volume**: resolving the volume (`DtrmVol`) and resolving a refnum (`RfNCall`) store the VCB in **`ReqstVol`** (`$3EE`); `CkExtFS` returns `ExtFSErr` if `vcbFSID` is non-zero, and `ExtOffLinCk` returns `VolOffLinErr` if `vcbDrvNum` is 0. The external file system therefore recognises its requests by `ReqstVol` = its VCB. For `MountVol`, `ReqstVol` is cleared and the drive is read from `ioVRefNum`.
- **Valid refnum** (`CkFileRfn`): (number mod `FSFCBLen`) = 2, number below the length of the FCB buffer, `fcbFlNum` non-zero; otherwise `rfNumErr` or `fnOpnErr`, without calling the external file system.
- **`Open`** (`FileOpen`): the File Manager picks a free FCB (otherwise `tmfoErr`), writes its offset into `ioRefNum` and its address into D1, then looks up the file. For an external volume, it **clears `ioRefNum`** (`OpnErrExit`) before CmdDone: the external file system writes `ioRefNum` = D1 − `FCBSPtr` and fills the FCB, already cleared at least in the 1994 ROM.
- **Protected volume**: an `Open` for writing succeeds on a locked HFS volume, the error arriving only at the write. Mamba refuses earlier (`wPrErr` as soon as the file is opened for writing), a deliberate choice for a read-only volume.

## Revisions

| Date | Revision |
| --- | --- |
| 16 October 2026 | Written. |
| 18 October 2026 | Filed by topic as FS-02; links and file names updated. |
