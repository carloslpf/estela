/* SPDX-License-Identifier: MPL-2.0
 * Copyright (c) 2026 los autores de ESTELA
 *
 * ESTELA: canciones. Sigue DISENO.md v4: §6.4-6.5 (armonía), §7.13-7.14 (melodías), §8.4 (forma).
 * Sin stdio, sin malloc, sin libm, sin double.
 */
#include "estela_cancion.h"
#ifdef ESC_DEPURAR
#include <stdio.h>
#endif

/* ============================================================ utilidades === */
static int absi(int x) { return x < 0 ? -x : x; }
static int signo(int x) { return (x > 0) - (x < 0); }
static float absf(float x) { return x < 0.0f ? -x : x; }
static int mod7(int g) { return ((g % 7) + 7) % 7; }
static int mod12(int s) { return ((s % 12) + 12) % 12; }

static float exp2_aprox(float x)
{
    int i;
    float f, p;
    union { float f; uint32_t u; } v;
    if (x < -30.0f)
        return 0.0f;
    if (x > 30.0f)
        x = 30.0f;
    i = (int)x;
    if ((float)i > x)
        i--;
    f = x - (float)i;
    p = 1.0f + f * (0.6931472f + f * (0.2402265f + f * (0.0555041f + f * 0.0096181f)));
    v.u = (uint32_t)(i + 127) << 23;
    return p * v.f;
}
static float exp_aprox(float x) { return exp2_aprox(x * 1.4426950f); }

/* ============================================================ vocabulario === */
/* §6.4. El índice es el id del acorde. */
enum {
    A_i, A_iv, A_v, A_bII, A_bIII, A_bVI, A_bVII, A_IV, A_V, A_II,          /* tonalidad menor */
    A_I, A_ii, A_iii, A_vi, A_IVM, A_VM, A_bVIIM, A_vM, A_bVIM, A_IIM,     /* tonalidad mayor */
    A_N
};
const esc_tipo_acorde ESC_VOCAB[A_N] = {
    {"i", 0, 0, 0, FUN_CASA},
    {"iv", 5, 3, 0, FUN_SOMBRA},
    {"v", 7, 4, 0, FUN_SOMBRA},
    {"bII", 1, 1, 1, FUN_SOMBRA},
    {"bIII", 3, 2, 1, FUN_LUZ},
    {"bVI", 8, 5, 1, FUN_LUZ},
    {"bVII", 10, 6, 1, FUN_LUZ | FUN_EMPUJE},
    {"IV", 5, 3, 1, FUN_LUZ},
    {"V", 7, 4, 1, FUN_EMPUJE},
    {"II", 2, 1, 1, FUN_SORPRESA},
    {"I", 0, 0, 1, FUN_CASA},
    {"ii", 2, 1, 0, FUN_SOMBRA},
    {"iii", 4, 2, 0, FUN_SOMBRA},
    {"vi", 9, 5, 0, FUN_SOMBRA},
    {"IV", 5, 3, 1, FUN_LUZ},
    {"V", 7, 4, 1, FUN_EMPUJE},
    {"bVII", 10, 6, 1, FUN_LUZ | FUN_EMPUJE},
    {"v", 7, 4, 0, FUN_SOMBRA},
    {"bVI", 8, 5, 1, FUN_SORPRESA},
    {"II", 2, 1, 1, FUN_SORPRESA},
};
/* pesos por modo: columnas eólico, dórico, frigio, jónico, mixolidio (0 = no se usa en ese modo) */
static const float PESO_VOCAB[A_N][5] = {
    {1, 1, 1, 0, 0},         /* i */
    {1, 0.6f, 1, 0, 0},      /* iv (en dórico, prestado) */
    {1, 1, 0, 0, 0},         /* v (en frigio sería disminuido) */
    {0, 0, 1.5f, 0, 0},      /* bII, solo frigio */
    {1, 1, 1, 0, 0},         /* bIII */
    {1.2f, 0.5f, 1, 0, 0},   /* bVI */
    {1.2f, 1, 0.8f, 0, 0},   /* bVII */
    {0.4f, 1.5f, 0, 0, 0},   /* IV mayor (dórico; en eólico, mezcla) */
    {0.4f, 0.4f, 0.2f, 0, 0},/* V mayor, ocasional */
    {0.5f, 0.5f, 0, 0, 0},   /* II mayor: sorpresa */
    {0, 0, 0, 1, 1},         /* I */
    {0, 0, 0, 1, 0.6f},      /* ii */
    {0, 0, 0, 0.4f, 0.3f},   /* iii */
    {0, 0, 0, 1, 0.8f},      /* vi */
    {0, 0, 0, 1.2f, 1.2f},   /* IV */
    {0, 0, 0, 1, 0.4f},      /* V */
    {0, 0, 0, 0.4f, 1.5f},   /* bVII */
    {0, 0, 0, 0, 1},         /* v, mixolidio */
    {0, 0, 0, 0.5f, 0.5f},   /* bVI: sorpresa en mayor */
    {0, 0, 0, 0.5f, 0.3f},   /* II mayor: sorpresa en mayor */
};

static int col_modo(int modo)
{
    switch (modo) {
    case EST_EOLICO: return 0;
    case EST_DORICO: return 1;
    case EST_FRIGIO: return 2;
    case EST_JONICO: return 3;
    default: return 4;
    }
}
static int modo_menor(int modo) { return modo == EST_EOLICO || modo == EST_DORICO || modo == EST_FRIGIO; }

static const uint8_t MODOS[EST_NMODOS][7] = {
    {0, 2, 4, 5, 7, 9, 11}, {0, 2, 3, 5, 7, 9, 10}, {0, 1, 3, 5, 7, 8, 10},
    {0, 2, 4, 6, 7, 9, 11}, {0, 2, 4, 5, 7, 9, 10}, {0, 2, 3, 5, 7, 8, 10},
};

const char *const ESC_NOMBRE_SECCION[SEC_N] = {"Inicio", "Estrofa", "Estribillo", "Puente", "Final"};
const char *const ESC_NOMBRE_MARCA[MAR_N] = {
    "secuencia", "gancho de nota repetida", "impulso de escala", "imitacion", "imitacion cortada", "contramelodia",
    "bajo de lamento", "cambio de zona", "V7", "retardo", "pedal de dominante"};

#define NFORMAS 5                              /* las del v1 (las que sortea) */
static const uint8_t FORMAS[ESC_NFORMAS][9] = {   /* terminadas en 255 */
    {SEC_INICIO, SEC_ESTROFA, SEC_ESTRIBILLO, SEC_PUENTE, SEC_ESTRIBILLO, SEC_ESTRIBILLO, SEC_FINAL, 255},
    {SEC_INICIO, SEC_ESTROFA, SEC_ESTRIBILLO, SEC_ESTROFA, SEC_ESTRIBILLO, SEC_PUENTE, SEC_ESTRIBILLO, SEC_FINAL, 255},
    {SEC_INICIO, SEC_ESTROFA, SEC_ESTROFA, SEC_ESTRIBILLO, SEC_PUENTE, SEC_ESTRIBILLO, SEC_ESTRIBILLO, SEC_FINAL, 255},
    {SEC_INICIO, SEC_ESTROFA, SEC_ESTRIBILLO, SEC_ESTROFA, SEC_ESTRIBILLO, SEC_ESTRIBILLO, SEC_FINAL, 255},
    {SEC_INICIO, SEC_ESTROFA, SEC_PUENTE, SEC_ESTRIBILLO, SEC_ESTROFA, SEC_FINAL, 255},
    /* 0.3.0 (v2): el arco, que vuelve sobre sus pasos; y la que crece (una capa más en cada sección) */
    {SEC_INICIO, SEC_ESTROFA, SEC_ESTRIBILLO, SEC_PUENTE, SEC_ESTRIBILLO, SEC_ESTROFA, SEC_FINAL, 255},
    {SEC_INICIO, SEC_ESTROFA, SEC_ESTROFA, SEC_ESTRIBILLO, SEC_ESTRIBILLO, SEC_ESTRIBILLO, SEC_FINAL, 255},
};
static const float PESO_FORMA[NFORMAS] = {0.30f, 0.25f, 0.15f, 0.15f, 0.15f};
const char *const ESC_NOMBRE_FORMA[ESC_NFORMAS] = {
    "Inicio-A-B-C-B-B-Final", "Inicio-A-B-A-B-C-B-Final", "Inicio-A-A-B-C-B-B-Final",
    "Inicio-A-B-A-B-B-Final", "Inicio-A-C-B-A-Final", "Inicio-A-B-C-B-A-Final (arco)",
    "Inicio-A-A-B-B-B-Final (crece)"};
const char *const ESC_NOMBRE_ESTX[ESTX_N] = {"ETEREO", "PULSO", "HIPNOTICO", "DERIVA", "CANTICO"};

static int tiene(int id, int f) { return (ESC_VOCAB[id].funcion & f) != 0; }
static int primera_estrofa_de(const esc_cancion *c)   /* 0.3.0: la sección de la primera estrofa */
{
    int s;
    for (s = 0; s < c->nsec; s++) if (c->sec[s].tipo == SEC_ESTROFA) return s;
    return -1;
}

/* ===================================================== tonos y escalas === */
int esc_tonos(esc_acorde a, uint8_t pcs[4])
{
    const esc_tipo_acorde *t = &ESC_VOCAB[a.id];
    int n = 3, r = t->raiz + a.trans;
    pcs[0] = (uint8_t)mod12(r);
    pcs[1] = (uint8_t)mod12(r + (t->mayor ? 4 : 3));
    pcs[2] = (uint8_t)mod12(r + 7);
    if (a.color == COL_SUS2) pcs[1] = (uint8_t)mod12(r + 2);
    if (a.color == COL_SUS4) pcs[1] = (uint8_t)mod12(r + 5);
    if (a.color == COL_ADD9) pcs[n++] = (uint8_t)mod12(r + 2);
    if (a.color == COL_SEPT) pcs[n++] = (uint8_t)mod12(r + 10);
    return n;
}

void esc_escala_local(const esc_cancion *c, esc_acorde a, uint8_t e[7])
{
    const esc_tipo_acorde *t = &ESC_VOCAB[a.id];
    int i, L = t->letra, f[7];
    (void)c;
    for (i = 0; i < 7; i++)
        f[i] = MODOS[a.modo][i];
    /* las notas del acorde ocupan su letra (raíz, 3ª, 5ª): así un acorde prestado altera la nota que le toca */
    f[L] = mod12(t->raiz);
    f[(L + 4) % 7] = mod12(t->raiz + 7);
    if (a.color == COL_SUS2)
        f[(L + 1) % 7] = mod12(t->raiz + 2);
    else if (a.color == COL_SUS4)
        f[(L + 3) % 7] = mod12(t->raiz + 5);
    else
        f[(L + 2) % 7] = mod12(t->raiz + (t->mayor ? 4 : 3));
    if (a.color == COL_SEPT)
        f[(L + 6) % 7] = mod12(t->raiz + 10);
    for (i = 0; i < 7; i++)
        e[i] = (uint8_t)(f[i] + a.trans);       /* la zona: todo sube igual, sin dar la vuelta a la octava */
}

static int semi_de(const uint8_t e[7], int g)
{
    int d = mod7(g);
    int oct = (g - d) / 7;
    return 12 * oct + e[d];
}

/* 1 si el grado g (con la escala local de a) es nota del acorde */
static int es_tono(const esc_cancion *c, esc_acorde a, int g)
{
    uint8_t e[7], pcs[4];
    int n = esc_tonos(a, pcs), i, s;
    esc_escala_local(c, a, e);
    s = mod12(semi_de(e, g));
    for (i = 0; i < n; i++)
        if (pcs[i] == s)
            return 1;
    return 0;
}

static int pc_en_acorde(esc_acorde a, int semi)
{
    uint8_t pcs[4];
    int n = esc_tonos(a, pcs), i;
    for (i = 0; i < n; i++) if (pcs[i] == mod12(semi)) return 1;
    return 0;
}

/* nota de color admitida como nota larga (§7.13.2): 9ª o 4ª del acorde, nunca un semitono por encima de un tono */
static int es_color(const esc_cancion *c, esc_acorde a, int g)
{
    uint8_t e[7], pcs[4];
    int n = esc_tonos(a, pcs), i, s, r = ESC_VOCAB[a.id].raiz + a.trans;
    esc_escala_local(c, a, e);
    s = mod12(semi_de(e, g));
    if (s != mod12(r + 2) && s != mod12(r + 5))
        return 0;
    for (i = 0; i < n; i++)
        if (mod12(s - pcs[i]) == 1)
            return 0;
    return !es_tono(c, a, g);
}

/* la sensible sobre el V7 (§6.5.6): la 3ª del V */
static int es_sensible_v7(esc_acorde a, int semi)
{
    return a.color == COL_SEPT && mod12(semi) == mod12(ESC_VOCAB[a.id].raiz + a.trans + 4);
}

static int mismo_acorde(esc_acorde x, esc_acorde y) { return x.id == y.id && x.color == y.color && x.trans == y.trans; }

static esc_acorde acorde(int id, int color, int modo, int trans)
{
    esc_acorde a;
    a.id = (uint8_t)id;
    a.color = (uint8_t)color;
    a.modo = (uint8_t)modo;
    a.trans = (uint8_t)trans;
    return a;
}

static void marca(esc_cancion *c, int tipo, int ini)
{
    if (c->nmarcas < ESC_MAXMARCAS) {
        c->marcas[c->nmarcas].tipo = (uint8_t)tipo;
        c->marcas[c->nmarcas].ini = (int16_t)ini;
        c->nmarcas++;
    }
}

/* ===================================================== bucles de acordes === */
static float peso_acorde(int modo, uint32_t paleta, int id)
{
    if (!(paleta & (1u << id))) return 0.0f;
    return PESO_VOCAB[id][col_modo(modo)];
}

static int elegir(est_rng *r, int modo, uint32_t paleta, int mascara, int excl1, int excl2, int sorpresa_libre)
{
    float w[A_N];
    int i;
    for (i = 0; i < A_N; i++) {
        w[i] = 0.0f;
        if (!(ESC_VOCAB[i].funcion & mascara) || i == excl1 || i == excl2)
            continue;
        if ((ESC_VOCAB[i].funcion & FUN_SORPRESA) && !sorpresa_libre)
            continue;
        w[i] = peso_acorde(modo, paleta, i);
    }
    return est_pick(r, w, A_N);
}

static int funcion_media(est_rng *r, int tipo, int sorpresa_libre)
{
    /* pesos de la función de los acordes intermedios del bucle */
    static const float W[3][5] = {
        {0.25f, 0.55f, 0.12f, 0.08f, 0.0f},     /* estrofa: casa, sombra, luz, empuje, sorpresa */
        {0.20f, 0.15f, 0.50f, 0.15f, 0.0f},     /* estribillo */
        {0.05f, 0.35f, 0.35f, 0.10f, 0.15f},    /* puente */
    };
    float w[5];
    int i, k = tipo == SEC_ESTROFA ? 0 : tipo == SEC_ESTRIBILLO ? 1 : 2;
    for (i = 0; i < 5; i++)
        w[i] = W[k][i];
    if (!sorpresa_libre)
        w[4] = 0.0f;
    return 1 << est_pick(r, w, 5);
}

/* duraciones (compases) de un bucle de k acordes: el bucle dura 4 u 8 compases, para que la frase de 8 lo cubra */
static void duraciones(est_rng *r, int estilo, int k, uint8_t *cmp)
{
    static const uint8_t E2[2] = {4, 4}, E3a[3] = {3, 3, 2}, E3b[3] = {4, 2, 2}, E4a[4] = {2, 2, 2, 2},
                         E4b[4] = {3, 2, 2, 1}, E6a[6] = {2, 1, 1, 2, 1, 1}, E6b[6] = {2, 2, 1, 1, 1, 1};
    static const uint8_t P2[2] = {2, 2}, P3a[3] = {2, 1, 1}, P3b[3] = {3, 3, 2}, P4a[4] = {1, 1, 1, 1},
                         P4b[4] = {2, 2, 2, 2}, P4c[4] = {2, 2, 3, 1}, P6[6] = {2, 1, 1, 2, 1, 1};
    const uint8_t *s;
    float x = est_frand(r);
    int i;
    if (estilo == EST_ETEREO)
        s = k == 2 ? E2 : k == 3 ? (x < 0.5f ? E3a : E3b) : k == 4 ? (x < 0.7f ? E4a : E4b) : (x < 0.5f ? E6a : E6b);
    else
        s = k == 2 ? P2 : k == 3 ? (x < 0.5f ? P3a : P3b) : k == 4 ? (x < 0.4f ? P4a : x < 0.8f ? P4b : P4c) : P6;
    for (i = 0; i < k; i++) cmp[i] = s[i];
}

static int longitud_bucle(est_rng *r, int vel, int tipo)
{
    static const float BASE[4] = {0.25f, 0.15f, 0.45f, 0.15f};     /* 2, 3, 4, 6 acordes (§6.5.2) */
    static const float F[3][4] = {{1.6f, 1.3f, 0.8f, 0.3f}, {1, 1, 1, 1}, {0.5f, 0.8f, 1.1f, 1.8f}};
    static const int K[4] = {2, 3, 4, 6};
    float w[4];
    int i;
    for (i = 0; i < 4; i++) w[i] = BASE[i] * F[vel][i];
    if (tipo == SEC_ESTRIBILLO) w[0] *= 0.5f;          /* un estribillo de 2 acordes, menos (como en la v3) */
    return K[est_pick(r, w, 4)];
}

/* Canción sobre pedal (§6.6): fuera los acordes que chocan a semitono con la nota pedal (tónica, o la dominante
 * en el puente): con la tónica, los que tienen la sensible o la 2ª menor (V, bII, iii...) */
static uint32_t excluir_pedal(int pedal_pc, int modo)
{
    uint32_t m = 0;
    int i;
    for (i = 0; i < A_N; i++) {
        uint8_t pcs[4];
        int n = esc_tonos(acorde(i, COL_NADA, modo, 0), pcs), j;
        for (j = 0; j < n; j++)
            if (mod12(pcs[j] - pedal_pc) == 1 || mod12(pcs[j] - pedal_pc) == 11) m |= 1u << i;
    }
    return m;
}

