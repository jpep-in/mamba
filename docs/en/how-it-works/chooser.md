# Chooser

[Français](../../fr/how-it-works/chooser.md)

The Chooser is the desk accessory through which a Macintosh user chooses a printer or an AppleShare server. Mamba adds an entry to it to choose an SMB server and mount a share, without MambaTest or settings files. This page describes the contract of a Chooser entry and the design of Mamba's.

## Macintosh concepts

**Device file.** Each Chooser entry is a resource file in the System Folder, or in the Extensions folder under System 7. A file of type `RDEV` designates a device other than a printer. The Chooser shows the icon of its bundle, titles the list with the `STR ` -4091 resource and names its buttons with `STR ` -4093 and -4092 (Inside Macintosh IV-216, V-430).

**Device package.** The entry's code is the `PACK` -4096 resource. A 16-byte header precedes it: a branch to offset `$10`, the device number, `'PACK'`, `$F000`, a version and flags. The flags declare the messages the package accepts and the buttons it uses (IV-217).

**Messages.** The Chooser calls the package as a Pascal function, with a message: `fillList` to fill the List Manager list, `getSel` to mark the current choices in it, `select` and `deselect` when the user chooses a row, `button` for a click on a button, `terminate` when the user leaves the entry or closes the Chooser (IV-217 to IV-219).

**Data.** The package has no global variables. It keeps its data in columns of the list or in a resource of its own file, which is the current resource file during the call; Inside Macintosh recommends recording the user's choices there (IV-221).

## Mamba's design

The "Mamba" entry is built in [chooser.c](../../../src/chooser/chooser.c) and [mamba_chooser.r](../../../src/chooser/mamba_chooser.r): an `RDEV` file with creator `Mmbc`, with the Mamba volume icon, which the Chooser and the Finder show through its bundle ([source](../../../assets/icon/mamba-32.txt)): the Chooser has no icon of its own for an `RDEV` file. Its package is a Retro68 flat code resource; the header is placed in the `.rsrcheader` section, which Retro68's link script puts at the start of the resource, ahead of the entry trampoline.

**Saved servers.** The `'MbSv'` -4080 resource of the entry's file keeps, for each server, the address (followed by `:port` when needed), the share and the user, never the password. `fillList` places them in the list as `server/share`. A successful connection is saved through `ChangedResource` and `WriteResource`.

**Dialog.** "Connect" opens the connection dialog on the chosen server, "Other…" on an empty one: server, user and password, with no share field. After a failure, the dialog opens again with the server and the user, the password empty ([CH-05](../notes/ch-05-broadcast-discovery-and-dialog.md)). A `ModalDialog` filter keeps the password out of the edit field, which shows only bullets. The dialog's state is reached through its window's `refCon`, since the package has no globals. "Forget", present for a saved server, removes it from `'MbSv'` and from the list. Built with the `MAMBA_GUEST_LOGIN` option, off by default, the dialog offers as AppleShare does the choice of "Guest" or "Registered User": a guest has neither name nor password ([CH-07](../notes/ch-07-guest-login.md)).

**Dialog layout.** Like AppleShare's, the connection and share dialogs carry the Mamba icon at the top left (in colour under System 7, through `PlotIconID` and the file's icon family; the `ICN#` under System 6; the dialog opens in a colour graphics port thanks to an empty `'dctb'` of its ID; colour seen on the emulated LC, [FN-07](../notes/fn-07-volume-colour-icon.md)) and the version (`'vers'` 1 of the file, in Geneva 9) in the bottom right corner. The error message is a dialog too (DLOG -4079), with the system's Stop icon and the version in the bottom left corner, its button taking the right one: an alert could not draw the version in a small font. A screenshot thus tells which version the user runs. The Dialog Manager outlines the default button only in an alert: in these three dialogs, user items draw the rounded double frame around "Connect" or "OK", which Return and Enter trigger (Inside Macintosh I-407).

