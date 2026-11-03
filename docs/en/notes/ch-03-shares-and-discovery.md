# CH-03 · A server's shares and server discovery

[Français](../../fr/notes/ch-03-shares-and-discovery.md)

Bench: Snow v1.5.0, Plus with 4 MB and SE/30 with 8 MB, System 6.0.8, real Finder; witness Samba 4.19, with `nmbd` and Avahi for the discovery bench; macOS file sharing on the bench's Mac (`macbook-01.local`). Base revision `36ac019` plus this change. Status: share list run in emulation; discovery studied on the host bench, not yet programmed in Mamba.

## Purpose

From the Chooser, the user can now choose the share from the list of the server's shares, and forget a saved server. This note describes these two functions and their tests. It then establishes, through a bench, how Mamba will be able to find the network's servers without multicast, which MacTCP does not offer.

## Three distinct needs

| Need | What the user types | Mechanism | State |
| --- | --- | --- | --- |
| A server's shares | the server's address; Mamba offers its shares | srvsvc on `IPC$` | done |
| Server name | a name (`macbook-01.local`, `nas.home`) instead of the address | mDNS or DNS | studied |
| Server discovery | nothing: the Chooser shows the network's servers | mDNS (`_smb._tcp`) and NetBIOS | studied |

## Share list

- **libsmb2.** The pinned revision contains a self-contained srvsvc client, `smb2_share_enum_async` ([smb2-share-enum.c](../../../external/libsmb2/lib/smb2-share-enum.c)), without libdcerpc. Its 64 KB read buffer is allocated only if the reply exceeds the IOCTL's output, also 64 KB, which does not happen for a few dozen shares.
- **A single login.** A libsmb2 connection targets a single share. Once the share is chosen, Mamba sends a raw `TREE_CONNECT` (`smb2_cmd_tree_connect_async`) in the same session; libsmb2 makes the new tree the one of the requests that follow. The negotiation and the login, about 20 seconds on the Plus, are done only once.
- **Driver.** `Control` 130 (`kMambaCsListShares`) opens a session on `IPC$`, returns up to 24 disk shares (without hidden shares nor those whose name ends with `$`) and keeps the session. The `Control` 129 that follows, for the same server and user, only does the `TREE_CONNECT` and says so through the `same_session` field of `MambaConnect`. `Control` 131 (`kMambaCsCloseSession`) closes the session without a choice.
- **Chooser.** "Shares…" presents the list in a second dialog; a double-click or "Connect" mounts the share. "Forget" removes a saved server.

| Test | Result |
| --- | --- |
| Plus, witness Samba: "Shares…", then "temoin" | three shares listed; "temoin" mounted; a single TCP connection seen by the relay |
| SE/30, macOS share: "Shares…", then "Mac Classic" | five shares listed, including the account's home folder; volume mounted, window opened |
| Plus: "Forget" on a saved server | server removed from the list |
| Network bench, diagnostic, Plus and SE/30 | 123 checks out of 123 |
| Network bench, production, Plus and SE/30 | 66 checks out of 66 |
| System matrix, RAM volume | 57 checks out of 57 in all six cells |

MambaTest checks the list, the connection in the same session and the close without a choice. On the Plus, the list takes 1,351 ticks, login included, and the connection of the chosen share 1,095 ticks with 4 SMB requests, mount included; the libsmb2 block peaks at 72,888 bytes. A MambaTest throughput test failed once on the SE/30 with MacTCP error -23016 (`duplicateSocket`), without happening again.

## How a Mac finds servers

The macOS Finder finds SMB servers through Bonjour: mDNS, service `_smb._tcp`. On the bench's network, `dns-sd -B _smb._tcp` shows the Mac itself, "moode" and the file server of the Internet router.

mDNS normally asks by multicast, which MacTCP does not offer. But an mDNS responder also answers a question sent **in unicast** to its port 5353, from an ordinary port, if it comes from its subnet (RFC 6762, sections 5.5 and 6.7). The bench checks it:

| Unicast question | Responder | Answer |
| --- | --- | --- |
| PTR `_smb._tcp.local`, to `192.168.1.175:5353` | the Mac's mDNSResponder | 270 bytes: instance "MacBook Pro du bureau 1", SRV port 445 on `macbook-01.local`, A `192.168.1.175` |
| PTR `_smb._tcp.local`, from a neighbouring container | the witness Samba's Avahi | instance "Samba temoin", SRV port 445 on `temoin.local`, A `10.88.0.26` |
| The same, from the host through Podman's port redirection | the witness Samba's Avahi | none: the question does not come from the container's subnet |

