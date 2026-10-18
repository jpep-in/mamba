# FS-07 · Uninstall and coexistence with AppleShare

[Français](../../fr/notes/fs-07-uninstall-and-appleshare.md)

Bench: Snow v1.5.0, Macintosh Plus, 4 MB, "6.0.8" image (`SysEnvirons`: `$0607`). With and without AppleShare. Status: run in emulation.

**Sources** (read-only):
- `OS/HFS/FileMgrHooks.a`: the chain of external file systems admits only one address at the top of the stack. A hook that calls the previous one by `bsr` "breaks the system"; it must **jump** to it with the stack intact. MambaTrace has done so from the start: it writes the old hook into a slot below its registers, restores them, then executes `rts`.
- `OS/NetBoot/NetBootUtil.a` and `BootUtils.a`: the ROM's **AppleTalk NetBoot** (1989, network boot over DDP; unrelated to the IP NetBoot of Mac OS 9 and Mac OS X Server) installs a temporary `ToExtFS` hook during boot, `myExtFSFilter`, which only waits for the `MountVol` of drive 4. Once the volume is mounted, it unhooks itself by copying the old value back into `ToExtFS`, without checking that it is at the head of the chain: this is safe during boot only. No mechanism of the system removes a hook from the middle of the chain: each hook knows only its predecessor.

**Installation order observed**: with AppleShare in the System Folder, `ToExtFS` is `$3F8482` before MambaTrace (AppleShare's code above `BufPtr`). MambaTrace therefore installs itself above AppleShare, and the M1 checks pass with AppleShare in the chain.

**Implementation of the uninstall** (proposed, then run in emulation): `Control` of the `.Mamba` driver with `csCode` 128 (`kMambaCsUninstall`, mamba_api.h).
- It is refused with `fBsyErr` if the volume is mounted or a CmdDone is pending.
- Otherwise the drive is removed from the drive queue (`Dequeue`) and the VBL task from the VBL queue (`VRemove`).
- MambaTrace unhooks itself (old value given back to `ToExtFS`) only if `ToExtFS` still designates it. Otherwise another hook has been chained above and keeps our address: MambaTrace stays in the chain and passes every request on without serving it or logging it as its own.
- `csParam[0]` says which of the two cases occurred. The code, the log, the DCE and the driver stay resident in both cases.

**Observed on 16 October 2026** (Snow, Plus, "6.0.8" image, MambaTest, with and without AppleShare):
- uninstall refused (`-47`) while the volume is mounted, drive still present;
- foreign request: `MountVol` on a fake drive with `dQFSID` `'XX'` returns `extFSErr` after passing through MambaTrace (answer logged as "passed on"), then through AppleShare when present;
- uninstall under a test hook chained above: `noErr`, no unhook, `ToExtFS` unchanged, drive absent, `MountVol` of drive 9 returns `nsDrvErr`, foreign request still passed on;
- test hook removed, then second uninstall: `noErr`, unhook, `ToExtFS` back to the old value (`$FFFFFFFF` without AppleShare, `$3F8482` with), foreign request returned `extFSErr` without passing through MambaTrace;
- **21 checks** out of 21 in both configurations.

Limits: uninstall requested by the test application only, without a user interface, and valid for the session: the INIT file stays in the System Folder and is loaded again at the next boot; no hot reinstallation; AppleShare present but no AFP volume mounted; Finder not relaunched after the uninstall; System 6.0.7 not tried.

## Revisions

| Date | Revision |
| --- | --- |
| 16 October 2026 | Written. |
| 18 October 2026 | Filed by topic as FS-07; links and file names updated. |
