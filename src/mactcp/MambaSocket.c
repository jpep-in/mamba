/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Sockets TCP/IPv4 non bloquantes pour libsmb2, sur MambaNet (MacTCP
 * asynchrone). Voir src/smb2port/mamba_socket.h.
 *
 * Par socket : un flux MacTCP, une réception toujours en cours dans un
 * tampon (readv y puise, EAGAIN sinon), un envoi asynchrone à la fois depuis
 * une copie des données, et un second tampon qui accumule ce que writev
 * reçoit pendant cet envoi (EAGAIN seulement quand il est plein), une
 * ouverture asynchrone (connect rend EINPROGRESS, poll signale POLLOUT puis
 * getsockopt(SO_ERROR) donne le résultat). Aucune attente ici : poll ne fait
 * que constater l'état des opérations, l'appelant borne ses attentes.
 */
#define MAMBA_SOCKET_IMPLEMENTATION 1

#include <Events.h>
#include <Memory.h>

#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "MambaNet.h"
#include "mamba_socket.h"

enum {
    kSockBase = 100,                /* numéros distincts de ceux de newlib */
    kMaxSock = 2,
    /* Tampon de flux de MacTCP, qui borne la fenêtre de réception : sous
     * Snow, 64 Ko bruts en 8 Ko donnent 3,7 Ko/s, en 32 Ko 10,5 Ko/s, en
     * 64 Ko 12,8 Ko/s (docs/notes/mactcp-snow.md). */
    kStreamBuf = 32768,
    kRecvBuf = 4096,
    kSendBuf = 8192
};

enum { kFree, kCreated, kConnecting, kConnected, kFailed, kClosed };

typedef struct MambaSock {
    int state;
    uint32_t stream;
    Ptr streambuf;
    OSErr err;                      /* erreur d'ouverture ou de transfert */
    MambaNetOp open;
    MambaNetOp rcv;
    int rcv_pending;
    int eof;
    unsigned short rlen, rpos;
    unsigned char rbuf[kRecvBuf];
    struct {
        MambaNetOp op;
        struct { uint16_t len; Ptr ptr; uint16_t end; } wds;
    } snd;
    int snd_pending;
    /* Deux tampons d'envoi. MacTCP envoie depuis le tampon de l'appelant et
     * n'achève TCPSend qu'à l'acquittement : sans le second tampon, chaque
     * requête de libsmb2 attendrait l'acquittement de la précédente, et des
     * requêtes mises en file ensemble partiraient une par aller-retour. */
    int fill;                       /* tampon qui accumule */
    unsigned short acc;             /* octets accumulés dans sbuf[fill] */
    unsigned char sbuf[2][kSendBuf];
} MambaSock;

static MambaSock *gSocks[kMaxSock];

static MambaSock *sock_of(int fd)
{
    int i = fd - kSockBase;

    if (i < 0 || i >= kMaxSock || gSocks[i] == NULL || gSocks[i]->state == kFree)
        return NULL;
    return gSocks[i];
}

static int fail(int e)
{
    errno = e;
    return -1;
}

/* Envoie le tampon accumulé si aucun envoi n'est en cours. */
static void kick(MambaSock *s)
{
    unsigned char *pb;

    if (s->snd_pending || s->acc == 0 || s->state != kConnected || s->err != noErr)
        return;
    pb = mnet_prepare(&s->snd.op, s->stream);
    s->snd.wds.len = s->acc;
    s->snd.wds.ptr = (Ptr)s->sbuf[s->fill];
    s->snd.wds.end = 0;
    pb[35] = 1;                                             /* pushFlag */
    tcp_w32(pb, 38, (uint32_t)&s->snd.wds);                 /* wdsPtr */
    if (mnet_start(&s->snd.op, TCPSend) != noErr) {
        s->err = ioErr;
        return;
    }
    s->snd_pending = 1;
    s->fill ^= 1;
    s->acc = 0;
}

/* Fait progresser l'état d'après les fins d'opérations, relance une
 * réception quand le tampon est vide et un envoi quand des données
 * attendent. */
