/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Device package of the "Mamba" Chooser entry: the 'PACK' -4096 resource of
 * an RDEV file (Inside Macintosh IV-216 to IV-222, V-428 to V-430). The
 * Chooser calls it as a Pascal function with a message; it has no globals
 * of its own and keeps its data in a resource of its file, which is the
 * current resource file during the call.
 *
 * The list shows the saved servers ('MbSv' -4080: server, share and user,
 * never a password). "Connect" opens the connection dialog on the selected
 * server, "Other..." on an empty one: server, user and password. Its "Connect"
 * asks the .Mamba driver for the server's shares (Control 130), which keeps
 * the session open; the share chosen is then connected and mounted in that
 * session (Control 129). A check box of the share dialog turns the signature
 * check of the server's replies off for that mount only (faster reading on
 * a server that requires signing; trusted network only). After a failure the dialog opens
 * again with the server and the user, the password empty. A connection that
 * succeeds is saved with its share, "Forget" removes a saved server.
 *
 * Discovery (Control 132): when the entry is chosen, the driver asks the
 * subnet's broadcast address; the servers found that are not saved follow the saved ones in
 * the list. They are kept in a handle hung on the list's refCon (Chooser
 * 3.0 and later, Inside Macintosh V-430) until terminate, and also resolve
 * the ".local" names typed in the dialog.
 */
#include <Multiverse.h>                 /* List Manager, absent from the other headers */
#include <Retro68Runtime.h>

#include <stdint.h>
#include <string.h>

#include "mac_lowmem.h"
#include "mamba_api.h"

enum {
    kButtonMsg = 19, kFillListMsg = 13, kTerminateMsg = 17, /* Inside Macintosh IV-217 */
    kLeftButton = 1, kRightButton = 2,
    kDeviceID = 0x4D62,
    kVersion = 2,
    /* Resources of the device file: IDs -4080 to -4065 (IV-221). */
    kServersID = -4080, kDialogID = -4080, kErrorDialogID = -4079, kSharesDialogID = -4078,
    kOwnerNameID = -16096,                      /* 'STR ' of the System file */
    kMaxServers = 32,
    kDefaultPort = 445,
    kBullet = 0xA5,                             /* MacRoman */
    kUserNotAuthErr = -5023                     /* afpUserNotAuth, from Control 129 (mamba_api.h) */
};

/* MacTCP could not open for want of system heap (CH-02): what to do. */
#define kMacTCPMemory "\pMacTCP has no room in the system heap. Restart, then connect before opening other applications. Error"

static void show_error(ConstStringPtr message, long code, long net_error);

/* Items of the connection dialog (DITL -4080). */
enum {
    kConnectItem = 1, kCancelItem = 2,
    kServerItem = 4, kUserItem = 6, kPasswordItem = 8, kForgetItem = 9,
    kIconItem = 10, kOutlineItem = 11, kVersionItem = 12,
    kGuestItem = 13, kRegisteredItem = 14,
    kUserLabelItem = 5, kPasswordLabelItem = 7
};

/* Items of the share dialog (DITL -4078). */
enum {
    kChooseItem = 1, kListItem = 3, kSkipChecksItem = 5,
    kSharesIconItem = 6, kSharesOutlineItem = 7, kSharesVersionItem = 8
};

/* Items of the error dialog (DITL -4079). */
enum { kErrorOutlineItem = 4, kErrorVersionItem = 5 };

/* Guest login, built with MAMBA_GUEST_LOGIN only (CMake option, CH-07):
 * without it, the dialog has no Guest/Registered User choice. */
#ifdef MAMBA_GUEST_LOGIN
enum { kGuestLogin = 1 };
#else
enum { kGuestLogin = 0 };
#endif

/* Icon and version drawn in the dialogs: resources of the device file, the
 * current resource file while the Chooser calls the package (IV-216). */
enum { kIconID = 128, kVersID = 1, kGeneva = 3, kVersionSize = 9 };

/* "v" and the short version string of 'vers' 1 (after five bytes of
 * numbers and the region code), empty without the resource. */
static void version_text(Str255 text)
{
    Handle h = Get1Resource('vers', kVersID);

    text[0] = 0;
    if (h == NULL || GetHandleSize(h) < 7 || (unsigned char)(*h)[6] > 250)
        return;
    text[1] = 'v';
    memcpy(text + 2, *h + 7, (unsigned char)(*h)[6]);
    text[0] = (unsigned char)(1 + (*h)[6]);
}

/* The Mamba icon, top left, as AppleShare places its own. Under System 7,
 * PlotIconID (Icon Utilities, _IconDispatch, new in System 7.0) draws the
 * family 128 of the device file at the screen's depth: the 'icl8' or 'icl4'
 * in colour, as the Finder shows the file. Under System 6, the image of the
 * 'ICN#', drawn without its mask on the white dialog. */
