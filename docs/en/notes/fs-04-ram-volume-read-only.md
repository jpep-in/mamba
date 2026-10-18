# FS-04 · RAM volume served read-only (M1)

[Français](../../fr/notes/fs-04-ram-volume-read-only.md)

Bench: Snow v1.5.0, Macintosh Plus, 4 MB, "6.0.8" image (`SysEnvirons`: `$0607`). Without AppleShare. Status: run in emulation.

Observed on 16 October 2026 under Snow, Mac Plus, "6.0.8" image (`SysEnvirons`: `$0607`), without AppleShare:

```bash
MAMBA_REMOVE=AppleShare MAMBA_EXTENSIONS=build/retro68/MambaTrace.bin scripts/snow-bench.sh
```

At startup, [MambaTrace](../../../src/extension) enters drive 9, without a driver, with `dQFSID` = `'MM'`, and chains itself to `ToExtFS`. `PBMountVol` on this drive mounts the volume "Mamba" (`vRefNum` -77) without any read. Requests are recognised by `ReqstVol`, and `Open` fills the FCB passed in D1. MambaTest's 13 checks pass:

| Check | Result |
| --- | --- |
| Root, `GetCatInfo` index -1 | folder, 1 file, parent 1, name "Mamba" |
| File, `GetCatInfo` index 1; index 2 | "Lisez-moi", `TEXT`/`ttxt`, 2,000 bytes; `fnfErr` |
| Open for writing, create | `wPrErr` (-44) |
| Open for reading, `GetEOF` | `noErr`, `ioRefNum` 378, EOF 2,000 |
| Read in blocks of 300 up to `eofErr` | 2,000 bytes, `cksum` 1511323050 identical to the expected value |
| Read of 10 bytes at 1234 | content and `ioPosOffset` 1244 exact |
| Write | `wPrErr` (-44) |
| Unmount with a file open | `fBsyErr` (-47) |
| Close, then unmount | `noErr`; the VCB leaves the queue |

Observations from the log:
- `MountVol` arrives through the ROM (return `$00402A26`), like the other requests, and no longer through the System 6 code in RAM.
- **The refused unmount does not reach the external file system**: the File Manager detects the open file itself.
- `Close` arrives through the System 6 code in RAM (return `$E21C`), the `_Close` branch of CmdDone.
- `GetEOF`, `Read`, `Write` and `Close` carry `ioVRefNum` 0: only `ReqstVol`, filled from the FCB, designates the volume.

Limits: `Read`'s newline mode ignored, no asynchronous call tried (done since: [asynchronous read](as-01-asynchronous-read.md)), no uninstall of the extension, Finder and third-party applications not tried.

## Revisions

| Date | Revision |
| --- | --- |
| 16 October 2026 | Written. |
| 18 October 2026 | Filed by topic as FS-04; links and file names updated. |
