/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Client SMB résident de MambaTrace (voir MambaSMB.h).
 */
#include <Events.h>
#include <Files.h>
#include <Memory.h>

#include <fcntl.h>

#include <errno.h>
#include <stdlib.h>
#include <string.h>

#include "MambaBlock.h"
#include "MambaExt.h"
#include "MambaNet.h"
#include "MambaSMB.h"
#include "mamba_socket.h"

#include <smb2/smb2.h>
#include <smb2/libsmb2.h>
#include <smb2/libsmb2-raw.h>
#include <smb2/smb2-errors.h>

static char *gStackBase, *gStackTop;
static int gOnStack;
static MambaSmbStats gStats;
static int gAapl;                      /* AAPL : 0 pas essayé, 1 readdirattr, -1 non */

enum { kTicks = 0x16A };                       /* Ticks, low memory */
#define kStackFill 0x4D4D4D4DUL                /* motif de la pile privée inutilisée */
static struct smb2_context *gSmb;

/* long mamba_on_stack(long (*fn)(void *), void *arg, char *top) : appelle fn
 * sur la pile privée (sommet top), puis rétablit la pile de l'appelant. */
__asm__(
    "    .text\n"
    "    .globl mamba_on_stack\n"
    "mamba_on_stack:\n"
    "    move.l 4(%sp),%a0\n"              /* fn */
    "    move.l 8(%sp),%d0\n"              /* arg */
    "    move.l 12(%sp),%a1\n"             /* sommet de la pile privée */
    "    move.l %sp,-(%a1)\n"              /* ancienne pile, gardée sur la nouvelle */
    "    move.l %a1,%sp\n"
    "    move.l %d0,-(%sp)\n"
    "    jsr (%a0)\n"
    "    addq.l #4,%sp\n"
    "    move.l (%sp),%sp\n"               /* retour sur la pile de l'appelant */
    "    rts\n");
extern long mamba_on_stack(long (*fn)(void *), void *arg, char *top);

/* Appelle fn sur la pile privée, sauf si l'on y est déjà. La pile privée
 * est dans le system heap, sous la zone de l'application : le « stack
 * sniffer » de la VBL (VerticalRetraceMgr.a) y verrait une collision avec
 * le tas (dsStknHeap, constaté sous Snow). Comme le SCSI Manager 4.3 d'Apple
 * (HALc96Routines.a), on garde StkLowPt ($110), on le met à zéro pour
 * suspendre ce contrôle, puis on le rétablit. */
static long on_private_stack(long (*fn)(void *), void *arg)
{
    volatile long *stk_low_pt = (volatile long *)0x110;
    long r, saved;

    if (gOnStack)
        return fn(arg);
    gOnStack = 1;
    saved = *stk_low_pt;
    *stk_low_pt = 0;
    r = mamba_on_stack(fn, arg, gStackTop);
    *stk_low_pt = saved;
    gOnStack = 0;
    return r;
}

/* Bloc de libsmb2 et pile privée : réservés au démarrage, rendues après la
 * déconnexion (mamba_smb_idle), réservées de nouveau à la connexion
 * suivante. Toujours en contexte application : jamais depuis le hook. */
static void *gBlockMem;
static long gBlockSize, gStackSize;

int mamba_smb_init(long block, long stack)
{
    void *a;
    char *s;
    long i;

    gBlockSize = block;
    gStackSize = stack;
    a = NewPtrSys(block);
    s = NewPtrSys(stack);
    if (a == NULL || s == NULL || !mamba_block_init(a, (size_t)block)) {
        if (a != NULL)
            DisposePtr((Ptr)a);
        if (s != NULL)
            DisposePtr((Ptr)s);
        return 0;
    }
    gBlockMem = a;
    gStackBase = s;
    gStackTop = s + (stack & ~3L);
    for (i = 0; i < (stack & ~3L); i += 4)                  /* motif du haut de pile */
        *(uint32_t *)(s + i) = kStackFill;
    gStats.stack_size = (uint32_t)(stack & ~3L);
    return 1;
}

typedef struct SmbWait {
    volatile int done;
    int status;
    void *data;
} SmbWait;

static void smb_cb(struct smb2_context *smb2, int status, void *command_data, void *cb_data)
{
    SmbWait *w = (SmbWait *)cb_data;

    (void)smb2;
    w->status = status;
    w->data = command_data;
    w->done = 1;
}

/* Fait tourner libsmb2 jusqu'au rappel ou au délai : les événements prêts
 * viennent de l'état des opérations MacTCP, dont les routines de fin
 * continuent de tourner au niveau d'interruption. */
/*
 * Connexion perdue : une erreur de transport, ou une requête sans réponse
 * dans son délai, déclare la connexion perdue. Aucune requête ne part plus
 * ensuite, et toute opération qui irait sur le réseau échoue aussitôt
 * (ioErr), au lieu d'attendre son délai ; les métadonnées déjà lues restent
 * servies. Une requête n'est jamais abandonnée sans cela : les contextes
 * d'attente sont statiques, et les rappels tardifs, que libsmb2 fait à la
 * destruction du contexte (SMB2_STATUS_SHUTDOWN), ne visent jamais une pile
 * réutilisée. Pas de reconnexion automatique : le mot de passe est effacé
 * après la connexion ; il faut démonter puis se reconnecter.
 */
static int gLost;
/* Délai d'une requête servie dans le hook, pendant lequel le Mac attend :
 * au-delà, la connexion est déclarée perdue. 15 s laissent passer une
 * réponse de 16 Ko sur un lien lent (MacIP sur LocalTalk : quelques Ko/s). */
#define kRequestTicks (15 * 60L)
static int gReleaseWanted;           /* bloc à rendre au prochain accRun */

static int smb_pump(SmbWait *w, long ticks)
{
    unsigned long deadline = TickCount() + (unsigned long)ticks;

    if (gLost)
        return -ENOTCONN;
    while (!w->done && TickCount() < deadline) {
        short ready = mamba_socket_events(smb2_get_fd(gSmb), (short)smb2_which_events(gSmb));

        if (ready != 0 && smb2_service(gSmb, ready) < 0)
            break;
    }
    if (w->done)
        return w->status;
    gLost = 1;
    gStats.losses++;
    return -ENOTCONN;
}

void mamba_smb_set_share(const char *share);

static long connect_body(void *arg)
{
    MambaConnect *c = (MambaConnect *)arg;
    static SmbWait w;
    int st;

    if (gSmb != NULL)
        return -EISCONN;
    gLost = 0;
    if ((gSmb = smb2_init_context()) == NULL)
        return -ENOMEM;
    smb2_set_user(gSmb, c->user);
    smb2_set_password(gSmb, c->password);
    smb2_set_security_mode(gSmb, SMB2_NEGOTIATE_SIGNING_ENABLED);
    smb2_set_version(gSmb, SMB2_VERSION_0210);
    mamba_smb_set_share(c->share);
    memset(&w, 0, sizeof(w));
    st = smb2_connect_share_async(gSmb, c->server, c->share, c->user, smb_cb, &w);
    if (st == 0)
        st = smb_pump(&w, 60 * 60L);
    if (st != 0) {
        smb2_destroy_context(gSmb);
        gSmb = NULL;
        gLost = 0;
    }
    return st;
}

short mamba_smb_connect(MambaConnect *c)
{
    long t0 = TickCount();

    if (gBlockMem == NULL && !mamba_smb_init(gBlockSize, gStackSize)) {
        memset(c->password, 0, sizeof(c->password));
        return memFullErr;                                  /* system heap trop plein */
    }
    gReleaseWanted = 0;
    c->result = on_private_stack(connect_body, c);
    memset(c->password, 0, sizeof(c->password));
    if (c->result == 0 && mamba_smb_drive() != 0) {
        /* Montage du volume SMB : MountVol sur notre drive, servi par le hook. */
        ParamBlockRec pb;

        memset(&pb, 0, sizeof(pb));
        pb.volumeParam.ioVRefNum = mamba_smb_drive();
        c->mount = PBMountVol(&pb);
    }
    c->ticks = TickCount() - t0;
    return c->result == 0 ? noErr : ioErr;
}

/* ---- Volume servi par SMB (E3) ---------------------------------------
 *
 * Second drive et second VCB, en lecture seule. Le catalogue est une table
 * de nœuds remplie dossier par dossier par smb2_opendir ; les noms UTF-8 sont
 * convertis en MacRoman (ASCII et Latin-1), un nom non convertible, contenant
 * « : » ou de plus de 31 octets est écarté et compté, jamais tronqué. Le
 * Desktop exigé par le Finder sur un volume verrouillé est synthétisé à la
 * racine. Chaque requête est servie dans le hook, sur la pile privée, par un
 * pompage borné de libsmb2 et MacTCP.
 */
enum {
    kSmbVRefNum = -78,
    kSmbRootID = 2,
    kSmbDesktopID = 3,
    kSmbMaxNodes = 512,
    kSmbMaxOpen = 8,
    kFCBSPtr = 0x34E,
    kFSFCBLen = 0x3F6,
    kReqstVol = 0x3EE,
    kVCBQHdr = 0x356,
    kDrvQHdr = 0x308,
    kHFSBit = 0x0200,
    kBusyBit = 0x0040,
    kMacEpoch = 2082844800UL           /* secondes de 1904 à 1970 */
};

