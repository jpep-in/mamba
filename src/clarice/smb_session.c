/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-2.0-or-later
 *
 * Commands that reach a server or change the extension's state: discover,
 * shares, mount, close and uninstall. They fill the requests of
 * mamba_api.h as the Chooser does (src/chooser/chooser.c): the server is
 * "a.b.c.d:port", a guest has an empty user and password, and the driver
 * wipes the password from the request.
 */
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "smb.h"

enum { kSmbPort = 445, kMdnsPort = 5353, kNbnsPort = 137, kUserNotAuthErr = -5023 };

typedef unsigned long ulong;

/* The Core exports malloc but not calloc. */
static void *zeroed(unsigned long size)
{
    void *p = malloc(size);

    if (p != NULL)
        memset(p, 0, size);
    return p;
}

static void format_address(char *out, long cap, uint32_t address, unsigned port)
{
    snprintf(out, (size_t)cap, "%lu.%lu.%lu.%lu:%u", (ulong)(address >> 24) & 255,
             (ulong)(address >> 16) & 255, (ulong)(address >> 8) & 255, (ulong)address & 255,
             port);
}

/* Dotted address, with an optional ":port" (port 0 if none); 0 if text is
 * not an IPv4 address. */
static int parse_address(const char *text, uint32_t *address, unsigned *port)
{
    unsigned long part = 0, value = 0;
    int dots = 0, digits = 0;
    const char *p;

    for (p = text; *p && *p != ':'; p++) {
        if (*p == '.') {
            if (digits == 0 || ++dots > 3 || part > 255)
                return 0;
            value = value << 8 | part;
            part = 0;
            digits = 0;
        } else if (*p >= '0' && *p <= '9' && digits < 3) {
            part = part * 10 + (unsigned long)(*p - '0');
            digits++;
        } else {
            return 0;
        }
    }
    if (dots != 3 || digits == 0 || part > 255)
        return 0;
    *address = (uint32_t)(value << 8 | part);
    *port = 0;
    if (*p == ':') {
        char *end;
        long n = strtol(p + 1, &end, 10);

        if (*end != 0 || n < 1 || n > 65535)
            return 0;
        *port = (unsigned)n;
    }
    return 1;
}

static char lower(char c)
{
    return c >= 'A' && c <= 'Z' ? (char)(c - 'A' + 'a') : c;
}

/* Whether the first length characters of a are b, without regard to the
 * case of ASCII letters. */
static int same_text(const char *a, const char *b, long length)
{
    long i;

    if (strlen(b) != (size_t)length)
        return 0;
    for (i = 0; i < length; i++)
        if (lower(a[i]) != lower(b[i]))
            return 0;
    return 1;
}

/* Address of a server named by the discovery of the subnet: its ".local"
 * name, with or without the suffix, or its NetBIOS name. */
static int resolve_name(short ref, const char *name, uint32_t *address, unsigned *port)
{
    MambaDiscovery *d = zeroed(sizeof(MambaDiscovery));
    const char *colon = strchr(name, ':');
    long length = colon ? colon - name : (long)strlen(name);
    int i, found = 0;

    if (d == NULL)
        return 0;
    *port = 0;
    if (colon != NULL) {
        char *end;
        long n = strtol(colon + 1, &end, 10);

        if (*end != 0 || n < 1 || n > 65535) {
            free(d);
            return 0;
        }
        *port = (unsigned)n;
    }
    mamba_control(ref, kMambaCsDiscover, d, NULL);
    for (i = 0; i < d->count && !found; i++) {
        const MambaFoundServer *s = &d->servers[i];
        char host[64], netbios[32];
        char *dot;
        int match;

        strncpy(host, s->host, sizeof(host) - 1);
        host[sizeof(host) - 1] = 0;
        pstring_to_c(netbios, sizeof(netbios), s->mac_name);
        match = same_text(name, host, length) || same_text(name, netbios, length);
        dot = strrchr(host, '.');
        if (!match && dot != NULL && strlen(dot) == 6 && same_text(dot, ".local", 6)) {
            *dot = 0;                                   /* "name" for "name.local" */
            match = same_text(name, host, length);
        }
        if (match) {
            *address = s->address;
            if (*port == 0)
                *port = s->port;
            found = 1;
        }
    }
    free(d);
    return found;
}

