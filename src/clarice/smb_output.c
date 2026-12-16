/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-2.0-or-later
 *
 * Output and line input of the `smb` command, through the streams of the
 * Clarice shell, so that redirections and pipelines apply.
 */
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "smb.h"

int out_text(int fd, const char *text)
{
    unsigned long length = strlen(text);

    return cli_write(fd, text, length) == (long)length ? 0 : -1;
}

/* Lines of at most 255 characters, which is enough for every message. */
int out_fmt(int fd, const char *format, ...)
{
    char line[256];
    va_list args;

    va_start(args, format);
    vsnprintf(line, sizeof(line), format, args);
    va_end(args);
    return out_text(fd, line);
}

void pstring_to_c(char *dst, long cap, const unsigned char *src)
{
    long n = src[0] < cap - 1 ? src[0] : cap - 1;

    memcpy(dst, src + 1, (size_t)n);
    dst[n] = 0;
}

long read_line(char *buffer, long cap)
{
    long n = 0;
    int overflow = 0;
    char c;

    for (;;) {
        long got = cli_read(0, &c, 1);

        if (got <= 0) {
            if (n == 0 && !overflow)
                return -1;
            break;
        }
        if (c == '\r' || c == '\n')
            break;
        if (n < cap - 1)
            buffer[n++] = c;
        else
            overflow = 1;
    }
    buffer[n] = 0;
    return overflow ? -1 : n;
}

int usage(const char *synopsis)
{
    out_fmt(2, "Usage: smb %s\n", synopsis);
    return kExitUsage;
}

void format_seconds(char *dst, long cap, long ticks)
{
    long tenths = (ticks * 10 + 30) / 60;

    snprintf(dst, (size_t)cap, "%ld.%ld s", tenths / 10, tenths % 10);
}
