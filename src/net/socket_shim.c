/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Non-blocking TCP/IPv4 sockets for libsmb2 on asynchronous MacTCP calls
 * (tcp_stream.c). Interface: src/smb2port/socket_shim.h.
 *
 * Per socket: one MacTCP stream; a receive always pending into a buffer
 * (readv drains it, EAGAIN otherwise); one asynchronous send at a time from
 * a copy of the data, plus a second buffer that collects what writev gets
 * meanwhile (EAGAIN only when it is full); an asynchronous open (connect
 * returns EINPROGRESS, poll reports POLLOUT, then getsockopt(SO_ERROR)
 * gives the result). Nothing here waits: poll only looks at the state of
 * the calls, the caller bounds its own waits.
 */
#define MAMBA_SOCKET_IMPLEMENTATION 1

#include <Events.h>
#include <Memory.h>

#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "socket_shim.h"
#include "tcp_stream.h"

enum {
    kFirstSocketFd = 100,           /* distinct from newlib file descriptors */
    kMaxSockets = 2,
    /* MacTCP stream buffer, which bounds the receive window. Under Snow,
     * 64 KB raw: 3.7 KB/s with 8 KB, 10.5 KB/s with 32 KB, 12.8 KB/s with
     * 64 KB (docs/en/notes/nt-02-libsmb2-on-mactcp.md). */
    kStreamBufferSize = 32768,
    kReceiveBufferSize = 4096,
    kSendBufferSize = 8192
};

enum { kFree, kCreated, kConnecting, kConnected, kFailed };

typedef struct WriteDataStructure { uint16_t len; Ptr ptr; uint16_t end; } WriteDataStructure;

typedef struct Socket {
    int state;
    uint32_t stream;
    Ptr stream_buffer;
    OSErr error;                    /* open or transfer error */
    TcpCall open;
    TcpCall receive;
    int receive_pending;
    int at_eof;
    unsigned short received, consumed;
    unsigned char receive_buffer[kReceiveBufferSize];
    TcpCall send;
    WriteDataStructure wds;
    int send_pending;
    /* Two send buffers. MacTCP sends from the caller's buffer and completes
     * TCPSend only once the data is acknowledged: with a single buffer, each
     * libsmb2 request would wait for the previous one's acknowledgement, and
     * requests queued together would leave one per round trip. */
    int filling;                    /* buffer collecting new data */
    unsigned short collected;       /* bytes collected in send_buffer[filling] */
    unsigned char send_buffer[2][kSendBufferSize];
} Socket;

static Socket *gSockets[kMaxSockets];

static Socket *socket_for_fd(int fd)
{
    int i = fd - kFirstSocketFd;

    if (i < 0 || i >= kMaxSockets || gSockets[i] == NULL || gSockets[i]->state == kFree)
        return NULL;
    return gSockets[i];
}

static int fail_with(int e)
{
    errno = e;
    return -1;
}

static OSErr call_result(const TcpCall *call)
{
    OSErr err = (OSErr)pb_read16((const unsigned char *)call->pb, 16);  /* ioResult */

    tcp_note_error(err);
    return err;
}

/* Sends the collected data if no send is in flight. */
static void start_send_if_idle(Socket *s)
{
    unsigned char *pb;

    if (s->send_pending || s->collected == 0 || s->state != kConnected || s->error != noErr)
        return;
    pb = tcp_prepare(&s->send, s->stream);
    s->wds.len = s->collected;
    s->wds.ptr = (Ptr)s->send_buffer[s->filling];
    s->wds.end = 0;
    pb[35] = 1;                                             /* pushFlag */
    pb_write32(pb, 38, (uint32_t)&s->wds);                  /* wdsPtr */
    if (tcp_start(&s->send, TCPSend) != noErr) {
        s->error = ioErr;
        return;
    }
    s->send_pending = 1;
    s->filling ^= 1;
    s->collected = 0;
}