static pascal void draw_icon(DialogPtr d, INTEGER item)
{
    short type;
    Handle h, icon;
    Rect r;

    GetDialogItem(d, item, &type, &h, &r);
    if (lowmem_system_version() >= 0x0700 &&
        PlotIconID(&r, atNone, ttNone, kIconID) == noErr)
        return;
    if ((icon = Get1Resource('ICN#', kIconID)) != NULL)
        PlotIcon(&r, icon);
}

/* Bold outline of the default button, which the Dialog Manager draws only
 * for alerts (Inside Macintosh I-407): the item's rectangle is the button's,
 * enlarged by 4 points. */
static pascal void draw_default_outline(DialogPtr d, INTEGER item)
{
    short type;
    Handle h;
    Rect r;

    GetDialogItem(d, item, &type, &h, &r);
    PenSize(3, 3);
    FrameRoundRect(&r, 16, 16);
    PenNormal();
}

/* Version in Geneva 9, against the right edge of its item, or the left
 * edge when the item starts in the left half of the dialog (error dialog,
 * whose button takes the right corner): on a screenshot, it tells which
 * Mamba the user runs. */
static pascal void draw_version(DialogPtr d, INTEGER item)
{
    short type, font = d->txFont, size = d->txSize;
    Handle h;
    Rect r;
    Str255 text;

    GetDialogItem(d, item, &type, &h, &r);
    version_text(text);
    TextFont(kGeneva);
    TextSize(kVersionSize);
    if (r.left < (d->portRect.right - d->portRect.left) / 2)
        MoveTo(r.left, r.bottom - 2);
    else
        MoveTo(r.right - StringWidth(text), r.bottom - 2);
    DrawString(text);
    TextFont(font);
    TextSize(size);
}

static void set_user_item(DialogPtr d, short item, ProcPtr proc)
{
    short type;
    Handle h;
    Rect r;

    GetDialogItem(d, item, &type, &h, &r);
    SetDialogItem(d, item, userItem + itemDisable, (Handle)proc, &r);
}

static void decorate(DialogPtr d, short icon, short outline, short version)
{
    set_user_item(d, icon, (ProcPtr)draw_icon);
    set_user_item(d, outline, (ProcPtr)draw_default_outline);
    set_user_item(d, version, (ProcPtr)draw_version);
}

/* Outcome of the connection dialog. */
enum { kDialogCancelled, kDialogConnected, kDialogForget, kDialogRetry };

/* Flags of the package (IV-217, V-430): left and right buttons; fillList,
 * getSel, select, deselect and terminate accepted; not an AppleTalk device. */
#define kFlags (1UL << 27 | 1UL << 26 | 1UL << 15 | 1UL << 14 | 1UL << 13 | 1UL << 12 | 1UL << 11)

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

/* A saved server: Pascal strings of fixed size, no password. */
typedef struct ServerEntry {
    unsigned char server[32];                   /* "a.b.c.d" or "a.b.c.d:port" */
    unsigned char share[32];
    unsigned char user[32];
} ServerEntry;

typedef struct Servers {
    int16_t count;
    ServerEntry entries[1];
} Servers;

/* State of the dialog, reached by the filter through the window refCon. */
typedef struct DialogState {
    unsigned char password[64];                 /* Pascal string, wiped after use */
    Handle found;                               /* servers found, for ".local" names */
} DialogState;

static void copy_pstring(unsigned char *dst, const unsigned char *src, int max)
{
    int n = src[0] < max - 1 ? src[0] : max - 1;

    dst[0] = (unsigned char)n;
    memcpy(dst + 1, src + 1, (size_t)n);
}

static Handle servers_resource(void)
{
    Handle h = Get1Resource('MbSv', kServersID);

    if (h == NULL) {
        if ((h = NewHandleClear(sizeof(int16_t))) == NULL)
            return NULL;
        AddResource(h, 'MbSv', kServersID, "\p");
        if (ResError() != noErr) {
            DisposeHandle(h);
            return NULL;
        }
    }
    return h;
}

static int server_count(Handle h)
{
    return h != NULL && GetHandleSize(h) >= (Size)sizeof(int16_t) ? ((Servers *)*h)->count : 0;
}

/* Row text: "server/share", without a length byte (IV-220). */
static void set_row(ListHandle list, int row, const ServerEntry *e)
{
    char text[64];
    int n = 0;
    Cell cell;

    memcpy(text, e->server + 1, e->server[0]);
    n = e->server[0];
    text[n++] = '/';
    memcpy(text + n, e->share + 1, e->share[0]);
    n += e->share[0];
    cell.h = 0;
    cell.v = (short)row;
    LSetCell((Ptr)text, (short)n, cell, list);
}

