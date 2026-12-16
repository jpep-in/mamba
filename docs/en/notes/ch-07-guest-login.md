# CH-07 · Guest login

[Français](../../fr/notes/ch-07-guest-login.md)

Bench: Snow v1.5.0, Plus with 4 MB, System 6.0.8, network image of [NT-01](nt-01-mactcp-under-snow.md), diagnostic profile (`MambaTrace.bin` and `MambaChooser.bin`); Samba 4.19.9 of the comparison server ([BN-04](bn-04-appleshare-comparison.md)), share `banc` open to guests. Base revision `44407ac` plus this change. Status: run in emulation; build option off by default.

## Purpose

AppleShare's login dialog offers "Guest" or "Registered User". SMB knows guests too: the server accepts a user it does not know, with an empty password, and gives it its guest account. Samba does so with `map to guest = Bad User` and `guest ok = yes` on the share; macOS with the guest access of file sharing. Windows 10 and 11 refuse these connections by default. This note adds that choice to Mamba's dialog and checks that it works.

## Dialog

Two radio buttons, "Guest" and "Registered User", follow the server in the connection dialog (DITL -4080, items 13 and 14). "Guest" hides the user and the password, and the connection leaves with an empty name. A saved server without a user reopens the dialog on "Guest"; a new server opens it on "Registered User", as AppleShare does. The choice survives a failed connection.

## Driver

An empty name in `MambaConnect` asks for a guest login: the NTLMSSP session leaves with user `guest` and an empty password ([smb_session.c](../../../src/extension/smb_volume/smb_session.c)).

**Signing.** A guest session has no signing key: the client must not sign it, even when the server requires signing (MS-SMB2, 3.2.5.3.1). libsmb2 ignored the `IS_GUEST` and `IS_NULL` flags of the SESSION_SETUP reply. Observed on the host with the session of the probe of [ST-02](st-02-libsmb2-probe.md) in SMB 3.1.1: session accepted, then `STATUS_ACCESS_DENIED` at TREE_CONNECT, and in Samba's log "Bad SMB2 signature for message". In SMB 2.1, Mamba's dialect, the same session reads `Banc-1Mo` in full, cksum `2100622641 1048576`, Samba not requiring signing. Patch [0006](../../../patches/libsmb2/0006-guest-session-unsigned.patch) stops signing a session marked guest or anonymous, for the case of a server that requires signing.

## Run

Command, the bench relay exposing the comparison Samba on port 2446 of the host (`scripts/netatalk/run.sh relay`):

```bash
MAMBA_CHOOSER=1 MAMBA_SECONDS=180 scripts/network-bench.sh --drag 20,9,40,123,26000 --click 98,250,38000 --click 385,178,44000 --keys "52000,ADDRESS:2446" --click 142,113,56000 --keys "62000,{return}" --keys "104000,{return}" --screenshot-at 150000
```

**Observed** (exit code 0): "Guest" checked, the user and password fields hidden; the share list shows `banc`; the "banc" volume appears on the desktop; the Chooser saves `ADDRESS:2446/banc` without a user. The same dialog, in "Registered User" with the test account, still mounts `temoin` of the witness Samba. Network bench (`scripts/network-bench.sh`, Plus and SE/30): 201 checks out of 201 each.

## Build option

The guest choice is built only with the CMake option `MAMBA_GUEST_LOGIN` (`-DMAMBA_GUEST_LOGIN=ON`), off by default. Without it, the dialog goes back to its layout without radio buttons and the driver passes the name as typed: the delivered floppy does not offer guests. Check: the string "Registered User" and the user `guest` are absent from `Mamba.bin` and `MambaInit.flt` by default, present with the option. Patch 0006 stays applied in both cases.

![Connection dialog as a guest, built with the option: the user and the password are hidden](../../images/connection-guest.png)

## macOS file sharing

On the real SE/30, the guest login to a Mac under macOS 15.7.4 gave nothing. Reproduced from the host with the session of the probe of [ST-02](st-02-libsmb2-probe.md), in SMB 2.1, against the "Mac Classic" share open to guests (`sharing -l`: `guest access: 1`):

| Mac settings | Result |
| --- | --- |
| Guests not allowed in Users & Groups | `guest` or `Guest` without a password: `STATUS_ACCOUNT_RESTRICTION`; anonymous session: `STATUS_LOGON_FAILURE` |
| "Allow guest users to connect to shared folders" on (`AllowGuestAccess` = 1) | Session accepted but unsigned reply, rejected by libsmb2 without patch; accepted with patch 0006, then `STATUS_BAD_NETWORK_NAME` at TREE_CONNECT |
| File sharing restarted, "Everyone" read-only on the folder | Same result; `smbutil view -g //127.0.0.1` lists only `IPC$` |

`sysadminctl` confirms SMB guest access and the guest account are on. Unverified hypothesis: the shared folder sits inside the home folder, mode `750`, which the guest cannot traverse; macOS would then hide the share from guests. A shared folder outside the home folder, in `/Users/Shared`, would settle it.

### Shared folder outside the home folder