static void update(MambaSock *s)
{
    if (s->state == kConnecting && s->open.done) {
        s->err = (OSErr)tcp_r16((unsigned char *)s->open.pb, 16);
        s->state = s->err == noErr ? kConnected : kFailed;
    }
    if (s->snd_pending && s->snd.op.done) {
        OSErr e = (OSErr)tcp_r16((unsigned char *)s->snd.op.pb, 16);

        s->snd_pending = 0;
        if (e != noErr && s->err == noErr)
            s->err = e;
    }
    kick(s);
    if (s->rcv_pending && s->rcv.done) {
        unsigned char *pb = (unsigned char *)s->rcv.pb;
        OSErr e = (OSErr)tcp_r16(pb, 16);

        s->rcv_pending = 0;
        if (e == noErr) {
            s->rlen = tcp_r16(pb, 40);
            s->rpos = 0;
        } else {
            s->eof = 1;                                     /* coupure ou abandon */
            if (e != connectionClosing && s->err == noErr)
                s->err = e;
        }
    }
    if (s->state == kConnected && !s->rcv_pending && !s->eof && s->rpos >= s->rlen) {
        unsigned char *pb = mnet_prepare(&s->rcv, s->stream);

        pb[32] = 0;                                         /* pas de délai MacTCP */
        tcp_w32(pb, 36, (uint32_t)s->rbuf);
        tcp_w16(pb, 40, kRecvBuf);
        s->rlen = s->rpos = 0;
        if (mnet_start(&s->rcv, TCPRcv) == noErr)
            s->rcv_pending = 1;
        else
            s->eof = 1;
    }
}

short mamba_socket_events(int fd, short events)
{
    MambaSock *s = sock_of(fd);
    short r = 0;

    if (s == NULL)
        return POLLERR;
    update(s);
    if (s->state == kFailed)
        return (short)(POLLERR | (events & POLLOUT));
    if (s->state != kConnected)
        return 0;
    if ((events & POLLOUT) && s->acc < kSendBuf)
        r |= POLLOUT;
    if (s->rpos < s->rlen || s->eof)
        r |= POLLIN;
    if (s->eof && s->rpos >= s->rlen)
        r |= POLLHUP;
    return r;
}

int mamba_socket(int domain, int type, int protocol)
{
    static MambaNetOp op;
    MambaSock *s;
    unsigned char *pb;
    int i;

    (void)protocol;
    if (domain != AF_INET || type != SOCK_STREAM)
        return fail(EAFNOSUPPORT);
    for (i = 0; i < kMaxSock && gSocks[i] != NULL && gSocks[i]->state != kFree; i++)
        ;
    if (i == kMaxSock)
        return fail(EMFILE);
    /* malloc : le bloc de libsmb2, sans Memory Manager pendant une requête. */
    if (gSocks[i] == NULL && (gSocks[i] = (MambaSock *)calloc(1, sizeof(MambaSock))) == NULL)
        return fail(ENOMEM);
    s = gSocks[i];
    memset(s, 0, sizeof(*s));
    s->open.done = s->rcv.done = s->snd.op.done = 1;        /* rien en cours */
    if ((s->streambuf = (Ptr)malloc(kStreamBuf)) == NULL)
        return fail(ENOMEM);
    if (mnet_open() != noErr) {
        free(s->streambuf);
        return fail(ENETDOWN);
    }
    pb = mnet_prepare(&op, 0);
    tcp_w32(pb, 32, (uint32_t)s->streambuf);               /* rcvBuff */
    tcp_w32(pb, 36, kStreamBuf);                            /* rcvBuffLen */
    if (mnet_call(&op, TCPCreate, 600) != noErr) {
        free(s->streambuf);
        return fail(ENOBUFS);
    }
    s->stream = tcp_r32(pb, 28);
    s->state = kCreated;
    return kSockBase + i;
}

