# MM-03 · Production profile

[Français](../../fr/notes/mm-03-production-profile.md)

Experiment of the note [Where and when to run the SMB client](sm-01-smb-client-placement.md). Bench: Snow v1.5.0, Plus with 4 MB and SE/30 with 8 MB, System 6.0.8, witness Samba 4.19. Status: run in emulation.

Same day, same bench.

- **Build**: the CMake target `Mamba` builds the `Mamba.bin` extension from the same sources, with `MAMBA_PRODUCTION`. `MambaTrace` remains the diagnostic profile.
- **What the profile changes**:
  - no RAM volume: the constant `kMemoryVolume` is 0, and `--gc-sections` removes the code no longer called;
  - a log of 32 entries instead of 400, its capacity now written in the header;
  - a 12 KB private stack;
  - a 112 KB libsmb2 block;
  - a 360 KB `sysz`.
- **Sizes**: code and data 172 KB (against 188), BSS 48 KB (against 69).
- **Bench**: `MAMBA_INIT=build/retro68/Mamba.bin scripts/network-bench.sh` gives 40 checks out of 40 on the Plus and on the SE/30; the RAM volume tests are skipped.

| 4 MB Plus, network image | System heap | Free (largest block) | Free for applications |
| --- | ---: | ---: | ---: |
| Without Mamba | 325,288 | 12,778 (11,824) | 3,477,506 |
| Diagnostic, `MambaTrace` | 833,192 | 27,170 (26,216) | 2,969,602 |
| **Production, `Mamba`** | **679,046** | **12,778 (11,824)** | **3,123,744** |
| Production, after releasing the libsmb2 block | 679,046 | 137,598 (126,984) | unchanged |

- **Cost for applications**: about 346 KB instead of 496 KB, **a gain of 150 KB**.
- After startup the system heap keeps exactly the free space it had without Mamba (12,778 bytes): the `sysz` covers the extension, no more. On the SE/30: 20,880 bytes free.
- **Measurements**: stack used 2.2 KB of 12, block peak 73 KB of 112 (with AAPL). Without AAPL, the peak measured in MF-01 was 98 KB: the margin remains sufficient.
- **Real Finder** with `Mamba.bin`: only "temoin" is on the desktop, and `Dossier-200` opens with its 200 documents.

## Revisions

| Date | Revision |
| --- | --- |
| 17 October 2026 | Written. |
| 18 October 2026 | Filed by topic as MM-03; links and file names updated. |
| 18 October 2026 | The costs measured here grew with the AppleDouble fallback: see [MF-03](mf-03-streams-without-aapl-and-appledouble.md). |
| 19 October 2026 | The costs measured here grew with the room kept for MacTCP: see [CH-02](ch-02-chooser-connection.md). |
| 19 October 2026 | Bench memory corrected: the emulated SE/30 has 8 MB. |
