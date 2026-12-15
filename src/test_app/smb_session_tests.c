/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Full SMB2 session through libsmb2 inside the application, on MacTCP
 * (src/net/socket_shim.c): connection to the "temoin" share (NEGOTIATE,
 * SESSION_SETUP NTLMSSP, TREE_CONNECT), listing of the root, read of
 * temoin-64k.txt checked by cksum, close, disconnection. libsmb2 allocates
 * only in the block (malloc_redirect.c).
 */
#include <Memory.h>
#include <OSUtils.h>

#include <fcntl.h>
#include <stdio.h>
#include <string.h>

#include <smb2/smb2.h>
#include <smb2/libsmb2.h>

#include "block_allocator.h"
#include "random_source.h"
#include "socket_shim.h"
#include "system_files.h"
#include "test_report.h"
#include "tests.h"

#define kWitnessCksum 1434117245UL                  /* cksum of temoin-64k.txt */

typedef struct Reply {
    volatile int done;
    int status;
    void *data;
} Reply;

static long gServices;

static void reply_received(struct smb2_context *smb2, int status, void *command_data,
                           void *private_data)
{
    Reply *reply = (Reply *)private_data;

    (void)smb2;
    reply->status = status;
    reply->data = command_data;
    reply->done = 1;
}

/* Runs libsmb2 until the reply or the delay (ticks): ready events come from
 * the state of the MacTCP calls, without a blocking poll. */
static int wait_reply(struct smb2_context *smb2, Reply *reply, long ticks)
{
    unsigned long deadline = TickCount() + (unsigned long)ticks;

    while (!reply->done && TickCount() < deadline) {
        short ready = mamba_socket_events(smb2_get_fd(smb2), (short)smb2_which_events(smb2));

        if (ready != 0) {
            gServices++;
            if (smb2_service(smb2, ready) < 0)
                return -EIO;
        }
    }
    return reply->done ? reply->status : -ETIMEDOUT;
}

static int connect_share(struct smb2_context *smb2, const char *server, const char *user)
{
    Reply reply;
    long start = (long)TickCount();
    int status;

    memset(&reply, 0, sizeof(reply));
    status = smb2_connect_share_async(smb2, server, "temoin", user, reply_received, &reply);
    if (status == 0)
        status = wait_reply(smb2, &reply, 60 * 60L);
    line("smb2: connect to share temoin %d in %ld ticks (%ld services) %s", status,
         (long)TickCount() - start, gServices, status ? smb2_get_error(smb2) : "");
    check(status == 0, "smb2 libsmb2 connect to share (NTLMSSP)", (OSErr)status);
    return status;
}

static void test_list_root(struct smb2_context *smb2)
{
    struct smb2dirent *entry;
    Reply reply;
    int status, found = 0;

    memset(&reply, 0, sizeof(reply));
    status = smb2_opendir_async(smb2, "", reply_received, &reply);
    if (status == 0)
        status = wait_reply(smb2, &reply, 30 * 60L);
    if (status == 0) {
        struct smb2dir *dir = (struct smb2dir *)reply.data;

        while ((entry = smb2_readdir(smb2, dir)) != NULL) {
            line("smb2: entry %s (%lu bytes)", entry->name, (unsigned long)entry->st.smb2_size);
            if (strcmp(entry->name, "temoin-64k.txt") == 0)
                found = 1;
        }
        smb2_closedir(smb2, dir);
    }
    check(status == 0 && found, "smb2 listing of the share root", (OSErr)status);
}

