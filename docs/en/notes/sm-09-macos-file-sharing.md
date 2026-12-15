# SM-09 · macOS file sharing

[Français](../../fr/notes/sm-09-macos-file-sharing.md)

Bench: Snow v1.5.0, Plus with 4 MB and SE/30 with 8 MB, System 6.0.8, real Finder; server: macOS file sharing on the bench's Mac, the user's "Mac Classic" folder. Base revision `58a4744` plus this change. Status: run in emulation.

## Purpose

Try an SMB server other than Samba: the file sharing built into macOS, on a real folder of files for 68K Macintoshes (archives, disk images, PICT pictures, text logs).

## Access to the share

- **Negotiation.** The server answers Mamba's dialect with SMB 2.1 and requires signing (`security_mode` 3). libsmb2 then signs every request without any particular setting.
- **Authentication mode.** The server accepts NTLMv2, guest access if allowed, and Kerberos (the Mac's local realm). Mamba uses only NTLMv2. Guest access is disabled on this Mac (`STATUS_LOGON_FAILURE` without an account); Kerberos would need a complete client on the 68000.
- **NT hash.** NTLMv2 succeeds only if macOS keeps an `SMB-NT` hash of the password, which it does for an account ticked in System Settings, File Sharing, "Options…", "Windows File Sharing". A "Sharing Only" account does not appear in that list, and `pwpolicy -sethashtypes SMB-NT on` does not add that hash to it. The bench therefore uses a Standard account `mamba`, read-only on the folder, ticked for Windows sharing; its test password is in `build/macos-share/test.env`, outside Git.
- **NTLMv2 timestamp.** With that account, Mamba was refused (`STATUS_LOGON_FAILURE`, `-111` in MambaTest) as long as the emulated Macintosh's clock held local time, while libsmb2 on the host was accepted. Retro68's `time()` returns the Macintosh time as a UTC time: the timestamp of the NTLMv2 response was two hours off, which the macOS server refuses and Samba 4.19 does not check. The server's challenge carries its own timestamp (AV pair 7, `MsvAvTimestamp`); MS-NLMP 3.1.5.1.2 recommends that the client use it. Patch [0003](https://github.com/jpep-in/mamba/blob/bf42907/patches/libsmb2/0003-ntlmv2-server-timestamp.patch) does so. With it, Mamba is accepted with a clock more than two days off.
- **Permissions.** The server applies the folder's POSIX permissions: the `mamba` account cannot open the user's mode-600 files (`STATUS_ACCESS_DENIED`). Mamba then returned `ioErr`, as for a network failure; it now returns `afpAccessDenied` (-5000), the error of an AppleShare volume in that case.
- **Characters forbidden by Windows.** The server sends `" * : < > ? \ |` in the private use area, from U+F020 to U+F027 (SFM convention). Mamba translated only U+F022; `1*4uU….webp` appeared as `1?4uU…`. [mac_names.c](../../../src/extension/mac_names.c) now translates the whole range.

## Method

Preparation, once, by the user: `mamba` account as above, then the file's password applied to the account:

```bash
sudo dscl . -passwd /Users/mamba "$(sed -n 's/^MAMBA_SMB_PASSWORD=//p' build/macos-share/test.env)"
```

libsmb2 probe on the host ([ST-02](st-02-libsmb2-probe.md), to be rebuilt from revision `4673f40`), which now reports the error passed to the callback rather than that of the read that follows it:

```bash
MAMBA_SMB_PASSWORD="$(. build/macos-share/test.env && printf '%s' "$MAMBA_SMB_PASSWORD")" build/libsmb2/session-probe -v 2.10 -m "smb://mamba@127.0.0.1/Mac Classic/3000.pict"
```

Runs under Snow, MambaTest in connect mode on the "Mac Classic" share of the host's port 445 (`MAMBA_NO_SAMBA=1 MAMBA_SMB_PORT=445 MAMBA_SMB_ACCOUNT=build/macos-share/test.env MAMBA_SHARE="Mac Classic" MAMBA_FINDER=1`). TeachText 1.2 is launched from the startup disk, its open dialog moves to the "Mac Classic" volume with two clicks on "Drive", then opens `LOGS`, `PLUS` and `Shuffle Perf Log 1`:

```bash
MAMBA_APPLICATIONS=build/snow/applications/TeachText-1.2.bin MAMBA_SECONDS=260 scripts/network-bench.sh --double-click 472,52,26000 --double-click 112,105,32000 --double-click 236,105,100000 --keys "115000,{cmd-W}" --keys "118000,{cmd-O}" --click 386,201,128000 --click 386,201,140000 --keys "165000,LOGS" --double-click 140,227,172000 --double-click 140,195,195000 --double-click 160,163,215000 --click 149,219,235000 --screenshot-at 255000
```

The environment variables above precede the command. Before patch 0003, `MAMBA_DATETIME` set to UTC time had to be added.

## Results

| Test | Plus | SE/30 |
| --- | --- | --- |
| libsmb2 probe on the host, SMB 2.1: 106 entries at the root, `3000.pict` read (1,018 bytes, cksum identical to the file's), Finder Info `PICT`/`GKON` | — | — |
| Mamba connection, clock at local time, before patch 0003 | refused (`-111`) | not tried |
| Mamba connection, clock at UTC time, before patch 0003 | 2,027 ticks | not tried |
| Mamba connection, clock more than two days off, with patch 0003 | 1,896 ticks | not tried |
| "Mac Classic" volume on the desktop, 102 items in the window | observed | observed |
| TeachText open dialog on the volume: folders and `TEXT` files only | observed | observed |
| `LOGS:PLUS:Shuffle Perf Log 1` (`TEXT`/`SPCK`, CR line ends) opened and displayed by TeachText | observed | observed (connection in 1,337 ticks) |
| `FixFindFile_1.1.sea_.bin` (mode 600): TeachText shows "cannot open this document" | observed | not tried |

The libsmb2 block peak after the connection reaches 72,004 bytes out of 131,068. The code Mamba returned for the mode-600 file was not seen in the MambaTrace log, full before the opening: `afpAccessDenied` is compiled, not observed.

## Regression checks

| Test | Result |
| --- | --- |
| Host tests (allocator, extensions, names, AppleDouble) | pass |
| Network bench, witness Samba, diagnostic, SE/30 | 111 checks out of 111 |
| Network bench, witness Samba, diagnostic, Plus | 103 passed, 1 failure: connection to `temoin-ad` refused (`-111`) |
| Network bench, witness Samba, production, Plus and SE/30 | 58 checks out of 58 |
| System matrix, RAM volume | 53 checks out of 53 in all six cells |

The intermittent connection refusal on the Plus appeared twice during the day, before and after patch 0003, each time after about 1,508 ticks, and never on the SE/30 ([FN-04](fn-04-document-types-and-applications.md)). It is explained in [SM-10](sm-10-intermittent-connection-refusal.md): MacTCP reused a local port that Snow's NAT still held, and the TCP connection did not come up; authentication was not involved.

## Limits

- A single macOS server, on the bench's Mac itself; a NAS remains to be tried.
- The account must be a Standard account ticked for Windows sharing: macOS then keeps an NT hash of the password, weaker than its usual hashes.
- Files the account cannot read stay displayed; opening them fails.

## Revisions

| Date | Revision |
| --- | --- |
| 18 October 2026 | Written. |
| 19 October 2026 | Intermittent connection refusal explained by SM-10. |
| 19 October 2026 | Bench memory corrected: the emulated SE/30 has 8 MB. |
| 3 November 2026 | The libsmb2 probe, removed from the repository, is cited through ST-02. |
| 15 December 2026 | Patch taken up by libsmb2 upstream and removed from the repository: link to its last version in the history ([SM-14](sm-14-libsmb2-7.md)). |