static void gen_bucle(est_rng *r, const esc_cancion *c, int modo, uint32_t paleta, int tipo, int *sorpresas,
                      esc_bucle *b)
{
    int intento, k, i, menor = modo_menor(modo);
    int casa = menor ? A_i : A_I;
    for (i = 0; i < ESC_MAXAB; i++) b->bajo[i] = -1;
    b->lamento = 0;
    for (intento = 0; intento < 600; intento++) {
        int id[ESC_MAXAB], luz = 0, ok = 1, libre = *sorpresas == 0, usa_sorpresa = 0, pura = 0;
        k = longitud_bucle(r, c->vel_arm, tipo);
        if (intento > 300)                        /* si la paleta no da para esta sección, el vocabulario entero */
            paleta = 0xFFFFFu & ~(c->pedal_cancion ? excluir_pedal(0, modo) : 0u);
        /* primer acorde */
        if (tipo == SEC_ESTROFA) {
            id[0] = casa;
        } else if (tipo == SEC_ESTRIBILLO) {
            if (est_frand(r) < 0.5f) {
                if (menor) {
                    float w[A_N] = {0};
                    w[A_bVI] = peso_acorde(modo, paleta, A_bVI) > 0.0f;
                    w[A_bIII] = peso_acorde(modo, paleta, A_bIII) > 0.0f;
                    id[0] = est_pick(r, w, A_N);
                    if (id[0] < 0) id[0] = elegir(r, modo, paleta, FUN_LUZ, A_bVII, -1, 0);
                } else {
                    id[0] = elegir(r, modo, paleta, FUN_LUZ, -1, -1, 0);
                }
            } else {
                id[0] = casa;
            }
        } else {
            id[0] = elegir(r, modo, paleta, FUN_SOMBRA | FUN_LUZ | (libre && est_frand(r) < 0.35f ? FUN_SORPRESA : 0),
                           -1, -1, libre);
        }
        if (id[0] < 0) continue;
        /* intermedios */
        for (i = 1; i < k - 1; i++) {
            int f = funcion_media(r, tipo, libre && !tiene(id[0], FUN_SORPRESA));
            id[i] = elegir(r, modo, paleta, f, id[i - 1], -1, libre);
            if (id[i] < 0) { ok = 0; break; }
        }
        if (!ok) continue;
        /* el último lleva al primero */
        {
            int m;
            if (tipo == SEC_PUENTE) m = FUN_EMPUJE;
            else if (id[0] == casa) m = FUN_SOMBRA | FUN_EMPUJE;
            else if (!pc_en_acorde(acorde(id[0], COL_NADA, modo, 0), 0) &&
                     !pc_en_acorde(acorde(id[0], COL_NADA, modo, 0), menor ? 3 : 4))
                m = FUN_CASA;       /* si el primero no tiene ni la tónica ni la 3ª, la frase acaba en Casa */
            else m = est_frand(r) < 0.7f ? FUN_CASA : FUN_SOMBRA | FUN_EMPUJE;
            id[k - 1] = elegir(r, modo, paleta, m, id[k - 2], id[0], 0);
            if (id[k - 1] < 0) continue;
        }
        /* comprobaciones */
        for (i = 0; i < k; i++) {
            if (id[i] == id[(i + 1) % k]) ok = 0;
            if (ESC_VOCAB[id[i]].raiz == ESC_VOCAB[id[(i + 1) % k]].raiz) ok = 0;   /* V y v seguidos, no */
            if (tiene(id[i], FUN_LUZ)) luz++;
            if (tiene(id[i], FUN_LUZ) && !tiene(id[i], FUN_EMPUJE)) pura++;
            if (tiene(id[i], FUN_SORPRESA)) usa_sorpresa++;
        }
        if (tipo == SEC_ESTRIBILLO && (luz == 0 || pura == 0)) ok = 0;
        if (tipo == SEC_ESTROFA && luz > (k >= 6 ? 2 : 1)) ok = 0;
        if (tipo == SEC_PUENTE && id[0] == casa) ok = 0;
        if (usa_sorpresa > (libre ? 1 : 0)) ok = 0;
        if (!ok) continue;
        *sorpresas += usa_sorpresa;
        b->n = (uint8_t)k;
        for (i = 0; i < k; i++) {
            int col = COL_NADA;
            if (tiene(id[i], FUN_CASA)) {
                float x = est_frand(r);
                col = x < 0.20f ? COL_SUS2 : x < 0.35f ? COL_ADD9 : COL_NADA;
            } else if (tiene(id[i], FUN_EMPUJE) && est_frand(r) < 0.15f) {
                col = COL_SUS4;
            }
            b->ac[i] = acorde(id[i], col, modo, 0);
        }
        duraciones(r, c->estilo, k, b->compases);
        b->total = 0;
        for (i = 0; i < k; i++) b->total = (uint8_t)(b->total + b->compases[i]);
        return;
    }
    /* reserva: oscilación casa - sombra */
    b->n = 2;
    b->ac[0] = acorde(casa, COL_NADA, modo, 0);
    b->ac[1] = acorde(menor ? A_iv : A_IVM, COL_NADA, modo, 0);
    b->compases[0] = b->compases[1] = (uint8_t)(c->estilo == EST_ETEREO ? 4 : 2);
    b->total = (uint8_t)(2 * b->compases[0]);
}

/* Bajo de lamento (§6.5.3): tetracordo descendente diatónico desde la tónica, 1 - b7 - b6 - 5, en la estrofa.
 * Acordes: i | v con la 3ª en el bajo, o bVII | iv con la 3ª en el bajo, o bVI | v o V. */
static int gen_lamento(est_rng *r, const esc_cancion *c, esc_bucle *b)
{
    int m = c->modo, id[4], bajo[4] = {0, 10, 8, 7}, i, luz = 0;
    if (!c->menor) return 0;
    id[0] = A_i;
    id[1] = (m != EST_FRIGIO && est_frand(r) < 0.6f) ? A_v : A_bVII;
    id[2] = est_frand(r) < 0.6f ? A_iv : A_bVI;
    id[3] = (m == EST_FRIGIO || est_frand(r) < 0.4f) ? A_V : A_v;
    if (m == EST_FRIGIO && id[1] == A_bVII && id[2] == A_bVI) id[2] = A_iv;
    for (i = 0; i < 4; i++) luz += tiene(id[i], FUN_LUZ);
    if (luz > 1) id[2] = A_iv;
    if (id[1] == A_v && id[3] == A_v) id[3] = A_V;
    b->n = 4;
    b->lamento = 1;
    for (i = 0; i < 4; i++) {
        b->ac[i] = acorde(id[i], COL_NADA, m, 0);
        b->bajo[i] = (int8_t)bajo[i];
        b->compases[i] = (uint8_t)(c->estilo == EST_ETEREO ? 2 : (est_frand(r) < 0.5f ? 1 : 2));
    }
    for (i = 1; i < 4; i++) b->compases[i] = b->compases[0];
    b->total = (uint8_t)(4 * b->compases[0]);
    return 1;
}

/* ======================================================== el compás (0.3.9) === */
/* 0.3.9 (Carlos: probar 3/4 y 6/8): el compás de la canción que se está generando, en semicorcheas (16 el 4/4, 12 el
 * 3/4), y cada cuánto cae un tiempo fuerte (8 en 4/4: el 1 y el 3; 12 en 3/4: solo el 1). Las frases siguen siendo de
 * 8 compases (4 + 4). Se fijan al principio de esc_generar; la generación no es reentrante (como el azar) */
static int cb = 16, ft = 8, tp = 4, m68;      /* 0.3.9: tp, el tiempo (4; 6 en 6/8); m68, el 6/8 */
#undef ESC_FRASE
#undef ESC_MITAD
#define ESC_FRASE (8 * cb)
#define ESC_MITAD (4 * cb)
int esc_compas_forzado;
/* 0.3.11 (estudio, el simulador): cómo se desarrolla el tema en el puente. 0 como hasta ahora (la pregunta de A, el
 * doble de lenta); 1 invertida; 2 recortada (la célula del gancho, en secuencia que baja); 3 el gancho en otra voz */
esc_suite_t esc_suite;                          /* 0.4.0 (estudio) */
int esc_motivo;                                 /* 0: el de la canción; 1-4, MOT_* + 1 */
static int gancho_t0, gancho_t1;                /* el puente cuya melodía pasa a la otra voz (modo 3) */                         /* el simulador: 16, 12 (3/4) o 68 (6/8) fuerza el compás */

/* el acorde del bucle en el instante t de una frase (el bucle se repite) */
static esc_acorde acorde_bucle(const esc_bucle *b, int t, int *ini_acorde)
{
    int L = b->total * cb, tt, i, a = 0;
    tt = ((t % L) + L) % L;
    for (i = 0; i < b->n; i++) {
        int d = b->compases[i] * cb;
        if (tt < a + d) {
            if (ini_acorde) *ini_acorde = t - (tt - a);
            return b->ac[i];
        }
        a += d;
    }
    if (ini_acorde) *ini_acorde = t;
    return b->ac[0];
}

/* ===================================================== el carácter melódico === */
/* 0.4.7 (Carlos: "en muchas canciones me da la sensacion de que la melodia es muy parecida a otras"; ESTUDIO_variedad_
 * melodica.md): cada canción v2 sortea su carácter melódico (B) y la frase se elige al azar entre las buenas, no
 * siempre la mejor (A). Con mc.on a 0 todo es exactamente como antes (los favoritos antiguos no cambian) */
enum { MA_PASOS, MA_SALTOS, MA_RECITADO };              /* las alturas: por grados, con saltos, de notas repetidas */
enum { MR_PUNTILLO, MR_LLANO, MR_SINCOPA, MR_LARGO };    /* el ritmo */
int esc_mel3 = 1;                                       /* 0.4.7: encendido (Carlos: "si me gusta, queda mejor"); los
                                                         * favoritos guardados antes lo apagan al generarse */
static struct { int on, alt, rit, amb, ini, resp; } mc;
static const float DUR_E_LLANO[5] = {0.20f, 0.50f, 0.00f, 0.30f, 0.00f};
static const float DUR_E_SINCOPA[5] = {0.10f, 0.25f, 0.25f, 0.25f, 0.15f};
static const float DUR_E_LARGO[5] = {0.45f, 0.40f, 0.10f, 0.05f, 0.00f};
static const float DUR_P_LLANO[4] = {0.20f, 0.00f, 0.60f, 0.20f};
static const float DUR_P_SINCOPA[4] = {0.05f, 0.25f, 0.30f, 0.40f};
static const float N_LARGO[5] = {0.35f, 0.35f, 0.20f, 0.10f, 0.00f};
static const float N_RECITADO[5] = {0.00f, 0.10f, 0.25f, 0.35f, 0.30f};
static const float PI_ALT[3][8] = {
    {0.06f, 0.70f, 0.20f, 0.05f, 0.05f, 0.02f, 0.0f, 0.02f},   /* por grados: el de siempre */
    {0.03f, 0.24f, 0.30f, 0.20f, 0.15f, 0.03f, 0.0f, 0.05f},   /* con saltos: arpegiada */
    {0.60f, 0.32f, 0.06f, 0.01f, 0.01f, 0.00f, 0.0f, 0.00f},   /* recitada: alrededor de una nota */
};
#define MC_TOP 5
static esc_frase mc_top[MC_TOP];                        /* A: las mejores que cumplen, para elegir entre ellas */
static float mc_top_p[MC_TOP];
static int mc_ntop;
static int mc_sinc(void) { return mc.on && mc.rit == MR_SINCOPA ? 3 : 1; }   /* síncopas por mitad */
static int mc_punt(void) { return !mc.on || mc.rit == MR_PUNTILLO; }        /* el puntillo, obligatorio */
static int mc_salto(void) { return !mc.on || mc.alt != MA_RECITADO; }       /* el salto de 4ª compensado, también */

/* ================================================================ ritmo === */
static uint8_t DUR_E_V[5] = {16, 8, 6, 4, 2};   /* (0.3.9: la primera, un compás: 16 o 12) */
static const float DUR_E_ESTROFA[5] = {0.20f, 0.40f, 0.15f, 0.20f, 0.05f};
static const float DUR_E_ESTRIB[5] = {0.10f, 0.30f, 0.20f, 0.30f, 0.10f};
static uint8_t DUR_P_V[4] = {8, 6, 4, 2};      /* (0.3.9: en 6/8, 12 en vez de 8) */
static const float DUR_P_ESTROFA[4] = {0.15f, 0.10f, 0.40f, 0.35f};
static const float DUR_P_ESTRIB[4] = {0.05f, 0.15f, 0.30f, 0.50f};
static const float N_NOTAS[5] = {0.10f, 0.25f, 0.30f, 0.20f, 0.15f};

static int es_puntillo(int d) { return d == 3 || d == 6 || d == 12 || d == 24; }

/* Ritmo de una mitad: n notas, la última empieza en tf y dura df; las demás, seguidas, terminan en tf y empiezan
 * en w0 o después (o una corchea antes, como anacrusa). ncel primeras duraciones fijas (célula). 0 si no cabe. */
static int gen_ritmo(est_rng *r, int estilo, int estribillo, int n, int w0, int tf, int df,
                     const uint8_t *cel, int ncel, int puntillo, int16_t *ini, uint8_t *dur)
{
    const uint8_t *val = estilo == EST_PULSO ? DUR_P_V : DUR_E_V;
    const float *pes = estilo == EST_PULSO ? (estribillo ? DUR_P_ESTRIB : DUR_P_ESTROFA)
                                           : (estribillo ? DUR_E_ESTRIB : DUR_E_ESTROFA);
    if (mc.on && mc.rit != MR_PUNTILLO)             /* 0.4.7: el ritmo de su carácter */
        pes = estilo == EST_PULSO ? (mc.rit == MR_SINCOPA ? DUR_P_SINCOPA : DUR_P_LLANO)
                                  : (mc.rit == MR_SINCOPA ? DUR_E_SINCOPA : mc.rit == MR_LARGO ? DUR_E_LARGO : DUR_E_LLANO);
    int nv = estilo == EST_PULSO ? 4 : 5;
    int d[ESC_MAXNF], m = n - 1, i, suma, s, sinc, intento;
    for (i = 0; i < ncel && i < m; i++)
        d[i] = cel[i];
    for (; i < m; i++) {
        int v, k = 0;
        do { v = val[est_pick(r, pes, nv)]; } while (v > df && ++k < 8);
        d[i] = v > df ? df : v;
    }
    /* que quepa */
    for (intento = 0; intento < 30; intento++) {
        suma = 0;
        for (i = 0; i < m; i++) suma += d[i];
        if (suma <= tf - w0 + 2) break;
        if (m > ncel + 1 && m > 2) { m--; continue; }
        {
            int mx = -1;
            for (i = ncel; i < m; i++) if (d[i] >= 4 && (mx < 0 || d[i] > d[mx])) mx = i;
            if (mx < 0) return 0;
            d[mx] /= 2;
        }
    }
    suma = 0;
    for (i = 0; i < m; i++) suma += d[i];
    if (suma > tf - w0 + 2) return 0;
    /* puntillo pedido: 4 + algo ≥ 4  ->  6 + (algo - 2) */
    if (puntillo) {
        int hay = es_puntillo(df);
        for (i = 0; i < m; i++) hay |= es_puntillo(d[i]);
        if (!hay) {
            for (i = ncel; i + 1 < m && !hay; i++)
                if ((d[i] == 4 || d[i] == 8) && d[i + 1] >= 4) {
                    int extra = d[i] / 2;
                    if (d[i + 1] - extra < 2) continue;
                    d[i] += extra;
                    d[i + 1] -= extra;
                    hay = 1;
                }
            if (!hay && m > ncel && d[m - 1] == 4 && suma + 2 <= tf - w0) {
                d[m - 1] = 6;
                suma += 2;
                hay = 1;
            }
            if (!hay) return 0;
        }
    }
    /* comienzo alineado a la negra (0.3.9: al tiempo: en 6/8, la negra con puntillo) */
    s = tf - suma;
    if (s % tp != 0) {
        int falta = ((s % tp) + tp) % tp;
        if (m > ncel && s - falta >= w0 - 2) {
            d[m - 1] += falta;
            s -= falta;
        } else {
            return 0;
        }
    }
    if (s < w0 - 2) return 0;
    for (i = 0; i < m; i++) {
        ini[i] = (int16_t)s;
        dur[i] = (uint8_t)d[i];
        s += d[i];
    }
    ini[m] = (int16_t)tf;
    dur[m] = (uint8_t)df;
    /* reglas: nota larga no empieza a contratiempo; como mucho 1 síncopa; ≥ 2 duraciones; la última, la mayor */
    sinc = 0;
    for (i = 0; i <= m; i++) {
        if (dur[i] >= 8 && ini[i] % tp != 0) return 0;
        if ((ini[i] % tp + tp) % tp != 0 && dur[i] >= 4) sinc++;
        if (i < m && dur[i] > df) return 0;
    }
    if (sinc > mc_sinc()) return 0;
    for (i = 1; i <= m; i++) if (dur[i] != dur[0]) break;
    if (i > m) return 0;
    return m + 1;
}

/* ======================================================== alturas de una mitad === */
typedef struct {
    const esc_cancion *c;
    const esc_bucle *b;
    int rol;                 /* 0 estrofa, 1 estribillo, 2 puente */
    int mitad;               /* 0 pregunta, 1 respuesta */
    int centro, semiamb;
    float t0, t1;            /* plantilla: de t0 a t1 */
    int colores;             /* notas de color ya usadas en la frase */
    int techo;               /* semitono que esta mitad no alcanza (clímax del estribillo en la pregunta) */
    int repe;                /* gancho de nota repetida: la 2ª nota de la pregunta repite la 1ª (§7.14.6) */
    int cierre_tonica;       /* la respuesta cierra en la tónica (estribillo en menor, §7.14.7) */
} ctx_mitad;

#define GMIN (-10)
#define GMAX 24
#define NG (GMAX - GMIN + 1)
#define MIDI_LO 55
#define MIDI_HI 84

static int larga(int dur) { return dur >= 8; }
static int fuerte(int ini) { return ini >= 0 && ini % ft == 0; }

/* Alturas para el ritmo dado. prev: la nota anterior (o NULL). cel/ncel: alturas fijas de la célula (respuesta
 * de célula repetida), con el acorde de la pregunta para transportarlas. Devuelve 1 si salió. */
