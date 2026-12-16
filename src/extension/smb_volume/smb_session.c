/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * SMB session: the private stack libsmb2 runs on, the memory reserved for
 * it, the bounded pump of MacTCP and libsmb2, connection, disconnection and
 * connection loss.
 *
 * Connection loss: a transport error, or a request without an answer within
 * its delay, declares the connection lost. No request leaves afterwards, and
 * every operation that would need the network fails at once (ioErr) instead
 * of waiting for its delay; metadata already read is still served. A request
 * is never abandoned otherwise: wait contexts are static, so the late
 * callbacks libsmb2 makes when the context is destroyed never hit a reused
 * stack. No automatic reconnection: the password is wiped after connecting,
 * so the user unmounts and connects again.
 */
#include <Events.h>
#include <Files.h>
#include <Memory.h>

#include <errno.h>
#include <stdlib.h>
#include <string.h>

#include "../driver.h"
#include "block_allocator.h"
#include "smb_volume.h"
#include "smb_volume_internal.h"
#include "random_source.h"
#include "socket_shim.h"
#include "tcp_stream.h"

#include <smb2/libsmb2-share-enum.h>     /* after libsmb2.h, which it needs */

#define kStackFillPattern 0x4D4D4D4DUL /* pattern of the unused private stack */
/* User name of a guest login: with MAMBA_GUEST_LOGIN (CMake option, CH-07),
 * an empty user name asks for one; without it, the name goes as typed. */
#ifdef MAMBA_GUEST_LOGIN
#define login_user(u) ((u)[0] != 0 ? (u) : "guest")
#else
#define login_user(u) (u)
#endif

struct smb2_context *gSmb;
MambaSmbStats gStats;
int gConnectionLost;
static int gReleaseWanted;             /* block to release at the next accRun */
static char gShare[32];
static int gLogonRefused;              /* last connection: STATUS_LOGON_FAILURE */

/* Block and private stack: reserved at boot, released after a disconnect
 * (smb_volume_release_idle_memory), reserved again by the next connection.
 * Always in application context, never from the hook. */
static void *gBlock;
static long gBlockSize, gStackSize;
static char *gStackBase, *gStackTop;
static int gOnPrivateStack;

/* long mamba_on_stack(long (*fn)(void *), void *arg, char *top): calls fn on
 * the private stack (top of stack in top), then restores the caller's stack. */
__asm__(
    "    .text\n"
    "    .globl mamba_on_stack\n"
    "mamba_on_stack:\n"
    "    move.l 4(%sp),%a0\n"              /* fn */
    "    move.l 8(%sp),%d0\n"              /* arg */
    "    move.l 12(%sp),%a1\n"             /* top of the private stack */
    "    move.l %sp,-(%a1)\n"              /* old stack, kept on the new one */
    "    move.l %a1,%sp\n"
    "    move.l %d0,-(%sp)\n"
    "    jsr (%a0)\n"
    "    addq.l #4,%sp\n"
    "    move.l (%sp),%sp\n"               /* back on the caller's stack */
    "    rts\n");
extern long mamba_on_stack(long (*fn)(void *), void *arg, char *top);

/* Calls fn on the private stack, unless already on it. The private stack is
 * in the system heap, below the application zone: the VBL "stack sniffer"
 * (VerticalRetraceMgr.a) would see a collision with the heap there
 * (dsStknHeap, observed under Snow). Like Apple's SCSI Manager 4.3
 * (HALc96Routines.a), StkLowPt is saved, zeroed to suspend the check, then
 * restored. */
long smb_on_private_stack(long (*fn)(void *), void *arg)
{
    volatile long *stack_low = (volatile long *)kStkLowPt;
    long result, saved;

    if (gOnPrivateStack)
        return fn(arg);
    gOnPrivateStack = 1;
    saved = *stack_low;
    *stack_low = 0;
    result = mamba_on_stack(fn, arg, gStackTop);
    *stack_low = saved;
    gOnPrivateStack = 0;
    return result;
}