int mamba_connect(int fd, const struct sockaddr *addr, socklen_t len)
{
    MambaSock *s = sock_of(fd);
    const struct sockaddr_in *in = (const struct sockaddr_in *)addr;
    unsigned char *pb;

    if (s == NULL)
        return fail(EBADF);
    if (s->state != kCreated || len < sizeof(*in) || in->sin_family != AF_INET)
        return fail(EINVAL);
    pb = mnet_prepare(&s->open, s->stream);
    pb[32] = 15;                                            /* ulpTimeoutValue (s) */
    pb[33] = 1;                                             /* ulpTimeoutAction : abandon */
    pb[34] = kTCPTimeoutValueValid | kTCPTimeoutActionValid;
    pb[35] = 15;                                            /* commandTimeoutValue (s) */
    tcp_w32(pb, 36, in->sin_addr.s_addr);                   /* remoteHost */
    tcp_w16(pb, 40, in->sin_port);                          /* remotePort */
    if (mnet_start(&s->open, TCPActiveOpen) != noErr) {
        s->state = kFailed;
        return fail(ECONNREFUSED);
    }
    s->state = kConnecting;
    return fail(EINPROGRESS);
}

int mamba_getsockopt(int fd, int level, int name, void *value, socklen_t *len)
{
    MambaSock *s = sock_of(fd);
    int e = 0;

    if (s == NULL)
        return fail(EBADF);
    if (level != SOL_SOCKET || name != SO_ERROR || *len < sizeof(int))
        return fail(ENOPROTOOPT);
    update(s);
    if (s->state == kFailed || s->err != noErr)
        e = s->err == openFailed ? ECONNREFUSED : s->err == commandTimeout ? ETIMEDOUT : EIO;
    else if (s->state == kConnecting)
        e = EINPROGRESS;
    *(int *)value = e;
    *len = sizeof(int);
    return 0;
}

int mamba_setsockopt(int fd, int level, int name, const void *value, socklen_t len)
{
    (void)level; (void)name; (void)value; (void)len;
    return sock_of(fd) != NULL ? 0 : fail(EBADF);         /* sans objet sous MacTCP */
}

ssize_t mamba_readv(int fd, const struct iovec *iov, int count)
{
    MambaSock *s = sock_of(fd);
    ssize_t n = 0;
    int i;

    if (s == NULL)
        return fail(EBADF);
    update(s);
    if (s->rpos >= s->rlen) {
        if (s->eof)
            return s->err != noErr ? fail(ECONNRESET) : 0;
        return fail(EAGAIN);
    }
    for (i = 0; i < count && s->rpos < s->rlen; i++) {
        size_t chunk = s->rlen - s->rpos;

        if (chunk > iov[i].iov_len)
            chunk = iov[i].iov_len;
        memcpy(iov[i].iov_base, s->rbuf + s->rpos, chunk);
        s->rpos += (unsigned short)chunk;
        n += (ssize_t)chunk;
    }
    update(s);                                              /* relance si vidé */
    return n;
}

ssize_t mamba_writev(int fd, const struct iovec *iov, int count)
{
    MambaSock *s = sock_of(fd);
    size_t n = 0;
    int i;

    if (s == NULL)
        return fail(EBADF);
    update(s);
    if (s->state != kConnected || s->eof)
        return fail(EPIPE);
    if (s->err != noErr)
        return fail(EIO);
    if (s->acc >= kSendBuf)
        return fail(EAGAIN);
    for (i = 0; i < count && s->acc + n < kSendBuf; i++) {
        size_t chunk = iov[i].iov_len;

        if (chunk > kSendBuf - s->acc - n)
            chunk = kSendBuf - s->acc - n;
        memcpy(s->sbuf[s->fill] + s->acc + n, iov[i].iov_base, chunk);
        n += chunk;
    }
    s->acc = (unsigned short)(s->acc + n);
    kick(s);
    return (ssize_t)n;
}

int mamba_socket_forget(void)
{
    int i;

    for (i = 0; i < kMaxSock; i++)
        if (gSocks[i] != NULL && gSocks[i]->state != kFree)
            return 0;
    for (i = 0; i < kMaxSock; i++)
        gSocks[i] = NULL;                                   /* mémoire rendue avec le bloc */
    return 1;
}