static int gen_alturas(est_rng *r, ctx_mitad *x, int n, const int16_t *ini, const uint8_t *dur,
                       const esc_nota *prev, const esc_nota *cel, int ncel, esc_nota *out)
{
    const esc_cancion *c = x->c;
    float peso[NG];
    int i, g, saltos = 0, rep = 0, gancho = 0;
    int pg = prev ? prev->g : -100, ps = prev ? prev->semi : 0, ptono = 0, pg2 = -100, ps2 = 0;
    esc_acorde pac;
    if (prev) {
        pac = acorde_bucle(x->b, prev->ini, 0);
        ptono = es_tono(c, pac, prev->g);
    }
    for (i = 0; i < n; i++) {
        int ia;
        esc_acorde ac = acorde_bucle(x->b, ini[i], &ia);
        esc_acorde acf = acorde_bucle(x->b, ini[i] + dur[i] - 1, 0);
        uint8_t e[7], ef[7];
        int cambia = i > 0 ? !mismo_acorde(ac, acorde_bucle(x->b, ini[i - 1], 0)) : 0;
        int comun = 0, elegido, ultimo = i == n - 1;
        int luz_mayor = x->rol == 1 && tiene(ac.id, FUN_LUZ) && ESC_VOCAB[ac.id].mayor;
        float objetivo = (float)x->centro + (x->t0 + (x->t1 - x->t0) * (float)i / (float)(n > 1 ? n - 1 : 1)) * (float)x->semiamb;
        esc_escala_local(c, ac, e);
        esc_escala_local(c, acf, ef);

        if (i < ncel && cel) {               /* la célula: misma altura, o transportada por el cambio de acorde */
            int dl = ESC_VOCAB[ac.id].letra - ESC_VOCAB[acorde_bucle(x->b, cel[0].ini, 0).id].letra, t, ok = 0;
            for (t = 0; t < 2 && !ok; t++) {
                int gg = cel[i].g + (t ? (dl > 3 ? dl - 7 : dl < -3 ? dl + 7 : dl) : 0);
                if ((fuerte(ini[i]) || larga(dur[i])) && !es_tono(c, ac, gg)) continue;
                if (!mismo_acorde(ac, acf) && (!es_tono(c, acf, gg) || semi_de(e, gg) != semi_de(ef, gg))) continue;
                g = gg;
                ok = 1;
            }
            if (!ok) return 0;
            if (i > 0 && absi(semi_de(e, g) - ps) == 6) return 0;
        } else {
            for (g = 0; g < NG; g++) peso[g] = 0.0f;
            if (cambia && i > 0 && es_tono(c, ac, pg) && semi_de(e, pg) == ps && ini[i - 1] + dur[i - 1] == ini[i])
                comun = 1;
            for (g = x->centro - x->semiamb - 2; g <= x->centro + x->semiamb + 2 || (i > 0 && g <= pg + 7); g++) {
                float w = 1.0f;
                int s, tono, gi = g - GMIN, k, ds;
                if (gi < 0 || gi >= NG) continue;
                if (x->repe && x->mitad == 0 && i == 1 && g != pg) continue;   /* nota repetida del gancho */
                if (i > 0 && g < x->centro - x->semiamb - 2 && g != pg - 7) continue;
                if (g > x->centro + x->semiamb + 2 && !(i > 0 && g == pg + 7)) continue;
                s = semi_de(e, g);
                if (s >= x->techo) continue;
                if ((int)c->tonica + s < MIDI_LO || (int)c->tonica + s > MIDI_HI) continue;
                tono = es_tono(c, ac, g);
                if (fuerte(ini[i]) || larga(dur[i])) {
                    if (tono) w = 1.0f;
                    else if (x->colores < 2 && es_color(c, ac, g))
                        w = (luz_mayor && mod12(s - ESC_VOCAB[ac.id].raiz - ac.trans) == 2) ? 0.5f : 0.1f;
                    else continue;
                    /* melancolía luminosa: sobre Luz, apoyar la 3ª del acorde mayor */
                    if (luz_mayor && tono && mod12(s - ESC_VOCAB[ac.id].raiz - ac.trans) == 4) w *= 3.0f;
                }
                if (!mismo_acorde(ac, acf)) {        /* la nota atraviesa un cambio de acorde */
                    if (!tono || !es_tono(c, acf, g) || semi_de(ef, g) != s) continue;
                }
                if (prev || i > 0) {
                    k = g - pg;
                    ds = s - ps;
                    if (absi(ds) == 6 || absi(k) == 6 || absi(k) > 7) continue;
                    if (k == 0 && ds != 0) continue;            /* cromatismo */
                    if (k != 0 && ds == 0) continue;
                    if (k == 0 && rep >= (mc.on && mc.alt == MA_RECITADO ? 2 : 1) && !comun) continue; /* tres iguales */
                    if (absi(ds) >= 5 && !(tono && ptono)) continue;   /* saltos grandes, solo arpegiando */
                    if (absi(ds) >= 4 && saltos >= (mc.on && mc.alt == MA_SALTOS ? 3 : 2)) continue;
                    {
                        static const float PI[8] = {0.06f, 0.70f, 0.20f, 0.05f, 0.05f, 0.02f, 0.0f, 0.02f};
                        float pk = mc.on ? PI_ALT[mc.alt][absi(k)] : PI[absi(k)];
                        if (i == 0) pk = 0.3f + pk;            /* la primera nota de la respuesta: cerca, sin más */
                        if (x->repe && x->mitad == 0 && i == 1) pk = 1.0f;
                        w *= pk;
                    }
                    if (i >= 1 && pg2 > -100) {
                        int k0 = pg - pg2;
                        if (absi(k0) == 1 && k != 0) w *= signo(k) == signo(k0) ? 0.65f : 0.35f;
                    }
                    if (absi(g - x->centro) > absi(pg - x->centro))
                        w *= 1.0f - 0.4f * (float)absi(g - x->centro) / (float)(x->semiamb + 2);
                    if (cambia && !comun && absi(k) <= 1 && tono) w *= 2.0f;   /* al acorde nuevo, por grado */
                    /* gancho del estribillo: 4ª-6ª ascendente entre notas del acorde, en la célula */
                    if (x->rol == 1 && x->mitad == 0 && i >= 1 && i <= 2 && !gancho && ds >= 5 && ds <= 9 && tono && ptono)
                        w *= 8.0f;
                }
                w *= exp_aprox(-0.6f * absf((float)g - objetivo));
                if (mc.on && mc.ini >= 0 && x->mitad == 0 && i == 0 && !prev && mod7(g) == mc.ini)
                    w *= 4.0f;                          /* 0.4.7: dónde empieza su melodía */
                if (mc.on && ultimo && x->mitad == 0 && mod7(g) == mc.resp)
                    w *= mc.resp == 5 ? 20.0f : 4.0f;   /* 0.4.7: dónde respira (el 6º, que era de reserva, también) */
                if (ultimo) {
                    int d = mod7(g);
                    if (x->mitad == 0) {
                        if (d == 5 || d == 6) w *= 0.15f;       /* 6º o 7º: abiertos también, de reserva (sobre bVI, bVII...) */
                        else if (!(d == 1 || d == 3 || d == 4)) w = 0.0f;
                        if (n > 1 && g <= out[0].g) w = 0.0f;
                    } else {
                        if (!(d == 0 || d == 2) || !tono) w = 0.0f;
                        if (x->cierre_tonica && d != 0) w = 0.0f;
                        if (n > 1 && g >= out[0].g) w = 0.0f;
                        if (d == 0) w *= 1.5f;
                    }
                }
                peso[gi] = w > 0.0f ? w : 0.0f;
            }
            /* final sin candidatos: se relaja (pregunta: otra nota del acorde, más alta; respuesta: más baja) */
            if (ultimo) {
                float tot = 0.0f;
                for (g = 0; g < NG; g++) tot += peso[g];
                if (tot <= 0.0f) {
                    for (g = GMIN; g <= GMAX; g++) {
                        int s = semi_de(e, g), k = g - pg, ds = s - ps;
                        if ((int)c->tonica + s < MIDI_LO || (int)c->tonica + s > MIDI_HI) continue;
                        if (!es_tono(c, ac, g) || absi(k) > 4 || absi(ds) == 6 || (k == 0 && ds != 0) || (k != 0 && ds == 0)) continue;
                        if (x->mitad == 0 ? (n > 1 && g <= out[0].g) || mod7(g) == 0 : (n > 1 && g >= out[0].g)) continue;
                        if (!mismo_acorde(ac, acf) && (!es_tono(c, acf, g) || semi_de(ef, g) != s)) continue;
                        peso[g - GMIN] = 1.0f / (float)(1 + absi(k));
                    }
                }
            }
            /* nota común mantenida en el cambio de acorde: 40 % */
            if (comun) {
                int gi = pg - GMIN;
                float tot = 0.0f, resto;
                for (g = 0; g < NG; g++) tot += peso[g];
                if (tot > 0.0f && gi >= 0 && gi < NG && peso[gi] > 0.0f) {
                    resto = tot - peso[gi];
                    for (g = 0; g < NG; g++) if (g != gi && resto > 0.0f) peso[g] = 0.6f * tot * peso[g] / resto;
                    peso[gi] = resto > 0.0f ? 0.4f * tot : tot;
                }
            }
            /* inversión tras salto (variante A: siempre; B: si el salto se alejó del centro) */
            if (i >= 1 && pg2 > -100 && absi(ps - ps2) >= 4 &&
                (c->inversion == EST_INV_A || absi(pg - x->centro) > absi(pg2 - x->centro))) {
                int v = pg - signo(pg - pg2) - GMIN;
                float tot = 0.0f, resto;
                for (g = 0; g < NG; g++) tot += peso[g];
                if (v >= 0 && v < NG && peso[v] > 0.0f) {
                    resto = tot - peso[v];
                    for (g = 0; g < NG; g++) if (g != v && resto > 0.0f) peso[g] = 0.25f * tot * peso[g] / resto;
                    peso[v] = resto > 0.0f ? 0.75f * tot : tot;
                }
            }
            elegido = est_pick(r, peso, NG);
            if (elegido < 0) return 0;
            g = elegido + GMIN;
        }
        {
            int s = semi_de(e, g);
            out[i].ini = ini[i];
            out[i].dur = dur[i];
            out[i].g = (int8_t)g;
            out[i].semi = (int8_t)s;
            out[i].mitad = (uint8_t)x->mitad;
            out[i].liga = (uint8_t)(comun && g == pg && i > 0);
            out[i].orn = 0;
            out[i].frase = 0;
            if (!es_tono(c, ac, g) && (fuerte(ini[i]) || larga(dur[i]))) x->colores++;
            if (prev || i > 0) {
                if (absi(s - ps) >= 4) saltos++;
                if (x->rol == 1 && x->mitad == 0 && i >= 1 && i <= 2 && s - ps >= 5 && s - ps <= 9) gancho = 1;
                rep = (g == pg && !out[i].liga) ? rep + 1 : 0;
            }
            pg2 = pg; ps2 = ps;
            pg = g; ps = s;
            ptono = es_tono(c, ac, g);
        }
    }
    return 1;
}

/* ============================================================== frase === */
static int frase_ambito(const esc_frase *f)
{
    int i, mn = 127, mx = -128;
    for (i = 0; i < f->n; i++) {
        if (f->nt[i].semi < mn) mn = f->nt[i].semi;
        if (f->nt[i].semi > mx) mx = f->nt[i].semi;
    }
    return mx - mn;
}

static int hay_puntillo(const esc_frase *f)
{
    int i;
    for (i = 0; i < f->n; i++) if (es_puntillo(f->nt[i].dur)) return 1;
    return 0;
}

/* salto de 4ª o más (≥ 5 semitonos) seguido de un paso en sentido contrario */
static int salto_4a_compensado(const esc_frase *f)
{
    int i;
    for (i = 1; i + 1 < f->n; i++) {
        int d = f->nt[i].semi - f->nt[i - 1].semi, k2 = f->nt[i + 1].g - f->nt[i].g;
        if (f->nt[i].liga || f->nt[i + 1].liga) continue;
        if (absi(d) >= 5 && absi(k2) == 1 && signo(k2) == -signo(d)) return 1;
    }
    return 0;
}

static int gancho(const esc_frase *f)
{
    int i;
    for (i = 1; i < 3 && i < f->nq; i++) {
        int d = f->nt[i].semi - f->nt[i - 1].semi;
        if (d >= 5 && d <= 9) return 1;
    }
    return 0;
}

static float distancia_frases(const esc_frase *a, const esc_frase *b)
{
    int ka[ESC_MAXNF], kb[ESC_MAXNF], na = 0, nb = 0, i, j;
    float ra[ESC_MAXNF], rb[ESC_MAXNF], ma = 0.0f, mb = 0.0f;
    int d[ESC_MAXNF + 1][ESC_MAXNF + 1];
    for (i = 0; i < a->n; i++) if (!a->nt[i].liga) { ka[na] = na ? a->nt[i].g - a->nt[i - 1].g : 0; ra[na] = (float)a->nt[i].dur; ma += ra[na]; na++; }
    for (i = 0; i < b->n; i++) if (!b->nt[i].liga) { kb[nb] = nb ? b->nt[i].g - b->nt[i - 1].g : 0; rb[nb] = (float)b->nt[i].dur; mb += rb[nb]; nb++; }
    if (!na || !nb) return 1.0f;
    ma /= (float)na; mb /= (float)nb;
    for (i = 0; i <= na; i++) d[i][0] = i;
    for (j = 0; j <= nb; j++) d[0][j] = j;
    for (i = 1; i <= na; i++)
        for (j = 1; j <= nb; j++) {
            float x = ra[i - 1] / ma, y = rb[j - 1] / mb;
            int igual = ka[i - 1] == kb[j - 1] && absf(x - y) < 0.25f * (x > y ? x : y);
            int v = d[i - 1][j - 1] + !igual;
            if (d[i - 1][j] + 1 < v) v = d[i - 1][j] + 1;
            if (d[i][j - 1] + 1 < v) v = d[i][j - 1] + 1;
            d[i][j] = v;
        }
    return (float)d[na][nb] / (float)(na > nb ? na : nb);
}

static int climax_en_luz(const esc_bucle *b, const esc_frase *f)
{
    int i, imax = 0, nmax = 0;
    for (i = 0; i < f->n; i++) if (f->nt[i].semi > f->nt[imax].semi) imax = i;
    for (i = 0; i < f->n; i++) if (f->nt[i].semi == f->nt[imax].semi && !f->nt[i].liga) nmax++;
    return nmax == 1 && tiene(acorde_bucle(b, f->nt[imax].ini, 0).id, FUN_LUZ);
}

/* la sensible sobre el V7 solo como nota de paso o apoyatura que sube a la tónica (§6.5.6) */
static int sensible_ok(const esc_bucle *b, const esc_frase *f)
{
    int i;
    for (i = 0; i < f->n; i++) {
        esc_acorde a = acorde_bucle(b, f->nt[i].ini, 0);
        if (!es_sensible_v7(a, f->nt[i].semi)) continue;
        if (i + 1 >= f->n || f->nt[i + 1].semi != f->nt[i].semi + 1 || f->nt[i + 1].ini != f->nt[i].ini + f->nt[i].dur)
            return 0;
    }
    return 1;
}

/* Comprueba alturas, intervalos y cruces de acorde de una frase entera (recalcula los semitonos) */
static int frase_valida(const esc_cancion *c, const esc_bucle *b, esc_frase *f)
{
    int i;
    for (i = 0; i < f->n; i++) {
        esc_nota *a = &f->nt[i];
        esc_acorde ac = acorde_bucle(b, a->ini, 0), acf = acorde_bucle(b, a->ini + a->dur - 1, 0);
        uint8_t e[7], ef[7];
        esc_escala_local(c, ac, e);
        esc_escala_local(c, acf, ef);
        a->semi = (int8_t)semi_de(e, a->g);
        if ((int)c->tonica + a->semi < MIDI_LO || (int)c->tonica + a->semi > MIDI_HI) return 0;
        if ((fuerte(a->ini) || larga(a->dur)) && !es_tono(c, ac, a->g) && !es_color(c, ac, a->g)) return 0;
        if (!mismo_acorde(ac, acf) && (!es_tono(c, ac, a->g) || !es_tono(c, acf, a->g) || semi_de(ef, a->g) != a->semi)) return 0;
        if (i > 0) {
            int k = a->g - f->nt[i - 1].g, ds = a->semi - f->nt[i - 1].semi;
            if (absi(ds) == 6 || absi(k) == 6 || absi(k) > 7 || (k == 0) != (ds == 0)) return 0;
            if (i > 1 && k == 0 && f->nt[i - 1].g == f->nt[i - 2].g && !a->liga && !f->nt[i - 1].liga) return 0;
        }
    }
    return 1;
}

static int frase_cumple(const esc_cancion *c, const esc_bucle *b, int rol, const esc_frase *f)
{
    int h, i;
    for (h = 0; h < (rol == 2 ? 1 : 2); h++) {     /* por mitad: ≥ 2 duraciones, ≤ 1 síncopa, final abierto / cerrado */
        int a = h ? f->nq : 0, z = h ? f->n : f->nq, d0 = -1, varias = 0, sinc = 0, gf;
        if (z - a < 1) return 0;
        for (i = a; i < z; i++) {
            if (f->nt[i].liga) continue;
            if (d0 < 0) d0 = f->nt[i].dur; else if (f->nt[i].dur != d0) varias = 1;
            if (f->nt[i].ini % tp != 0 && f->nt[i].dur >= 4) sinc++;
        }
        if (!varias || sinc > mc_sinc()) return 0;
        gf = mod7(f->nt[z - 1].g);
        if (h == 0 && (gf == 0 || gf == 2)) return 0;   /* abierta: 2º, 4º, 5º; o 6º/7º de reserva */
        if (h == 1 && !(gf == 0 || gf == 2)) return 0;
        if (h == 1 && rol == 1 && c->menor && gf != 0 &&                /* el estribillo cierra en la tónica menor */
            es_tono(c, acorde_bucle(b, f->nt[z - 1].ini, 0), 0)) return 0;  /* (si el acorde la tiene: no en bIII) */
        if (h == 1 && z - a >= 2 && f->nt[z - 1].semi >= f->nt[a].semi) return 0;
    }
    if (!sensible_ok(b, f)) return 0;
    if (rol == 2) return 2;
    if ((mc_salto() && !salto_4a_compensado(f)) || (mc_punt() && !hay_puntillo(f))) return 0;
    if (rol == 1 && !gancho(f)) return 0;
    if (rol == 0 && frase_ambito(f) > (mc.on && mc.amb == 2 ? 9 : 7)) return 0;
    if (rol == 1 && !climax_en_luz(b, f)) return 1;   /* el clímax sobre Luz: se busca, pero no a cualquier precio */
    return 2;
}

