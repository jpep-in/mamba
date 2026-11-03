# SM-10 · Intermittent connection refusal on the Plus

[Français](../../fr/notes/sm-10-intermittent-connection-refusal.md)

Bench: Snow v1.5.0, Plus with 4 MB and SE/30 with 8 MB, System 6.0.8, diagnostic profile (MambaTrace); server: witness Samba 4.19, through the network bench relay. Base revision `51221b6` plus this change. Status: run in emulation.

## Purpose

On the Plus, the connection of the resident client to the witness Samba sometimes failed: MambaTest showed `connect err=-36 result=-111` after about 1,510 ticks, never on the SE/30 ([FN-04](fn-04-document-types-and-applications.md), [SM-09](sm-09-macos-file-sharing.md)). The `-111` code (`ECONNREFUSED`) suggested a `STATUS_LOGON_FAILURE`, hence a wrong NTLMv2 response computed by the 68000. The cause had to be established and corrected.

## Cause

Authentication was not involved. The TCP connection did not come up:

- **Reused local port.** Left to MacTCP, the local port of each connection is taken between 1024 and 2047. Out of 30 connections on the Plus, four took again a port used by a connection closed 11 to 33 seconds earlier, in host time.
- **Snow's NAT.** The NAT of Snow v1.5.0 keeps a closed TCP connection in its table for 45 seconds (`NAT_TIMEOUT_TCP_CLOSED`, `nat/src/lib.rs`). A SYN whose addresses and ports match an entry of the table is taken as already handled (`handle_outbound_tcp`): it is passed neither to the host nor to the NAT's TCP stack, and no SYN-ACK comes back. Observed in Snow's sources.
- **Error code.** MacTCP repeats the SYN, gives up, and completes `TCPActiveOpen` with `openFailed`, which [socket_shim.c](../../../src/net/socket_shim.c) translates into `ECONNREFUSED`. libsmb2 also translates `STATUS_LOGON_FAILURE` into `ECONNREFUSED`: both causes give `-111`.

The four connections whose port had been reused are exactly the four failures. Why the SE/30 never showed the defect is not established: MacTCP's sequence of ports or the pace of the emulation relative to the host clock may differ; no capture was made on the SE/30 without the correction.

## Correction

[socket_shim.c](../../../src/net/socket_shim.c) now fills the `localPort` field of `TCPActiveOpen`: the first port is drawn from `TickCount` in the dynamic range (49152 to 65535), then each connection takes the next one. A given port only comes back after 16,384 connections. Nothing changes in libsmb2. A firewall or NAT router that keeps a closed connection for a while would behave like Snow's NAT; the correction applies to it too, although that case has not been tried.

The port choice later moved into [tcp_stream.c](../../../src/net/tcp_stream.c) (`tcp_next_local_port`), which `tcp_connect` uses too: MambaTest's direct connections, among them the one that commands the bench relay, still let MacTCP choose. On the emulated SE/30, the second relay command took port 1121 again, closed 3.3 s earlier; its SYN got no answer and the "network loss: mute" check failed ([SM-11](sm-11-read-throughput.md)).

## Telling the two refusals apart

MacTCP returns `openFailed` both for an unanswered SYN and for a RST from the server ([NT-01](nt-01-mactcp-under-snow.md)): `ECONNREFUSED` remains the right translation on the transport side. It is the refused authentication that becomes recognisable. Before destroying the libsmb2 context after a failure, [smb_session.c](../../../src/extension/smb_volume/smb_session.c) reads its NT status (`smb2_get_nterror`); `Control` 129 then returns `afpUserNotAuth` (-5023), the error of an AppleShare server that refuses the name or the password, instead of `ioErr`. `result` keeps libsmb2's errno.

