# Asynchronous calls

[Français](../../fr/how-it-works/asynchronous-calls.md)

A network file system waits for replies that can take a long time. This page explains how the File Manager completes an asynchronous call, how AppleShare keeps a request waiting without blocking the system, and what Mamba takes from it.

## Macintosh concepts

**Synchronous and asynchronous calls.** An application can call the File Manager in two ways. In synchronous mode (`PBReadSync`), the trap returns only once the request is complete. In asynchronous mode (`PBReadAsync`, bit `$0400` of `ioTrap`), the trap returns at once, `ioResult` being 1 while the request is in progress. At the end, the File Manager posts the result into `ioResult` and calls the completion routine whose address is in `ioCompletion`, with A0 on the parameter block. This routine often runs at interrupt level.

**`CmdDone` and `FSBusy`.** The end of a request always goes through `CmdDone`. In the Plus ROM, the rest of `CmdDone` (`$402A26`) releases `FSBusy`, removes the head of the FSQueue, posts `ioResult`, calls the completion routine, starts the next request and ends with `rts`. The hook of an external file system is called by `jsr` from `CmdDone`: at the top of its stack lies the address of the rest of `CmdDone`.

**AppleShare's method.** For an asynchronous call, AppleShare does not wait for the server's reply in the hook. It pops the `CmdDone` address off the stack and keeps it, then returns by `rts`: the dispatcher returns `noErr` to the application, the request remaining in progress. AppleShare also takes the parameter block off the FSQueue and clears `FSBusy`, so that the File Manager can serve other volumes during the wait. Once the reply has arrived, it puts the parameter block back at the head of the queue and jumps to the saved address, with the result in D0. This mechanism is described by the comment of `ExtFSHookPatch` in `FileMgrHooks.a` (SuperMario ROM sources).

**VBL task.** At each vertical retrace interrupt (60 times a second), the Vertical Retrace Manager calls the tasks entered in the VBL queue. Each task carries a counter, `vblCount`, decremented on every tick; at zero, the task is called, then removed from the queue if it leaves its counter at zero. A VBL task therefore makes it possible to resume work after a delay, at interrupt level.

## Mamba's design

Mamba adopts AppleShare's method in [deferred_completion.c](../../../src/extension/deferred_completion.c), for the RAM volume of the diagnostic profile. The read is served at once, but its completion is deferred by 30 ticks, in order to test the mechanism independently of the network.

```mermaid
sequenceDiagram
    participant App as Application
    participant FM as File Manager
    participant Hook as Mamba's hook
    participant VBL as VBL task
    App->>FM: PBReadAsync
    FM->>Hook: CmdDone calls ToExtFS
    Hook->>Hook: data copied, result kept
    Hook->>FM: parameter block taken off the FSQueue, FSBusy = 0
    Hook-->>App: rts to the asynchronous context, ioResult = 1
    Note over App,FM: the File Manager serves the other volumes
    VBL->>VBL: 30 ticks later
    alt File Manager idle
        VBL->>FM: parameter block put back at the head, FSBusy = 1
        VBL->>FM: jsr to the rest of CmdDone, D0 = result
    else File Manager busy
        VBL->>FM: parameter block appended to the FSQueue
        FM->>FM: the dispatch runs it in turn (ioCmdAddr = Mamba's stub)
        FM->>FM: the stub jumps to the rest of CmdDone
    end
    FM-->>App: ioResult posted, completion routine called
```

The sequence is as follows:

1. **Waiting.** The hook returns 2 to its assembly entry. The entry puts 0 in the saved D0, restores the registers, pops the `CmdDone` address off the stack, keeps it, and executes `rts`.
2. **Releasing the File Manager.** With interrupts masked, if the parameter block is alone in the FSQueue, Mamba takes it off and sets `FSBusy` to zero. Otherwise it leaves the File Manager busy: nobody would start the following requests before the next call.
3. **Wake-up.** A VBL task is installed for this single wake-up. Its counter is set to 30 after `VInstall`, because the Plus ROM recomputes the initial counter according to the phase.
4. **Completion.** On wake-up, if the File Manager is idle, Mamba puts the parameter block back at the head, sets `FSBusy` and calls the rest of `CmdDone` by `jsr`. If it is busy, Mamba appends the parameter block to the FSQueue, with as command routine (`ioCmdAddr`) a short stub that jumps to the rest of `CmdDone`; the File Manager runs it in turn, without any periodic wake-up.

Only one call is deferred at a time; another asynchronous call received during the wait is served at once.

### The SMB volume

The SMB volume currently serves every request, synchronous or asynchronous, during the hook call. The hook drives libsmb2 and MacTCP until the reply arrives, with a bounded delay (see [SMB volume](smb-volume.md)); MacTCP's completion routines keep running at interrupt level during this loop, which merely observes their state. Meanwhile, requests for other volumes wait, as with any slow volume.

## Choices

**SMB requests served in the hook (option C).** Without MultiFinder, no background task can drive the client. A driver that receives time through `accRun` does not run while an application waits for a `PBReadSync`, since it loops on `ioResult` without calling `SystemTask`. Running all of libsmb2 at interrupt level would be the only way to serve asynchronous calls without blocking, but would require a private stack at interrupt level and neutralising every forbidden trap. Mamba therefore starts by serving requests in the hook ([decision](../notes/sm-01-smb-client-placement.md)). To be reconsidered if a synchronous request holds the File Manager for several seconds in a way visible in the Finder, or if the chosen applications require non-blocking asynchronous calls.

**Wake-up through a single-use VBL task.** A task left in the VBL queue with a zero counter is not dormant: its counter becomes `$FFFF`. The task is therefore installed for each wait and removed by the system after it has run ([asynchronous read](../notes/as-01-asynchronous-read.md)).

**Back into the FSQueue rather than repeated wake-ups.** When the File Manager is busy at wake-up, postponing the wake-up from tick to tick led to waits of 155 ticks with AppleShare. Appending the parameter block to the FSQueue lets the File Manager run it in turn, without any periodic processing. Both branches are checked separately ([deterministic test](../notes/as-02-deterministic-async-test.md)).

## Limits

- Only `Read` and `Write` on the RAM volume are deferred, with data already copied: this is a bench for the mechanism.
- SMB volume requests block the File Manager for their duration, until this delay expires when the connection is lost.
- No cancellation is provided.
- Going through the FSQueue is tested only by simulating `FSBusy`; on the bench, the synchronous SCSI driver does not allow it to be guaranteed under real load.


## Notes

- [AS-01 · Asynchronous read and deferred CmdDone](../notes/as-01-asynchronous-read.md)
- [AS-02 · Deterministic test of the FSQueue path](../notes/as-02-deterministic-async-test.md)
- [SM-01 · Where and when to run the SMB client](../notes/sm-01-smb-client-placement.md)
