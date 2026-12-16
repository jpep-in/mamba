/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * The .Mamba driver. The Finder asks the driver of a volume's drive for its
 * icon (Control csCode 21 and 22, IM V-470); without a driver it shows a
 * floppy disk. The driver also carries Mamba's own Control and Status codes
 * (mamba_api.h) and gets periodic time (accRun) to release the SMB client's
 * memory outside the hook.
 */
#ifndef MAMBA_DRIVER_H
#define MAMBA_DRIVER_H

/* Puts the driver in a free unit table entry and opens it; returns its
 * refnum, or 0 on failure. */
short driver_install(void);

/* Copies the 'vers' 1 resource of the Mamba file, at boot while the file is
 * still the current resource file, for Status kMambaCsVersion. */
void driver_record_version(void);

/* dNeedTime: SystemTask then calls the driver with Control accRun
 * (csCode 65) on every pass, in application context (IM I-444, II-189). */
void driver_request_periodic_time(int on);

#endif
