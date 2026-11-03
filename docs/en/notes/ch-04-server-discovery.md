# CH-04 · Server discovery

[Français](../../fr/notes/ch-04-server-discovery.md)

Bench: Snow v1.5.0, Plus with 4 MB and SE/30 with 8 MB, System 6.0.8, real Finder; macOS file sharing on the bench's Mac (`macbook-01.local`), witness Samba 4.19 with `nmbd`. Base revision `fb0c1bc` plus this change. Status: run in emulation; real subnet sweep not tried.

## Purpose

When the user chooses the Mamba entry of the Chooser, the network's SMB servers appear in the list, without typing anything. A `.local` name can also be typed instead of the address. This note describes the implementation, based on the bench of [CH-03](ch-03-shares-and-discovery.md), and its tests.

## How it works for the user

1. The cursor shows a watch during the search, about two seconds.
2. The list shows the saved servers, then the servers found that are not saved, under their name: "MacBook Pro du bureau 1", "TEMOIN"…
3. "Connect" on a server found opens the dialog with its address, the cursor in the user field. After a successful connection, the server joins the saved servers.
4. In the dialog, a name such as `macbook-01.local` is accepted: it is replaced by the address found by the search.

## Design

| Element | File | Role |
| --- | --- | --- |
| Questions and answers | [discovery_packets.c](../../../src/net/discovery_packets.c) | mDNS PTR `_smb._tcp.local` question with the unicast-response bit; NetBIOS *node status*; reading of the answers, merge by address, lookup of a `.local` name; pure functions, tested on the host |
| UDP search | [discovery.c](../../../src/net/discovery.c) | one MacTCP UDP stream, the questions, the answers read during sending then during the listening delay |
| `Control` 132 | [discovery_control.c](../../../src/extension/discovery_control.c) | opening of MacTCP with the room kept for it ([CH-02](ch-02-chooser-connection.md)), subnet or given targets, names converted to MacRoman |
| Chooser | [chooser.c](../../../src/chooser/chooser.c) | search at `fillList`, servers found kept in a handle hung on the list's `refCon` and released at `terminate` |

**Questions.** For each address of the subnet given by MacTCP, at most a `/24`, Mamba sends an mDNS question on port 5353 and a NetBIOS *node status* on port 137. An mDNS answer gives the instance name, the SMB port (SRV), the `.local` name and the address (A). A NetBIOS answer is kept if it announces the `<20>` suffix, file server. A server that answers both appears only once, under its mDNS name.

**Two rounds.** UDP retransmits nothing. Under Snow, on the Plus, a NetBIOS answer was lost before reaching the emulated Macintosh, although the host's relay had passed it on: a server would have disappeared. The search therefore asks its questions in two rounds, each followed by half of the listening delay; the second round leaves out the addresses already found.

**Reading names.** The reading of DNS names, with compression pointers, is adapted from `mdns_get_next_substring`, `mdns_string_skip` and `mdns_string_extract` of [mjansson/mdns](https://github.com/mjansson/mdns), revision `a569c47`, in the public domain. Fields are read byte by byte, compression pointers bounded to 16 jumps and names to 64 labels. The library's sending and receiving, written for BSD sockets, are not taken.

**MacTCP UDP layer.** `UDPCreate` (20), `UDPRead` (21), `UDPBfrReturn` (22), `UDPWrite` (23) and `UDPRelease` (24). The field offsets were read in `UDPPB.h` of Apple's TCP sample, without taking any lines from it, then checked by the test ([mactcp_defs.h](../../../src/net/mactcp_defs.h)). Each datagram read is given back through `UDPBfrReturn`. The local port is chosen above 50000: Snow's NAT does not forward UDP from a port below 1024.

## Bench

Under Snow, the emulated Macintosh's subnet is the NAT's, where there is no server. The tests therefore use explicit targets:

- **MambaTest** asks the driver for an mDNS search towards the host (port 5353) and a NetBIOS search towards the witness Samba's `nmbd`. That `nmbd` is reached through a UDP relay on the host, on port 1137 ([udp-relay.py](../../../scripts/udp-relay.py)), which the network bench starts and stops like the TCP relay.
- **The Chooser** reads targets from the "Mamba Discovery" file of the System Folder, written by `MAMBA_DISCOVERY`. Without that file, it sweeps the subnet.

```bash
MAMBA_DISCOVERY="ADDRESS 5353 mdns,ADDRESS 1137 nbns" MAMBA_CHOOSER=1 MAMBA_SECONDS=60 scripts/network-bench.sh --drag 20,9,40,123,26000 --click 98,250,38000 --screenshot-at 50000
```

`ADDRESS` is the host's address as seen by Snow.

## Results

| Test | Plus | SE/30 |
| --- | --- | --- |
| Host tests: questions, real answers from the Mac, Avahi and `nmbd`, every truncation, compression loop, merge, `.local` name | pass | — |
| MambaTest, mDNS: "MacBook Pro du bureau 1", `macbook-01.local`, `192.168.1.175`, port 445 | three passes out of three, about 138 ticks | pass, 122 ticks |
| MambaTest, NetBIOS: "TEMOIN" | three passes out of three, about 140 ticks | pass, 131 ticks |
| Chooser: "MacBook Pro du bureau 1" appears below the saved servers | observed | — |
| Chooser: server found, "Connect", dialog with the address, "Shares…", "Mac Classic" mounted | observed | — |
| Chooser: `macbook-01.local` typed, share "Mac Classic", volume mounted | — | observed |
| Network bench, diagnostic | 125 checks out of 125 | 125 checks out of 125 |
| Network bench, production | 68 checks out of 68 | 68 checks out of 68 |
| System matrix, RAM volume | 57 checks out of 57 in all six cells | |

Before the two rounds, the Plus had failed two passes out of three on the NetBIOS question, and one out of three on the mDNS question.

## Memory

The search allocates its buffers in the heap of the application that calls the driver, here the Chooser: 8 KB of receive buffer for MacTCP, the list of targets and that of servers, given back at the end. The search code makes the extension larger. At startup, the free system heap goes from 20,880 to 18,476 bytes in production on the SE/30. On the same machine, MambaTest, which opens MacTCP itself before connecting, now leaves only 432 bytes of system heap free. The Chooser is not affected: the room kept for MacTCP is given back before MacTCP opens.

## Limits

- The sweep of a real subnet was not tried: neither its duration on a Plus (508 questions) nor the answers of other devices.
- The search blocks the Chooser during the questions and the listening delay.
- Only servers on the Macintosh's subnet are found, and only if they answer mDNS or NetBIOS.
- A `.local` name is resolved only if the Chooser's search found the server.
- At most 16 servers found are kept.
- Classic DNS names are not supported: discovery and `.local` names replace them.

## Revisions

| Date | Revision |
| --- | --- |
| 19 October 2026 | Written. |
| 19 October 2026 | Bench memory corrected: the emulated SE/30 has 8 MB. |
| 19 October 2026 | The unicast subnet sweep is replaced by a search by broadcast: see [CH-05](ch-05-broadcast-discovery-and-dialog.md). |
| 3 November 2026 | Machine, account and Internet router names anonymised. |
