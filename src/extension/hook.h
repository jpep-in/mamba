/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * ToExtFS hook. Contract from period sources
 * (docs/en/notes/2026-10-16-external-file-system-contract.md): called from CmdDone with D0 = extFSErr or the _HFSDispatch
 * selector, A0 = the caller's parameter block, D1 = a free FCB for Open; the
 * target volume is in ReqstVol. Result in D0; extFSErr (-58) means "not for
 * me". All other registers are preserved. No File Manager call and no
 * Memory Manager call inside the hook.
 */
#ifndef MAMBA_HOOK_H
#define MAMBA_HOOK_H

/* Chains the hook into ToExtFS, keeping the previous value. */
void hook_install(void);

/* After uninstall: every request is passed on to the previous hook. */
void hook_become_transparent(void);

/* Restores the previous ToExtFS if Mamba is first in the chain, as the ROM's
 * AppleTalk NetBoot does (BootUtils.a); returns 1 if it did. Otherwise the
 * hook above keeps Mamba's address and Mamba stays transparent. */
int hook_remove_if_first(void);

#endif