static void start_receive(Socket *s)
{
    unsigned char *pb = tcp_prepare(&s->receive, s->stream);

    pb[32] = 0;                                             /* no MacTCP timeout */
    pb_write32(pb, 36, (uint32_t)s->receive_buffer);
    pb_write16(pb, 40, kReceiveBufferSize);
    s->received = s->consumed = 0;
    if (tcp_start(&s->receive, TCPRcv) == noErr)
        s->receive_pending = 1;
    else
        s->at_eof = 1;
}

/* Moves the state forward from completed calls, restarts a receive once the
 * buffer is drained and a send when data is waiting. */
static void advance_state(Socket *s)
{
    if (s->state == kConnecting && s->open.done) {
        s->error = call_result(&s->open);
        s->state = s->error == noErr ? kConnected : kFailed;
    }
    if (s->send_pending && s->send.done) {
        OSErr e = call_result(&s->send);

        s->send_pending = 0;
        if (e != noErr && s->error == noErr)
            s->error = e;
    }
    start_send_if_idle(s);
    if (s->receive_pending && s->receive.done) {
        OSErr e = call_result(&s->receive);

        s->receive_pending = 0;
        if (e == noErr) {
            s->received = pb_read16((unsigned char *)s->receive.pb, 40);
            s->consumed = 0;
        } else {
            s->at_eof = 1;                                  /* cut or aborted */
            if (e != connectionClosing && s->error == noErr)
                s->error = e;
        }
    }
    if (s->state == kConnected && !s->receive_pending && !s->at_eof && s->consumed >= s->received)
        start_receive(s);
}

short mamba_socket_events(int fd, short events)
{
    Socket *s = socket_for_fd(fd);
    short ready = 0;

    if (s == NULL)
        return POLLERR;
    advance_state(s);
    if (s->state == kFailed)
        return (short)(POLLERR | (events & POLLOUT));
    if (s->state != kConnected)
        return 0;
    if ((events & POLLOUT) && s->collected < kSendBufferSize)
        ready |= POLLOUT;
    if (s->consumed < s->received || s->at_eof)
        ready |= POLLIN;
    if (s->at_eof && s->consumed >= s->received)
        ready |= POLLHUP;
    return ready;
}

int mamba_socket(int domain, int type, int protocol)
{
    static TcpCall call;
    Socket *s;
    unsigned char *pb;
    int i;

    (void)protocol;
    if (domain != AF_INET || type != SOCK_STREAM)
        return fail_with(EAFNOSUPPORT);
    for (i = 0; i < kMaxSockets && gSockets[i] != NULL && gSockets[i]->state != kFree; i++)
        ;
    if (i == kMaxSockets)
        return fail_with(EMFILE);
    /* calloc: the libsmb2 block, no Memory Manager during a request. */
    if (gSockets[i] == NULL && (gSockets[i] = (Socket *)calloc(1, sizeof(Socket))) == NULL)
        return fail_with(ENOMEM);
    s = gSockets[i];
    memset(s, 0, sizeof(*s));
    s->open.done = s->receive.done = s->send.done = 1;     /* nothing in flight */
    if ((s->stream_buffer = (Ptr)malloc(kStreamBufferSize)) == NULL)
        return fail_with(ENOMEM);
    if (tcp_open_driver() != noErr) {
        free(s->stream_buffer);
        return fail_with(ENETDOWN);
    }
    pb = tcp_prepare(&call, 0);
    pb_write32(pb, 32, (uint32_t)s->stream_buffer);         /* rcvBuff */
    pb_write32(pb, 36, kStreamBufferSize);                  /* rcvBuffLen */
    if (tcp_call(&call, TCPCreate, 600) != noErr) {
        free(s->stream_buffer);
        return fail_with(ENOBUFS);
    }
    s->stream = pb_read32(pb, 28);
    s->state = kCreated;
    return kFirstSocketFd + i;
}