/* Servers found by the last search, displayed after the saved ones. */
typedef struct Found {
    int16_t count;
    MambaFoundServer servers[kMambaMaxFound];
} Found;

static Handle found_handle(ListHandle list)
{
    return (Handle)(*list)->refCon;
}

static void forget_found(ListHandle list)
{
    Handle h = found_handle(list);

    if (h != NULL)
        DisposeHandle(h);
    (*list)->refCon = 0;
}

/* Dotted address of a server string ("a.b.c.d" or "a.b.c.d:port"), 0 if it
 * is a name. */
static uint32_t parse_address(const unsigned char *s)
{
    uint32_t part = 0, address = 0;
    int i, dots = 0;

    for (i = 1; i <= s[0] && s[i] != ':'; i++) {
        if (s[i] == '.') {
            if (++dots > 3 || part > 255)
                return 0;
            address = address << 8 | part;
            part = 0;
        } else if (s[i] >= '0' && s[i] <= '9') {
            part = part * 10 + (uint32_t)(s[i] - '0');
        } else {
            return 0;
        }
    }
    if (dots != 3 || part > 255)
        return 0;
    return address << 8 | part;
}

/* "a.b.c.d", with ":port" when it is not 445, as a Pascal string. */
static void format_address(unsigned char *out, uint32_t address, uint16_t port)
{
    char text[24];
    int n = 0, shift;

    for (shift = 24; shift >= 0; shift -= 8) {
        unsigned v = (unsigned)(address >> shift & 255);

        if (v >= 100)
            text[n++] = (char)('0' + v / 100);
        if (v >= 10)
            text[n++] = (char)('0' + v / 10 % 10);
        text[n++] = (char)('0' + v % 10);
        if (shift > 0)
            text[n++] = '.';
    }
    if (port != kDefaultPort) {
        unsigned div = 10000;

        text[n++] = ':';
        while (div > port && div > 1)
            div /= 10;
        for (; div > 0; div /= 10)
            text[n++] = (char)('0' + port / div % 10);
    }
    out[0] = (unsigned char)n;
    memcpy(out + 1, text, (size_t)n);
}

/* Bench only: explicit targets in the "Mamba Discovery" file of the System
 * Folder, one per line, "a.b.c.d port mdns|nbns"; under Snow the subnet is
 * the NAT's and holds no server. Returns the count, 0 without the file. */
static int bench_targets(MambaDiscovery *d)
{
    char text[256];
    SysEnvRec env;
    short ref;
    long n = sizeof(text) - 1;
    char *p;
    int count = 0;

    if (SysEnvirons(1, &env) != noErr || FSOpen("\pMamba Discovery", env.sysVRefNum, &ref) != noErr)
        return 0;
    FSRead(ref, &n, text);
    FSClose(ref);
    text[n] = 0;
    for (p = text; *p && count < kMambaMaxTargets;) {
        unsigned long v[5] = { 0 };
        int k = 0;

        while (*p && k < 5 && *p != '\r' && *p != '\n' && *p != 'm' && *p != 'n') {
            if (*p >= '0' && *p <= '9')
                v[k] = v[k] * 10 + (unsigned long)(*p - '0');
            else if (p[1] >= '0' && p[1] <= '9')
                k++;
            p++;
        }
        if (k >= 4 && (*p == 'm' || *p == 'n')) {
            d->targets[count].address = (uint32_t)(v[0] << 24 | v[1] << 16 | v[2] << 8 | v[3]);
            d->targets[count].port = (uint16_t)v[4];
            d->targets[count].is_mdns = (uint8_t)(*p == 'm');
            count++;
        }
        while (*p && *p != '\r' && *p != '\n')
            p++;
        while (*p == '\r' || *p == '\n')
            p++;
    }
    return count;
}

/* Whether a saved server string ("name.local" or "name.local:port") names
 * this host, without regard to case. */
static int same_host(const unsigned char *server, const char *host)
{
    int i;

    for (i = 0; host[i]; i++) {
        char a = host[i], b;

        if (i >= server[0])
            return 0;
        b = (char)server[i + 1];
        if (a >= 'A' && a <= 'Z')
            a = (char)(a - 'A' + 'a');
        if (b >= 'A' && b <= 'Z')
            b = (char)(b - 'A' + 'a');
        if (a != b)
            return 0;
    }
    return i > 0 && (i == server[0] || server[i + 1] == ':');
}

/* Asks the driver for the servers of the network; keeps those that are
 * not saved, adds their rows. */
