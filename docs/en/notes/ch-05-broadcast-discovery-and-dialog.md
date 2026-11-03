# CH-05 · First hardware test, broadcast discovery and simplified dialog

[Français](../../fr/notes/ch-05-broadcast-discovery-and-dialog.md)

Bench: real Macintosh Plus and SE/30 under French System 6.0.8, BlueSCSI v2 as a Wi-Fi DaynaPORT, MacTCP 2.0.6; Snow v1.5.0, Plus with 4 MB and SE/30 with 8 MB, System 6.0.8, witness Samba 4.19. Base revision `19841ae` plus this change. Status: hardware tests reported by the user, before and after the fixes; fixes also run in emulation.

## Purpose

The user installed Mamba from the distribution floppy on their machines. This note reports that first hardware test, the defects it showed and their fixes: the server search by broadcast and the simplified connection dialog.

## First hardware test

| Machine | Observation |
| --- | --- |
| Plus | The MambaChooser entry is shown. Empty list after 2 to 3 seconds. Connection by address: "The server could not be reached. Error -5 (MacTCP -108)" |
| Plus, MacTCP first opened by MacTCP Ping | The Chooser stays on the watch for several minutes when the entry is opened |
| SE/30 | Same wait when the entry is opened; then connection and volume mounted |

**MacTCP -108.** The error comes from MacTCP's first opening, for want of room in the system heap ([CH-02](ch-02-chooser-connection.md)). The room kept since startup, 24 KB, was not enough on this Plus. The cause is not measured: a system heap more loaded than the bench's (French System, AppleTalk 58, Wi-Fi DA), a different need of MacTCP on hardware, or a reservation that failed at startup. On the SE/30, the connection succeeded.

**Search lasting several minutes.** The search asked every address of the subnet, 253 addresses, two questions each, in two rounds. On a real network, each address with no machine costs an unanswered ARP request. The search waited for each send up to 30 ticks before the next one, then reused the same parameter block, possibly still held by MacTCP. The bench had not shown it: under Snow, the Chooser read two explicit targets from the "Mamba Discovery" file, and the NAT answers for any address. [CH-04](ch-04-server-discovery.md) stated that the sweep of a real subnet had not been tried.

**Empty list on the Plus.** The search opens MacTCP first; its failure with -108 was not reported.

## Search by broadcast

An mDNS question (PTR `_smb._tcp.local`, unicast-response bit) sent to the subnet's broadcast address, port 5353, and a NetBIOS *node status* sent to the same address, port 137, were tried from the host Mac, on the user's network (`192.168.1.255`):

| Question | Answers, in unicast to the question's port |
| --- | --- |
| mDNS, broadcast | host Mac (`192.168.1.175`), box Internet (`192.168.1.254`), moode (`192.168.1.158`): the three SMB servers that `dns-sd -B _smb._tcp` shows |
| NetBIOS *node status*, broadcast, with or without the B bit | moode (Samba with `nmbd`): its full name table, 193 bytes |

The subnet search therefore asks two questions, to the broadcast address given by MacTCP (`address | ~mask`), in two rounds: four sends instead of 1,012, and no ARP request. The bench's explicit targets are still asked in unicast.

**UDP calls.** Each question is started by an asynchronous `UDPWrite`; the answers are read while waiting for its end. A write that MacTCP has not completed within 30 ticks is never reused: the search sends nothing more, then `UDPRelease` ends the pending calls, whose end is awaited before the buffer and the question are given back ([discovery.c](../../../src/net/discovery.c)).

**Errors.** If MacTCP does not open or gives no address, the driver returns the error, and the Chooser shows it instead of an empty list. A missing extension is reported likewise when the entry is opened.

## Connection dialog

- **No share field.** The dialog asks for the server, the user and the password. "Connect" opens the session and asks for the list of shares; if there is only one, Mamba mounts it directly, otherwise the list is shown, with the share saved for that server selected beforehand. The "Shares…" button is gone.
- **Input kept.** After a failure or when the share choice is abandoned, the dialog opens again with the server and the user, the cursor in the password field, empty.
- **MacTCP without room.** When MacTCP's last error is -108, the alert says so: "MacTCP has no room in the system heap. Restart, then connect before opening other applications."

