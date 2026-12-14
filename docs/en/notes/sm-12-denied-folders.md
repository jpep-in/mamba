# SM-12 · Folders refused by the server

[Français](../../fr/notes/sm-12-denied-folders.md)

Bench: real SE/30 under French System 6.0.7, macOS file sharing; Snow v1.5.0, Plus with 4 MB and SE/30 with 8 MB, System 6.0.8, real Finder, witness Samba 4.19. Base revision `554c122` plus this change. Status: defect observed on hardware; fix run in emulation, not yet on hardware.

## Purpose

On the "Mac Classic" share of the user's Mac, most folders opened empty from the SE/30. This note establishes the cause, on the server side, and describes how Mamba now reports a folder the server refuses to list.

## Observation

| Folder of the share | Unix rights | From the SE/30 |
| --- | --- | --- |
| `LOGS`, `src`, `Dossier vide` | `755` | contents shown |
| `Applications`, `Jeux`, `Systèmes`, `macpack`… | `700`, owned by the Mac's user | empty window |

The shared folder carries an ACL entry for the `mamba` account ("list, search, readattr, readextattr, readsecurity"), without inheritance. The account therefore sees the subfolders' names, but macOS refuses to open them: the folder's CREATE gets `STATUS_ACCESS_DENIED`. The same goes for files in `600`, which the account cannot read.

## Mamba's defect

The failed listing was not reported: the folder's valence was 0, and the Finder showed an empty window. A trace of the Plus's Finder, under Snow, shows how it opens a folder:

| Call | Reply before | Reply after |
| --- | --- | --- |
| `GetCatInfo` with index -1 (the folder, by its dirID) | `noErr`, valence 0 | `afpAccessDenied` (-5000) |
| `GetCatInfo` with index 1 (first item) | -5000, taken by the Finder as the end of the list | not asked |

With -5000 on the folder itself, the Finder shows "The folder/disk "Prive" couldn't be opened (access privileges error).", as for an AppleShare volume. Two other replies were tried with no visible effect: the `ioACUser` byte of `GetCatInfo`, and a reply to `GetVolParms` announcing access control; the Finder did not ask for `GetVolParms` and ignored `ioACUser`. They were not kept.

## Implementation

- [smb_listing.c](../../../src/extension/smb_volume/smb_listing.c): a refused CREATE (`STATUS_ACCESS_DENIED`, `EACCES` or `EPERM`) returns `afpAccessDenied`.
- [smb_volume.c](../../../src/extension/smb_volume/smb_volume.c): `GetCatInfo` with index 0 or negative on such a folder returns -5000; so do the enumeration of its contents and `GetFileInfo`.
- [smb_catalog.c](../../../src/extension/smb_volume/smb_catalog.c): a path that crosses such a folder returns -5000.
- The folder stays in its parent's list, which does not list it.

The witness Samba now contains a `Prive` folder, in `700` and owned by root, which the test account cannot list ([Containerfile](../../../scripts/samba/Containerfile)).

## Tests

```bash
MAMBA_MACHINE=SE30 scripts/network-bench.sh
```

```bash
MAMBA_FINDER=1 MAMBA_SECONDS=170 scripts/network-bench.sh --double-click 472,52,26000 --double-click 112,105,32000 --double-click 472,170,75000 --double-click 80,216,110000 --screenshot-at 150000
```

| Test | Plus | SE/30 |
| --- | --- | --- |
| MambaTest: `Prive` and `Prive:Secret.txt` return -5000 | observed | observed |
| Network bench, diagnostic | 127 checks out of 127 | 127 checks out of 127 |
| Network bench, production | 70 checks out of 70 | 70 checks out of 70 |
| Real Finder: double-click on `Prive`, access alert | observed | not tried |

## Denied files

Under System 7.6, on hardware, the Finder's copy of some files of the same share fails with the alert "You do not have enough access privileges" (reported by the user, 11 November 2026). The alert text is the Finder's: Mamba only returns the code `afpAccessDenied` (-5000) when opening the file, which the server refused with `STATUS_ACCESS_DENIED` ([smb_files.c](../../../src/extension/smb_volume/smb_files.c)). The same copy succeeded under System 7.5.3, in emulation, on a readable file of the witness Samba.

Unix permissions at the root of the shared folder, on 11 November 2026:

| Permissions | Items | Readable by the sharing account |
| --- | --- | --- |
| `-rw-r--r--` | 76 files | yes |
| `-rw-------` | 37 files | no |
| `-rwx------` | 2 files | no |
| `drwx------` | 13 folders | no |

All belong to the Mac's user. The closed files are old ones, downloaded or copied at various dates; files added recently are `644`, downloaded or not. The user's file creation mask is `022`. What closed the older files is not established; the preserved dates and metadata do not lead back to the copy, decompression or download that did it.

## Server side

For the account to open the whole macOS share, it must be given read access to the enclosed items: in the macOS Finder, "Get Info" on the shared folder, add the account as read only, then, in the action menu, "Apply to enclosed items". On the command line, an inherited ACL entry has the same effect without changing the Unix permissions or the owner; the user applied it to the share on 11 November 2026:

```bash
chmod -R +a "ACCOUNT allow list,search,read,readattr,readextattr,readsecurity,file_inherit,directory_inherit" "SHARED_FOLDER"
```

`ACCOUNT` is the sharing account, `SHARED_FOLDER` the path of the shared folder. After it, 967 of the 968 items carry the entry; the last one is a symbolic link. Mounted from the host by `mount_smbfs` with that account, the share lets previously refused files, `600` and `700`, be read, and `700` folders be listed. The copy from the Macintosh has not been redone.

## Limits

- The fix has not been tried on hardware.
- The copy of a refused file has only been observed under System 7.6; opening and copying it under System 6 have not.
- The origin of the share's `600` and `700` permissions is not established.
- A refused folder is asked of the server again at each call that designates it.

## Revisions

| Date | Revision |
| --- | --- |
| 20 October 2026 | Written. |
| 21 October 2026 | System of the real SE/30 corrected: French System 6.0.7, not 6.0.8. |
| 3 November 2026 | Bench paths updated: `scripts/samba.sh`, `scripts/samba/`, `scripts/netatalk/`; the libsmb2 probe is cited through ST-02. |
| 3 November 2026 | Machine, account and Internet router names anonymised. |
| 11 November 2026 | Denied files: copy under System 7.6, survey of the share's permissions; inherited ACL applied and checked over SMB from the host. |
