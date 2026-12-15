# SMB volume

[Français](../../fr/how-it-works/smb-volume.md)

The SMB volume presents a modern file share through the structures the System 6 File Manager expects: 32-bit folder and file numbers, MacRoman names of at most 31 bytes, a catalog walked by index. This page describes the SMB session, the node table that stands in for the catalog, folder listing, reading, and the behaviour when the connection is lost.

## Macintosh concepts

**HFS catalog.** On an HFS volume, every file and folder carries a unique number, the CNID. The root folder is number 2 and its parent number 1. A folder is designated by its dirID, which is its CNID; a file is designated by its parent folder and its name. Applications, the Finder and Standard File keep dirIDs from one call to the next: a number must therefore stay stable as long as the volume is mounted.

**Valence.** A folder's valence is the number of items it contains. The File Manager returns it in `GetCatInfo` (`ioDrNmFls`) and the Finder displays it; HFS keeps it up to date in the catalog without walking the folder.

**Names.** An HFS name is at most 31 bytes long, in MacRoman. The `:` character separates the elements of a pathname and cannot appear in a name. Comparisons ignore case but respect accents.

**Size limits.** A VCB's block counters are 16-bit integers, and file sizes are signed 32-bit integers.

## Mamba's design

The sources are in [src/extension/smb_volume/](../../../src/extension/smb_volume).

### Session

The session is opened by `Control` 129 of the driver (see [`.Mamba` driver](driver.md)), in SMB dialect 2.1, with NTLMSSP authentication and signing possible but not required. The whole session, NTLM hashing included, runs on the private stack (see [Memory](memory.md)). Each File Manager request waits at most 15 seconds for its reply: this delay lets a 16 KB reply through on a slow link, such as MacIP over LocalTalk.

A refused TCP open and a refused authentication both give `ECONNREFUSED` in libsmb2. Mamba therefore reads the NT status of the failure: `STATUS_LOGON_FAILURE` becomes `afpUserNotAuth`, any other cause `ioErr` ([SM-10](../notes/sm-10-intermittent-connection-refusal.md)).

### Node table

The catalog is a table of 512 nodes reserved in the extension's BSS. Each node carries its Macintosh number, its parent's, its MacRoman name, its size, its date and, once read, its Macintosh metadata.

- **Stable numbers.** A number is derived from the 64-bit file identifier given by the server. Samba returns zero identifiers to a client that negotiates the AAPL extension; the number is then a 32-bit FNV-1a hash of the parent dirID and the server-side name, stable from one listing to the next as long as the file is not renamed. A collision is resolved by a fallback numbering above `$40000000`, and counted.
- **Index.** A hash table of 256 chains finds a node by its number without walking the table.
- **Names.** The server's UTF-8 names are converted to MacRoman by [mac_names.c](../../../src/extension/mac_names.c): decomposed accents (NFD) are recomposed, U+F022, the form in which a server transmits `:`, becomes `/`, and a character absent from MacRoman becomes `?`. A name that lost characters, exceeds 31 bytes or equals another item's in the folder, case ignored, receives `#` and the file's identifier before its extension: `Un nom de fichier v#DF748D9.txt`. No file is hidden. The UTF-8 name is kept, in the libsmb2 block, when it differs from the Macintosh name, and is used for requests to the server.
- **Enumeration.** The Finder asks for items 1, 2, 3… of the same folder. A cursor resumes after the last item served, which makes enumeration linear.

### Listing a folder

A folder is listed on demand, through libsmb2's low-level API: a CREATE request, then QUERY_DIRECTORY requests whose replies, each of at most 16 KB, are decoded directly into the table, then CLOSE. A complete list is never kept in memory.

The connection's first CREATE offers the server the AAPL `readdirattr` extension. If the server accepts it, each listing entry also brings the Finder Info and the resource fork size: a single listing is enough, as with the HFS catalog (see [Macintosh files](macintosh-files.md)).

**Lazy valences.** SMB does not give the number of items in a folder without listing it. A subfolder never read therefore returns a zero valence in its parent's enumeration; it is listed only when designated directly, for instance when the Finder opens its window.

