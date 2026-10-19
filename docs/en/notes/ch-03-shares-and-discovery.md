# CH-03 · Share list, forgotten servers, names and discovery

[Français](../../fr/notes/ch-03-shares-and-discovery.md)

Bench: Snow v1.5.0, Plus and SE/30, 4 MB, System 6.0.8, real Finder, witness Samba 4.19 and macOS file sharing. Base revision `36ac019` plus this change. Status: run in emulation, except the part on names and discovery, which remains a study.

## Purpose

Complete the connection through the Chooser ([CH-02](ch-02-chooser-connection.md)): choose a share from the list of the server's shares, forget a saved server, then establish what name resolution and server discovery would require under MacTCP.

## Share list

**libsmb2.** The pinned revision contains a self-contained srvsvc client, `smb2_share_enum_async` ([smb2-share-enum.c](../../../external/libsmb2/lib/smb2-share-enum.c)): opening of the `srvsvc` pipe on `IPC$`, `NetrShareEnum` through `FSCTL_PIPE_TRANSCEIVE`, without libdcerpc. It allocates its 64 KB read buffer only if the reply exceeds the IOCTL's output, itself 64 KB: that case does not arise for a few dozen shares, and no patch is needed.

**A single login.** A libsmb2 connection targets a single share. To avoid repeating the negotiation and the login, about 20 seconds on the Plus, once a share is chosen Mamba sends a raw `TREE_CONNECT` (`smb2_cmd_tree_connect_async`) on `\\server\share` in the same session. libsmb2 makes the new tree the one of the requests that follow.

**Driver.** Two `Control` codes are added ([mamba_api.h](../../../src/extension/mamba_api.h)):

| Code | Effect |
| --- | --- |
| 130 (`kMambaCsListShares`) | Session on `IPC$`, list of the disk shares (type `STYPE_DISKTREE`, without hidden shares nor those whose name ends with `$`), 24 at most; the session stays open |
| 131 (`kMambaCsCloseSession`) | Closes the session left open without a share chosen |

A `Control` 129 that follows, for the same server and user, only does the `TREE_CONNECT`, then mounts the volume. It says so through the `same_session` field of `MambaConnect`. For another server, the list session is closed, then a complete connection takes place.

**Chooser.** The dialog gains a "Shares…" button: it asks the driver for the list, presents it in a second dialog (List Manager list in a user item, double-click or "Connect"), then connects the chosen share. A "Forget" button, present for a saved server, removes it from the `'MbSv'` resource and from the list.

## Tests

MambaTest checks the new calls on the witness Samba: the list of the three shares without `IPC$`, the connection of `temoin-ad` in the same session (`same_session`), then the unmount, and finally a list followed by a close without a choice.

| Test | Result (exit code 0) |
| --- | --- |
| Network bench, diagnostic, Plus and SE/30 | 123 checks out of 123 |
| Network bench, production, Plus and SE/30 | 66 checks out of 66 |
| System matrix, RAM volume | 57 checks out of 57 in all six cells |

| Measurement, Plus | Value |
| --- | ---: |
| Share list (login included) | 1,351 ticks |
| Connection of the chosen share, in the same session, mount included | 1,095 ticks, 4 SMB requests |
| libsmb2 block peak after the list and the connection | 72,888 bytes |

Durations are Snow's and only serve for comparison.

In the Chooser:

| Test | Result |
| --- | --- |
| Plus, witness Samba: "Shares…", list "temoin", "temoin-flux", "temoin-ad", "Connect" | "temoin" mounted; the relay saw a single TCP connection |
| SE/30, macOS share: "Shares…" | five shares: the three public folders, "Mac Classic" and the "mamba" home folder |
| SE/30, macOS share: double-click on "Mac Classic" | volume mounted, window opened in the Finder |
| Plus: "Connect" on a saved server, then "Forget" | server removed from the list |

A MambaTest throughput test failed once on the SE/30 with MacTCP error -23016 (`duplicateSocket`); it did not happen again on the next pass.

## Server names: study

A server is still designated by its IPv4 address. Three resolution routes are possible:

- **DNS through MacTCP's resolver.** The resolver is the `dnrp` code of the MacTCP file, opened by an `OPENRESOLVER` selector then called with `STRTOADDR`. Two versions of its interface were read, without taking any line from them: Apple's `DNR.c` (1988), which passes the selector as a long integer, and the copy from Cloud 7 0.5.4 in the MacPack image, which declares it `short`. The exact form of the call is to be established by an experiment. For that, `STRTOADDR` on an address in digits, resolved without a network, is enough. A real resolution requires a name server configured in MacTCP and local names known to that server, which the bench does not provide.
- **NetBIOS (NBNS).** A name query goes out as a UDP broadcast to port 137. Snow's NAT does not forward broadcasts: it forwards only unicast UDP whose source port is above 1023. The host Mac answered no NBNS query, neither name nor *node status*, not even for its own NetBIOS name (`MAC-036C2F`). The witness Samba has NetBIOS disabled.
- **mDNS (`.local`).** It requires multicast, which MacTCP does not offer.

## Discovery: study

- **Unicast NBNS sweep** ([SM-07](sm-07-nbns-discovery-proposal.md)). It passes Snow's NAT and needs no broadcast. However, it only finds servers that answer NBNS: Windows, and Samba with `nmbd`. macOS file sharing did not answer it. Trying it would require an NBNS responder reachable from the host on port 137, already taken on this Mac.
- **DNS-SD (`_smb._tcp`).** It relies on mDNS, hence on multicast: impossible with MacTCP, possible with Open Transport, outside the System 6 targets.
- **Conclusion.** M7's acceptance criterion leaves discovery optional as long as manual entry is reliable. With the share list and saved servers, entry comes down to the server's address and the account. Discovery and name resolution are deferred. They will be taken up with a bench able to check them: a real local network with a Windows server or Samba with `nmbd`, and a name server configured in MacTCP.

## Limits

- Run in emulation only.
- Names typed in the dialog are passed as they are: a non-ASCII share name must be chosen from the list, where it keeps its UTF-8 encoding.
- The list session stays open if the Chooser is closed other than by "Cancel"; it is closed by the next connection.
- 24 shares at most are presented; the total number is given to the driver.

## Revisions

| Date | Revision |
| --- | --- |
| 19 October 2026 | Written. |
