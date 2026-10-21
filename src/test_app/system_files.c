/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include <Files.h>
#include <OSUtils.h>

#include <string.h>

#include "system_files.h"

OSErr open_system_file(ConstStr255Param name, short *ref)
{
    SysEnvRec env;

    if (SysEnvirons(1, &env) != noErr)
        env.sysVRefNum = 0;
    return FSOpen(name, env.sysVRefNum, ref);
}

/* Reads at most size - 1 bytes of a System Folder file as a C string. */
static int read_system_text(ConstStr255Param name, char *text, long size)
{
    short ref;
    long n = size - 1;

    if (open_system_file(name, &ref) != noErr)
        return 0;
    FSRead(ref, &n, text);
    FSClose(ref);
    text[n] = 0;
    return 1;
}

int read_bench_host(uint32_t *host, uint16_t *echo_port, uint16_t *smb_port)
{
    char text[64], *p;
    unsigned long v[6] = { 0 };
    int k = 0;

    if (!read_system_text("\pMamba Host", text, sizeof(text)))
        return 0;
    for (p = text; *p && k < 6; p++) {
        if (*p >= '0' && *p <= '9')
            v[k] = v[k] * 10 + (unsigned long)(*p - '0');
        else if (p > text && p[-1] >= '0' && p[-1] <= '9')
            k++;
    }
    if (k < 4)
        return 0;
    *host = (uint32_t)(v[0] << 24 | v[1] << 16 | v[2] << 8 | v[3]);
    *echo_port = (uint16_t)v[4];
    *smb_port = (uint16_t)v[5];
    return 1;
}

int read_test_account(char *user, size_t user_size, char *password, size_t password_size)
{
    char text[160], *end;

    if (!read_system_text("\pMamba Account", text, sizeof(text)))
        return 0;
    /* hcopy -t turns line ends into carriage returns. */
    if ((end = strpbrk(text, "\r\n")) == NULL)
        return 0;
    *end++ = 0;
    if (strlen(text) >= user_size || strlen(end) >= password_size)
        return 0;
    strcpy(user, text);
    strcpy(password, end);
    if ((end = strpbrk(password, "\r\n")) != NULL)
        *end = 0;
    memset(text, 0, sizeof(text));
    return user[0] != 0;
}

int read_bench_share(char *share, size_t size)
{
    char text[64], *end;

    if (!read_system_text("\pMamba Share", text, sizeof(text)))
        return 0;
    if ((end = strpbrk(text, "\r\n")) != NULL)
        *end = 0;
    if (text[0] == 0 || strlen(text) >= size)
        return 0;
    strcpy(share, text);
    return 1;
}

int connect_mode_requested(void)
{
    short ref;

    if (open_system_file("\pMamba Connect", &ref) != noErr)
        return 0;
    FSClose(ref);
    return 1;
}

int bench_mode_requested(void)
{
    short ref;

    if (open_system_file("\pMamba Bench", &ref) != noErr)
        return 0;
    FSClose(ref);
    return 1;
}

long connect_loop_count(void)
{
    char text[16];
    long count = 0;
    char *p;

    if (!read_system_text("\pMamba Loop", text, sizeof(text)))
        return 0;
    for (p = text; *p >= '0' && *p <= '9' && count < 10000; p++)
        count = count * 10 + (*p - '0');
    return count;
}