/* "a.b.c.d:port" of a server given as an address or a name. */
static int server_string(short ref, const char *text, char *out, long cap)
{
    uint32_t address;
    unsigned port;

    if (!parse_address(text, &address, &port)) {
        if (!resolve_name(ref, text, &address, &port)) {
            out_fmt(2, "smb: %s is neither an IPv4 address nor a server found on the "
                       "network.\n", text);
            return -1;
        }
    }
    format_address(out, cap, address, port ? port : kSmbPort);
    return 0;
}

/* Options shared by shares and mount. */
typedef struct Login {
    const char *server;
    const char *share;
    const char *user;
    int password_stdin;
    int skip_checks;
    int saved;          /* -s N: saved server of the Chooser entry, 0 if none */
} Login;

static int parse_login(int argc, char **argv, Login *login, int for_mount)
{
    int i;

    memset(login, 0, sizeof(*login));
    for (i = 2; i < argc; i++) {
        if (strcmp(argv[i], "-u") == 0 && i + 1 < argc) {
            login->user = argv[++i];
        } else if (strcmp(argv[i], "--password-stdin") == 0) {
            login->password_stdin = 1;
        } else if (for_mount && strcmp(argv[i], "--no-reply-check") == 0) {
            login->skip_checks = 1;
        } else if (for_mount && strcmp(argv[i], "-s") == 0 && i + 1 < argc) {
            login->saved = atoi(argv[++i]);
            if (login->saved < 1)
                return -1;
        } else if (argv[i][0] == '-') {
            return -1;
        } else if (login->server == NULL && !login->saved) {
            login->server = argv[i];
        } else if (for_mount && login->share == NULL) {
            login->share = argv[i];
        } else {
            return -1;
        }
    }
    if (login->server == NULL && !login->saved)
        return -1;
    return 0;
}

/* Fills the request; the password, if any, is the first line of standard
 * input. A registered user needs --password-stdin, as Clarice's ftp does. */
static int make_request(short ref, const Login *login, MambaConnect *request)
{
    char server[32], share[32], user[32];

    memset(request, 0, sizeof(*request));
    server[0] = share[0] = user[0] = 0;
    if (login->saved) {
        if (saved_server(login->saved, server, share, user))
            return -1;
    }
    if (login->server != NULL)
        strncpy(server, login->server, sizeof(server) - 1);
    if (login->share != NULL)
        strncpy(share, login->share, sizeof(share) - 1);
    if (login->user != NULL)
        strncpy(user, login->user, sizeof(user) - 1);
    server[sizeof(server) - 1] = share[sizeof(share) - 1] = user[sizeof(user) - 1] = 0;
    if (user[0] != 0 && !login->password_stdin) {
        out_text(2, "smb: a user needs --password-stdin; for instance\n"
                    "    stty -echo && smb mount SERVER SHARE -u USER --password-stdin\n");
        return -1;
    }
    if (user[0] == 0 && login->password_stdin) {
        out_text(2, "smb: --password-stdin needs a user (-u USER).\n");
        return -1;
    }
    if (server_string(ref, server, request->server, sizeof(request->server)))
        return -1;
    strcpy(request->share, share);
    strcpy(request->user, user);
    if (login->password_stdin) {
        if (cli_isatty(0))
            out_text(2, "Password: ");
        if (read_line(request->password, sizeof(request->password)) < 0) {
            memset(request->password, 0, sizeof(request->password));
            out_text(2, "\nsmb: no password read, or longer than 63 characters.\n");
            return -1;
        }
        if (cli_isatty(0))
            out_text(2, "\n");
    }
    return 0;
}

/* Message for a failed connection, as the Chooser words it. */
static void report_failure(short ref, OSErr err, const MambaConnect *request, int mounting)
{
    const MambaSmbStats *s = mamba_status(ref, kMambaCsSmbStats);
    long net = s != NULL ? (long)s->net_error : 0;

    if (err == nsDrvErr)
        out_text(2, "smb: Mamba is off until the next restart (smb uninstall).\n");
    else if (err == kUserNotAuthErr)
        out_fmt(2, "smb: the server refused the user name or the password (%d).\n", (int)err);
    else if (err != noErr && request->result == -EISCONN && mounting)
        out_text(2, "smb: a share is already mounted; Mamba mounts one share at a\n"
                    "time. Unmount it first (smb umount).\n");
    else if (err != noErr && request->result == -EISCONN)
        out_text(2, "smb: a share is mounted, and Mamba keeps a single SMB session;\n"
                    "unmount it first (smb umount) to list shares.\n");
    else if (err != noErr && net == memFullErr)
        out_text(2, "smb: MacTCP has not enough memory to open a connection (-108).\n");
    else if (err != noErr)
        out_fmt(2, "smb: the server could not be reached (error %ld, MacTCP %ld).\n",
                (long)request->result, net);
    else if (mounting)
        out_fmt(2, "smb: the volume could not be mounted (%d).\n", (int)request->mount);
}