static void discover(ListHandle list, int saved_count, Handle saved)
{
    MambaDiscovery *d;
    CntrlParam cp;
    Found *found;
    Handle h;
    short ref;
    OSErr err;
    int i, j;

    forget_found(list);
    if ((err = OpenDriver("\p.Mamba", &ref)) != noErr) {
        show_error("\pThe Mamba extension is not installed. Error", err, 0);
        return;
    }
    if ((d = (MambaDiscovery *)NewPtrClear(sizeof(MambaDiscovery))) == NULL)
        return;
    d->target_count = (int16_t)bench_targets(d);
    memset(&cp, 0, sizeof(cp));
    cp.ioCRefNum = ref;
    cp.csCode = kMambaCsDiscover;
    memcpy(&cp.csParam[0], &d, sizeof(d));
    SetCursor(*GetCursor(watchCursor));
    PBControlSync((ParmBlkPtr)&cp);
    InitCursor();
    if (d->result < 0)
        show_error(d->result == memFullErr ? kMacTCPMemory
                                           : "\pThe network could not be searched. MacTCP error",
                   d->result, 0);
    if ((h = NewHandleClear(sizeof(Found))) != NULL) {
        HLock(h);
        found = (Found *)*h;
        for (i = 0; i < d->count; i++) {
            const MambaFoundServer *s = &d->servers[i];
            int known = 0;
            Cell cell;

            for (j = 0; j < saved_count && !known; j++) {
                const unsigned char *server = ((Servers *)*saved)->entries[j].server;

                known = parse_address(server) == s->address || same_host(server, s->host);
            }
            if (known)
                continue;
            found->servers[found->count++] = *s;
            cell.h = 0;
            cell.v = LAddRow(1, 0x7FFF, list);
            LSetCell((Ptr)s->mac_name + 1, s->mac_name[0], cell, list);
        }
        HUnlock(h);
        (*list)->refCon = (long)h;
    }
    DisposePtr((Ptr)d);
}

static void fill_list(ListHandle list)
{
    Handle h = servers_resource();
    int i, count = server_count(h);

    for (i = 0; i < count; i++) {
        LAddRow(1, 0x7FFF, list);
        set_row(list, i, &((Servers *)*h)->entries[i]);
    }
    if (h != NULL) {
        HLock(h);
        discover(list, count, h);
        HUnlock(h);
    }
}

/* Address of a ".local" name among the servers found, 0 if unknown. */
static uint32_t resolve_name(Handle found, const unsigned char *name)
{
    char text[64];
    int i, n = name[0];

    if (found == NULL)
        return 0;
    for (i = 1; i <= name[0]; i++)
        if (name[i] == ':')
            n = i - 1;
    if (n >= (int)sizeof(text))
        return 0;
    memcpy(text, name + 1, (size_t)n);
    text[n] = 0;
    for (i = 0; i < ((Found *)*found)->count; i++) {
        const char *host = ((Found *)*found)->servers[i].host;
        int k;

        for (k = 0; host[k] && text[k]; k++) {
            char a = host[k], b = text[k];

            if (a >= 'A' && a <= 'Z')
                a = (char)(a - 'A' + 'a');
            if (b >= 'A' && b <= 'Z')
                b = (char)(b - 'A' + 'a');
            if (a != b)
                break;
        }
        if (host[k] == 0 && text[k] == 0)
            return ((Found *)*found)->servers[i].address;
    }
    return 0;
}

/* Saves the entry at index, or appends it when index is -1; returns its
 * index, or -1 if the resource could not grow. */
static int save_server(int index, const ServerEntry *e)
{
    Handle h = servers_resource();
    int count = server_count(h);

    if (h == NULL)
        return -1;
    if (index < 0) {
        if (count >= kMaxServers)
            return -1;
        SetHandleSize(h, (Size)(sizeof(int16_t) + (count + 1) * sizeof(ServerEntry)));
        if (MemError() != noErr)
            return -1;
        index = count;
        ((Servers *)*h)->count = (int16_t)(count + 1);
    }
    ((Servers *)*h)->entries[index] = *e;
    ChangedResource(h);
    WriteResource(h);
    return index;
}

static void item_text(DialogPtr d, short item, unsigned char *text, int max)
{
    short type;
    Handle h;
    Rect r;
    Str255 s;

    GetDialogItem(d, item, &type, &h, &r);
    GetDialogItemText(h, s);
    copy_pstring(text, s, max);
}

static void set_item_text(DialogPtr d, short item, const unsigned char *text)
{
    short type;
    Handle h;
    Rect r;

    GetDialogItem(d, item, &type, &h, &r);
    SetDialogItemText(h, text);
}

/* Return and Enter confirm; in the password field, each character typed is
 * kept in the state and shown as a bullet, Backspace clears the field, and
 * command keys (paste) are ignored. */
