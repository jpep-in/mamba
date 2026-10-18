/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Device package of the "Mamba" Chooser entry: the 'PACK' -4096 resource of
 * an RDEV file (Inside Macintosh IV-216 to IV-222, V-428 to V-430). The
 * Chooser calls it as a Pascal function with a message; it has no globals
 * of its own and keeps its data in the List Manager list or in a resource
 * of its file, which is the current resource file during the call.
 *
 * Experiment stage: one fixed entry in the list, and every message received
 * appended to the 'MbLg' -4080 resource, read back after a run under Snow.
 */
#include <Multiverse.h>                 /* List Manager, absent from the other headers */
#include <Retro68Runtime.h>

#include <stdint.h>

enum {
    kFillListMsg = 13, kButtonMsg = 19,         /* Inside Macintosh IV-217 */
    kDeviceID = 0x4D62,
    kVersion = 1,
    kLogID = -4080                              /* range for a device's own resources */
};

/* Flags of the package (IV-217): left button; fillList, getSel, select,
 * deselect and terminate accepted; not an AppleTalk device. */
#define kFlags (1UL << 27 | 1UL << 15 | 1UL << 14 | 1UL << 13 | 1UL << 12 | 1UL << 11)

/* The first 16 bytes of the resource, read by the Chooser before any call:
 * a BRA.S over the header to offset $10, where Retro68's entry trampoline
 * follows the .rsrcheader section (Elf2Mac flat link script). */
struct PackageHeader {
    uint16_t branch;
    int16_t device_id;
    uint32_t type;
    int16_t id;
    int16_t version;
    uint32_t flags;
};

__attribute__((section(".rsrcheader"), used))
const struct PackageHeader gPackageHeader = {
    0x600E, kDeviceID, 'PACK', -4096, kVersion, kFlags
};

/* Appends the message number to the log resource of the device file. */
static void log_message(short message)
{
    Handle h = Get1Resource('MbLg', kLogID);
    Size n;

    if (h == NULL) {
        if ((h = NewHandle(0)) == NULL)
            return;
        AddResource(h, 'MbLg', kLogID, "\p");
        if (ResError() != noErr) {
            DisposeHandle(h);
            return;
        }
    }
    n = GetHandleSize(h);
    SetHandleSize(h, n + 1);
    if (MemError() != noErr)
        return;
    (*h)[n] = (char)message;
    ChangedResource(h);
}

static void fill_list(ListHandle list)
{
    static const char kName[] = "Mamba experiment";
    Cell cell;

    cell.h = 0;
    cell.v = LAddRow(1, 0x7FFF, list);
    LSetCell((Ptr)kName, sizeof(kName) - 1, cell, list);
}

pascal OSErr mamba_chooser(short message, short caller, StringPtr object, StringPtr zone,
                           long p1, long p2)
{
    RETRO68_RELOCATE();
    (void)caller;
    (void)object;
    (void)zone;
    (void)p2;
    log_message(message);
    if (message == kFillListMsg)
        fill_list((ListHandle)p1);
    else if (message == kButtonMsg)
        SysBeep(1);
    return noErr;
}
