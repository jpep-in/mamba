/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Shares of the witness Samba that keep Macintosh metadata in other ways
 * than vfs_fruit with AAPL (experiments/libsmb2/samba/smb.conf):
 * - "temoin-flux": AFP_AfpInfo and AFP_Resource streams, no AAPL, so the
 *   metadata is read in batches;
 * - "temoin-ad": no named streams; "._Avec-ressources" is an AppleDouble
 *   file holding the Finder Info and the resource fork.
 * Each is mounted in turn, checked, then unmounted.
 */
#include <Files.h>
#include <Resources.h>

#include <stdio.h>
#include <string.h>

#include "driver_client.h"
#include "file_helpers.h"
#include "test_report.h"
#include "tests.h"

enum { kSmbVRefNum = -78, kResourceForkSize = 333 };
#define kResourceText "Ressource temoin Mamba"      /* 'STR ' 128 of Avec-ressources */

/* Root items: the synthesised Desktop and the three files; no "._" file. */
static void test_root_items(const char *share)
{
    unsigned char name[64];
    CInfoPBRec cpb;
    char what[80];
    int count = 0, companions = 0;
    short i;

    for (i = 1; i <= 16; i++) {
        memset(&cpb, 0, sizeof(cpb));
        name[0] = 0;
        cpb.hFileInfo.ioNamePtr = name;
        cpb.hFileInfo.ioVRefNum = kSmbVRefNum;
        cpb.hFileInfo.ioFDirIndex = i;
        cpb.hFileInfo.ioDirID = 2;
        if (PBGetCatInfoSync(&cpb) != noErr)
            break;
        count++;
        companions += name[0] >= 2 && name[1] == '.' && name[2] == '_';
    }
    sprintf(what, "%s: four root items, no AppleDouble file shown", share);
    line("%s: %d root items, %d \"._\" names", share, count, companions);
    check(count == 4 && companions == 0, what, noErr);
}

/* Finder Info, resource fork read by the File Manager and by the Resource
 * Manager, and the type of a file without metadata. */
static void test_metadata(const char *share)
{
    static unsigned char buf[400];
    char path[64], what[80];
    unsigned char name[64];
    CInfoPBRec cpb, sit;
    long count = sizeof(buf);
    short refnum = 0, file;
    Handle h;
    OSErr err, read_err = noErr;

    sprintf(path, "%s:Avec-ressources", share);
    err = catalog_info(kSmbVRefNum, 0, path, &cpb);
    line("%s: Avec-ressources err=%d type %.4s creator %.4s resources %ld bytes", share, err,
         (char *)&cpb.hFileInfo.ioFlFndrInfo.fdType, (char *)&cpb.hFileInfo.ioFlFndrInfo.fdCreator,
         cpb.hFileInfo.ioFlRLgLen);
    sprintf(what, "%s: Finder Info and resource fork size", share);
    check(err == noErr && cpb.hFileInfo.ioFlFndrInfo.fdType == 'TEXT' &&
              cpb.hFileInfo.ioFlFndrInfo.fdCreator == 'ttxt' &&
              cpb.hFileInfo.ioFlRLgLen == kResourceForkSize,
          what, err);

    err = open_resource_fork(kSmbVRefNum, path, fsRdPerm, &refnum);
    if (err == noErr) {
        read_err = FSRead(refnum, &count, buf);
        FSClose(refnum);
    }
    sprintf(what, "%s: resource fork read by the File Manager", share);
    check(err == noErr && (read_err == noErr || read_err == eofErr) && count == kResourceForkSize &&
              memcmp(buf + 261, kResourceText, 22) == 0,
          what, err ? err : read_err);

    c2p(name, "Avec-ressources");
    file = OpenRFPerm(name, kSmbVRefNum, fsRdPerm);
    h = file != -1 ? Get1Resource('STR ', 128) : NULL;
    if (h != NULL)
        p2c((char *)buf, (unsigned char *)*h, sizeof(buf));
    else
        buf[0] = 0;
    if (file != -1)
        CloseResFile(file);
    sprintf(what, "%s: resource read by the Resource Manager", share);
    check(h != NULL && strcmp((char *)buf, kResourceText) == 0, what, ResError());

    sprintf(path, "%s:Archive.sit", share);
    err = catalog_info(kSmbVRefNum, 0, path, &sit);
    sprintf(what, "%s: type from the extension without metadata", share);
    check(err == noErr && sit.hFileInfo.ioFlFndrInfo.fdType == 'SIT!' &&
              sit.hFileInfo.ioFlFndrInfo.fdCreator == 'SITx',
          what, err);
}