static pascal Boolean connection_filter(DialogPtr d, EventRecord *event, INTEGER *item)
{
    DialogState *state = (DialogState *)GetWRefCon(d);
    char c;

    if (event->what != keyDown && event->what != autoKey)
        return false;
    c = (char)(event->message & charCodeMask);
    if (c == '\r' || c == 3) {
        *item = kConnectItem;
        return true;
    }
    if (((DialogRecord *)d)->editField + 1 != kPasswordItem || c == '\t')
        return false;
    if ((event->modifiers & cmdKey) != 0 || (unsigned char)c < ' ') {
        if (c == '\b') {
            state->password[0] = 0;
            set_item_text(d, kPasswordItem, "\p");
        }
        event->what = nullEvent;
    } else if (state->password[0] < sizeof(state->password) - 1) {
        state->password[++state->password[0]] = (unsigned char)c;
        event->message = (event->message & ~charCodeMask) | kBullet;
    } else {
        event->what = nullEvent;
    }
    return false;
}

/* Message, code, and the MacTCP error when the driver recorded one. */
static void show_error(ConstStringPtr message, long code, long net_error)
{
    Str255 number, net;
    DialogPtr d;
    INTEGER item = 0;
    GrafPtr port;

    NumToString(code, number);
    net[0] = 0;
    if (net_error != 0) {
        Str255 n;

        NumToString(net_error, n);
        memcpy(net + 1, " (MacTCP ", 9);
        memcpy(net + 10, n + 1, n[0]);
        net[10 + n[0]] = ')';
        net[0] = (unsigned char)(10 + n[0]);
    }
    ParamText(message, number, net, "\p");
    InitCursor();
    /* A modal dialog rather than StopAlert: an alert cannot draw the
     * version in a small font. Return and Enter give item 1, OK. */
    SysBeep(1);
    if ((d = GetNewDialog(kErrorDialogID, NULL, (WindowPtr)-1)) == NULL)
        return;
    GetPort(&port);
    SetPort(d);
    set_user_item(d, kErrorOutlineItem, (ProcPtr)draw_default_outline);
    set_user_item(d, kErrorVersionItem, (ProcPtr)draw_version);
    while (item != 1)
        ModalDialog(NULL, &item);
    DisposeDialog(d);
    SetPort(port);
}

/* Copies a Pascal string into a C field of the request. */
static void to_c(char *dst, const unsigned char *src, size_t size)
{
    size_t n = src[0] < size - 1 ? src[0] : size - 1;

    memcpy(dst, src + 1, n);
    dst[n] = 0;
}

/* Last MacTCP error of the connection, from the driver's statistics. */
static long net_error(short ref)
{
    CntrlParam cp;
    const MambaSmbStats *st = NULL;

    memset(&cp, 0, sizeof(cp));
    cp.ioCRefNum = ref;
    cp.csCode = kMambaCsSmbStats;
    if (PBStatusSync((ParmBlkPtr)&cp) != noErr)
        return 0;
    memcpy(&st, &cp.csParam[0], sizeof(st));
    return st != NULL ? st->net_error : 0;
}

/* Fills a request from entry e and the typed password, which is wiped. */
static void make_request(MambaConnect *request, const ServerEntry *e, DialogState *state)
{
    static const char kPort[] = ":445";
    ServerEntry resolved;
    const unsigned char *colon;
    uint32_t address;
    size_t n;

    memset(request, 0, sizeof(*request));
    /* A ".local" name: replaced by the address found, the port kept. */
    if (parse_address(e->server) == 0 && (address = resolve_name(state->found, e->server)) != 0) {
        resolved = *e;
        format_address(resolved.server, address, kDefaultPort);
        colon = memchr(e->server + 1, ':', e->server[0]);
        if (colon != NULL) {
            n = (size_t)(e->server + 1 + e->server[0] - colon);
            if (resolved.server[0] + n < sizeof(resolved.server)) {
                memcpy(resolved.server + 1 + resolved.server[0], colon, n);
                resolved.server[0] = (unsigned char)(resolved.server[0] + n);
            }
        }
        e = &resolved;
    }
    to_c(request->server, e->server, sizeof(request->server) - (sizeof(kPort) - 1));
    if (memchr(e->server + 1, ':', e->server[0]) == NULL) {
        n = strlen(request->server);
        memcpy(request->server + n, kPort, sizeof(kPort));
    }
    to_c(request->share, e->share, sizeof(request->share));
    to_c(request->user, e->user, sizeof(request->user));
    to_c(request->password, state->password, sizeof(request->password));
    memset(state->password, 0, sizeof(state->password));
}

/* Calls the driver with a request (and a second pointer for the share
 * list); shows the error and returns 0 on failure. */