## Tests in emulation

```bash
MAMBA_MACHINE=SE30 scripts/network-bench.sh
```

```bash
MAMBA_CHOOSER=1 MAMBA_SECONDS=200 scripts/network-bench.sh --drag 20,9,40,123,26000 --click 98,250,38000 --click 385,178,46000 --keys "50000,ADDRESS:1446{tab}mamba{tab}xx" --keys "56000,{return}" --keys "92000,{return}" --keys "98000,PASSWORD" --keys "104000,{return}" --keys "142000,{return}" --screenshot-at 185000
```

| Test | Plus | SE/30 |
| --- | --- | --- |
| Network bench, diagnostic, with the subnet search | 125 checks out of 125 | 125 checks out of 125 |
| Subnet search under Snow: four questions accepted by MacTCP, no error, no answer (the NAT drops broadcasts) | 142 ticks | 142 ticks |
| Chooser: wrong password, alert -5023, dialog opened again with server and user | observed | not tried |
| Chooser: right password, list of the witness Samba's three shares, "temoin" mounted and saved | observed | not tried |

No bench log contains the test password.

## Hardware test after the fixes

Revision `0e1bd53`, real SE/30, reported by the user:

| Test | Observation |
| --- | --- |
| BlueSCSI Wi-Fi set through `bluescsi.ini` rather than through the Wi-Fi DA | steadier connection |
| Server search by broadcast | fast, list filled |
| Copy of a 38 MB file from the Mamba volume to the local disk | completed in 31 minutes, that is about 21 KB/s; throughput seen by the Internet router between 130 and 220 kbit/s, headers included |
| Fetch, FTP in active mode, from a temporary server on the host Mac | connection and login accepted; every data connection the server opens to the SE/30 is refused (`425`), even after a 1.5-second wait. Fetch 2.1.2 offers no passive mode |
| Fetch 3, FTP in passive mode, 10 MB random file | 116.7 seconds, that is about 88 KB/s, according to the server as to Fetch; about 800 kbit/s seen by the Internet router, headers included |

For comparison, the BlueSCSI documentation gives about 60 KB/s with Fetch on a PowerBook 180 (68030 at 33 MHz) linked through the same BlueSCSI, and 80 KB/s with a real DaynaPORT. On the same SE/30 and the same BlueSCSI, Fetch therefore receives about four times faster than Mamba, and faster than the documentation's PowerBook 180. Fetch also writes to the local disk: the gap comes from Mamba, not from the disk. Where Mamba loses that time is not measured. Incoming connections to the SE/30 fail, while the connections it opens succeed; the cause, probably the BlueSCSI over Wi-Fi, is not established. Mamba only opens outgoing connections.

## Limits

- The search by broadcast was only tried on the SE/30; the servers found were not recorded.
- Mamba receives about four times slower than Fetch on the same hardware; the cause is not measured.
- A Windows server that does not answer a broadcast *node status* is not found; none was tried.
- Mounting a single share directly was not tried: the witness Samba and the bench's Mac offer several.
- The room MacTCP needs on the real Plus is not measured; the 24 KB reservation stays that of [CH-02](ch-02-chooser-connection.md).

## Revisions

| Date | Revision |
| --- | --- |
| 19 October 2026 | Written. |
| 20 October 2026 | Hardware test after the fixes: search by broadcast, 38 MB copy. |
| 20 October 2026 | Copy duration; Fetch tried in active FTP, incoming connections refused. |
| 20 October 2026 | Fetch 3 in passive mode: 88 KB/s, the hardware's ceiling. |
| 20 October 2026 | Mounting a single share directly is abandoned: the list carries the choice of [SM-13](sm-13-unchecked-replies.md). |
| 3 November 2026 | Machine, account and Internet router names anonymised. |
