/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Client SMB résident de MambaTrace (voir MambaSMB.h).
 */
#include <Events.h>
#include <Memory.h>

#include <errno.h>
#include <string.h>

#include "MambaArena.h"
#include "MambaNet.h"
#include "MambaSMB.h"
#include "mamba_socket.h"

#include <smb2/smb2.h>
#include <smb2/libsmb2.h>

static char *gStackTop;
static int gOnStack;
static struct smb2_context *gSmb;

/* long mamba_on_stack(long (*fn)(void *), void *arg, char *top) : appelle fn
 * sur la pile privée (sommet top), puis rétablit la pile de l'appelant. */
__asm__(
    "    .text\n"
    "    .globl mamba_on_stack\n"
    "mamba_on_stack:\n"
    "    move.l 4(%sp),%a0\n"              /* fn */
    "    move.l 8(%sp),%d0\n"              /* arg */
    "    move.l 12(%sp),%a1\n"             /* sommet de la pile privée */
    "    move.l %sp,-(%a1)\n"              /* ancienne pile, gardée sur la nouvelle */
    "    move.l %a1,%sp\n"
    "    move.l %d0,-(%sp)\n"
    "    jsr (%a0)\n"
    "    addq.l #4,%sp\n"
    "    move.l (%sp),%sp\n"               /* retour sur la pile de l'appelant */
    "    rts\n");
extern long mamba_on_stack(long (*fn)(void *), void *arg, char *top);

/* Appelle fn sur la pile privée, sauf si l'on y est déjà. La pile privée
 * est dans le system heap, sous la zone de l'application : le « stack
 * sniffer » de la VBL (VerticalRetraceMgr.a) y verrait une collision avec
 * le tas (dsStknHeap, constaté sous Snow). Comme le SCSI Manager 4.3 d'Apple
 * (HALc96Routines.a), on garde StkLowPt ($110), on le met à zéro pour
 * suspendre ce contrôle, puis on le rétablit. */
static long on_private_stack(long (*fn)(void *), void *arg)
{
    volatile long *stk_low_pt = (volatile long *)0x110;
    long r, saved;

    if (gOnStack)
        return fn(arg);
    gOnStack = 1;
    saved = *stk_low_pt;
    *stk_low_pt = 0;
    r = mamba_on_stack(fn, arg, gStackTop);
    *stk_low_pt = saved;
    gOnStack = 0;
    return r;
}

int mamba_smb_init(long arena, long stack)
{
    void *a = NewPtrSys(arena);
    char *s = NewPtrSys(stack);

    if (a == NULL || s == NULL || !mamba_arena_init(a, (size_t)arena))
        return 0;
    gStackTop = s + (stack & ~3L);
    return 1;
}

typedef struct SmbWait {
    volatile int done;
    int status;
    void *data;
} SmbWait;

static void smb_cb(struct smb2_context *smb2, int status, void *command_data, void *cb_data)
{
    SmbWait *w = (SmbWait *)cb_data;

    (void)smb2;
    w->status = status;
    w->data = command_data;
    w->done = 1;
}

/* Fait tourner libsmb2 jusqu'au rappel ou au délai : les événements prêts
 * viennent de l'état des opérations MacTCP, dont les routines de fin
 * continuent de tourner au niveau d'interruption. */
static int smb_pump(SmbWait *w, long ticks)
{
    unsigned long deadline = TickCount() + (unsigned long)ticks;

    while (!w->done && TickCount() < deadline) {
        short ready = mamba_socket_events(smb2_get_fd(gSmb), (short)smb2_which_events(gSmb));

        if (ready != 0 && smb2_service(gSmb, ready) < 0)
            return -EIO;
    }
    return w->done ? w->status : -ETIMEDOUT;
}

static long connect_body(void *arg)
{
    MambaConnect *c = (MambaConnect *)arg;
    SmbWait w;
    int st;

    if (gSmb != NULL)
        return -EISCONN;
    if ((gSmb = smb2_init_context()) == NULL)
        return -ENOMEM;
    smb2_set_user(gSmb, c->user);
    smb2_set_password(gSmb, c->password);
    smb2_set_security_mode(gSmb, SMB2_NEGOTIATE_SIGNING_ENABLED);
    smb2_set_version(gSmb, SMB2_VERSION_0210);
    memset(&w, 0, sizeof(w));
    st = smb2_connect_share_async(gSmb, c->server, c->share, c->user, smb_cb, &w);
    if (st == 0)
        st = smb_pump(&w, 60 * 60L);
    if (st != 0) {
        smb2_destroy_context(gSmb);
        gSmb = NULL;
    }
    return st;
}

short mamba_smb_connect(MambaConnect *c)
{
    long t0 = TickCount();

    if (gStackTop == NULL)
        return memFullErr;
    c->result = on_private_stack(connect_body, c);
    memset(c->password, 0, sizeof(c->password));
    c->ticks = TickCount() - t0;
    return c->result == 0 ? noErr : ioErr;
}