static int call_driver(short code, MambaConnect *request, void *extra)
{
    MambaConnect *address = request;
    CntrlParam cp;
    short ref;
    OSErr err;

    err = OpenDriver("\p.Mamba", &ref);
    if (err != noErr) {
        memset(request->password, 0, sizeof(request->password));
        show_error("\pThe Mamba extension is not installed. Error", err, 0);
        return 0;
    }
    memset(&cp, 0, sizeof(cp));
    cp.ioCRefNum = ref;
    cp.csCode = code;
    memcpy(&cp.csParam[0], &address, sizeof(address));
    memcpy(&cp.csParam[2], &extra, sizeof(extra));
    SetCursor(*GetCursor(watchCursor));
    err = PBControlSync((ParmBlkPtr)&cp);
    memset(request->password, 0, sizeof(request->password));  /* the driver wipes it too */
    InitCursor();
    if (err == kUserNotAuthErr) {
        show_error("\pThe server refused the user name or the password. Error", err, 0);
        return 0;
    }
    if (err != noErr) {
        long net = net_error(ref);

        if (net == memFullErr)
            show_error(kMacTCPMemory, net, 0);
        else
            show_error("\pThe server could not be reached. Error", request->result, net);
        return 0;
    }
    if (code == kMambaCsConnect && request->mount != noErr) {
        show_error("\pThe volume could not be mounted. Error", request->mount, 0);
        return 0;
    }
    return 1;
}

static void close_session(void)
{
    CntrlParam cp;
    short ref;

    if (OpenDriver("\p.Mamba", &ref) != noErr)
        return;
    memset(&cp, 0, sizeof(cp));
    cp.ioCRefNum = ref;
    cp.csCode = kMambaCsCloseSession;
    PBControlSync((ParmBlkPtr)&cp);
}

/* State of the share dialog, reached through the window refCon. */
typedef struct SharesState {
    ListHandle list;
} SharesState;

static pascal void draw_share_list(DialogPtr d, INTEGER item)
{
    SharesState *state = (SharesState *)GetWRefCon(d);
    short type;
    Handle h;
    Rect r;

    (void)item;
    GetDialogItem(d, kListItem, &type, &h, &r);
    InsetRect(&r, -1, -1);
    FrameRect(&r);
    LUpdate(d->visRgn, state->list);
}

static pascal Boolean shares_filter(DialogPtr d, EventRecord *event, INTEGER *item)
{
    SharesState *state = (SharesState *)GetWRefCon(d);
    Point where;
    short type;
    Handle h;
    Rect r;

    if (event->what == keyDown && ((event->message & charCodeMask) == '\r' ||
                                   (event->message & charCodeMask) == 3)) {
        *item = kChooseItem;
        return true;
    }
    if (event->what != mouseDown)
        return false;
    where = event->where;
    GlobalToLocal(&where);
    GetDialogItem(d, kListItem, &type, &h, &r);
    r.right += 15;                                          /* scroll bar */
    if (!PtInRect(where, &r))
        return false;
    if (LClick(where, event->modifiers, state->list)) {
        *item = kChooseItem;                                /* double-click */
        return true;
    }
    event->what = nullEvent;
    return false;
}

/* Lets the user choose one of the shares, the one named like the saved
 * share selected first; returns its index, or -1. *skip receives the state
 * of the check box, unchecked at each opening. */
static int choose_share(const MambaShareList *shares, const unsigned char *saved, int *skip)
{
    SharesState state;
    DialogPtr d;
    GrafPtr port;
    INTEGER item = 0;
    short type;
    Handle h;
    Rect r, bounds;
    Point size;
    Cell cell;
    int i, chosen = -1;

    if ((d = GetNewDialog(kSharesDialogID, NULL, (WindowPtr)-1)) == NULL)
        return -1;
    GetPort(&port);
    SetPort(d);
    GetDialogItem(d, kListItem, &type, &h, &r);
    SetRect(&bounds, 0, 0, 1, 0);
    size.h = size.v = 0;
    state.list = LNew(&r, &bounds, size, 0, d, true, false, false, true);
    if (state.list == NULL) {
        DisposeDialog(d);
        SetPort(port);
        return -1;
    }
    (*state.list)->selFlags = lOnlyOne;
    for (i = 0; i < shares->count; i++) {
        cell.h = 0;
        cell.v = LAddRow(1, 0x7FFF, state.list);
        LSetCell((Ptr)shares->shares[i].mac_name + 1, shares->shares[i].mac_name[0], cell,
                 state.list);
    }
    cell.h = cell.v = 0;
    for (i = 0; i < shares->count; i++)
        if (strlen(shares->shares[i].name) == saved[0] &&
            memcmp(shares->shares[i].name, saved + 1, saved[0]) == 0)
            cell.v = (short)i;
    if (shares->count > 0)
        LSetSelect(true, cell, state.list);
    SetWRefCon(d, (long)&state);
    SetDialogItem(d, kListItem, userItem, (Handle)draw_share_list, &r);
    decorate(d, kSharesIconItem, kSharesOutlineItem, kSharesVersionItem);
    *skip = 0;
    for (;;) {
        ModalDialog(shares_filter, &item);
        if (item == kCancelItem)
            break;
        if (item == kSkipChecksItem) {
            GetDialogItem(d, kSkipChecksItem, &type, &h, &r);
            *skip = !*skip;
            SetControlValue((ControlHandle)h, (short)*skip);
            continue;
        }
        if (item != kChooseItem)
            continue;
        cell.h = cell.v = 0;
        if (LGetSelect(true, &cell, state.list)) {
            chosen = cell.v;
            break;
        }
        SysBeep(1);
    }
    LDispose(state.list);
    DisposeDialog(d);
    SetPort(port);
    return chosen;
}

