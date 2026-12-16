/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-2.0-or-later
 *
 * Unlike the rest of Mamba (GPL-3.0-or-later), this header is under
 * GPL-2.0-or-later (LICENSE-GPL-2.0), so that GPL-2.0-only programs, such
 * as the Clarice command in src/clarice, can drive the .Mamba driver.
 *
 * Public interface of the .Mamba driver, shared by the extension and
 * MambaTest: Control and Status codes, the connection request, the SMB
 * client statistics and the call trace log. The trace log address is
 * returned by Status kMambaCsTraceLog (csParam, one long) and also stored in
 * the long just before the hook entry (ToExtFS - 4) for the host.
 * vcbFndrInfo belongs to the Finder, which writes it with SetVolInfo.
 * Mamba drives are recognised by dQFSID = kMambaFSID.
 */
#ifndef MAMBA_API_H
#define MAMBA_API_H

#include <stdint.h>

#define kMambaTraceMagic 0x4D425452L /* 'MBTR' */
/* Trace log: 400 entries for diagnostics, 32 in the production profile
 * (MAMBA_PRODUCTION); the actual capacity is in the header (capacity). */
#ifdef MAMBA_PRODUCTION
#define kMambaTraceMax 32
#else
#define kMambaTraceMax 400
#endif
#define kMambaFSID 0x4D4D /* 'MM', dQFSID and vcbFSID */

/* Control: uninstall (volumes unmounted). On return csParam[0] is 1 if the
 * hook was removed (old value restored in ToExtFS), 0 if another hook is
 * chained above: Mamba then stays in the chain and passes every request on.
 * The code stays resident in both cases. Afterwards, connecting and listing
 * shares return nsDrvErr (-56): Mamba's drive has left the drive queue. */
#define kMambaCsUninstall 128

/* Control: connect to an SMB share. csParam holds the address of a
 * MambaConnect; the result (0 or a negative libsmb2 errno) is returned in
 * result. The password is wiped from the structure. The call returns noErr,
 * afpUserNotAuth (-5023) if the server refused the login
 * (STATUS_LOGON_FAILURE), or another error, ioErr for a failed connection. */
#define kMambaCsConnect 129

typedef struct MambaConnect {
    char server[32];   /* "a.b.c.d:port" */
    char share[32];
    char user[32];
    char password[64];
    int32_t result;
    int32_t ticks;     /* connection and mount duration */
    int16_t mount;     /* result of the SMB volume MountVol */
    int16_t same_session; /* 1: share connected in the session of kMambaCsListShares */
    /* kMambaSkipReplyChecks: once the share is connected, the signatures of
     * the server's replies are not checked (faster reading, trusted network
     * only); any other value keeps them checked. A magic value, so that a
     * request from an older Chooser never turns the check off. */
    uint32_t skip_reply_checks;
} MambaConnect;

#define kMambaSkipReplyChecks 0x4E6F436BUL      /* 'NoCk' */

/* Control: open a session on the server's IPC$ share and list its disk
 * shares. csParam holds the address of a MambaConnect (share ignored, same
 * results as kMambaCsConnect) then that of a MambaShareList. The session
 * stays open: a kMambaCsConnect for the same server and user then only
 * connects the chosen share, without a second login. */
#define kMambaCsListShares 130

/* Control: close the session left open by kMambaCsListShares, when no
 * share is chosen. */
#define kMambaCsCloseSession 131

enum { kMambaMaxShares = 24 };

typedef struct MambaShareEntry {
    char name[64];              /* name on the server, UTF-8 */
    unsigned char mac_name[32]; /* Pascal string, MacRoman (mac_names.h) */
} MambaShareEntry;

typedef struct MambaShareList {
    int16_t count;              /* entries filled */
    int16_t total;              /* disk shares reported by the server */
    MambaShareEntry shares[kMambaMaxShares];
} MambaShareList;

/* Control: look for SMB servers (docs/en/notes/ch-04): an mDNS question
 * (_smb._tcp, port 5353) and a NetBIOS node status (port 137) to each
 * address of the subnet, or to the targets given. csParam holds the
 * address of a MambaDiscovery. Application context; blocks for the time
 * of the questions and listen_ticks after. */
#define kMambaCsDiscover 132

enum { kMambaMaxTargets = 8, kMambaMaxFound = 16 };

