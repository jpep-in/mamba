/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Déclarations réseau minimales pour compiler libsmb2 avec Retro68, qui n'a ni
 * sockets ni poll. Repris de la sonde de compilation du 16 octobre 2026.
 * Ce sont des types de mesure : l'adaptateur MacTCP définira les siens.
 */
#ifndef MAMBA_NET_STUB_H
#define MAMBA_NET_STUB_H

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
int poll(struct pollfd *fds, unsigned long nfds, int timeout);

#define AF_UNSPEC 0
#define AF_INET   2
#define AF_INET6  30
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
struct in6_addr { uint8_t s6_addr[16]; };
struct sockaddr_in6 { unsigned short sin6_family; unsigned short sin6_port;
                      uint32_t sin6_flowinfo; struct in6_addr sin6_addr;
                      uint32_t sin6_scope_id; };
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

int socket(int domain, int type, int protocol);
int connect(int fd, const struct sockaddr *addr, socklen_t len);
int bind(int fd, const struct sockaddr *addr, socklen_t len);
int listen(int fd, int backlog);
int accept(int fd, struct sockaddr *addr, socklen_t *len);
int getsockopt(int fd, int level, int name, void *value, socklen_t *len);
int setsockopt(int fd, int level, int name, const void *value, socklen_t len);
int getaddrinfo(const char *node, const char *service, const struct addrinfo *hints,
                struct addrinfo **res);
void freeaddrinfo(struct addrinfo *res);
struct protoent *getprotobyname(const char *name);
ssize_t readv(int fd, const struct iovec *iov, int count);
ssize_t writev(int fd, const struct iovec *iov, int count);
int getlogin_r(char *buf, size_t size);
int gethostname(char *buf, size_t size);

/* Le 68000 est gros-boutiste, comme l'ordre réseau. */
#define htons(x) (x)
#define ntohs(x) (x)
#define htonl(x) (x)
#define ntohl(x) (x)

#endif
