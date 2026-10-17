/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Deferred CmdDone for asynchronous calls, as AppleShare does
 * (FileMgrHooks.a, "Reentrancy"). The hook keeps the CmdDone address and
 * returns to the async context; while it waits, the parameter block is taken
 * off the FSQueue and FSBusy is released so the File Manager can serve other
 * volumes. A one-shot VBL task completes the call later: it jumps to CmdDone
 * if the File Manager is free, or puts the parameter block at the tail of the
 * FSQueue if it is busy. One deferred call at a time.
 */
#ifndef MAMBA_DEFERRED_COMPLETION_H
#define MAMBA_DEFERRED_COMPLETION_H

/* Set by the hook entry (assembly) when it keeps the CmdDone address. */
extern long mamba_cmddone;

void deferred_completion_init(void);
int deferred_completion_pending(void);

/* Defers the completion of pb with result; the hook then returns 2 so that
 * its entry keeps CmdDone and returns to the async context. */
void deferred_completion_start(char *pb, short result);

#endif