static void test_read_witness(struct smb2_context *smb2, int sign)
{
    static uint8_t chunk[16384];
    struct smb2fh *fh;
    Reply reply;
    unsigned long crc = 0;
    long total = 0, ticks = (long)TickCount();
    int status;

    memset(&reply, 0, sizeof(reply));
    status = smb2_open_async(smb2, "temoin-64k.txt", O_RDONLY, reply_received, &reply);
    if (status == 0)
        status = wait_reply(smb2, &reply, 30 * 60L);
    fh = status == 0 ? (struct smb2fh *)reply.data : NULL;
    while (status == 0) {
        memset(&reply, 0, sizeof(reply));
        status = smb2_read_async(smb2, fh, chunk, sizeof(chunk), reply_received, &reply);
        if (status == 0)
            status = wait_reply(smb2, &reply, 30 * 60L);
        if (status <= 0)
            break;
        crc = cksum_update(crc, chunk, status);
        total += status;
        status = 0;
    }
    ticks = (long)TickCount() - ticks;
    crc = cksum_final(crc, (unsigned long)total);
    line("smb2: %sread temoin-64k.txt %ld bytes in %ld ticks, cksum %lu, end %d",
         sign == 2 ? "signed, unchecked " : sign ? "signed " : "", total, ticks, crc, status);
    check(total == 65536 && crc == kWitnessCksum,
          sign == 2 ? "smb2 signed read of 64 KB, replies unchecked (cksum)"
          : sign ? "smb2 signed read of 64 KB, every reply's HMAC-SHA256 checked (cksum)"
                 : "smb2 read of 64 KB checked (cksum)", (OSErr)status);
    if (fh != NULL) {
        memset(&reply, 0, sizeof(reply));
        if (smb2_close_async(smb2, fh, reply_received, &reply) == 0)
            wait_reply(smb2, &reply, 10 * 60L);
    }
}

static void disconnect_share(struct smb2_context *smb2)
{
    Reply reply;
    int status;

    memset(&reply, 0, sizeof(reply));
    status = smb2_disconnect_share_async(smb2, reply_received, &reply);
    if (status == 0)
        status = wait_reply(smb2, &reply, 10 * 60L);
    line("smb2: disconnect %d", status);
}

static void report_block_usage(void)
{
    const MambaBlockStats *stats = mamba_block_stats();
    int damaged = mamba_block_check();

    line("block: %lu bytes, used %lu, peak %lu, largest free %lu, %lu allocations, %lu frees, "
         "%lu failures, check %d",
         (unsigned long)stats->size, (unsigned long)stats->used, (unsigned long)stats->peak,
         (unsigned long)stats->largest_free, stats->allocs, stats->frees, stats->failures,
         damaged);
    check(damaged == 0 && stats->failures == 0, "smb2 session entirely inside the block", 0);
}

extern int mamba_skip_reply_signatures;              /* patch 0005 */

/* One session; sign: the client requires signing, as macOS file sharing
 * does, so that libsmb2 checks the HMAC-SHA256 of every reply (the block
 * compression is in assembly, patch 0004); 2: signed, replies unchecked
 * once the share is connected (patch 0005). */
static void run_session(uint32_t host, uint16_t port, int sign)
{
    static char server[32], user[32], password[96];
    struct smb2_context *smb2;
    long start = (long)TickCount(), free_before = FreeMem();

    if (!read_test_account(user, sizeof(user), password, sizeof(password))) {
        line("smb2: no \"Mamba Account\" file, session skipped");
        return;
    }
    sprintf(server, "%lu.%lu.%lu.%lu:%u", (unsigned long)(host >> 24),
            (unsigned long)(host >> 16 & 255), (unsigned long)(host >> 8 & 255),
            (unsigned long)(host & 255), port);
    smb2_set_random_provider(mamba_random_bytes);
    smb2 = smb2_init_context();
    if (smb2 == NULL) {
        memset(password, 0, sizeof(password));
        check(0, "smb2 libsmb2 context", memFullErr);
        return;
    }
    smb2_set_user(smb2, user);
    smb2_set_password(smb2, password);
    memset(password, 0, sizeof(password));
    smb2_set_security_mode(smb2, SMB2_NEGOTIATE_SIGNING_ENABLED);
    smb2_set_version(smb2, SMB2_VERSION_0210);
    if (sign)
        smb2_set_sign(smb2, 1);
    gServices = 0;
    if (connect_share(smb2, server, user) == 0) {
        if (!sign)
            test_list_root(smb2);
        mamba_skip_reply_signatures = sign == 2;
        test_read_witness(smb2, sign);
        mamba_skip_reply_signatures = 0;
        disconnect_share(smb2);
    }
    smb2_destroy_context(smb2);
    line("smb2: session %ld ticks, %ld services, free memory before %ld after %ld (largest "
         "block %ld)",
         (long)TickCount() - start, gServices, free_before, (long)FreeMem(), (long)MaxBlock());
    report_block_usage();
}

void test_smb_session(uint32_t host, uint16_t port)
{
    run_session(host, port, 0);
    run_session(host, port, 1);
    run_session(host, port, 2);
}
