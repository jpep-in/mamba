# Overview

[Français](../../fr/how-it-works/overview.md)

Mamba is a System 6 extension that adds an external file system to the File Manager. It makes an SMB share available as an ordinary volume: the Finder shows it on the desktop, and applications open its documents through the usual File Manager calls. This page places Mamba within the system and presents its components; the following pages describe them one by one.

## Macintosh concepts

**Extension.** Under System 6, an extension is a file of type `INIT` placed in the System Folder. At startup, the system loads and runs the code resource of each extension before launching the Finder. An extension that must stay active after it has run leaves code and data in memory, and installs entry points that the system will call later: a trap patch, a VBL task, a driver or a hook.

**No background task.** Without MultiFinder, a single application runs at a time. Nothing runs "beside" it except code called by the system: interrupt routines, VBL tasks, drivers that receive time through `SystemTask`, and the File Manager when an application calls it. A network file system must therefore make its exchanges progress from these entry points alone.

**External file system.** The File Manager itself serves HFS and MFS volumes. For any other volume, it calls the routine whose address is in the system global `ToExtFS` (Inside Macintosh II-128, IV-182). AppleShare, Apple's AFP client, is an external file system of this kind; Mamba follows its model.

## Mamba's design

Mamba consists of distinct layers, each in its own folder of `src/`:

```mermaid
flowchart TB
    App["Application or Finder"] --> FM["File Manager"]
    FM -->|"ToExtFS"| Hook["Mamba's hook<br/>src/extension/hook.c"]
    Hook --> Vol["SMB volume<br/>src/extension/smb_volume/"]
    Hook --> Ram["RAM volume (diagnostic)<br/>src/extension/ram_volume/"]
    Vol --> Lib["libsmb2<br/>external/libsmb2"]
    Lib --> Shim["Sockets for libsmb2<br/>src/net/socket_shim.c"]
    Shim --> Tcp["Asynchronous TCP streams<br/>src/net/tcp_stream.c"]
    Tcp --> MacTCP["MacTCP, .IPP driver"]
    Lib -.-> Block["libsmb2 block<br/>src/memory/"]
    Drv[".Mamba driver<br/>src/extension/driver.c"] --> Vol
```

| Component | Role | Page |
| --- | --- | --- |
| Installation | Reserves memory at startup, installs the driver, the drives and the hook | [Installation](installation.md) |
| Hook and volumes | Receives the File Manager requests for Mamba's volumes, passes the others on | [Volume and File Manager](file-manager.md) |
| Deferred CmdDone | Completes an asynchronous call later, without blocking the File Manager | [Asynchronous calls](asynchronous-calls.md) |
| `.Mamba` driver | Connection to the share, volume icon, statistics, memory release | [`.Mamba` driver](driver.md) |
| SMB volume | Catalog, identifiers, listing, reading, connection loss | [SMB volume](smb-volume.md) |
| Metadata | Finder Info, type, creator and resource fork read from the server | [Macintosh files](macintosh-files.md) |
| Transport | Non-blocking sockets over MacTCP for libsmb2 | [Transport](transport.md) |
| Memory | libsmb2 block, private stack, profiles | [Memory](memory.md) |

The Finder's behaviour towards an external volume has its own page: [Finder](finder.md).

### Path of a request

The following example follows a `PBReadSync` issued by an application on a file of the SMB volume.

```mermaid
sequenceDiagram
    participant App as Application
    participant FM as File Manager
    participant Hook as Mamba's hook
    participant Smb as SMB volume
    participant Net as libsmb2 and MacTCP
    App->>FM: PBReadSync (refnum)
    FM->>FM: valid refnum, VCB in ReqstVol, non-zero vcbFSID
    FM->>Hook: CmdDone calls ToExtFS, D0 = extFSErr
    Hook->>Smb: ReqstVol designates the SMB VCB
    Smb->>Net: READ request, on the private stack
    Net-->>Smb: reply (bounded wait)
    Smb-->>Hook: result
    Hook-->>FM: D0 = noErr
    FM-->>App: ioResult = noErr, data copied
```

### Build profiles

The same sources produce two extensions:

| Profile | File | Content |
| --- | --- | --- |
| Diagnostic | `MambaTrace.bin` | SMB volume, RAM volume, extended trace log, large private stack and libsmb2 block |
| Production | `Mamba.bin` | SMB volume, reduced trace log, private stack and libsmb2 block sized from measurements |

The sizes of each profile are given in the [Memory](memory.md) page.

The diagnostic profile's RAM volume serves as a test bench for the File Manager contract, independently of the network. The MambaTest application (`src/test_app/`) exercises both profiles under emulation.

## Choices

**A native external file system rather than a gateway.** The Macintosh talks to the SMB server itself. An AFP ↔ SMB gateway would have moved the work to a third machine and changed the nature of the project. Reasons and options set aside: [initial study](../notes/st-01-initial-study.md). To be reconsidered if the File Manager's external interface proved unusable on hardware.

**libsmb2 adapted rather than rewritten.** Its encoders, NTLMSSP, signing and compound requests are tested against real servers; its linked size is compatible with a 4 MB Plus. Measurements: [libsmb2 probe](../notes/st-02-libsmb2-probe.md). To be reconsidered if resident memory exceeded the budget on hardware.

**A resident client, served in the hook.** With no background task, libsmb2 lives in the extension and progresses during the File Manager call. Decision and options: [where to run the SMB client](../notes/sm-01-smb-client-placement.md).

**Two profiles.** The RAM volume and a large trace log cost applications a notable share of their memory; they stay out of the production profile. Measurement: [Memory](memory.md) page and [production profile](../notes/mm-03-production-profile.md) note.

## Limits

- All results were obtained in emulation (Snow, Plus and SE/30); no test has yet been run on hardware.
- The SMB volume is read-only.
- There is no Chooser module: the connection goes through the test application.


## Notes

- [ST-01 · Initial study of the options](../notes/st-01-initial-study.md)
- [ST-02 · Libsmb2 compilation probe](../notes/st-02-libsmb2-probe.md)
- [ST-03 · SMB gateway through vendor-specific SCSI commands](../notes/st-03-scsi-smb-gateway.md)
- [SM-01 · Where and when to run the SMB client](../notes/sm-01-smb-client-placement.md)
- [MM-03 · Production profile](../notes/mm-03-production-profile.md)