int smb_volume_reserve_memory(long block_size, long stack_size)
{
    void *block;
    char *stack;
    long i;

    gBlockSize = block_size;
    gStackSize = stack_size;
    block = NewPtrSys(block_size);
    stack = NewPtrSys(stack_size);
    if (block == NULL || stack == NULL || !mamba_block_init(block, (size_t)block_size)) {
        if (block != NULL)
            DisposePtr((Ptr)block);
        if (stack != NULL)
            DisposePtr((Ptr)stack);
        return 0;
    }
    gBlock = block;
    gStackBase = stack;
    gStackTop = stack + (stack_size & ~3L);
    for (i = 0; i < (stack_size & ~3L); i += 4)
        *(uint32_t *)(stack + i) = kStackFillPattern;
    gStats.stack_size = (uint32_t)(stack_size & ~3L);
    return 1;
}

int smb_volume_release_idle_memory(void)
{
    if (!gReleaseWanted || gSmb != NULL || gOnPrivateStack)
        return 0;
    if (gBlock != NULL && mamba_socket_forget()) {
        mamba_block_reset();
        DisposePtr((Ptr)gBlock);
        DisposePtr((Ptr)gStackBase);
        gBlock = NULL;
        gStackBase = gStackTop = NULL;
        gStats.releases++;
    }
    gReleaseWanted = 0;
    return 0;                                               /* no more time needed */
}

void smb_wait_callback(struct smb2_context *smb2, int status, void *data, void *wait)
{
    SmbWait *w = (SmbWait *)wait;

    (void)smb2;
    w->status = status;
    w->data = data;
    w->done = 1;
}

/* Runs libsmb2 until the callback or the delay: ready events come from the
 * state of the MacTCP calls, whose completion routines keep running at
 * interrupt level. */
int smb_pump(SmbWait *wait, long ticks)
{
    unsigned long deadline = TickCount() + (unsigned long)ticks;

    if (gConnectionLost)
        return -ENOTCONN;
    while (!wait->done && TickCount() < deadline) {
        short ready = mamba_socket_events(smb2_get_fd(gSmb), (short)smb2_which_events(gSmb));

        if (ready != 0 && smb2_service(gSmb, ready) < 0)
            break;
    }
    if (wait->done)
        return wait->status;
    gConnectionLost = 1;
    gStats.losses++;
    return -ENOTCONN;
}

const char *smb_share_name(void)
{
    return gShare;
}

static void remember_share(const char *share)
{
    size_t n = strlen(share);

    if (n >= sizeof(gShare))
        n = sizeof(gShare) - 1;
    memcpy(gShare, share, n);
    gShare[n] = 0;
}

/* Browsing session: opened on IPC$ by smb_volume_list_shares and kept for
 * the connect that follows, which then only connects the chosen share. */
static int gBrowsing;
static char gBrowseServer[32], gBrowseUser[32];

/* Server and user of the open session, and when it opened (Status
 * kMambaCsSession); the password is never kept. */
static char gSessionServer[32], gSessionUser[32];
static uint32_t gSessionOpened;
static MambaSession gSession;

static int same_text(const char *a, const char *b)
{
    return strcmp(a, b) == 0;
}

/* Reply signature check of libsmb2 (patch 0005): off only for a share the
 * user mounted with that choice, back on at the end of its session. */
extern int mamba_skip_reply_signatures;

static void set_reply_checks(int skip)
{
    mamba_skip_reply_signatures = skip;
    gStats.replies_unchecked = (int16_t)skip;
}

/* Ends a session that holds no volume, without asking for the block's
 * release: a connection follows. */
static void end_browsing(void)
{
    if (gSmb != NULL && gBrowsing) {
        static SmbWait wait;

        memset(&wait, 0, sizeof(wait));
        if (smb2_disconnect_share_async(gSmb, smb_wait_callback, &wait) == 0)
            smb_pump(&wait, 5 * 60L);
        smb2_destroy_context(gSmb);
        gSmb = NULL;
    }
    gBrowsing = 0;
    gConnectionLost = 0;
    set_reply_checks(0);
}

/* Negotiation, login and connection to share; on failure, records whether
 * the login was refused and the last MacTCP error, and destroys the
 * context. */
