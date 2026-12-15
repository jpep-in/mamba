# Macintosh files

[Français](../../fr/how-it-works/macintosh-files.md)

A Macintosh file is not a mere sequence of bytes. It has two forks and information intended for the Finder, which modern file systems do not know. This page describes how Mamba recovers this information from an SMB server, and what it presents when the server has none.

## Macintosh concepts

**Two forks.** A Macintosh file consists of a data fork, which holds the data in the usual sense, and a resource fork, which holds structured resources: code, icons, menus, strings. Each fork has its own length; the first is opened with `Open`, the second with `OpenRF`. An application may have only a resource fork, a text document only a data fork.

**Resource fork.** The resource fork begins with a 16-byte header giving the position and length of the resource data and of the resource map. The map lists the resource types, then, for each type, the resources by ID, name and position (Inside Macintosh I-128). The Resource Manager reads this map when the file is opened (`OpenRFPerm`); an inconsistent map makes the file unusable.

**Type and creator.** A file's Finder Info contains two four-character codes. The type says what the file contains (`TEXT`, `APPL`, `PICT`…); the creator designates the application that created it (`ttxt` for TeachText). The Finder uses them to choose the document's icon and the application to launch on a double-click. There are no file name extensions on the classic Macintosh.

## Where a server keeps this information

An SMB server knows only one data stream per file, but it can carry additional named streams. The macOS SMB client, and Samba with the `vfs_fruit` module, store the Macintosh information in them:

| Stream | Content |
| --- | --- |
| `AFP_AfpInfo` | 60 bytes: the signature "AFP\0", version `$00000100`, then the Finder Info at offset 16 |
| `AFP_Resource` | The whole resource fork |

A server that does not keep these streams may store the same information in an AppleDouble file next to the file, or keep nothing.

## Mamba's design

The code is in [smb_metadata.c](../../../src/extension/smb_volume/smb_metadata.c), [smb_listing.c](../../../src/extension/smb_volume/smb_listing.c) and [file_types.c](../../../src/extension/file_types.c).

**With the AAPL extension.** If the server accepts `readdirattr` at connection time, each listing entry carries, in place of the short name, the resource fork size and a compressed 16-byte Finder Info: type, creator, flags. The metadata of a whole folder therefore arrives with its listing.

**Without the AAPL extension.** A file's metadata is read the first time it is requested, through two compound requests: CREATE, READ and CLOSE on the `AFP_AfpInfo` stream; CREATE and CLOSE on the `AFP_Resource` stream, whose size comes from the reply to the CREATE. Since the Finder opening a folder queries every file, Mamba reads metadata in batches of eight files of the same folder, all the requests of a batch being sent together.

**AppleDouble files.** On a server without named streams, a `._name` file next to `name` holds its Finder Info and its resource fork, after a header that gives their position ([apple_double.c](../../../src/extension/apple_double.c)). Mamba does not present `._name` files to the Macintosh; it marks their main file during the listing, reads the header and the Finder Info through a single compound request on `._name`, and then serves `OpenRF` by reading `._name` from the resource fork's offset.

**Resource fork.** `OpenRF` opens the `AFP_Resource` stream on the server; reading then follows the same path as for the data fork. The Resource Manager thus reads the resources of a file on the share like those of a local file.

**Type from the extension.** A file coming from a modern system often has no Finder Info. Mamba then applies Basilisk II's rule on a macOS host:

1. the server's Finder Info, if both type and creator are non-zero;
2. otherwise, the extension → type and creator table;
3. otherwise, `????`.

The table takes Basilisk II's 57 entries in the same order, ignoring ASCII case, then adds 38 entries of Mamba's own: common text formats (`.md`, `.json`, `.csv`…), opened by TeachText, and Macintosh formats of the period (`.cpt`, `.image`, `.mac`).

**Flags kept.** Of the Finder Info read from the server, Mamba keeps only the invisible, bundle and name locked flags; the position and the `fInited` bit come from another Finder and are replaced (see [Finder](finder.md)).

## Choices

**Named streams first, AppleDouble as a fallback.** The `AFP_AfpInfo` and `AFP_Resource` streams are the representation of the macOS SMB client, the most common on servers that keep Macintosh metadata ([MF-01](../notes/mf-01-subfolders-and-metadata.md)). A `._name` file is read only if it was seen during the listing: a server with named streams pays no extra request. Checked on a share with named streams but no AAPL and on a share without named streams ([MF-03](../notes/mf-03-streams-without-aapl-and-appledouble.md)). To be reconsidered if a server keeps both streams and diverging `._name` files.

**Batches of eight.** One request per file, each awaited in turn, would cost one network round trip per file displayed. Batches send all their requests together; their size is bounded by the memory of the libsmb2 block. To keep eight files in flight, the number of I/O vectors per libsmb2 request was reduced from 256 to 32, first by a Mamba patch, now by libsmb2's default, and the socket adapter received a second send buffer ([MF-01](../notes/mf-01-subfolders-and-metadata.md)).

**Basilisk II's extension table.** It has been tested for years by Basilisk II users and covers the formats found on a share. Adopting its rule and order gives the same result as a widely used emulator ([MF-02](../notes/mf-02-extension-table.md)).

## Limits

- Read-only: neither the Finder Info nor the forks are written to the server yet. The complete round trip belongs to milestone M6.
- A folder's Finder Info, stored in `._folder`, is not read; only the first 512 bytes of a `._name` file are read.
- Line ends are not converted: a text file with LF line ends is shown on a single line in TeachText.
- A batch whose delay expires is abandoned; its files keep the type deduced from their extension.


## Notes

- [MF-01 · Subfolders and Macintosh metadata](../notes/mf-01-subfolders-and-metadata.md)
- [MF-02 · Extension table](../notes/mf-02-extension-table.md)
- [MF-03 · Streams without AAPL and the AppleDouble fallback](../notes/mf-03-streams-without-aapl-and-appledouble.md)
