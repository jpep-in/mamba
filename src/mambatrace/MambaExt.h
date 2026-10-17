/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Type et créateur Macintosh d'après l'extension d'un nom, pour les fichiers
 * sans Finder Info (partage non HFS, fichier venu d'un système moderne).
 * Table de Basilisk II (voir MambaExt.c). Code pur, testé sur l'hôte
 * (tests/hote/test_ext.c).
 */
#ifndef MAMBA_EXT_H
#define MAMBA_EXT_H

/* Écrit type puis créateur (8 octets) dans finfo et rend 1 si l'extension
 * de name (UTF-8 ou ASCII, terminé par 0) est connue ; 0 sinon. */
int mamba_ext_type(const char *name, unsigned char finfo[8]);

#endif
