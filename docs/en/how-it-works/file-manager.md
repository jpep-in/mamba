# Volume and File Manager

[Français](../../fr/how-it-works/file-manager.md)

This page describes the contract that binds an external file system to the System 6 File Manager, and how Mamba fulfils it: receiving requests, recognising its volumes, answering, and passing on the requests that do not concern it.

## Macintosh concepts

**Parameter block.** An application calls the File Manager through a trap (`_Read`, `_Open`, `_GetCatInfo`…), passing in A0 the address of a parameter block. The block describes the request: volume (`ioVRefNum`), open file (`ioRefNum`), name, buffer, position. The File Manager writes the result (`ioResult`) and the requested values into it. The calls of the HFS package all go through the `_HFSDispatch` trap (`$A260`), with a selector in D0.

**FSQueue.** The File Manager handles one request at a time. Incoming requests form a queue, the FSQueue, whose header is in low memory (`$360`); its flags word, `FSBusy`, indicates that a request is in progress. The request at the head of the queue is executed; at its end, the `CmdDone` routine posts the result, removes the request, calls its completion routine if any and starts the next one.

**Drive queue, VCB and FCB.** A mounted volume is described by a VCB (Volume Control Block), linked into the VCB queue. Each open file occupies an FCB (File Control Block) in an array shared by all volumes; its `ioRefNum` is the offset of that FCB in the array. A volume is mounted on a drive, entered in the drive queue. A working directory (WDCB) associates a fictitious volume number with a folder; the Finder and Standard File use it as a shortcut to a folder.

**Routing to an external file system.** A drive whose `dQFSID` field is non-zero does not belong to HFS: `MountVol` on this drive is not handled by HFS. Likewise, any request aimed at a volume whose `vcbFSID` is non-zero, or at a file open on such a volume, fails in HFS with `extFSErr`. In that case, `CmdDone` calls the routine designated by `ToExtFS` before ending the request. The File Manager has stored the target VCB in `ReqstVol` (`$3EE`).

**What the hook receives** (ROM sources and Inside Macintosh II, [contract](../notes/fs-02-external-file-system-contract.md)):

| Register | Content |
| --- | --- |
| D0 | `extFSErr` (-58) for an ordinary trap, the selector for `_HFSDispatch` |
| A0 | Caller's parameter block |
| D1 | Free FCB prepared by the File Manager, for `Open` only |
| A3 | Target WDCB, for `GetVolInfo` on a working directory |
| Stack | Return address into `CmdDone` |

The hook returns its result in D0: `noErr` or an error if the request is handled, `extFSErr` if it is not. It may modify only D1, D2, A0 and A1. It runs on the File Manager's stack, inside the processing of the FSQueue: it must neither call the File Manager again nor call the Memory Manager.

**Hook chain.** Several external file systems can coexist, AppleShare for instance. Each keeps the previous address of `ToExtFS` and jumps to it to pass on a request that does not concern it. This jump must leave the stack and registers intact: a call by `bsr` would shift the stack and "break the system", according to the comment in `FileMgrHooks.a`.

## Mamba's design

```mermaid
flowchart TD
    Start["CmdDone calls ToExtFS"] --> Mount{"MountVol on one<br/>of Mamba's drives?"}
    Mount -- yes --> Serve["Volume concerned:<br/>mounts the VCB"]
    Mount -- no --> Mine{"ReqstVol designates<br/>one of Mamba's VCBs?"}
    Mine -- yes --> Answer["Volume concerned:<br/>serves the request"]
    Mine -- no --> Pass["Jump to the old hook,<br/>registers intact"]
    Answer --> Result{"Asynchronous call<br/>to defer?"}
    Result -- no --> Return["D0 = result, rts to CmdDone"]
    Result -- yes --> Defer["Deferred CmdDone<br/>(Asynchronous calls)"]
```

**Hook entry.** The entry, written in assembly in [hook.c](../../../src/extension/hook.c), reserves a jump slot below the saved registers. It then calls `mamba_hook_dispatch`, which returns 0 to pass on, 1 for a request handled, 2 for a deferred asynchronous call. To pass on, the old value of `ToExtFS` is written into the jump slot, the registers are restored, and `rts` jumps to the old hook with the original stack. If no hook preceded Mamba, the request receives `extFSErr`.

**Recognising requests.** Each Mamba volume has its own drive (`dQFSID` = `'MM'`) and VCB (`vcbFSID` = `'MM'`). A request belongs to it if it is a `MountVol` on its drive, or if `ReqstVol` designates its VCB. Calls by refnum (`Read`, `Close`, `GetEOF`…) carry `ioVRefNum` 0: only `ReqstVol`, filled from the FCB, then designates the volume.

**Mounting.** Mounting performs no disk read: the volume prepares its VCB and inserts it into the VCB queue. The VCB carries the HFS signature `$4244`: with another signature, the Finder treats the volume as flat and does not see its folders ([tree and names](../notes/fs-05-tree-and-names.md)).

**Opening.** For `Open` and `OpenRF`, the File Manager has chosen a free FCB and passed it in D1. Mamba writes the file number, the VCB, the size and the access rights into it, then places the offset of that FCB in `ioRefNum`.

