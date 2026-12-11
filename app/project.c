/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 Charles Vestal
 * Modificado para ESTELA (c) 2026 Carlos Lopez-Paez */
/* AMB-1 project: one flash object (OBJ_PROJ). A project of another format, or none, gives the
 * defaults. Part of the unity build, after app.h.
 *
 * The pieces (their recipes are the engine's, en_piece): each keeps its own settings as you leave it;
 * Tune and MIDI out are global. */
project_t proj;

const char *piece_name(int i) { return en_piece_name(i); }

static int global_par(int p) { return p == P_TUNE || p == P_MIDI; }

static void recipe(int i, slot_t *s) { en_piece(i, s->par, &s->pool); }

static void take(const slot_t *s)                /* a piece's settings into play, the globals kept */
{
    int p;
    for (p = 0; p < P_NPARAMS; p++)
        if (!global_par(p))
            proj.par[p] = s->par[p];
    proj.pool = s->pool;
    if (proj.PROJ_TU)                            /* ESTELA 0.4.9: "Tu" se queda (al apagar, al cambiar de pieza) */
        proj.par[P_MELSON] = 12;
}

static void keep(void)                           /* the piece playing, into its slot */
{
    int p;
    for (p = 0; p < P_NPARAMS; p++)
        proj.slot[proj.piece].par[p] = proj.par[p];
    proj.slot[proj.piece].pool = proj.pool;
}

void project_defaults(void)
{
    int i;
    memset(&proj, 0, sizeof proj);
    proj.magic = PROJ_MAGIC;
    proj.format = PROJ_FORMAT;
    for (i = 0; i < NPIECES; i++)
        recipe(i, &proj.slot[i]);
    for (i = 0; i < P_NPARAMS; i++)
        proj.par[i] = en_param_info(i)->def;
    take(&proj.slot[0]);
    proj.leds = 1;
#if defined(PLAT_HOST) && !defined(PLAT_WEB)   /* (1.1.1: el emulador del navegador, como el aparato: MEDIO) */
    proj.variedad = 2;                           /* ESTELA 0.3.0: el simulador empieza en CLASICO (los guiones de siempre
                                                  * dan las mismas canciones); el aparato, en MEDIO */
#endif
}

static int pool_ok(uint32_t p)                   /* the root and at least two more notes */
{
    int n = 0, i;
    for (i = 0; i < 12; i++)
        n += (int)(p >> i & 1u);
    return (p & 1u) && !(p >> 12) && n >= 3;
}

static int pars_ok(const int16_t *par)
{
    int i;
    for (i = 0; i < P_NPARAMS; i++) {
        const en_param_t *p = en_param_info(i);
        if (par[i] < p->lo || par[i] > p->hi)
            return 0;
    }
    return 1;
}

static int project_valid(void)                  /* an older format: the recipes again */
{
    int i;
    if (proj.magic != PROJ_MAGIC || !pool_ok(proj.pool) || !pars_ok(proj.par))
        return 0;
    if (proj.format != PROJ_FORMAT || proj.piece >= NPIECES)
        return 0;
    if (proj.nfav > NFAV)                       /* ESTELA 0.2.8 */
        proj.nfav = 0;
    for (i = 0; i < NPIECES; i++)
        if (!pool_ok(proj.slot[i].pool) || !pars_ok(proj.slot[i].par))
            return 0;
    return 1;
}

/* format 3 (0.9 before the layer pages): 23 settings a piece. Carried over: each piece's own, the
 * new ones from its recipe */
#define V3_NPARAMS (P_PADTONE + 1)
typedef struct {
    int16_t par[V3_NPARAMS];
    uint16_t pool;
} slot_v3_t;
typedef struct {
    uint32_t magic, format;
    int16_t par[V3_NPARAMS];
    uint16_t pool;
    uint8_t leds, piece, rsv0[2];
    slot_v3_t slot[NPIECES];
    uint8_t rsv[16];
} project_v3_t;

static void from_v3(const project_v3_t *o)
{
    slot_t r;
    int i, p;
    proj.magic = PROJ_MAGIC;
    proj.format = PROJ_FORMAT;
    proj.pool = o->pool;
    proj.leds = o->leds;
    proj.piece = o->piece < NPIECES ? o->piece : 0;
    for (i = 0; i < NPIECES; i++) {
        recipe(i, &r);
        for (p = 0; p < P_NPARAMS; p++)
            proj.slot[i].par[p] = p < V3_NPARAMS ? o->slot[i].par[p] : r.par[p];
        proj.slot[i].pool = o->slot[i].pool;
    }
    recipe(proj.piece, &r);
    for (p = 0; p < P_NPARAMS; p++)
        proj.par[p] = p < V3_NPARAMS ? o->par[p] : r.par[p];
}

