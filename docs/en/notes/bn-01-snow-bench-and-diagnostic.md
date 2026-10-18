# BN-01 · Snow bench and MambaTest diagnostic

[Français](../../fr/notes/bn-01-snow-bench-and-diagnostic.md)

Choice of the emulation bench and first run of the diagnostic application. Status: run in emulation.

**Bench chosen: Snow v1.5.0**, driven without a window by [snow-runner](../../../tools/snow-runner/README.md), a runner built on `snow_core`. Reasons: Plus, SE and SE/30 emulated at hardware level, 68000 address errors emulated (absent from Mini vMac, according to its sources), DaynaPORT card behind a NAT with pcap capture, serial port readable from the host, trap history, breakpoints and state saves. Observed on 16 October 2026: Plus ROM v3 and System 6.0.8 boot to the Finder without intervention, about 9 times faster than a real Plus. Still to establish: System 6.0.7, SE/30, emulated RAM, output of the test application through the serial port, MacTCP over DaynaPORT and transfer to hardware. Mini vMac remains a fallback without network; QEMU `q800` is kept for System 7 tests.

**MambaTest diagnostic, observed on 16 October 2026 under Snow.** The CMake skeleton (`CMakeLists.txt`, shared presets, untracked local preset) produces `MambaTest`; [scripts/snow-bench.sh](../../../scripts/snow-bench.sh) installs it as the Finder of a copy of the base image, boots the Mac without a window and reads its report on the modem port. A complete run takes about 1.2 s. On Plus and SE with `boot608.hda`: `SysEnvirons` reports system `$0607` although the volume is named "System 6.0.8"; RAM of 4 MB; `BufPtr` lowered to `$3F7E82`, i.e. about 33 KB reserved at the top of memory at startup; **`ToExtFS` already non-zero (`$3F8482`), within this reserved area**, with `.AFPTranslator` among the drivers, which points to AppleShare without proving it; system heap with only 16 to 19 KB free; `FSFCBLen` = 94. Consequences: Mamba will have to chain itself to an existing `ToExtFS`, and its resident code will not fit in the system heap without enlarging it; reserving memory at the top is an option to evaluate. The report is written on the serial port rather than in a window, a deliberate departure from the "minimal window" criterion, which stays open along with 6.0.7 validation.

## Revisions

| Date | Revision |
| --- | --- |
| 16 October 2026 | Written. |
| 18 October 2026 | Filed by topic as BN-01; links and file names updated. |