### Eviction

When the table is full, the files of the least recently listed folder are forgotten; that folder will be read again on demand. Never evicted: folders, whose dirIDs may be held in WDCBs, Finder windows or Standard File; open files; the Desktop; the folder being listed. On rereading, the nodes kept are recognised and keep their number.

### Reading

`Open` opens the file on the server and fills the FCB provided by the File Manager; at most eight files can be open at the same time. A 32 KB read-ahead buffer, taken from the libsmb2 block on first use, is shared by the open files: a shorter read fills it from its position. A longer read goes straight into the caller's buffer, in READs of at most 60 KB, up to four sent together.

### Connection loss and unmounting

A transport error, or a request without a reply within its delay, declares the connection lost. No request is sent afterwards: any operation that would need the network returns `ioErr` at once, while the information already read is still served. The volume can always be unmounted. Unmounting ends the session, destroys the libsmb2 context, which closes the MacTCP stream, and requests the release of the block and the stack.

## Choices

**A bounded table with eviction.** A fixed table, reserved at startup, bounds the catalog's memory whatever the size of the share; eviction allows walking folders larger than the table. Test: 609 entries for 512 nodes, an open file stays readable and the numbers stay stable ([SM-05](../notes/sm-05-node-eviction.md)). To be reconsidered if folders of more than 512 files must be displayed in full.

**Chunked listing.** `smb2_opendir` asks for 64 KB replies and keeps the whole folder in memory: listing a folder of 200 entries occupied nearly all of the libsmb2 block. Chunked listing markedly reduces this peak, whose measurement is given in the [Memory](memory.md) page, and lets the node table bound the size of a folder ([SM-04](../notes/sm-04-chunked-listing-and-read-ahead.md)).

**AAPL `readdirattr`.** Without this extension, the Finder opening a folder costs two requests per file. With it, the number of requests of a test series goes from 40 to 18 and opening a folder of 200 files no longer causes any traffic ([FN-03](../notes/fn-03-folder-opening-performance.md)).

**32 KB read-ahead.** Applications often read in 4 KB blocks. A 16 KB read-ahead brought the read of a 64 KB file from 4,180 down to 1,483 ticks on the Plus ([SM-04](../notes/sm-04-chunked-listing-and-read-ahead.md)); 32 KB bring it further from 955 down to 682 ticks on the SE/30 under Snow. A larger size would not fit the production block ([SM-11](../notes/sm-11-read-throughput.md)).

**Refused folder reported on the folder itself.** The Finder takes an error during a folder's enumeration as the end of its list. A folder the server refuses to list therefore returns `afpAccessDenied` as soon as it is designated to be opened, and the Finder shows its access alert instead of an empty window ([SM-12](../notes/sm-12-denied-folders.md)).

**SHA-256 in assembly.** With a server that requires signing, such as macOS file sharing, libsmb2 checks the HMAC-SHA256 of every reply, READ data included. In C, that computation capped reading on the SE/30 at the throughput measured on hardware. The compression of one block is written in 68000 assembly and the input goes by whole blocks; the check is kept ([SM-11](../notes/sm-11-read-throughput.md)).

**Reply check, can be turned off per mount.** By default, every signed reply is checked. The Chooser lets the user stop checking the replies of one mount, at their explicit request, to read faster on a trusted network; the choice is never saved and ends with the session ([SM-13](../notes/sm-13-unchecked-replies.md)).

**READs sent together.** On the real SE/30, Mamba read about four times slower than Fetch: each READ waited for the end of the previous one and paid its own latency. A long read, like the Finder's during a copy, now leaves as several READs sent together. The gain on hardware remains to be measured ([SM-11](../notes/sm-11-read-throughput.md)).

**Shortened rather than hidden names.** Hiding a file whose name does not fit HFS made it unreachable from the Macintosh. The `#` suffix followed by the identifier takes Netatalk's format for its AFP 2 clients; since Mamba's identifiers are stable and unique, the shortened name stays the same from one listing to the next and is never confused with another ([SM-08](../notes/sm-08-mac-names.md)). To be reconsidered with writing: a name typed on the Macintosh will have to be translated the other way.

