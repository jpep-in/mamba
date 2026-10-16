/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Bouchons de mesure : chaque fonction réseau échoue avec ENOSYS. Ils occupent
 * la place de l'adaptateur MacTCP pour que l'édition de liens aboutisse ; leur
 * taille est négligeable et ce code n'est jamais exécuté.
 */
#include <errno.h>
#include <stddef.h>
#include <sys/select.h>

#include "net_stub.h"

#define FAIL(ret) do { errno = ENOSYS; return ret; } while (0)

int socket(int domain, int type, int protocol)
{ (void)domain; (void)type; (void)protocol; FAIL(-1); }
int connect(int fd, const struct sockaddr *addr, socklen_t len)
{ (void)fd; (void)addr; (void)len; FAIL(-1); }
int bind(int fd, const struct sockaddr *addr, socklen_t len)
{ (void)fd; (void)addr; (void)len; FAIL(-1); }
int listen(int fd, int backlog)
{ (void)fd; (void)backlog; FAIL(-1); }
int accept(int fd, struct sockaddr *addr, socklen_t *len)
{ (void)fd; (void)addr; (void)len; FAIL(-1); }
int getsockopt(int fd, int level, int name, void *value, socklen_t *len)
{ (void)fd; (void)level; (void)name; (void)value; (void)len; FAIL(-1); }
int setsockopt(int fd, int level, int name, const void *value, socklen_t len)
{ (void)fd; (void)level; (void)name; (void)value; (void)len; FAIL(-1); }
int getaddrinfo(const char *node, const char *service, const struct addrinfo *hints,
                struct addrinfo **res)
{ (void)node; (void)service; (void)hints; *res = NULL; return EAI_FAIL; }
void freeaddrinfo(struct addrinfo *res)
{ (void)res; }
struct protoent *getprotobyname(const char *name)
{ (void)name; FAIL(NULL); }
ssize_t readv(int fd, const struct iovec *iov, int count)
{ (void)fd; (void)iov; (void)count; FAIL(-1); }
ssize_t writev(int fd, const struct iovec *iov, int count)
{ (void)fd; (void)iov; (void)count; FAIL(-1); }
int poll(struct pollfd *fds, unsigned long nfds, int timeout)
{ (void)fds; (void)nfds; (void)timeout; FAIL(-1); }
int select(int n, fd_set *r, fd_set *w, fd_set *e, struct timeval *t)
{ (void)n; (void)r; (void)w; (void)e; (void)t; FAIL(-1); }
int getlogin_r(char *buf, size_t size)
{ (void)buf; (void)size; return ENOSYS; }
int gethostname(char *buf, size_t size)
{ (void)buf; (void)size; FAIL(-1); }