| Run, Plus, `MAMBA_LOOP=1` | MambaTest line |
| --- | --- |
| Witness Samba, wrong password (temporary account file, deleted after the run) | `connect err=-5023 result=-111 in 689 ticks` |
| Host port 1447, where nothing listens (`MAMBA_NO_SAMBA=1 MAMBA_SMB_PORT=1447`) | `connect err=-36 result=-111 in 35 ticks` |

## Method

MambaTest gains a loop mode: if the "Mamba Loop" file of the System Folder contains a number N, the application connects the resident client, unmounts the volume and waits for the block release, N times, then stops. The network bench sets it through `MAMBA_LOOP`. The DaynaPORT card is captured with `--pcap`:

```bash
MAMBA_LOOP=30 MAMBA_SECONDS=1500 scripts/network-bench.sh --pcap build/snow/loop.pcap
python3 -I scripts/pcap-smb-check.py build/snow/loop.pcap build/samba/test.env
```

[pcap-smb-check.py](../../../scripts/pcap-smb-check.py) lists the TCP opens of the Macintosh and reports a local port taken again after the close of its previous connection. For each NTLMSSP AUTHENTICATE message, it computes the NTLMv2 response again on the host (MS-NLMP 3.3.2) from the server challenge, the blob sent and the password of the account file, and compares it with the Macintosh's. The password and the hashes are not printed.

## Results

| Run | Connections | Failures | Local ports | NTLMv2 responses computed again |
| --- | --- | --- | --- | --- |
| Plus, before the correction | 30 | 4 | 1137 to 2034, 26 distinct; 4 taken again 11 to 33 s after their close | 26 out of 26 identical, all accepted |
| Plus, with the correction | 60 | 0 | 50152 to 50211, 60 distinct | 60 out of 60 identical, all accepted |
| SE/30, with the correction | 20 | 0 | 49726 to 49745, 20 distinct | 20 out of 20 identical, all accepted |

All three runs end with exit code 0. For each failure, the capture shows a repeated SYN without answer from a port already used, then a RST from the Macintosh; no SMB message is exchanged. On the Plus, a successful connection takes 1,550 to 1,671 ticks, a failure about 1,512 ticks; on the SE/30, a connection takes 1,188 to 1,346 ticks.

The NTLMv2 computation on the 68000 is therefore right: MD4, HMAC-MD5, byte order and timestamp (patch 0003) give the same response as the host computation in the 106 captured sessions.

## Regression tests

| Run | Result |
| --- | --- |
| Host tests (allocator, extensions, names, AppleDouble) | pass |
| Network bench, witness Samba, diagnostic, Plus and SE/30 | 111 checks out of 111, exit code 0 |
| Network bench, witness Samba, production, Plus and SE/30 | 58 checks out of 58, exit code 0 |
| Network bench, witness Samba, diagnostic, Plus, after the change to `afpUserNotAuth` | 111 checks out of 111, exit code 0 |

The system matrix (RAM volume) was not run again: the change only touches the TCP open.

## Limits

- Run in emulation only. On a real network, without NAT between the Macintosh and the server, a local port reused after a RST is accepted by the server; the defect would not have shown, and the correction has not been tried there.
- The behaviour of Snow's NAT is observed in its sources and in the captures; it has not been reported to the Snow project.
- A local port already used by another open MacTCP stream would make the open fail; Mamba uses only one SMB connection at a time.
- An unanswered SYN and a RST from the server give the same `openFailed`; only the duration of the failure, or a capture, separates them.

## Revisions

| Date | Revision |
| --- | --- |
| 19 October 2026 | Written. |
| 19 October 2026 | Refused authentication returned as `afpUserNotAuth`, distinct from a refused TCP open. |
| 19 October 2026 | Bench memory corrected: the emulated SE/30 has 8 MB. |
| 20 October 2026 | Local port chosen for MambaTest's direct connections too (`tcp_connect`). |
| 3 November 2026 | Bench paths updated: `scripts/samba.sh`, `scripts/samba/`, `scripts/netatalk/`; the libsmb2 probe is cited through ST-02. |