typedef struct MambaTarget {
    uint32_t address;
    uint16_t port;
    uint8_t is_mdns;            /* 1: mDNS question, 0: NetBIOS node status */
    uint8_t reserved;
} MambaTarget;

typedef struct MambaFoundServer {
    uint32_t address;
    uint16_t port;              /* SMB port */
    uint8_t found_by;           /* 1 mDNS, 2 NetBIOS, 3 both */
    uint8_t reserved;
    unsigned char mac_name[32]; /* Pascal string, MacRoman */
    char host[64];              /* "name.local", empty for NetBIOS */
} MambaFoundServer;

typedef struct MambaDiscovery {
    int16_t target_count;       /* 0: the whole subnet (at most a /24) */
    int16_t listen_ticks;       /* time left to the answers, 0: 2 seconds */
    MambaTarget targets[kMambaMaxTargets];
    int16_t result;             /* servers found, or a negative MacTCP error */
    int16_t count;
    int32_t ticks;              /* duration of the search */
    int16_t sent, reads, datagrams, parsed, last_error; /* bench counters */
    uint16_t local_port;
    MambaFoundServer servers[kMambaMaxFound];
} MambaDiscovery;

/* Status: csParam receives the trace log address. */
#define kMambaCsTraceLog 128

/* Status: csParam receives the address of the SMB client statistics,
 * refreshed by the call (stack high-water mark, block usage). */
#define kMambaCsSmbStats 129

typedef struct MambaSmbStats {
    uint32_t calls;       /* File Manager requests served */
    uint32_t requests;    /* SMB requests */
    uint32_t bytes;       /* bytes received from the server */
    uint32_t cached;      /* bytes served by read-ahead */
    uint32_t mangled;     /* names shortened with '#' and the ID (mac_names.h) */
    uint32_t overflows;   /* directory listings refused, table full */
    uint32_t finder_infos; /* Finder Info kept (AFP_AfpInfo or AAPL) */
    int32_t aapl;         /* 1 AAPL readdirattr, -1 refused, 0 not tried */
    uint32_t evictions;   /* node table evictions */
    uint32_t evicted;     /* file nodes forgotten */
    uint32_t id_collisions; /* derived IDs already taken */
    uint32_t lazy_valences; /* subfolders enumerated without being listed */
    uint32_t max_ticks;   /* longest request served in the hook */
    uint32_t stack_used;  /* private stack bytes touched */
    uint32_t stack_size;
    uint32_t block_peak;  /* libsmb2 block */
    uint32_t block_size;
    uint32_t block_used;  /* in use at the time of the call */
    uint32_t reserved;    /* block and private stack reserved, 0 once released */
    int32_t connected;    /* SMB session alive */
    uint32_t losses;      /* connections declared lost */
    uint32_t releases;    /* block released to the system heap */
    int32_t net_error;    /* last MacTCP error of the last failed connection, 0 if none */
    int16_t replies_unchecked; /* 1: reply signatures not checked for the mounted share */
} MambaSmbStats;

/* Status: csParam receives the address of the extension's version, copied
 * at boot from the 'vers' 1 resource of the Mamba file, the one "Get Info"
 * shows. An older Mamba answers statusErr. */
#define kMambaCsVersion 130

typedef struct MambaVersion {
    uint8_t major;              /* BCD, as in 'vers' (Inside Macintosh, File Manager) */
    uint8_t minor_bugfix;       /* BCD: minor in the high nibble, bug fix in the low */
    uint8_t stage;              /* $20 development, $40 alpha, $60 beta, $80 final */
    uint8_t non_release;        /* BCD */
    int16_t region;
    unsigned char short_version[32]; /* Pascal string, "0.7.1d2" */
    unsigned char long_version[80];  /* Pascal string, "0.7.1d2 (ec5a6a5), © 2026 ..."; truncated */
} MambaVersion;

/* Control: reset the counters of MambaSmbStats and the last transfer, to
 * measure one operation. Peaks of the libsmb2 block and of the private
 * stack, state and configuration fields are kept. */
#define kMambaCsResetStats 133

/* Control: empty the trace log; its other fields are kept. */
#define kMambaCsClearTrace 134

/* Status: csParam receives the address of a MambaSession, the SMB session
 * and the last file read on the SMB volume. An older Mamba answers
 * statusErr. */
