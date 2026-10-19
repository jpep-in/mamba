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
 * server, "New..." on an empty one; the request goes to the .Mamba driver
 * (Control 129), which connects and mounts the volume. A connection that
 * succeeds is saved, "Forget" removes a saved server. "Shares..." asks the
 * driver for the server's shares (Control 130), which keeps the session
 * open: the share chosen is then connected without a second login.
 */
#include <Multiverse.h>                 /* List Manager, absent from the other headers */
#include <Retro68Runtime.h>

#include <stdint.h>
#include <string.h>

#include "mamba_api.h"

enum {
    kButtonMsg = 19, kFillListMsg = 13,         /* Inside Macintosh IV-217 */
    kLeftButton = 1, kRightButton = 2,
    kDeviceID = 0x4D62,
    kVersion = 2,
    /* Resources of the device file: IDs -4080 to -4065 (IV-221). */
    kServersID = -4080, kDialogID = -4080, kAlertID = -4079, kSharesDialogID = -4078,
    kOwnerNameID = -16096,                      /* 'STR ' of the System file */
    kMaxServers = 32,
    kDefaultPort = 445,
    kBullet = 0xA5,                             /* MacRoman */
    kUserNotAuthErr = -5023                     /* afpUserNotAuth, from Control 129 (mamba_api.h) */
};

/* Items of the connection dialog (DITL -4080). */
enum {
    kConnectItem = 1, kCancelItem = 2,
    kServerItem = 4, kShareItem = 6, kUserItem = 8, kPasswordItem = 10,
    kSharesItem = 11, kForgetItem = 12
};

/* Items of the share dialog (DITL -4078). */
enum { kChooseItem = 1, kListItem = 3 };

/* Outcome of the connection dialog. */
enum { kDialogCancelled, kDialogConnected, kDialogForget, kDialogShares };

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

static void fill_list(ListHandle list)
{
    Handle h = servers_resource();
    int i, count = server_count(h);

    for (i = 0; i < count; i++) {
        LAddRow(1, 0x7FFF, list);
        set_row(list, i, &((Servers *)*h)->entries[i]);
    }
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
    StopAlert(kAlertID, NULL);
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
    size_t n;

    memset(request, 0, sizeof(*request));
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
        show_error("\pThe server could not be reached. Error", request->result, net_error(ref));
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

/* Lets the user choose one of the shares; returns its index, or -1. */
static int choose_share(const MambaShareList *shares)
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
    if (shares->count > 0)
        LSetSelect(true, cell, state.list);
    SetWRefCon(d, (long)&state);
    SetDialogItem(d, kListItem, userItem, (Handle)draw_share_list, &r);
    for (;;) {
        ModalDialog(shares_filter, &item);
        if (item == kCancelItem)
            break;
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

/* "Shares...": lists the server's shares in a session kept open, then
 * connects the share chosen in that session. Returns 1 when the volume is
 * mounted, e->share then holding the share. */
static int browse_and_connect(ServerEntry *e, DialogState *state)
{
    MambaConnect request;
    MambaShareList *shares;
    int chosen, ok = 0;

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
    } else if ((chosen = choose_share(shares)) < 0) {
        close_session();
    } else {
        unsigned char name[32];

        name[0] = (unsigned char)strlen(shares->shares[chosen].name);
        memcpy(name + 1, shares->shares[chosen].name, name[0]);
        copy_pstring(e->share, name, sizeof(e->share));
        to_c(request.share, e->share, sizeof(request.share));
        ok = call_driver(kMambaCsConnect, &request, NULL);
        if (!ok)
            close_session();
    }
    DisposePtr((Ptr)shares);
    return ok;
}

/* Connection dialog on entry e (saved at index, or new when -1). */
static int run_dialog(ServerEntry *e, int index)
{
    DialogState state;
    MambaConnect request;
    DialogPtr d;
    INTEGER item = 0;
    int outcome = kDialogCancelled;

    memset(&state, 0, sizeof(state));
    if ((d = GetNewDialog(kDialogID, NULL, (WindowPtr)-1)) == NULL)
        return kDialogCancelled;
    SetWRefCon(d, (long)&state);
    set_item_text(d, kServerItem, e->server);
    set_item_text(d, kShareItem, e->share);
    set_item_text(d, kUserItem, e->user);
    if (index < 0)
        HideDialogItem(d, kForgetItem);
    SelectDialogItemText(d, e->server[0] == 0 ? kServerItem : kPasswordItem, 0, 32767);
    for (;;) {
        ModalDialog(connection_filter, &item);
        if (item == kCancelItem)
            break;
        if (item == kForgetItem) {
            outcome = kDialogForget;
            break;
        }
        if (item != kConnectItem && item != kSharesItem)
            continue;
        item_text(d, kServerItem, e->server, sizeof(e->server));
        item_text(d, kShareItem, e->share, sizeof(e->share));
        item_text(d, kUserItem, e->user, sizeof(e->user));
        if (e->server[0] != 0 && (item == kSharesItem || e->share[0] != 0)) {
            outcome = item == kSharesItem ? kDialogShares : kDialogConnected;
            break;
        }
        SysBeep(1);
    }
    DisposeDialog(d);
    if (outcome == kDialogConnected)
        outcome = (make_request(&request, e, &state),
                   call_driver(kMambaCsConnect, &request, NULL)) ? kDialogConnected
                                                                 : kDialogCancelled;
    else if (outcome == kDialogShares)
        outcome = browse_and_connect(e, &state) ? kDialogConnected : kDialogCancelled;
    memset(state.password, 0, sizeof(state.password));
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

static void button(ListHandle list, long p2)
{
    ServerEntry entry;
    Handle h;
    Cell cell;
    int index = -1, saved, outcome;

    memset(&entry, 0, sizeof(entry));
    cell.h = cell.v = 0;
    if ((p2 & 0xFF) == kLeftButton && LGetSelect(true, &cell, list)) {
        h = servers_resource();
        if (cell.v < server_count(h)) {
            index = cell.v;
            entry = ((Servers *)*h)->entries[index];
        }
    } else if ((h = GetResource('STR ', kOwnerNameID)) != NULL) {
        copy_pstring(entry.user, (unsigned char *)*h, sizeof(entry.user));  /* Chooser user name */
    }
    outcome = run_dialog(&entry, index);
    if (outcome == kDialogForget) {
        forget_server(list, index);
        return;
    }
    if (outcome != kDialogConnected)
        return;
    saved = save_server(index, &entry);
    if (saved >= 0 && index < 0)
        LAddRow(1, 0x7FFF, list);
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
    return noErr;
}