static float puntuar_frase(const esc_bucle *b, int rol, const esc_frase *f)
{
    float p = 0.0f;
    int h, i, imax = 0, nmax = 0;
    for (h = 0; h < 2; h++) {                 /* proximidad por mitad, con tolerancia para pocas notas */
        int pasos = 0, nint = 0;
        /* 0.4.7: la proporción de pasos que busca, según su carácter (la recitada cuenta también las repetidas) */
        const float plo = !mc.on || mc.alt == MA_PASOS ? 0.6f : mc.alt == MA_SALTOS ? 0.3f : 0.75f;
        const float phi = !mc.on || mc.alt == MA_PASOS ? 0.8f : mc.alt == MA_SALTOS ? 0.55f : 1.0f;
        for (i = 1; i < f->n; i++) {
            if (f->nt[i].mitad != h || f->nt[i - 1].mitad != h || f->nt[i].liga) continue;
            nint++;
            if (absi(f->nt[i].g - f->nt[i - 1].g) == 1 || (mc.on && mc.alt == MA_RECITADO && f->nt[i].g == f->nt[i - 1].g))
                pasos++;
        }
        if (nint) {
            int lo = (int)(plo * (float)nint + 0.5f), hi = (int)(phi * (float)nint + 0.5f);
            float rr = (float)pasos / (float)nint;
            p += (pasos >= lo && pasos <= hi) ? 2.0f : -6.0f * (rr < plo ? plo - rr : rr - phi);
        }
    }
    for (i = 1; i < f->n; i++) {              /* saltos compensados */
        int d = f->nt[i].semi - f->nt[i - 1].semi;
        if (f->nt[i].liga || absi(d) < 4) continue;
        if (i + 1 < f->n) {
            int k2 = f->nt[i + 1].g - f->nt[i].g;
            p += (absi(k2) == 1 && signo(k2) == -signo(d)) ? 1.0f : -2.0f;
        } else {
            p -= 2.0f;
        }
    }
    if (mc_salto())
        p += salto_4a_compensado(f) ? 3.0f : -6.0f;
    if (mc_punt())
        p += hay_puntillo(f) ? 1.0f : -4.0f;
    else if (mc.rit == MR_LLANO && hay_puntillo(f))
        p -= 2.0f;
    if (mc.on && mc.rit == MR_SINCOPA) {          /* 0.4.7: la sincopada, que se note */
        int ns = 0;
        for (i = 0; i < f->n; i++)
            if (!f->nt[i].liga && f->nt[i].ini % tp != 0 && f->nt[i].dur >= 4) ns++;
        p += ns >= 2 ? 2.0f : ns ? 0.5f : -3.0f;
    }
    if (rol == 1) p += gancho(f) ? 4.0f : -8.0f;
    for (i = 0; i < f->n; i++) if (f->nt[i].semi > f->nt[imax].semi) imax = i;
    for (i = 0; i < f->n; i++) if (f->nt[i].semi == f->nt[imax].semi && !f->nt[i].liga) nmax++;
    if (nmax == 1) {
        p += 1.0f;
        if (rol == 1 && tiene(acorde_bucle(b, f->nt[imax].ini, 0).id, FUN_LUZ)) p += 3.0f;
    }
    if (rol == 0 && frase_ambito(f) > (mc.on && mc.amb == 2 ? 9 : 7)) p -= 10.0f;   /* estrofa: ámbito ≤ 5ª */
    return p;
}

/* Secuencia barroca (§7.14.1): la respuesta repite la célula de la pregunta (sus 2-3 primeras notas, con su ritmo)
 * un grado más abajo (o más arriba) sobre cada acorde del bucle, ajustada a las notas del acorde; como mucho 3
 * repeticiones; después, la nota de cierre. Devuelve las notas de la respuesta (0 si no cabe). */
static int gen_secuencia(est_rng *r, const ctx_mitad *x, const esc_nota *q, int nq, int tfa, int dfa,
                         esc_nota *out, int *reps)
{
    const esc_cancion *c = x->c;
    const esc_bucle *b = x->b;
    int ncel = 2 + (est_frand(r) < 0.5f), c0, lcel, pos[3], np = 0, t, R = 0, dir, rep, j, n = 0, i;
    if (ncel > nq) ncel = nq;
    if (ncel < 2) return 0;
    c0 = q[0].ini;
    lcel = q[ncel - 1].ini + q[ncel - 1].dur - c0;
    pos[np++] = ESC_MITAD;
    for (t = ESC_MITAD + 1; t < tfa && np < 3; t++) {    /* un comienzo por acorde */
        int ia;
        acorde_bucle(b, t, &ia);
        if (ia == t) pos[np++] = t;
    }
    if (np == 1) {                                       /* un solo acorde: repeticiones seguidas */
        int P = ((lcel + ft - 1) / ft) * ft;
        if (P < ft) P = ft;
        while (np < 3 && ESC_MITAD + np * P + lcel <= tfa) { pos[np] = ESC_MITAD + np * P; np++; }
    }
    for (i = 0; i < np; i++) {
        int lim = i + 1 < np ? pos[i + 1] : tfa;
        if (pos[i] + lcel > lim) break;
        R++;
    }
    while (R * ncel + 1 > 7) R--;
    if (R < 2) return 0;
    dir = est_frand(r) < 0.8f ? -1 : 1;
    for (rep = 0; rep < R; rep++) {
        for (j = 0; j < ncel; j++) {
            int ini = pos[rep] + (q[j].ini - c0), dur = q[j].dur, g0 = q[j].g + dir * rep, d, ok = 0;
            static const int DESP[3] = {0, -1, 1};
            esc_acorde ac = acorde_bucle(b, ini, 0), acf = acorde_bucle(b, ini + dur - 1, 0);
            if (j == ncel - 1 && rep + 1 < R && ini + dur > pos[rep + 1]) dur = pos[rep + 1] - ini;
            if (dur < 1) return 0;
            for (d = 0; d < 3 && !ok; d++) {                /* ajustada a las notas del acorde */
                int g = g0 + DESP[d];
                if ((fuerte(ini) || larga(dur)) && !es_tono(c, ac, g)) continue;
                if (!mismo_acorde(ac, acf) && !(es_tono(c, ac, g) && es_tono(c, acf, g))) continue;
                g0 = g;
                ok = 1;
            }
            if (!ok) return 0;
            out[n].ini = (int16_t)ini; out[n].dur = (uint8_t)dur; out[n].g = (int8_t)g0;
            out[n].liga = 0; out[n].mitad = 1; out[n].orn = 0; out[n].frase = 0;
            n++;
        }
    }
    /* la nota de cierre: tónica (o 3ª), nota del acorde, más grave que el comienzo de la respuesta */
    {
        esc_acorde ac = acorde_bucle(b, tfa, 0);
        int pg = out[n - 1].g, mejor = -100, mejor_k = 99, g;
        for (g = pg - 4; g <= pg + 4; g++) {
            int d = mod7(g), k = absi(g - pg);
            if (!(d == 0 || (d == 2 && !x->cierre_tonica))) continue;
            if (!es_tono(c, ac, g) || g >= out[0].g) continue;
            if (k == 0) continue;
            if (k < mejor_k || (k == mejor_k && est_frand(r) < 0.5f)) { mejor = g; mejor_k = k; }
        }
        if (mejor == -100) return 0;
        if (out[n - 1].ini + out[n - 1].dur > tfa) return 0;
        out[n].ini = (int16_t)tfa; out[n].dur = (uint8_t)dfa; out[n].g = (int8_t)mejor;
        out[n].liga = 0; out[n].mitad = 1; out[n].orn = 0; out[n].frase = 0;
        n++;
    }
    *reps = R;
    return n;
}

/* Genera una frase (pregunta + respuesta) de una sección sobre su bucle. ref: frase con la que no debe parecerse
 * (la A, al generar la B). */
static void gen_frase(est_rng *r, const esc_cancion *c, const esc_bucle *b, int rol, int centro,
                      const esc_frase *ref, esc_frase *out)
{
    esc_frase cand, mejor;
    float mejor_p = -1e30f;
    int k, hay = 0, mejor_cumple = 0, tipo, repe;
    int luz_q = 0, luz_solo_r = 0, estrib = rol == 1;
    {   /* tipo, sorteado una vez por frase: secuencia (estrofa 0,35, estribillo 0,25); si no, opuesto o célula */
        float ps = rol == 0 ? 0.35f : rol == 1 ? 0.25f : 0.0f;
        float x = est_frand(r);
        tipo = x < ps ? FRASE_SECUENCIA : (est_frand(r) < 0.5f ? FRASE_OPUESTA : FRASE_CELULA);
    }
    repe = estrib && est_frand(r) < 0.25f;                 /* gancho de nota repetida (§7.14.6) */
    /* estribillo: dónde va el clímax. Si al final de la pregunta suena Luz, ahí (y la respuesta no lo supera); si
     * no, y la respuesta empieza sobre Luz, al empezar la respuesta; si tampoco, donde salga */
    if (estrib) {
        luz_q = tiene(acorde_bucle(b, ESC_MITAD - 8, 0).id, FUN_LUZ);
        luz_solo_r = !luz_q && tiene(acorde_bucle(b, ESC_MITAD, 0).id, FUN_LUZ);
    }
    /* 16 candidatos como mínimo; si ninguno cumple las reglas obligatorias, se sigue buscando (hasta 800) */
    mc_ntop = 0;
    for (k = 0; k < 3600 && !(mejor_cumple == 2 && k >= (mc.on ? 40 : 16)); k++) {
        ctx_mitad x;
        int16_t ini[ESC_MAXNF];
        uint8_t dur[ESC_MAXNF];
        int nq, na, ncel = 0, elision, tfq, dfq, tfa, dfa, w0q, ultimo_ini, i, puntq, reps = 0;
        esc_acorde ult = acorde_bucle(b, ESC_FRASE - 1, &ultimo_ini);
        const uint8_t DFE[3] = {(uint8_t)cb, 8, 12};
        static const float DFE_P[3] = {0.45f, 0.35f, 0.20f};
        const uint8_t DFP[3] = {(uint8_t)(m68 ? 12 : 8), 6, 4};
        static const float DFP_P[3] = {0.4f, 0.2f, 0.4f};
        float p;
        if (k == 2400 && !mejor_cumple)                    /* casi nunca: se prueba otro registro */
            centro += centro > 3 ? -2 : 2;
        if (k == 1200 && !mejor_cumple) {                  /* si lo sorteado no sale, lo más sencillo */
            tipo = tipo == FRASE_SECUENCIA ? FRASE_OPUESTA : 1 - tipo;
            repe = 0;
        }

        cand.tipo = (uint8_t)tipo;
        cand.gancho_rep = (uint8_t)repe;
        cand.reps = 0;
        /* dónde acaba la respuesta: sobre el último acorde si es Casa; si no, en el primer tiempo siguiente */
        elision = !tiene(ult.id, FUN_CASA);
        cand.elision = (uint8_t)elision;
        if (elision) {
            tfa = ESC_FRASE;
            dfa = c->estilo == EST_PULSO ? (m68 ? 6 : 8) : (est_frand(r) < 0.5f ? cb : 8);
        } else {
            tfa = ultimo_ini > 6 * cb ? ultimo_ini : 6 * cb;
            tfa -= tfa % ft;
            dfa = ESC_FRASE - tfa;
            if (dfa > 2 * cb) { tfa = 6 * cb; dfa = 2 * cb; }
        }
        if (c->estilo == EST_PULSO) dfq = DFP[est_pick(r, DFP_P, 3)];
        else dfq = DFE[est_pick(r, DFE_P, 3)];
        if (mc.on && mc.rit == MR_LLANO && es_puntillo(dfq))   /* 0.4.7: la llana, sin puntillos tampoco al respirar */
            dfq = c->estilo == EST_PULSO ? 4 : 8;
        tfq = ESC_MITAD - dfq;
        tfq -= tfq % ft;
        w0q = c->estilo == EST_PULSO ? (m68 ? 6 : 4) : 8;
        if (elision && dfa > w0q) w0q = dfa;
        if (tfq - w0q < 8) continue;
        {
            const float *nn = mc.on && mc.rit == MR_LARGO ? N_LARGO : mc.on && mc.alt == MA_RECITADO ? N_RECITADO : N_NOTAS;
            nq = 3 + est_pick(r, nn, 5);
            na = 3 + est_pick(r, nn, 5);
        }
        puntq = estrib || est_frand(r) < 0.5f || (k >= 1800 && !mejor_cumple);   /* al final, puntillo seguro */
        if (!mc_punt())
            puntq = 0;

        /* pregunta */
        x.c = c; x.b = b; x.rol = rol; x.mitad = 0; x.centro = centro; x.colores = 0; x.techo = 127;
        x.repe = repe; x.cierre_tonica = estrib && c->menor && es_tono(c, acorde_bucle(b, tfa, 0), 0);
        x.semiamb = (estrib ? 3 : 2) + (mc.on ? mc.amb - 1 : 0);   /* 0.4.7: el ámbito de su carácter */
        if (x.semiamb < 1)
            x.semiamb = 1;
        x.t0 = estrib ? -0.4f : -0.6f;
        x.t1 = estrib ? (luz_solo_r ? 0.6f : 1.0f) : 0.5f;
        {
            static const uint8_t CEL_REP[2] = {6, 2};      /* corchea con puntillo + semicorchea */
            if (repe && nq < 4) nq = 4;
            nq = gen_ritmo(r, c->estilo, estrib, nq, w0q, tfq, dfq, repe ? CEL_REP : 0, repe ? 2 : 0, puntq, ini, dur);
        }
        if (!nq) continue;
        if (!gen_alturas(r, &x, nq, ini, dur, 0, 0, 0, cand.nt)) continue;
        cand.nq = (uint8_t)nq;

        /* respuesta */
        x.mitad = 1;
        if (luz_q) {       /* la respuesta no sube por encima del clímax de la pregunta */
            x.techo = -128;
            for (i = 0; i < nq; i++) if (cand.nt[i].semi > x.techo) x.techo = cand.nt[i].semi;
        }
        x.t0 = estrib ? (luz_solo_r ? 1.3f : 0.8f) : 0.4f;
        x.t1 = estrib ? -0.6f : -0.8f;
        if (tipo == FRASE_SECUENCIA) {
            na = gen_secuencia(r, &x, cand.nt, nq, tfa, dfa, cand.nt + nq, &reps);
            if (!na || nq + na > ESC_MAXNF) continue;
            cand.n = (uint8_t)(nq + na);
            cand.reps = (uint8_t)reps;
            if (!frase_valida(c, b, &cand)) continue;
            for (i = nq; i < cand.n; i++)
                if (cand.nt[i].semi >= x.techo) break;
            if (i < cand.n) continue;
        } else {
            uint8_t cel[3];
            int puntilla = !puntq && mc_punt();
            for (i = 0; i < nq; i++) puntilla &= !es_puntillo(cand.nt[i].dur);
            if (cand.tipo == FRASE_CELULA) {
                ncel = 2 + (est_frand(r) < 0.5f);
                if (ncel > nq - 1) ncel = nq - 1;
                if (na < ncel + 1) na = ncel + 1;
                for (i = 0; i < ncel; i++) cel[i] = cand.nt[i].dur;
            }
            na = gen_ritmo(r, c->estilo, estrib, na, ESC_MITAD, tfa, dfa, cel, ncel, puntilla, ini, dur);
            if (!na || nq + na > ESC_MAXNF) continue;
            if (!gen_alturas(r, &x, na, ini, dur, &cand.nt[nq - 1], cand.tipo == FRASE_CELULA ? cand.nt : 0, ncel,
                             cand.nt + nq))
                continue;
            cand.n = (uint8_t)(nq + na);
            /* anticipación (20 %): la nota del acorde nuevo entra una corchea antes del cambio */
            for (i = 1; i < cand.n; i++) {
                int ia;
                esc_nota *a = &cand.nt[i], *pv = &cand.nt[i - 1];
                acorde_bucle(b, a->ini, &ia);
                if (ia != a->ini || a->liga || pv->dur < 4 || pv->ini + pv->dur != a->ini || a->ini % ft != 0) continue;
                if (a->ini == ESC_MITAD || a->ini == ESC_FRASE) continue;
                if (est_frand(r) < 0.2f) {
                    uint8_t pcs[4];
                    esc_acorde viejo = acorde_bucle(b, a->ini - 1, 0);
                    int nn = esc_tonos(viejo, pcs), j, choca = 0;
                    for (j = 0; j < nn; j++) if (mod12(a->semi - pcs[j]) == 1) choca = 1;
                    if (choca) continue;
                    a->ini = (int16_t)(a->ini - 2);
                    a->dur = (uint8_t)(a->dur + 2);
                    pv->dur = (uint8_t)(pv->dur - 2);
                    break;                                /* una por frase como mucho: es una síncopa */
                }
            }
        }
        p = puntuar_frase(b, rol, &cand);
        if (ref) {
            float d = distancia_frases(&cand, ref);
            if (d < 0.5f) p -= 20.0f;
        }
        {   /* la pregunta termina sobre Sombra o Empuje (§4.1 a), mejor que sobre Casa */
            esc_acorde aq = acorde_bucle(b, cand.nt[cand.nq - 1].ini, 0);
            if (!tiene(aq.id, FUN_CASA)) p += 1.0f;
        }
        cand.puntos = p;
        {
            int cumple = (!ref || distancia_frases(&cand, ref) >= 0.5f) ? frase_cumple(c, b, rol, &cand) : 0;
            if (!hay || cumple > mejor_cumple || (cumple == mejor_cumple && p > mejor_p)) {
                mejor = cand;
                mejor_p = p;
                mejor_cumple = cumple;
                hay = 1;
            }
            if (mc.on && cumple == 2) {         /* 0.4.7 (A): las MC_TOP mejores que cumplen, ordenadas */
                int j = mc_ntop < MC_TOP ? mc_ntop++ : MC_TOP - 1;
                if (j < MC_TOP - 1 || p > mc_top_p[j]) {
                    while (j > 0 && mc_top_p[j - 1] < p) {
                        mc_top[j] = mc_top[j - 1];
                        mc_top_p[j] = mc_top_p[j - 1];
                        j--;
                    }
                    mc_top[j] = cand;
                    mc_top_p[j] = p;
                }
            }
        }
    }
#ifdef ESC_DEPURAR
    printf("TIPO %08X est=%d rol=%d final=%d cumple=%d k=%d bucle=", (unsigned)c->semilla, c->estilo, rol, hay ? mejor.tipo : -1, mejor_cumple, k);
    { int q; for (q = 0; q < b->n; q++) printf("%s:%d ", ESC_VOCAB[b->ac[q].id].nombre, b->compases[q]); printf("\n"); }
    if (mejor_cumple < 2) {
        int h, i2, sinc;
        printf("NOCUMPLE rol=%d tipo=%d n=%d nq=%d sens=%d punt=%d salto=%d gancho=%d climax=%d amb=%d", rol, mejor.tipo, mejor.n, mejor.nq,
               sensible_ok(b, &mejor), hay_puntillo(&mejor), salto_4a_compensado(&mejor), gancho(&mejor), climax_en_luz(b, &mejor), frase_ambito(&mejor));
        for (h = 0; h < 2; h++) {
            int a0 = h ? mejor.nq : 0, z = h ? mejor.n : mejor.nq;
            for (sinc = 0, i2 = a0; i2 < z; i2++) if (mejor.nt[i2].ini % 4 != 0 && mejor.nt[i2].dur >= 4) sinc++;
            printf(" [h%d gf=%d sinc=%d]", h, z > a0 ? mod7(mejor.nt[z - 1].g) : -1, sinc);
        }
        printf("\n");
    }
#endif
    if (mc.on && mc_ntop > 1) {               /* 0.4.7 (A): una al azar entre las buenas (hasta 4 puntos por debajo) */
        int m = 1;
        while (m < mc_ntop && mc_top_p[m] >= mc_top_p[0] - 4.0f)
            m++;
        mejor = mc_top[est_irand(r, m)];
    }
    if (hay) {
        *out = mejor;
    } else {                                  /* reserva: casi imposible; una nota larga de la tónica */
        out->n = 1; out->nq = 0; out->tipo = FRASE_OPUESTA; out->elision = 0; out->puntos = -100.0f;
        out->gancho_rep = 0; out->reps = 0;
        out->nt[0].ini = (int16_t)(6 * cb); out->nt[0].dur = (uint8_t)(2 * cb); out->nt[0].g = 7; out->nt[0].semi = 12;
        out->nt[0].liga = 0; out->nt[0].mitad = 1; out->nt[0].orn = 0; out->nt[0].frase = 0;
    }
}

