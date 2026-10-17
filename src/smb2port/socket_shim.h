/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Minimal socket interface for libsmb2 on MacTCP, force-included when
 * building libsmb2 (-include): network types missing from the Retro68 SDK,
 * and the socket functions renamed to their Mamba implementation
 * (src/net/socket_shim.c). The libsmb2 sources are not modified. TCP/IPv4
 * only; getaddrinfo reads numeric addresses only (no DNS).
 */
#ifndef MAMBA_SOCKET_SHIM_H
#define MAMBA_SOCKET_SHIM_H

#include <stddef.h>
#include <stdint.h>
#include <errno.h>
#include <sys/types.h>

typedef unsigned long socklen_t;

struct iovec { void *iov_base; size_t iov_len; };

struct pollfd { int fd; short events; short revents; };
#define POLLIN  0x0001
#define POLLPRI 0x0002
#define POLLOUT 0x0004
#define POLLERR 0x0008
#define POLLHUP 0x0010

#define AF_UNSPEC 0
#define AF_INET   2
#define PF_INET   AF_INET
#define PF_UNSPEC AF_UNSPEC
#define SOCK_STREAM 1
#define SOL_SOCKET 0xffff
#define SO_REUSEADDR 0x0004
#define SO_LINGER 0x0080
#define SO_ERROR 0x1007
#define SOL_TCP 6
#define IPPROTO_TCP 6
#define TCP_NODELAY 1
#define INADDR_ANY 0UL
#define SOMAXCONN 5

struct sockaddr { unsigned short sa_family; char sa_data[14]; };
struct in_addr { uint32_t s_addr; };
struct sockaddr_in { unsigned short sin_family; unsigned short sin_port;
                     struct in_addr sin_addr; char sin_zero[8]; };
struct sockaddr_storage { unsigned short ss_family; char __pad[126]; };
struct linger { int l_onoff; int l_linger; };

struct addrinfo { int ai_flags; int ai_family; int ai_socktype; int ai_protocol;
                  socklen_t ai_addrlen; struct sockaddr *ai_addr;
                  char *ai_canonname; struct addrinfo *ai_next; };
#define AI_PASSIVE 1
#define EAI_AGAIN 2
#define EAI_FAIL 4
#define EAI_MEMORY 6
#define EAI_NONAME 8
#define EAI_SERVICE 9
struct protoent { char *p_name; char **p_aliases; int p_proto; };

/* The 68000 is big-endian, like network byte order. */
#define htons(x) (x)
#define ntohs(x) (x)
#define htonl(x) (x)
#define ntohl(x) (x)

int mamba_socket(int domain, int type, int protocol);
int mamba_connect(int fd, const struct sockaddr *addr, socklen_t len);
int mamba_bind(int fd, const struct sockaddr *addr, socklen_t len);
int mamba_listen(int fd, int backlog);
int mamba_accept(int fd, struct sockaddr *addr, socklen_t *len);
int mamba_getsockopt(int fd, int level, int name, void *value, socklen_t *len);
int mamba_setsockopt(int fd, int level, int name, const void *value, socklen_t len);
int mamba_getaddrinfo(const char *node, const char *service, const struct addrinfo *hints,
                      struct addrinfo **res);
void mamba_freeaddrinfo(struct addrinfo *res);
struct protoent *mamba_getprotobyname(const char *name);
ssize_t mamba_readv(int fd, const struct iovec *iov, int count);
ssize_t mamba_writev(int fd, const struct iovec *iov, int count);
int mamba_close(int fd);
int mamba_fcntl(int fd, int cmd, ...);
int mamba_poll(struct pollfd *fds, unsigned long nfds, int timeout);
int mamba_getlogin_r(char *buf, size_t size);
int mamba_gethostname(char *buf, size_t size);

/* Events ready on a Mamba socket, without waiting: the basis of poll and of
 * the caller's service loop. */
short mamba_socket_events(int fd, short events);
/* Forgets the socket structures, all closed, before the block that holds
 * them is disposed of; 0 if a socket is still open. */
int mamba_socket_forget(void);

#ifndef MAMBA_SOCKET_IMPLEMENTATION
#define socket mamba_socket
#define connect mamba_connect
#define bind mamba_bind
#define listen mamba_listen
#define accept mamba_accept
#define getsockopt mamba_getsockopt
#define setsockopt mamba_setsockopt
#define getaddrinfo mamba_getaddrinfo
#define freeaddrinfo mamba_freeaddrinfo
#define getprotobyname mamba_getprotobyname
#define readv mamba_readv
#define writev mamba_writev
#define close mamba_close
#define fcntl mamba_fcntl
#define poll mamba_poll
#define getlogin_r mamba_getlogin_r
#define gethostname mamba_gethostname
#endif

#endif
