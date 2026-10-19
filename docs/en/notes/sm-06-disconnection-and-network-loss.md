# SM-06 · Disconnection, release of the libsmb2 block and network loss

[Français](../../fr/notes/sm-06-disconnection-and-network-loss.md)

Experiment of the note [Where and when to run the SMB client](sm-01-smb-client-placement.md). Bench: Snow v1.5.0, Plus with 4 MB and SE/30 with 8 MB, System 6.0.8, witness Samba 4.19. Status: run in emulation.

Same day, same bench.

- **Unmount = disconnection**:
  - `UnmountVol` empties the node table, ends the session if it is still alive (5 s delay) and destroys the libsmb2 context, which closes the socket and gives back the MacTCP stream.
  - **The libsmb2 block (128 KB) and the private stack (32 KB) then return to the system heap.** The hook must not call the Memory Manager: the release is therefore done in the `.Mamba` driver's `accRun`, which `SystemTask` calls in application context as long as `dNeedTime` ($2000 of `dCtlFlags`) is set, that is only when a release is pending.
  - The connection `Control` reserves the libsmb2 block and the stack again, in application context.
  - For the resident code, `MambaMalloc` (since renamed `malloc_redirect.c`) is compiled with `MAMBA_BLOCK_NO_LAZY`: without a block, `malloc` returns NULL and never calls `NewPtr`.
- **In the real Finder**: the volume is dragged to the Trash and disappears; launching MambaTest again (connect mode) brings it back.
  - **Pitfall observed**: the Finder closes the Desktop, calls **`Eject`**, then unmounts. We answered `paramErr` to `Eject`, and the Finder stopped there. `Eject` and `Offline` now succeed without doing anything, since there is nothing to eject on a network volume.
  - The driver also accepts `Control` `ejectCode` (7), and the drive declares itself "disk in place, not ejectable" (status byte 8, IM II-128). Neither was enough on its own; they remain for consistency.
- **Network loss**:
  - a transport error, or a request without a reply within its delay, declares the connection lost;
  - no further request is sent; any operation that would go to the network returns `ioErr` at once, and metadata already read is still served;
  - unmounting remains possible;
  - no automatic reconnection, since the password is wiped after connecting: unmount, then connect again.
- **Safety**: `smb2_destroy_context` calls the callback of every pending request (`SMB2_STATUS_SHUTDOWN`). All the wait contexts are therefore static, a single File Manager request being served at a time. A request is abandoned only by declaring the connection lost, so that no late callback targets a reused stack.
- **Delay per request**: reduced from 30 to 15 s (`kRequestTicks`), the time a Mac waits for a synchronous request without a reply.
- **Bench**: `scripts/tcp-relay.py` listens on a control port (SMB port + 1). "c" cuts the current connections (RST, server down); "m" mutes them (cable pulled).
- **MambaTest results**: 91 checks out of 91 on the Plus. On the SE/30, all of SM-06's checks pass, but a different transient failure appeared on each of the two runs.
  - After unmounting, session closed and block given back ("reserve 0"); a new connection reserves it again.

  | Simulated loss | First open | Next | Afterwards |
  | --- | --- | --- | --- |
  | Cut (RST) | `ioErr` in 54 ticks (Plus), 15 (SE/30) | `ioErr` in 0–1 tick | catalog served, unmount, block given back |
  | Mute | `ioErr` after 901 ticks, the 15 s delay (1,801 at 30 s) | `ioErr` in 0 ticks | same |
- **Unexplained transient failure** (twice on the SE/30, never on the Plus): MambaTest's libsmb2 connection, opened just after the hand-made NEGOTIATE, fails after about 25 s ("Socket connect failed with 111"), without reaching the relay. A `--pcap` capture of a successful run shows that MacTCP takes a new local port for every connection: the hypothesis of port reuse is ruled out. What remains is a SYN without a reply in Snow's NAT, not proven.
- **MambaTrace log**:
  - it becomes circular and keeps the 400 most recent entries, those that explain the end of a run;
  - `scripts/trace-log.py` follows the new header (`smb_ready`) and the circular order. It ignored `smb_ready` and therefore decoded with a 2-byte offset.
- **MambaTest test fixed**: a 1 KB stream buffer for the order sent to the relay returned `invalidLength` (-23006); MacTCP wants at least 4 KB.
- The "Mamba" RAM volume refused `Eject` in the same way. This is fixed, and it can also be unmounted from the Finder ([details](fn-02-eject-before-unmountvol.md)).
- **Recurring instability**: the "put back in FSQueue" check of the deferred CmdDone failed intermittently. It is now deterministic: "File Manager idle" branch at rest, "busy" branch with a simulated `FSBusy` ([details](as-02-deterministic-async-test.md)).

## Revisions

| Date | Revision |
| --- | --- |
| 17 October 2026 | Written. |
| 18 October 2026 | Filed by topic as SM-06; links and file names updated. |
| 19 October 2026 | Bench memory corrected: the emulated SE/30 has 8 MB. |