/* ======================================== variación de la estrofa al volver === */
static void variar_frase(est_rng *r, const esc_cancion *c, const esc_bucle *b, const esc_frase *base, esc_frase *out)
{
    static const float W[3] = {0.45f, 0.30f, 0.25f};   /* repetición, cambio de una nota, secuencia */
    int t = est_pick(r, W, 3), h = est_irand(r, 2), i;
    *out = *base;
    if (t == 1) {
        int cand[ESC_MAXNF], nc = 0;
        for (i = 1; i < out->n - 1; i++)
            if (out->nt[i].mitad == h && !fuerte(out->nt[i].ini) && !larga(out->nt[i].dur) && !out->nt[i].liga &&
                !out->nt[i + 1].liga && (i + 1 >= out->n || out->nt[i + 1].mitad == h))
                cand[nc++] = i;
        if (nc) {
            i = cand[est_irand(r, nc)];
            out->nt[i].g = (int8_t)(out->nt[i].g + (est_frand(r) < 0.5f ? -1 : 1));
        }
    } else if (t == 2) {
        int d = est_frand(r) < 0.5f ? -1 : 1;
        for (i = 0; i < out->n; i++) if (out->nt[i].mitad == h) out->nt[i].g = (int8_t)(out->nt[i].g + d);
    }
    if (t && (!frase_valida(c, b, out) || !sensible_ok(b, out)))
        *out = *base;
}

/* =========================================================== la canción === */
static esc_evento_acorde *poner_acorde(esc_cancion *c, int ini, int dur, esc_acorde a, int pedal)
{
    esc_evento_acorde *e;
    if (c->nacs >= ESC_MAXACS) return &c->acs[c->nacs - 1];
    e = &c->acs[c->nacs++];
    e->ini = (int16_t)ini;
    e->dur = (int16_t)dur;
    e->ac = a;
    e->pedal = (uint8_t)pedal;
    e->inv = 0;
    e->bajo = (int8_t)mod12(ESC_VOCAB[a.id].raiz + a.trans);
    e->retardo = RET_NO;
    e->ret_dur = 0;
    return e;
}

const esc_evento_acorde *esc_acorde_en(const esc_cancion *c, int t)
{
    int i;
    for (i = c->nacs - 1; i >= 0; i--)
        if (c->acs[i].ini <= t) return &c->acs[i];
    return &c->acs[0];
}

/* 0.3.4: el tempo que respira: de lo que marcaba al acabar la sección anterior a lo que marca al acabar esta, poco a
 * poco a lo largo de la sección */
int esc_resp_en(const esc_cancion *c, int t)
{
    int s, a, b, L;
    if (!c->respira || !c->nsec) return 0;
    for (s = 0; s + 1 < c->nsec && c->sec[s + 1].ini <= t; s++)
        ;
    a = s > 0 ? c->sec[s - 1].resp : 0;
    b = c->sec[s].resp;
    L = c->sec[s].compases * cb;
    t -= c->sec[s].ini;
    if (L <= 0 || t >= L) return b;
    if (t <= 0) return a;
    return a + (b - a) * t / L;
}

int esc_semi_grado(const esc_cancion *c, int t, int g)
{
    uint8_t e[7];
    esc_escala_local(c, esc_acorde_en(c, t)->ac, e);
    return semi_de(e, g);
}

static void poner_notas(esc_cancion *c, const esc_nota *nt, int n, int desde, int dg, int *nfrase)
{
    int i;
    for (i = 0; i < n && c->nmel < ESC_MAXMEL; i++) {
        c->mel[c->nmel] = nt[i];
        c->mel[c->nmel].ini = (int16_t)(nt[i].ini + desde);
        c->mel[c->nmel].g = (int8_t)(nt[i].g + dg);
        c->mel[c->nmel].orn = 0;
        c->mel[c->nmel].frase = (uint8_t)*nfrase;
        c->nmel++;
    }
    (*nfrase)++;
}

static void ordenar(esc_nota *v, int n)
{
    int i, j;
    for (i = 1; i < n; i++) {
        esc_nota a = v[i];
        j = i - 1;
        while (j >= 0 && v[j].ini > a.ini) { v[j + 1] = v[j]; j--; }
        v[j + 1] = a;
    }
}

/* Reajusta la melodía ya colocada a los acordes reales de la canción (pedales, cadencia final, zonas, la nota de
 * la respuesta que cae en la sección siguiente): §7.6 aplicado a la canción. Y deja la voz monofónica. */
static void reajustar_melodia(esc_cancion *c)
{
    int i, j;
    ordenar(c->mel, c->nmel);
    /* monofonía: cada nota termina, como tarde, donde empieza la siguiente */
    for (i = 0, j = 0; i < c->nmel; i++) {
        if (j > 0 && c->mel[j - 1].ini + c->mel[j - 1].dur > c->mel[i].ini) {
            int d = c->mel[i].ini - c->mel[j - 1].ini;
            if (d <= 0) continue;
            c->mel[j - 1].dur = (uint8_t)d;
        }
        c->mel[j++] = c->mel[i];
    }
    c->nmel = j;
    /* cada nota, contra el acorde real: la misma si vale; si no, un grado o dos arriba o abajo; si atraviesa un
     * cambio de acorde sin ser nota común, se intenta otra y, si no hay, se corta en el cambio */
    for (i = 0; i < c->nmel; i++) {
        esc_nota *a = &c->mel[i];
        const esc_nota *p = 0, *p2 = 0, *sig = i + 1 < c->nmel ? &c->mel[i + 1] : 0;
        const esc_evento_acorde *ea = esc_acorde_en(c, a->ini);
        esc_acorde ac = ea->ac, acf;
        uint8_t e[7], ef[7];
        int ok = 0, d, pasada;
        static const int DESP[7] = {0, -1, 1, -2, 2, 7, -7};   /* la octava, solo si no hay otra */
        for (j = i - 1; j >= 0 && !p; j--) if (c->mel[j].dur) p = &c->mel[j];
        for (; j >= 0 && !p2; j--) if (c->mel[j].dur) p2 = &c->mel[j];
        if (p && p->ini + p->dur + 8 < a->ini) p = p2 = 0;      /* tras un silencio largo, sin reglas de intervalo */
        esc_escala_local(c, ac, e);
        if (a->liga) {                                   /* la ligadura solo vale si la nota sigue igual */
            if (p && p->g == a->g && semi_de(e, a->g) == p->semi && es_tono(c, ac, a->g) &&
                esc_acorde_en(c, a->ini + a->dur - 1) == ea) {
                a->semi = p->semi;                       /* la ligadura suena como la nota que continúa */
                continue;
            }
            a->liga = 0;
            c->info.notas_ajustadas++;
        }
        for (pasada = 0; pasada < 2 && !ok; pasada++) {
            int fin = ea->ini + ea->dur;
            if (pasada == 1) {                           /* cortar en el cambio de acorde */
                if (a->ini + a->dur <= fin || fin - a->ini < 2) break;
                a->dur = (uint8_t)(fin - a->ini);
            }
            acf = esc_acorde_en(c, a->ini + a->dur - 1)->ac;
            esc_escala_local(c, acf, ef);
            for (d = 0; d < 7 && !ok; d++) {
                int g = a->g + DESP[d], s = semi_de(e, g);
                if ((int)c->tonica + s < MIDI_LO || (int)c->tonica + s > MIDI_HI) continue;
                if ((fuerte(a->ini) || larga(a->dur)) && !es_tono(c, ac, g) && !es_color(c, ac, g)) continue;
                if (!mismo_acorde(ac, acf) && (!es_tono(c, ac, g) || !es_tono(c, acf, g) || semi_de(ef, g) != s)) continue;
                if (es_sensible_v7(ac, s) &&                /* la sensible del V7, solo si sube a la tónica */
                    !(sig && sig->ini == a->ini + a->dur && sig->g == g + 1)) continue;
                if (p) {
                    int k = g - p->g, ds = s - p->semi;
                    if (absi(ds) == 6 || absi(ds) > 12 || absi(k) > 7 || absi(k) == 6 || (k == 0) != (ds == 0)) continue;
                    if (p2 && ds == 0 && p2->semi == p->semi && !p->liga) continue;   /* tres iguales, no */
                }
                if (d) c->info.notas_ajustadas++;
                a->g = (int8_t)g;
                a->semi = (int8_t)s;
                ok = 1;
            }
        }
        if (!ok) { a->dur = 0; c->info.notas_quitadas++; }
    }
    for (i = 0, j = 0; i < c->nmel; i++)
        if (c->mel[i].dur) c->mel[j++] = c->mel[i];
    c->nmel = j;
}

static int seccion_de(const esc_cancion *c, int t)
{
    int s, k = 0;
    for (s = 0; s < c->nsec; s++) if (c->sec[s].ini <= t) k = s;
    return k;
}
static int fin_seccion(const esc_cancion *c, int s) { return c->sec[s].ini + c->sec[s].compases * ESC_CB(c); }

/* Impulsos de escala (§7.14.5): 4-8 semicorcheas por grado conjunto, dentro de la escala local, que llevan a la
 * primera nota de la respuesta o a la entrada del estribillo. Nunca en dos frases seguidas. */
static void poner_escalas(est_rng *r, esc_cancion *c)
{
    float prob = c->estilo == EST_PULSO ? 0.2f : 0.08f;
    int nmel0 = c->nmel, i, ultima = -10, f, nf = 0;
    for (i = 0; i < nmel0; i++) if (c->mel[i].frase + 1 > nf) nf = c->mel[i].frase + 1;
    for (f = 0; f < nf; f++) {
        int objetivos[2], no = 0, ti, n, dir, j, pfin = -1, ok = 1, sem[8], ini0;
        const esc_nota *T;
        if (est_frand(r) >= prob || f == ultima + 1) continue;
        /* objetivos: la primera nota de la respuesta; la primera de la frase si empieza un estribillo */
        for (i = 0; i < nmel0; i++) {
            if (c->mel[i].frase != f) continue;
            if (c->mel[i].mitad == 1) { objetivos[no++] = i; break; }
        }
        for (i = 0; i < nmel0; i++) {
            if (c->mel[i].frase != f) continue;
            {
                int s = seccion_de(c, c->mel[i].ini);
                if (c->sec[s].tipo == SEC_ESTRIBILLO && c->mel[i].ini - c->sec[s].ini < 4 * ESC_CB(c) && no < 2) objetivos[no++] = i;
            }
            break;
        }
        if (!no) continue;
        ti = objetivos[est_irand(r, no)];
        T = &c->mel[ti];
        n = 4 + est_irand(r, 5);
        dir = est_frand(r) < 0.5f ? 1 : -1;                /* 1: baja desde arriba; -1: sube desde abajo */
        ini0 = T->ini - n;
        for (i = 0; i < c->nmel; i++)                      /* la nota anterior tiene que haber terminado */
            if (c->mel[i].ini < T->ini && c->mel[i].ini + c->mel[i].dur > ini0) ok = 0;
        if (!ok || ini0 < 0) continue;
        for (j = 0; j < n; j++) {
            int g = T->g + dir * (n - j);
            sem[j] = esc_semi_grado(c, ini0 + j, g);
            if ((int)c->tonica + sem[j] < MIDI_LO - 3 || (int)c->tonica + sem[j] > MIDI_HI) ok = 0;
            if (j > 0 && (absi(sem[j] - sem[j - 1]) < 1 || absi(sem[j] - sem[j - 1]) > 2)) ok = 0;
        }
        if (absi(T->semi - sem[n - 1]) < 1 || absi(T->semi - sem[n - 1]) > 2) ok = 0;
        if (!ok || c->nmel + n > ESC_MAXMEL) continue;
        (void)pfin;
        for (j = 0; j < n; j++) {
            esc_nota *a = &c->mel[c->nmel++];
            a->ini = (int16_t)(ini0 + j); a->dur = 1; a->g = (int8_t)(T->g + dir * (n - j)); a->semi = (int8_t)sem[j];
            a->liga = 0; a->mitad = T->mitad; a->orn = ORN_ESCALA; a->frase = (uint8_t)f;
        }
        marca(c, MAR_ESCALA, ini0);
        ultima = f;
    }
    ordenar(c->mel, c->nmel);
}

/* la nota de la melodía que suena en t (0 si ninguna) */
static const esc_nota *mel_en(const esc_cancion *c, int t)
{
    int i;
    for (i = c->nmel - 1; i >= 0; i--)
        if (c->mel[i].ini <= t) return c->mel[i].ini + c->mel[i].dur > t ? &c->mel[i] : 0;
    return 0;
}

static int choque(int a, int b)           /* segunda menor (o 7ª mayor) o tritono */
{
    int iv = mod12(a - b);
    return iv == 1 || iv == 11 || iv == 6;
}

/* Voz de imitación (§7.14.2): los estribillos, 1-2 compases después, a la octava, la 5ª o la 4ª por debajo,
 * ajustada a los acordes. Se corta (apagándose 1 compás) si en un tiempo fuerte choca con la melodía. */
static void poner_imitacion(esc_cancion *c)
{
    int s, d = c->imi_retraso * ESC_CB(c);
    for (s = 0; s < c->nsec; s++) {
        int fin, i, primera = 1, corte = -1, n0 = c->nimi;
        if (c->sec[s].tipo != SEC_ESTRIBILLO) continue;
        fin = fin_seccion(c, s);
        for (i = 0; i < c->nmel && c->nimi < ESC_MAXIMI; i++) {
            const esc_nota *m = &c->mel[i];
            int t = m->ini + d, g, ok = 0, dd, pasada, dur = m->dur;
            static const int DESP[3] = {0, -1, 1};
            const esc_evento_acorde *ea;
            if (m->ini < c->sec[s].ini || m->ini >= fin || (m->orn & ORN_ESCALA)) continue;
            if (t >= c->total) break;
            if (t + dur > c->total) dur = c->total - t;
            ea = esc_acorde_en(c, t);
            for (pasada = 0; pasada < 2 && !ok; pasada++) {
                esc_acorde ac = ea->ac, acf;
                if (pasada == 1) {
                    if (t + dur <= ea->ini + ea->dur) break;
                    dur = ea->ini + ea->dur - t;
                }
                acf = esc_acorde_en(c, t + dur - 1)->ac;
                for (dd = 0; dd < 3 && !ok; dd++) {
                    int sm, smf;
                    g = m->g + c->imi_grados + DESP[dd];
                    sm = esc_semi_grado(c, t, g);
                    smf = esc_semi_grado(c, t + dur - 1, g);
                    if ((fuerte(t) || larga(dur)) && !es_tono(c, ac, g)) continue;
                    if (!mismo_acorde(ac, acf) && (!es_tono(c, acf, g) || sm != smf)) continue;
                    if ((int)c->tonica + sm < 40 || (int)c->tonica + sm > 76) continue;
                    {
                        esc_nota *a = &c->imi[c->nimi++];
                        a->ini = (int16_t)t; a->dur = (uint8_t)dur; a->g = (int8_t)g; a->semi = (int8_t)sm;
                        a->liga = 0; a->mitad = m->mitad; a->orn = 0; a->frase = m->frase;
                    }
                    ok = 1;
                }
            }
            if (!ok) { c->info.imi_quitadas++; continue; }
            if (primera) { marca(c, MAR_IMITACION, t); primera = 0; }
        }
        /* choques en tiempo fuerte con la melodía */
        for (i = n0; i < c->nimi && corte < 0; i++) {
            const esc_nota *a = &c->imi[i];
            int b0 = ((a->ini + ft - 1) / ft) * ft, t;
            for (t = b0; t < a->ini + a->dur && corte < 0; t += ft) {
                const esc_nota *m = mel_en(c, t);
                if (m && choque(m->semi, a->semi)) corte = t - t % ESC_CB(c);
            }
        }
        if (corte >= 0) {
            int j = n0;
            for (i = n0; i < c->nimi; i++) {
                esc_nota *a = &c->imi[i];
                if (a->ini >= corte) continue;
                if (a->ini + a->dur > corte) a->dur = (uint8_t)(corte - a->ini);
                if (a->ini + a->dur > corte - ESC_CB(c)) a->orn |= ORN_FADE;
                c->imi[j++] = *a;
            }
            c->nimi = j;
            marca(c, MAR_IMI_CORTE, corte);
        }
    }
}

