/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-2.0-or-later
 *
 * Servers saved by the Chooser entry: the 'MbSv' resource -4080 of the
 * Mamba file (type RDEV, creator Mmbc), in the System Folder or one of its
 * folders (Extensions under System 7). Each entry holds the server, the
 * share and the user as Pascal strings of 32 bytes, never the password
 * (src/chooser/chooser.c). The file is opened read-only and closed; if its
 * resource fork is already open, by the Chooser for instance, the command
 * refuses rather than share or close a map it does not own.
 */
#include <Files.h>
#include <Resources.h>

#include <stdlib.h>
#include <string.h>

#include "smb.h"

enum { kServersID = -4080, kEntrySize = 96 };

typedef struct MambaFile {
    short wd;           /* working directory of its folder, to close if opened */
    short close_wd;
    long file_id;
    short volume;
    Str63 name;
} MambaFile;

static int is_mamba_file(const CInfoPBRec *pb)
{
    return !(pb->hFileInfo.ioFlAttrib & 0x10) &&
           pb->hFileInfo.ioFlFndrInfo.fdType == 'RDEV' &&
           pb->hFileInfo.ioFlFndrInfo.fdCreator == 'Mmbc';
}

/* Looks in folder dir for the Mamba file, and in its subfolders when depth
 * allows. */
static int search(short volume, long dir, int depth, MambaFile *found)
{
    CInfoPBRec pb;
    Str63 name;
    short index;

    for (index = 1;; index++) {
        memset(&pb, 0, sizeof(pb));
        pb.hFileInfo.ioNamePtr = name;
        pb.hFileInfo.ioVRefNum = volume;
        pb.hFileInfo.ioDirID = dir;
        pb.hFileInfo.ioFDirIndex = index;
        if (PBGetCatInfoSync(&pb) != noErr)
            return -1;
        if (is_mamba_file(&pb)) {
            WDPBRec wd;

            memset(&wd, 0, sizeof(wd));
            wd.ioVRefNum = volume;
            wd.ioWDDirID = dir;
            wd.ioWDProcID = 'Mmbc';
            if (PBOpenWDSync(&wd) != noErr)
                return -1;
            found->wd = wd.ioVRefNum;
            found->close_wd = 1;
            found->file_id = pb.hFileInfo.ioDirID;
            found->volume = volume;
            memcpy(found->name, name, (size_t)name[0] + 1);
            return 0;
        }
        if ((pb.dirInfo.ioFlAttrib & 0x10) && depth > 0 &&
            search(volume, pb.dirInfo.ioDrDirID, depth - 1, found) == 0)
            return 0;
    }
}

static int find_mamba_file(MambaFile *found)
{
    SysEnvRec env;
    WDPBRec wd;

    if (SysEnvirons(1, &env) != noErr)
        return -1;
    memset(&wd, 0, sizeof(wd));
    wd.ioVRefNum = env.sysVRefNum;
    if (PBGetWDInfoSync(&wd) != noErr)
        return -1;
    return search(wd.ioWDVRefNum, wd.ioWDDirID, 1, found);
}

/* Whether a resource fork of the file is open in any application. */
static int resource_fork_open(const MambaFile *file)
{
    FCBPBRec pb;
    short index;

    for (index = 1;; index++) {
        memset(&pb, 0, sizeof(pb));
        pb.ioFCBIndx = index;
        pb.ioVRefNum = file->volume;
        if (PBGetFCBInfoSync(&pb) != noErr)
            return 0;
        if (pb.ioFCBFlNm == file->file_id && (pb.ioFCBFlags & 0x0200))
            return 1;
    }
}

/* Copies the 'MbSv' resource into a block the caller frees; NULL with a
 * message written if it cannot. *count receives the number of entries. */
static unsigned char *read_servers(int *count)
{
    MambaFile file;
    unsigned char *copy = NULL;
    short ref, current;
    Handle h;

    memset(&file, 0, sizeof(file));
    if (find_mamba_file(&file)) {
        out_text(2, "smb: the Mamba file was not found in the System Folder.\n");
        return NULL;
    }
    if (resource_fork_open(&file)) {
        out_text(2, "smb: the Mamba file is open, in the Chooser for instance; close it "
                    "and retry.\n");
        goto done;
    }
    current = CurResFile();
    ref = OpenRFPerm(file.name, file.wd, fsRdPerm);
    if (ref == -1) {
        out_fmt(2, "smb: the Mamba file could not be opened (%d).\n", (int)ResError());
        goto done;
    }
    UseResFile(ref);
    h = Get1Resource('MbSv', kServersID);
    *count = 0;
    if (h != NULL && GetHandleSize(h) >= 2) {
        long size = GetHandleSize(h);
        int n = (int)(((unsigned char)(*h)[0] << 8) | (unsigned char)(*h)[1]);

        if (n > (size - 2) / kEntrySize)
            n = (int)((size - 2) / kEntrySize);
        copy = malloc((size_t)n * kEntrySize + 1);
        if (copy != NULL) {
            memcpy(copy, *h + 2, (size_t)n * kEntrySize);
            *count = n;
        }
    } else {
        copy = malloc(1);
    }
    CloseResFile(ref);
    UseResFile(current);
    if (copy == NULL)
        out_text(2, "smb: not enough memory.\n");
done:
    if (file.close_wd) {
        WDPBRec wd;

        memset(&wd, 0, sizeof(wd));
        wd.ioVRefNum = file.wd;
        PBCloseWDSync(&wd);
    }
    return copy;
}

static void entry_strings(const unsigned char *entry, char *server, char *share, char *user)
{
    pstring_to_c(server, 32, entry);
    pstring_to_c(share, 32, entry + 32);
    pstring_to_c(user, 32, entry + 64);
}

int cmd_servers(int argc, char **argv)
{
    unsigned char *servers;
    char server[32], share[32], user[32];
    int count, i;

    (void)argv;
    if (argc != 2)
        return usage("servers");
    servers = read_servers(&count);
    if (servers == NULL)
        return kExitError;
    if (count == 0)
        out_text(1, "No server is saved in the Chooser.\n");
    for (i = 0; i < count; i++) {
        entry_strings(servers + (long)i * kEntrySize, server, share, user);
        out_fmt(1, "%3d  %s/%s  %s\n", i + 1, server, share, user[0] ? user : "(guest)");
    }
    free(servers);
    return kExitOk;
}

int saved_server(int n, char *server, char *share, char *user)
{
    unsigned char *servers;
    int count;

    servers = read_servers(&count);
    if (servers == NULL)
        return -1;
    if (n < 1 || n > count) {
        out_fmt(2, "smb: no saved server %d (smb servers lists them).\n", n);
        free(servers);
        return -1;
    }
    entry_strings(servers + (long)(n - 1) * kEntrySize, server, share, user);
    free(servers);
    return 0;
}