static int open_or_say(short *ref)
{
    if (mamba_open(ref) == noErr)
        return 0;
    out_text(2, "smb: Mamba is not installed.\n");
    return -1;
}

/* A session open without a mounted volume belongs to a listing of shares in
 * progress, most likely in the Chooser's dialog: opening another would end
 * it under the Chooser, so the command refuses instead. */
static int session_in_use(short ref)
{
    const MambaSmbStats *s = mamba_status(ref, kMambaCsSmbStats);
    char name[32];

    if (s == NULL || !s->connected || mamba_volume(0, name, sizeof(name), NULL) == 0)
        return 0;
    out_text(2, "smb: another program is listing the shares of a server, most\n"
                "likely the Chooser. Close its dialog, or end that session\n"
                "with smb close.\n");
    return 1;
}

static OSErr list_shares(short ref, MambaConnect *request, MambaShareList *list)
{
    OSErr err = mamba_control(ref, kMambaCsListShares, request, list);

    memset(request->password, 0, sizeof(request->password));
    if (err != noErr)
        report_failure(ref, err, request, 0);
    return err;
}

static void print_shares(const MambaShareList *list, int numbered)
{
    char name[32];
    int i;

    for (i = 0; i < list->count; i++) {
        pstring_to_c(name, sizeof(name), list->shares[i].mac_name);
        if (numbered)
            out_fmt(1, "%3d  %s\n", i + 1, name);
        else
            out_fmt(1, "%s\n", name);
    }
    if (list->total > list->count)
        out_fmt(1, "(%d of %d shares shown)\n", (int)list->count, (int)list->total);
}

int cmd_shares(int argc, char **argv)
{
    MambaConnect request;
    MambaShareList *list;
    Login login;
    short ref;
    OSErr err;

    if (parse_login(argc, argv, &login, 0) || login.saved)
        return usage("shares SERVER [-u USER --password-stdin]");
    if (open_or_say(&ref) || session_in_use(ref))
        return kExitError;
    if (make_request(ref, &login, &request))
        return kExitError;
    list = zeroed(sizeof(MambaShareList));
    if (list == NULL) {
        memset(request.password, 0, sizeof(request.password));
        out_text(2, "smb: not enough memory.\n");
        return kExitError;
    }
    err = list_shares(ref, &request, list);
    if (err == noErr) {
        print_shares(list, 0);
        mamba_control(ref, kMambaCsCloseSession, NULL, NULL);
    }
    free(list);
    return err == noErr ? kExitOk : kExitError;
}

/* Without a share: lists the shares, asks for one and connects it in the
 * session the listing opened, without a second login. */
static int choose_share(short ref, MambaConnect *request)
{
    MambaShareList *list = zeroed(sizeof(MambaShareList));
    char answer[16];
    long n;
    char *end;
    const char *name;

    if (list == NULL) {
        memset(request->password, 0, sizeof(request->password));
        out_text(2, "smb: not enough memory.\n");
        return -1;
    }
    if (list_shares(ref, request, list) != noErr) {
        free(list);
        return -1;
    }
    if (list->count == 0) {
        out_text(2, "smb: the server has no disk share.\n");
        goto cancel;
    }
    print_shares(list, 1);
    out_text(1, "Share number: ");
    if (read_line(answer, sizeof(answer)) < 0)
        goto cancel;
    n = strtol(answer, &end, 10);
    if (*end != 0 || n < 1 || n > list->count) {
        out_text(2, "smb: no such share.\n");
        goto cancel;
    }
    name = list->shares[n - 1].name;
    if (strlen(name) >= sizeof(request->share)) {
        out_text(2, "smb: the share name is longer than 31 bytes.\n");
        goto cancel;
    }
    strcpy(request->share, name);
    free(list);
    return 0;
cancel:
    mamba_control(ref, kMambaCsCloseSession, NULL, NULL);
    free(list);
    return -1;
}

