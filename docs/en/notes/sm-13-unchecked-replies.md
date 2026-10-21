# SM-13 · Unchecked replies, at the user's choice

[Français](../../fr/notes/sm-13-unchecked-replies.md)

Bench: Snow v1.5.0, Plus with 4 MB and SE/30 with 8 MB, System 6.0.8, witness Samba 4.19, signing required by the client in MambaTest. Base revision `2c45f16` plus this change. Status: run in emulation, not yet on hardware.

## Purpose

With a server that requires signing, such as macOS file sharing, checking the HMAC-SHA256 of every reply bounds reading, even in assembly ([SM-11](sm-11-read-throughput.md)). At the user's request, the Chooser offers to stop checking the replies, one mount at a time. This note describes the option, what it removes and its tests.

## What the option removes

| Element | Option unticked (default) | Option ticked |
| --- | --- | --- |
| The SE/30's requests | signed | signed |
| Final reply of the session setup, which authenticates the server | checked | checked |
| Following replies: listings, metadata, data read | checked | **not checked** |
| Confidentiality | none (SMB 2.1 does not encrypt) | none |

Without checking, a machine able to modify the traffic between the Macintosh and the server, through ARP spoofing on the same Wi-Fi for example, can change the contents of a file read or of a listing without Mamba noticing. The option therefore only suits a trusted network.

## Implementation

- **libsmb2, patch 0005** ([0005-skip-reply-signature-check.patch](../../../patches/libsmb2/0005-skip-reply-signature-check.patch)): a `mamba_skip_reply_signatures` variable, zero by default, skips the check of replies other than NEGOTIATE and SESSION_SETUP. The check of the final SESSION_SETUP reply, in `libsmb2.c`, is untouched.
- **Driver**: `MambaConnect` carries a `skip_reply_checks` field. Only the value `kMambaSkipReplyChecks` (`'NoCk'`) turns the check off: a request from an older Chooser entry, where the field does not exist, cannot turn it off by chance. The variable is set only once the share is connected, and reset at the end of the session, on unmount as when the choice is abandoned. The driver's statistics expose it (`replies_unchecked`).
- **Chooser**: a "Speed over safety (trusted network)" check box in the share dialog, unticked at each opening and never saved. The share list is now shown even for a single share, to carry that choice; mounting a single share directly ([CH-05](ch-05-broadcast-discovery-and-dialog.md)) is abandoned.

## Tests

```bash
MAMBA_MACHINE=SE30 scripts/network-bench.sh
```

| Test, under Snow | SE/30 | Plus |
| --- | --- | --- |
| libsmb2 session without signing, 64 KB file | 1,097 ticks | 1,716 ticks |
| Signed, replies checked | 1,220 ticks | 2,100 ticks |
| Signed, replies not checked | 1,103 ticks | 1,723 ticks |
| The file's cksum in all three cases | right | right |
| Driver: option on during the requested mount, zero after unmount | observed | observed |
| Network bench, diagnostic | 135 checks out of 135 | 135 checks out of 135 |
| Chooser: box shown, ticked, share "temoin" mounted | — | observed |

Without checking, a signed session reads as fast as a session without signing.

## Hardware test

Real SE/30 under System 6.0.7, file sharing of a Mac under macOS 15.7.4 Sequoia (version recorded on 21 October 2026), BlueSCSI over Wi-Fi, revision `0af0b98`, reported by the user: copy of an 8.1 MB file by the Finder.

| 8.1 MB copy | Duration | Throughput |
| --- | --- | --- |
| Before the assembly SHA-256 | 5 min 30 | about 25 KB/s |
| Box unticked, replies checked | 4 min 23 | about 31 KB/s |
| Box ticked | 1 min 12 | about 115 KB/s |

With the box ticked, the copy exceeds Fetch's throughput on the same machine (88 KB/s, [CH-05](ch-05-broadcast-discovery-and-dialog.md)).

## Limits

- The option covers all the replies of the mount, not only the data read.

## Revisions

| Date | Revision |
| --- | --- |
| 20 October 2026 | Written. |
| 20 October 2026 | 8.1 MB copy on the real SE/30, box ticked and unticked. |
| 21 October 2026 | Systems of the SE/30 and of the server Mac stated. |