static void test_share(uint32_t host, uint16_t port, const char *share)
{
    const MambaSmbStats *st;
    char what[80];
    OSErr mount = mamba_connect_share(host, port, share, share), err;

    sprintf(what, "%s: share mounted", share);
    check(mount == noErr, what, mount);
    if (mount != noErr)
        return;
    test_root_items(share);
    test_metadata(share);
    st = mamba_smb_stats();
    line("%s: AAPL readdirattr %ld, %lu SMB requests", share, st ? (long)st->aapl : 0L,
         st ? (unsigned long)st->requests : 0UL);
    sprintf(what, "%s: no AAPL readdirattr", share);
    check(st != NULL && st->aapl != 1, what, noErr);
    err = unmount_volume(kSmbVRefNum);
    sprintf(what, "%s: unmounted", share);
    check(err == noErr, what, err);
}

void test_metadata_shares(uint32_t host, uint16_t port)
{
    test_share(host, port, "temoin-flux");
    test_share(host, port, "temoin-ad");
}

static int share_listed(const MambaShareList *list, const char *name)
{
    int i;

    for (i = 0; i < list->count; i++)
        if (strcmp(list->shares[i].name, name) == 0)
            return 1;
    return 0;
}

/* Share list on IPC$ (Control 130), then a share connected in the same
 * session (Control 129, tree connect only), unmounted; then a list closed
 * without a choice (Control 131). */
void test_share_list(uint32_t host, uint16_t port)
{
    static MambaShareList list;
    const MambaSmbStats *st;
    uint32_t requests;
    int unchecked;
    OSErr err;

    err = mamba_list_shares(host, port, &list);
    check(err == noErr && list.count == 3 && share_listed(&list, "temoin") &&
              share_listed(&list, "temoin-flux") && share_listed(&list, "temoin-ad"),
          "shares: three disk shares listed, IPC$ left out", err);
    st = mamba_smb_stats();
    requests = st != NULL ? st->requests : 0;
    mamba_skip_next_reply_checks();
    err = mamba_connect_share(host, port, "temoin-ad", "shares");
    st = mamba_smb_stats();
    unchecked = st != NULL ? st->replies_unchecked : -1;
    line("shares: connect after the list, %lu SMB requests, block peak %lu",
         st ? (unsigned long)(st->requests - requests) : 0UL,
         st ? (unsigned long)st->block_peak : 0UL);
    check(err == noErr && mamba_last_same_session(),
          "shares: chosen share connected in the same session", err);
    if (err == noErr)
        test_root_items("temoin-ad");
    err = unmount_volume(kSmbVRefNum);
    check(err == noErr, "shares: unmounted", err);
    st = mamba_smb_stats();
    line("shares: reply signatures unchecked %d while mounted, %d after", unchecked,
         st != NULL ? st->replies_unchecked : -1);
    check(unchecked == 1 && st != NULL && st->replies_unchecked == 0,
          "shares: unchecked replies asked for this mount only", noErr);
    err = mamba_list_shares(host, port, &list);
    check(err == noErr && list.count == 3 && mamba_close_session() == noErr &&
              mamba_smb_stats() != NULL && !mamba_smb_stats()->connected,
          "shares: session closed without a choice", err);
}
