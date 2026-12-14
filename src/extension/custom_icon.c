/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Synthesized "Icon\r" file (see custom_icon.h).
 */
#include "custom_icon.h"
#include "custom_icon_fork.h"
#include "mac_lowmem.h"

const unsigned char *custom_icon_resource_fork(void)
{
    return kCustomIconFork;
}

int32_t custom_icon_fork_size(void)
{
    return kCustomIconForkSize;
}

int custom_icon_supported(void)
{
    return lowmem_system_version() >= 0x0700;
}