static int open_session(const MambaConnect *request, const char *share)
{
    static SmbWait wait;
    int status;

    gStats.net_error = 0;
    tcp_last_error();                                       /* cleared */
    gConnectionLost = 0;
    gAaplReadDirAttr = 0;                                   /* asked again of this server */
    smb2_set_random_provider(mamba_random_bytes);           /* none of its own here */
    if ((gSmb = smb2_init_context()) == NULL)
        return -ENOMEM;
    /* With MAMBA_GUEST_LOGIN, no user name is a guest login, as the
     * Chooser's "Guest" asks: the server maps the unknown "guest" with an
     * empty password to its guest account (Samba: map to guest = Bad User). */
    smb2_set_user(gSmb, login_user(request->user));
    smb2_set_password(gSmb, request->password);
    smb2_set_security_mode(gSmb, SMB2_NEGOTIATE_SIGNING_ENABLED);
    smb2_set_version(gSmb, SMB2_VERSION_0210);
    memset(&wait, 0, sizeof(wait));
    status = smb2_connect_share_async(gSmb, request->server, share,
                                      login_user(request->user),
                                      smb_wait_callback, &wait);
    if (status == 0)
        status = smb_pump(&wait, 60 * 60L);
    if (status == 0) {
        strcpy(gSessionServer, request->server);            /* both 32 bytes */
        strcpy(gSessionUser, request->user);
        gSessionOpened = lowmem_ticks();
    }
    if (status != 0) {
        /* -ECONNREFUSED also comes from a TCP open that failed: only the NT
         * status tells a refused login (docs/en/notes/sm-10). */
        gLogonRefused = (uint32_t)smb2_get_nterror(gSmb) == SMB2_STATUS_LOGON_FAILURE;
        gStats.net_error = tcp_last_error();
        smb2_destroy_context(gSmb);
        gSmb = NULL;
        gConnectionLost = 0;
    }
    return status;
}

/* Connects another share in the open session: TREE_CONNECT on
 * \\server\share, which becomes the tree of the requests that follow. */
static int switch_share(const char *server, const char *share)
{
    static SmbWait wait;
    struct smb2_tree_connect_request req;
    struct smb2_utf16 *path;
    struct smb2_pdu *pdu;
    char unc[100];
    size_t n = strcspn(server, ":");                        /* without the port */

    if (n + strlen(share) + 4 > sizeof(unc))
        return -ENAMETOOLONG;
    unc[0] = unc[1] = '\\';
    memcpy(unc + 2, server, n);
    unc[2 + n] = '\\';
    strcpy(unc + 3 + n, share);
    if ((path = smb2_utf8_to_utf16(unc)) == NULL)
        return -ENOMEM;
    memset(&req, 0, sizeof(req));
    req.path_length = (uint16_t)(2 * path->len);
    req.path = path->val;
    memset(&wait, 0, sizeof(wait));
    pdu = smb2_cmd_tree_connect_async(gSmb, &req, smb_wait_callback, &wait);
    free(path);                                             /* copied by the encoder */
    if (pdu == NULL)
        return -ENOMEM;
    smb2_queue_pdu(gSmb, pdu);
    if (smb_pump(&wait, 60 * 60L) != 0)
        return -EIO;
    gAaplReadDirAttr = 0;
    /* Raw command: the callback receives the NT status. */
    return wait.status == SMB2_STATUS_SUCCESS ? 0 : -ENOENT;
}

static long connect_on_private_stack(void *arg)
{
    MambaConnect *request = (MambaConnect *)arg;
    int skip = request->skip_reply_checks == kMambaSkipReplyChecks;
    int status;

    if (gSmb != NULL && !gBrowsing)
        return -EISCONN;
    remember_share(request->share);
    if (gBrowsing && same_text(request->server, gBrowseServer) &&
        same_text(request->user, gBrowseUser)) {
        status = switch_share(request->server, request->share);
        gBrowsing = 0;
        if (status != 0) {
            gBrowsing = 1;                                  /* the session is still usable */
            return status;
        }
        request->same_session = 1;
        set_reply_checks(skip);
        return 0;
    }
    end_browsing();
    status = open_session(request, request->share);
    if (status == 0)
        set_reply_checks(skip);
    return status;
}

