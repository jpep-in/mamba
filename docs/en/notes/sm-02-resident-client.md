# SM-02 · Resident SMB client

[Français](../../fr/notes/sm-02-resident-client.md)

Experiment of the note [Where and when to run the SMB client](sm-01-smb-client-placement.md). Bench: Snow v1.5.0, Plus with 4 MB and SE/30 with 8 MB, System 6.0.8, witness Samba 4.19. Status: run in emulation.

libsmb2, tcp_stream, the adapter and the libsmb2 block linked into MambaTrace. Measure the size of the code and the BSS, the `sysz` needed, and the system heap left on a 4 MB Plus.

- **Result, 17 October 2026.** libsmb2, tcp_stream, the adapter and the libsmb2 block are linked into MambaTrace ([smb_volume](../../../src/extension/smb_volume)).
  - The extension grows to 124 KB of code, 34 KB of data and 23 KB of BSS. The `sysz` is raised to 448 KB: allocation blocks of the volume (64 KB), libsmb2 block (128 KB), private stack (32 KB). On the 4 MB Plus, 38 KB remain free in the system heap.
  - `Control` 129 of the `.Mamba` driver, called by MambaTest, connects the extension to the witness share (NTLMSSP) in 840 ticks, on the private stack; the password is wiped from the structure.
  - **Pitfall observed**: on the private stack, located in the system heap, the VBL "stack sniffer" (`VerticalRetraceMgr.a`) stops the Mac with "stack collision with heap" (`dsStknHeap`), because the stack is below `ApplZone->bkLim`. Like Apple's SCSI Manager 4.3, we save `StkLowPt` and set it to zero while working on the private stack.

## Revisions

| Date | Revision |
| --- | --- |
| 17 October 2026 | Written. |
| 18 October 2026 | Filed by topic as SM-02; links and file names updated. |
| 19 October 2026 | Bench memory corrected: the emulated SE/30 has 8 MB. |
