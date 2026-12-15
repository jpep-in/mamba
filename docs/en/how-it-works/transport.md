# Transport

[Français](../../fr/how-it-works/transport.md)

libsmb2 was written for systems that offer POSIX sockets. The classic Macintosh has none: its TCP/IP networking is MacTCP, a driver commanded through the Device Manager. This page describes MacTCP, then the two layers through which Mamba turns it into non-blocking sockets for libsmb2.

## Macintosh concepts

**MacTCP.** MacTCP is Apple's TCP/IP stack for the classic Macintosh. It takes the form of a driver, `.IPP`, opened with `OpenDriver` and commanded with `PBControl`. Each operation is a `csCode`: `TCPCreate`, `TCPActiveOpen`, `TCPSend`, `TCPRcv`, `TCPClose`, `TCPRelease`, `TCPAbort`… Parameters are placed in a parameter block specific to MacTCP, at fixed offsets.

**Streams.** A TCP connection is a stream. `TCPCreate` creates the stream and gives it a receive buffer supplied by the caller, of at least 4 KB; the size of this buffer sets the receive window announced to the server. `TCPRelease` destroys the stream and gives the buffer back.

**Asynchronous calls.** Each command can be started asynchronously. At its end, MacTCP calls the routine designated in the parameter block. Unlike the Device Manager, which passes the parameter block in A0, MacTCP calls this routine as a C function, the parameter block being passed on the stack. The routine runs at interrupt level: it must call neither the Memory Manager nor the File Manager.

**Send semantics.** MacTCP sends from the caller's buffer, without copying it, and completes `TCPSend` only when the recipient acknowledges the data. A caller with a single buffer can therefore send only one request per network round trip.

**Interfaces.** The Retro68 toolchain does not provide `MacTCP.h`, and Apple's headers are not redistributable.

## Mamba's design

```mermaid
flowchart LR
    Lib["libsmb2<br/>socket, connect, readv, writev, poll"] --> Shim["socket_shim.c<br/>non-blocking sockets"]
    Shim --> Stream["tcp_stream.c<br/>bounded asynchronous calls"]
    Stream --> IPP["MacTCP<br/>.IPP driver"]
```

**Declarations of its own.** [mactcp_defs.h](../../../src/net/mactcp_defs.h) declares the `csCode`s, offsets and error codes used. The parameter block is a byte array, read and written field by field. These values were validated by real exchanges, then cross-checked against Apple's headers, which were not copied ([MacTCP under Snow](../notes/nt-01-mactcp-under-snow.md)).

**Bounded calls.** [tcp_stream.c](../../../src/net/tcp_stream.c) starts every command with `PBControlAsync`. A `TcpCall` structure carries the parameter block as its first field and a completion flag, which the completion routine sets without touching anything else. Every wait is bounded by `TickCount`; past the delay, `TCPAbort` ends the connection and the call in progress, whose completion is awaited before the buffer is given back.

**Sockets for libsmb2.** [socket_shim.c](../../../src/net/socket_shim.c) implements the socket functions libsmb2 calls; the header [socket_shim.h](../../../src/smb2port/socket_shim.h), force-included when libsmb2 is compiled, renames them to these versions without modifying the library's sources. Each socket corresponds to a MacTCP stream:

| Function | Behaviour |
| --- | --- |
| `connect` | Starts `TCPActiveOpen` from a local port chosen by Mamba and returns `EINPROGRESS`; the result is observed by `poll`, then read with `getsockopt(SO_ERROR)` |
| `readv` | Draws from a 4 KB buffer into which a `TCPRcv` is always pending; `EAGAIN` if it is empty |
| `writev` | Copies the data and starts a `TCPSend`; during the send, a second 8 KB buffer accumulates the following writes; `EAGAIN` only when it is full |
| `poll` | Observes the state of the calls, never waits |
| `close` | Aborts the stream if calls are in progress, waits for them to end, then releases it |
| `getaddrinfo` | Reads a numeric IPv4 address; no DNS resolution |

Each socket's stream buffer is 32 KB. The loop that drives libsmb2 belongs to the caller: in the extension, the SMB volume's bounded loop (see [SMB volume](smb-volume.md)).

**Byte order.** The 68000 is big-endian. With no recognised platform, libsmb2's `portable-endian.h` header assumed a little-endian processor: every SMB field went out reversed. A patch, applied to a copy of the header in the build directory, adds the big-endian branch.

## Choices

**Adapting libsmb2 below the socket interface.** Its transport functions come down to about ten calls; replacing them leaves the protocol intact and the upstream sources unchanged. Replacing `poll` alone would not have been enough: libsmb2 also uses non-blocking connects, vectored I/O and address resolution ([initial study](../notes/st-01-initial-study.md), [libsmb2 on MacTCP](../notes/nt-02-libsmb2-on-mactcp.md)).