/* Local port of each connection, chosen here rather than by MacTCP, in the
 * dynamic range (49152-65535), one more per connection. Under Snow, MacTCP
 * took its ports in 1024-2047 and gave one again within a minute; the
 * emulator's NAT drops a SYN whose ports match a connection closed less than
 * 45 s before, and the open failed (docs/en/notes/sm-10-intermittent-
 * connection-refusal.md). A middlebox that keeps a closed connection a while
 * would do the same. */
static uint16_t next_local_port(void)
{
    static uint16_t port;

    if (port == 0)
        port = (uint16_t)(49152U + (uint16_t)(TickCount() & 0x3FFF));
    else if (++port < 49152U)
        port = 49152U;
    return port;
}

int mamba_connect(int fd, const struct sockaddr *addr, socklen_t len)
{
    Socket *s = socket_for_fd(fd);
    const struct sockaddr_in *in = (const struct sockaddr_in *)addr;
    unsigned char *pb;

    if (s == NULL)
        return fail_with(EBADF);
    if (s->state != kCreated || len < sizeof(*in) || in->sin_family != AF_INET)
        return fail_with(EINVAL);
    pb = tcp_prepare(&s->open, s->stream);
    pb[32] = 15;                                            /* ulpTimeoutValue (s) */
    pb[33] = 1;                                             /* ulpTimeoutAction: abort */
    pb[34] = kTCPTimeoutValueValid | kTCPTimeoutActionValid;
    pb[35] = 15;                                            /* commandTimeoutValue (s) */
    pb_write32(pb, 36, in->sin_addr.s_addr);                /* remoteHost */
    pb_write16(pb, 40, in->sin_port);                       /* remotePort */
    pb_write16(pb, 46, next_local_port());                  /* localPort */
    if (tcp_start(&s->open, TCPActiveOpen) != noErr) {
        s->state = kFailed;
        return fail_with(ECONNREFUSED);
    }
    s->state = kConnecting;
    return fail_with(EINPROGRESS);
}

int mamba_getsockopt(int fd, int level, int name, void *value, socklen_t *len)
{
    Socket *s = socket_for_fd(fd);
    int e = 0;

    if (s == NULL)
        return fail_with(EBADF);
    if (level != SOL_SOCKET || name != SO_ERROR || *len < sizeof(int))
        return fail_with(ENOPROTOOPT);
    advance_state(s);
    if (s->state == kFailed || s->error != noErr)
        e = s->error == openFailed ? ECONNREFUSED : s->error == commandTimeout ? ETIMEDOUT : EIO;
    else if (s->state == kConnecting)
        e = EINPROGRESS;
    *(int *)value = e;
    *len = sizeof(int);
    return 0;
}

int mamba_setsockopt(int fd, int level, int name, const void *value, socklen_t len)
{
    (void)level; (void)name; (void)value; (void)len;
    return socket_for_fd(fd) != NULL ? 0 : fail_with(EBADF);  /* meaningless under MacTCP */
}

ssize_t mamba_readv(int fd, const struct iovec *iov, int count)
{
    Socket *s = socket_for_fd(fd);
    ssize_t n = 0;
    int i;

    if (s == NULL)
        return fail_with(EBADF);
    advance_state(s);
    if (s->consumed >= s->received) {
        if (s->at_eof)
            return s->error != noErr ? fail_with(ECONNRESET) : 0;
        return fail_with(EAGAIN);
    }
    for (i = 0; i < count && s->consumed < s->received; i++) {
        size_t chunk = s->received - s->consumed;

        if (chunk > iov[i].iov_len)
            chunk = iov[i].iov_len;
        memcpy(iov[i].iov_base, s->receive_buffer + s->consumed, chunk);
        s->consumed += (unsigned short)chunk;
        n += (ssize_t)chunk;
    }
    advance_state(s);                                       /* restart once drained */
    return n;
}