typedef struct ListArgs {
    MambaConnect *request;
    MambaShareList *list;
} ListArgs;

static void fill_share_list(const struct smb2_share_enum_reply *rep, MambaShareList *list)
{
    uint32_t i;

    list->count = list->total = 0;
    for (i = 0; i < rep->entries_read; i++) {
        const struct smb2_share_info_1 *info = &rep->share_info.info_1[i];
        size_t n = info->netname != NULL ? strlen(info->netname) : 0;
        MambaShareEntry *e;

        if ((info->type & 3) != SMB2_SHARE_TYPE_DISKTREE ||
            (info->type & SMB2_SHARE_TYPE_HIDDEN) != 0 || n == 0 ||
            info->netname[n - 1] == '$')                    /* administrative shares */
            continue;
        list->total++;
        if (list->count >= kMambaMaxShares || n >= sizeof(e->name))
            continue;
        e = &list->shares[list->count++];
        memcpy(e->name, info->netname, n + 1);
        mac_name_from_utf8(info->netname, e->mac_name);
        if (e->mac_name[0] > 31)
            e->mac_name[0] = 31;
    }
}

static long list_on_private_stack(void *arg)
{
    ListArgs *a = (ListArgs *)arg;
    static SmbWait wait;
    int status;

    if (gSmb != NULL && !gBrowsing)
        return -EISCONN;
    end_browsing();
    if ((status = open_session(a->request, "IPC$")) != 0)
        return status;
    gBrowsing = 1;
    strcpy(gBrowseServer, a->request->server);
    strcpy(gBrowseUser, a->request->user);
    memset(&wait, 0, sizeof(wait));
    status = smb2_share_enum_async(gSmb, SMB2_SHARE_INFO_1, smb_wait_callback, &wait);
    if (status == 0)
        status = smb_pump(&wait, 60 * 60L);
    if (wait.data != NULL) {
        if (status == 0)
            fill_share_list((const struct smb2_share_enum_reply *)wait.data, a->list);
        smb2_free_data(gSmb, wait.data);
    }
    if (status != 0)
        end_browsing();
    return status;
}

static long close_on_private_stack(void *arg)
{
    (void)arg;
    end_browsing();
    return 0;
}

/* Room kept in the system heap for MacTCP's first opening, released just
 * before it. Measured: on the SE/30, MacTCP takes about 18 KB of system
 * heap when first opened, 2 KB on the Plus; by the time the Chooser
 * connects, the Finder and the Chooser have used that room, and the opening
 * failed with memFullErr (docs/en/notes/ch-02-chooser-connection.md). */
enum { kMacTCPReserve = 24 * 1024L };
static Ptr gMacTCPReserve;

void smb_volume_reserve_mactcp(void)
{
    gMacTCPReserve = NewPtrSys(kMacTCPReserve);
}

/* Opens MacTCP in application context, where the Memory Manager may be
 * called, giving it the room kept since startup. */
void smb_volume_open_mactcp(void)
{
    if (gMacTCPReserve != NULL) {
        DisposePtr(gMacTCPReserve);
        gMacTCPReserve = NULL;
    }
    tcp_open_driver();
}

short smb_volume_connect(MambaConnect *request)
{
    long start = TickCount();

    if (gBlock == NULL && !smb_volume_reserve_memory(gBlockSize, gStackSize)) {
        memset(request->password, 0, sizeof(request->password));
        return memFullErr;                                  /* system heap too full */
    }
    gReleaseWanted = 0;
    gLogonRefused = 0;
    smb_volume_open_mactcp();
    request->result = smb_on_private_stack(connect_on_private_stack, request);
    memset(request->password, 0, sizeof(request->password));
    if (request->result == 0 && smb_volume_drive() != 0) {
        /* Mount: MountVol on our drive, served by the hook. */
        ParamBlockRec pb;

        memset(&pb, 0, sizeof(pb));
        pb.volumeParam.ioVRefNum = smb_volume_drive();
        request->mount = PBMountVol(&pb);
    }
    request->ticks = TickCount() - start;
    if (request->result == 0)
        return noErr;
    return gLogonRefused ? kUserNotAuthErr : ioErr;
}

