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
#include <string.h>

#include "../driver.h"
#include "block_allocator.h"
#include "smb_volume.h"
#include "smb_volume_internal.h"
#include "socket_shim.h"
#include "tcp_stream.h"

#define kStackFillPattern 0x4D4D4D4DUL /* pattern of the unused private stack */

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

static long connect_on_private_stack(void *arg)
{
    MambaConnect *request = (MambaConnect *)arg;
    static SmbWait wait;
    int status;

    if (gSmb != NULL)
        return -EISCONN;
    gStats.net_error = 0;
    tcp_last_error();                                       /* cleared */
    gConnectionLost = 0;
    gAaplReadDirAttr = 0;                                   /* asked again of this server */
    if ((gSmb = smb2_init_context()) == NULL)
        return -ENOMEM;
    smb2_set_user(gSmb, request->user);
    smb2_set_password(gSmb, request->password);
    smb2_set_security_mode(gSmb, SMB2_NEGOTIATE_SIGNING_ENABLED);
    smb2_set_version(gSmb, SMB2_VERSION_0210);
    remember_share(request->share);
    memset(&wait, 0, sizeof(wait));
    status = smb2_connect_share_async(gSmb, request->server, request->share, request->user,
                                      smb_wait_callback, &wait);
    if (status == 0)
        status = smb_pump(&wait, 60 * 60L);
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
static void open_mactcp(void)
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
    open_mactcp();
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