/* Lists the server's shares in a session kept open, then connects the share
 * chosen in that session. Returns 1 when the volume is mounted, e->share
 * then holding the share. The list is shown even for a single share: it
 * carries the choice of unchecked replies. */
static int browse_and_connect(ServerEntry *e, DialogState *state)
{
    MambaConnect request;
    MambaShareList *shares;
    int chosen, skip = 0, ok = 0;

    if ((shares = (MambaShareList *)NewPtrClear(sizeof(MambaShareList))) == NULL) {
        memset(state->password, 0, sizeof(state->password));
        show_error("\pNot enough memory to list the shares. Error", memFullErr, 0);
        return 0;
    }
    make_request(&request, e, state);
    if (!call_driver(kMambaCsListShares, &request, shares)) {
        DisposePtr((Ptr)shares);
        return 0;
    }
    if (shares->count == 0) {
        close_session();
        show_error("\pThe server offers no share to this user. Shares", shares->total, 0);
    } else if ((chosen = choose_share(shares, e->share, &skip)) < 0) {
        close_session();
    } else {
        unsigned char name[32];

        name[0] = (unsigned char)strlen(shares->shares[chosen].name);
        memcpy(name + 1, shares->shares[chosen].name, name[0]);
        copy_pstring(e->share, name, sizeof(e->share));
        to_c(request.share, e->share, sizeof(request.share));
        request.skip_reply_checks = skip ? kMambaSkipReplyChecks : 0;
        ok = call_driver(kMambaCsConnect, &request, NULL);
        if (!ok)
            close_session();
    }
    DisposePtr((Ptr)shares);
    return ok;
}

/* Guest or registered user, as in AppleShare's login dialog: a guest has
 * no user name nor password, whose items are hidden. */
static void show_login_kind(DialogPtr d, int guest)
{
    short type, i;
    Handle h;
    Rect r;

    GetDialogItem(d, kGuestItem, &type, &h, &r);
    SetControlValue((ControlHandle)h, (short)guest);
    GetDialogItem(d, kRegisteredItem, &type, &h, &r);
    SetControlValue((ControlHandle)h, (short)!guest);
    if (guest)
        SelectDialogItemText(d, kServerItem, 0, 32767);     /* off the hidden fields */
    for (i = kUserLabelItem; i <= kPasswordItem; i++) {
        if (guest)
            HideDialogItem(d, i);
        else
            ShowDialogItem(d, i);
    }
}

/* Connection dialog on entry e (saved at index, or new when -1); returns
 * kDialogRetry after a failed connection, the entry keeping what was typed.
 * *guest holds the login kind across the openings of the dialog; a guest
 * entry is saved with an empty user name. */
static int run_dialog_once(ServerEntry *e, int index, Handle found, int retry, int *guest)
{
    DialogState state;
    DialogPtr d;
    INTEGER item = 0;
    int outcome = kDialogCancelled;

    memset(&state, 0, sizeof(state));
    state.found = found;
    if ((d = GetNewDialog(kDialogID, NULL, (WindowPtr)-1)) == NULL)
        return kDialogCancelled;
    SetWRefCon(d, (long)&state);
    decorate(d, kIconItem, kOutlineItem, kVersionItem);
    set_item_text(d, kServerItem, e->server);
    set_item_text(d, kUserItem, e->user);
    if (index < 0)
        HideDialogItem(d, kForgetItem);
    SelectDialogItemText(d, e->server[0] == 0 ? kServerItem
                            : e->user[0] == 0 && !retry ? kUserItem : kPasswordItem, 0, 32767);
    if (kGuestLogin)
        show_login_kind(d, *guest);
    for (;;) {
        ModalDialog(connection_filter, &item);
        if (item == kCancelItem)
            break;
        if (kGuestLogin && (item == kGuestItem || item == kRegisteredItem)) {
            *guest = item == kGuestItem;
            show_login_kind(d, *guest);
            if (!*guest)
                SelectDialogItemText(d, kUserItem, 0, 32767);
            continue;
        }
        if (item == kForgetItem) {
            outcome = kDialogForget;
            break;
        }
        if (item != kConnectItem)
            continue;
        item_text(d, kServerItem, e->server, sizeof(e->server));
        if (*guest) {
            e->user[0] = 0;
            memset(state.password, 0, sizeof(state.password));
        } else {
            item_text(d, kUserItem, e->user, sizeof(e->user));
        }
        if (e->server[0] != 0) {
            outcome = kDialogConnected;
            break;
        }
        SysBeep(1);
    }
    DisposeDialog(d);
    if (outcome == kDialogConnected && !browse_and_connect(e, &state))
        outcome = kDialogRetry;
    memset(state.password, 0, sizeof(state.password));
    return outcome;
}