typedef struct SmbNode {
    int32_t id, parent;
    uint64_t fileid;                   /* FileId du serveur, 0 s'il n'en donne pas */
    uint32_t used;                     /* dossier : dernier usage (gClock) */
    int16_t hnext;                     /* chaîne de l'index par ID : emplacement + 1 */
    uint8_t dir, listed;
    unsigned char name[33];            /* Pascal, MacRoman, suivi d'un 0 */
    char *uname;                       /* nom UTF-8 côté serveur s'il diffère,
                                          dans le bloc ; NULL sinon */
    uint32_t size, mtime;
    uint8_t meta;                      /* Finder Info et resource fork lus */
    uint8_t finfo[10];                 /* type, créateur, fdFlags (AFP_AfpInfo) */
    uint32_t rsize;                    /* taille du flux AFP_Resource */
    uint16_t rank;                     /* rang dans le dossier, ordre du listage */
} SmbNode;

/*
 * Positions des icônes. Sans le bit fInited de fdFlags/frFlags, le Finder
 * place lui-même chaque icône et ignore fdLocation ; sur un volume
 * verrouillé, il ne peut pas écrire les positions trouvées et recommence à
 * chaque ouverture. Constaté sous Snow (Plus) : Dossier-200 s'ouvrait en 80
 * à 100 s émulées sans aucun trafic réseau, et en 8 à 15 s avec fInited et
 * une grille. Mamba donne donc fInited et une grille d'après le rang, plus
 * une vue par icônes (frView $0100) et un rectangle de fenêtre
 * (docs/notes/interface-externe-system6.md, Finder Info constaté sous Snow).
 */
enum {
    kFinderInited = 0x0100, kFinderIconView = 0x0100,
    kGridCols = 6, kGridH = 64, kGridV = 64, kGridLeft = 24, kGridTop = 10
};


static SmbNode gNodes[kSmbMaxNodes];
/* IDs Mac : dérivés du FileId du serveur (stables d'un listage à l'autre,
 * donc après une éviction), entre kFirstID et kFallbackID ; sinon, en cas
 * d'absence ou de collision, numérotés à partir de kFallbackID. */
enum { kFirstID = 16, kBuckets = 256 };
#define kFallbackID 0x40000000L
static int32_t gNextID = kFallbackID;
static int16_t gBucket[kBuckets];      /* index par ID : emplacement + 1 */
static uint32_t gClock;                /* horloge d'usage des dossiers */
static VCB gSmbVCB;
static int gSmbMounted;
static struct {
    char flags[4];
    DrvQEl q;
} gSmbDrive;
static struct {
    int16_t refnum;
    struct smb2fh *fh;
} gOpen[kSmbMaxOpen];
static char gShare[32];

static int16_t rd16(const char *p) { return *(const int16_t *)p; }
static int32_t rd32(const char *p) { return *(const int32_t *)p; }
static void wr16(char *p, int16_t v) { *(int16_t *)p = v; }
static void wr32(char *p, int32_t v) { *(int32_t *)p = v; }
static void put_grid(char *loc, uint16_t rank)
{
    wr16(loc, (int16_t)(kGridTop + (rank / kGridCols) * kGridV));   /* v */
    wr16(loc + 2, (int16_t)(kGridLeft + (rank % kGridCols) * kGridH)); /* h */
}
static char *fcb_base(void) { return *(char **)kFCBSPtr; }

const MambaSmbStats *mamba_smb_stats(void)
{
    const uint32_t *p = (const uint32_t *)gStackBase;
    const MambaBlockStats *as = mamba_block_stats();

    if (gStackBase != NULL) {
        while ((char *)p < gStackTop && *p == kStackFill)
            p++;
        gStats.stack_used = (uint32_t)(gStackTop - (char *)p);
    }
    gStats.block_peak = (uint32_t)as->peak;
    gStats.block_size = (uint32_t)as->size;
    gStats.block_used = (uint32_t)as->used;
    gStats.reserved = gBlockMem != NULL ? (uint32_t)(gBlockSize + gStackSize) : 0;
    gStats.connected = gSmb != NULL && !gLost;
    gStats.aapl = gAapl;
    return &gStats;
}

/* UTF-8 vers MacRoman : ASCII, puis U+00A0 à U+00FF ; 0 si impossible. */
static int utf8_to_macroman(const char *u, unsigned char *out, int max)
{
    static const unsigned char latin1[96] = {
        0xCA, 0xC1, 0xA2, 0xA3, 0x00, 0xB4, 0x00, 0xA4, 0xAC, 0xA9, 0xBB, 0xC7, 0xC2, 0x00, 0xA8, 0xF8,
        0xA1, 0xB1, 0x00, 0x00, 0xAB, 0xB5, 0xA6, 0xE1, 0xFC, 0x00, 0xBC, 0xC8, 0x00, 0x00, 0x00, 0xC0,
        0xCB, 0xE7, 0xE5, 0xCC, 0x80, 0x81, 0xAE, 0x82, 0xE9, 0x83, 0xE6, 0xE8, 0xED, 0xEA, 0xEB, 0xEC,
        0x00, 0x84, 0xF1, 0xEE, 0xEF, 0xCD, 0x85, 0x00, 0xAF, 0xF4, 0xF2, 0xF3, 0x86, 0x00, 0x00, 0xA7,
        0x88, 0x87, 0x89, 0x8B, 0x8A, 0x8C, 0xBE, 0x8D, 0x8F, 0x8E, 0x90, 0x91, 0x93, 0x92, 0x94, 0x95,
        0x00, 0x96, 0x98, 0x97, 0x99, 0x9B, 0x9A, 0xD6, 0xBF, 0x9D, 0x9C, 0x9E, 0x9F, 0x00, 0x00, 0xD8,
    };
    const unsigned char *s = (const unsigned char *)u;
    int n = 0;

    while (*s) {
        unsigned c = *s++;

        if (c >= 0x80) {
            if ((c & 0xE0) != 0xC0 || (*s & 0xC0) != 0x80)
                return 0;
            c = (c & 0x1F) << 6 | (*s++ & 0x3F);
            if (c < 0xA0 || c > 0xFF || latin1[c - 0xA0] == 0)
                return 0;
            c = latin1[c - 0xA0];
        } else if (c == ':' || c < 0x20) {
            return 0;
        }
        if (n >= max)
            return 0;
        out[1 + n++] = (unsigned char)c;
    }
    out[0] = (unsigned char)n;
    return n > 0;
}

static SmbNode *node_by_id(int32_t id)
{
    int16_t k;

    if (id == 0)
        return NULL;
    for (k = gBucket[id & (kBuckets - 1)]; k != 0; k = gNodes[k - 1].hnext)
        if (gNodes[k - 1].id == id)
            return &gNodes[k - 1];
    return NULL;
}

/* Donne son ID à un nœud et l'inscrit dans l'index. */
static void node_set_id(SmbNode *n, int32_t id)
{
    int16_t *b = &gBucket[id & (kBuckets - 1)];

    n->id = id;
    n->hnext = *b;
    *b = (int16_t)(n - gNodes + 1);
}

static void node_unindex(SmbNode *n)
{
    int16_t *k = &gBucket[n->id & (kBuckets - 1)], self = (int16_t)(n - gNodes + 1);

    while (*k != 0 && *k != self)
        k = &gNodes[*k - 1].hnext;
    if (*k == self)
        *k = n->hnext;
}

/* ID stable : d'après le FileId de 64 bits s'il est non nul ; sinon d'après
 * le dossier parent et le nom côté serveur (FNV-1a 32 bits). Samba vfs_fruit
 * rend des FileId nuls à un client AAPL (constaté avec Samba 4.19 ;
 * vraisemblablement fruit:zero_file_id). Repli numéroté en cas de collision. */
static int32_t id_for(uint64_t fileid, int32_t parent, const char *uname)
{
    int32_t id;

    if (fileid != 0) {
        id = (int32_t)((uint32_t)fileid ^ (uint32_t)(fileid >> 32)) & 0x3FFFFFFF;
    } else {
        uint32_t h = 2166136261UL;
        int k;

        for (k = 0; k < 4; k++)
            h = (h ^ (uint8_t)((uint32_t)parent >> (8 * k))) * 16777619UL;
        while (*uname != 0)
            h = (h ^ (uint8_t)*uname++) * 16777619UL;
        id = (int32_t)(h & 0x3FFFFFFF);
    }
    if (id < kFirstID)
        id += kFirstID;
    if (node_by_id(id) != NULL) {                           /* collision */
        gStats.id_collisions++;
        return gNextID++;
    }
    return id;
}

/* Curseur d'énumération de child_at : le Finder demande les index 1, 2, …
 * n d'un même dossier ; reprendre après le dernier trouvé rend l'énumération
 * linéaire au lieu de quadratique. Invalidé à chaque changement de table. */
static struct {
    int32_t dir;
    int index, slot, files_only;
} gCursor;
static int gFreeHint;                  /* premier emplacement peut-être libre */

static SmbNode *node_new(void)
{
    int k;

    gCursor.dir = 0;
    for (k = 0; k < kSmbMaxNodes; k++) {
        int i = (gFreeHint + k) % kSmbMaxNodes;

        if (gNodes[i].id == 0) {
            memset(&gNodes[i], 0, sizeof(gNodes[i]));
            gFreeHint = i + 1;
            return &gNodes[i];
        }
    }
    return NULL;
}