/* ESTELA 0.2.14: formato 4 (hasta la 0.2.13.3): 28 mandos por pieza. 0.2.15: formato 5 (0.2.14 y 0.2.14.1): 32.
 * 0.2.16: formato 6 (0.2.15 y 0.2.15.1): 38, y los favoritos aún sin mandos ni nombre.
 * Se conserva todo (también el Registro); los mandos nuevos, de la receta de cada pieza */
#define VIEJO(N, NP)                                                                                                   \
    typedef struct {                                                                                                   \
        int16_t par[NP];                                                                                               \
        uint16_t pool;                                                                                                 \
    } slot_v##N##_t;                                                                                                   \
    typedef struct {                                                                                                   \
        uint32_t magic, format;                                                                                        \
        int16_t par[NP];                                                                                               \
        uint16_t pool;                                                                                                 \
        uint8_t leds, piece, rsv0[2];                                                                                  \
        slot_v##N##_t slot[NPIECES];                                                                                   \
        uint8_t rsv[16];                                                                                               \
        uint8_t nfav, rsv1[3];                                                                                         \
        fav_v1_t fav[NFAV];                                                                                            \
    } project_v##N##_t;                                                                                                \
    static void from_v##N(const project_v##N##_t *o)                                                                   \
    {                                                                                                                  \
        slot_t r;                                                                                                      \
        int i, p;                                                                                                      \
        memset(&proj, 0, sizeof proj);                                                                                 \
        proj.magic = PROJ_MAGIC;                                                                                       \
        proj.format = PROJ_FORMAT;                                                                                     \
        proj.pool = o->pool;                                                                                           \
        proj.leds = o->leds;                                                                                           \
        proj.piece = o->piece < NPIECES ? o->piece : 0;                                                                \
        for (i = 0; i < NPIECES; i++) {                                                                                \
            recipe(i, &r);                                                                                             \
            for (p = 0; p < P_NPARAMS; p++)                                                                            \
                proj.slot[i].par[p] = p < (NP) ? o->slot[i].par[p] : r.par[p];                                         \
            proj.slot[i].pool = o->slot[i].pool;                                                                       \
        }                                                                                                              \
        recipe(proj.piece, &r);                                                                                        \
        for (p = 0; p < P_NPARAMS; p++)                                                                                \
            proj.par[p] = p < (NP) ? o->par[p] : r.par[p];                                                             \
        proj.nfav = o->nfav <= NFAV ? o->nfav : 0;                                                                     \
        for (i = 0; i < NFAV; i++) {                   /* 0.2.16: sin mandos ni nombre */                              \
            proj.fav[i].semilla = o->fav[i].semilla;                                                                   \
            proj.fav[i].dur_s = o->fav[i].dur_s;                                                                       \
            proj.fav[i].estilo = o->fav[i].estilo;                                                                     \
            proj.fav[i].tonica_pc = o->fav[i].tonica_pc;                                                               \
            proj.fav[i].modo = o->fav[i].modo;                                                                         \
        }                                                                                                              \
    }
#define V4_NPARAMS (P_HATS + 1)
#define V5_NPARAMS (P_ARPA + 1)
#define V6_NPARAMS (P_SEQECO + 1)
VIEJO(4, V4_NPARAMS)
VIEJO(5, V5_NPARAMS)
VIEJO(6, V6_NPARAMS)

/* ESTELA 0.2.27: formato 7 (0.2.16 a 0.2.26): 38 mandos; 0.2.30: formato 8 (0.2.27 a 0.2.29): 39. Los favoritos ya
 * son los de ahora. Todo se conserva; los mandos nuevos, de la receta */
