/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Installation of the extension at boot (_start) and uninstall.
 */
#ifndef MAMBA_INSTALLATION_H
#define MAMBA_INSTALLATION_H

/* Uninstall: refused (fBsyErr) while a volume is mounted or a deferred
 * CmdDone is pending. The drives leave the drive queue, the hook becomes
 * transparent and is removed if it is first in the chain (*unhooked = 1).
 * Code and data stay resident: a hook chained above may still call Mamba. */
short mamba_uninstall(int *unhooked);

/* Whether mamba_uninstall has succeeded since boot. */
int mamba_uninstalled(void);

#endif
