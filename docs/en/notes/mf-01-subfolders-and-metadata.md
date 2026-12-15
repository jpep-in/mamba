# MF-01 · Subfolders and Macintosh metadata

[Français](../../fr/notes/mf-01-subfolders-and-metadata.md)

Experiment of the note [Where and when to run the SMB client](sm-01-smb-client-placement.md). Bench: Snow v1.5.0, Plus with 4 MB and SE/30 with 8 MB, System 6.0.8, witness Samba 4.19. Status: run in emulation.

Same day, same bench; 80 checks out of 80, on the Plus and on the SE/30.

- **WDCB**:
  - `OpenWD` outside the root goes through `SetupWDCB` (`_HFSDispatch` $0D), as on the RAM volume;
  - `CloseWD` clears the WDCB received in D1;
  - `GetVolInfo` returns the valence of the folder of the WDCB received in A3, now passed to MambaSMB;
  - the starting folder of a request comes from the WD refnum or the default WDCB.
  - Checked by MambaTest on `Dossier-200`: WDCB reuse, `GetWDInfo`, valence 200, `GetFInfo` relative to the WD, `CloseWD`.
- **Finder Info and resource fork**, following the representation of Samba `vfs_fruit` and of the macOS SMB client:
  - `AFP_AfpInfo` stream: 60 bytes, "AFP\0", version `$00000100`, written big-endian, then the Finder Info at offset 16;
  - `AFP_Resource` stream: the resource fork, whose size comes from the reply to the CREATE.
  - Each file costs two compound requests (CREATE, READ, CLOSE and CREATE, CLOSE), made when first needed.
  - Of the `fdFlags`, only invisible, bundle and name locked are kept: `fInited` and the position come from another Finder.
  - The witness `Avec-ressources`, without an extension, comes out as `TEXT`/`ttxt`. Its 333-byte resource fork is read by `OpenRF`, and **the `'STR '` 128 resource is read by the Resource Manager** (`OpenRFPerm`, `Get1Resource`).
  - In the real Finder, it has TeachText's document icon.
  - The witness Samba receives `fruit:resource = stream` and this file ([entrypoint.sh](../../../scripts/samba/entrypoint.sh)).
- **Pitfall observed**: in a compound request, libsmb2 does not necessarily read a READ's data into the buffer provided; `rep->data` always designates it.
- **Batches**:
  - the Finder opening a folder queries every file;
  - metadata is therefore read in batches of 8 files of the same folder, all the requests in flight together.
  - Two obstacles appeared, measured, then fixed:
    - **`SMB2_MAX_VECTORS`**: each `smb2_pdu` carries two arrays of 256 iovecs, about 6 KB on the 68000. One batch exhausted the libsmb2 block, 127 KB of 128. Patch [0002](https://github.com/jpep-in/mamba/blob/bf42907/patches/libsmb2/0002-max-vectors-configurable.patch) makes it configurable, and CMake sets it to 32. A Mamba chain uses about ten; the write loop of `socket.c` does not check this bound for a compound request.
      - Peak after connection: 65 → 51 KB.
      - Private stack used: 5.3 → 2.3 KB.
    - **One `TCPSend` at a time**: MacTCP sends from the caller's buffer and completes `TCPSend` only on acknowledgement. The adapter therefore accepted only one request per round trip. It now has a second 8 KB buffer, which accumulates during the send in progress ([socket_shim.c](../../../src/net/socket_shim.c)).
  - The `--pcap` capture then shows each batch leaving in a single burst of about 5 KB.
- **Cost**:
  - under Snow, about 0.75 s of real time per batch, attributable to the NAT: `Dossier-200` opens between 300 and 418 emulated seconds, against less than 25 s without metadata;
  - libsmb2 block peak: 98 KB of 128 (connection, two send buffers, one batch).
  - **To do**: the AAPL `readdirattr` extension of macOS and `vfs_fruit` would return the Finder Info in the reply to QUERY_DIRECTORY, in one request per folder. libsmb2 does not ask for it. A server without AAPL would keep the batches.
- **Transient failures observed**: a libsmb2 connection of MambaTest refused by the relay (ECONNREFUSED) just after the previous one closed, once on the SE/30; and the FSQueue check, already noted. Both succeeded on the next run.
- Delay exceeded during a batch: the batch is abandoned, and no other leaves until its replies have arrived. The files concerned keep the type from their extension.

## Revisions

| Date | Revision |
| --- | --- |
| 17 October 2026 | Written. |
| 18 October 2026 | Filed by topic as MF-01; links and file names updated. |
| 19 October 2026 | Bench memory corrected: the emulated SE/30 has 8 MB. |
| 3 November 2026 | Bench paths updated: `scripts/samba.sh`, `scripts/samba/`, `scripts/netatalk/`; the libsmb2 probe is cited through ST-02. |
| 15 December 2026 | Patch taken up by libsmb2 upstream and removed from the repository: link to its last version in the history ([SM-14](sm-14-libsmb2-7.md)). |
