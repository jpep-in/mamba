# Finder

[Français](../../fr/how-it-works/finder.md)

The Finder is a Mamba volume's first client. It does more than read files: it requires a Desktop file, places icons, queries the drive's driver and follows a precise sequence to unmount. This page describes what the System 6 Finder expects from an external volume, as observed under emulation, and what Mamba provides.

## Macintosh concepts

**Desktop file.** On a hierarchical volume, the System 6 Finder keeps in an invisible resource file, "Desktop", the list of the volume's applications, their icons and the files' comments (Inside Macintosh IV-243). The rest of the display comes from the File Manager. On a locked volume, the Finder cannot create this file.

**Finder Info.** Each file carries 16 bytes of information for the Finder: type and creator, flags (`fdFlags`), icon position in the window (`fdLocation`) and folder. Each folder carries the equivalent for its window: rectangle (`frRect`), flags (`frFlags`), position and view (`frView`). The `fInited` bit (`$0100`) of the flags indicates that the Finder has already placed the object.

**Enumeration.** The Finder walks a folder by index: it asks for item 1, 2, 3… until the `fnfErr` error, with `GetCatInfo` on a hierarchical volume or `GetFileInfo` on a flat volume.

## What the Finder asks for, as observed

The following behaviours were observed under Snow with the System 6.0.8 Finder, on a Plus ([real Finder](../notes/fn-01-real-finder.md), [tree and names](../notes/fs-05-tree-and-names.md)):

- **Desktop required.** Without a Desktop file on a locked volume, the Finder asks for the disk to be unlocked. With an empty resource file, it considers the volume "in need of repair". It accepts the volume as soon as the Desktop's resource fork contains the `'STR '` 0 resource, "Finder 1.0".
- **Writes attempted.** The Finder tries to enlarge the Desktop (`SetEOF`, `Allocate`) and tolerates the `wPrErr` refusal of a locked volume.
- **Volume signature.** With the HFS signature `$4244` in the VCB, the Finder asks for `GetVolInfo`, enumerates with `GetCatInfo` and sees the folders. With another signature, it treats the volume as flat and shows only the files of the root.
- **Icon positions.** Without the `fInited` bit, the Finder places the icons itself. On a locked volume, it cannot record these positions and recomputes them every time the window opens.
- **Volume icon.** The Finder asks the drive's driver for the icon (`Control` 21 and 22); without a driver, it shows a floppy. That icon exists only in black and white. The System 7 Finder draws the volume's custom icon instead when the root folder carries the `kHasCustomIcon` flag (`frFlags` `$0400`): it reads it from the `ICN#`, `icl8` and `icl4` −16455 resources of the invisible "Icon\r" file at the root (Inside Macintosh: More Macintosh Toolbox, 9-24).
- **Unmounting.** When the volume is dragged to the Trash, the Finder closes the Desktop, calls `Eject`, then `UnmountVol` only if `Eject` succeeded ([unmounting](../notes/fn-02-eject-before-unmountvol.md)).
- **Opening and launching.** The Finder warns that each document of the volume is locked, then launches its application, whether it is on the startup disk or on the volume itself. When it launches an application of the volume, it calls `HSetVol` on that volume; when the application quits, it does not reopen the volume window, whose state it could not save ([FN-04](../notes/fn-04-document-types-and-applications.md)).

## Mamba's design

**Synthesised Desktop.** The SMB volume presents at its root an invisible "Desktop" file, of type `FNDR` and creator `ERIK`, absent from the server. Its 322-byte resource fork, built in [desktop_file.c](../../../src/extension/desktop_file.c), contains the single `'STR '` 0 resource "Finder 1.0", modelled on the first item of a Desktop created by the Finder. No other resource is needed to display the volume.

**Colour icon under System 7.** Under System 7 or later (`SysVersion` ≥ `$0700`), the SMB volume also presents at its root an invisible "Icon\r" file, of type `icon` and creator `MACS`, absent from the server, and its root folder carries `kHasCustomIcon`. The 2,150-byte resource fork, served from memory like the Desktop's, contains the `ICN#`, `icl8` and `icl4` −16455 of the volume icon; [make-icons.py](../../../scripts/make-icons.py) generates it from the same sources as the icon of the "Mamba" file ([custom_icon.h](../../../src/extension/custom_icon.h)). Under System 6, neither the file nor the flag is presented: that `frFlags` bit had another use for the Finder there. The file, the flag and the reading of the icon by the Resource Manager are checked in emulation, and the colour rendering on the emulated LC at 256 colours, not yet on hardware ([FN-07](../notes/fn-07-volume-colour-icon.md)).

**Locked volume.** The SMB volume's VCB carries both the software and the hardware lock bits. The Finder shows a padlock in the window, and TeachText warns that the document cannot be saved.

**Computed positions.** Mamba provides each file with the `fInited` bit and a position computed from its rank in the listing: a grid of 6 columns with a 64-point pitch. Each folder receives a window rectangle and the list view by name (`frView` = `$0200`; `$0100` gives icons, `$0300` the list by date), more readable for a folder of a hundred items. The positions are still provided in case the user switches back to icons through the "View" menu ([FN-05](../notes/fn-05-list-view-by-name.md)). Flags coming from the server are filtered: only invisible, bundle and name locked are kept, since a position computed by another Finder has no meaning here.

**Icon.** The `.Mamba` driver returns an original network disk icon (see [`.Mamba` driver](driver.md)).

**`Eject` and `Offline`.** These two calls succeed with no effect: the volume stays mounted and online until `UnmountVol`.

## Choices

**Positions provided by Mamba.** Opening a folder of 200 files took 80 to 100 emulated seconds without any network traffic; with `fInited` and the grid, it drops to 8 to 15 seconds. The network capture and the measurement with and without positions show that the remaining time was the Finder computing positions ([FN-03](../notes/fn-03-folder-opening-performance.md)). To be reconsidered if the volume becomes writable: the Finder could then record its own positions.

**A minimal Desktop in memory.** Since the volume is locked, the Finder cannot create its Desktop; a synthesised 322-byte file is enough and costs no request to the server.

## Limits

- Tests in the real Finder were run under System 6.0.8 on a Plus and, for opening documents, on an SE/30; the System 7.0.1 Finder has only been seen displaying the RAM volume.
- `HSetVol` is served by neither volume: Mamba answers `paramErr`. Launching an application of the volume succeeds despite this refusal ([FN-04](../notes/fn-04-document-types-and-applications.md)).
- The synthesised Desktop does not contain the `BNDL`, `FREF` and icons of the applications on the share: an application on the SMB volume does not show its own icon there.
- Comments entered in the Finder's information window cannot be saved: they live in the Desktop, here synthesised and locked.


## Notes

- [FN-01 · The volume in the real Finder](../notes/fn-01-real-finder.md)
- [FN-02 · Unmounting from the Finder: `Eject` before `UnmountVol`](../notes/fn-02-eject-before-unmountvol.md)
- [FN-03 · Folder opening performance](../notes/fn-03-folder-opening-performance.md)
- [FN-04 · Document types and an application launched from the share](../notes/fn-04-document-types-and-applications.md)
- [FN-05 · List view by name](../notes/fn-05-list-view-by-name.md)
- [FN-06 · Copies not locked](../notes/fn-06-copies-not-locked.md)
- [FN-07 · Colour icon of the volume under System 7](../notes/fn-07-volume-colour-icon.md)
- [FS-05 · Tree and names](../notes/fs-05-tree-and-names.md)
