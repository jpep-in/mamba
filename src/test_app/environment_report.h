/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * What the external file system depends on, read only: machine, memory,
 * VCB queue, drive queue, unit table and network drivers.
 */
#ifndef MAMBA_ENVIRONMENT_REPORT_H
#define MAMBA_ENVIRONMENT_REPORT_H

void report_environment(void);
void report_volumes(void);
void report_drives(void);
void report_drivers(void);
void report_ethernet(void);

#endif