ssize_t mamba_writev(int fd, const struct iovec *iov, int count)
{
    Socket *s = socket_for_fd(fd);
    size_t n = 0;
    int i;

    if (s == NULL)
        return fail_with(EBADF);
    advance_state(s);
    if (s->state != kConnected || s->at_eof)
        return fail_with(EPIPE);
    if (s->error != noErr)
        return fail_with(EIO);
    if (s->collected >= kSendBufferSize)
        return fail_with(EAGAIN);
    for (i = 0; i < count && s->collected + n < kSendBufferSize; i++) {
        size_t chunk = iov[i].iov_len;

        if (chunk > kSendBufferSize - s->collected - n)
            chunk = kSendBufferSize - s->collected - n;
        memcpy(s->send_buffer[s->filling] + s->collected + n, iov[i].iov_base, chunk);
        n += chunk;
    }
    s->collected = (unsigned short)(s->collected + n);
    start_send_if_idle(s);
    return (ssize_t)n;
}

int mamba_socket_forget(void)
{
    int i;

    for (i = 0; i < kMaxSockets; i++)
        if (gSockets[i] != NULL && gSockets[i]->state != kFree)
            return 0;
    for (i = 0; i < kMaxSockets; i++)
        gSockets[i] = NULL;                                 /* memory goes with the block */
    return 1;
}

int mamba_close(int fd)
{
    static TcpCall release;
    Socket *s = socket_for_fd(fd);

    if (s == NULL)
        return close(fd);                                   /* newlib file */
    if (s->state == kConnecting || s->receive_pending || s->send_pending ||
        s->state == kConnected) {
        tcp_abort(s->stream);                               /* ends the pending calls */
        tcp_wait(&s->open, 600, NULL);
        tcp_wait(&s->receive, 600, NULL);
        tcp_wait(&s->send, 600, NULL);
    }
    tcp_prepare(&release, s->stream);
    tcp_call(&release, TCPRelease, 600);
    free(s->stream_buffer);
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

/* Numeric IPv4 addresses only: no DNS (the MacTCP DNR is not used). */
int mamba_getaddrinfo(const char *node, const char *service, const struct addrinfo *hints,
                      struct addrinfo **res)
{
    struct { struct addrinfo ai; struct sockaddr_in sin; } *r;
    unsigned long part[4] = { 0 };
    int dots = 0;
    const char *p;

    (void)hints;
    *res = NULL;
    for (p = node; *p; p++) {
        if (*p == '.') {
            if (++dots > 3)
                return EAI_NONAME;
        } else if (*p >= '0' && *p <= '9') {
            part[dots] = part[dots] * 10 + (unsigned long)(*p - '0');
        } else {
            return EAI_NONAME;
        }
    }
    if (dots != 3 || part[0] > 255 || part[1] > 255 || part[2] > 255 || part[3] > 255)
        return EAI_NONAME;
    if ((r = calloc(1, sizeof(*r))) == NULL)
        return EAI_MEMORY;
    r->sin.sin_family = AF_INET;
    r->sin.sin_port = (unsigned short)atoi(service != NULL ? service : "445");
    r->sin.sin_addr.s_addr = (uint32_t)(part[0] << 24 | part[1] << 16 | part[2] << 8 | part[3]);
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
    return socket_for_fd(fd) != NULL ? 0 : fail_with(EBADF);  /* always non-blocking */
}

int mamba_bind(int fd, const struct sockaddr *addr, socklen_t len)
{ (void)fd; (void)addr; (void)len; return fail_with(EOPNOTSUPP); }
int mamba_listen(int fd, int backlog)
{ (void)fd; (void)backlog; return fail_with(EOPNOTSUPP); }
int mamba_accept(int fd, struct sockaddr *addr, socklen_t *len)
{ (void)fd; (void)addr; (void)len; return fail_with(EOPNOTSUPP); }
struct protoent *mamba_getprotobyname(const char *name)
{ (void)name; errno = ENOENT; return NULL; }
int mamba_getlogin_r(char *buf, size_t size)
{ (void)buf; (void)size; return ENOENT; }
int mamba_gethostname(char *buf, size_t size)
{
    strncpy(buf, "macintosh", size);
    return 0;
}