int mamba_close(int fd)
{
    MambaSock *s = sock_of(fd);

    if (s == NULL)
        return close(fd);                                   /* fichier newlib */
    if (s->state == kConnecting || s->rcv_pending || s->snd_pending ||
        s->state == kConnected) {
        mnet_abort(s->stream);                              /* termine les appels en cours */
        mnet_wait(&s->open, 600, NULL);
        mnet_wait(&s->rcv, 600, NULL);
        mnet_wait(&s->snd.op, 600, NULL);
    }
    {
        static MambaNetOp op;

        mnet_prepare(&op, s->stream);
        mnet_call(&op, TCPRelease, 600);
    }
    free(s->streambuf);
    s->state = kFree;
    return 0;
}

int mamba_poll(struct pollfd *fds, unsigned long nfds, int timeout)
{
    unsigned long deadline = TickCount() + (timeout < 0 ? 600UL : (unsigned long)timeout * 60 / 1000);
    unsigned long i;
    int ready;

    do {
        ready = 0;
        for (i = 0; i < nfds; i++) {
            fds[i].revents = mamba_socket_events(fds[i].fd, fds[i].events);
            if (fds[i].revents)
                ready++;
        }
    } while (ready == 0 && TickCount() < deadline);
    return ready;
}

/* Adresses numériques IPv4 seulement : pas de DNS (MacTCP DNR non utilisé). */
int mamba_getaddrinfo(const char *node, const char *service, const struct addrinfo *hints,
                      struct addrinfo **res)
{
    struct { struct addrinfo ai; struct sockaddr_in sin; } *r;
    unsigned long v[4] = { 0 };
    int k = 0;
    const char *p;

    (void)hints;
    *res = NULL;
    for (p = node; *p; p++) {
        if (*p == '.') {
            if (++k > 3)
                return EAI_NONAME;
        } else if (*p >= '0' && *p <= '9') {
            v[k] = v[k] * 10 + (unsigned long)(*p - '0');
        } else {
            return EAI_NONAME;
        }
    }
    if (k != 3 || v[0] > 255 || v[1] > 255 || v[2] > 255 || v[3] > 255)
        return EAI_NONAME;
    if ((r = calloc(1, sizeof(*r))) == NULL)
        return EAI_MEMORY;
    r->sin.sin_family = AF_INET;
    r->sin.sin_port = (unsigned short)atoi(service != NULL ? service : "445");
    r->sin.sin_addr.s_addr = (uint32_t)(v[0] << 24 | v[1] << 16 | v[2] << 8 | v[3]);
    r->ai.ai_family = AF_INET;
    r->ai.ai_socktype = SOCK_STREAM;
    r->ai.ai_addrlen = sizeof(r->sin);
    r->ai.ai_addr = (struct sockaddr *)&r->sin;
    *res = &r->ai;
    return 0;
}

void mamba_freeaddrinfo(struct addrinfo *res)
{
    free(res);
}

int mamba_fcntl(int fd, int cmd, ...)
{
    (void)cmd;
    return sock_of(fd) != NULL ? 0 : fail(EBADF);         /* toujours non bloquant */
}

int mamba_bind(int fd, const struct sockaddr *addr, socklen_t len)
{ (void)fd; (void)addr; (void)len; return fail(EOPNOTSUPP); }
int mamba_listen(int fd, int backlog)
{ (void)fd; (void)backlog; return fail(EOPNOTSUPP); }
int mamba_accept(int fd, struct sockaddr *addr, socklen_t *len)
{ (void)fd; (void)addr; (void)len; return fail(EOPNOTSUPP); }
struct protoent *mamba_getprotobyname(const char *name)
{ (void)name; errno = ENOENT; return NULL; }
int mamba_getlogin_r(char *buf, size_t size)
{ (void)buf; (void)size; return ENOENT; }
int mamba_gethostname(char *buf, size_t size)
{
    strncpy(buf, "macintosh", size);
    return 0;
}
