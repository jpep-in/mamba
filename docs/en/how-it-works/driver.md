# `.Mamba` driver

[Français](../../fr/how-it-works/driver.md)

The `.Mamba` driver is the extension's command interface. The Finder queries it for the volume's icon; an application uses it to connect a share, read the trace log or uninstall Mamba; the system calls it periodically when a memory release is pending.

## Macintosh concepts

**Device Manager and drivers.** A driver is a code module that the Device Manager calls through five routines: `Open`, `Prime` (read and write), `Control`, `Status` and `Close`. The driver header holds its flags, the offsets of these routines and its name, preceded by a period (Inside Macintosh III-76 to 78).

**DCE and unit table.** Each installed driver is described by a DCE (Device Control Entry), allocated in the system heap. The unit table, pointed to by `UTableBase`, holds a handle to each driver's DCE; a driver's refnum is −(unit number + 1). An application opens a driver by name (`OpenDriver`) and then calls it by its refnum.

**`Control` and `Status`.** These two calls carry a command code, `csCode`, and a parameter area, `csParam`. Their meaning is specific to each driver; a few codes are conventional, such as `ejectCode` (7) or a disk driver's icon codes. Except for an immediate call, the routine ends with `IODone`, through the `JIODone` vector (`$8FC`).

**Volume icon.** The Finder asks the driver of a volume's drive for its icon: `Control` 21 returns the medium's icon and mask, followed by the string shown after "Where:" in the information window; `Control` 22 returns the drive's icon (Inside Macintosh V-470). A drive without a driver is shown as a floppy.

**Periodic time.** A driver whose `dNeedTime` flag is set periodically receives a `Control` with code 65 (`accRun`), sent by `SystemTask`. This call happens in application context, when the current application calls `SystemTask`; it is one of the few moments when resident code can safely call the Memory Manager.

## Mamba's design

The driver is written in [driver.c](../../../src/extension/driver.c). Its code is nonrelocatable, part of the extension's resident code. Installation creates the DCE in the system heap, enters it in the first free entry of the unit table from 12 on, then opens the driver by name. Mamba's drives and VCBs designate this driver.

| Call | Code | Effect |
| --- | --- | --- |
| `Control` | 7 (`ejectCode`) | Accepted with no effect: there is nothing to eject |
| `Control` | 21, 22 | Mamba volume icon ([source](../../../assets/icon/mamba-32.txt)) and the string "Mamba" |
| `Control` | 65 (`accRun`) | Releases the libsmb2 block and the private stack after a disconnection |
| `Control` | 128 | Uninstall (see [Installation](installation.md)) |
| `Control` | 129 | Connection to a share, then mounting of the SMB volume |
| `Control` | 130 | Session on `IPC$` and list of the shares, session kept for the next `Control` 129 ([CH-03](../notes/ch-03-shares-and-discovery.md)) |
| `Control` | 131 | Closing of the session opened by `Control` 130 |
| `Control` | 132 | Search for the SMB servers of the subnet ([CH-04](../notes/ch-04-server-discovery.md)) |
| `Control` | 133 | Reset of the SMB client counters and of the last transfer; peaks, state and configuration kept ([DV-04](../notes/dv-04-session-info-and-last-transfer.md)) |
| `Control` | 134 | Emptying of the trace log ([DV-04](../notes/dv-04-session-info-and-last-transfer.md)) |
| `Status` | 128 | Address of the trace log |
| `Status` | 129 | Address of the SMB client statistics |
| `Status` | 130 | Address of the version (`MambaVersion`), copied at boot from the `'vers'` 1 resource of the Mamba file, the one "Get Info" shows; `statusErr` if the file has none |
| `Status` | 131 | Address of the session (`MambaSession`): state, dialect, server, share, user, opening time, and last file read on the SMB volume (`MambaTransfer`) |
| `Prime` | — | `readErr`: the driver reads no block |

The codes and the structures they exchange are declared in [mamba_api.h](../../../src/extension/mamba_api.h), shared by the extension and MambaTest.

**Connection.** `Control` 129 receives the address of a `MambaConnect` structure: server (IPv4 address and port), share, user and password. The driver reserves the libsmb2 block and the private stack if needed, opens the session on the private stack, wipes the password from the structure at once, then mounts the volume through a `PBMountVol` on its drive, which the hook serves. The structure receives the connection result, the mount result and the total duration. The call returns `noErr`, `afpUserNotAuth` (-5023) when the server refuses the name or the password (`STATUS_LOGON_FAILURE`), as an AppleShare server does, or `ioErr` for any other connection failure ([SM-10](../notes/sm-10-intermittent-connection-refusal.md)).

**Periodic time on demand.** The `dNeedTime` flag is set only when a memory release is pending, after an unmount. The first `accRun` releases the block and the stack, then clears the flag: outside these moments, the driver receives no periodic call.

## Choices

**A driver rather than an application or a trap patch as the interface.** The Device Manager offers a stable entry point, reachable by name from any application, and the Finder already queries it for the volume's icon. The same driver therefore carries the icon, the commands and the periodic time. The connection thus follows the model of AppleShare, whose client is commanded by the Chooser.

**Releasing memory in `accRun`.** Unmounting takes place in the hook, where the Memory Manager is forbidden. The hook empties the node table, ends the session and asks for periodic time; the block and the stack are released later, by `accRun`, in application context ([SM-06](../notes/sm-06-disconnection-and-network-loss.md)).

**`Eject` accepted.** The Finder calls `Eject` before `UnmountVol` when the volume is dragged to the Trash. Answering `paramErr` stopped the unmount; Mamba therefore accepts the call with no effect ([unmounting](../notes/fn-02-eject-before-unmountvol.md)).

## Limits

- The icon is the same for every Mamba volume, and the "Where:" string does not name the server.
- The driver has no user interface: connecting requires an application that fills `MambaConnect`, currently MambaTest.
- The password is not kept: after a connection loss, the user must unmount and connect again.


## Notes

- [DV-01 · Volume icon and information, `.Mamba` driver](../notes/dv-01-volume-icon-and-driver.md)
- [DV-02 · `smb` command in Clarice, version through `Status` 130](../notes/dv-02-smb-command-in-clarice.md)
- [DV-03 · Clarice's `smb` commands against the bench's Samba server](../notes/dv-03-smb-commands-against-samba.md)
- [DV-04 · Session information and last transfer; `sysz` margin](../notes/dv-04-session-info-and-last-transfer.md)
- [FN-02 · Unmounting from the Finder: `Eject` before `UnmountVol`](../notes/fn-02-eject-before-unmountvol.md)
- [SM-06 · Disconnection, release of the libsmb2 block and network loss](../notes/sm-06-disconnection-and-network-loss.md)
