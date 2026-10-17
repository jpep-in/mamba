/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Client SMB résident de MambaTrace (docs/notes/m5-conception.md, option C) :
 * libsmb2 tourne sur une pile privée et alloue dans le bloc de Mamba ; les
 * attentes sont des pompages bornés de MacTCP et de libsmb2.
 */
#ifndef MAMBA_SMB_H
#define MAMBA_SMB_H

#include "MambaTrace.h"

/* Réserve dans le system heap le bloc de libsmb2 (block octets) et la pile privée
 * (stack octets) ; 0 en cas d'échec. Au démarrage seulement. */
int mamba_smb_init(long block, long stack);

/* Connexion au partage (Control kMambaCsConnect), depuis une application,
 * puis montage du volume SMB sur son drive. */
short mamba_smb_connect(MambaConnect *c);

/* Inscrit le drive du volume SMB (dQFSID 'MM', driver .Mamba). */
void mamba_smb_setup(short drive, short drvr_refnum);
short mamba_smb_drive(void);

/* Volume SMB monté ? Uninstall : retire son drive de la drive queue. */
int mamba_smb_mounted(void);
void mamba_smb_uninstall(void);

/* Appelé par le hook : 1 si la requête concerne le volume SMB (ou son
 * MountVol), *result reçoit alors la réponse. a3 : WDCB éventuel de
 * GetVolInfo. */
int mamba_smb_handles(long d0, char *pb, long d1, char *a3, short *result);

/* accRun du driver .Mamba (SystemTask, contexte application) : rend au
 * system heap le bloc et la pile privée après une déconnexion. Rend 1 s'il
 * faut encore du temps. */
int mamba_smb_idle(void);

/* dNeedTime du driver .Mamba (MambaTrace.c). */
void mamba_driver_need_time(int on);

/* SetupWDCB ($D de _HFSDispatch), dans MambaTrace.c. */
short mamba_setup_wdcb(short vref, long proc_id, long dir_id, short *wd);

/* Statistiques (Status kMambaCsSmbStats) ; le haut de pile est mesuré par
 * l'appel, en cherchant le motif posé à l'initialisation. */
const MambaSmbStats *mamba_smb_stats(void);

/* Resource fork du Desktop synthétisé (MambaTrace.c). */
enum { kMambaDesktopRsrcSize = 322 };
const unsigned char *mamba_desktop_rsrc(void);

#endif
