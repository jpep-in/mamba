# SM-07 · Server discovery through NBNS

[Français](../../fr/notes/sm-07-nbns-discovery-proposal.md)

Preparatory study for milestone M7. Status: proposed, not tried.

Sweep of the subnet without multicast, in the manner of `nbtscan`: one *node status* request in unicast UDP 137 to each address, i.e. 254 packets at most, with bounded delays and possible cancellation. Keep the machines that announce the `<20>` suffix (file sharing service), then list their shares through `srvsvc`. NBNS does not depend on SMB1, unlike the NetBIOS browser abandoned with it; WS-Discovery and SSDP/UPnP require multicast and XML and do not announce SMB directly. To check: the default NBNS answer of Windows, of macOS (`netbiosd`) and of the witness Samba; the reach is limited to the subnet, nothing beyond a MacIP gateway.

## Revisions

| Date | Revision |
| --- | --- |
| 17 October 2026 | Written. |
| 18 October 2026 | Filed by topic as SM-07; links and file names updated. |
| 19 October 2026 | Bench: NBNS answers in unicast with Samba and `nmbd`; the Mac answers unicast mDNS, not NBNS: see [CH-03](ch-03-shares-and-discovery.md). |
