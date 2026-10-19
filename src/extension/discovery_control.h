/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Control kMambaCsDiscover of the .Mamba driver (mamba_api.h).
 */
#ifndef MAMBA_DISCOVERY_CONTROL_H
#define MAMBA_DISCOVERY_CONTROL_H

#include <MacTypes.h>

#include "mamba_api.h"

/* Searches, fills request; returns noErr, or memFullErr when the target
 * list cannot be allocated. */
OSErr discovery_control(MambaDiscovery *request);

#endif