/* Contramelodía lenta (§7.14.3): en los estribillos, blancas y redondas en el registro del pad, por grado
 * conjunto, en movimiento contrario a la melodía, notas del acorde y retardos que resuelven bajando. */
static float media_mel(const esc_cancion *c, int t0, int t1, int *hay)
{
    int i, n = 0;
    float s = 0.0f;
    for (i = 0; i < c->nmel; i++) {
        const esc_nota *m = &c->mel[i];
        if (m->ini + m->dur <= t0 || m->ini >= t1) continue;
        s += (float)m->semi;
        n++;
    }
    *hay = n > 0;
    return n ? s / (float)n : 0.0f;
}

static int contra_choca(const esc_cancion *c, int t0, int t1, int semi)
{
    int t;
    const int q = m68 ? 2 : 4;                  /* 0.3.9: en 6/8, en cada corchea */
    for (t = ((t0 + q - 1) / q) * q; t < t1; t += q) {          /* en cada tiempo */
        const esc_nota *m = mel_en(c, t);
        if (m && (choque(m->semi, semi) || m->semi == semi)) return 1;
    }
    return 0;
}

static void poner_contra(est_rng *r, esc_cancion *c)
{
    int s;
    for (s = 0; s < c->nsec; s++) {
        int t, fin, pg = -100, ps = 0, primera = 1, hay_prev = 0;
        float prev_media = 0.0f;
        if (c->sec[s].tipo != SEC_ESTRIBILLO) continue;
        fin = fin_seccion(c, s);
        t = c->sec[s].ini;
        while (t < fin && c->ncm < ESC_MAXCM - 2) {
            const esc_evento_acorde *ea = esc_acorde_en(c, t);
            int slot = c->estilo == EST_ETEREO ? ESC_CB(c) : (est_frand(r) < 0.5f ? 8 : ESC_CB(c)), end = t + slot, len, g;
            int hay;
            float w[NG], med;
            if (end > ea->ini + ea->dur) end = ea->ini + ea->dur;
            if (end > fin) end = fin;
            len = end - t;
            med = media_mel(c, t, end, &hay);
            /* retardo: la nota anterior, que no es del acorde nuevo, se queda y resuelve un grado abajo */
            if (pg > -100 && t == ea->ini && len >= 8 && est_frand(r) < 0.5f) {
                int sv = esc_semi_grado(c, t, pg), sr = esc_semi_grado(c, t, pg - 1);
                if (sv == ps && !es_tono(c, ea->ac, pg) && es_tono(c, ea->ac, pg - 1) && absi(sv - sr) <= 2 &&
                    (int)c->tonica + sr >= 50 &&
                    !contra_choca(c, t, t + len / 2, sv) && !contra_choca(c, t + len / 2, end, sr)) {
                    esc_nota *a = &c->cm[c->ncm++];
                    a->ini = (int16_t)t; a->dur = (uint8_t)(len / 2); a->g = (int8_t)pg; a->semi = (int8_t)sv;
                    a->liga = 0; a->mitad = 0; a->orn = ORN_RETARDO; a->frase = 0;
                    a = &c->cm[c->ncm++];
                    a->ini = (int16_t)(t + len / 2); a->dur = (uint8_t)(len - len / 2); a->g = (int8_t)(pg - 1);
                    a->semi = (int8_t)sr; a->liga = 0; a->mitad = 0; a->orn = 0; a->frase = 0;
                    pg = pg - 1; ps = sr;
                    if (hay) { prev_media = med; hay_prev = 1; }
                    t = end;
                    continue;
                }
            }
            for (g = 0; g < NG; g++) {
                int gg = g + GMIN - 7, sm = esc_semi_grado(c, t, gg), k;
                float x = 1.0f;
                w[g] = 0.0f;
                if ((int)c->tonica + sm < 50 || (int)c->tonica + sm > 67) continue;
                if (!es_tono(c, ea->ac, gg)) continue;
                if (contra_choca(c, t, end, sm)) continue;
                if (pg > -100) {
                    k = gg - pg;
                    if (absi(k) > 3 || absi(sm - ps) == 6) continue;
                    x = absi(k) == 0 ? 0.5f : absi(k) == 1 ? 1.0f : absi(k) == 2 ? 0.15f : 0.03f;
                    if (hay && hay_prev && k != 0) {            /* movimiento contrario a la melodía */
                        int md = signo((int)(med - prev_media));
                        if (md != 0) x *= signo(k) == -md ? 3.0f : 0.5f;
                    }
                } else {
                    x = exp_aprox(-0.3f * absf((float)((int)c->tonica + sm - 60)));
                }
                w[g] = x;
            }
            g = est_pick(r, w, NG);
            if (g >= 0) {
                int gg = g + GMIN - 7, sm = esc_semi_grado(c, t, gg);
                if (c->ncm > 0 && gg == pg && sm == ps && c->cm[c->ncm - 1].ini + c->cm[c->ncm - 1].dur == t &&
                    !(c->cm[c->ncm - 1].orn & ORN_RETARDO) && c->cm[c->ncm - 1].dur + len <= 4 * ESC_CB(c)) {
                    c->cm[c->ncm - 1].dur = (uint8_t)(c->cm[c->ncm - 1].dur + len);   /* nota común: se mantiene */
                } else {
                    esc_nota *a = &c->cm[c->ncm++];
                    a->ini = (int16_t)t; a->dur = (uint8_t)len; a->g = (int8_t)gg; a->semi = (int8_t)sm;
                    a->liga = 0; a->mitad = 0; a->orn = 0; a->frase = 0;
                }
                if (primera) { marca(c, MAR_CONTRA, t); primera = 0; }
                pg = gg; ps = sm;
            } else {
                pg = -100;                                  /* silencio en este trozo */
            }
            if (hay) { prev_media = med; hay_prev = 1; }
            t = end;
        }
    }
}

/* Bajo (§6.5.3): raíz, o la 3ª del acorde cuando hace una línea por grado (sobre todo bajando); pedales; lamento */
static void poner_bajo(est_rng *r, esc_cancion *c)
{
    int i, pb = -1, sec_prev = -1;
    for (i = 0; i < c->nacs; i++) {
        esc_evento_acorde *e = &c->acs[i];
        const esc_tipo_acorde *t = &ESC_VOCAB[e->ac.id];
        int s = seccion_de(c, e->ini), raiz = mod12(t->raiz + e->ac.trans), ter, dr, dt;
        float p;
        if (e->pedal) {
            e->bajo = (int8_t)mod12((e->pedal == PEDAL_DOMINANTE ? 7 : 0) + e->ac.trans);
            e->inv = 0;
            pb = e->bajo;
            sec_prev = s;
            continue;
        }
        if (e->inv == 1) { pb = e->bajo; sec_prev = s; continue; }   /* lamento: ya puesto */
        if (e->ac.color == COL_SUS2 || e->ac.color == COL_SUS4 || pb < 0 || s != sec_prev ||
            c->sec[s].tipo == SEC_FINAL || c->sec[s].tipo == SEC_INICIO) {
            pb = raiz; sec_prev = s; continue;
        }
        ter = mod12(raiz + (t->mayor ? 4 : 3));
        dr = mod12(raiz - pb); if (dr > 6) dr -= 12;
        dt = mod12(ter - pb); if (dt > 6) dt -= 12;
        if (dt < 0 && dt >= -2) p = 0.55f;                  /* la 3ª hace un paso bajando */
        else if (absi(dt) >= 1 && absi(dt) <= 2) p = 0.3f;
        else p = 0.05f;
        if (absi(dr) >= 1 && absi(dr) <= 2) p *= 0.5f;      /* si la raíz ya va por grado, mejor la raíz */
        if (tiene(e->ac.id, FUN_CASA)) p *= 0.5f;
        if (est_frand(r) < p) { e->inv = 1; e->bajo = (int8_t)ter; }
        pb = e->bajo;
        sec_prev = s;
    }
}

/* Retardos del pad (§6.5.4): en el cambio de acorde, la 4ª (o la 9ª) que venía del acorde anterior se queda y
 * resuelve por grado a la 3ª (o a la 8ª) uno o dos tiempos después. No si choca con la melodía. */
static void poner_retardos(est_rng *r, esc_cancion *c)
{
    int i;
    for (i = 1; i < c->nacs; i++) {
        esc_evento_acorde *e = &c->acs[i], *a = &c->acs[i - 1];
        int raiz = ESC_VOCAB[e->ac.id].raiz + e->ac.trans, tipo = RET_NO, sus, res, rd, t, ok = 1;
        if (est_frand(r) >= 0.3f) continue;
        if (e->ac.color != COL_SUS2 && e->ac.color != COL_SUS4 && pc_en_acorde(a->ac, raiz + 5) && e->inv != 1)
            tipo = RET_43;
        else if (pc_en_acorde(a->ac, raiz + 2) && !pc_en_acorde(e->ac, raiz + 2))
            tipo = RET_98;
        if (tipo == RET_NO) continue;
        sus = mod12(raiz + (tipo == RET_43 ? 5 : 2));
        res = tipo == RET_43 ? mod12(raiz + (ESC_VOCAB[e->ac.id].mayor ? 4 : 3)) : mod12(raiz);
        rd = c->estilo == EST_ETEREO ? 8 : 4;
        if (rd > e->dur / 2) rd = e->dur / 2;
        if (rd < 4) continue;
        for (t = e->ini; t < e->ini + rd; t++) {
            const esc_nota *m = mel_en(c, t);
            if (m && (mod12(m->semi) == res || choque(m->semi, sus))) ok = 0;
        }
        if (!ok) { c->info.retardos_saltados++; continue; }
        e->retardo = (uint8_t)tipo;
        e->ret_dur = (uint8_t)rd;
        marca(c, MAR_RETARDO, e->ini);
    }
}

/* paleta de la canción (§6.5.1): un subconjunto del vocabulario del modo, con Casa, alguna Sombra, alguna Luz
 * (no solo bVII) y algún Empuje */
static uint32_t gen_paleta(est_rng *r, int modo, uint32_t excluir)
{
    int intento, i;
    for (intento = 0; intento < 100; intento++) {
        uint32_t p = 0;
        int sombra = 0, luz = 0, empuje = 0, n = 0;
        for (i = 0; i < A_N; i++) {
            if (PESO_VOCAB[i][col_modo(modo)] <= 0.0f || (excluir & (1u << i))) continue;
            /* Casa y el acorde que da el color del modo (IV en dórico, bII en frigio, bVII en mixolidio) siempre */
            int propio = (modo == EST_DORICO && i == A_IV) || (modo == EST_FRIGIO && i == A_bII) ||
                         (modo == EST_MIXOLIDIO && i == A_bVIIM);
            if (tiene(i, FUN_CASA) || propio || est_frand(r) < 0.6f) {
                p |= 1u << i;
                n++;
                sombra += tiene(i, FUN_SOMBRA);
                luz += tiene(i, FUN_LUZ) && !tiene(i, FUN_EMPUJE);
                empuje += tiene(i, FUN_EMPUJE);
            }
        }
        if (sombra && luz && empuje && n >= 4) return p;
    }
    return 0xFFFFFu & ~excluir;
}

/* ESTELA 0.2.22: la tónica que tendrá la canción de esta semilla, sin generarla (los dos primeros sorteos de
 * esc_generar: el modo y la tónica; si cambian allí, aquí también) */
int esc_tonica_de(uint32_t semilla)
{
    static const float PESO_MODO[5] = {0.45f, 0.25f, 0.10f, 0.10f, 0.10f};
    est_rng r;
    est_rng_init(&r, semilla, 0);
    (void)est_pick(&r, PESO_MODO, 5);
    return est_irand(&r, 12);
}

