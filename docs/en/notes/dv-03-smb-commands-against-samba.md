# DV-03 · Clarice's `smb` commands against the bench's Samba server

[Français](../../fr/notes/dv-03-smb-commands-against-samba.md)

Bench: Snow 85608d8 (snow-runner), Macintosh Plus, 4 MB, System 6.0.8 on the bench's network image (`system608-reseau.hda`, MacTCP, `--ethernet 3`); Clarice 0.9.1 (build 2026112112); Mamba in the production profile (`Mamba.bin`, `'vers'` `0.7.1d14 (73c1977-dirty)`); the bench's Samba témoin server, share `temoin`, reached through `scripts/tcp-relay.py` on port 1446 and `scripts/udp-relay.py` on port 1137. Revision `033b39d` plus the `src/clarice/smb_*.c` files of the working tree. Status: run in emulation.

## Purpose

Check that the commands of the [`smb` command for Clarice](../how-it-works/clarice.md) page reach the `.Mamba` driver, mount and unmount an SMB share, and return the right exit statuses. [DV-02](dv-02-smb-command-in-clarice.md) covered only `smb` and `smb status`, without a network.

## Method

The module, 20,896 bytes in its last version, imports `strcmp`, `OPENDRIVER`, `memset`, `strlen`, `cli_write`, `vsnprintf`, `memcpy`, `cli_read`, `strtol`, `malloc`, `free`, `atoi`, `snprintf`, `strncpy`, `strchr`, `strcpy`, `strrchr`, `cli_isatty` and `strncmp`, all exported by the Core of Clarice 0.9.1. It is copied with the Clarice installer and `Mamba.bin` onto a copy of the network image, then Clarice is installed from the Finder. The password of the bench account is copied into a `pw` file on the image, never typed: the command reads it through `cat /mnt/Sys*/pw | smb … --password-stdin`. The account name is passed as an argument from `build/samba/test.env` and is not reproduced here.

Each command is typed through `--keys`, with its standard output, standard error and status redirected to a file in Clarice's home folder. `exit` quits Clarice, which flushes the volume; the files are read back with `hcopy -t`. Form of the command, with `S` the host address followed by `:1446`:

```sh
snow-runner --rom MacPlus-v3.ROM --hdd 0=net2.img --work-dir n8 --pram pram.bin \
  --ethernet 3 --datetime "2026-12-16 12:00:00" --seconds 400 --cycles 3600000000 \
  --double-click 472,52,30000 --double-click 300,105,37000 \
  --keys "80000,cat /mnt/Sys*/pw | smb mount S temoin -u USER --password-stdin > m1.txt 2>&1; echo \$? >> m1.txt{return}" \
  … --keys "270000,exit{return}"
```

Three runs: `n4` (first commands), `n6` (mounting, refusal of a second mount), `n8` (unmounting, guest, share choice, uninstalling).

## Results

| Command | Observed output | Status |
| --- | --- | --- |
| `clarice install /mnt/Sys*/smb.clx smb` | `appinstall: complete` | 0 |
| `smb stats` | 20 lines, session `none`, counters at 0 | 0 |
| `smb servers` | `No server is saved in the Chooser.` | 0 |
| `smb discover HOST:1137/nbns` | `192.168.1.175:445 TEMOIN (NetBIOS)`, `1 server found in 185 ticks.` | 0 |
| `smb shares S -u USER --password-stdin` | `temoin`, `temoin-flux`, `temoin-ad` | 0 |
| `smb mount S temoin -u USER --password-stdin` | `mounted: /mnt/temoin` | 0 |
| `smb status`, share mounted | `volume: /mnt/temoin`, `session: connected` | 0 |
| `ls /mnt/temoin` | the share's files | — |
| `cp /mnt/temoin/Lisez-moi.txt …` | content `Fichier temoin Mamba.` | — |
| `smb trace -n 8` | `20 calls logged, 20 kept (capacity 32)`, 8 `A207` lines | 0 |
| second `smb mount`, share mounted | `a share is already mounted; …` | 1 |
| `smb uninstall`, share mounted | `a Mamba volume is mounted; unmount it first.` | 1 |
| `umount /mnt/temoin` (Clarice) | `only online native HFS volumes are supported` | 1 |
| `smb umount /mnt/temoin/` | `unmounted: /mnt/temoin` | 0 |
| `smb mount S temoin`, as a guest | `the server refused the user name or the password (-5023).` | 1 |
| `(cat pw; echo 1) \| smb mount S -u USER --password-stdin` | numbered list, `Share number:`, `mounted: /mnt/temoin` | 0 |
| `smb umount`, no argument | `unmounted: /mnt/temoin` | 0 |
| `smb umount`, no volume | `no Mamba volume is mounted.` | 1 |
| `smb close`, no session | nothing | 0 |
| `smb uninstall` | `Mamba is uninstalled until the next restart.` | 0 |
| `smb bogus` | usage line | 2 |