int cmd_mount(int argc, char **argv)
{
    static const char synopsis[] =
        "mount SERVER [SHARE] [-u USER --password-stdin] [--no-reply-check]\n"
        "       smb mount -s N [--password-stdin] [--no-reply-check]";
    MambaConnect request;
    Login login;
    char volume[32];
    short ref;
    OSErr err;

    if (parse_login(argc, argv, &login, 1))
        return usage(synopsis);
    if (open_or_say(&ref) || session_in_use(ref))
        return kExitError;
    if (make_request(ref, &login, &request))
        return kExitError;
    if (request.share[0] == 0 && choose_share(ref, &request))
        return kExitError;
    request.skip_reply_checks = login.skip_checks ? kMambaSkipReplyChecks : 0;
    err = mamba_control(ref, kMambaCsConnect, &request, NULL);
    memset(request.password, 0, sizeof(request.password));
    if (err != noErr || request.mount != noErr) {
        report_failure(ref, err, &request, 1);
        return kExitError;
    }
    if (mamba_volume(0, volume, sizeof(volume), NULL) != 0) {
        /* Connected, yet no volume: say so rather than report success. */
        out_text(2, "smb: connected, but no volume appeared.\n");
        return kExitError;
    }
    out_fmt(1, "mounted: /mnt/%s\n", volume);
    if (login.skip_checks)
        out_text(1, "The signatures of the server's replies are not checked.\n");
    return kExitOk;
}

int cmd_close(int argc, char **argv)
{
    short ref;
    OSErr err;

    (void)argv;
    if (argc != 2)
        return usage("close");
    if (open_or_say(&ref))
        return kExitError;
    err = mamba_control(ref, kMambaCsCloseSession, NULL, NULL);
    if (err != noErr) {
        out_fmt(2, "smb: the session could not be closed (%d).\n", (int)err);
        return kExitError;
    }
    return kExitOk;
}

/* umount [VOLUME]: the Finder closes its Desktop file, calls Eject, then
 * UnmountVol (docs/en/notes/fn-02); Eject changes nothing on a Mamba
 * volume, so UnmountVol alone is called. Clarice's own umount accepts
 * native HFS volumes only. */
int cmd_umount(int argc, char **argv)
{
    ParamBlockRec pb;
    char name[32], given[40];
    const char *wanted = NULL;
    short vref = 0;
    int n;
    size_t length;
    OSErr err;

    if (argc == 3) {
        /* "temoin", "/mnt/temoin" or "/mnt/temoin/" */
        strncpy(given, strncmp(argv[2], "/mnt/", 5) == 0 ? argv[2] + 5 : argv[2],
                sizeof(given) - 1);
        given[sizeof(given) - 1] = 0;
        length = strlen(given);
        if (length > 0 && given[length - 1] == '/')
            given[length - 1] = 0;
        wanted = given;
    } else if (argc != 2) {
        return usage("umount [VOLUME]");
    }
    for (n = 0; mamba_volume(n, name, sizeof(name), &vref) == 0; n++)
        if (wanted == NULL || same_text(wanted, name, (long)strlen(wanted)))
            break;
    if (mamba_volume(n, name, sizeof(name), &vref) != 0) {
        out_text(2, wanted ? "smb: no Mamba volume has that name.\n"
                           : "smb: no Mamba volume is mounted.\n");
        return kExitError;
    }
    memset(&pb, 0, sizeof(pb));
    pb.volumeParam.ioVRefNum = vref;
    err = PBUnmountVol(&pb);
    if (err == fBsyErr) {
        out_fmt(2, "smb: a file of /mnt/%s is open, such as the Finder's Desktop\n"
                   "file under MultiFinder; drag the volume to the Trash.\n", name);
        return kExitError;
    }
    if (err != noErr) {
        out_fmt(2, "smb: /mnt/%s could not be unmounted (%d).\n", name, (int)err);
        return kExitError;
    }
    out_fmt(1, "unmounted: /mnt/%s\n", name);
    return kExitOk;
}

