/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * After the SMB volume is unmounted: release of the libsmb2 block and the
 * private stack, reconnection, then network loss ordered from the bench
 * relay (scripts/tcp-relay.py) — cut (RST) or mute.
 */
#include <Events.h>
#include <OSUtils.h>

#include "driver_client.h"
#include "file_helpers.h"
#include "tcp_stream.h"
#include "test_report.h"
#include "tests.h"

enum { kSmbVRefNum = -78, kRelayCut = 'c', kRelayMute = 'm' };

/* After unmount, the .Mamba driver's accRun returns the block and the
 * private stack to the system heap. System 6 gives it from SystemTask;
 * under System 7, SystemTask called in this loop gave it no time, and
 * GetNextEvent, with an empty mask, is called too. */
static const MambaSmbStats *wait_release(void)
{
    const MambaSmbStats *st = mamba_smb_stats();
    long start = (long)TickCount();

    while (st != NULL && st->reserved != 0 && (long)TickCount() - start < 120) {
        EventRecord event;

        SystemTask();
        GetNextEvent(0, &event);
        st = mamba_smb_stats();
    }
    return st;
}

/* Order to the bench relay, on the SMB port + 1. */
static OSErr relay_command(uint32_t host, uint16_t port, char command)
{
    static char buffer[4096];                               /* MacTCP minimum (invalidLength) */
    uint32_t stream;
    OSErr err = tcp_connect(host, (uint16_t)(port + 1), buffer, sizeof(buffer), &stream);

    if (err == noErr) {
        err = tcp_send(stream, &command, 1, 10 * 60L);
        tcp_close_and_release(stream);
    }
    return err;
}

static OSErr timed_open(const char *path, long *ticks)
{
    short refnum = 0;
    OSErr err;

    *ticks = (long)TickCount();
    err = open_data_fork(kSmbVRefNum, path, fsRdPerm, &refnum);
    *ticks = (long)TickCount() - *ticks;
    if (err == noErr)
        FSClose(refnum);                    /* a test failure, which must not block unmount */
    return err;
}

/* The first network operation fails (at once or after its delay), the next
 * ones at once; metadata already read is still served; unmount works. */
static void test_network_loss(uint32_t host, uint16_t port, char command, const char *what)
{
    const MambaSmbStats *st;
    CInfoPBRec cpb;
    long first_ticks, next_ticks;
    OSErr relay, first, next, catalog, unmount;

    relay = relay_command(host, port, command);
    first = timed_open("temoin:Lisez-moi.txt", &first_ticks);
    next = timed_open("temoin:temoin-64k.txt", &next_ticks);
    catalog = catalog_info(kSmbVRefNum, 0, "temoin:Archive.sit", &cpb);
    st = mamba_smb_stats();
    line("%s: relay %d, open %d in %ld ticks then %d in %ld ticks, catalog %d, losses %lu, "
         "connected %ld",
         what, relay, first, first_ticks, next, next_ticks, catalog,
         st ? (unsigned long)st->losses : 0UL, st ? (long)st->connected : -1L);
    check(relay == noErr && first == ioErr && next == ioErr && next_ticks < 30 &&
              catalog == noErr && st != NULL && !st->connected,
          command == kRelayCut ? "network loss: cut, immediate errors afterwards"
                               : "network loss: mute, delay then immediate errors",
          first);
    unmount = unmount_volume(kSmbVRefNum);
    st = wait_release();
    check(unmount == noErr && st != NULL && st->reserved == 0,
          "network loss: unmount and block given back", unmount);
}

void test_smb_resilience(uint32_t host, uint16_t port)
{
    const MambaSmbStats *st = wait_release();
    OSErr mount;

    /* The unmount of test_smb_volume disconnected: block given back. */
    if (st != NULL)
        line("disconnect: connected %ld, reserved %lu, releases %lu", (long)st->connected,
             (unsigned long)st->reserved, (unsigned long)st->releases);
    report_system_heap("after the block release");
    check(st != NULL && !st->connected && st->reserved == 0 && st->releases >= 1,
          "disconnect on unmount, block given back to the system heap", noErr);

    mount = mamba_connect_share(host, port, kWitnessShare, "reconnect");
    st = mamba_smb_stats();
    check(mount == noErr && st != NULL && st->reserved != 0 && st->connected,
          "reconnect after release", mount);
    report_system_heap("after the new reservation");
    if (mount == noErr)
        test_network_loss(host, port, kRelayCut, "cut");
    mount = mamba_connect_share(host, port, kWitnessShare, "reconnect");
    if (mount == noErr)
        test_network_loss(host, port, kRelayMute, "mute");
    else
        check(0, "reconnect after cut", mount);
}

void test_connect_loop(uint32_t host, uint16_t port, const char *share, long count)
{
    const MambaSmbStats *st;
    long i, failures = 0;
    OSErr mount;

    for (i = 1; i <= count; i++) {
        mount = mamba_connect_share(host, port, share, "loop");
        if (mount == noErr) {
            unmount_volume(kSmbVRefNum);
            st = wait_release();
            if (st == NULL || st->reserved != 0)
                line("loop %ld: block not given back", i);
        } else {
            failures++;
            line("loop %ld: connection failed (%d)", i, mount);
        }
    }
    line("loop: %ld connections, %ld failures", count, failures);
    check(failures == 0, "connect loop: every connection accepted", (OSErr)failures);
}