static void node_free(SmbNode *n)
{
    if (n->id != 0)
        node_unindex(n);
    free(n->uname);
    memset(n, 0, sizeof(*n));
    gCursor.dir = 0;
    if (n - gNodes < gFreeHint)
        gFreeHint = (int)(n - gNodes);
}

/* Nom côté serveur : le nom MacRoman quand il est en ASCII. */
static const char *node_uname(const SmbNode *n)
{
    return n->uname != NULL ? n->uname : (const char *)n->name + 1;
}

/* Chemin du serveur : noms UTF-8 joints par « / », racine vide. */
static void path_of(const SmbNode *n, char *out, size_t max)
{
    const SmbNode *chain[16];
    int depth = 0, i;
    size_t len = 0;

    while (n != NULL && n->id != kSmbRootID && depth < 16) {
        chain[depth++] = n;
        n = node_by_id(n->parent);
    }
    out[0] = 0;
    for (i = depth - 1; i >= 0; i--) {
        size_t l = strlen(node_uname(chain[i]));

        if (len + l + 2 >= max)
            return;
        if (len > 0)
            out[len++] = '/';
        memcpy(out + len, node_uname(chain[i]), l + 1);
        len += l;
    }
}

/* Listage d'un dossier par l'API raw de libsmb2 : CREATE, QUERY_DIRECTORY
 * par réponses d'au plus kListChunk octets, décodées dans la table des nœuds
 * au fil de l'eau, puis CLOSE. smb2_opendir garderait toute la liste et
 * demande des réponses de 64 Ko : 108 Ko de pic dans le bloc pour 200 entrées. */
enum { kListChunk = 16384 };

typedef struct ListCtx {
    SmbWait w;
    SmbNode *d;
    smb2_file_id fid;
    int full;                          /* table des nœuds ou bloc plein */
    int more;                          /* réponse avec des entrées */
    int aapl_asked;                    /* contexte AAPL joint au CREATE */
    uint16_t count;                    /* entrées retenues, pour le rang */
    int relist;                        /* le dossier a gardé des enfants */
} ListCtx;

/*
 * Extension AAPL (Apple, reprise par Samba vfs_fruit ; constantes de
 * libcli/smb/smb2_create_ctx.h, traitement dans vfs_fruit.c check_aapl).
 * Un create context « AAPL » de 24 octets sur un CREATE de la connexion :
 * commande SERVER_QUERY (1), bitmap de requête SERVER_CAPS (1), capacités
 * du client SUPPORTS_READ_DIR_ATTR (1). Si le serveur rend ce bit dans ses
 * capacités, QUERY_DIRECTORY en FILE_ID_BOTH_DIRECTORY_INFORMATION porte,
 * à la place du nom court, la taille de la resource fork et le Finder Info
 * de chaque entrée (Samba, smbd_marshall_dir_entry) : un listage suffit,
 * comme le catalogue HFS. Sinon, les métadonnées sont lues par lots.
 */
static const unsigned char kAaplContext[48] = {
    0, 0, 0, 0,                        /* Next : dernier contexte */
    16, 0, 4, 0,                       /* NameOffset 16, NameLength 4 */
    0, 0, 24, 0,                       /* Reserved, DataOffset 24 */
    24, 0, 0, 0,                       /* DataLength 24 */
    'A', 'A', 'P', 'L', 0, 0, 0, 0,    /* nom, alignement sur 8 */
    1, 0, 0, 0, 0, 0, 0, 0,            /* commande SERVER_QUERY, réservé */
    1, 0, 0, 0, 0, 0, 0, 0,            /* bitmap : SERVER_CAPS */
    1, 0, 0, 0, 0, 0, 0, 0             /* client : SUPPORTS_READ_DIR_ATTR */
};