#define NUEVO(N, NP)                                                                                                   \
    typedef struct {                                                                                                   \
        int16_t par[NP];                                                                                               \
        uint16_t pool;                                                                                                 \
    } slot_v##N##_t;                                                                                                   \
    typedef struct {                                                                                                   \
        uint32_t magic, format;                                                                                        \
        int16_t par[NP];                                                                                               \
        uint16_t pool;                                                                                                 \
        uint8_t leds, piece, rsv0[2];                                                                                  \
        slot_v##N##_t slot[NPIECES];                                                                                   \
        uint8_t rsv[16];                                                                                               \
        uint8_t nfav, rsv1[3];                                                                                         \
        fav_v48_t fav[NFAV];                           /* (formatos 7 a 10) */                                         \
    } project_v##N##_t;                                                                                                \
    static void from_v##N(const project_v##N##_t *o)                                                                   \
    {                                                                                                                  \
        slot_t r;                                                                                                      \
        int i, p;                                                                                                      \
        memset(&proj, 0, sizeof proj);                                                                                 \
        proj.magic = PROJ_MAGIC;                                                                                       \
        proj.format = PROJ_FORMAT;                                                                                     \
        proj.pool = o->pool;                                                                                           \
        proj.leds = o->leds;                                                                                           \
        proj.variedad = o->rsv0[0];                    /* 0.3.0: la Variedad (antes, 0) */                             \
        proj.piece = o->piece < NPIECES ? o->piece : 0;                                                                \
        for (i = 0; i < NPIECES; i++) {                                                                                \
            recipe(i, &r);                                                                                             \
            for (p = 0; p < P_NPARAMS; p++)                                                                            \
                proj.slot[i].par[p] = p < (NP) ? o->slot[i].par[p] : r.par[p];                                         \
            proj.slot[i].pool = o->slot[i].pool;                                                                       \
        }                                                                                                              \
        recipe(proj.piece, &r);                                                                                        \
        for (p = 0; p < P_NPARAMS; p++)                                                                                \
            proj.par[p] = p < (NP) ? o->par[p] : r.par[p];                                                             \
        proj.nfav = o->nfav <= NFAV ? o->nfav : 0;                                                                     \
        for (i = 0; i < NFAV; i++) {                                                                                   \
            proj.fav[i].semilla = o->fav[i].semilla;                                                                   \
            proj.fav[i].dur_s = o->fav[i].dur_s;                                                                       \
            proj.fav[i].estilo = o->fav[i].estilo;                                                                     \
            proj.fav[i].tonica_pc = o->fav[i].tonica_pc;                                                               \
            proj.fav[i].modo = o->fav[i].modo;                                                                         \
            proj.fav[i].mandos = o->fav[i].mandos;                                                                     \
            memcpy(proj.fav[i].nombre, o->fav[i].nombre, sizeof o->fav[i].nombre);                                     \
            for (p = 0; p < 48 && p < (NP); p++)                                                                       \
                proj.fav[i].par[p] = o->fav[i].par[p];                                                                 \
            if (proj.fav[i].mandos)             /* lo que no guardó, de la receta */                                   \
                for (p = (NP); p < FAV_NPAR && p < P_NPARAMS; p++)                                                     \
                    proj.fav[i].par[p] = (int8_t)r.par[p];                                                             \
        }                                                                                                              \
    }
#define V7_NPARAMS (P_SEQECO + 1)
#define V8_NPARAMS (P_MELSON + 1)
#define V9_NPARAMS (P_SEQTB + 1)
#define V10_NPARAMS (P_COS + 1)
NUEVO(7, V7_NPARAMS)
NUEVO(8, V8_NPARAMS)
NUEVO(9, V9_NPARAMS)
NUEVO(10, V10_NPARAMS)

/* ESTELA 0.4.8: formato 11 (0.3.2 a 0.4.7.2): 53 mandos, los favoritos ya de 56. Todo se conserva; la octava del
 * teclado, de la receta */
#define V11_NPARAMS (P_COSALT + 1)
typedef struct {
    int16_t par[V11_NPARAMS];
    uint16_t pool;
} slot_v11_t;
typedef struct {
    uint32_t magic, format;
    int16_t par[V11_NPARAMS];
    uint16_t pool;
    uint8_t leds, piece, variedad, rsv0;
    slot_v11_t slot[NPIECES];
    uint8_t rsv[16];
    uint8_t nfav, rsv1[3];
    fav_t fav[NFAV];
} project_v11_t;
static void from_v11(const project_v11_t *o)
{
    slot_t r;
    int i, p;
    memset(&proj, 0, sizeof proj);
    proj.magic = PROJ_MAGIC;
    proj.format = PROJ_FORMAT;
    proj.pool = o->pool;
    proj.leds = o->leds;
    proj.variedad = o->variedad;
    proj.rsv0 = o->rsv0;
    proj.piece = o->piece < NPIECES ? o->piece : 0;
    for (i = 0; i < NPIECES; i++) {
        recipe(i, &r);
        for (p = 0; p < P_NPARAMS; p++)
            proj.slot[i].par[p] = p < V11_NPARAMS ? o->slot[i].par[p] : r.par[p];
        proj.slot[i].pool = o->slot[i].pool;
    }
    recipe(proj.piece, &r);
    for (p = 0; p < P_NPARAMS; p++)
        proj.par[p] = p < V11_NPARAMS ? o->par[p] : r.par[p];
    memcpy(proj.rsv, o->rsv, sizeof proj.rsv);
    proj.nfav = o->nfav <= NFAV ? o->nfav : 0;
    memcpy(proj.fav, o->fav, sizeof proj.fav);  /* (sus 56 mandos: la octava, en 0, como sonaba) */
}