void esc_generar(uint32_t semilla, int perfil, int inversion, esc_cancion *c)
{
    est_rng r, r2, r3;
    /* 0.3.0: el perfil: el estilo (con los nuevos), la variedad y qué novedades del v2 lleva (flujo 12) */
    const int estx = ESC_PERFIL_ESTX(perfil), variedad = ESC_PERFIL_VAR(perfil), estilo = ESC_ESTX_BASE(estx);
    const int v2 = estx >= ESTX_HIPNOTICO || variedad != VAR_CLASICO;
    const int car = estx >= ESTX_HIPNOTICO ? estx - 1 : CAR_NO;
    int nov_forma = 0, dg_tema = 0, ultima_estrofa = -1, nov = 0, guino;
    const int fase2 = (perfil & ESC_FASE2) && variedad != VAR_CLASICO;
    static const float PESO_MODO[5] = {0.45f, 0.25f, 0.10f, 0.10f, 0.10f};
    static const uint8_t MODO_DE[5] = {EST_EOLICO, EST_DORICO, EST_FRIGIO, EST_JONICO, EST_MIXOLIDIO};
    int i, s, t, sorpresas = 0, centroA, centroB, comp[SEC_N], pedal_inicio, pedal_puente, pedal_final;
    int ultimo_estribillo = -1, vez_estrofa = 0, inicio_solo_primero, nfrase = 0, hay_puente = 0, lamento;
    esc_frase var;

    for (i = 0; i < (int)sizeof *c; i++) ((uint8_t *)c)[i] = 0;
    est_rng_init(&r, semilla, 0);
    est_rng_init(&r2, semilla, 12);
    est_rng_init(&r3, semilla, 14);             /* 0.3.4: la fase 2, su propio flujo (lo de antes no cambia) */
    c->semilla = semilla;
    c->estilo = (uint8_t)estilo;
    c->perfil = (uint8_t)((estx & 7) | variedad << 4 | (fase2 ? ESC_FASE2 : 0));
    c->fase2 = (uint8_t)fase2;
    c->caracter = (uint8_t)car;
    c->gen = (uint8_t)(v2 ? 2 : 1);
    mc.on = v2 && esc_mel3 && variedad != VAR_CLASICO;   /* 0.4.7 (Clásico no cambia): el carácter melódico (su propio flujo, el 22) */
    if (mc.on) {
        est_rng r6;
        const int puls = estilo == EST_PULSO, av = variedad == VAR_AVENTURERO;
        static const float ALT[2][3] = {{0.50f, 0.25f, 0.25f}, {0.30f, 0.35f, 0.35f}};
        static const float RIT_E[2][4] = {{0.35f, 0.25f, 0.15f, 0.25f}, {0.20f, 0.25f, 0.20f, 0.35f}};
        static const float RIT_P[2][4] = {{0.40f, 0.20f, 0.40f, 0.00f}, {0.25f, 0.20f, 0.55f, 0.00f}};
        static const float AMB[3] = {0.25f, 0.50f, 0.25f};
        static const float INI[4] = {0.40f, 0.20f, 0.20f, 0.20f};
        static const int8_t INI_G[4] = {-1, 0, 2, 4};       /* la primera nota: libre, tónica, 3ª, 5ª */
        static const float RESP[4] = {0.40f, 0.20f, 0.20f, 0.20f};
        static const int8_t RESP_G[4] = {4, 1, 3, 5};       /* la pregunta para en: 5º, 2º, 4º, 6º */
        est_rng_init(&r6, semilla, 22);
        mc.alt = est_pick(&r6, ALT[av], 3);
        mc.rit = est_pick(&r6, puls ? RIT_P[av] : RIT_E[av], 4);
        mc.amb = est_pick(&r6, AMB, 3);
        mc.ini = INI_G[est_pick(&r6, INI, 4)];
        mc.resp = RESP_G[est_pick(&r6, RESP, 4)];
        c->melcar = (uint8_t)(1 + mc.alt + 3 * mc.rit);   /* 1..12: para el simulador y la pantalla */
    }
    if (v2) {
        /* presupuesto de sorpresa (ESTUDIO_generador_v2.md): MEDIO, ninguna o una novedad; AVENTURERO, una o dos.
         * El estilo no cuenta: es el marco. El Cántico lleva siempre el tema que vuelve (es lo suyo). */
        const float x = est_frand(&r2), y = est_frand(&r2);
        const int n = variedad == VAR_MEDIO ? x < 0.6f : variedad == VAR_AVENTURERO ? 1 + (x < 0.5f) : 0;
        c->tema = (uint8_t)(n == 2 || (n == 1 && y < 0.5f) || car == CAR_CANTICO);
        nov_forma = n == 2 || (n == 1 && y >= 0.5f);
        nov = n;
        {
            static const int8_t DG[3] = {2, 3, -2};    /* el desarrollo del puente: una 3ª o una 4ª arriba, o una 3ª abajo */
            dg_tema = DG[est_irand(&r2, 3)];
        }
    }
    c->inversion = (uint8_t)inversion;
    c->modo = MODO_DE[est_pick(&r, PESO_MODO, 5)];
    c->menor = (uint8_t)modo_menor(c->modo);
    c->tonica_pc = (uint8_t)est_irand(&r, 12);
    c->tonica = (uint8_t)(55 + (c->tonica_pc + 5) % 12);   /* 55..66 */
    c->bpm = (uint8_t)(estilo == EST_PULSO ? 90 + est_irand(&r, 21) : 60 + est_irand(&r, 13));
    c->forma = (uint8_t)est_pick(&r, PESO_FORMA, NFORMAS);
    if (v2) {                                   /* 0.3.0: el tempo de los estilos nuevos; las formas nuevas */
        const float x = est_frand(&r2);
        static const float P_CRECE[4] = {0.5f, 0.7f, 0.4f, 0.3f};   /* por carácter: la que crece o el arco */
        if (car == CAR_HIPNOTICO) c->bpm = (uint8_t)(96 + est_irand(&r2, 21));
        else if (car == CAR_DERIVA) c->bpm = (uint8_t)(54 + est_irand(&r2, 9));
        else if (car == CAR_CANTICO) c->bpm = (uint8_t)(66 + est_irand(&r2, 15));
        if (nov_forma) c->forma = (uint8_t)(x < P_CRECE[car] ? FORMA_CRECE : FORMA_ARCO);
        c->crece = (uint8_t)(c->forma == FORMA_CRECE);
    }
    c->suite_mov = esc_suite.mov;               /* 0.4.0 (estudio): la suite; las tiradas de arriba no cambian */
    c->suite_n = esc_suite.nmov;
    if (esc_suite.nmov) {
        c->tonica_pc = esc_suite.tonica_pc;
        c->tonica = (uint8_t)(55 + (c->tonica_pc + 5) % 12);
        c->modo = esc_suite.modo;
        c->menor = (uint8_t)modo_menor(c->modo);
        c->cumbre = esc_suite.cumbre;
        c->bpm = (uint8_t)(esc_suite.cumbre == 2 ? esc_suite.bpm * 5 / 3 : esc_suite.cumbre ? esc_suite.bpm * 3 / 2 : esc_suite.bpm);
        if (c->bpm > 120) c->bpm = 120;
        if (car == CAR_DERIVA) c->bpm = (uint8_t)(esc_suite.bpm - 6);   /* la Deriva, algo más lenta */
    }
    {                                           /* 0.3.9: el compás, con su propio flujo (16): lo demás no cambia.
                                                 * Las Etéreas lentas (hasta 72 bpm), 3/4 (flota, sin sonar a vals);
                                                 * Pulso e Hipnótico, 6/8 (dos pulsos de tres corcheas: rueda) */
        est_rng r4;
        float x;
        est_rng_init(&r4, semilla, 16);
        x = est_frand(&r4);
        cb = 16, m68 = 0;
        if ((perfil & ESC_COMPAS) && fase2 && x < 0.3f) {
            if (estilo == EST_PULSO) cb = 12, m68 = 1;
            else if (c->bpm <= 72) cb = 12;
        }
        if (esc_suite.cumbre) cb = 16, m68 = 0;    /* 0.4.0 (estudio): la cumbre, en 4/4 */
        if (esc_compas_forzado == 12 || esc_compas_forzado == 16) cb = esc_compas_forzado, m68 = 0;
        if (esc_compas_forzado == 68 || esc_compas_forzado == 128) cb = 12, m68 = 1;
        /* 0.3.12 (Carlos: "12/8 si lo podriamos poner"): parte de las canciones en 6/8 van en 12/8, el 6/8 con la
         * armonía el doble de lenta y el bombo una vez por compás de 6/8. Solo las de la 0.3.10 en adelante (bit
         * ESC_POLI): las de antes no cambian. La tirada va después de la del compás: lo demás no cambia */
        {
            const float y = est_frand(&r4);
            c->doce = (uint8_t)(m68 && fase2 && (perfil & ESC_POLI) && y < 0.4f && !esc_compas_forzado);
        }
        if (esc_compas_forzado == 128) c->doce = 1;
        ft = m68 ? 6 : cb == 12 ? 12 : 8;
        tp = m68 ? 6 : 4;
        DUR_E_V[0] = (uint8_t)cb;
        DUR_P_V[0] = (uint8_t)(m68 ? 12 : 8);
        c->cb = (uint8_t)cb;
        c->metro = (uint8_t)(m68 ? METRO_68 : cb == 12 ? METRO_34 : METRO_44);
        if (fase2 && (perfil & ESC_COMPAS))
            c->perfil |= ESC_COMPAS;
        if (fase2 && (perfil & ESC_POLI))       /* 0.3.10 */
            c->perfil |= ESC_POLI;
    }
    for (s = 0; FORMAS[c->forma][s] != 255; s++) hay_puente |= FORMAS[c->forma][s] == SEC_PUENTE;

    /* color de la canción (§6.5): paleta, velocidad armónica, lamento, V7, cambio de zona */
    /* canción sobre pedal (§6.6, valor de partida: Etéreo 0,35, Pulso 0,25): la tónica suena en el bajo toda la
     * canción y los acordes se montan encima (sin los que chocan con ella) */
    c->pedal_cancion = (uint8_t)(est_frand(&r) < (estilo == EST_ETEREO ? 0.35f : 0.25f));
    if (car == CAR_HIPNOTICO || car == CAR_DERIVA)   /* 0.3.0: más canciones sobre pedal: pocos cambios */
        c->pedal_cancion = (uint8_t)(est_frand(&r2) < 0.55f);
    c->paleta = gen_paleta(&r, c->modo, c->pedal_cancion ? excluir_pedal(0, c->modo) : 0u);
    {
        static const float VE[3] = {0.40f, 0.45f, 0.15f}, VP[3] = {0.15f, 0.45f, 0.40f};
        c->vel_arm = (uint8_t)est_pick(&r, estilo == EST_ETEREO ? VE : VP, 3);
        if (car == CAR_HIPNOTICO || car == CAR_DERIVA)
            c->vel_arm = VEL_LENTA;
    }
    lamento = c->menor && est_frand(&r) < 0.15f;
    c->v7 = (uint8_t)(est_frand(&r) < 0.2f);
    if (car == CAR_CANTICO && est_frand(&r2) < 0.25f)  /* 0.3.0: el Cántico, más cadencias con V7 */
        c->v7 = 1;
    if (est_frand(&r) < 0.2f) {
        if (c->menor && hay_puente && est_frand(&r) < 0.5f) c->zona = ZONA_RELATIVO;
        else c->zona = ZONA_TONO;
    }
    if (fase2) {
        /* 0.3.4 (fase 2): una modulación preparada, si queda presupuesto de sorpresa (MEDIO, una novedad en total;
         * AVENTURERO, dos). Como mucho una por canción: sustituye al cambio de zona del v1. Un tono arriba en el
         * último estribillo (y el final); o el puente en la dominante, o en el relativo mayor (si es menor). Sobre
         * un pedal de toda la canción, solo el tono arriba (la dominante y el relativo chocarían con el pedal). */
        const int tope = variedad == VAR_AVENTURERO ? 2 : 1;
        const float x = est_frand(&r3), y = est_frand(&r3);
        if (nov < tope && x < 0.5f) {
            c->modula = 1;
            if (!hay_puente || c->pedal_cancion || y < 0.45f) c->zona = ZONA_TONO;
            else if (c->menor && y < 0.72f) c->zona = ZONA_RELATIVO;
            else c->zona = ZONA_DOMINANTE;
        }
        /* el tempo que respira (no cuenta como novedad: no se nota como cambio sino como vida): sube hacia el
         * clímax y se relaja en el final, 1,5-3 bpm. El Hipnótico, menos veces (su secuencia es una máquina) */
        {
            const float p = (variedad == VAR_AVENTURERO ? 0.7f : 0.5f) * (car == CAR_HIPNOTICO ? 0.5f : 1.0f);
            c->respira = (uint8_t)(est_frand(&r3) < p);
            c->info.resp_amp = c->respira ? 15 + est_irand(&r3, 16) : 0;
        }
    }
    if (c->pedal_cancion) {                  /* sobre el pedal: sin lamento (el bajo no se mueve), sin V7, sin relativo */
        lamento = 0;
        c->v7 = 0;
        if (c->zona == ZONA_RELATIVO || c->zona == ZONA_DOMINANTE) c->zona = ZONA_TONO;
    }

    /* bucles de acordes de cada sección (se repiten igual cada vez que vuelve la sección) */
    if (!(lamento && gen_lamento(&r, c, &c->bucle[0])))
        gen_bucle(&r, c, c->modo, c->paleta, SEC_ESTROFA, &sorpresas, &c->bucle[0]);
    gen_bucle(&r, c, c->modo, c->paleta, SEC_ESTRIBILLO, &sorpresas, &c->bucle[1]);
    if (c->zona == ZONA_RELATIVO) {             /* puente en el relativo mayor: el bucle, en jónico sobre bIII */
        gen_bucle(&r, c, EST_JONICO, 0xFFFFFu, SEC_PUENTE, &sorpresas, &c->bucle[2]);
        for (i = 0; i < c->bucle[2].n; i++) c->bucle[2].ac[i].trans = 3;
    } else if (c->zona == ZONA_DOMINANTE) {     /* 0.3.4: puente en la tonalidad de la dominante: su bucle, una 5ª arriba */
        gen_bucle(&r, c, c->modo, c->paleta, SEC_PUENTE, &sorpresas, &c->bucle[2]);
        for (i = 0; i < c->bucle[2].n; i++) c->bucle[2].ac[i].trans = 7;
    } else {
        gen_bucle(&r, c, c->modo, c->paleta, SEC_PUENTE, &sorpresas, &c->bucle[2]);
    }
    c->info.sorpresas = sorpresas;
    /* V7: el último acorde del bucle, si es v, V o bVII y lleva a Casa, pasa a V7 */
    if (c->v7) {
        int hecho = 0, k;
        for (k = 0; k < 2; k++) {
            esc_bucle *b = &c->bucle[k];
            int u = b->ac[b->n - 1].id, pen = b->ac[b->n - 2 >= 0 ? b->n - 2 : 0].id;
            if (b->lamento || !tiene(b->ac[0].id, FUN_CASA)) continue;
            if (!(u == A_v || u == A_V || u == A_bVII || u == A_VM || u == A_bVIIM || u == A_vM)) continue;
            if (ESC_VOCAB[pen].raiz == 7) continue;
            b->ac[b->n - 1] = acorde(c->menor ? A_V : A_VM, COL_SEPT, c->modo, 0);
            hecho = 1;
        }
        c->v7 = (uint8_t)hecho;
    }
    if (car == CAR_DERIVA || c->doce)           /* 0.3.0: la Deriva, acordes el doble de largos (8 o 16 compases); 0.3.12, el 12/8 */
        for (i = 0; i < 3; i++) {
            esc_bucle *b = &c->bucle[i];
            int k;
            for (k = 0; k < b->n; k++) b->compases[k] = (uint8_t)(b->compases[k] * 2);
            b->total = (uint8_t)(b->total * 2);
        }

    /* compases por sección; pedales (más en Etéreo, §6.5.3) */
    comp[SEC_INICIO] = est_frand(&r) < 0.5f ? 8 : 16;
    comp[SEC_ESTROFA] = est_frand(&r) < (estilo == EST_ETEREO ? 0.6f : 0.5f) ? 16 : 8;
    comp[SEC_ESTRIBILLO] = est_frand(&r) < (estilo == EST_ETEREO ? 0.6f : 0.5f) ? 16 : 8;
    comp[SEC_PUENTE] = 8;
    comp[SEC_FINAL] = est_frand(&r) < 0.5f ? 8 : 16;
    if (car == CAR_HIPNOTICO || car == CAR_DERIVA)   /* 0.3.0: secciones largas */
        comp[SEC_ESTROFA] = comp[SEC_ESTRIBILLO] = 16;
    pedal_inicio = est_frand(&r) < (estilo == EST_ETEREO ? 0.7f : 0.5f);
    pedal_puente = est_frand(&r) < (estilo == EST_ETEREO ? 0.5f : 0.3f);
    if (pedal_puente && est_frand(&r) < 0.4f) pedal_puente = PEDAL_DOMINANTE;
    pedal_final = est_frand(&r) < (estilo == EST_ETEREO ? 0.8f : 0.6f);
    if (c->pedal_cancion) {
        int k, choca = 0;
        pedal_inicio = pedal_final = 1;
        /* el puente, sobre la dominante si ninguno de sus acordes choca con ella; si no, sobre la tónica */
        for (k = 0; k < c->bucle[2].n; k++)
            if (excluir_pedal(7, c->modo) & (1u << c->bucle[2].ac[k].id)) choca = 1;
        pedal_puente = choca ? PEDAL_TONICA : (est_frand(&r) < 0.5f ? PEDAL_DOMINANTE : PEDAL_TONICA);
    }
    inicio_solo_primero = !pedal_inicio;

    /* melodías: A (estrofa), B (estribillo, distinta de A), C (puente) */
    centroA = 2 + est_irand(&r, 3);
    centroB = centroA + 2 + est_irand(&r, 3);
    gen_frase(&r, c, &c->bucle[0], 0, centroA, 0, &c->per[0]);
    gen_frase(&r, c, &c->bucle[1], 1, centroB, &c->per[0], &c->per[1]);
    {
        float x = est_frand(&r);
        c->puente_mel = (uint8_t)(x < 0.4f ? PUENTE_SIN : x < 0.7f ? PUENTE_FRAG_A : PUENTE_C);
        if (car == CAR_HIPNOTICO) c->puente_mel = PUENTE_SIN;       /* 0.3.0: el puente, solo la secuencia */
        else if (car == CAR_DERIVA) c->puente_mel = PUENTE_FRAG_A;
        else if (car == CAR_CANTICO && est_frand(&r2) < 0.6f) c->puente_mel = PUENTE_C;
    }
    if (c->puente_mel == PUENTE_C)
        gen_frase(&r, c, &c->bucle[2], 2, c->zona == ZONA_RELATIVO ? centroA - 1 : c->zona == ZONA_DOMINANTE ? centroA - 3 : centroA + 1,
                  &c->per[0], &c->per[2]);
    c->final_mel = (uint8_t)(est_frand(&r) < 0.5f);
    c->estribillo_largo = (uint8_t)(est_frand(&r) < 0.5f);
    c->info.distancia_ab_x100 = (int)(100.0f * distancia_frases(&c->per[0], &c->per[1]));
    for (i = 0; i < 3; i++) {
        c->info.salto_4a_ok[i] = salto_4a_compensado(&c->per[i]);
        c->info.puntillo_ok[i] = hay_puntillo(&c->per[i]);
    }
    c->info.gancho_ok = gancho(&c->per[1]);
    /* voces añadidas de los estribillos (§7.14.2-7.14.3) */
    c->imitacion = (uint8_t)(est_frand(&r) < 0.3f);
    c->imi_retraso = (uint8_t)(estilo == EST_ETEREO ? 2 : 1 + est_irand(&r, 2));
    {
        float x = est_frand(&r);
        c->imi_grados = (int8_t)(x < 0.5f ? -7 : x < 0.8f ? -4 : -3);
    }
    c->contra = (uint8_t)(est_frand(&r) < 0.4f);
    if (car == CAR_CANTICO) {                   /* 0.3.0: el Cántico, la melodía manda: más voces que le responden */
        if (est_frand(&r2) < 0.55f) c->imitacion = 1;
        if (est_frand(&r2) < 0.5f) c->contra = 1;
        c->estribillo_largo = 1;
    } else if (car == CAR_DERIVA || car == CAR_HIPNOTICO) {
        c->imitacion = 0;
        if (car == CAR_DERIVA) c->contra = 0;
    }
    c->motivo = MOT_LENTO;                      /* 0.3.11 (Carlos: "cuantas mas opciones mas rica sera la melodia"): cómo
                                                 * se desarrolla el tema en el puente; flujo propio (18), solo en las
                                                 * canciones de la 0.3.10 en adelante (bit ESC_POLI): las de antes no cambian */
    if (c->tema && (perfil & ESC_POLI) && fase2) {
        static const float WM[3][MOT_N] = {{0.35f, 0.25f, 0.10f, 0.30f},   /* Etéreo: lenta, invertida, recortada, otra voz */
                                           {0.20f, 0.20f, 0.35f, 0.25f},   /* Pulso e Hipnótico */
                                           {0.25f, 0.25f, 0.25f, 0.25f}};  /* Cántico */
        float w[MOT_N];
        est_rng r5;
        const int fila = car == CAR_CANTICO ? 2 : estilo == EST_ETEREO ? 0 : 1;
        for (i = 0; i < MOT_N; i++) w[i] = WM[fila][i];
        if (c->contra) w[MOT_VOZ] = 0.0f;       /* la otra voz es la de la contramelodía */
        est_rng_init(&r5, semilla, 18);
        c->motivo = (uint8_t)est_pick(&r5, w, MOT_N);
    }
    if (esc_motivo > 0 && esc_motivo <= MOT_N) c->motivo = (uint8_t)(esc_motivo - 1);   /* el simulador lo fuerza */
    guino = esc_suite.nmov && esc_suite.mov > 0 && esc_suite.cb0 == cb ? esc_suite.guino : 0;
    if (guino == 1) {                           /* 0.4.0 (estudio): el gancho del primer movimiento, en el puente */
        c->tema = 1;
        c->motivo = (uint8_t)(c->contra || (semilla & 1u) ? MOT_RECORTADO : MOT_VOZ);
    }

    /* secciones */
    for (s = 0; FORMAS[c->forma][s] != 255; s++) {
        c->sec[s].tipo = FORMAS[c->forma][s];
        c->sec[s].compases = (uint8_t)comp[c->sec[s].tipo];
        if (c->sec[s].tipo == SEC_ESTRIBILLO) ultimo_estribillo = s;
        if (c->sec[s].tipo == SEC_ESTROFA) ultima_estrofa = s;
    }
    c->nsec = (uint8_t)s;
    if (ultimo_estribillo >= 0 && est_frand(&r) < 0.5f) c->sec[ultimo_estribillo].variante = 1;
    if (c->zona == ZONA_TONO && ultimo_estribillo >= 0) {
        c->sec[ultimo_estribillo].zona = ZONA_TONO;
        if (ultimo_estribillo + 1 < c->nsec) c->sec[ultimo_estribillo + 1].zona = ZONA_TONO;   /* el final, también */
    }
    if (c->zona == ZONA_RELATIVO || c->zona == ZONA_DOMINANTE)
        for (s = 0; s < c->nsec; s++) if (c->sec[s].tipo == SEC_PUENTE) c->sec[s].zona = c->zona;
    if (c->respira) {                           /* 0.3.4: dónde acaba cada sección, sobre el tempo de la canción */
        const int A = c->info.resp_amp;
        for (s = 0; s < c->nsec; s++) {
            const int ts = c->sec[s].tipo;
            c->sec[s].resp = (int8_t)(ts == SEC_ESTROFA ? A * 3 / 10 : ts == SEC_ESTRIBILLO ? (s == ultimo_estribillo ? A : A * 6 / 10)
                                      : ts == SEC_PUENTE ? A * 2 / 10 : ts == SEC_FINAL ? -(A * 6 / 10) : 0);
        }
    }

    /* acordes */
    t = 0;
    for (s = 0; s < c->nsec; s++) {
        esc_seccion *sec = &c->sec[s];
        int fin = t + sec->compases * cb, tr = sec->zona == ZONA_TONO ? 2 : 0;
        sec->ini = (int16_t)t;
        if (sec->zona) marca(c, MAR_ZONA, t);
        if (sec->tipo == SEC_INICIO) {
            sec->pedal = (uint8_t)(pedal_inicio ? PEDAL_TONICA : PEDAL_NO);
            if (inicio_solo_primero) {
                poner_acorde(c, t, fin - t, c->bucle[0].ac[0], PEDAL_NO);
            } else {
                int u = t;
                while (u < fin) {
                    for (i = 0; i < c->bucle[0].n && u < fin; i++) {
                        esc_acorde a = c->bucle[0].ac[i];
                        if (a.color == COL_SEPT) a = acorde(c->menor ? A_v : A_vM, COL_NADA, c->modo, 0);
                        if (c->menor && a.id == A_V) a.id = A_v;   /* sobre el pedal, sin sensible */
                        poner_acorde(c, u, c->bucle[0].compases[i] * cb, a, PEDAL_TONICA);
                        u += c->bucle[0].compases[i] * cb;
                    }
                }
            }
        } else if (sec->tipo == SEC_FINAL) {
            float x = est_frand(&r);
            esc_acorde casa = acorde(c->menor ? A_i : A_I, x < 0.25f ? COL_SUS2 : x < 0.45f ? COL_ADD9 : COL_NADA,
                                     c->modo, tr);
            sec->pedal = (uint8_t)(pedal_final ? PEDAL_TONICA : PEDAL_NO);
            poner_acorde(c, t, fin - t, casa, sec->pedal);
        } else {
            const esc_bucle *b = &c->bucle[sec->tipo == SEC_ESTROFA ? 0 : sec->tipo == SEC_ESTRIBILLO ? 1 : 2];
            int u = t;
            sec->pedal = (uint8_t)(sec->tipo == SEC_PUENTE ? pedal_puente : c->pedal_cancion ? PEDAL_TONICA : PEDAL_NO);
            if (sec->pedal == PEDAL_DOMINANTE) marca(c, MAR_PEDAL_DOM, t);
            if (b->lamento) marca(c, MAR_LAMENTO, t);
            while (u < fin) {
                int ultima_vuelta = u + b->total * cb >= fin;
                for (i = 0; i < b->n && u < fin; i++) {
                    esc_acorde a = b->ac[i];
                    esc_evento_acorde *e;
                    /* el último estribillo puede cerrar con una cadencia: bVI-bVII (menor) o IV-V (mayor) */
                    if (sec->variante && ultima_vuelta && i >= b->n - (b->n >= 3 ? 2 : 1)) {
                        int j = i - (b->n - 2), cad[2];
                        cad[0] = c->menor ? A_bVI : A_IVM;
                        cad[1] = c->menor ? A_bVII : c->pedal_cancion ? A_bVIIM : A_VM;   /* sobre pedal, sin V */
                        if (b->n == 2) j = 1;
                        {
                            esc_acorde nuevo = acorde(cad[j], COL_NADA, a.modo, a.trans);
                            if (!mismo_acorde(nuevo, c->acs[c->nacs - 1].ac)) a = nuevo;
                        }
                    }
                    /* el V7 no lleva a otra zona: antes del cambio de zona, V sin 7ª */
                    if (a.color == COL_SEPT && ultima_vuelta && s + 1 < c->nsec && c->sec[s + 1].zona != sec->zona)
                        a.color = COL_NADA;
                    /* ni a una sección que no empiece en Casa */
                    if (a.color == COL_SEPT && ultima_vuelta && s + 1 < c->nsec) {
                        int ts = c->sec[s + 1].tipo, casa_sig = 1;
                        if (ts == SEC_ESTRIBILLO) casa_sig = tiene(c->bucle[1].ac[0].id, FUN_CASA);
                        if (ts == SEC_PUENTE) casa_sig = 0;
                        if (!casa_sig) a.color = COL_NADA;
                    }
                    a.trans = (uint8_t)(a.trans + tr);
                    e = poner_acorde(c, u, b->compases[i] * cb, a, sec->pedal);
                    if (a.color == COL_SEPT && !sec->pedal) marca(c, MAR_V7, u);
                    if (b->lamento && b->bajo[i] >= 0 && !(sec->variante && ultima_vuelta)) {
                        e->bajo = (int8_t)mod12(b->bajo[i] + a.trans);
                        e->inv = (uint8_t)(e->bajo == mod12(ESC_VOCAB[a.id].raiz + a.trans) ? 0 : 1);
                    }
                    u += b->compases[i] * cb;
                }
            }
        }
        t = fin;
    }
    c->total = (int16_t)t;
    poner_bajo(&r, c);

    /* melodía */
    for (s = 0; s < c->nsec; s++) {
        esc_seccion *sec = &c->sec[s];
        int nf = sec->compases / 8, f, dg = sec->zona == ZONA_RELATIVO ? -2 : sec->zona == ZONA_DOMINANTE ? -4 : 0;
        switch (sec->tipo) {
        case SEC_ESTROFA:
            for (f = 0; f < nf; f++) {
                const int primera = vez_estrofa == 0;
                if (vez_estrofa++ == 0) var = c->per[0];
                else variar_frase(&r, c, &c->bucle[0], &c->per[0], &var);
                /* 0.3.0: el tema vuelve: la última estrofa empieza como sonó la primera */
                if (c->tema && !primera && s == ultima_estrofa && f == 0) var = c->per[0];
                /* la melodía escasa: el Hipnótico la deja entrar tarde (nada en la primera estrofa, luego una frase
                 * de cada dos); la Deriva aparece y desaparece (la primera frase de cada sección) */
                if ((car == CAR_HIPNOTICO && (s == primera_estrofa_de(c) || f % 2 == 0)) || (car == CAR_DERIVA && f > 0))
                    continue;
                if (var.tipo == FRASE_SECUENCIA) marca(c, MAR_SECUENCIA, sec->ini + f * ESC_FRASE + ESC_MITAD);
                poner_notas(c, var.nt, var.n, sec->ini + f * ESC_FRASE, 0, &nfrase);
            }
            sec->frases = (uint8_t)nf;
            break;
        case SEC_ESTRIBILLO:
            for (f = 0; f < nf; f++) {
                if (car == CAR_DERIVA && f > 0)
                    continue;
                var = c->per[1];                      /* casi idéntico: solo la microvariación al tocar */
                if (s == ultimo_estribillo && f == nf - 1 && c->estribillo_largo) {
                    int d = var.nt[var.n - 1].dur * 2;
                    var.nt[var.n - 1].dur = (uint8_t)(d > 64 ? 64 : d);
                }
                if (var.tipo == FRASE_SECUENCIA) marca(c, MAR_SECUENCIA, sec->ini + f * ESC_FRASE + ESC_MITAD);
                if (var.gancho_rep) marca(c, MAR_GANCHO_REP, sec->ini + f * ESC_FRASE + var.nt[0].ini);
                poner_notas(c, var.nt, var.n, sec->ini + f * ESC_FRASE, 0, &nfrase);
            }
            sec->frases = (uint8_t)nf;
            break;
        case SEC_PUENTE:
            if (c->tema && c->motivo == MOT_INVERTIDO) {       /* 0.3.11: la pregunta de A, invertida (espejo sobre su primera nota) */
                esc_nota fr[ESC_MAXNF];
                int k = 0;
                const int g0 = c->per[0].nt[0].g;
                for (i = 0; i < c->per[0].nq && k < ESC_MAXNF; i++) {
                    fr[k] = c->per[0].nt[i];
                    fr[k].ini = (int16_t)(fr[k].ini + cb);
                    fr[k].g = (int8_t)(2 * g0 - fr[k].g);
                    fr[k].liga = 0;
                    k++;
                }
                poner_notas(c, fr, k, sec->ini, dg + dg_tema, &nfrase);
                sec->frases = 1;
            } else if (c->tema && (c->motivo == MOT_RECORTADO || c->motivo == MOT_VOZ)) {
                esc_nota fr[ESC_MAXNF];
                int k = 0, rep, j, nc = 0;
                const esc_frase *b = guino == 1 ? &esc_suite.tema : &c->per[1];   /* 0.4.0: el guiño de la suite */
                if (c->motivo == MOT_RECORTADO) {              /* 0.3.11: la célula del gancho (3 notas), cada 2 compases un grado
                                                     * más abajo; la última, larga */
                    for (j = 0; j < b->nq && nc < 3; j++) if (!(b->nt[j].orn & ORN_ESCALA)) nc++;
                    for (rep = 0; rep < 4 && (rep + 1) * 2 <= sec->compases; rep++)
                        for (j = 0, i = 0; j < b->nq && i < nc && k < ESC_MAXNF; j++) {
                            if (b->nt[j].orn & ORN_ESCALA) continue;
                            fr[k] = b->nt[j];
                            fr[k].ini = (int16_t)(b->nt[j].ini - b->nt[0].ini + rep * 2 * cb);
                            fr[k].g = (int8_t)(fr[k].g - rep);
                            fr[k].liga = 0;
                            if (++i == nc) fr[k].dur = (uint8_t)(cb > fr[k].dur ? cb : fr[k].dur);
                            k++;
                        }
                } else {                            /* 0.3.11: el gancho (la primera mitad de B), en la otra voz */
                    for (j = 0; j < b->nq && k < ESC_MAXNF; j++) {
                        fr[k] = b->nt[j];
                        fr[k].liga = 0;
                        k++;
                    }
                    gancho_t0 = sec->ini;
                    gancho_t1 = fin_seccion(c, s);
                }
                poner_notas(c, fr, k, sec->ini, dg, &nfrase);
                sec->frases = 1;
            } else if (c->tema) {                          /* 0.3.0: el desarrollo: la pregunta de A, el doble de lenta y en otro grado */
                esc_nota fr[ESC_MAXNF];
                int k = 0;
                for (i = 0; i < c->per[0].nq && k < ESC_MAXNF; i++) {
                    const int ini = c->per[0].nt[i].ini * 2;
                    if (ini < 0 || ini >= sec->compases * cb) continue;
                    fr[k] = c->per[0].nt[i];
                    fr[k].ini = (int16_t)ini;
                    fr[k].dur = (uint8_t)(fr[k].dur * 2 > 64 ? 64 : fr[k].dur * 2);
                    fr[k].liga = 0;
                    k++;
                }
                poner_notas(c, fr, k, sec->ini, dg + dg_tema, &nfrase);
                sec->frases = 1;
            } else if (c->puente_mel == PUENTE_FRAG_A) {   /* las 3 primeras notas de A, con duraciones × 2 */
                esc_nota fr[3];
                int k = c->per[0].nq < 3 ? c->per[0].nq : 3, u = cb;
                for (i = 0; i < k; i++) {
                    fr[i] = c->per[0].nt[i];
                    fr[i].dur = (uint8_t)(fr[i].dur * 2 > 64 ? 64 : fr[i].dur * 2);
                    fr[i].ini = (int16_t)u;
                    fr[i].liga = 0;
                    u += fr[i].dur;
                }
                poner_notas(c, fr, k, sec->ini, dg, &nfrase);
                sec->frases = 1;
            } else if (c->puente_mel == PUENTE_C) {
                poner_notas(c, c->per[2].nt, c->per[2].nq, sec->ini, 0, &nfrase);
                sec->frases = 1;
            }
            break;
        case SEC_FINAL:
            if (guino == 2) {                       /* 0.4.0 (estudio): la suite acaba con el gancho del primer
                                                     * movimiento: su pregunta (hasta 4 notas), más lenta */
                esc_nota fr[4];
                const esc_frase *b = &esc_suite.tema;
                int k = 0, u = cb;
                for (i = 0; i < b->nq && k < 4; i++) {
                    if (b->nt[i].orn & ORN_ESCALA) continue;
                    fr[k] = b->nt[i];
                    fr[k].dur = (uint8_t)(fr[k].dur * 2 > 32 ? 32 : fr[k].dur * 2);
                    fr[k].ini = (int16_t)u;
                    fr[k].liga = 0;
                    fr[k].orn = 0;
                    u += fr[k].dur;
                    k++;
                }
                poner_notas(c, fr, k, sec->ini, 0, &nfrase);
                sec->frases = 1;
            } else if (c->tema) {                          /* 0.3.0: el tema vuelve, como al principio: la pregunta de A */
                esc_nota fr[ESC_MAXNF];
                int k = 0;
                for (i = 0; i < c->per[0].nq && k < ESC_MAXNF; i++) {
                    fr[k] = c->per[0].nt[i];
                    fr[k].ini = (int16_t)(fr[k].ini + cb);
                    if (fr[k].ini < 0) continue;
                    k++;
                }
                poner_notas(c, fr, k, sec->ini, 0, &nfrase);
                sec->frases = 1;
            } else if (c->final_mel) {                      /* las 3 últimas notas de B, más lentas */
                esc_nota fr[3];
                int k = c->per[1].n - c->per[1].nq, u = cb, j0;
                if (k > 3) k = 3;
                j0 = c->per[1].n - k;
                for (i = 0; i < k; i++) {
                    fr[i] = c->per[1].nt[j0 + i];
                    fr[i].dur = (uint8_t)(fr[i].dur * 2 > 64 ? 64 : fr[i].dur * 2);
                    fr[i].ini = (int16_t)u;
                    fr[i].liga = 0;
                    u += fr[i].dur;
                }
                poner_notas(c, fr, k, sec->ini, 0, &nfrase);
                sec->frases = 1;
            }
            break;
        default:
            break;
        }
    }
    reajustar_melodia(c);
    /* nada después del final */
    while (c->nmel > 0 && c->mel[c->nmel - 1].ini >= c->total) c->nmel--;
    if (c->nmel > 0 && c->mel[c->nmel - 1].ini + c->mel[c->nmel - 1].dur > c->total)
        c->mel[c->nmel - 1].dur = (uint8_t)(c->total - c->mel[c->nmel - 1].ini);
    /* ESTELA 0.2.25 (Carlos: el salto entre canciones era largo, una nota en el aire sin que pasara nada): tras la
     * última nota de la melodía, el final dura ~6 s (en compases enteros, al menos uno) y no lo que quedara del
     * último bloque, que podían ser 12-48 s del acorde solo; y la última nota, como mucho ~4 s. Sin azar: lo de
     * antes de aquí no cambia. */
    if (c->nmel > 0 && c->nsec > 0) {
        esc_seccion *ult = &c->sec[c->nsec - 1];
        esc_nota *u = &c->mel[c->nmel - 1];     /* la última nota, como mucho ~4 s (o un compás): antes, hasta 15 s */
        const int paso_ms = 15000 / (c->bpm ? c->bpm : 70), tope = (4000 + paso_ms - 1) / paso_ms;
        if (u->dur > (tope > cb ? tope : cb)) u->dur = (uint8_t)(tope > cb ? tope : cb);
        const int fm = c->mel[c->nmel - 1].ini + c->mel[c->nmel - 1].dur;
        const int bar_ms = 15000 * cb / (c->bpm ? c->bpm : 70), cola = (6000 + bar_ms - 1) / bar_ms;
        int nuevo = ((fm + cb - 1) / cb + (cola < 1 ? 1 : cola)) * cb;
        if (nuevo < ult->ini + cb) nuevo = ult->ini + cb;
        if (nuevo < c->total) {
            c->total = (int16_t)nuevo;
            ult->compases = (uint8_t)((nuevo - ult->ini) / cb);
        }
    }
    poner_escalas(&r, c);
    if (c->imitacion) poner_imitacion(c);
    if (c->contra) poner_contra(&r, c);
    if (gancho_t1 > gancho_t0 && !c->contra) {  /* 0.3.11: el gancho del puente lo toca la otra voz, una octava abajo */
        int j = 0;
        for (i = 0; i < c->nmel; i++) {
            const esc_nota *m = &c->mel[i];
            if (m->ini >= gancho_t0 && m->ini < gancho_t1 && c->nimi < ESC_MAXIMI) {
                esc_nota *a = &c->imi[c->nimi++];
                *a = *m;
                if ((int)c->tonica + m->semi - 12 >= 40) {
                    a->g = (int8_t)(m->g - 7);
                    a->semi = (int8_t)(m->semi - 12);
                }
                a->orn = 0;
                continue;
            }
            c->mel[j++] = *m;
        }
        if (j < c->nmel) marca(c, MAR_IMITACION, gancho_t0);
        c->nmel = j;
        ordenar(c->imi, c->nimi);
    }
    gancho_t0 = gancho_t1 = 0;
    poner_retardos(&r, c);
    {   /* ¿el clímax del estribillo cae en un acorde de Luz? */
        const esc_frase *b = &c->per[1];
        int imax = 0;
        for (i = 0; i < b->n; i++) if (b->nt[i].semi > b->nt[imax].semi) imax = i;
        c->info.climax_luz = tiene(acorde_bucle(&c->bucle[1], b->nt[imax].ini, 0).id, FUN_LUZ);
    }
    esc_arreglar(c);                         /* capas, arpegios, efectos y percusión (estela_arreglo.c, flujo 2) */
}

