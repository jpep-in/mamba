/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Mesure hôte : une session SMB en lecture seule avec libsmb2, découpée en
 * phases dont les allocations sont comptées par mamba_alloc. L'API asynchrone
 * est celle que Mamba appellera ; seule la boucle poll() est propre à l'hôte.
 * Le mot de passe est lu dans MAMBA_SMB_PASSWORD et n'est jamais affiché.
 */
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include <smb2/smb2.h>
#include <smb2/libsmb2.h>

#include "mamba_alloc.h"

struct op {
    int done;
    int status;
    void *data;
    char error[256];        /* libsmb2 error when the callback reports a failure */
};

static void op_cb(struct smb2_context *smb2, int status, void *command_data, void *cb_data)
{
    struct op *op = cb_data;

    if (status < 0)
        snprintf(op->error, sizeof(op->error), "%s", smb2_get_error(smb2));
    op->status = status;
    op->data = command_data;
    op->done = 1;
}

static int wait_op(struct smb2_context *smb2, struct op *op)
{
    struct pollfd pfd;

    while (!op->done) {
        pfd.fd = smb2_get_fd(smb2);
        pfd.events = (short)smb2_which_events(smb2);
        pfd.revents = 0;
        if (poll(&pfd, 1, 1000) < 0) {
            if (errno == EINTR) continue;
            perror("poll");
            return -1;
        }
        if (smb2_service(smb2, pfd.revents) < 0) {
            /* libsmb2 closes the socket before calling back with an error;
             * the read that follows then masks that error. */
            if (op->done && op->status < 0) {
                fprintf(stderr, "Échec rapporté (%d) : %s\n", op->status, op->error);
                return -1;
            }
            fprintf(stderr, "smb2_service : %s\n", smb2_get_error(smb2));
            return -1;
        }
    }
    return 0;
}

/* CRC de cksum(1) POSIX, pour comparer la lecture au fichier d'origine. */
static uint32_t cksum_update(uint32_t crc, const uint8_t *p, size_t n)
{
    int i;

    while (n--) {
        crc ^= (uint32_t)*p++ << 24;
        for (i = 0; i < 8; i++)
            crc = (crc & 0x80000000u) ? (crc << 1) ^ 0x04C11DB7u : crc << 1;
    }
    return crc;
}

static uint32_t cksum_final(uint32_t crc, uint64_t len)
{
    uint8_t b;

    for (; len; len >>= 8) {
        b = (uint8_t)(len & 0xff);
        crc = cksum_update(crc, &b, 1);
    }
    return ~crc;
}

static int parse_version(const char *s, enum smb2_negotiate_version *v)
{
    static const struct { const char *name; enum smb2_negotiate_version v; } tab[] = {
        { "any", SMB2_VERSION_ANY }, { "2.02", SMB2_VERSION_0202 }, { "2.10", SMB2_VERSION_0210 },
        { "3.0", SMB2_VERSION_0300 }, { "3.02", SMB2_VERSION_0302 }, { "3.1.1", SMB2_VERSION_0311 },
    };
    size_t i;

    for (i = 0; i < sizeof(tab) / sizeof(tab[0]); i++)
        if (strcmp(s, tab[i].name) == 0) { *v = tab[i].v; return 0; }
    return -1;
}

static void usage(const char *argv0)
{
    fprintf(stderr,
            "Usage : %s [-v 2.02|2.10|3.0|3.02|3.1.1|any] [-s] [-e] [-c taille] [-d dossier] [-m]\n"
            "          smb://[domaine;]utilisateur@serveur[:port]/partage/chemin/fichier\n"
            "  -s signature exigée, -e chiffrement, -c taille de lecture (4096 par défaut),\n"
            "  -d dossier à énumérer (dossier du fichier par défaut), -m lecture de AFP_AfpInfo.\n"
            "  Mot de passe : variable d'environnement MAMBA_SMB_PASSWORD.\n", argv0);
}

