# Memory

[Français](../../fr/how-it-works/memory.md)

Mamba's resident code lives in the system heap of a Macintosh that often has only 4 MB of memory. It must allocate without ever moving memory during a request, run libsmb2 on a large enough stack, and give back what it can after a disconnection. This page describes the Memory Manager rules that apply, then the organisation adopted.

## Macintosh concepts

**Heap zones.** The Memory Manager manages memory in zones. The application heap zone occupies most of memory and is reinitialised each time an application is launched. The system heap, at the bottom of memory, holds what must outlive applications: system structures, drivers, resident code of extensions.

**Relocatable and nonrelocatable blocks.** A relocatable block is designated by a handle; the Memory Manager may move it to compact the zone. A nonrelocatable block, allocated with `NewPtr` or `NewPtrSys`, never moves. Any allocation can trigger a compaction, and therefore move a zone's relocatable blocks.

**Prohibitions.** The Memory Manager must not be called at interrupt level. Nor must it be called during a File Manager call: an application may pass a dereferenced handle as a buffer, whose address would become wrong if memory moved.

**Stack.** The application's stack is at the top of memory and grows down towards the application heap zone. At each vertical retrace interrupt, the Vertical Retrace Manager compares the stack pointer with the heap zone's limit, kept in `StkLowPt`, and stops the system ("stack collision with heap") if the stack has gone below it.

**Temporary memory.** Temporary memory lets a program borrow, for a while, free memory outside the application heap zone (Inside Macintosh: Memory, "Temporary Memory"). Under System 6, it is a MultiFinder service: it is not available to an extension that must work without MultiFinder.

## Mamba's design

**libsmb2 block.** libsmb2 allocates a lot: several hundred allocations per session. At startup, Mamba reserves a nonrelocatable block in the system heap, then sub-allocates it itself with [block_allocator.c](../../../src/memory/block_allocator.c): first fit, coalescing of neighbouring free blocks, 4-byte alignment. [malloc_redirect.c](../../../src/memory/malloc_redirect.c) redirects `malloc`, `free`, `realloc`, `calloc` and their newlib reentrant variants to this block. In the extension, without a block, `malloc` returns NULL and never calls the Memory Manager.

**Private stack.** The hook runs on the File Manager's stack, too small for libsmb2, some of whose frames exceed 2 KB. Mamba reserves a private stack in the system heap and switches to it for each SMB request and for the connection. This stack lies below the application heap zone, which the Vertical Retrace Manager's check would take for a collision. Like Apple's SCSI Manager 4.3, Mamba saves `StkLowPt`, sets it to zero while working on the private stack, then restores it. The stack is filled with a pattern beforehand, which makes it possible to measure the depth actually reached.

**Release.** Unmounting empties the block; the block and the stack are then given back to the system heap by the driver's `accRun`, in application context (see [`.Mamba` driver](driver.md)). A new connection reserves them again, before opening the session.

**Breakdown.** Each profile's `sysz` resource covers:

| Item | Production (`Mamba`) | Diagnostic (`MambaTrace`) |
| --- | ---: | ---: |
| Code and data | 151 KB | 208 KB |
| BSS, including the node table and the trace log | 57 KB | 77 KB |
| Trace log | 32 entries | 400 entries |
| RAM volume allocation blocks | — | 64 KB |
| libsmb2 block | 112 KB | 128 KB |
| Private stack | 12 KB | 32 KB |
| Room kept for MacTCP's first opening | 24 KB | 24 KB |
| `sysz` resource | 344 KB | 536 KB |

## Choices

**A sub-allocated block rather than the Memory Manager.** It is the only way to allocate during a File Manager call without moving memory. A complete session fits in the block: 136 allocations, 136 frees, no failure ([MM-01](../notes/mm-01-libsmb2-block.md)).

**Sizes set from measurements.** With the AAPL extension, the block's peak is 73 KB; without it, 98 KB. The private stack reaches 2.3 KB. The production profile uses 112 KB and 12 KB, which leaves a margin in both cases ([MM-03](../notes/mm-03-production-profile.md)). To be reconsidered after tests on other servers, whose listings may be larger.

**libsmb2 without the text of its messages in the production profile.** libsmb2 writes a message for every error, but the extension never reads it: it uses only the NT status and the error code. The production profile is linked to a second build of libsmb2 in which every call keeps the NT status but loses its text ([no_error_strings.h](../../../src/smb2port/no_error_strings.h), patch 0007). Both profiles also lose the reading of the `NTLM_USER_FILE` file, meaningless on a Macintosh, which linked stdio. Code and data go from 201 to 151 KB ([MM-04](../notes/mm-04-libsmb2-error-strings.md)). MambaTest and the diagnostic profile keep the messages. To be reconsidered if the extension ever had to show or log these messages.

**Margin of the `sysz` resource.** The libsmb2 block is reserved at startup only from about 336 KB of `sysz`; the 344 KB value leaves between 8 and 16 KB of margin ([MM-04](../notes/mm-04-libsmb2-error-strings.md)). Before this change, the margin had fallen under 2 KB, and 2 KB more code had prevented any connection ([DV-04](../notes/dv-04-session-info-and-last-transfer.md)). To be reconsidered whenever the code or the BSS grows noticeably: the margin is checked with `smb stats` at startup (`memory reserved`).

**Cost for applications.** On a 4 MB Plus with MacTCP, the production profile took about 388 KB from applications with a 384 KB `sysz` resource, against 529 KB for the diagnostic profile ([MM-02](../notes/mm-02-memory-on-4mb-plus.md), [MM-03](../notes/mm-03-production-profile.md), measurement in [CH-02](../notes/ch-02-chooser-connection.md)). The 344 KB resource should give about 40 KB back to applications; this cost has not been measured again.

**Room kept for MacTCP.** On its first opening, MacTCP takes about 18 KB of system heap on the SE/30, 2 KB on the Plus. Opened from the Chooser, after the Finder had used part of the free space, it failed for lack of memory. The extension therefore reserves 24 KB at startup and gives them back just before opening MacTCP, with the system heap as the current zone ([CH-02](../notes/ch-02-chooser-connection.md)). To be reconsidered if MacTCP is opened by another application before the first connection: the room kept is then given back only at the next connection.

**No temporary memory.** Under System 6 it depends on MultiFinder, whereas Mamba must work without it. To be reconsidered for a System 7 profile, where it is part of the system.

## Limits

- The space given back to the system heap after a disconnection, about 125 KB for the production profile, does not return to applications: under System 6, the system heap does not shrink.
- After a reconnection, about 2 KB less remain than at startup, for reasons not established; to be watched over several cycles.
- The sizes were measured against a single server, Samba; they will have to be confirmed on hardware and on other servers.


## Notes

- [MM-01 · Libsmb2 block](../notes/mm-01-libsmb2-block.md)
- [MM-02 · Memory on a 4 MB Plus](../notes/mm-02-memory-on-4mb-plus.md)
- [MM-03 · Production profile](../notes/mm-03-production-profile.md)
- [MM-04 · libsmb2 without the text of its error messages](../notes/mm-04-libsmb2-error-strings.md)
- [DV-04 · Session information and last transfer; `sysz` margin](../notes/dv-04-session-info-and-last-transfer.md)
- [SM-02 · Resident SMB client](../notes/sm-02-resident-client.md)
