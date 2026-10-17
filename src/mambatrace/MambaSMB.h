/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Client SMB résident de MambaTrace (docs/notes/m5-conception.md, option C) :
 * libsmb2 tourne sur une pile privée et alloue dans l'arène de Mamba ; les
 * attentes sont des pompages bornés de MacTCP et de libsmb2.
 */
#ifndef MAMBA_SMB_H
#define MAMBA_SMB_H

#include "MambaTrace.h"

/* Réserve dans le system heap l'arène (arena octets) et la pile privée
 * (stack octets) ; 0 en cas d'échec. Au démarrage seulement. */
int mamba_smb_init(long arena, long stack);

/* Connexion au partage (Control kMambaCsConnect), depuis une application. */
short mamba_smb_connect(MambaConnect *c);

#endif