/* =========================================================== al tocar === */
void esc_interpretar(esc_cancion *c, est_rng *r)
{
    uint8_t cuenta[256];
    int i;
    for (i = 0; i < 256; i++) cuenta[i] = 0;
    for (i = 0; i < c->nmel; i++) {
        esc_nota *n = &c->mel[i];
        int j, penult = 0, s, estrib;
        n->orn = (uint8_t)(n->orn & (ORN_ESCALA | ORN_FADE));
        if (n->orn & ORN_ESCALA) continue;
        s = seccion_de(c, n->ini);
        estrib = c->sec[s].tipo == SEC_ESTRIBILLO;
        /* ¿es la penúltima nota de la respuesta? (sin contar los impulsos de escala) */
        if (n->mitad == 1) {
            int siguientes = 0;
            for (j = i + 1; j < c->nmel && c->mel[j].frase == n->frase; j++)
                if (!(c->mel[j].orn & ORN_ESCALA)) siguientes++;
            penult = siguientes == 1;
        }
        if (!larga(n->dur)) continue;                       /* ningún ornamento en notas cortas */
        if (cuenta[n->frase] < 2 && penult && est_frand(r) < 0.25f) {
            n->orn |= ORN_TRINO;
            cuenta[n->frase]++;
        } else if (cuenta[n->frase] < 2 && fuerte(n->ini)) {
            float x = est_frand(r);
            if (x < 0.15f) {
                n->orn |= ORN_APOY;
                if (est_frand(r) < 0.4f) n->orn |= ORN_APOY_ABAJO;
                cuenta[n->frase]++;
            } else if (x < 0.23f) {
                n->orn |= ORN_MORD;
                cuenta[n->frase]++;
            }
        }
        if (estrib && !(n->orn & (ORN_APOY | ORN_MORD | ORN_TRINO)) && est_frand(r) < 0.3f)
            n->orn |= ORN_SCOOP;
    }
}