**Server discovery.** On the `fillList` message, the package asks the driver for a search (`Control` 132): an mDNS question and a NetBIOS question to the subnet's broadcast address, in two rounds; the servers answer in unicast ([CH-05](../notes/ch-05-broadcast-discovery-and-dialog.md)). If MacTCP does not open, an alert says so. The servers found that are not saved follow the saved servers in the list. They are kept in a handle hung on the list's `refCon`, released on the `terminate` message, and also serve to replace a `.local` name typed in the dialog with its address ([CH-04](../notes/ch-04-server-discovery.md)).

**Share list.** The dialog's "Connect" asks the driver for the list of the server's shares (`Control` 130), which opens a session on `IPC$` for that and keeps it open. A second dialog presents the shares, the one saved for that server selected beforehand, even if there is only one: it carries the "Speed over safety (trusted network)" check box, which turns the reply check off for that mount only ([SM-13](../notes/sm-13-unchecked-replies.md)). The share chosen is connected in the same session, without a second login, by `Control` 129. Without a choice, `Control` 131 closes the session ([CH-03](../notes/ch-03-shares-and-discovery.md)).

**Connection.** The package opens the `.Mamba` driver and passes it the request through its `Control` 129, which connects and mounts the volume ([`.Mamba` driver](driver.md)). It then wipes its copy of the password. On failure, an alert shows the message, the code returned and, if there is one, the last MacTCP error, which the driver publishes in its statistics ([CH-02](../notes/ch-02-chooser-connection.md)).

```mermaid
sequenceDiagram
    participant U as User
    participant C as Chooser
    participant P as Mamba package
    participant D as .Mamba driver
    U->>C: click on Connect
    C->>P: button message
    P->>U: connection dialog
    U->>P: server, user, password
    P->>D: Control 130 (share list)
    D-->>P: shares, session kept
    U->>P: share chosen
    P->>D: Control 129 (MambaConnect)
    D-->>P: result, volume mounted
    P->>P: server saved in 'MbSv'
```

## Choices

**An `RDEV` entry rather than a connection application.** It is the mechanism AppleShare and printers use, known to users, and the same file works under System 6.0.8 and 7.0.1 ([CH-01](../notes/ch-01-chooser-device-package.md)). To be reconsidered if the connection dialog or the connection time turn out to be incompatible with the Chooser's calling context.

**SMB client outside the package.** The package does not contain libsmb2: it passes the connection request to the `.Mamba` driver, whose `Control` 129 connects and mounts the volume. The Chooser code stays small and is loaded only while it is in use.

**Password never saved.** Only the server, the share and the user are kept in the entry's file. The password is asked for at each connection and wiped after the call to the driver. To be reconsidered if an encrypted keychain became available on the target.

## Limits

- Tried in emulation: connection on Plus and SE/30 under 6.0.8; under 7.0.1, dialog and alert only. On hardware, connection succeeded on an SE/30 under 6.0.8, before the fixes of [CH-05](../notes/ch-05-broadcast-discovery-and-dialog.md); on a Plus, MacTCP failed to open (-108).
- The connection is synchronous: the Chooser stays blocked for about 30 seconds on a Plus.
- The server search blocks the Chooser for about two seconds; the search by broadcast has not yet been tried on hardware ([CH-05](../notes/ch-05-broadcast-discovery-and-dialog.md)).

## Notes

- [CH-01 · Chooser entry: contract and minimal experiment](../notes/ch-01-chooser-device-package.md)
- [CH-02 · Connection from the Chooser](../notes/ch-02-chooser-connection.md)
- [CH-03 · A server's shares and server discovery](../notes/ch-03-shares-and-discovery.md)
- [CH-04 · Server discovery](../notes/ch-04-server-discovery.md)
- [CH-05 · First hardware test, broadcast discovery and simplified dialog](../notes/ch-05-broadcast-discovery-and-dialog.md)
- [CH-06 · Extension and Chooser entry in a single file](../notes/ch-06-single-file.md)
- [CH-07 · Guest login](../notes/ch-07-guest-login.md)