int project_load(void)
{
    static union {
        project_t now;
        project_v3_t v3;
        project_v4_t v4;
        project_v5_t v5;
        project_v6_t v6;
        project_v7_t v7;
        project_v8_t v8;
        project_v9_t v9;
        project_v10_t v10;
        project_v11_t v11;
    } buf;
    int n;
    memset(&buf, 0, sizeof buf);
    n = plat_store_load(OBJ_PROJ, &buf, sizeof buf);
    if (n >= 8 && buf.now.magic == PROJ_MAGIC && buf.now.format == 3u)
        from_v3(&buf.v3);
    else if (n >= 8 && buf.now.magic == PROJ_MAGIC && buf.now.format == 4u)
        from_v4(&buf.v4);                       /* ESTELA 0.2.14 */
    else if (n >= 8 && buf.now.magic == PROJ_MAGIC && buf.now.format == 5u)
        from_v5(&buf.v5);                       /* ESTELA 0.2.15 */
    else if (n >= 8 && buf.now.magic == PROJ_MAGIC && buf.now.format == 6u)
        from_v6(&buf.v6);                       /* ESTELA 0.2.16 */
    else if (n >= 8 && buf.now.magic == PROJ_MAGIC && buf.now.format == 7u)
        from_v7(&buf.v7);                       /* ESTELA 0.2.27 */
    else if (n >= 8 && buf.now.magic == PROJ_MAGIC && buf.now.format == 8u)
        from_v8(&buf.v8);                       /* ESTELA 0.2.30 */
    else if (n >= 8 && buf.now.magic == PROJ_MAGIC && buf.now.format == 9u)
        from_v9(&buf.v9);                       /* ESTELA 0.3.1 */
    else if (n >= 8 && buf.now.magic == PROJ_MAGIC && buf.now.format == 10u)
        from_v10(&buf.v10);                     /* ESTELA 0.3.2 */
    else if (n >= 8 && buf.now.magic == PROJ_MAGIC && buf.now.format == 11u)
        from_v11(&buf.v11);                     /* ESTELA 0.4.8 */
    else
        proj = buf.now;
    if (n >= 8 && project_valid())
        return 0;
    project_defaults();
    return -1;
}

/* ESTELA 0.3.3 (Carlos): lo que se toca en una sesión (volúmenes, octavas, filtros...) no se queda al apagar: al
 * encender, todos los mandos vuelven a la receta. Se conservan Afinar y MIDI (globales), las Luces y el
 * Registro (los favoritos, con sus mandos: al viajar a uno, vuelven los suyos). 0.3.10.3: la Variedad vuelve a MEDIO. */
void project_fresh(void)                         /* (0.4.9: y "Tu", en take) */
{
    int i;
    for (i = 0; i < NPIECES; i++)
        recipe(i, &proj.slot[i]);
    take(&proj.slot[proj.piece]);
#if !defined(PLAT_HOST) || defined(PLAT_WEB)
    proj.variedad = 0;                           /* ESTELA 0.3.10.3 (Carlos): al encender, siempre MEDIO (el simulador
                                                  * sigue en CLASICO: los guiones de siempre) */
#endif
}

int project_save(void)
{
    keep();
    return plat_store_save(OBJ_PROJ, &proj, sizeof proj);
}

void project_piece(int i)
{
    keep();
    proj.piece = (uint8_t)((i % NPIECES + NPIECES) % NPIECES);
    take(&proj.slot[proj.piece]);
}

void project_piece_reset(void)
{
    slot_t s;
    recipe(proj.piece, &s);
    take(&s);
}

void project_apply(void)
{
    int i;
    for (i = 0; i < P_NPARAMS; i++)
        en_set(i, proj.par[i]);
    en_pool(proj.pool);
}

/* ESTELA 0.2.16: el proyecto (con 16 favoritos con mandos y nombre) cabe en un objeto de guardado */
typedef char proj_cabe[sizeof(project_t) <= PLAT_STORE_MAX ? 1 : -1];
