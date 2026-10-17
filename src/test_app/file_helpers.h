/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Synchronous File Manager calls by path, as the tests use them. Paths are
 * C strings, full ("Volume:Folder:File") or relative to vref/dirID. The
 * Pascal name lives in a static buffer until the next call.
 */
#ifndef MAMBA_FILE_HELPERS_H
#define MAMBA_FILE_HELPERS_H

#include <Files.h>

enum { kAttribDirectory = 0x10 };           /* ioFlAttrib */

/* GetCatInfo by name (index 0) from vref/dir. */
OSErr catalog_info(short vref, long dir, const char *path, CInfoPBRec *cpb);
/* Non-HFS GetFileInfo (no dirID): only ioVRefNum, maybe a WD refnum, gives
 * the starting folder. */
OSErr flat_file_info(short vref, const char *path, ParamBlockRec *pb);
OSErr file_info(short vref, const char *path, HParamBlockRec *hpb);

/* Creates a file or a folder; *dir receives the new dirID. */
OSErr create_file(short vref, const char *path);
OSErr create_folder(short vref, const char *path, long *dir);
OSErr delete_path(short vref, const char *path);
OSErr lock_file(short vref, const char *path);
OSErr unlock_file(short vref, const char *path);
OSErr rename_path(short vref, const char *path, const char *new_name);
OSErr move_path(short vref, const char *path, long dest_dir);

OSErr open_data_fork(short vref, const char *path, char permission, short *refnum);
OSErr open_resource_fork(short vref, const char *path, char permission, short *refnum);
OSErr read_at(short refnum, short mode, long offset, void *buf, long count, long *actual);
OSErr write_at(short refnum, short mode, long offset, const void *buf, long count,
               long *actual);
OSErr get_eof(short refnum, long *eof);
OSErr set_eof(short refnum, long eof);
OSErr close_file(short refnum);
OSErr unmount_volume(short vref);

/* Free bytes of the volume, or -1. */
long volume_free_bytes(short vref);

#endif