**A 32 KB stream buffer.** Under Snow, 64 KB of raw data take 1,032 ticks with an 8 KB buffer, 369 ticks with 32 KB and 306 with 64 KB, on the Plus. 32 KB gives most of the gain for half the memory ([libsmb2 on MacTCP](../notes/nt-02-libsmb2-on-mactcp.md#durations-what-snow-distorts)).

**A second send buffer.** Since MacTCP completes a send only on acknowledgement, a single buffer limited the adapter to one request per round trip. The second buffer lets a batch of metadata requests go out in a single burst of about 5 KB ([MF-01](../notes/mf-01-subfolders-and-metadata.md)).

**Local port chosen by Mamba.** Left to MacTCP, the local port of a connection was taken between 1024 and 2047 and sometimes came back less than a minute after the previous connection. Snow's NAT then ignores the SYN, and 4 connections out of 30 failed on the Plus. Mamba takes its ports in the dynamic range (49152 to 65535), one more for each connection; a device that keeps a closed connection for a while therefore does not mistake it for the next one ([SM-10](../notes/sm-10-intermittent-connection-refusal.md)).

**Declarations written for Mamba.** Apple's Universal Interfaces are not redistributable; declarations of Mamba's own, limited to what it uses and checked by testing, avoid any non-free dependency.

## Limits

- Durations measured under Snow say nothing about the hardware: the emulator's NAT delays each acknowledgement by about 200 ms.
- No name resolution: the server is designated by its IPv4 address.
- `EGetInfo` on the Ethernet driver returns a zero address under Snow, unexplained so far.
- The transport has only been tried on the emulated DaynaPORT card; MacIP over LocalTalk has not.
- Under System 7.5.3, Mamba goes through Open Transport's MacTCP compatibility, tried in emulation on the SE/30. It reports a refused connection with a different code from MacTCP, and a stream with an 8 KB buffer stops receiving there; Mamba's 32 KB are not affected ([NT-03](../notes/nt-03-system-7-network.md)).
- Under System 6, MacTCP only finds the Ethernet card through EtherTalk Phase 2 and AppleTalk 58: the card's driver alone is not enough, observed in emulation ([NT-04](../notes/nt-04-mactcp-ethernet-on-system-6.md)).
- Network Software Installer 1.4.5's AppleTalk 58.1.4 and EtherTalk Phase 2 2.5.6 are newer than those of System 7.0 to 7.5; AppleTalk is older from 7.5.3 on, observed in the files ([NT-05](../notes/nt-05-network-component-versions.md)).
- Under 7.0.1, Mamba works with the System's AppleTalk as with those of both Network Software Installers. These installers update AppleTalk by changing the System's `ROv#` lists with their own code: Mamba's installer therefore leaves AppleTalk to them, observed in emulation ([NT-06](../notes/nt-06-installing-the-network-stack.md)).
- A fresh System 6.0.8 only has the ROM's Phase 1 AppleTalk. EtherTalk Phase 2 needs the LAP Manager, which came with AppleTalk 53, and Apple declares AppleTalk 56 and 57 compatible with System 6.0.5; under System 6, only AppleTalk 58 was tried, observed in the sources ([NT-07](../notes/nt-07-appletalk-and-mactcp-versions.md)).
- The DaynaPORT SCSI/Link driver 1.2.5f1, installed by DaynaPORT Installer 7.7.2, causes an address error at startup on a 68000 when EtherTalk is selected; the 1.2.2f0 that Mamba ships does not have this defect. Mamba's installer leaves an already installed 1.2.5f1 in place, observed in the files ([NT-08](../notes/nt-08-daynaport-driver-versions.md)).


## Notes

- [NT-01 · MacTCP under Snow: DaynaPORT, configuration and first exchanges](../notes/nt-01-mactcp-under-snow.md)
- [NT-02 · libsmb2 on MacTCP: first SMB session](../notes/nt-02-libsmb2-on-mactcp.md)
- [NT-03 · Network under System 7.0.1 and 7.5.3 on the SE/30](../notes/nt-03-system-7-network.md)
- [NT-04 · What MacTCP needs for Ethernet under System 6](../notes/nt-04-mactcp-ethernet-on-system-6.md)
- [NT-05 · AppleTalk, EtherTalk Phase 2 and Network versions shipped with System 7](../notes/nt-05-network-component-versions.md)
- [NT-06 · Installing the network stack: Network Software Installer and Mamba's installer](../notes/nt-06-installing-the-network-stack.md)
- [NT-07 · Version history of AppleTalk and MacTCP](../notes/nt-07-appletalk-and-mactcp-versions.md)
- [NT-08 · DaynaPORT SCSI/Link drivers 1.2.2f0 and 1.2.5f1](../notes/nt-08-daynaport-driver-versions.md)
- [MF-01 · Subfolders and Macintosh metadata](../notes/mf-01-subfolders-and-metadata.md)
