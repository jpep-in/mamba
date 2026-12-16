# `smb` command for Clarice

[Français](README.fr.md)

`smb` is a command for [Clarice](https://github.com/ClariceFromClarisWorks/Clarice), the Unix-like shell for 68k Macintosh. It drives the Mamba extension from the terminal: discover SMB servers, list their shares, mount a share, examine it with Clarice's commands, unmount it. A share mounted by `smb` is the same volume as one mounted from the Chooser: the Finder shows it on the desktop, and Clarice sees it under `/mnt`.

The command contains no SMB code: it talks to the extension's `.Mamba` driver. How it works and why is described in the [`smb` command for Clarice](../../docs/en/how-it-works/clarice.md) page.

## Requirements

- Clarice 0.9.1 or later (module runtime 1.9).
- The Mamba extension, installed in the System Folder, with MacTCP. Mamba's version is shown from 0.7.1d14 on; an older version is reported as installed, without a number.

## Installation

Copy `smb.clx` to the Macintosh, then, in Clarice:

```sh
clarice check /path/smb.clx && clarice install /path/smb.clx smb
```

`clarice install` stores the module in `Clarice Data:bin` under the name `smb`. In the running example below, the module was at the root of the startup disk:

```
~ > clarice install /mnt/Sys*/smb.clx smb
appinstall: complete (existing files kept by install/setup)
```

To build `smb.clx` from this repository:

```sh
CLARICE_DIR=/path/to/Clarice scripts/build-clarice-smb.sh
```

## Concepts

- **Server.** `SERVER` is an IPv4 address, followed by `:port` if the server does not listen on port 445, or a name `smb discover` finds on the subnet: a Bonjour name, with or without `.local` (`nas` or `nas.local`), or a NetBIOS name (`WINMAMBA`).
- **Session.** Mamba keeps one SMB connection at a time, the session. A mounted share holds that session until it is unmounted. Listing a server's shares opens one too, without a volume, and the Chooser keeps it while its dialog is open: `smb mount` without a share name then reuses it, without asking for the password again.
- **Account.** Without `-u`, the connection is a guest one. With `-u USER`, `--password-stdin` is required: the password is read from the first line of standard input, never as an argument, so that it does not stay in the shell's history. To type it without showing it:

  ```sh
  stty -echo && smb mount 192.168.1.10 Public -u jean --password-stdin
  ```

- **Durations.** They are shown in seconds, to the tenth.
- **Exit status.** 0 on success, 1 on failure or if Mamba is missing, 2 for a usage error. A script can thus test `smb && …`.

## Running example

Every output below is the real output of one test, run from start to finish on 16 December 2026:

- a Macintosh Plus emulated by Snow, 4 MB, System 6.0.8, MacTCP;
- Clarice 0.9.1 and Mamba 0.7.1d16;
- the Samba server of Mamba's test bench, reached at `192.168.1.175`. Its SMB port goes through a relay on port 1446, its NetBIOS port on port 1137;
- a `mamba` account and read-only shares;
- a Windows 11 virtual machine, `WINMAMBA`, at `192.168.1.20`.

The password came from a `pw` file on the disk, passed with `cat`. At the keyboard, one would type `stty -echo &&` before the command, then the password. Error output is mixed with standard output, as on screen. The `~ >` prompt is Clarice's. Note [DV-03](../../docs/en/notes/dv-03-smb-commands-against-samba.md) describes the test.

### `smb`: presence and help

Without an argument, `smb` says whether Mamba is installed and its version, then shows the manual page. Status 0.

```
~ > smb
Mamba 0.7.1d16 (2f2c1cf-dirty) is installed.

NAME
    smb - use the Mamba SMB extension from Clarice

SYNOPSIS
    smb
    smb status | info [VOLUME]
    smb stats [--reset] | trace [-n COUNT | --clear]
    smb discover [-t SECONDS] [ADDRESS[:PORT][/mdns|/nbns]...]
    smb shares SERVER [-u USER --password-stdin]
    smb mount SERVER [SHARE] [-u USER --password-stdin]
              [--no-reply-check]
    smb mount -s N [--password-stdin] [--no-reply-check]
    smb umount [VOLUME]
    smb servers | close | uninstall | --help

DESCRIPTION
    Mamba mounts a shared folder of an SMB server as a volume
    in the Finder. Its volumes appear under /mnt, where every
    Clarice command can read them. smb drives the extension
    through its .Mamba driver. Without an argument, it reports
    whether Mamba is installed, its version, and this page.

COMMANDS
    status    The driver, the mounted SMB volumes and a
              summary of the SMB client.
    info      The session of a mounted share and the last
              file read, with its size, time and throughput.
    stats     Every statistic of the SMB client; --reset
              sets the counters back to zero.
    trace     The last File Manager calls Mamba served,
              16 unless -n is given; --clear empties the log.
    discover  Search the subnet, or the addresses given, for
              SMB servers, by mDNS (Bonjour) and NetBIOS,
              waiting 2 seconds for replies unless -t is given.
    shares    List the disk shares of a server.
    mount     Mount a share; without SHARE, choose it from
              the list. SERVER is an IPv4 address, with :PORT
              if not 445, or a name that discover finds.
    umount    Unmount a Mamba volume, the only one if VOLUME
              is omitted; Clarice's umount takes HFS only.
    servers   The servers saved in the Chooser.
    close     End a share listing left open, by the Chooser
              for instance; mounted shares are not touched.
    uninstall Turn Mamba off until the next restart: no share
              can be mounted any more, from smb or the Chooser.

OPTIONS
    -u USER   Registered user; without it, a guest.
    --password-stdin
              Read the password from the first line of
              standard input. To type it hidden:
              stty -echo && smb mount ... --password-stdin
    --no-reply-check
              Do not check the signatures of the server's
              replies: faster, on a trusted network only.
    -s N      Saved server N, as smb servers numbers it.

EXIT STATUS
    0 success, 1 failure or Mamba not installed, 2 usage.

SEE ALSO
    mount, umount, ls -l, cp, ftp
```

`smb --help` shows the same page, without the first line. On a Macintosh without Mamba, `smb` presents the extension and gives its download address. Status 1. This output comes from test [DV-02](../../docs/en/notes/dv-02-smb-command-in-clarice.md), run on a disk without Mamba:

```
~ > smb
Mamba is not installed (.Mamba: -43).

Mamba is a System extension that mounts a shared
folder of an SMB server (macOS, Windows or Samba) as a volume
in the Finder. It requires MacTCP, or Open Transport starting
with System 7.5. smb needs it to work.

Download the Mamba floppy disk from a modern computer:
    https://github.com/jpep-in/mamba/releases
Drag the Mamba file onto the System Folder, or run the
Installer, then restart.
```

### `smb status`: state of the extension

The driver, Mamba's volume, the session, a summary of the SMB client and, once a file has been read, the last file with its throughput. Before any connection:

```
~ > smb status
Mamba 0.7.1d16 (2f2c1cf-dirty) is installed.
driver: .Mamba, refnum -13
volume: none mounted
session: none
requests: 0 File Manager, 0 SMB
received: 0 bytes, 0 from read-ahead
block: 0 of 114684 bytes at peak
```

### `smb discover`: discover servers

Without an argument, the command asks every address of the subnet, at most 254, by mDNS (Bonjour) and by NetBIOS, and waits 2 seconds for the replies. `-t SECONDS` changes that wait, from 1 to 60 seconds. A server that answers both protocols appears once, under its Bonjour name, followed by its `.local` name in brackets.

Under Snow, the Macintosh is behind the emulator's address translation: its subnet is not the servers' one, and the search finds nothing.

```
~ > smb discover
0 servers found in 2.9 s.
```

With addresses, it asks only those. The `/nbns` suffix restricts the question to NetBIOS, `/mdns` to mDNS; a port is accepted only with a suffix. The answer gives each server's SMB address and its name:

```
~ > smb discover 192.168.1.175:1137/nbns 192.168.1.20/nbns
192.168.1.175:445     TEMOIN (NetBIOS)
192.168.1.20:445      WINMAMBA (NetBIOS)
2 servers found in 2.3 s.
```

On a real local network, the subnet search also finds Bonjour servers, such as a Mac with file sharing on or a NAS. They are then mounted by name: `smb mount nas.local Public`. This case was not run under Snow, which gives no access to the subnet; only an mDNS question addressed to a Mac got an answer.

### `smb servers`: servers saved in the Chooser

The list the Chooser saved in the Mamba file, numbered for `smb mount -s`. The password is never saved. The command refuses if the Chooser is open.

```
~ > smb servers
  1  192.168.1.175:1446/temoin  mamba
```

An entry without a user shows as `(guest)`. With no saved server, the command writes `No server is saved in the Chooser.`

### `smb shares`: list the shares

The server's disk shares. The command opens a session to list them, then closes it at once: it is its own, and it touches nothing else.

```
~ > cat /mnt/Sys*/pw | smb shares 192.168.1.175:1446 -u mamba --password-stdin
temoin
temoin-flux
temoin-ad
```

It refuses rather than close anything, in two cases:
- a share is mounted: the session is held by it (example below);
- a session without a volume is open, most likely by the Chooser's dialog. The command then asks to close that dialog, or to use `smb close`. This case was compiled, not run.

### `smb mount`: mount a share

```
~ > cat /mnt/Sys*/pw | smb mount 192.168.1.175:1446 temoin -u mamba --password-stdin
mounted: /mnt/temoin
```

The share is a volume like any other for Clarice:

```
~ > ls -l /mnt/temoin
--I          0        322 FNDR ERIK 1904-01-01 00:00 Desktop
---          4          0 SIT! SITx 2026-11-03 17:07 Archive.sit
---         25        333 TEXT ttxt 2026-11-03 17:07 Avec-ressources
d--                       ---- ---- 2026-11-03 17:07 Dossier-200/
d--                       ---- ---- 2026-11-03 17:07 Dossier-400/
---         22          0 TEXT ttxt 2026-11-03 17:07 Lisez-moi.txt
d--                       ---- ---- 2026-11-03 17:07 Noms/
---          3          0 JPEG ogle 2026-11-03 17:07 PHOTO.JPG
d--                       ---- ---- 2026-11-03 17:07 Prive/
---      65536          0 TEXT ttxt 2026-11-03 17:07 temoin-64k.txt
---       2352          0 PNTG MPNT 2026-12-15 22:25 Dessin
---          0      19052 APPL ttxt 2026-12-15 22:25 TeachText 1.2
~ > cat /mnt/temoin/Lisez-moi.txt
Fichier temoin Mamba.
```

`smb status` then shows the volume and the session:

```
~ > smb status
Mamba 0.7.1d16 (2f2c1cf-dirty) is installed.
driver: .Mamba, refnum -13
volume: /mnt/temoin
session: connected
requests: 47 File Manager, 6 SMB
received: 22 bytes, 22 from read-ahead
block: 89256 of 114684 bytes at peak
last file: Lisez-moi.txt, 22 bytes in 0.2 s, 0.1 KB/s
```

Mamba mounts one share at a time. A second mount is refused, and so is listing shares, with status 1:

```
~ > smb mount 192.168.1.175:1446 temoin-flux
smb: a share is already mounted; Mamba mounts one share at a
time. Unmount it first (smb umount).
~ > cat /mnt/Sys*/pw | smb shares 192.168.1.175:1446 -u mamba --password-stdin
smb: a share is mounted, and Mamba keeps a single SMB session;
unmount it first (smb umount) to list shares.
```

`--no-reply-check` mounts without checking the signatures of the server's replies: faster, but for a trusted network only.

### `smb info`: the session and the last file read

`smb info` describes the session of the mounted share: server, share, user, negotiated SMB dialect, signature checking and how long it has been connected. It also gives the last file read on the volume, with its size and two throughput measures:
- **open to close**: from opening the file to closing it, the throughput the application got;
- **in Mamba reads**: only the time spent in Mamba's reads, that is the network and the SMB client. The difference between the two is the time the application spent elsewhere, for instance writing a copy to another disk.

A file is counted only when it closes, and only if bytes were read. Durations come from the system clock, to the sixtieth of a second: a file read in under a second gives an approximate throughput. `VOLUME` is optional, since Mamba mounts one share.

```
~ > smb info
volume:      /mnt/temoin
server:      192.168.1.175:1446
share:       temoin
user:        mamba
dialect:     SMB 2.1
signatures:  replies checked
connected:   53 s
last file:   Lisez-moi.txt, 22 bytes
  open to close  0.2 s, 0.1 KB/s
  in Mamba reads 0.1 s, 0.3 KB/s
```

Here, the last file read is `Lisez-moi.txt`, shown above by `cat`.

### `smb stats --reset` and `smb trace --clear`: measure one operation

`smb stats --reset` sets the SMB client's counters and the last file read back to zero. Memory peaks and the session's state are kept. `smb trace --clear` empties the call log. Together they isolate one operation: reset, run it, then read `smb info`, `smb stats` and `smb trace`.

```
~ > smb stats --reset
SMB counters reset.
~ > smb trace --clear
Trace log cleared.
```

Reading the 64 KB file to `/dev/null`, where nothing is written: the two measures are close.

```
~ > cat /mnt/temoin/temoin-64k.txt > /dev/null
~ > smb info
volume:      /mnt/temoin
server:      192.168.1.175:1446
share:       temoin
user:        mamba
dialect:     SMB 2.1
signatures:  replies checked
connected:   1 min 32 s
last file:   temoin-64k.txt, 65536 bytes
  open to close  1.8 s, 36.6 KB/s
  in Mamba reads 1.6 s, 40.0 KB/s
```

Copying the same file to the startup disk: Mamba's time does not change, but writing the copy lengthens the total time.

```
~ > cp /mnt/temoin/temoin-64k.txt copie.txt
~ > smb info
volume:      /mnt/temoin
server:      192.168.1.175:1446
share:       temoin
user:        mamba
dialect:     SMB 2.1
signatures:  replies checked
connected:   2 min 0 s
last file:   temoin-64k.txt, 65536 bytes
  open to close  2.2 s, 28.9 KB/s
  in Mamba reads 1.6 s, 40.9 KB/s
```

These throughputs are those of the Snow emulator: they compare two tests, they do not predict those of a real Macintosh.

### `smb trace`: last calls served

The log of File Manager calls addressed to Mamba, most recent last, 16 by default. The first number counts the calls since startup or since `smb trace --clear`; the log keeps only the last 32. The columns give:
- the sequence number and the trap;
- `answer`, Mamba's answer, or 1 if the call was passed on to the File Manager;
- `result`, the `ioResult` field of the parameter block as the log recorded it;
- the volume, the reference number and the name.

```
~ > smb trace -n 6
90 calls logged, 32 kept (capacity 32)
  seq trap answer result  vref   ref name
   84 A207      0      1   -78     0 temoin
   85 A207      0      1   -78     0 temoin
   86 A207      0      1   -78     0 temoin
   87 A207      0      1   -78     0 temoin
   88 A207      0      1   -78     0 temoin
   89 A207      0      1   -78     0 temoin
```

### `smb stats`: SMB client statistics

Every counter of the client, useful for a bug report. These are read after the reset and the two reads of the 64 KB file: 131,072 bytes received. The counters are defined in [mamba_api.h](../extension/mamba_api.h) (`MambaSmbStats`).

```
~ > smb stats
session            connected
reply signatures   checked
File Manager calls 100
SMB requests       6
bytes received     131072
read-ahead bytes   131072
longest request    0.7 s
names shortened    0
listings refused   0
Finder Info kept   0
AAPL readdirattr   yes
node evictions     0 (0 file nodes)
ID collisions      0
lazy valences      0
private stack      2456 of 12288 bytes used
libsmb2 block      87996 in use, 89384 at peak, 114684 bytes
memory reserved    126976 bytes
block releases     0
connections lost   0
last network error 0
```

### `smb umount`: unmount

Without an argument, the command unmounts Mamba's only volume; otherwise the one named, with or without `/mnt/`. Clarice's `umount` accepts HFS volumes only. If a file of the volume is open, such as the Finder's Desktop file under MultiFinder, the command refuses: drag the volume to the Trash instead.

```
~ > smb umount
unmounted: /mnt/temoin
```

### `smb mount -s`: mount a saved server

`-s N` takes the server, share and user of entry N of `smb servers`. The password is given the same way.

```
~ > cat /mnt/Sys*/pw | smb mount -s 1 --password-stdin
mounted: /mnt/temoin
~ > smb umount /mnt/temoin
unmounted: /mnt/temoin
```

### `smb mount` without a share: choose from the list

Without a share name, the command lists the shares and asks for a number. It reads it from standard input, on the line after the password, then mounts the chosen share in the listing's session, without a second login. Here, number 2 was passed with `echo`, hence its absence on screen:

```
~ > (cat /mnt/Sys*/pw; echo 2) | smb mount 192.168.1.175:1446 -u mamba --password-stdin
  1  temoin
  2  temoin-flux
  3  temoin-ad
Share number: mounted: /mnt/temoin-flux
~ > smb umount
unmounted: /mnt/temoin-flux
```

### Guest connection refused

Without `-u`, the connection is a guest one. The bench's server accepts no guest (`map to guest = Never`), and the command returns status 1:

```
~ > smb mount 192.168.1.175:1446 temoin
smb: the server refused the user name or the password (-5023).
```

### `smb close`: close a session without a volume

A session without a volume is that of a share listing in progress: between the listing and the mount, or while the Chooser's dialog is open. `smb shares` and `smb mount` always close theirs. A session without a volume therefore stays open only if the program that opened it stopped first, and it then keeps the connection to the server and the SMB client's memory. `smb close` closes it; a mounted share is never touched. The command writes nothing and returns 0, whether there was a session or not.

```
~ > smb close
```

### `smb uninstall`: turn Mamba off until the next restart

`smb uninstall` turns Mamba off without restarting: the Macintosh behaves as if the extension had not been loaded, but its code stays in memory. No share can be mounted any more, from `smb` or the Chooser, until the next restart. It can be used to rule Mamba out while looking into a problem. No Mamba volume may be mounted; otherwise the command refuses with `a Mamba volume is mounted; unmount it first.`

```
~ > smb uninstall
Mamba is off until the next restart: no share can be mounted,
from smb or the Chooser. Restart to turn it on again.
~ > smb status
Mamba 0.7.1d16 (2f2c1cf-dirty) is installed.
driver: .Mamba, refnum -13
volume: none mounted
session: none
requests: 153 File Manager, 14 SMB
received: 131072 bytes, 131072 from read-ahead
block: 59384 of 114684 bytes at peak
last network error: -23012
last file: temoin-64k.txt, 65536 bytes in 2.2 s, 28.9 KB/s
~ > cat /mnt/Sys*/pw | smb mount -s 1 --password-stdin
smb: Mamba is off until the next restart (smb uninstall).
```

`smb status` still finds the driver, left in memory. `last network error` keeps the MacTCP error of the guest connection refused above, and `last file` the last file read.

### Unknown command

Like most commands with subcommands, such as `git` or `apt`, `smb` names the subcommand it does not know, recalls the list and returns status 2:

```
~ > smb mout
smb: unknown command: mout
Usage: smb [status | info | stats | trace | discover | shares |
            mount | umount | servers | close | uninstall | --help]
```

## Limits

- The terminal stays frozen during a connection, a share listing or a discovery, and Command-period does not interrupt it.
- The command has been tried only in emulation, on a Macintosh Plus with System 6.0.8: not on an SE/30, under System 7 or on hardware.
- Not tried: `--no-reply-check`, the subnet search on a real network, a server name instead of an address, the refusal while the Chooser lists shares.

## Licence

The files in this folder are under GPL-2.0-or-later ([LICENSE-GPL-2.0](../../LICENSE-GPL-2.0)), so that they can be distributed with Clarice, which is GPL-2.0-only.