int main(int argc, char **argv)
{
    enum smb2_negotiate_version version = SMB2_VERSION_ANY;
    struct smb2_context *smb2 = NULL;
    struct smb2_url *url = NULL;
    struct smb2_stat_64 st;
    struct smb2fh *fh;
    struct smb2dir *dir;
    struct op op;
    const char *password = getenv("MAMBA_SMB_PASSWORD");
    const char *list_dir = NULL;
    char *parent = NULL, *stream = NULL, *slash;
    uint8_t *buf = NULL;
    uint64_t offset = 0;
    uint32_t chunk = 4096, crc = 0;
    long entries = 0;
    int opt, sign = 0, seal = 0, finder_info = 0, rc = 1;

    while ((opt = getopt(argc, argv, "v:sec:d:m")) != -1) {
        switch (opt) {
        case 'v': if (parse_version(optarg, &version)) { usage(argv[0]); return 2; } break;
        case 's': sign = 1; break;
        case 'e': seal = 1; break;
        case 'c': chunk = (uint32_t)strtoul(optarg, NULL, 10); break;
        case 'd': list_dir = optarg; break;
        case 'm': finder_info = 1; break;
        default: usage(argv[0]); return 2;
        }
    }
    if (optind != argc - 1 || chunk == 0) { usage(argv[0]); return 2; }
    memset(&st, 0, sizeof(st));
    buf = malloc(chunk);
    if (buf == NULL) return 1;

    mamba_alloc_phase_begin("contexte");
    smb2 = smb2_init_context();
    if (smb2 == NULL) { fprintf(stderr, "smb2_init_context a échoué\n"); goto done; }
    url = smb2_parse_url(smb2, argv[optind]);
    if (url == NULL || url->path == NULL || url->path[0] == '\0') {
        fprintf(stderr, "URL invalide (un chemin de fichier est requis) : %s\n", smb2_get_error(smb2));
        goto done;
    }
    smb2_set_version(smb2, version);
    /* security_mode ne fait que l'annoncer au serveur ; smb2_set_sign fait signer.
     * Annoncer SIGNING_REQUIRED sans smb2_set_sign envoie des signatures nulles. */
    smb2_set_security_mode(smb2, SMB2_NEGOTIATE_SIGNING_ENABLED
                                 | (sign ? SMB2_NEGOTIATE_SIGNING_REQUIRED : 0));
    smb2_set_sign(smb2, sign);
    if (seal) smb2_set_seal(smb2, 1);
    if (url->domain) smb2_set_domain(smb2, url->domain);
    if (password) smb2_set_password(smb2, password);
    smb2_set_timeout(smb2, 30);
    mamba_alloc_phase_end();

    parent = strdup(url->path);
    if (parent == NULL) goto done;
    slash = strrchr(parent, '/');
    if (slash) *slash = '\0'; else parent[0] = '\0';

    mamba_alloc_phase_begin("connexion");
    memset(&op, 0, sizeof(op));
    if (smb2_connect_share_async(smb2, url->server, url->share, url->user, op_cb, &op) < 0
        || wait_op(smb2, &op) < 0 || op.status < 0) {
        mamba_alloc_phase_end();
        fprintf(stderr, "Connexion impossible : %s\n", smb2_get_error(smb2));
        goto done;
    }
    mamba_alloc_phase_end();

    mamba_alloc_phase_begin("enumeration");
    memset(&op, 0, sizeof(op));
    if (smb2_opendir_async(smb2, list_dir ? list_dir : parent, op_cb, &op) < 0
        || wait_op(smb2, &op) < 0 || op.status < 0) {
        mamba_alloc_phase_end();
        fprintf(stderr, "Énumération impossible : %s\n", smb2_get_error(smb2));
        goto disconnect;
    }
    dir = op.data;
    while (smb2_readdir(smb2, dir) != NULL) entries++;
    smb2_closedir(smb2, dir);
    mamba_alloc_phase_end();

    mamba_alloc_phase_begin("stat");
    memset(&op, 0, sizeof(op));
    if (smb2_stat_async(smb2, url->path, &st, op_cb, &op) < 0
        || wait_op(smb2, &op) < 0 || op.status < 0) {
        mamba_alloc_phase_end();
        fprintf(stderr, "stat impossible : %s\n", smb2_get_error(smb2));
        goto disconnect;
    }
    mamba_alloc_phase_end();

    mamba_alloc_phase_begin("lecture");
    memset(&op, 0, sizeof(op));
    if (smb2_open_async(smb2, url->path, O_RDONLY, op_cb, &op) < 0
        || wait_op(smb2, &op) < 0 || op.status < 0) {
        mamba_alloc_phase_end();
        fprintf(stderr, "Ouverture impossible : %s\n", smb2_get_error(smb2));
        goto disconnect;
    }
    fh = op.data;
    for (;;) {
        memset(&op, 0, sizeof(op));
        if (smb2_pread_async(smb2, fh, buf, chunk, offset, op_cb, &op) < 0
            || wait_op(smb2, &op) < 0 || op.status < 0) {
            fprintf(stderr, "Lecture interrompue à %llu : %s\n", (unsigned long long)offset,
                    smb2_get_error(smb2));
            break;
        }
        if (op.status == 0) break;
        crc = cksum_update(crc, buf, (size_t)op.status);
        offset += (uint64_t)op.status;
    }
    memset(&op, 0, sizeof(op));
    if (smb2_close_async(smb2, fh, op_cb, &op) == 0) wait_op(smb2, &op);
    mamba_alloc_phase_end();

    if (finder_info) {
        mamba_alloc_phase_begin("finder-info");
        if (asprintf(&stream, "%s:AFP_AfpInfo", url->path) < 0) stream = NULL;
        memset(&op, 0, sizeof(op));
        if (stream == NULL || smb2_open_async(smb2, stream, O_RDONLY, op_cb, &op) < 0
            || wait_op(smb2, &op) < 0 || op.status < 0) {
            mamba_alloc_phase_end();
            fprintf(stderr, "AFP_AfpInfo indisponible : %s\n", smb2_get_error(smb2));
        } else {
            fh = op.data;
            memset(&op, 0, sizeof(op));
            if (smb2_pread_async(smb2, fh, buf, chunk < 60 ? chunk : 60, 0, op_cb, &op) == 0
                && wait_op(smb2, &op) == 0 && op.status >= 24)
                printf("Finder Info : type '%.4s', créateur '%.4s'\n", (char *)buf + 16, (char *)buf + 20);
            memset(&op, 0, sizeof(op));
            if (smb2_close_async(smb2, fh, op_cb, &op) == 0) wait_op(smb2, &op);
            mamba_alloc_phase_end();
        }
    }
    rc = offset == st.smb2_size ? 0 : 1;

disconnect:
    mamba_alloc_phase_begin("deconnexion");
    memset(&op, 0, sizeof(op));
    if (smb2_disconnect_share_async(smb2, op_cb, &op) == 0) wait_op(smb2, &op);
    mamba_alloc_phase_end();

    printf("\nDialecte négocié : 0x%04x ; lecture max. annoncée : %u octets\n",
           smb2_get_dialect(smb2), smb2_get_max_read_size(smb2));
    printf("Entrées énumérées : %ld ; taille stat : %llu ; octets lus : %llu ; cksum : %lu %llu\n",
           entries, (unsigned long long)st.smb2_size, (unsigned long long)offset,
           (unsigned long)cksum_final(crc, offset), (unsigned long long)offset);

done:
    mamba_alloc_phase_begin("destruction");
    if (url) smb2_destroy_url(url);
    if (smb2) smb2_destroy_context(smb2);
    mamba_alloc_phase_end();
    mamba_alloc_report();
    free(stream);
    free(parent);
    free(buf);
    return rc;
}
