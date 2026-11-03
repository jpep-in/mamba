# CH-02 · Connection from the Chooser

[Français](../../fr/notes/ch-02-chooser-connection.md)

Bench: Snow v1.5.0, Plus with 4 MB and SE/30 with 8 MB, System 6.0.8 (Chooser 3.6) and 7.0.1 (Chooser 7.1), real Finder, witness Samba 4.19 and macOS file sharing. Base revision `4e12190` plus this change. Status: run in emulation.

## Purpose

The "Mamba" Chooser entry ([CH-01](ch-01-chooser-device-package.md)) becomes a complete means of connection: list of saved servers, connection dialog, call to the `.Mamba` driver, error messages. This note describes its design, the tests, and a MacTCP memory defect revealed on the SE/30.

## Design

- **Saved servers.** The `'MbSv'` -4080 resource of the entry's file holds a counter then, for each server, three 32-byte strings: server (IPv4 address, followed by `:port` when needed), share, user. No password is written there. The Chooser's list shows each server as `server/share`. A successful connection is saved, through `ChangedResource` then `WriteResource`; 32 servers at most.
- **Buttons.** "Connect" opens the dialog on the chosen server, with the cursor in the password field. "New…" opens it empty, the user filled in with the Chooser's name (`STR ` -16096 of the System). Both buttons are declared by bits 27 and 26 of the package flags.
- **Dialog.** `DLOG` and `DITL` -4080: server, share, user, password. A `ModalDialog` filter keeps each password character in a local structure and shows a bullet (`$A5`); the delete key clears the field, command keys are ignored there. Return and Enter confirm.
- **Connection.** The package opens `.Mamba` and passes it a `MambaConnect` structure through its `Control` 129, with port 445 by default. It wipes its copy of the password after the call; the driver wipes its own. The cursor shows a watch during the wait.
- **Errors.** `ALRT` -4079 shows the message, the code returned and, when the connection failed, the last MacTCP error. The driver now records it (`tcp_last_error`) and publishes it in a new `net_error` field of its statistics (`Status` 129). Messages: extension missing, name or password refused (`afpUserNotAuth`), server unreachable, volume not mounted.
- **Data.** The package has no global variables: the dialog's state is reached through its window's `refCon`. The `PACK` resource is marked `locked`, because the code relocated by Retro68 must not move afterwards.

## MacTCP memory defect on the SE/30

On the SE/30, the connection from the Chooser always failed with error -5 (`EIO`), without any packet sent, while MambaTest connected on the same machine. The MacTCP error shown was -108 (`memFullErr`). A temporary test showed that it came from `OpenDriver(".IPP")`, that is, from MacTCP's first opening.

MambaTest now measures the system heap before the network and after MacTCP's opening:

| Machine, diagnostic profile | System heap free before | After MacTCP's opening | Taken by MacTCP |
| --- | ---: | ---: | ---: |
| Plus | 18,968 bytes | 16,844 bytes | 2,124 bytes |
| SE/30 | 27,068 bytes | 9,000 bytes | 18,068 bytes |

On the SE/30, MacTCP takes about 18 KB of system heap on its first opening. When the Chooser asks for the connection, the Finder and the Chooser have already used part of that room. Two changes fix the defect:

- **Room kept for MacTCP.** The extension reserves 24 KB in the system heap at startup and gives them back just before MacTCP's first opening. That opening happens in `Control` 129, in application context, where the Memory Manager may be called. The `sysz` resource goes from 360 to 384 KB in production and from 512 to 536 KB in diagnostics.
- **Current zone.** `tcp_open_driver` makes the system heap current during `OpenDriver(".IPP")`: MacTCP then allocates nothing in the heap of the application that opens it, whether or not that application quits afterwards.

## Method

The network bench installs the entry and the extension without MambaTest (`MAMBA_CHOOSER=1`). snow-runner can now type the punctuation obtained with the shift key, including `:`. Connection to the witness Samba, on the Plus:

```bash
MAMBA_CHOOSER=1 MAMBA_SECONDS=130 scripts/network-bench.sh --drag 20,9,40,123,26000 --click 98,250,38000 --click 385,178,44000 --keys "48000,ADDRESS:1446{tab}temoin{tab}mamba{tab}PASSWORD" --keys "58000,{return}" --screenshot-at 125000
```

`ADDRESS` is the host address as seen by Snow, `PASSWORD` the one in `build/samba/test.env`, read by the shell without being shown. For the SE/30, `MAMBA_MACHINE=SE30`; for the macOS share, `MAMBA_NO_SAMBA=1`, the address without a port, the `Mac Classic` share and the account in `build/macos-share/test.env`.

## Results

| Test | Plus, 6.0.8 | SE/30, 6.0.8 |
| --- | --- | --- |
| "New…" dialog, entry, bullets in the password field | observed | observed |
| Connection to the witness Samba: "temoin" volume on the desktop, server saved in the list | observed | observed after the fix; before: error -5 (MacTCP -108) |
| Connection to the macOS share: "Mac Classic" mounted, window opened | not tried | observed after the fix |
| Wrong password: alert "The server refused the user name or the password. Error -5023." | observed | not tried |
| Volume ejected, then "Connect" on the saved server: dialog filled in, cursor in the password, volume mounted again | observed | not tried |

Under 7.0.1, on the Plus, without MacTCP installed in the image: the dialog opens and fills in the same way, then the alert shows "Error -5 (MacTCP -43)".

No bench log contains the test password.

## Regression checks

| Test | Result |
| --- | --- |
| Network bench, diagnostic, Plus and SE/30 | 118 checks out of 118 |
| Network bench, production, Plus and SE/30 | 61 checks out of 61 |
| System matrix, RAM volume | 57 checks out of 57 in all six cells |

## Memory

Network bench measurements, 4 MB Plus, network image:

| Profile | Free for applications | System heap free at startup | After MacTCP's opening |
| --- | ---: | ---: | ---: |
| Production (`Mamba`), Plus | 3,080,192 bytes | 11,348 bytes | 9,224 bytes |
| Diagnostic (`MambaTrace`), Plus | 2,935,976 bytes | 18,968 bytes | 16,844 bytes |
| Production (`Mamba`), SE/30 | — | 20,880 bytes | 2,820 bytes |

Compared with the machine without Mamba (3,477,506 bytes free, [MM-02](mm-02-memory-on-4mb-plus.md)), the costs for applications become about 388 KB in production and 529 KB in diagnostics, against 361 and 500 KB in [MF-03](mf-03-streams-without-aapl-and-appledouble.md). The 24 KB kept for MacTCP account for most of it; the rest comes from code changes made since MF-03, not measured separately.

## Limits

- Run in emulation only; the dialog under 7.0.1 was not tried with MacTCP.
- The connection stays synchronous: the Chooser is blocked for about 30 seconds on the Plus.
- On the SE/30, in production, only about 2.8 KB remain free in the system heap after MacTCP's opening.
- The password is not saved: it is asked for at each connection.
- A server is designated by its IPv4 address; name resolution and discovery remain to be done.
- The list does not yet allow removing a saved server.

## Revisions

| Date | Revision |
| --- | --- |
| 19 October 2026 | Written. |
| 19 October 2026 | Bench memory corrected: the emulated SE/30 has 8 MB. |
| 3 November 2026 | Bench paths updated: `scripts/samba.sh`, `scripts/samba/`, `scripts/netatalk/`; the libsmb2 probe is cited through ST-02. |