#define kMambaCsSession 131

/* Last fork read on the SMB volume, recorded when it closes, if bytes were
 * read: from Open to Close (ticks), and inside Mamba's reads only
 * (read_ticks), which leaves out the time the application spends between
 * two reads, such as writing a copy to another disk. Ticks are 1/60 s. */
typedef struct MambaTransfer {
    unsigned char name[32];     /* Pascal string, MacRoman; empty: none yet */
    uint32_t bytes;             /* bytes given to the application */
    uint32_t ticks;             /* Open to Close */
    uint32_t read_ticks;        /* inside Mamba's Read calls */
    uint8_t resource_fork;      /* 1: resource fork */
    uint8_t reserved[3];
} MambaTransfer;

enum { kMambaSessionNone = 0, kMambaSessionListing = 1, kMambaSessionMounted = 2 };

typedef struct MambaSession {
    int16_t state;              /* kMambaSessionNone, Listing or Mounted */
    uint16_t dialect;           /* negotiated, 0x0210 for SMB 2.1; 0 without a session */
    char server[32];            /* "a.b.c.d:port", as connected */
    char share[32];             /* UTF-8; "IPC$" while listing shares */
    char user[32];              /* empty: guest */
    uint32_t opened;            /* Ticks when the session was opened */
    MambaTransfer last;         /* kept after the session ends */
} MambaSession;

typedef struct MambaTraceEntry {
    uint16_t seq;
    int16_t trap;     /* ioTrap of the parameter block */
    int32_t d0;       /* D0 on hook entry */
    int32_t ret;      /* return address in the File Manager */
    int32_t pb;       /* parameter block address (A0) */
    int16_t qtype;
    int16_t ioresult;
    int16_t vref;     /* ioVRefNum */
    int16_t refnum;   /* ioRefNum (offset 24) */
    int16_t answer;   /* answer: result, or 1 if passed on */
    char name[16];    /* ioNamePtr, truncated */
} MambaTraceEntry;

typedef struct MambaTraceLog {
    int32_t magic;
    int32_t old_hook; /* ToExtFS found at boot */
    int16_t count;
    int16_t lost;     /* entries overwritten: the log is circular and keeps the
                         kMambaTraceMax most recent, entry n at (n % max) */
    int16_t drive;    /* RAM volume drive (dQFSID 'MM') */
    int16_t boot_mount; /* result of the MountVol done at boot */
    int16_t driver;   /* .Mamba driver refnum, 0 if missing */
    int16_t deferred; /* deferred CmdDone (Async calls) */
    int16_t released; /* waits with the parameter block taken off the queue */
    int16_t queued;   /* wake-ups with a busy File Manager: PB put in FSQueue */
    int32_t alloc_blocks; /* addresses for the host: allocation blocks of the forks, */
    int32_t nodes;    /* node table (RamNode), */
    int32_t next;     /* block chaining (one int16_t per block) */
    int16_t smb_ready; /* SMB client block and private stack reserved */
    int16_t capacity; /* trace entries (kMambaTraceMax of the extension) */
    int16_t memory_volume; /* RAM volume present (diagnostic profile) */
    MambaTraceEntry entries[kMambaTraceMax];
} MambaTraceLog;

/* Witness file served at the root of the RAM volume: same pattern as the
 * witness of the Samba in scripts/samba, deterministic content. */
#define kMambaWitnessName "Lisez-moi"
#define kMambaWitnessSize 2000L
#define kMambaWitnessDate 3874996800UL /* 2026-10-16 12:00, seconds since 1904 */

/* Tree: "Dossier" holds a 31-byte name, the HFS limit, and "Sous-dossier",
 * which holds "Gros fichier" (8 MB, more than the memory of a Plus), whose
 * content is computed from the position. */
#define kMambaLongName "Nom long de trente-et-un octets"
#define kMambaBigSize (8L * 1024 * 1024)

static inline unsigned char mamba_big_byte(long i)
{
    return (unsigned char)(i ^ (i >> 8) ^ (i >> 16));
}

static inline unsigned char mamba_witness_byte(long i)
{
    static const char pattern[] = "Mamba temoin 0123456789abcdef\n";
    return (unsigned char)pattern[i % (long)(sizeof(pattern) - 1)];
}

#endif
