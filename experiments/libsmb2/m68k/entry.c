/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Point d'entrée de mesure, jamais exécuté. Il référence l'API asynchrone dont
 * un volume Mamba en lecture seule aurait besoin (liste de la sonde du
 * 16 octobre 2026) ; --gc-sections élimine tout le reste.
 */
#include <smb2/smb2.h>
#include <smb2/libsmb2.h>

static void (*const mamba_ro_api[])(void) = {
    (void (*)(void))smb2_init_context,
    (void (*)(void))smb2_destroy_context,
    (void (*)(void))smb2_set_user,
    (void (*)(void))smb2_set_password,
    (void (*)(void))smb2_set_domain,
    (void (*)(void))smb2_set_workstation,
    (void (*)(void))smb2_set_security_mode,
    (void (*)(void))smb2_set_authentication,
    (void (*)(void))smb2_set_timeout,
    (void (*)(void))smb2_connect_share_async,
    (void (*)(void))smb2_disconnect_share_async,
    (void (*)(void))smb2_opendir_async,
    (void (*)(void))smb2_readdir,
    (void (*)(void))smb2_closedir,
    (void (*)(void))smb2_open_async,
    (void (*)(void))smb2_pread_async,
    (void (*)(void))smb2_close_async,
    (void (*)(void))smb2_stat_async,
    (void (*)(void))smb2_fstat_async,
    (void (*)(void))smb2_statvfs_async,
    (void (*)(void))smb2_echo_async,
    (void (*)(void))smb2_service,
    (void (*)(void))smb2_get_fd,
    (void (*)(void))smb2_get_fds,
    (void (*)(void))smb2_which_events,
    (void (*)(void))smb2_get_error,
};

volatile unsigned long mamba_ro_api_sum;

void _start(void)
{
    unsigned i;

    for (i = 0; i < sizeof(mamba_ro_api) / sizeof(mamba_ro_api[0]); i++)
        mamba_ro_api_sum += (unsigned long)mamba_ro_api[i];
}
