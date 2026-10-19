# MM-01 · Libsmb2 block

[Français](../../fr/notes/mm-01-libsmb2-block.md)

Experiment of the note [Where and when to run the SMB client](sm-01-smb-client-placement.md). Bench: Snow v1.5.0, Plus with 4 MB and SE/30 with 8 MB, System 6.0.8, witness Samba 4.19. Status: run in emulation.

First-fit allocator with coalescing of free blocks, on a fixed block. Pure tests on the host: allocation patterns, coalescing, clean failure when the block is full. Then the MambaTest session entirely within the libsmb2 block: peak, fragmentation, number of failures.

- **Result, 17 October 2026.** Host tests successful (`tests/host/run.sh`, under AddressSanitizer and UBSan). In MambaTest, `malloc`, `free`, `realloc`, `calloc` and newlib's `_r` variants are redirected to the libsmb2 block ([malloc_redirect.c](../../../src/memory/malloc_redirect.c)); the link map confirms that this `malloc` is the one retained.
- Complete session (NTLMSSP, enumeration, 64 KB read) in a 256 KB block: 136 allocations, 136 frees, no failure, peak of **19,160 bytes**, block consistent and empty at the end.
- The sockets (about 13 KB each) and the MacTCP stream buffer (32 KB) are still taken by `NewPtr`: to be reserved at startup in the resident code.

## Revisions

| Date | Revision |
| --- | --- |
| 17 October 2026 | Written. |
| 18 October 2026 | Filed by topic as MM-01; links and file names updated. |
| 19 October 2026 | Bench memory corrected: the emulated SE/30 has 8 MB. |