/* The dialog, opened again after each failure until a connection, Cancel
 * or Forget. */
static int run_dialog(ServerEntry *e, int index, Handle found)
{
    int guest = kGuestLogin && index >= 0 && e->server[0] != 0 && e->user[0] == 0;
    int outcome = run_dialog_once(e, index, found, 0, &guest);

    while (outcome == kDialogRetry)
        outcome = run_dialog_once(e, index, found, 1, &guest);
    return outcome;
}

/* Removes the saved server at index, and its row. */
static void forget_server(ListHandle list, int index)
{
    Handle h = servers_resource();
    Servers *s;
    int count = server_count(h);

    if (h == NULL || index < 0 || index >= count)
        return;
    s = (Servers *)*h;
    memmove(&s->entries[index], &s->entries[index + 1],
            (size_t)(count - index - 1) * sizeof(ServerEntry));
    s->count = (int16_t)(count - 1);
    SetHandleSize(h, (Size)(sizeof(int16_t) + (count - 1) * sizeof(ServerEntry)));
    ChangedResource(h);
    WriteResource(h);
    LDelRow(1, (short)index, list);
}

/* Removes a server found from the list, once it has been saved. */
static void drop_found(ListHandle list, int saved_count, int found_index)
{
    Handle h = found_handle(list);
    Found *found;

    if (h == NULL || found_index < 0 || found_index >= ((Found *)*h)->count)
        return;
    found = (Found *)*h;
    memmove(&found->servers[found_index], &found->servers[found_index + 1],
            (size_t)(found->count - found_index - 1) * sizeof(MambaFoundServer));
    found->count--;
    LDelRow(1, (short)(saved_count + found_index), list);
}

static void button(ListHandle list, long p2)
{
    ServerEntry entry;
    Handle h, owner;
    Cell cell;
    int index = -1, found_index = -1, saved, saved_count, outcome;

    memset(&entry, 0, sizeof(entry));
    h = servers_resource();
    saved_count = server_count(h);
    if ((owner = GetResource('STR ', kOwnerNameID)) != NULL)
        copy_pstring(entry.user, (unsigned char *)*owner, sizeof(entry.user));  /* Chooser user name */
    cell.h = cell.v = 0;
    if ((p2 & 0xFF) == kLeftButton && LGetSelect(true, &cell, list)) {
        if (cell.v < saved_count) {
            index = cell.v;
            entry = ((Servers *)*h)->entries[index];
        } else if (found_handle(list) != NULL &&
                   cell.v - saved_count < ((Found *)*found_handle(list))->count) {
            const MambaFoundServer *s =
                &((Found *)*found_handle(list))->servers[cell.v - saved_count];

            found_index = cell.v - saved_count;
            format_address(entry.server, s->address, s->port);
        }
    }
    outcome = run_dialog(&entry, index, found_handle(list));
    if (outcome == kDialogForget) {
        forget_server(list, index);
        return;
    }
    if (outcome != kDialogConnected)
        return;
    saved = save_server(index, &entry);
    if (saved >= 0 && index < 0) {
        drop_found(list, saved_count, found_index);
        LAddRow(1, (short)saved, list);                     /* after the saved rows */
    }
    if (saved >= 0)
        set_row(list, saved, &entry);
}

pascal OSErr mamba_chooser(short message, short caller, StringPtr object, StringPtr zone,
                           long p1, long p2)
{
    RETRO68_RELOCATE();
    (void)caller;
    (void)object;
    (void)zone;
    if (message == kFillListMsg)
        fill_list((ListHandle)p1);
    else if (message == kButtonMsg)
        button((ListHandle)p1, p2);
    else if (message == kTerminateMsg)
        forget_found((ListHandle)p1);
    return noErr;
}
