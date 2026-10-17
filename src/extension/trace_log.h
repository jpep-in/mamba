/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Trace of the requests the File Manager hands to the hook, kept in RAM in
 * the resident data and read by MambaTest (Status kMambaCsTraceLog) or by
 * the host through ToExtFS - 4. Circular: the most recent entries, which
 * explain the end state of a test, overwrite the oldest.
 */
#ifndef MAMBA_TRACE_LOG_H
#define MAMBA_TRACE_LOG_H

#include "mamba_api.h"

/* Global: the hook entry publishes its address (assembly). */
extern MambaTraceLog gTraceLog;

/* answer: the result given, or 1 when the request is passed on. */
void trace_request(long d0, const char *pb, long return_address, short answer);

#endif
