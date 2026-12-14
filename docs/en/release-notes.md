# Release notes

[Français](../fr/release-notes.md)

Each published version of Mamba has its section, newest first. The archives are downloaded from the repository's [Releases](https://github.com/jpep-in/mamba/releases) page; the [release procedure](contributing/release.md) describes their content and the tests run before publication.

## 0.7.0 — 14 December 2026

First published version. Mamba is under development: the volume is **read-only**.

- An SMB2/3 share, from Samba or macOS file sharing, mounts from the Chooser as a Finder volume, under System 6.0.x, 7.0.x and 7.1.x with MacTCP, and from System 7.5.x with Open Transport. The Finder opens its folders, and applications read their documents from it.
- The Chooser entry looks for the network's servers (Bonjour, NetBIOS), keeps the servers already used, presents the shares, and "Other…" opens the connection dialog.
- Finder Info and resource forks are read from the server, stored by `vfs_fruit` in named streams or AppleDouble files.
- Under System 7, the volume and the Chooser dialogs carry the Mamba icon in colour.
- Network loss, unmounting and memory release are handled.
- On a real Mac SE/30, linked over Wi-Fi by a BlueSCSI emulating a DaynaPORT card, server search, connection, mount and the copy of a large file succeeded. Mamba also works on a real Mac Plus, where the throughput is limited far more by the processor.
- The full installer installs Mamba, MacTCP, AppleTalk, EtherTalk, the DaynaPORT driver and Wi-Fi DA.
