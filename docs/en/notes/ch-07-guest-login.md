# CH-07 · Guest login

[Français](../../fr/notes/ch-07-guest-login.md)

Bench: Snow v1.5.0, Plus with 4 MB, System 6.0.8, network image of [NT-01](nt-01-mactcp-under-snow.md), diagnostic profile (`MambaTrace.bin` and `MambaChooser.bin`); Samba 4.19.9 of the comparison server ([BN-04](bn-04-appleshare-comparison.md)), share `banc` open to guests. Base revision `44407ac` plus this change. Status: run in emulation.

## Purpose

AppleShare's login dialog offers "Guest" or "Registered User". SMB knows guests too: the server accepts a user it does not know, with an empty password, and gives it its guest account. Samba does so with `map to guest = Bad User` and `guest ok = yes` on the share; macOS with the guest access of file sharing. Windows 10 and 11 refuse these connections by default. This note adds that choice to Mamba's dialog and checks that it works.

## Dialog

Two radio buttons, "Guest" and "Registered User", follow the server in the connection dialog (DITL -4080, items 13 and 14). "Guest" hides the user and the password, and the connection leaves with an empty name. A saved server without a user reopens the dialog on "Guest"; a new server opens it on "Registered User", as AppleShare does. The choice survives a failed connection.

## Driver

An empty name in `MambaConnect` asks for a guest login: the NTLMSSP session leaves with user `guest` and an empty password ([smb_session.c](../../../src/extension/smb_volume/smb_session.c)).

**Signing.** A guest session has no signing key: the client must not sign it, even when the server requires signing (MS-SMB2, 3.2.5.3.1). libsmb2 ignored the `IS_GUEST` and `IS_NULL` flags of the SESSION_SETUP reply. Observed on the host with the session of `experiments/libsmb2` in SMB 3.1.1: session accepted, then `STATUS_ACCESS_DENIED` at TREE_CONNECT, and in Samba's log "Bad SMB2 signature for message". In SMB 2.1, Mamba's dialect, the same session reads `Banc-1Mo` in full, cksum `2100622641 1048576`, Samba not requiring signing. Patch [0006](../../../patches/libsmb2/0006-guest-session-unsigned.patch) stops signing a session marked guest or anonymous, for the case of a server that requires signing.

## Run

Command, the bench relay exposing the comparison Samba on port 2446 of the host (`experiments/netatalk/run.sh relay`):

```bash
MAMBA_CHOOSER=1 MAMBA_SECONDS=180 scripts/network-bench.sh --drag 20,9,40,123,26000 --click 98,250,38000 --click 385,178,44000 --keys "52000,ADDRESS:2446" --click 142,113,56000 --keys "62000,{return}" --keys "104000,{return}" --screenshot-at 150000
```

**Observed** (exit code 0): "Guest" checked, the user and password fields hidden; the share list shows `banc`; the "banc" volume appears on the desktop; the Chooser saves `ADDRESS:2446/banc` without a user. The same dialog, in "Registered User" with the test account, still mounts `temoin` of the witness Samba. Network bench (`scripts/network-bench.sh`, Plus and SE/30): 201 checks out of 201 each.

## Limits

- Tried against Samba only; neither macOS nor a NAS.
- In SMB 3.1.1, libsmb2 always signs TREE_CONNECT; a guest session would still fail there. Mamba negotiates SMB 2.1 and is not affected.
- Only the mount and the share list are checked as guest; reading a file through the mounted volume is not, under Snow.
- Patch 0006 has not been exercised against a server that requires signing.

## Revisions

| Date | Revision |
| --- | --- |
| 21 October 2026 | Written. |
