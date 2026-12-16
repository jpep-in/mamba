# MM-04 · libsmb2 without the text of its error messages

[Français](../../fr/notes/mm-04-libsmb2-error-strings.md)

Bench: Snow 85608d8 (snow-runner), Macintosh Plus, 4 MB, System 6.0.8 on the bench's network image (MacTCP, `--ethernet 3`); Clarice 0.9.1 and the `smb` command; Mamba in the production profile, `0.7.1d16 (2f2c1cf-dirty)`; the témoin Samba server through `scripts/tcp-relay.py` (port 1446). Revision `2f2c1cf` plus the working tree. Status: sizes measured on the binaries; behaviour run in emulation.

## Purpose

The production profile's `sysz` resource had to go from 384 to 392 KB, the margin having fallen under 2 KB ([DV-04](dv-04-session-info-and-last-transfer.md)). The note breaks the resident code down by component, removes what is not used, then measures the margin left.

## Breakdown method

Each symbol of the linked binary (`MambaInit.flt.gdb`, `m68k-apple-macos-nm -S`) is attached to the object file that defines it: files of the extension, `libsmb2mac.a`, libc, libgcc, Retro68's runtime. String literals have no symbol; they are found in `.data` as the largest ranges without a symbol (`objcopy -O binary -j .data`). The breakdown is right to within 1 KB.

## Breakdown before the change

Production profile, 201.2 KB of code and data and 56.6 KB of BSS:

| Component | Size |
| --- | ---: |
| libsmb2, code | 88 KB |
| libsmb2, NT status names (`STATUS_NO_SUCH_FILE`…) | 16 KB |
| libsmb2, other error messages | 13 KB |
| Node table (BSS, 512 nodes of 94 bytes) | 47 KB |
| libc: `printf` 3.9 KB, stdio 5.7 KB, `strerror` 2.7 KB, others | 14 KB |
| Rest of the SMB volume: session, files, listing, volume | 17 KB |
| Network: socket layer, TCP, server discovery | 14.5 KB |
| Metadata, including a 4.8 KB buffer | 8 KB |
| Icons, file types, names | 6 KB |
| Driver, trace log, hook, installation | 3.5 KB |

Two parts are of no use to the extension:
- **The text of the messages.** libsmb2 writes a message for every error (`smb2_set_error`, `smb2_set_nterror`), with `vsnprintf` and, for server errors, `nterror_to_str`. The extension never reads that text (`smb2_get_error`); it uses only the NT status and the code returned to its callbacks.
- **Reading `NTLM_USER_FILE`.** `smb2_set_password_from_file` reads a password from the file this environment variable names. It links `fopen`, `fgets` and the rest of stdio, and has no meaning on a Macintosh.

libgcc's 64-bit division (2.7 KB) serves the SMB date conversions; the node table is a design choice, with almost no padding.

## Change

- libsmb2 patch 0007 (`lib/init.c`): two build options. `SMB2_NO_ERROR_STRINGS` copies the message without formatting it. `SMB2_NO_PASSWORD_FILE` empties `smb2_set_password_from_file`. The definitions of `smb2_set_error` and `smb2_set_nterror` write the name in parentheses, so that a macro of the same name does not expand them.
- [no_error_strings.h](../../../src/smb2port/no_error_strings.h), included first in every libsmb2 file of a second build (`smb2mac_quiet`): at every call, the text and its arguments are replaced by an empty string, or by a single space when the message was not empty, since `smb2_set_error` clears the NT status only for an empty message. The 773 calls were checked automatically: no argument has a side effect.
- [CMakeLists.txt](../../../CMakeLists.txt): the production profile is linked to `smb2mac_quiet`. The diagnostic profile and MambaTest, which prints the messages, keep `smb2mac`. `SMB2_NO_PASSWORD_FILE` applies to both builds.

## Sizes

| Binary | Code and data before | After | BSS |
| --- | ---: | ---: | ---: |
| `MambaInit.flt`, production | 201.2 KB | 150.9 KB | 56.6 KB |
| `MambaTrace.flt`, diagnostic | — | 207.7 KB | 76.9 KB |

In production, code loses 18.7 KB and data 31.6 KB, 50.3 KB in all. `nterror_to_str`, `vsnprintf`, `strerror` and stdio are no longer linked. `_svfiprintf_r` remains, for the `snprintf` calls of the extension and of libsmb2. In diagnostic, only the reading of `NTLM_USER_FILE` goes: the `MambaTrace.flt` file loses 6.7 KB.

## Test

Network image with the new Mamba (one saved server) and `smb.clx`, commands typed through `--keys`, outputs read back with `hcopy -t` (run `q1`):

| Command | Observed output | Status |
| --- | --- | --- |
| `smb stats` at startup | `libsmb2 block 0 in use, 0 at peak, 114684 bytes`, `memory reserved 126976 bytes` | 0 |
| `smb mount`, wrong password | `the server refused the user name or the password (-5023)` | 1 |
| `smb mount` on port 1447, closed | `the server could not be reached (error -128, MacTCP -23005)` | 1 |
| `smb mount` of a missing share | `the server could not be reached (error -2, MacTCP -23012)` | 1 |
| `smb mount` of the `temoin` share | `mounted: /mnt/temoin` | 0 |
| `ls -l`, `cat temoin-64k.txt`, `cp 'TeachText 1.2'` | full listing, 65,536 bytes read, 19,052-byte resource fork copied | 0 |
| `cat /mnt/temoin/absent.txt` | `No such file or directory` | 1 |
| `smb shares`, then `smb mount -s 1` and `smb umount` | three shares, mount and unmount | 0 |

The refused password is still recognised: it rests on the NT status, which is kept. The missing share shown as an unreachable server, and the `connections lost` counter raised to 1 by the timeout on the closed port, do not depend on the text of the messages. They predate this change.

## Margin of the `sysz` resource

60-second startups with a copy of the Mamba file in which only the `sysz` value changes, `memory reserved` read with `smb stats`:

| `sysz` | Block and stack reserved at startup |
| ---: | --- |
| 312 KB | no |
| 320 KB | no |
| 328 KB | no |
| 336 KB | yes |

The value kept, 344 KB ([mamba_init.r](../../../src/extension/mamba_init.r)), therefore leaves between 8 and 16 KB of margin, against under 2 KB before. It is 48 KB below the previous 392 KB.

## Limits

- The cost for applications, measured by the Finder's free memory in [CH-02](ch-02-chooser-connection.md), has not been measured again.
- Mounting was tried only with 344 KB; at 336 KB, only the reservation at startup was.
- Not tried: SE/30, System 7, hardware.
- The diagnostic profile's `sysz` resource, 536 KB, was not reviewed.

## Revisions

| Date | Revision |
| --- | --- |
| 16 December 2026 | Written. |