**Working directories.** `OpenWD` creates or reuses a WDCB through the `SetupWDCB` call (selector `$0D` of `_HFSDispatch`), added in 1985 for external file systems; this call does not go through the FSQueue and can therefore be made from the hook. `CloseWD` clears the WDCB received in D1. `GetVolInfo` on a working directory returns the folder's valence, which the File Manager does not compute for an external volume.

**Default directory.** `HSetVol` (`$A215`) reaches the hook once the volume is determined: HFS does not resolve a pathname on an external volume. The volume itself resolves the folder named by `ioVRefNum`, `ioDirID` and `ioNamePtr`, returns `dirNFErr` for a file, then calls `SetupDef` (selector `$0E` of `_HFSDispatch`), the "raw" call provided in 1985 for external file systems alongside `SetupWDCB`. `SetupDef` fills in `DefVCBPtr`, the default WDCB (volume, dirID, `ioWDProcID`, no catalog hint) and `DefVRefNum`, which receives the volume's vRefNum and never a WD refnum, as on an HFS volume. `HGetVol` and `GetVol` are then served by the File Manager alone, and a relative name with `ioVRefNum` 0 starts from the default directory ([HSetVol](../notes/fs-08-hsetvol-default-directory.md)).

**Checks left to the volume.** For an external volume, the File Manager checks neither the FCB's write rights nor the volume lock: it passes the request on before these tests ([writing](../notes/fs-06-writing-on-ram-volume.md)). Mamba itself returns `wrPermErr`, `wPrErr` or `vLckdErr`. It also writes 0 into `ioACUser`, the AppleShare privileges byte returned by `GetCatInfo`: left untouched, the caller's byte greyed out Standard File's Save button. The SMB volume, being read-only, returns `wPrErr` to every modifying operation.

**Positioning and newline mode.** For a file open on an external volume, the ROM's `_Read` maps the refnum and hands the request to `ToExtFS` before positioning it: neither the checks of `Seek` nor the newline loop are run. Each Mamba volume does them itself, as HFS does under System 6.0.8. A negative `ioReqCount` gives `paramErr`. A negative position gives `posErr` and still becomes the mark. A position past the logical EOF moves the mark and `ioPosOffset` to the EOF and gives `eofErr`. When bit 7 of `ioPosMode` is set, the read stops after the character held in the high byte of `ioPosMode`; `ioActCount` counts that character and the result is `noErr`. `SetFPos` follows the same rules as a read of zero bytes; `GetFPos` returns the mark as it is, with `noErr`. On a negative count, HFS writes into the mark a register that `Seek` has not loaded yet; Mamba leaves the mark unchanged ([read edge cases](../notes/fs-09-read-edge-cases.md)).

**Calls served by the File Manager alone.** Some requests never reach the hook: `GetVInfo` is served from the VCB, and an unmount refused because a file is open is decided by the File Manager. The VCB fields are therefore part of the interface ([observation](../notes/fs-01-toextfs-observation.md)).

## Choices

**A drive of its own rather than taking over a non-Macintosh disk.** The first approach claimed a floppy refused by HFS (`noMacDskErr`) and read its block 0 from the hook. The Macintosh then hung in ROM, probably because the nested read overwrote a File Manager return address ([hang](../notes/fs-03-mount-hang-nomacdskerr.md)). Mamba now enters its own drive, with a non-zero `dQFSID`: `MountVol` reaches the hook without any I/O. This design need not be reconsidered as long as mounting requires no read.

**No File Manager I/O from the hook.** The hook runs during `CmdDone`; a nested request is forbidden there. The only exceptions are the "raw" calls provided for this purpose, `SetupWDCB` and `SetupDef`.

**A jump rather than a call to the old hook.** Passing on leaves the next hook exactly the stack and registers it would have received from the File Manager. Checked with AppleShare present and with a test hook chained above Mamba ([coexistence](../notes/fs-07-uninstall-and-appleshare.md)).

**Early refusal of writing.** On a locked HFS volume, `Open` for writing succeeds and the error appears only at the write. The SMB volume refuses as soon as the file is opened, which informs the application earlier; TeachText then opens the document read-only ([real Finder](../notes/fn-01-real-finder.md)).

## Limits

- The expected preserved registers and the dispatch behaviour have been checked only on the Plus and SE/30 ROMs, under emulation.
- Coexistence with an AFP volume actually mounted by AppleShare has not been tried yet.
- The full list of calls the File Manager serves without going through the hook remains to be established.


## Notes

- [FS-01 · Observing `ToExtFS` under System 6](../notes/fs-01-toextfs-observation.md)
- [FS-02 · The external file system contract, from the sources](../notes/fs-02-external-file-system-contract.md)
- [FS-03 · Mount hang through `NoMacDskErr`](../notes/fs-03-mount-hang-nomacdskerr.md)
- [FS-04 · RAM volume served read-only (M1)](../notes/fs-04-ram-volume-read-only.md)
- [FS-05 · Tree and names](../notes/fs-05-tree-and-names.md)
- [FS-06 · Writing on the RAM volume](../notes/fs-06-writing-on-ram-volume.md)
- [FS-07 · Uninstall and coexistence with AppleShare](../notes/fs-07-uninstall-and-appleshare.md)
- [FS-08 · `HSetVol` and the default directory](../notes/fs-08-hsetvol-default-directory.md)
- [FS-09 · `_Read` edge cases: count, position, newline mode](../notes/fs-09-read-edge-cases.md)