static uint32_t le32(const uint8_t *p)
{
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

static uint64_t le64(const uint8_t *p)
{
    return (uint64_t)le32(p) | (uint64_t)le32(p + 4) << 32;
}

/* Contextes de la réponse au CREATE ([MS-SMB2] 2.2.14.2) : capacités AAPL. */
static int aapl_readdirattr(const uint8_t *ctx, uint32_t len)
{
    uint32_t off = 0;

    while (off + 16 <= len) {
        const uint8_t *e = ctx + off;
        uint32_t next = le32(e), noff = e[4] | e[5] << 8, nlen = e[6] | e[7] << 8;
        uint32_t doff = e[10] | e[11] << 8, dlen = le32(e + 12);

        if (nlen == 4 && off + noff + 4 <= len && memcmp(e + noff, "AAPL", 4) == 0 &&
            dlen >= 24 && off + doff + dlen <= len) {
            const uint8_t *d = e + doff;

            /* commande, réservé, bitmap de réponse, puis capacités du serveur */
            return le32(d) == 1 && (le64(d + 8) & 1) != 0 && (le64(d + 16) & 1) != 0;
        }
        if (next == 0 || next > len - off)
            break;
        off += next;
    }
    return 0;
}

static void list_create_cb(struct smb2_context *smb2, int status, void *data, void *cb_data)
{
    ListCtx *c = (ListCtx *)cb_data;
    struct smb2_create_reply *rep = (struct smb2_create_reply *)data;

    (void)smb2;
    if (status == 0) {
        memcpy(c->fid, rep->file_id, SMB2_FD_SIZE);
        if (c->aapl_asked)
            gAapl = rep->create_context != NULL &&
                    aapl_readdirattr(rep->create_context, rep->create_context_length) ? 1 : -1;
    }
    c->w.status = status;
    c->w.done = 1;
}

/* Entrée de dossier décodée, quelle que soit la classe d'information. */
typedef struct ListEntry {
    const char *name;                  /* UTF-8 */
    uint32_t attributes;
    uint64_t size;
    uint32_t mtime;                    /* secondes depuis 1970 */
    uint64_t fileid;
    const uint8_t *aapl;               /* 24 octets AAPL (rsize, Finder Info), ou NULL */
} ListEntry;

static int16_t open_refnum(int32_t id);

/* Enfant gardé lors d'une relecture (dossier, fichier ouvert, ou tout
 * enfant si l'éviction n'a rien retiré) : même FileId, ou même nom côté
 * serveur si le serveur n'en donne pas. */
static SmbNode *kept_child(int32_t dir, const ListEntry *fs)
{
    int i;

    for (i = 0; i < kSmbMaxNodes; i++) {
        SmbNode *n = &gNodes[i];

        if (n->id == 0 || n->parent != dir || n->id == kSmbDesktopID)
            continue;
        if (fs->fileid != 0 ? n->fileid == fs->fileid : strcmp(node_uname(n), fs->name) == 0)
            return n;
    }
    return NULL;
}

/*
 * Éviction : la table de nœuds sert tout le volume. Quand elle est pleine,
 * les fichiers du dossier listé le moins récemment utilisé sont oubliés ; le
 * dossier sera relu à la demande. Jamais évincés : les dossiers (leurs dirID
 * sont dans les WDCB, les fenêtres du Finder, Standard File), les fichiers
 * ouverts (FCB), le Desktop, et les enfants du dossier en cours de listage.
 * Les IDs, dérivés du FileId, restent les mêmes après relecture. Rend le
 * nombre de nœuds libérés.
 */
static int evict(const SmbNode *keep)
{
    int tries, i, freed = 0;

    for (tries = 0; tries < 4 && freed == 0; tries++) {
        SmbNode *victim = NULL;

        for (i = 0; i < kSmbMaxNodes; i++) {
            SmbNode *d = &gNodes[i];

            if (d->id != 0 && d->dir && d->listed && d != keep &&
                (victim == NULL || d->used < victim->used))
                victim = d;
        }
        if (victim == NULL)
            break;
        for (i = 0; i < kSmbMaxNodes; i++) {
            SmbNode *n = &gNodes[i];

            if (n->id != 0 && n->parent == victim->id && !n->dir && n->id != kSmbDesktopID &&
                open_refnum(n->id) == 0) {
                node_free(n);
                freed++;
            }
        }
        if (freed > 0)
            victim->listed = 0;                             /* à relire */
        else
            victim->used = gClock;                          /* rien à prendre ici */
    }
    if (freed > 0) {
        gStats.evictions++;
        gStats.evicted += (uint32_t)freed;
    }
    return freed;
}

/* Ajoute une entrée au dossier c->d ; 0 si la table ou le bloc est plein. */
static int list_add(ListCtx *c, const ListEntry *fs)
{
    SmbNode *n = NULL;

    if (strcmp(fs->name, ".") == 0 || strcmp(fs->name, "..") == 0)
        return 1;
    if (c->relist)
        n = kept_child(c->d->id, fs);
    if (n == NULL) {
        if ((n = node_new()) == NULL && evict(c->d) > 0)
            n = node_new();
        if (n == NULL)
            return 0;
        if (!utf8_to_macroman(fs->name, n->name, 31)) {
            gStats.skipped++;
            return 1;                                       /* nœud resté libre */
        }
        n->name[n->name[0] + 1] = 0;
        if (strcmp(fs->name, (const char *)n->name + 1) != 0) {
            if ((n->uname = malloc(strlen(fs->name) + 1)) == NULL)
                return 0;
            strcpy(n->uname, fs->name);
        }
        n->fileid = fs->fileid;
        node_set_id(n, id_for(fs->fileid, c->d->id, fs->name));
        n->parent = c->d->id;
    }
    n->rank = c->count++;
    n->dir = (fs->attributes & SMB2_FILE_ATTRIBUTE_DIRECTORY) != 0;
    n->size = fs->size > 0x7FFFFFFFUL ? 0x7FFFFFFFUL : (uint32_t)fs->size;
    n->mtime = fs->mtime + kMacEpoch;
    if (fs->aapl != NULL && !n->dir) {
        uint64_t rsize = le64(fs->aapl);

        /* Finder Info compressé : type, créateur, fdFlags (big-endian, tels
         * que dans AFP_AfpInfo), extended flags, date ; zéros si absent. */
        memcpy(n->finfo, fs->aapl + 8, 10);
        n->finfo[8] &= 0x70;                                /* comme fetch_meta */
        n->finfo[9] = 0;
        if (n->finfo[0] != 0)
            gStats.finder_infos++;
        n->rsize = rsize > 0x7FFFFFFFUL ? 0x7FFFFFFFUL : (uint32_t)rsize;
        n->meta = 1;                                        /* rien à demander de plus */
    }
    return 1;
}

/* FILETIME (centaines de ns depuis 1601) vers secondes depuis 1970. */
static uint32_t unix_time(uint64_t ft)
{
    uint64_t s = ft / 10000000UL;

    return s > 11644473600ULL ? (uint32_t)(s - 11644473600ULL) : 0;
}

/* Une entrée FILE_ID_BOTH_DIRECTORY_INFORMATION ([MS-FSCC] 2.4.17) avec la
 * zone de nom court AAPL : 0 si elle est mal formée. */
static int decode_both(const uint8_t *e, uint32_t room, ListEntry *out, uint32_t *next)
{
    uint32_t nlen;

    if (room < 104)
        return 0;
    nlen = le32(e + 60);
    if (nlen > room - 104 || (nlen & 1) != 0)
        return 0;
    *next = le32(e);
    out->attributes = le32(e + 56);
    out->size = le64(e + 40);
    out->mtime = unix_time(le64(e + 24));
    out->fileid = le64(e + 96);
    out->aapl = e[68] == 24 ? e + 70 : NULL;                /* nom court AAPL */
    out->name = smb2_utf16_to_utf8((const uint16_t *)(const void *)(e + 104), nlen / 2);
    return 1;
}

/* Réponse QUERY_DIRECTORY : entrées chaînées par NextEntryOffset, bornées
 * par la taille de la réponse ; FILE_ID_BOTH_DIRECTORY_INFORMATION avec
 * AAPL, sinon FILE_ID_FULL_DIRECTORY_INFORMATION décodée par libsmb2
 * ([MS-FSCC] 2.4.18). */
static void list_query_cb(struct smb2_context *smb2, int status, void *data, void *cb_data)
{
    ListCtx *c = (ListCtx *)cb_data;
    struct smb2_query_directory_reply *rep = (struct smb2_query_directory_reply *)data;
    uint32_t off = 0, next;

    c->more = 0;
    if (status == 0) {
        c->more = 1;
        while (!c->full && off < rep->output_buffer_length) {
            uint32_t room = rep->output_buffer_length - off;
            ListEntry le;

            memset(&le, 0, sizeof(le));
            if (gAapl > 0) {
                if (!decode_both(rep->output_buffer + off, room, &le, &next)) {
                    status = -EIO;
                    break;
                }
            } else {
                struct smb2_iovec v;
                struct smb2_fileidfulldirectoryinformation fs;

                v.buf = rep->output_buffer + off;
                v.len = room;
                v.free = NULL;
                memset(&fs, 0, sizeof(fs));
                if (smb2_decode_fileidfulldirectoryinformation(smb2, &fs, &v) < 0) {
                    status = -EIO;
                    break;
                }
                next = fs.next_entry_offset;
                le.name = fs.name;
                le.attributes = fs.file_attributes;
                le.size = fs.end_of_file;
                le.mtime = (uint32_t)fs.last_write_time.tv_sec;
                le.fileid = fs.file_id;
            }
            if (le.name == NULL) {                          /* bloc plein */
                c->full = 1;
                break;
            }
            if (!list_add(c, &le))
                c->full = 1;
            free((void *)le.name);
            if (next == 0)
                break;
            off += next;
        }
    } else if ((uint32_t)status == SMB2_STATUS_NO_MORE_FILES) {
        status = 0;
    }
    c->w.status = status;
    c->w.done = 1;
}

/* Envoie pdu et pompe jusqu'à son rappel ; une requête SMB. */
static int list_send(ListCtx *c, struct smb2_pdu *pdu, long ticks)
{
    if (pdu == NULL)
        return -ENOMEM;
    if (gLost) {
        smb2_free_pdu(gSmb, pdu);
        return -ENOTCONN;
    }
    memset(&c->w, 0, sizeof(c->w));
    smb2_queue_pdu(gSmb, pdu);
    gStats.requests++;
    return smb_pump(&c->w, ticks);
}

/* Remplit les enfants d'un dossier une seule fois. Les noms non
 * représentables en MacRoman sont écartés et comptés (gStats.skipped) ; si
 * la table des nœuds ou le bloc est plein, la liste partielle est retirée
 * et le dossier rend memFullErr, plutôt qu'une valence fausse. */
static int list_dir(SmbNode *d)
{
    char path[256];
    static ListCtx c;                                       /* statique : voir gLost */
    struct smb2_create_request cr;
    struct smb2_query_directory_request qr;
    struct smb2_close_request cl;
    int st, i;

    d->used = ++gClock;
    if (d->listed)
        return 0;
    path_of(d, path, sizeof(path));
    memset(&c, 0, sizeof(c));
    c.d = d;
    for (i = 0; i < kSmbMaxNodes && !c.relist; i++)
        c.relist = gNodes[i].id != 0 && gNodes[i].parent == d->id && gNodes[i].id != kSmbDesktopID;
    memset(&cr, 0, sizeof(cr));
    cr.requested_oplock_level = SMB2_OPLOCK_LEVEL_NONE;
    cr.impersonation_level = SMB2_IMPERSONATION_IMPERSONATION;
    cr.desired_access = SMB2_FILE_LIST_DIRECTORY | SMB2_FILE_READ_ATTRIBUTES;
    cr.file_attributes = SMB2_FILE_ATTRIBUTE_DIRECTORY;
    cr.share_access = SMB2_FILE_SHARE_READ | SMB2_FILE_SHARE_WRITE;
    cr.create_disposition = SMB2_FILE_OPEN;
    cr.create_options = SMB2_FILE_DIRECTORY_FILE;
    cr.name = path;
    if (gAapl == 0) {                                       /* premier CREATE */
        cr.create_context = (uint8_t *)kAaplContext;
        cr.create_context_length = sizeof(kAaplContext);
        c.aapl_asked = 1;
    }
    st = list_send(&c, smb2_cmd_create_async(gSmb, &cr, list_create_cb, &c), kRequestTicks);
    if (st != 0)
        return st;
    do {
        memset(&qr, 0, sizeof(qr));
        qr.file_information_class = gAapl > 0 ? SMB2_FILE_ID_BOTH_DIRECTORY_INFORMATION
                                              : SMB2_FILE_ID_FULL_DIRECTORY_INFORMATION;
        memcpy(qr.file_id, c.fid, SMB2_FD_SIZE);
        qr.output_buffer_length = kListChunk;
        qr.name = "*";
        st = list_send(&c, smb2_cmd_query_directory_async(gSmb, &qr, list_query_cb, &c),
                       kRequestTicks);
    } while (st == 0 && c.more && !c.full);
    memset(&cl, 0, sizeof(cl));
    memcpy(cl.file_id, c.fid, SMB2_FD_SIZE);
    list_send(&c, smb2_cmd_close_async(gSmb, &cl, smb_cb, &c.w), 10 * 60L);
    if (st != 0 || c.full) {
        /* Liste partielle retirée, plutôt qu'une valence fausse ; les
         * dossiers et fichiers ouverts restent, pour leurs IDs. */
        if (c.full)
            gStats.overflows++;
        for (i = 0; i < kSmbMaxNodes; i++) {
            SmbNode *n = &gNodes[i];

            if (n->id != 0 && n->parent == d->id && !n->dir && n->id != kSmbDesktopID &&
                open_refnum(n->id) == 0)
                node_free(n);
        }
        return c.full ? memFullErr : st;
    }
    d->listed = 1;
    return 0;
}

static int child_count(int32_t dir, int files_only)
{
    int i, n = 0;

    for (i = 0; i < kSmbMaxNodes; i++)
        if (gNodes[i].id != 0 && gNodes[i].id != kSmbRootID && gNodes[i].parent == dir &&
            !(files_only && gNodes[i].dir))
            n++;
    return n;
}

static SmbNode *child_at(int32_t dir, int index, int files_only)
{
    int i = 0, want = index;

    if (index <= 0)
        return NULL;
    if (gCursor.dir == dir && gCursor.files_only == files_only && gCursor.index < index) {
        i = gCursor.slot + 1;                               /* reprise après le dernier */
        index -= gCursor.index;
    }
    for (; i < kSmbMaxNodes; i++)
        if (gNodes[i].id != 0 && gNodes[i].id != kSmbRootID && gNodes[i].parent == dir &&
            !(files_only && gNodes[i].dir) && --index == 0) {
            gCursor.dir = dir;
            gCursor.index = want;
            gCursor.slot = i;
            gCursor.files_only = files_only;
            return &gNodes[i];
        }
    return NULL;
}

static unsigned char fold(unsigned char c) { return c >= 'a' && c <= 'z' ? c - 32 : c; }

static SmbNode *child_by_name(int32_t dir, const unsigned char *s, int len)
{
    int i, j;

    for (i = 0; i < kSmbMaxNodes; i++) {
        SmbNode *n = &gNodes[i];

        if (n->id == 0 || n->id == kSmbRootID || n->parent != dir || n->name[0] != len)
            continue;
        for (j = 0; j < len && fold(s[j]) == fold(n->name[j + 1]); j++)
            ;
        if (j == len)
            return n;
    }
    return NULL;
}

enum { kWDCBsPtr = 0x372, kWDRfnMin = -32767, kWDRfnMax = -4096 };

/* Dossier d'un WDCB de ce volume (offset dans le tableau des WDCB), ou 0. */
static int32_t wdcb_dir(int32_t off)
{
    char *base = *(char **)kWDCBsPtr;

    if (off < 2 || off >= rd16(base) || (off - 2) % 16 != 0)
        return 0;
    if (rd32(base + off) != (int32_t)&gSmbVCB)
        return 0;
    return rd32(base + off + 4);                            /* WDDirID */
}

/* Dossier de départ (IM IV-99, TFSVOL.a DtrmV1), comme sur le volume en
 * mémoire : ioDirID d'un appel HFS s'il est non nul, sinon le WDCB du WD
 * refnum ou le WDCB par défaut, sinon la racine. */
static int32_t base_dir(const char *pb, int hfs)
{
    int16_t vref = rd16(pb + 22);
    int32_t dir = hfs ? rd32(pb + 48) : 0;

    if (dir != 0)
        return dir;
    if (vref == 0)
        dir = wdcb_dir(2);
    else if (vref <= kWDRfnMax)
        dir = wdcb_dir((int32_t)vref - kWDRfnMin);
    return dir != 0 ? dir : kSmbRootID;
}

/* Résolution d'un nom : simple, relatif ou complet, comme sur le volume en
 * mémoire ; chaque dossier traversé est listé à la demande. */
static short resolve(const char *pb, int hfs, SmbNode **out)
{
    const unsigned char *name = (const unsigned char *)rd32(pb + 18);
    SmbNode *cur = node_by_id(base_dir(pb, hfs));
    int n, i = 1;

    if (cur == NULL || !cur->dir)
        return dirNFErr;
    n = name != NULL ? name[0] : 0;
    if (n > 0 && name[1] != ':') {
        int j;

        for (j = 1; j <= n && name[j] != ':'; j++)
            ;
        if (j <= n) {
            cur = node_by_id(kSmbRootID);
            i = j + 1;
        }
    } else if (n > 0) {
        i = 2;
    }
    while (i <= n) {
        int start = i, len;

        while (i <= n && name[i] != ':')
            i++;
        len = i - start;
        if (len == 0) {
            if (cur->id == kSmbRootID)
                return dirNFErr;
            cur = node_by_id(cur->parent);
        } else {
            SmbNode *c;

            if (len > 31)
                return bdNamErr;
            if (list_dir(cur) != 0)
                return ioErr;
            if ((c = child_by_name(cur->id, name + start, len)) == NULL)
                return i > n ? fnfErr : dirNFErr;
            cur = c;
        }
        if (i <= n) {
            i++;
            if (!cur->dir)
                return dirNFErr;
        }
    }
    *out = cur;
    return noErr;
}

static void put_name(char *pb, const unsigned char *pname)
{
    unsigned char *out = (unsigned char *)rd32(pb + 18);

    if (out != NULL)
        memcpy(out, pname, (size_t)pname[0] + 1);
}

/*
 * Métadonnées Macintosh d'un fichier, comme le client SMB de macOS et Samba
 * vfs_fruit : flux AFP_AfpInfo (60 octets : « AFP\0 », version $00000100,
 * puis les 32 octets de Finder Info à l'offset 16) et flux AFP_Resource (la
 * resource fork). Lues une fois, au premier besoin, par deux requêtes
 * composées : CREATE, READ, CLOSE pour AFP_AfpInfo ; CREATE, CLOSE pour
 * AFP_Resource, dont la taille vient de la réponse au CREATE. Un flux absent
 * laisse le type d'après l'extension et une resource fork vide.
 *
 * Le Finder qui ouvre un dossier demande chaque fichier : les métadonnées
 * sont donc lues par lots, pour le fichier demandé et les suivants du même
 * dossier, toutes les requêtes du lot en vol ensemble (un aller-retour au
 * lieu de kMetaBatch). Contexte statique : une réponse tardive après un
 * délai dépassé ne vise jamais une pile libérée, et aucun lot ne part tant
 * que le précédent n'est pas fini.
 */
enum { kAfpInfoSize = 60, kMetaBatch = 8 };

typedef struct MetaSlot {
    SmbNode *n;
    int afp_ok, rsrc_ok;
    uint32_t afp_len, rsize;
    unsigned char afp[kAfpInfoSize];
} MetaSlot;

static struct {
    SmbWait w;
    int pending;                       /* chaînes encore sans réponse au CLOSE */
    MetaSlot slot[kMetaBatch];
} gMeta;

static void meta_afp_create_cb(struct smb2_context *smb2, int status, void *data, void *cb_data)
{
    (void)smb2; (void)data;
    ((MetaSlot *)cb_data)->afp_ok = status == 0;
}

static void meta_afp_read_cb(struct smb2_context *smb2, int status, void *data, void *cb_data)
{
    MetaSlot *m = (MetaSlot *)cb_data;
    struct smb2_read_reply *rep = (struct smb2_read_reply *)data;

    (void)smb2;
    if (status != 0 || rep == NULL || rep->data == NULL)
        return;
    /* Dans une requête composée, libsmb2 ne lit pas forcément dans le
     * buffer fourni : rep->data désigne toujours les données. */
    m->afp_len = rep->data_length < kAfpInfoSize ? rep->data_length : kAfpInfoSize;
    memmove(m->afp, rep->data, m->afp_len);
}

static void meta_rsrc_create_cb(struct smb2_context *smb2, int status, void *data, void *cb_data)
{
    MetaSlot *m = (MetaSlot *)cb_data;

    (void)smb2;
    if (status == 0 && data != NULL) {
        uint64_t eof = ((struct smb2_create_reply *)data)->end_of_file;

        m->rsrc_ok = 1;
        m->rsize = eof > 0x7FFFFFFFUL ? 0x7FFFFFFFUL : (uint32_t)eof;
    }
}

static void meta_close_cb(struct smb2_context *smb2, int status, void *data, void *cb_data)
{
    (void)smb2; (void)status; (void)data; (void)cb_data;
    if (--gMeta.pending <= 0)
        gMeta.w.done = 1;
}

/* CREATE en lecture d'un flux nommé du fichier. */
static struct smb2_pdu *meta_create(const char *path, smb2_command_cb cb, MetaSlot *m)
{
    struct smb2_create_request cr;

    memset(&cr, 0, sizeof(cr));
    cr.requested_oplock_level = SMB2_OPLOCK_LEVEL_NONE;
    cr.impersonation_level = SMB2_IMPERSONATION_IMPERSONATION;
    cr.desired_access = SMB2_FILE_READ_DATA | SMB2_FILE_READ_ATTRIBUTES;
    cr.share_access = SMB2_FILE_SHARE_READ | SMB2_FILE_SHARE_WRITE;
    cr.create_disposition = SMB2_FILE_OPEN;
    cr.create_options = SMB2_FILE_NON_DIRECTORY_FILE;
    cr.name = path;
    return smb2_cmd_create_async(gSmb, &cr, cb, m);
}

/* Ajoute la requête suivante à la chaîne ; libère la chaîne en cas d'échec. */
static int meta_chain(struct smb2_pdu *pdu, struct smb2_pdu *next)
{
    if (next == NULL) {
        smb2_free_pdu(gSmb, pdu);
        return 0;
    }
    smb2_add_compound_pdu(gSmb, pdu, next);
    return 1;
}

static struct smb2_pdu *meta_close(void)
{
    struct smb2_close_request cl;

    memset(&cl, 0, sizeof(cl));
    memcpy(cl.file_id, compound_file_id, SMB2_FD_SIZE);
    return smb2_cmd_close_async(gSmb, &cl, meta_close_cb, NULL);
}

/* Prépare les deux chaînes d'un fichier et les met en file ; 0 en cas
 * d'échec, sans rien laisser en file. */
static int meta_queue(MetaSlot *m)
{
    char path[256 + 16];
    struct smb2_pdu *afp, *rsrc;
    struct smb2_read_request rd;
    size_t l;

    path_of(m->n, path, 256);
    l = strlen(path);
    strcpy(path + l, ":AFP_AfpInfo");
    if ((afp = meta_create(path, meta_afp_create_cb, m)) == NULL)
        return 0;
    memset(&rd, 0, sizeof(rd));
    rd.length = kAfpInfoSize;
    rd.buf = m->afp;
    memcpy(rd.file_id, compound_file_id, SMB2_FD_SIZE);
    if (!meta_chain(afp, smb2_cmd_read_async(gSmb, &rd, meta_afp_read_cb, m)) ||
        !meta_chain(afp, meta_close()))
        return 0;
    strcpy(path + l, ":AFP_Resource");
    if ((rsrc = meta_create(path, meta_rsrc_create_cb, m)) == NULL ||
        !meta_chain(rsrc, meta_close())) {
        smb2_free_pdu(gSmb, afp);
        return 0;
    }
    smb2_queue_pdu(gSmb, afp);
    smb2_queue_pdu(gSmb, rsrc);
    gMeta.pending += 2;
    gStats.requests += 2;
    return 1;
}

static int meta_wanted(const SmbNode *n, int32_t parent)
{
    return n->id != 0 && !n->meta && !n->dir && n->id != kSmbDesktopID && n->parent == parent;
}

static void fetch_meta(SmbNode *n)
{
    int i, k, count = 0, start = (int)(n - gNodes);

    if (!meta_wanted(n, n->parent) || gMeta.pending > 0 || gLost)
        return;
    memset(&gMeta, 0, sizeof(gMeta));
    /* Le fichier demandé, puis les suivants du même dossier. */
    for (k = 0; k < kSmbMaxNodes && count < kMetaBatch; k++) {
        SmbNode *c = &gNodes[(start + k) % kSmbMaxNodes];

        if (!meta_wanted(c, n->parent))
            continue;
        c->meta = 1;                                        /* une seule tentative */
        gMeta.slot[count].n = c;
        if (meta_queue(&gMeta.slot[count]))
            count++;
        else
            gMeta.slot[count].n = NULL;
    }
    if (count == 0 || (smb_pump(&gMeta.w, kRequestTicks) != 0 && !gMeta.w.done))
        return;                                             /* délai dépassé */
    for (i = 0; i < count; i++) {
        MetaSlot *m = &gMeta.slot[i];

        if (m->afp_ok && m->afp_len >= 16 + 10 && memcmp(m->afp, "AFP\0\0\0\001\0", 8) == 0) {
            memcpy(m->n->finfo, m->afp + 16, 10);
            /* fdFlags : invisible, bundle, nom verrouillé seulement. fInited
             * et fdLocation viennent d'un autre Finder : le nôtre place les
             * icônes. */
            m->n->finfo[8] &= 0x70;
            m->n->finfo[9] = 0;
            gStats.finder_infos++;
        }
        if (m->rsrc_ok)
            m->n->rsize = m->rsize;
    }
}

/* Type et créateur, comme Basilisk II sur un hôte macOS : le Finder Info du
 * serveur (AFP_AfpInfo) si type et créateur sont non nuls, sinon la table
 * d'extensions (MambaExt.c), sinon « ???? ». */
static void finder_type(SmbNode *n, char *finfo)
{
    if (n->id == kSmbDesktopID) {
        memcpy(finfo, "FNDRERIK", 8);
        return;
    }
    fetch_meta(n);
    if (memcmp(n->finfo, "\0\0\0\0", 4) != 0 && memcmp(n->finfo + 4, "\0\0\0\0", 4) != 0) {
        memcpy(finfo, n->finfo, 8);
        return;
    }
    if (!mamba_ext_type(node_uname(n), (unsigned char *)finfo))
        memcpy(finfo, "????????", 8);
}

static int16_t open_refnum(int32_t id)
{
    char *base = fcb_base();
    int16_t len = rd16(base), step = rd16((char *)kFSFCBLen), off;

    for (off = 2; off + step <= len; off += step)
        if (rd32(base + off) == id && rd32(base + off + 20) == (int32_t)&gSmbVCB)
            return off;
    return 0;
}

static int32_t rsrc_size(SmbNode *n)
{
    if (n->id == kSmbDesktopID)
        return kMambaDesktopRsrcSize;
    fetch_meta(n);
    return (int32_t)n->rsize;
}

static void fill_file(char *pb, SmbNode *n, int catalog)
{
    int16_t refnum = open_refnum(n->id);

    wr16(pb + 24, refnum);
    pb[30] = (char)(0x01 | (refnum ? 0x80 : 0));            /* verrouillé, ouvert */
    pb[31] = 0;                                             /* ioACUser : tous les droits */
    memset(pb + 32, 0, 16);
    finder_type(n, pb + 32);
    if (n->id == kSmbDesktopID) {
        wr16(pb + 40, 0x4000);                              /* invisible */
    } else {
        wr16(pb + 40, (int16_t)(n->finfo[8] << 8 | kFinderInited)); /* fdFlags */
        put_grid(pb + 42, n->rank);                         /* fdLocation */
    }
    wr32(pb + 48, n->id);
    wr16(pb + 52, 0);
    wr32(pb + 54, (int32_t)n->size);
    wr32(pb + 58, (int32_t)((n->size + 511) & ~511UL));
    wr16(pb + 62, 0);
    wr32(pb + 64, rsrc_size(n));
    wr32(pb + 68, (rsrc_size(n) + 511) & ~511L);
    wr32(pb + 72, (int32_t)n->mtime);
    wr32(pb + 76, (int32_t)n->mtime);
    if (catalog) {
        wr32(pb + 80, 0);
        memset(pb + 84, 0, 16);
        wr32(pb + 100, n->parent);
        wr32(pb + 104, 0);
    }
}

/* Valence : SMB ne la donne pas sans lister le dossier. Désigné
 * directement (index 0, ou par dirID), le dossier est listé ; rencontré
 * dans l'énumération de son parent (enumerated), un dossier jamais lu rend
 * 0, sans requête : sinon, ouvrir un dossier lirait en entier chacun de ses
 * sous-dossiers. */
static void fill_dir(char *pb, SmbNode *n, int enumerated)
{
    if (!enumerated || n->listed)
        list_dir(n);
    else
        gStats.lazy_valences++;
    pb[30] = 0x10;
    pb[31] = 0;
    /* DInfo : frRect, frFlags, frLocation, frView. */
    wr16(pb + 32, 60);
    wr16(pb + 34, 40);
    wr16(pb + 36, 300);
    wr16(pb + 38, 40 + kGridLeft + kGridCols * kGridH);
    wr16(pb + 40, kFinderInited);
    put_grid(pb + 42, n->rank);
    wr16(pb + 46, kFinderIconView);
    wr32(pb + 48, n->id);
    wr16(pb + 52, (int16_t)child_count(n->id, 0));
    memset(pb + 54, 0, 18);
    wr32(pb + 72, (int32_t)n->mtime);
    wr32(pb + 76, (int32_t)n->mtime);
    wr32(pb + 80, 0);
    memset(pb + 84, 0, 16);
    wr32(pb + 100, n->id == kSmbRootID ? 1 : n->parent);
}

static short get_cat_info(char *pb)
{
    int16_t index = rd16(pb + 28);
    SmbNode *n;
    short err;

    if (index != 0) {
        n = node_by_id(base_dir(pb, 1));
        if (n == NULL || !n->dir)
            return dirNFErr;
        if (index > 0) {
            if (list_dir(n) != 0)
                return ioErr;
            if ((n = child_at(n->id, index, 0)) == NULL)
                return fnfErr;
        }
    } else if ((err = resolve(pb, 1, &n)) != noErr) {
        return err;
    }
    if (n->dir)
        fill_dir(pb, n, index > 0);
    else
        fill_file(pb, n, 1);
    if (index != 0)
        put_name(pb, n->name);
    return noErr;
}

static short get_file_info(char *pb)
{
    int hfs = (rd16(pb + 6) & kHFSBit) != 0;
    int16_t index = rd16(pb + 28);
    SmbNode *n;
    short err;

    if (index > 0) {
        SmbNode *d = node_by_id(base_dir(pb, hfs));

        if (d == NULL || list_dir(d) != 0)
            return ioErr;
        if ((n = child_at(d->id, index, 1)) == NULL)
            return fnfErr;
    } else {
        if ((err = resolve(pb, hfs, &n)) != noErr)
            return err;
        if (n->dir)
            return fnfErr;
    }
    fill_file(pb, n, 0);
    if (index > 0)
        put_name(pb, n->name);
    return noErr;
}

static int open_slot(int16_t refnum)
{
    int i;

    for (i = 0; i < kSmbMaxOpen; i++)
        if (gOpen[i].refnum == refnum)
            return i;
    return -1;
}

/* Open, OpenRF : lecture seule. Le data fork est ouvert sur le serveur, la
 * resource fork par son flux AFP_Resource s'il n'est pas vide ; celle du
 * Desktop est en mémoire. */
static short open_file(char *pb, int rsrc, char *f)
{
    int16_t step = rd16((char *)kFSFCBLen);
    unsigned char perm = (unsigned char)pb[27];
    int hfs = (rd16(pb + 6) & kHFSBit) != 0;
    SmbNode *n;
    struct smb2fh *fh = NULL;
    int32_t size;
    short err;
    int slot = -1;

    if (f == NULL)
        return tmfoErr;
    if ((err = resolve(pb, hfs, &n)) != noErr)
        return err;
    if (n->dir)
        return fnfErr;
    if (perm != fsCurPerm && perm != fsRdPerm) {
        wr16(pb + 24, 0);
        return permErr;
    }
    size = rsrc ? rsrc_size(n) : (int32_t)n->size;
    if (n->id != kSmbDesktopID && (!rsrc || size > 0)) {
        char path[256 + 16];
        static SmbWait w;
        int st;

        if (gLost)
            return ioErr;
        if ((slot = open_slot(0)) < 0)
            return tmfoErr;
        path_of(n, path, 256);
        if (rsrc)
            strcat(path, ":AFP_Resource");
        memset(&w, 0, sizeof(w));
        st = smb2_open_async(gSmb, path, O_RDONLY, smb_cb, &w);
        if (st == 0)
            st = smb_pump(&w, kRequestTicks);
        gStats.requests++;
        if (st != 0)
            return st == -ENOENT ? fnfErr : ioErr;
        fh = (struct smb2fh *)w.data;
    }
    memset(f, 0, (size_t)step);
    wr32(f + 0, n->id);
    f[4] = (char)(rsrc ? 0x02 : 0);
    wr32(f + 8, size);
    wr32(f + 12, (size + 511) & ~511L);
    wr32(f + 20, (int32_t)&gSmbVCB);
    wr32(f + 30, 512);
    finder_type(n, f + 50);
    wr32(f + 58, n->parent);
    f[62] = (char)n->name[0];
    memcpy(f + 63, n->name + 1, n->name[0]);
    wr16(pb + 24, (int16_t)(f - fcb_base()));
    if (slot >= 0) {
        gOpen[slot].refnum = (int16_t)(f - fcb_base());
        gOpen[slot].fh = fh;
    }
    gSmbVCB.vcbAtrb |= kBusyBit;
    return noErr;
}

static int32_t position(const char *pb, const char *f)
{
    int32_t off = rd32(pb + 46);

    switch (rd16(pb + 44) & 3) {
    case fsAtMark: return rd32(f + 16);
    case fsFromStart: return off;
    case fsFromLEOF: return rd32(f + 8) + off;
    default: return rd32(f + 16) + off;
    }
}

/* Lecture anticipée : un seul tampon de kCacheSize octets, pris dans
 * le bloc de libsmb2 au premier usage, partagé par les fichiers ouverts et rattaché au
 * dernier refnum lu. Une lecture plus courte que le tampon le remplit depuis
 * sa position ; une lecture plus longue va directement dans le buffer de
 * l'appelant. Le volume est en lecture seule : le tampon n'est invalidé qu'à
 * la fermeture du fichier. */
enum { kCacheSize = 16384 };

static struct {
    int16_t refnum;
    int32_t start, len;
    unsigned char *buf;
} gCache;

static int smb_pread(int slot, unsigned char *buf, uint32_t count, int32_t pos)
{
    static SmbWait w;
    int st;

    if (gLost)
        return -ENOTCONN;
    memset(&w, 0, sizeof(w));
    st = smb2_pread_async(gSmb, gOpen[slot].fh, buf, count, (uint64_t)pos, smb_cb, &w);
    if (st == 0)
        st = smb_pump(&w, kRequestTicks);
    gStats.requests++;
    if (st > 0)
        gStats.bytes += (uint32_t)st;
    return st;
}

static short read_file(char *pb, char *f, int16_t refnum)
{
    int32_t pos = position(pb, f), eof = rd32(f + 8), req = rd32(pb + 36), n, done = 0;
    unsigned char *buf = (unsigned char *)rd32(pb + 32);
    int slot = open_slot(refnum);

    wr32(pb + 40, 0);
    if (pos < 0)
        return posErr;
    n = pos >= eof ? 0 : (req < eof - pos ? req : eof - pos);
    if (slot < 0) {                                         /* resource fork en mémoire */
        if (n > 0 && rd32(f) == kSmbDesktopID && (f[4] & 0x02))
            memcpy(buf, mamba_desktop_rsrc() + pos, (size_t)n);
        done = n;
    } else {
        if (gCache.buf == NULL)
            gCache.buf = malloc(kCacheSize);                /* NULL : sans anticipation */
        while (done < n) {
            int32_t at = pos + done, left = n - done;
            int st;

            if (gCache.refnum == refnum && at >= gCache.start && at < gCache.start + gCache.len) {
                int32_t k = gCache.start + gCache.len - at;

                if (k > left)
                    k = left;
                memcpy(buf + done, gCache.buf + (at - gCache.start), (size_t)k);
                done += k;
                gStats.cached += (uint32_t)k;
                continue;
            }
            if (gCache.buf == NULL || left >= kCacheSize) {
                st = smb_pread(slot, buf + done, left > 32768L ? 32768UL : (uint32_t)left, at);
                if (st <= 0)
                    break;
                done += st;
                continue;
            }
            gCache.refnum = 0;
            st = smb_pread(slot, gCache.buf,
                           eof - at < kCacheSize ? (uint32_t)(eof - at) : kCacheSize, at);
            if (st <= 0)
                break;
            gCache.refnum = refnum;
            gCache.start = at;
            gCache.len = st;
        }
    }
    wr32(pb + 40, done);
    wr32(f + 16, pos + done);
    wr32(pb + 46, pos + done);
    if (done < n)
        return ioErr;
    return n < req ? eofErr : noErr;
}

static short close_file(char *f, int16_t refnum)
{
    int slot = open_slot(refnum);
    char *base = fcb_base();
    int16_t len = rd16(base), step = rd16((char *)kFSFCBLen), off;

    if (slot >= 0) {
        static SmbWait w;

        memset(&w, 0, sizeof(w));
        if (!gLost && smb2_close_async(gSmb, gOpen[slot].fh, smb_cb, &w) == 0)
            smb_pump(&w, 10 * 60L);
        gOpen[slot].refnum = 0;
        gOpen[slot].fh = NULL;
    }
    if (gCache.refnum == refnum)
        gCache.refnum = 0;
    memset(f, 0, (size_t)step);
    for (off = 2; off + step <= len; off += step)
        if (rd32(base + off) != 0 && rd32(base + off + 20) == (int32_t)&gSmbVCB)
            return noErr;
    gSmbVCB.vcbAtrb &= ~kBusyBit;
    return noErr;
}

/* Déconnexion au démontage, dans le hook : fin de session si la connexion
 * vit encore (délai court), puis destruction du contexte libsmb2, qui ferme
 * la socket et rend le flux MacTCP. Le bloc, vide, et la pile privée sont
 * rendues plus tard au system heap, par mamba_smb_idle, en contexte
 * application : jamais de Memory Manager dans le hook. */
static void smb_disconnect(void)
{
    if (gSmb == NULL)
        return;
    if (!gLost) {
        static SmbWait w;
        uint32_t losses = gStats.losses;

        memset(&w, 0, sizeof(w));
        if (smb2_disconnect_share_async(gSmb, smb_cb, &w) == 0)
            smb_pump(&w, 5 * 60L);                          /* -EIO : Samba ferme d'abord */
        gStats.losses = losses;                             /* fin de session, pas une perte */
    }
    smb2_destroy_context(gSmb);
    gSmb = NULL;
    gLost = 0;
    gReleaseWanted = 1;
    mamba_driver_need_time(1);
}

int mamba_smb_idle(void)
{
    if (!gReleaseWanted || gSmb != NULL || gOnStack)
        return 0;
    if (gBlockMem != NULL && mamba_socket_forget()) {
        mamba_block_reset();
        DisposePtr((Ptr)gBlockMem);
        DisposePtr((Ptr)gStackBase);
        gBlockMem = NULL;
        gStackBase = gStackTop = NULL;
        gStats.releases++;
    }
    gReleaseWanted = 0;
    return 0;                                               /* plus besoin de temps */
}

/* Démontage : table des nœuds vidée, noms UTF-8 et tampon de lecture
 * anticipée rendus au bloc. La table elle-même est dans le BSS de l'INIT
 * et le bloc dans le system heap : rien n'est rendu au Memory Manager ici. */
static void smb_forget(void)
{
    int i;

    for (i = 0; i < kSmbMaxNodes; i++)
        node_free(&gNodes[i]);
    memset(gBucket, 0, sizeof(gBucket));
    gFreeHint = 0;
    gCursor.dir = 0;
    free(gCache.buf);
    memset(&gCache, 0, sizeof(gCache));
}

static short smb_mount(void)
{
    SmbNode *root, *desk;
    unsigned char vname[28];

    if (gSmb == NULL)
        return nsvErr;
    if (gSmbMounted)
        return noErr;
    smb_forget();
    root = node_new();
    node_set_id(root, kSmbRootID);
    root->parent = 1;
    root->dir = 1;
    if (!utf8_to_macroman(gShare, vname, 27))
        memcpy(vname, "\pSMB", 4);
    memcpy(root->name, vname, (size_t)vname[0] + 1);
    desk = node_new();
    node_set_id(desk, kSmbDesktopID);
    desk->parent = kSmbRootID;
    memcpy(desk->name, "\pDesktop", 9);                     /* avec le 0 final */
    if (list_dir(root) != 0)
        return ioErr;
    memset(&gSmbVCB, 0, sizeof(gSmbVCB));
    gSmbVCB.qType = 5;
    gSmbVCB.vcbSigWord = 0x4244;
    gSmbVCB.vcbAtrb = 0x8080;                               /* lecture seule */
    gSmbVCB.vcbNmFls = 0;
    gSmbVCB.vcbNmAlBlks = 0xFFFF;
    gSmbVCB.vcbFreeBks = 0;
    gSmbVCB.vcbAlBlkSiz = 512;
    gSmbVCB.vcbClpSiz = 512;
    gSmbVCB.vcbCrDate = gSmbVCB.vcbLsMod = *(volatile uint32_t *)0x20C;
    memcpy(gSmbVCB.vcbVN, vname, (size_t)vname[0] + 1);
    gSmbVCB.vcbDrvNum = gSmbDrive.q.dQDrive;
    gSmbVCB.vcbDRefNum = gSmbDrive.q.dQRefNum;
    gSmbVCB.vcbFSID = kMambaFSID;
    gSmbVCB.vcbVRefNum = kSmbVRefNum;
    gSmbVCB.vcbNmRtDirs = 0;
    {
        int i;

        for (i = 0; i < kSmbMaxNodes; i++)
            if (gNodes[i].id != 0 && gNodes[i].parent == kSmbRootID) {
                if (gNodes[i].dir)
                    gSmbVCB.vcbNmRtDirs++;
                else
                    gSmbVCB.vcbNmFls++;
            }
    }
    gSmbVCB.vcbFilCnt = gSmbVCB.vcbNmFls;                   /* connus : la racine seule */
    gSmbVCB.vcbDirCnt = gSmbVCB.vcbNmRtDirs;
    Enqueue((QElemPtr)&gSmbVCB, (QHdrPtr)kVCBQHdr);
    gSmbMounted = 1;
    return noErr;
}

void mamba_smb_setup(short drive, short drvr_refnum)
{
    /* Octets d'état avant l'élément (IM II-128) : disque en place, non
     * éjectable (8), comme un disque dur. À 0 (« aucun disque »), le Finder
     * n'allait pas jusqu'au démontage quand on glissait le volume à la
     * corbeille (constaté sous Snow). */
    gSmbDrive.flags[1] = 8;
    gSmbDrive.q.qType = 3;
    gSmbDrive.q.dQDrive = drive;
    gSmbDrive.q.dQRefNum = drvr_refnum;
    gSmbDrive.q.dQFSID = kMambaFSID;
    Enqueue((QElemPtr)&gSmbDrive.q, (QHdrPtr)kDrvQHdr);
}

short mamba_smb_drive(void)
{
    return gSmbDrive.q.dQDrive;
}

typedef struct ServeArgs {
    long d0;
    char *pb;
    long d1;
    char *a3;
    short mount;
    short result;
} ServeArgs;

/* OpenWD (TFSVOL.a, OpenWDTrap) : la racine rend le vRefNum du volume, un
 * autre dossier reçoit un WDCB par SetupWDCB, recyclé pour le même dossier
 * et le même ioWDProcID. */
static short open_wd(char *pb)
{
    SmbNode *n;
    short err, wd;

    if ((err = resolve(pb, 1, &n)) != noErr)
        return err;
    if (!n->dir)
        return dirNFErr;
    if (n->id == kSmbRootID) {
        wr16(pb + 22, kSmbVRefNum);
        return noErr;
    }
    err = mamba_setup_wdcb(kSmbVRefNum, rd32(pb + 28), n->id, &wd);
    if (err == noErr)
        wr16(pb + 22, wd);
    return err;
}

static long serve_body(void *arg)
{
    ServeArgs *a = (ServeArgs *)arg;
    char *pb = a->pb;
    int low = rd16(pb + 6) & 0xFF;
    int16_t refnum = rd16(pb + 24);
    char *f = NULL;

    if (a->mount)
        return smb_mount();
    switch (low) {
    case 0x01: case 0x02: case 0x11: case 0x18: case 0x44: case 0x45:
        f = fcb_base() + refnum;
        if (refnum < 2 || rd32(f + 20) != (int32_t)&gSmbVCB)
            return rfNumErr;
    }
    switch (low) {
    case 0x00: return open_file(pb, 0, (char *)a->d1);      /* Open */
    case 0x0A: return open_file(pb, 1, (char *)a->d1);      /* OpenRF */
    case 0x01: return close_file(f, refnum);                /* Close */
    case 0x02: return read_file(pb, f, refnum);             /* Read */
    case 0x11: wr32(pb + 28, rd32(f + 8)); return noErr;    /* GetEOF */
    case 0x18: wr32(pb + 46, rd32(f + 16)); return noErr;   /* GetFPos */
    case 0x44: {                                            /* SetFPos */
        int32_t pos = position(pb, f), eof = rd32(f + 8);

        if (pos < 0)
            return posErr;
        if (pos > eof)
            pos = eof;
        wr32(f + 16, pos);
        wr32(pb + 46, pos);
        return pos == position(pb, f) ? noErr : eofErr;
    }
    case 0x0C: return get_file_info(pb);                    /* GetFileInfo */
    case 0x07:                                              /* GetVolInfo, A3 = WDCB */
        if (a->a3 != NULL && rd32(a->a3) == (int32_t)&gSmbVCB && rd32(a->a3 + 4) != kSmbRootID) {
            SmbNode *d = node_by_id(rd32(a->a3 + 4));

            if (d == NULL)
                return nsvErr;
            if (list_dir(d) != 0)
                return ioErr;
            wr16(pb + 40, (int16_t)child_count(d->id, 1));  /* ioVNmFls */
        }
        return noErr;
    case 0x13: case 0x45: return noErr;                     /* FlushVol, FlushFile */
    case 0x17: case 0x35:                                   /* Eject, Offline */
        /* Glisser le volume à la corbeille : le Finder ferme le Desktop,
         * appelle Eject, puis démonte (constaté sous Snow). Rien à éjecter
         * ni à mettre hors ligne pour un volume réseau ; paramErr
         * arrêtait le Finder avant UnmountVol. */
        return noErr;
    case 0x0E:                                              /* UnmountVol */
        if (open_refnum(0) != 0 || (gSmbVCB.vcbAtrb & kBusyBit))
            return fBsyErr;
        Dequeue((QElemPtr)&gSmbVCB, (QHdrPtr)kVCBQHdr);
        gSmbMounted = 0;
        smb_forget();
        smb_disconnect();
        return noErr;
    case 0x03: case 0x08: case 0x09: case 0x0B: case 0x0D:
    case 0x10: case 0x12: case 0x41: case 0x42: case 0x43:
        return wPrErr;                                      /* lecture seule */
    case 0x60:
        switch (a->d0) {
        case 9: return get_cat_info(pb);                    /* GetCatInfo */
        case 1: return open_wd(pb);                         /* OpenWD */
        case 2:                                             /* CloseWD, D1 = WDCB */
            if (a->d1 != 0 && rd32((char *)a->d1) == (int32_t)&gSmbVCB)
                wr32((char *)a->d1, 0);                     /* WDVCBPtr */
            return noErr;
        case 7:                                             /* GetWDInfo */
            if (a->d1 != 0)
                return noErr;                               /* WD refnum : déjà copié */
            wr16(pb + 32, kSmbVRefNum);
            wr32(pb + 48, kSmbRootID);
            wr32(pb + 28, 0);
            put_name(pb, gSmbVCB.vcbVN);
            return noErr;
        case 5: case 6: case 10: case 11:
            return wPrErr;
        }
        return paramErr;
    }
    return paramErr;
}

int mamba_smb_handles(long d0, char *pb, long d1, char *a3, short *result)
{
    ServeArgs a;
    int low = rd16(pb + 6) & 0xFF;
    uint32_t t0;

    memset(&a, 0, sizeof(a));
    a.d0 = d0;
    a.pb = pb;
    a.d1 = d1;
    a.a3 = a3;
    if (d0 == -58 && low == 0x0F && rd16(pb + 22) == gSmbDrive.q.dQDrive && gSmbDrive.q.dQDrive)
        a.mount = 1;                                        /* MountVol sur notre drive */
    else if (!gSmbMounted || *(volatile long *)kReqstVol != (long)&gSmbVCB)
        return 0;
    if (gSmb == NULL) {
        *result = nsvErr;
        return 1;
    }
    t0 = *(volatile uint32_t *)kTicks;
    *result = (short)on_private_stack(serve_body, &a);
    t0 = *(volatile uint32_t *)kTicks - t0;
    if (t0 > gStats.max_ticks)
        gStats.max_ticks = t0;
    gStats.calls++;
    return 1;
}

void mamba_smb_set_share(const char *share)
{
    size_t n = strlen(share);

    if (n >= sizeof(gShare))
        n = sizeof(gShare) - 1;
    memcpy(gShare, share, n);
    gShare[n] = 0;
}

int mamba_smb_mounted(void)
{
    return gSmbMounted;
}

void mamba_smb_uninstall(void)
{
    if (gSmbDrive.q.dQDrive != 0)
        Dequeue((QElemPtr)&gSmbDrive.q, (QHdrPtr)kDrvQHdr);
    gSmbDrive.q.dQDrive = 0;
}