Run of 16 December 2026, macOS 27.2.1, Mamba `f137267`, libsmb2 `42ae6b4`. The home folder is now mode `700`, and `smbutil view -g //127.0.0.1` still lists only `IPC$`. A folder `/Users/Shared/Mamba Invite`, created with `sharing -a "/Users/Shared/Mamba Invite" -S "Mamba Invite" -s 001 -g 001 -R 1`, appears to a guest in `smbutil view -g`: the hypothesis above is confirmed.

From the host, libsmb2's `smb2-ls` with user `guest` and the empty password, in SMB 2.1 and 3: without a patch, "Session setup reply is not signed but signing is required"; with the upstream candidate described below, the share list and the reading of `Lisez-moi.txt`, 18 correct bytes; with the `sign` argument, an explicit refusal.

Under Snow, Plus, System 6.0.8, Mamba built with `MAMBA_GUEST_LOGIN`, through the Chooser as "Guest" at the Mac's address (`MAMBA_NO_SAMBA=1 MAMBA_CHOOSER=1 scripts/network-bench.sh` with the clicks of the Trial section), exit code 0: with the repository's patch 0006 as with the candidate, the "Mamba Invite" volume appears on the desktop and its window lists `Lisez-moi.txt`. The Finder cannot open that file, created under macOS without a Macintosh type, for lack of an application on the bench disk: reading a file through the volume is therefore still not checked under Snow.

**Upstream candidate.** It tells the signing the application asked for (`sign_requested`) from the signing the server requires: only the former has SESSION_SETUP announce `SIGNING_REQUIRED` (MS-SMB2 3.2.4.2.3); a guest session fails if the application asked for signing, and is not signed otherwise; an anonymous session, NTLMSSP without a password, is never signed (3.2.5.3.1). Against a Samba 4.19 set to `server signing = mandatory` with a share open to guests, it gives the same results as against macOS, and Mamba mounts and lists the volume with either version. Neither Samba nor macOS imposes signing on a guest that announces `SIGNING_REQUIRED`; a server following 3.3.5.5.3 to the letter would, nor does Windows 11 (next section). Without the guest option, the network bench with this version passes: 203 checks of 203 on the Plus and the SE/30, 115 of 115 in the production profile.

### Windows 11

Run of 16 December 2026 against Windows 11 Pro, build 26300, ARM64, in a UTM virtual machine on the development Mac, on a bridged network. The SMB server requires signing (`RequireSecuritySignature` true, the default). The `Mamba` share (`C:\MambaPartage`) is read-only for Everyone. For the guest, three settings of the virtual machine are changed: Guest account enabled, Guest removed from the "Deny access to this computer from the network" right, `LimitBlankPasswordUse` set to 0.

From the host, libsmb2's `smb2-ls`, in SMB 2.1, 3.0 and 3.1.1:

| Case | Without patch (`43095d9`) | Candidate (`9be7de6`) |
| --- | --- | --- |
| Account, with or without `sign` | lists | lists |
| Guest | "Session setup reply is not signed but signing is required" | lists |
| Guest with `sign` | same refusal | "Guest session refused: signing was requested" |
| Anonymous | `STATUS_ACCESS_DENIED` | `STATUS_ACCESS_DENIED` |

Under Snow, Plus, System 6.0.8, Snow reaching only the host, Mamba goes through a temporary `scripts/tcp-relay.py` relay from the host (port 1449) to port 445 of the virtual machine:

- with an account, `MAMBA_NO_SAMBA=1 MAMBA_SMB_PORT=1449 MAMBA_SMB_ACCOUNT=… MAMBA_SHARE=Mamba MAMBA_FINDER=1 scripts/network-bench.sh`, the repository's diagnostic profile, exit code 0: volume mounted, window of two items, `Lisez-moi.txt` opened by TeachText with its text;
- as guest, Mamba built with `MAMBA_GUEST_LOGIN`, through the Chooser at address `host:1449`, exit code 0: with the repository's patch 0006 as with the candidate, the "Mamba" volume appears and its window lists `Dossier` and `Lisez-moi.txt`.

Windows 11 too therefore accepts an unsigned guest session from a client that announces `SIGNING_REQUIRED`, although the server requires signing: none of the three servers tried applies 3.3.5.5.3 to the letter, and the repository's patch 0006 is enough against each.

## Limits

- Works against Samba, against macOS with a shared folder outside the home folder, and against Windows 11 once guest access is enabled; not yet tried against a NAS.
- In SMB 3.1.1, libsmb2 always signs TREE_CONNECT; a guest session still fails there against Samba, not against Windows 11. Mamba negotiates SMB 2.1 and is not affected.
- As guest, only the mount and the list are checked; reading a file through the mounted volume is checked under Snow only with an account against Windows 11.
- The upstream candidate is not in the repository, which keeps the original patch 0006, enough against Samba, macOS and Windows 11.

## Revisions

| Date | Revision |
| --- | --- |
| 21 October 2026 | Written. |
| 25 October 2026 | Build option `MAMBA_GUEST_LOGIN`, off by default; runs against macOS file sharing. |
| 3 November 2026 | Bench paths updated: `scripts/samba.sh`, `scripts/samba/`, `scripts/netatalk/`; the libsmb2 probe is cited through ST-02. |
| 16 December 2026 | Guest against macOS with a folder outside the home folder, and against a Samba that requires signing; upstream candidate of 0006; Windows 11 with an account and as guest. |
