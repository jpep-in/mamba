# Installation

[Français](../../fr/how-it-works/installation.md)

This page describes what the Mamba extension does when the Macintosh starts up, where it keeps its code and data, and how it uninstalls.

## Macintosh concepts

**Loading extensions.** At startup, after the system has loaded, the Macintosh scans the System Folder and runs every file of type `INIT`. For each one, it loads the code resource into the system heap, calls it, then releases it, unless the extension has detached it from its file with `DetachResource`. An extension that wants to stay resident must therefore detach its resource and keep it locked.

**System heap.** The system heap is the system's heap zone, at the bottom of memory. It holds the system's structures, drivers, desk accessories and the resident code of extensions. Under System 6, its size is set at startup and it never shrinks afterwards; on a 4 MB Plus, it has only about 16 KB free once the system has loaded ([finding](../notes/bn-01-snow-bench-and-diagnostic.md)).

**`sysz` resource.** An extension can ask for the system heap to be enlarged before it runs. It carries a `sysz` resource with ID 0, holding a long integer: the free space to guarantee. The extension loader has honoured this resource since January 1987 (`Boot3.a` of the SuperMario ROM sources). The space granted is taken from the applications' memory.

**Reservation at the top of memory.** Another method lowers `BufPtr` to reserve an area above the applications' memory. AppleShare does this: on the bench, `BufPtr` goes from `$3FA700` to `$3F7E82` and AppleShare's code resides there ([observation](../notes/fs-01-toextfs-observation.md)).

## Mamba's design

The extension's entry point is `_start`, in [installation.c](../../../src/extension/installation.c). It performs the following steps, in this order:

1. **Relocation.** The code resource produced by Retro68 is relocated in place (`RETRO68_RELOCATE`); its global variables are then addressed absolutely, without depending on an application's A5 register.
2. **BSS check.** If the BSS could not be allocated, Retro68 places it at address 0. The extension detects this and gives up installing rather than overwrite low memory.
3. **Residence.** The `INIT` 128 resource is detached from its file: it stays in memory after running.
4. **SMB client memory.** The libsmb2 block and the private stack are reserved in the system heap (see [Memory](memory.md)).
5. **Driver.** The `.Mamba` driver is entered in the unit table and opened (see [`.Mamba` driver](driver.md)).
6. **Drives.** One drive per volume is added to the drive queue, with `dQFSID` = `'MM'` and the `.Mamba` driver as its reference.
7. **Hook.** The previous address in `ToExtFS` is kept, then replaced by that of Mamba's hook (see [Volume and File Manager](file-manager.md)).
8. **RAM volume** (diagnostic profile only): it is mounted at once, so that the Finder finds it in the VCB queue.

The SMB volume is not mounted at startup: MacTCP is not necessarily ready, and connecting requires an account. The connection is requested later by an application, through a `Control` call to the driver.

The `sysz` resource of [mamba_init.r](../../../src/extension/mamba_init.r) covers the code, data, BSS and reservations; its value for each profile and its breakdown are given in the [Memory](memory.md) page.

### Uninstall

Uninstalling is requested through `Control` 128 of the driver. It is refused with `fBsyErr` while a Mamba volume is mounted or an asynchronous call is pending. Otherwise the drives are removed from the drive queue and the hook becomes transparent: it passes every request on without serving it. Afterwards, the driver refuses connecting and listing shares (`Control` 129 and 130) with `nsDrvErr`: without a drive, no volume could be mounted, and the session opened would stay without a volume to close it ([DV-03](../notes/dv-03-smb-commands-against-samba.md)).

A hook knows only its predecessor; no system mechanism removes a hook from the middle of the chain. Mamba therefore gives the old value back to `ToExtFS` only if `ToExtFS` still designates it. If another hook has chained itself above, Mamba stays in the chain, transparent. In both cases, the code and the driver stay resident, since other parts of the system may still refer to them ([tests](../notes/fs-07-uninstall-and-appleshare.md)).

## Choices

**`sysz` rather than a reservation at the top of memory.** The `sysz` resource is the mechanism documented by the extension loader and requires no manipulation of `BufPtr`. It places the libsmb2 block in the system heap, where it can be given back after a disconnection. Its cost for applications is measured in the [Memory](memory.md) page ([MM-03](../notes/mm-03-production-profile.md)). To be reconsidered if fragmentation of the system heap prevented reserving the block again after a disconnection.

**Reservation outside the hook.** The hook must never call the Memory Manager: an application may pass a dereferenced handle to the File Manager as a buffer, which a memory move would invalidate. The libsmb2 block and the private stack are therefore reserved at startup, then again at each connection, always in application context. The space they free after a disconnection remains available in the system heap for the next connection ([MM-02](../notes/mm-02-memory-on-4mb-plus.md)).

**BSS check.** Without a `sysz` resource, allocating the BSS once failed: Retro68 placed it at address 0, the globals overwrote low memory and the Macintosh stopped ([icon and driver](../notes/dv-01-volume-icon-and-driver.md)). The extension now checks the address of its BSS before writing anything.

## Limits

- Uninstalling lasts for the session: the file stays in the System Folder and the extension loads again at the next startup. No hot reinstallation is planned.
- The memory taken by the `sysz` resource is never given back to applications: under System 6, the system heap does not shrink.
- No key yet disables Mamba at startup.