## Running example

A fourth run, `fil`, chains every command in a single boot; its outputs are reproduced as they are in the [command's README](../../../src/clarice/README.md). To give `smb servers` an entry, the image's Mamba file is replaced by a copy to which `Rez --copy` adds an `'MbSv'` -4080 resource: a server `192.168.1.175:1446`, the share `temoin`, the user `mamba`. Results new compared with the first three runs:

| Command | Observed output | Status |
| --- | --- | --- |
| `smb discover`, no argument | `0 servers found in 172 ticks.` | 0 |
| `smb servers`, one entry | `1  192.168.1.175:1446/temoin  mamba` | 0 |
| `cat pw \| smb mount -s 1 --password-stdin` | `mounted: /mnt/temoin` | 0 |
| `(cat pw; echo 2) \| smb mount S -u mamba --password-stdin` | `mounted: /mnt/temoin-flux` | 0 |
| `smb uninstall`, new message | `Mamba no longer mounts volumes until the next restart; …` | 0 |
| `smb status` after `smb uninstall` | driver found, `last network error: -23012` | 0 |

The témoin server refuses guests by configuration: `map to guest = Never` in [smb.conf](../../../scripts/samba/smb.conf).

## Second running example

A fifth run, `fil3`, repeats the running example after four changes: durations in seconds, `shares` and `mount` refused while a session without a volume is open, messages of `uninstall` and of an unknown command, and the driver refusing a connection after uninstalling. The extension is rebuilt: `0.7.1d15 (033b39d-dirty)`. The outputs of the [command's README](../../../src/clarice/README.md) come from this run, and the README is produced by a script from its files. New results:

| Command | Observed output | Status |
| --- | --- | --- |
| `smb discover HOST:1137/nbns 192.168.1.20/nbns` | `TEMOIN` and `WINMAMBA`, `2 servers found in 2.3 s.` | 0 |
| `smb discover -t 4 HOST/mdns` | the host Mac, by its Bonjour name, `1 server found in 4.2 s.` | 0 |
| `smb stats` | `longest request    0.8 s` | 0 |
| `smb shares`, share mounted | `a share is mounted, and Mamba keeps a single SMB session; …` | 1 |
| `smb mount -s 1` after `smb uninstall` | `Mamba is off until the next restart (smb uninstall).` | 1 |
| `smb mout` | `unknown command: mout`, then the usage line | 2 |

**Defect fixed.** In the previous run, `fil2`, `smb mount -s 1` after `smb uninstall` returned 0 without writing anything, and `smb status` then showed `session: connected` without a volume. The driver opened the session but found no drive left to mount the volume on. It now refuses connecting and listing shares with `nsDrvErr` after uninstalling ([driver.c](../../../src/extension/driver.c)). For its part, `smb mount` no longer reports success without a mounted volume.

The mDNS output names the host's personal computer; it is not reproduced in the README.

## Findings

- The second `smb mount` first returned `error -127, MacTCP 0`: this is `-EISCONN`, which the driver returns when a session is already mounted. The command now recognises it and says so (run `n6`).
- Clarice's `umount` refuses volumes of an external file system; `smb umount` was added to call `UnmountVol` (run `n8`).
- After `smb uninstall`, `smb status` still says Mamba is installed: the hook becomes transparent, but the driver stays in the unit table. The message of `smb uninstall` was reworded accordingly, after run `n8`, and run in the running example.
- The answer to `Share number:` is read from the same standard input as the password, on the next line.

## Limits

- Not run: `--no-reply-check`, a server name instead of an address, the subnet search on a real network, `shares` and `mount` refused while the Chooser lists shares, `smb servers` with a list saved by the Chooser itself, `smb servers` while the Chooser is open.
- A successful guest mount was not tried.
- One system, one emulated machine; no hardware.

## Revisions

| Date | Revision |
| --- | --- |
| 16 December 2026 | Written. |
| 16 December 2026 | Running example, saved server, cause of the guest refusal. |
| 16 December 2026 | Second running example; connection after uninstalling fixed. |
