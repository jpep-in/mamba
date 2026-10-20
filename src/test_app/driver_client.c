/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include <Devices.h>

#include <stdio.h>
#include <string.h>

#include "driver_client.h"
#include "mac_lowmem.h"
#include "system_files.h"
#include "test_report.h"

static OSErr open_mamba_driver(short *ref) { return OpenDriver("\p.Mamba", ref); }

/* Status call whose csParam returns one pointer. */
static const void *status_pointer(short code)
{
    CntrlParam cp;
    short ref;
    const void *result;

    if (open_mamba_driver(&ref) != noErr)
        return NULL;
    memset(&cp, 0, sizeof(cp));
    cp.ioCRefNum = ref;
    cp.csCode = code;
    if (PBStatusSync((ParmBlkPtr)&cp) != noErr)
        return NULL;
    memcpy(&result, cp.csParam, sizeof(result));
    return result;
}

const MambaTraceLog *mamba_trace_log(void)
{
    const MambaTraceLog *log = status_pointer(kMambaCsTraceLog);

    return log != NULL && log->magic == kMambaTraceMagic ? log : NULL;
}

const MambaSmbStats *mamba_smb_stats(void) { return status_pointer(kMambaCsSmbStats); }

OSErr mamba_uninstall(short *unhooked)
{
    CntrlParam cp;
    short ref;
    OSErr err;

    *unhooked = -1;
    err = open_mamba_driver(&ref);
    if (err != noErr)
        return err;
    memset(&cp, 0, sizeof(cp));
    cp.ioCRefNum = ref;
    cp.csCode = kMambaCsUninstall;
    err = PBControlSync((ParmBlkPtr)&cp);
    *unhooked = cp.csParam[0];
    return err;
}

/* Request to host:port with the bench test account; 0 if the account file
 * is missing. */
static int make_request(MambaConnect *request, uint32_t host, uint16_t port, const char *share)
{
    memset(request, 0, sizeof(*request));
    if (!read_test_account(request->user, sizeof(request->user), request->password,
                           sizeof(request->password)))
        return 0;
    sprintf(request->server, "%lu.%lu.%lu.%lu:%u", (unsigned long)(host >> 24),
            (unsigned long)(host >> 16 & 255), (unsigned long)(host >> 8 & 255),
            (unsigned long)(host & 255), port);
    strncpy(request->share, share, sizeof(request->share) - 1);
    return 1;
}

OSErr mamba_list_shares(uint32_t host, uint16_t port, MambaShareList *list)
{
    static MambaConnect request;                /* read by the driver during the call */
    MambaConnect *address = &request;
    CntrlParam cp;
    short ref;
    OSErr err;

    if (!make_request(&request, host, port, "") || open_mamba_driver(&ref) != noErr)
        return kConnectFailed;
    memset(&cp, 0, sizeof(cp));
    cp.ioCRefNum = ref;
    cp.csCode = kMambaCsListShares;
    memcpy(&cp.csParam[0], &address, sizeof(address));
    memcpy(&cp.csParam[2], &list, sizeof(list));
    err = PBControlSync((ParmBlkPtr)&cp);
    line("shares: list err=%d result=%ld in %ld ticks, password wiped=%d, %d of %d shares", err,
         (long)request.result, (long)request.ticks, request.password[0] == 0, list->count,
         list->total);
    return err;
}

OSErr mamba_discover(MambaDiscovery *request)
{
    CntrlParam cp;
    short ref;
    OSErr err = open_mamba_driver(&ref);

    if (err != noErr)
        return err;
    memset(&cp, 0, sizeof(cp));
    cp.ioCRefNum = ref;
    cp.csCode = kMambaCsDiscover;
    memcpy(&cp.csParam[0], &request, sizeof(request));
    return PBControlSync((ParmBlkPtr)&cp);
}

OSErr mamba_close_session(void)
{
    CntrlParam cp;
    short ref;
    OSErr err = open_mamba_driver(&ref);

    if (err != noErr)
        return err;
    memset(&cp, 0, sizeof(cp));
    cp.ioCRefNum = ref;
    cp.csCode = kMambaCsCloseSession;
    return PBControlSync((ParmBlkPtr)&cp);
}

static int gLastSameSession;
static int gSkipNextChecks;

void mamba_skip_next_reply_checks(void) { gSkipNextChecks = 1; }

int mamba_last_same_session(void) { return gLastSameSession; }

OSErr mamba_connect_share(uint32_t host, uint16_t port, const char *share, const char *what)
{
    static MambaConnect request;                /* read by the driver during the call */
    MambaConnect *address = &request;
    CntrlParam cp;
    short ref;
    OSErr err;

    if (!make_request(&request, host, port, share) || open_mamba_driver(&ref) != noErr)
        return kConnectFailed;
    request.skip_reply_checks = gSkipNextChecks ? kMambaSkipReplyChecks : 0;
    gSkipNextChecks = 0;
    memset(&cp, 0, sizeof(cp));
    cp.ioCRefNum = ref;
    cp.csCode = kMambaCsConnect;
    memcpy(&cp.csParam[0], &address, sizeof(address));
    err = PBControlSync((ParmBlkPtr)&cp);
    line("%s: connect err=%d result=%ld in %ld ticks, password wiped=%d, mount %d", what, err,
         (long)request.result, (long)request.ticks, request.password[0] == 0, request.mount);
    gLastSameSession = request.same_session;
    if (err != noErr || request.result != 0)
        return kConnectFailed;
    return request.mount;
}

short trace_logged_calls(const MambaTraceLog *log) { return (short)(log->count + log->lost); }

short trace_last_answer(const MambaTraceLog *log)
{
    return log->entries[(uint16_t)(trace_logged_calls(log) - 1) % log->capacity].answer;
}

void trace_dump(const MambaTraceLog *log)
{
    int i;

    line("trace old_hook=%08lX entries=%d lost=%d deferred=%d released=%d queued=%d",
         (long)log->old_hook, log->count, log->lost, log->deferred, log->released, log->queued);
    for (i = 0; i < log->count && i < log->capacity; i++) {
        /* Circular log: the oldest entry kept first. */
        const MambaTraceEntry *e = &log->entries[(uint16_t)(log->lost + i) % log->capacity];

        line("trace %u trap=%04X d0=%ld ret=%08lX pb=%08lX qtype=%d iores=%d vref=%d ref=%d "
             "answer=%d name=%s",
             e->seq, (unsigned)(uint16_t)e->trap, (long)e->d0, (long)e->ret, (long)e->pb,
             e->qtype, e->ioresult, e->vref, e->refnum, e->answer, e->name);
    }
}

int mamba_drive_present(void)
{
    DrvQEl *q = (DrvQEl *)((QHdr *)kDrvQHdr)->qHead;

    for (; q != NULL && q->dQFSID != kMambaFSID; q = (DrvQEl *)q->qLink)
        ;
    return q != NULL;
}

VCB *external_vcb(void)
{
    VCB *vcb = (VCB *)((QHdr *)kVCBQHdr)->qHead;

    for (; vcb != NULL; vcb = (VCB *)vcb->qLink)
        if (vcb->vcbFSID != 0)
            return vcb;
    return NULL;
}