**No automatic reconnection.** The password is wiped after connecting; it is therefore kept nowhere in memory. After a loss, the user unmounts and connects again ([SM-06](../notes/sm-06-disconnection-and-network-loss.md)).

## Limits

- Read-only: any modification returns `wPrErr`.
- Mamba does not enforce message signing. Enforcing it will require calling `smb2_set_sign()`: announcing `SIGNING_REQUIRED` through `smb2_set_security_mode` does not make libsmb2 sign ([libsmb2 probe](../notes/st-02-libsmb2-probe.md)). When the server requires it, as the macOS one does, libsmb2 signs every request ([SM-09](../notes/sm-09-macos-file-sharing.md)).
- Servers tried: Samba with `vfs_fruit`, with named streams only and without named streams, and macOS file sharing. The latter accepts NTLMv2 only for a Standard account ticked for Windows sharing ([SM-09](../notes/sm-09-macos-file-sharing.md)). A NAS remains to be tried.
- NTLMv2 authentication takes the timestamp of the server's challenge (libsmb2 since revision `42ae6b4`, which took up Mamba's patch 0003), because a Macintosh clock holds local time or is wrong. A server that does not send that timestamp would receive the Macintosh clock's.
- The Macintosh has no random generator. The NTLMv2 client challenge and the client GUID come from [random_source.c](../../../src/smb2port/random_source.c): the SHA-256 of a pool fed by Ticks, Time, the mouse position, the counters of the VIA timers and the time of each receive. It is a best-effort generator, not a cryptographic one; the signing key does not depend on it, as Mamba does not negotiate NTLMSSP's session key exchange ([SM-14](../notes/sm-14-libsmb2-7.md)).
- Since libsmb2 7, when the server requires signing, SESSION_SETUP announces `SIGNING_REQUIRED` too. A guest session on such a server has not been tried ([CH-07](../notes/ch-07-guest-login.md)).
- Only the combining accents that give a MacRoman letter are recomposed. For two colliding names, which one receives the suffix depends on the listing order.
- The volume's capacity (32 MB, no free space) is fixed and does not reflect the server; a file size above 2 GB is reduced to `$7FFFFFFF`.
- A request blocks the File Manager for its duration (see [Asynchronous calls](asynchronous-calls.md)).


## Notes

- [SM-01 · Where and when to run the SMB client](../notes/sm-01-smb-client-placement.md)
- [SM-02 · Resident SMB client](../notes/sm-02-resident-client.md)
- [SM-03 · SMB volume](../notes/sm-03-smb-volume.md)
- [SM-04 · Chunked listing and read-ahead](../notes/sm-04-chunked-listing-and-read-ahead.md)
- [SM-05 · Node table eviction](../notes/sm-05-node-eviction.md)
- [SM-06 · Disconnection, release of the libsmb2 block and network loss](../notes/sm-06-disconnection-and-network-loss.md)
- [SM-07 · Server discovery through NBNS](../notes/sm-07-nbns-discovery-proposal.md)
- [SM-08 · Macintosh names of the server's files](../notes/sm-08-mac-names.md)
- [SM-09 · macOS file sharing](../notes/sm-09-macos-file-sharing.md)
- [SM-10 · Intermittent connection refusal on the Plus](../notes/sm-10-intermittent-connection-refusal.md)
- [SM-11 · Read throughput](../notes/sm-11-read-throughput.md)
- [SM-12 · Folders refused by the server](../notes/sm-12-denied-folders.md)
- [SM-13 · Unchecked replies, at the user's choice](../notes/sm-13-unchecked-replies.md)
- [SM-14 · Moving to libsmb2 7](../notes/sm-14-libsmb2-7.md)
- [NT-02 · libsmb2 on MacTCP: first SMB session](../notes/nt-02-libsmb2-on-mactcp.md)
- [MF-01 · Subfolders and Macintosh metadata](../notes/mf-01-subfolders-and-metadata.md)