short smb_volume_list_shares(MambaConnect *request, MambaShareList *list)
{
    ListArgs args;
    long start = TickCount();

    memset(list, 0, sizeof(*list));
    if (gBlock == NULL && !smb_volume_reserve_memory(gBlockSize, gStackSize)) {
        memset(request->password, 0, sizeof(request->password));
        return memFullErr;
    }
    gReleaseWanted = 0;
    gLogonRefused = 0;
    smb_volume_open_mactcp();
    args.request = request;
    args.list = list;
    request->result = smb_on_private_stack(list_on_private_stack, &args);
    memset(request->password, 0, sizeof(request->password));
    request->ticks = TickCount() - start;
    if (request->result == 0)
        return noErr;
    if (gSmb == NULL) {                                     /* nothing left open */
        gReleaseWanted = 1;
        driver_request_periodic_time(1);
    }
    return gLogonRefused ? kUserNotAuthErr : ioErr;
}

short smb_volume_close_session(void)
{
    if (!gBrowsing)
        return noErr;
    smb_on_private_stack(close_on_private_stack, NULL);
    gReleaseWanted = 1;
    driver_request_periodic_time(1);
    return noErr;
}

/* Disconnect on unmount, in the hook: end the session if the connection is
 * still alive (short delay), then destroy the libsmb2 context, which closes
 * the socket and releases the MacTCP stream. The block, now empty, and the
 * private stack go back to the system heap later, in application context
 * (accRun): never a Memory Manager call in the hook. */
void smb_disconnect(void)
{
    if (gSmb == NULL)
        return;
    if (!gConnectionLost) {
        static SmbWait wait;
        uint32_t losses = gStats.losses;

        memset(&wait, 0, sizeof(wait));
        if (smb2_disconnect_share_async(gSmb, smb_wait_callback, &wait) == 0)
            smb_pump(&wait, 5 * 60L);                       /* -EIO: Samba closes first */
        gStats.losses = losses;                             /* end of session, not a loss */
    }
    smb2_destroy_context(gSmb);
    gSmb = NULL;
    gConnectionLost = 0;
    set_reply_checks(0);
    gReleaseWanted = 1;
    driver_request_periodic_time(1);
}

const MambaSmbStats *smb_volume_stats(void)
{
    const uint32_t *p = (const uint32_t *)gStackBase;
    const MambaBlockStats *block = mamba_block_stats();

    if (gStackBase != NULL) {
        while ((char *)p < gStackTop && *p == kStackFillPattern)
            p++;
        gStats.stack_used = (uint32_t)(gStackTop - (char *)p);
    }
    gStats.block_peak = (uint32_t)block->peak;
    gStats.block_size = (uint32_t)block->size;
    gStats.block_used = (uint32_t)block->used;
    gStats.reserved = gBlock != NULL ? (uint32_t)(gBlockSize + gStackSize) : 0;
    gStats.connected = gSmb != NULL && !gConnectionLost;
    gStats.aapl = gAaplReadDirAttr;
    return &gStats;
}

const MambaSession *smb_volume_session(void)
{
    memset(&gSession, 0, sizeof(gSession));
    if (gSmb != NULL) {
        gSession.state = gBrowsing ? kMambaSessionListing : kMambaSessionMounted;
        gSession.dialect = smb2_get_dialect(gSmb);
        strcpy(gSession.server, gSessionServer);
        strcpy(gSession.share, gBrowsing ? "IPC$" : gShare);
        strcpy(gSession.user, gSessionUser);
        gSession.opened = gSessionOpened;
    }
    gSession.last = *smb_files_last_transfer();
    return &gSession;
}

void smb_volume_reset_stats(void)
{
    gStats.calls = 0;
    gStats.requests = 0;
    gStats.bytes = 0;
    gStats.cached = 0;
    gStats.mangled = 0;
    gStats.overflows = 0;
    gStats.finder_infos = 0;
    gStats.evictions = 0;
    gStats.evicted = 0;
    gStats.id_collisions = 0;
    gStats.lazy_valences = 0;
    gStats.max_ticks = 0;
    gStats.losses = 0;
    gStats.releases = 0;
    gStats.net_error = 0;
    smb_files_reset_transfer();
}
