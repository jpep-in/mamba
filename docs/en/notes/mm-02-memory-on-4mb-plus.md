# MM-02 · Memory on a 4 MB Plus

[Français](../../fr/notes/mm-02-memory-on-4mb-plus.md)

Experiment of the note [Where and when to run the SMB client](sm-01-smb-client-placement.md). Bench: Snow v1.5.0, Plus with 4 MB and SE/30 with 8 MB, System 6.0.8, witness Samba 4.19. Status: run in emulation.

Observed on 17 October 2026 under Snow (Plus, 4 MB, System 6.0.8), with the 512 KB `sysz`. MambaTest measures the size of the system heap, its free space (`FreeMem`) and its largest free block (`MaxBlock`).

| Configuration | System heap | Free (largest block) | Free for applications |
| --- | ---: | ---: | ---: |
| Network image (MacTCP, DaynaPORT, AppleTalk), without Mamba | 325,288 | 12,778 (11,824) | 3,477,506 |
| Network image, with Mamba, at startup | 833,192 | 27,170 (26,216) | 2,969,602 |
| Same session, after unmount and release of the libsmb2 block | 833,192 | 188,854 (163,848) | unchanged |
| Same session, after a new connection | 833,192 | 24,998 (24,608) | unchanged |
| Base image, without Mamba | 165,794 | 15,974 (15,910) | — |
| Base image, with Mamba | 669,516 | 26,190 (25,910) | — |

- **Cost of Mamba**: the `sysz` enlarges the system heap by about 496 KB, which **applications lose** (3.40 → 2.90 MB free). The system heap then keeps about 27 KB free in one piece, more than before Mamba: the `sysz` margin covers the INIT and its reservations.
- **Releasing the libsmb2 block**: it gives about 160 KB back to the system heap, in one piece, but **not to applications**. Under System 6, the system heap does not shrink after startup. This space only serves drivers, desk accessories and fonts loaded later, and a new Mamba connection.
- **After a new connection**, about 2 KB less remain than at startup: fragmentation, or an allocation by MacTCP during the session. This is not explained, and to be watched over several cycles.
- **Breakdown of the 512 KB**: code and data 186 KB, BSS 70 KB (of which the node table, about 47 KB), RAM volume allocation blocks 64 KB, libsmb2 block 128 KB, private stack 32 KB.
- **Options for a production profile**, not done:
  - without the RAM volume, which only serves diagnostics (64 KB of allocation blocks, plus its code and table);
  - an 8 KB private stack (2.3 KB used);
  - a block brought down close to its measured peak (73 KB).
  - Order of magnitude: a `sysz` of about 350 KB, i.e. 150 KB more for applications. To be measured.

## Revisions

| Date | Revision |
| --- | --- |
| 17 October 2026 | Written. |
| 18 October 2026 | Filed by topic as MM-02; links and file names updated. |
| 18 October 2026 | The costs measured here grew with the AppleDouble fallback: see [MF-03](mf-03-streams-without-aapl-and-appledouble.md). |
| 19 October 2026 | The costs measured here grew with the room kept for MacTCP: see [CH-02](ch-02-chooser-connection.md). |
| 19 October 2026 | Bench memory corrected: the emulated SE/30 has 8 MB. |
