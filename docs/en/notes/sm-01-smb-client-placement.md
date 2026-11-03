# SM-01 · Where and when to run the SMB client

[Français](../../fr/notes/sm-01-smb-client-placement.md)

Decision note. Status: option C chosen, run in emulation through the experiments listed below; moving to B remains subject to the criteria at the end of the note.

## Problem

The Mamba volume must be served over SMB: each File Manager request (`GetCatInfo`, `Open`, `Read`…) becomes one or more SMB requests through libsmb2, over the asynchronous MacTCP transport ([libsmb2 on MacTCP](nt-02-libsmb2-on-mactcp.md)). Three constraints, observed in this repository:

1. **No background processing under System 6 without MultiFinder.** Only the extension, its drivers and its interrupt tasks run while the Finder or an application is active. libsmb2 must therefore live in the resident code.
2. **A synchronous request blocks the application in the File Manager.** The caller of a `PBReadSync` loops on `ioResult` without calling `SystemTask`. A driver that only receives time through `accRun` (`dNeedTime`) therefore does not run during this wait.
3. **The hook runs inside `CmdDone`**, with the File Manager busy; reentering the File Manager there is forbidden. MacTCP completion routines and VBL tasks run at interrupt level, where the Memory Manager is forbidden.

libsmb2 allocates a lot: from 225 to 643 allocations per session, with peaks of 34 to 81 KB on the host ([probe](https://github.com/jpep-in/mamba/blob/4673f40/experiments/libsmb2/README.md)). Its code paths also call `time()`, and stdio for `NTLM_USER_FILE`.

## Options

**A. The driver's periodic time** (`accRun` through `SystemTask`). Simple, but ruled out by constraint 2: a synchronous read would wait forever.

**B. Everything at interrupt level**, in the manner of AppleShare over ATP. libsmb2 is driven by MacTCP's completion routines and by a VBL task, with a private allocator and without any trap that moves memory. It is the only route that also serves asynchronous calls without blocking. Costs:
- all of libsmb2's code runs at interrupt level, including NTLM hashing and signing;
- a private stack is needed (frames of more than 2 KB);
- every path that calls a forbidden trap must be neutralised.

**C. Synchronous pumping in the hook, then B for asynchronous calls.**
- For a synchronous request, the hook (application level, File Manager busy) runs libsmb2 and MacTCP until the reply, with a bounded delay, then returns the result as today.
- MacTCP's completion routines keep running meanwhile: the loop only observes their state.
- libsmb2 allocates in a **block** of its own, a nonrelocatable block taken from the system heap at startup and sub-allocated by Mamba, with no Memory Manager call during the request.
- Other volumes wait during this time, as for any synchronous request to a slow volume.
- Asynchronous requests are first served the same way, with an immediate CmdDone, then move to B.

## Proposal

Start with **C**, because it quickly gives a real volume and its building blocks also serve B. All three will be needed in any case:
- the libsmb2 block, without the Memory Manager;
- libsmb2 linked into the INIT;
- the connection carried by the `.Mamba` driver.

The connection to the share is first requested by an application: a `Control` call to the `.Mamba` driver, in the manner of the Chooser for AppleShare. It is not made at startup, where MacTCP is not necessarily ready.

## Experiments

The proposal was tested by the following experiments, each recorded in its own note:

- [MM-01, libsmb2 block](mm-01-libsmb2-block.md)
- [SM-02, resident client](sm-02-resident-client.md)
- [SM-03, SMB volume](sm-03-smb-volume.md)
- [SM-04, chunked listing and read-ahead](sm-04-chunked-listing-and-read-ahead.md)
- [MF-01, subfolders and Macintosh metadata](mf-01-subfolders-and-metadata.md)
- [MF-02, extension table](mf-02-extension-table.md)
- [FN-03, folder opening performance](fn-03-folder-opening-performance.md)
- [SM-05, node table eviction](sm-05-node-eviction.md)
- [SM-06, disconnection and network loss](sm-06-disconnection-and-network-loss.md)
- [MM-02, memory on a 4 MB Plus](mm-02-memory-on-4mb-plus.md)
- [MM-03, production profile](mm-03-production-profile.md)

## Criteria for moving to B

If a synchronous request holds the File Manager too long (a wait of several seconds visible in the Finder), or if the asynchronous calls of the chosen applications require it.

## Revisions

| Date | Revision |
| --- | --- |
| 17 October 2026 | Written. |
| 18 October 2026 | Filed by topic as SM-01; links and file names updated. |
| 3 November 2026 | Bench paths updated: `scripts/samba.sh`, `scripts/samba/`, `scripts/netatalk/`; the libsmb2 probe is cited through ST-02. |
