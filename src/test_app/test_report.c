/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include <Devices.h>
#include <Files.h>
#include <Memory.h>

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "test_report.h"

enum { kSysZone = 0x2A6 };

static short gOut;
static int gChecks, gFailures;

void report_open(void)
{
    if (OpenDriver("\p.AOut", &gOut) != noErr)
        gOut = 0;
}

static void put(const char *s)
{
    long count = (long)strlen(s);

    if (gOut != 0)
        FSWrite(gOut, &count, s);
}

void line(const char *fmt, ...)
{
    char buf[160];
    va_list ap;

    va_start(ap, fmt);
    vsnprintf(buf, sizeof(buf) - 2, fmt, ap);
    va_end(ap);
    strcat(buf, "\r\n");
    put(buf);
}

void check(int ok, const char *what, OSErr err)
{
    gChecks++;
    if (!ok)
        gFailures++;
    line("%s %s err=%d", ok ? "PASS" : "FAIL", what, err);
}

void report_summary(const char *scope)
{
    line("summary %s: %d checks, %d failures", scope, gChecks, gFailures);
}

void p2c(char *dst, const unsigned char *src, int max)
{
    int n = src[0] < max - 1 ? src[0] : max - 1;

    memcpy(dst, src + 1, (size_t)n);
    dst[n] = '\0';
}

void c2p(unsigned char *dst, const char *src)
{
    dst[0] = (unsigned char)strlen(src);
    memcpy(dst + 1, src, dst[0]);
}

void report_system_heap(const char *when)
{
    THz appl = GetZone(), sys = *(THz *)kSysZone;
    long size = (long)((char *)sys->bkLim - (char *)sys), free_space, largest;

    SetZone(sys);
    free_space = (long)FreeMem();
    largest = (long)MaxBlock();
    SetZone(appl);
    line("system heap %s: size %ld, free %ld, largest block %ld", when, size, free_space,
         largest);
}

unsigned long cksum_update(unsigned long crc, const unsigned char *p, long n)
{
    int i;

    while (n-- > 0) {
        crc ^= (unsigned long)*p++ << 24;
        for (i = 0; i < 8; i++)
            crc = (crc & 0x80000000UL) ? (crc << 1) ^ 0x04C11DB7UL : crc << 1;
        crc &= 0xFFFFFFFFUL;
    }
    return crc;
}

unsigned long cksum_final(unsigned long crc, unsigned long length)
{
    unsigned char b;

    for (; length; length >>= 8) {
        b = (unsigned char)(length & 0xff);
        crc = cksum_update(crc, &b, 1);
    }
    return ~crc & 0xFFFFFFFFUL;
}