A single question therefore returns the server's name, its port and its IPv4 address.

## NetBIOS with a Linux server

With `nmbd` running, the witness Samba answers in unicast, on its port 137, from the host:

| Question | Answer |
| --- | --- |
| *Node status* | `TEMOIN <00>`, `TEMOIN <03>`, `TEMOIN <20>` (file server), `WORKGROUP <00>`, `WORKGROUP <1E>` |
| Name `TEMOIN <20>` | address `10.88.0.26` |

The bench's Mac, for its part, answers no NBNS question.

## Consequences for Mamba

- **Discovery.** Mamba can ask each address of its subnet, 254 at most, in unicast UDP: on port 5353 for Macs, Linux with Avahi and NAS devices that announce Bonjour; on port 137 for Windows and Samba with `nmbd`. Neither multicast nor broadcast is needed: MacTCP is enough, with a UDP layer (UDPCreate, UDPWrite, UDPRead) to write.
- **`.local` names.** The answers of that search also give the names: `macbook-01.local` can be resolved without a name server.
- **Limit.** A responder only answers questions from its subnet. A Mac linked through a MacIP gateway must receive an address on that subnet, which is the usual case.
- **Bench in emulation.** Snow's NAT sends the emulated Macintosh's questions from the host: the bench's Mac and the devices of the local network see them come from their subnet and will answer. The container's Samba will not answer in mDNS, because of Podman's redirection, but will answer in NBNS on the host's port 1137.

## mdns library

[mjansson/mdns](https://github.com/mjansson/mdns) is a C mDNS and DNS-SD library, with no allocation, in the public domain (Unlicense), with no published version. It was not cloned; its `mdns.h` file was read online.

- **Reusable as is.** Record decoding: `mdns_string_extract`, `mdns_record_parse_ptr`, `mdns_record_parse_srv`, `mdns_record_parse_txt`, `mdns_record_parse_a`. These functions work on a buffer, read fields through `memcpy`, which suits the 68000, bound compression pointers (16 jumps) and use neither 64-bit integers nor floating point.
- **To replace.** Sending and receiving, `mdns_query_send` and `mdns_query_recv`, assume BSD UDP sockets and call `sendto`, `recvfrom` and `getsockname`. Under MacTCP, the question, a few dozen bytes, will be built by Mamba, and the answers passed to the decoder.
- **Integration.** Submodule pinned on a SHA in `external/`, unmodified; `mdns_record_parse_a` writes a `struct sockaddr_in`, already provided by Mamba's socket layer.

## Method

Bonjour search on the host: `dns-sd -B _smb._tcp local.` and `dns-sd -G v4 macbook-01.local`. Unicast questions written for this bench in Python (outside the repository): PTR `_smb._tcp.local` then SRV to port 5353 of an address; NBNS *node status* and name question to port 137.

The witness Samba now starts `nmbd` (name `TEMOIN`) and Avahi, which announces `_smb._tcp` through a service file ([smb.service](../../../scripts/samba/smb.service)). `run.sh samba-start` publishes their UDP ports on the host:

```bash
scripts/samba.sh start
```

The container's port 137 on `127.0.0.1:1137`, port 5353 on `127.0.0.1:15353`.

## Limits

- Discovery and `.local` names are studied, not programmed.
- A classic DNS name (`nas.home`) requires MacTCP's resolver and a name server. Two versions of the resolver's interface, read without taking lines from them, differ on the selector's size: an experiment must settle it.
- A share name typed in the dialog is passed as it is; a non-ASCII name must be chosen from the list.
- The list session stays open if the Chooser is closed other than by "Cancel"; the next connection closes it.

## Revisions

| Date | Revision |
| --- | --- |
| 19 October 2026 | Written. |
| 19 October 2026 | Rewritten around the three needs; discovery bench: unicast mDNS on the Mac and Avahi, NBNS with `nmbd`, review of the mdns library. |
| 19 October 2026 | Discovery and `.local` names are implemented: see [CH-04](ch-04-server-discovery.md). |
| 19 October 2026 | Bench memory corrected: the emulated SE/30 has 8 MB. |
| 3 November 2026 | Bench paths updated: `scripts/samba.sh`, `scripts/samba/`, `scripts/netatalk/`; the libsmb2 probe is cited through ST-02. |
| 3 November 2026 | Machine, account and Internet router names anonymised. |
