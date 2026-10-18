# AS-01 · Asynchronous read and deferred CmdDone

[Français](../../fr/notes/as-01-asynchronous-read.md)

Bench: Snow v1.5.0, Macintosh Plus, 4 MB, "6.0.8" image (`SysEnvirons`: `$0607`). With and without AppleShare. Status: run in emulation.

**Sources** (read-only, no code reused): `OS/HFS/FileMgrHooks.a` of SuperMario, figure 1 of the `ExtFSHookPatch` comment, and the rest of CmdDone in the Plus ROM (`$402A26`, disassembled under Snow).

- The hook is called by `jsr` from CmdDone: **the top of the stack is the address of `CmdDone`**, below which lies the caller's context. For an `Async` call, `ioResult` is already 1.
- For an asynchronous call, AppleShare pops this address and keeps it, then returns by `rts`, which leads straight back to the **async context** (the dispatcher returns `noErr` to the application, the request remaining in progress). Later, once the network reply has arrived, it places the result in `D0` and **jumps** to the saved address.
- The rest at `$402A26` uses only `D0`: it releases `FSBusy` (`$360`), removes the head of `FSQHead` (`$362`), posts `ioResult`, calls `ioCompletion` (A0 = block), then starts the next request and ends with `rts`. The jump must therefore be made from a context that accepts this `rts`: MambaTrace does it by `jsr` from a VBL task.
- AppleShare additionally takes the parameter block off the head of the FSQueue and clears `FSBusy`, so that the File Manager can serve other calls during the wait. Later, "after kindly making sure that the File System isn't busy", it jumps to the saved address (`FileMgrHooks.a`, "Reentrancy"). Since the rest at `$402A26` removes `FSQHead`, the parameter block must by then be back at the head of the queue.
- Dispatch in the Plus ROM (`$402912`–`$402958`, disassembled): `FSBusy` is the flags word of the FSQueue header (`$360`, head `$362`, tail `$366`). `FSQueue` adds the request with `Enqueue`, sets bit 0 of `FSBusy` if it was free, then calls `ioCmdAddr` of `FSQHead` by `jsr`, with A6 = HFS stack. The routine ends in CmdDone, which returns by `rts` to the dispatch.
- Vertical Retrace Manager (`OS/VerticalRetraceMgr.a`, `RunVBLs`): `vblCount` is decremented on every tick; at 0, the task is called, then **removed from the VBL queue** if it left `vblCount` at 0. A task installed with `vblCount` = 0 is therefore not dormant: its count becomes `$FFFF`. With `vblPhase` = 0, the 1994 version keeps `vblCount` as is (fix `<C204>`). The Plus ROM recomputes the initial count according to the phase: 45 and 56 ticks observed for 30 requested.

**Implementation**:
- **Waiting.** For a `Read` whose `ioTrap` carries the `Async` bit (`$0400`), MambaTrace copies the data at once, keeps the result and returns 2 to the hook's assembly code. That code puts 0 in the saved `D0`, restores the registers, pops the CmdDone address into `mamba_cmddone` and executes `rts`.
- **Releasing the File Manager.** Just before, with interrupts masked, if the parameter block is alone in the FSQueue, MambaTrace takes it off the queue and sets `FSBusy` to 0. Otherwise it keeps the File Manager busy: nobody would start the following requests before the next call.
- **Single wake-up.** A VBL task is installed for this single wake-up (`VInstall`, then `vblCount` set again to 30 with interrupts masked); the system then removes it.
- **File Manager idle on wake-up.** MambaTrace puts the parameter block back at the head, sets `FSBusy`, then calls the saved address by `jsr` with `D0` = result.
- **File Manager busy on wake-up.** MambaTrace appends the parameter block to the FSQueue, with `ioCmdAddr` = `mamba_cmd_stub`. The File Manager dispatches it in turn, without any periodic wake-up, and the stub jumps to the saved address.
- **One deferred call at a time**: another asynchronous call arriving during the wait is served at once.
- The application's completion routine runs at VBL interrupt level, or within the File Manager's dispatch, like any asynchronous I/O completion.

**Observed on 16 October 2026** (Snow, Plus, "6.0.8" image, MambaTest, with and without AppleShare):
- `PBReadAsync` of 100 bytes returns `noErr` with `ioResult` = 1.
- During the wait, `PBHGetVInfoSync` and `PBGetCatInfoSync` on the startup volume complete in 2 to 3 ticks, the Mamba read staying at 1. A synchronous `GetEOF` and a second `PBReadAsync` on Mamba are served at once.
- The wait is then filled with continuous local calls (48 to 72): the wake-up falls during one of them, the parameter block goes through the FSQueue, and the read completes after **32 ticks**, completion routine called once, data correct.
- A second asynchronous read, waiting at rest, takes the direct path: **30 to 31 ticks**.
- Log counters: 2 deferred CmdDone, 2 parameter blocks taken off the queue, 1 put back in the FSQueue. **36 checks** in total.
- Before the VBL task fix, the second read never completed; before going through the FSQueue, the wake-up postponed from tick to tick had reached 155 ticks with AppleShare.

Limits:
- only `Read` is deferred, with data already copied: the network client will fill the buffer on wake-up;
- no cancellation and no maximum delay;
- the "File Manager kept busy" fallback, when other requests wait behind, is not provoked by the bench;
- going through the FSQueue is only tested by simulating `FSBusy` ([deterministic test](as-02-deterministic-async-test.md)); a real load that guarantees it would require an asynchronous disk driver;
- no test with the Finder during a wait, nor under System 6.0.7.

## Revisions

| Date | Revision |
| --- | --- |
| 16 October 2026 | Written. |
| 18 October 2026 | Filed by topic as AS-01; links and file names updated. |