int cmd_uninstall(int argc, char **argv)
{
    CntrlParam cp;
    short ref, unhooked;
    OSErr err;

    (void)argv;
    if (argc != 2)
        return usage("uninstall");
    if (open_or_say(&ref))
        return kExitError;
    memset(&cp, 0, sizeof(cp));
    cp.ioCRefNum = ref;
    cp.csCode = kMambaCsUninstall;
    err = PBControlSync((ParmBlkPtr)&cp);
    if (err == fBsyErr) {
        out_text(2, "smb: a Mamba volume is mounted; unmount it first.\n");
        return kExitError;
    }
    if (err != noErr) {
        out_fmt(2, "smb: Mamba could not be uninstalled (%d).\n", (int)err);
        return kExitError;
    }
    unhooked = cp.csParam[0];
    out_text(1, unhooked ? "Mamba is off until the next restart: no share can be mounted,\n"
                           "from smb or the Chooser. Restart to turn it on again.\n"
                         : "Mamba passes every request on until the next restart: another\n"
                           "file system is chained above it.\n");
    return kExitOk;
}

/* discover [-t SECONDS] [ADDRESS[:PORT][/mdns|/nbns]...]: without a suffix,
 * an address is asked by both protocols at their usual ports. */
static int add_target(MambaDiscovery *d, const char *text)
{
    char address[40];
    const char *slash = strchr(text, '/');
    long length = slash ? slash - text : (long)strlen(text);
    uint32_t value;
    unsigned port;
    int mdns = 1, nbns = 1;

    if (length >= (long)sizeof(address))
        return -1;
    memcpy(address, text, (size_t)length);
    address[length] = 0;
    if (slash != NULL) {
        mdns = strcmp(slash, "/mdns") == 0;
        nbns = strcmp(slash, "/nbns") == 0;
        if (!mdns && !nbns)
            return -1;
    }
    if (!parse_address(address, &value, &port) || (port != 0 && slash == NULL))
        return -1;
    if (d->target_count + mdns + nbns > kMambaMaxTargets)
        return -1;
    if (mdns) {
        MambaTarget *t = &d->targets[d->target_count++];

        t->address = value;
        t->port = (uint16_t)(port ? port : kMdnsPort);
        t->is_mdns = 1;
    }
    if (nbns) {
        MambaTarget *t = &d->targets[d->target_count++];

        t->address = value;
        t->port = (uint16_t)(port ? port : kNbnsPort);
        t->is_mdns = 0;
    }
    return 0;
}

int cmd_discover(int argc, char **argv)
{
    static const char synopsis[] = "discover [-t SECONDS] [ADDRESS[:PORT][/mdns|/nbns]...]";
    static const char *const by[] = { "", "mDNS", "NetBIOS", "mDNS, NetBIOS" };
    MambaDiscovery *d;
    short ref;
    int i, status = kExitOk;

    d = zeroed(sizeof(MambaDiscovery));
    if (d == NULL) {
        out_text(2, "smb: not enough memory.\n");
        return kExitError;
    }
    for (i = 2; i < argc; i++) {
        if (strcmp(argv[i], "-t") == 0 && i + 1 < argc) {
            char *end;
            long seconds = strtol(argv[++i], &end, 10);

            if (*end != 0 || seconds < 1 || seconds > 60) {
                free(d);
                return usage(synopsis);
            }
            d->listen_ticks = (int16_t)(seconds * 60);          /* ticks: 1/60 s */
        } else if (add_target(d, argv[i])) {
            free(d);
            return usage(synopsis);
        }
    }
    if (open_or_say(&ref)) {
        free(d);
        return kExitError;
    }
    mamba_control(ref, kMambaCsDiscover, d, NULL);
    if (d->result < 0) {
        out_fmt(2, "smb: the search failed (%d).\n", (int)d->result);
        status = kExitError;
    } else {
        for (i = 0; i < d->count; i++) {
            const MambaFoundServer *s = &d->servers[i];
            char address[24], name[32];

            format_address(address, sizeof(address), s->address, s->port);
            pstring_to_c(name, sizeof(name), s->mac_name);
            out_fmt(1, "%-21s %s%s%s%s (%s)\n", address, name, s->host[0] ? " [" : "", s->host,
                    s->host[0] ? "]" : "", by[s->found_by & 3]);
        }
        char took[16];

        format_seconds(took, sizeof(took), (long)d->ticks);
        out_fmt(1, "%d server%s found in %s.\n", (int)d->count, d->count == 1 ? "" : "s", took);
    }
    free(d);
    return status;
}
