/* SPDX-License-Identifier: MPL-2.0
 * Copyright (c) 2026 los autores de ESTELA
 *
 * ESTELA: generador de motivos y frases melódicas. Sigue el pseudocódigo de DISENO.md §7.9.
 * Sin stdio, sin malloc, sin libm, sin double.
 */
#include "estela_mel.h"

/* ============================================================ utilidades === */
static float absf(float x) { return x < 0.0f ? -x : x; }
static int absi(int x) { return x < 0 ? -x : x; }
static int signo(int x) { return (x > 0) - (x < 0); }
static float maxf(float a, float b) { return a > b ? a : b; }

/* 2^x para x en [-30, 30], sin libm: parte entera por el exponente, fraccionaria por un polinomio */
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

/* ================================================================== azar === */
void est_rng_init(est_rng *r, uint32_t semilla, uint32_t flujo)
{
    /* una mezcla tipo splitmix32 para que flujos de la misma semilla no se parezcan */
    uint32_t z = semilla + (flujo + 1u) * 0x9E3779B9u;
    z = (z ^ (z >> 16)) * 0x85EBCA6Bu;
    z = (z ^ (z >> 13)) * 0xC2B2AE35u;
    z = z ^ (z >> 16);
    r->s = z ? z : 1u;
}

uint32_t est_rnd(est_rng *r)
{
    uint32_t x = r->s;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    r->s = x;
    return x;
}

float est_frand(est_rng *r) { return (float)(est_rnd(r) >> 8) * (1.0f / 16777216.0f); }
int est_irand(est_rng *r, int n) { return n > 0 ? (int)((est_rnd(r) >> 8) % (uint32_t)n) : 0; }

int est_pick(est_rng *r, const float *w, int n)
{
    int i, ultimo = -1;
    float s = 0.0f, x;
    for (i = 0; i < n; i++)
        if (w[i] > 0.0f) {
            s += w[i];
            ultimo = i;
        }
    if (ultimo < 0)
        return -1;
    x = est_frand(r) * s;
    for (i = 0; i < n; i++)
        if (w[i] > 0.0f) {
            if (x < w[i])
                return i;
            x -= w[i];
        }
    return ultimo;                               /* por redondeo */
}

/* ================================================================ alturas === */
static const uint8_t MODOS[EST_NMODOS][7] = {
    {0, 2, 4, 5, 7, 9, 11},   /* jónico */
    {0, 2, 3, 5, 7, 9, 10},   /* dórico */
    {0, 1, 3, 5, 7, 8, 10},   /* frigio */
    {0, 2, 4, 6, 7, 9, 11},   /* lidio */
    {0, 2, 4, 5, 7, 9, 10},   /* mixolidio */
    {0, 2, 3, 5, 7, 8, 10},   /* eólico */
};

int est_grado_mod(int g) { return ((g % 7) + 7) % 7; }

int est_semitono(int modo, int g)
{
    int d = est_grado_mod(g);
    int oct = (g - d) / 7;
    return 12 * oct + MODOS[modo][d];
}

int est_midi(const est_ctx *c, int g) { return (int)c->tonica + est_semitono(c->modo, g); }

static int rel_acorde(const est_ctx *c, int g) { return est_grado_mod(g - c->acorde); }

int est_es_estable(const est_ctx *c, int g)
{
    int r = rel_acorde(c, g);
    return r == 0 || r == 2 || r == 4;
}

int est_es_abierto(int g)
{
    int d = est_grado_mod(g);
    return d == 1 || d == 3 || d == 5;
}

/* peso de una nota en tiempo fuerte: raíz, 3ª, 5ª = 1; 7ª o 9ª = 0,15; otra = 0 */
static float peso_fuerte(const est_ctx *c, int g)
{
    int r = rel_acorde(c, g);
    if (r == 0 || r == 2 || r == 4)
        return 1.0f;
    if (r == 6 || r == 1)
        return 0.15f;
    return 0.0f;
}

static int es_salto(int semis) { return absi(semis) >= 4; }   /* 3ª mayor o más (la 3ª menor no es salto) */
static int semis_entre(const est_ctx *c, int a, int b) { return est_semitono(c->modo, b) - est_semitono(c->modo, a); }
static int es_fuerte(int ini) { return ini >= 0 && (ini % 8) == 0; }

/* =============================================================== constantes === */
static const float PESO_INTERVALO[8] = {     /* por intervalo en grados, sin signo (DISENO §7.9, v2.1) */
    0.06f,  /* repetición */
    0.70f,  /* 2ª */
    0.20f,  /* 3ª */
    0.05f,  /* 4ª */
    0.05f,  /* 5ª   (4ª + 5ª = 0,10: corrección de Carlos) */
    0.02f,  /* 6ª: permitida y muy rara */
    0.00f,  /* 7ª: prohibida */
    0.02f,  /* octava */
};
static const float N_NOTAS[5] = {0.10f, 0.25f, 0.30f, 0.20f, 0.15f};   /* 3..7 notas */
static const float CONTORNOS[EST_NCONTORNOS] = {0.40f, 0.25f, 0.15f, 0.20f};
static const uint8_t DUR_ETEREO_V[5] = {16, 8, 6, 4, 2};
static const float DUR_ETEREO_P[5] = {0.15f, 0.35f, 0.15f, 0.25f, 0.10f};
static const uint8_t DUR_PULSO_V[4] = {8, 6, 4, 2};
static const float DUR_PULSO_P[4] = {0.10f, 0.10f, 0.30f, 0.45f};
#define F_REGRESION 0.4f
#define F_PLANTILLA 0.6f
#define P_ANACRUSA 0.3f
#define P_FINAL_ESTABLE 0.8f

/* ================================================================== ritmo === */
static void generar_ritmo(est_rng *r, int n, int estilo, est_motivo *m)
{
    const uint8_t *val = estilo == EST_PULSO ? DUR_PULSO_V : DUR_ETEREO_V;
    const float *pes = estilo == EST_PULSO ? DUR_PULSO_P : DUR_ETEREO_P;
    int nv = estilo == EST_PULSO ? 4 : 5;
    int dur[EST_MAXN];
    int i, k = 0, mx, pos, intento;

    m->anacrusa = (uint8_t)(est_frand(r) < P_ANACRUSA);
    if (m->anacrusa) {                           /* anacrusa corta: corchea (en Pulso, a veces semicorchea) */
        dur[0] = (estilo == EST_PULSO && est_frand(r) < 0.5f) ? 1 : 2;
        k = 1;
    }
    for (i = k; i < n; i++)
        dur[i] = val[est_pick(r, pes, nv)];

    /* al menos 2 duraciones distintas */
    for (intento = 0; intento < 8; intento++) {
        int distintas = 0;
        for (i = 1; i < n; i++)
            if (dur[i] != dur[0])
                distintas = 1;
        if (distintas || n - 1 <= k)
            break;
        i = k + est_irand(r, n - 1 - k);         /* una que no sea la última */
        dur[i] = val[est_pick(r, pes, nv)];
    }

    /* la última, la más larga */
    mx = 0;
    for (i = 0; i < n - 1; i++)
        if (dur[i] > mx)
            mx = dur[i];
    if (dur[n - 1] <= mx) {
        int mejor = 0;
        for (i = 0; i < nv; i++)
            if (val[i] > mx && (mejor == 0 || val[i] < mejor))
                mejor = val[i];
        dur[n - 1] = mejor ? mejor : mx;
    }

    /* al menos 2 duraciones distintas: si todas son iguales (todas redondas, por ejemplo), una que no sea la
     * última pasa al valor inmediatamente más corto de la tabla */
    for (i = 1; i < n; i++)
        if (dur[i] != dur[0])
            break;
    if (i == n && n > 1) {
        int j = est_irand(r, n - 1), menor = 0;
        for (i = 0; i < nv; i++)
            if (val[i] < dur[j] && val[i] > menor)
                menor = val[i];
        if (menor)
            dur[j] = menor;
    }

    /* posiciones; una nota larga (≥ blanca) no empieza a contratiempo: se alarga la anterior */
    pos = m->anacrusa ? -dur[0] : 0;
    for (i = 0; i < n; i++) {
        if (i > 0 && dur[i] >= 8 && pos >= 0 && (pos % 4) != 0) {
            int extra = 4 - (pos % 4);
            dur[i - 1] += extra;
            pos += extra;
        }
        m->nt[i].ini = (int16_t)pos;
        pos += dur[i];
    }
    /* si el alargamiento dejó a otra nota más larga que la última, la última crece */
    mx = 0;
    for (i = 0; i < n - 1; i++)
        if (dur[i] > mx)
            mx = dur[i];
    if (dur[n - 1] < mx)
        dur[n - 1] = mx;
    for (i = 0; i < n; i++)
        m->nt[i].dur = (uint8_t)dur[i];
}

/* ========================================================= plantillas === */
/* valor −1..+1 de la plantilla de contorno en la posición i (DISENO §7.3.1) */
static void plantilla(est_rng *r, int contorno, int n, float *t)
{
    int i, pk;
    float p, fin;
    switch (contorno) {
    case EST_ARCO:
        p = 0.5f + 0.25f * est_frand(r);
        pk = (int)(p * (float)(n - 1) + 0.5f);
        if (pk < 1) pk = 1;
        if (pk > n - 2) pk = n - 2;
        fin = -0.5f + 0.5f * est_frand(r);
        for (i = 0; i < n; i++)
            t[i] = i <= pk ? -0.5f + 1.5f * (float)i / (float)pk
                           : 1.0f - (1.0f - fin) * (float)(i - pk) / (float)(n - 1 - pk);
        break;
    case EST_DESCENDENTE:
        for (i = 0; i < n; i++)
            t[i] = 1.0f - 2.0f * (float)i / (float)(n - 1);
        break;
    case EST_VALLE:
        p = 0.4f + 0.2f * est_frand(r);
        pk = (int)(p * (float)(n - 1) + 0.5f);
        if (pk < 1) pk = 1;
        if (pk > n - 2) pk = n - 2;
        for (i = 0; i < n; i++)
            t[i] = i <= pk ? 0.5f - 1.5f * (float)i / (float)pk
                           : -1.0f + 1.3f * (float)(i - pk) / (float)(n - 1 - pk);
        break;
    default:                                     /* ascendente que se resuelve */
        p = 0.70f + 0.15f * est_frand(r);
        pk = (int)(p * (float)(n - 1) + 0.5f);
        if (pk < 1) pk = 1;
        if (pk > n - 2) pk = n - 2;
        for (i = 0; i < n; i++)
            t[i] = i <= pk ? -1.0f + 2.0f * (float)i / (float)pk : 1.0f - 0.4f * (float)(i - pk);
        break;
    }
}

/* ============================================================ candidato === */
#define GMIN (-21)
#define GMAX 35
#define NG (GMAX - GMIN + 1)

static int en_registro(const est_ctx *c, int g)
{
    int mi = est_midi(c, g);
    return mi >= c->reg_lo && mi <= c->reg_hi;
}

/* 1 si salió un candidato válido. El número de notas, el contorno y el tipo de final se sortean una vez por
 * motivo (en est_generar_motivo) y no por candidato: si no, la puntuación cambia sus proporciones (lo mostró la
 * estadística del prototipo; DISENO.md §7.9, v2.1). */
static int candidato(est_rng *r, const est_ctx *c, int n, int contorno, int final_estable, est_motivo *m)
{
    float t[EST_MAXN], peso[NG];
    int g[EST_MAXN];
    int centros[NG], nc = 0;
    int i, x, saltos = 0, repetidas = 0, lo, hi, gmn = 0, gmx = 0;

    m->n = (uint8_t)n;
    m->contorno = (uint8_t)contorno;
    generar_ritmo(r, n, c->estilo, m);           /* primero el ritmo: es la identidad */
    m->semiamb = (int8_t)(est_frand(r) < 0.5f ? 2 : 3);
    for (x = GMIN + 4; x <= GMAX - 4; x++)
        if (en_registro(c, x - m->semiamb) && en_registro(c, x + m->semiamb))
            centros[nc++] = x;
    if (nc == 0)
        return 0;
    m->centro = (int8_t)centros[est_irand(r, nc)];
    plantilla(r, m->contorno, n, t);
    m->final_abierto = (uint8_t)!final_estable;

    for (i = 0; i < n; i++) {
        int fuerte = es_fuerte(m->nt[i].ini);
        float objetivo = (float)m->centro + t[i] * (float)m->semiamb;
        int elegido;
        for (x = 0; x < NG; x++)
            peso[x] = 0.0f;
        lo = m->centro - m->semiamb - 1;
        hi = m->centro + m->semiamb + 1;
        for (x = GMIN; x <= GMAX; x++) {
            float w = 1.0f;
            int dentro = x >= lo && x <= hi;
            if (i > 0 && (x == g[i - 1] + 7 || x == g[i - 1] - 7))
                dentro = 1;                      /* la octava, aunque se salga de la ventana */
            if (!dentro || !en_registro(c, x))
                continue;
            if (i == 0) {
                w = exp_aprox(-F_PLANTILLA * absf((float)x - objetivo));
            } else {
                int k = x - g[i - 1];
                int s = semis_entre(c, g[i - 1], x);
                if (absi(s) == 6) continue;                  /* tritono */
                if (absi(k) == 6 || absi(k) > 7) continue;   /* 7ª o más de una octava */
                if (k == 0 && repetidas == 1) continue;      /* tercera nota igual */
                if (es_salto(s) && saltos == 2) continue;    /* más de 2 saltos */
                w *= PESO_INTERVALO[absi(k)];
                if (i >= 2) {                                /* inercia tras un paso */
                    int k0 = g[i - 1] - g[i - 2];
                    if (absi(k0) == 1 && k != 0)
                        w *= signo(k) == signo(k0) ? 0.65f : 0.35f;
                }
                if (absi(x - m->centro) > absi(g[i - 1] - m->centro))   /* regresión al centro */
                    w *= maxf(0.0f, 1.0f - F_REGRESION * (float)absi(x - m->centro) / (float)(m->semiamb + 1));
                w *= exp_aprox(-F_PLANTILLA * absf((float)x - objetivo));   /* contorno */
            }
            if (fuerte)
                w *= peso_fuerte(c, x);
            if (i == n - 1)
                w *= final_estable ? (float)est_es_estable(c, x) : (float)est_es_abierto(x);
            if (i > 0) {                                     /* ámbito total ≤ octava */
                int a = x < gmn ? x : gmn, b = x > gmx ? x : gmx;
                if (b - a > 7) continue;
            }
            peso[x - GMIN] = w > 0.0f ? w : 0.0f;
        }
        /* inversión tras salto: se aplica sobre los pesos ya calculados (§7.3.2) */
        if (i >= 2 && es_salto(semis_entre(c, g[i - 2], g[i - 1]))) {
            int alejado = absi(g[i - 1] - m->centro) > absi(g[i - 2] - m->centro);
            if (c->inversion == EST_INV_A || alejado) {
                int v = g[i - 1] - signo(g[i - 1] - g[i - 2]);
                if (v >= GMIN && v <= GMAX && peso[v - GMIN] > 0.0f) {
                    float total = 0.0f, resto;
                    for (x = 0; x < NG; x++)
                        total += peso[x];
                    resto = total - peso[v - GMIN];
                    for (x = 0; x < NG; x++)
                        if (x != v - GMIN && resto > 0.0f)
                            peso[x] = 0.25f * total * peso[x] / resto;
                    peso[v - GMIN] = resto > 0.0f ? 0.75f * total : total;
                }
            }
        }
        elegido = est_pick(r, peso, NG);
        if (elegido < 0)
            return 0;
        x = elegido + GMIN;
        if (i > 0) {
            int s = semis_entre(c, g[i - 1], x);
            if (es_salto(s))
                saltos++;
            repetidas = x == g[i - 1] ? repetidas + 1 : 0;
            if (x < gmn) gmn = x;
            if (x > gmx) gmx = x;
        } else {
            gmn = gmx = x;
        }
        g[i] = x;
        m->nt[i].g = (int8_t)x;
    }
    return 1;
}

static void motivo_reserva(const est_ctx *c, est_motivo *m)
{
    /* arco de 4 notas por grado conjunto que termina en la raíz del acorde, en blancas y redonda */
    int base = c->acorde, i;
    static const int8_t forma[4] = {0, 1, 2, 0};
    static const uint8_t durs[4] = {8, 8, 8, 16};
    while (est_midi(c, base) < c->reg_lo + 3)
        base += 7;
    while (est_midi(c, base + 2) > c->reg_hi)
        base -= 7;
    m->n = 4;
    m->contorno = EST_ARCO;
    m->anacrusa = 0;
    m->final_abierto = 0;
    m->centro = (int8_t)(base + 1);
    m->semiamb = 2;
    for (i = 0; i < 4; i++) {
        m->nt[i].g = (int8_t)(base + forma[i]);
        m->nt[i].dur = durs[i];
        m->nt[i].ini = (int16_t)(8 * i);
    }
}

/* =========================================================== validación === */
int est_valido(const est_motivo *m, const est_ctx *c)
{
    int i, saltos = 0, rep = 0, mn, mx;
    if (m->n < 1 || m->n > EST_MAXN)
        return 0;
    mn = mx = m->nt[0].g;
    for (i = 0; i < m->n; i++) {
        int g = m->nt[i].g;
        if (!en_registro(c, g))
            return 0;
        if (g < mn) mn = g;
        if (g > mx) mx = g;
        if (i > 0) {
            int k = g - m->nt[i - 1].g, s = semis_entre(c, m->nt[i - 1].g, g);
            if (absi(s) == 6 || absi(k) == 6 || absi(k) > 7)
                return 0;
            if (es_salto(s))
                saltos++;
            rep = k == 0 ? rep + 1 : 0;
            if (rep >= 2)
                return 0;
        }
    }
    return saltos <= 2 && mx - mn <= 7;
}

/* =========================================================== puntuación === */
static float puntos_climax(const est_motivo *m)
{
    int i, imax = 0, imin = 0, nmax = 0, nmin = 0, n = m->n;
    float rel;
    for (i = 1; i < n; i++) {
        if (m->nt[i].g > m->nt[imax].g) imax = i;
        if (m->nt[i].g < m->nt[imin].g) imin = i;
    }
    for (i = 0; i < n; i++) {
        if (m->nt[i].g == m->nt[imax].g) nmax++;
        if (m->nt[i].g == m->nt[imin].g) nmin++;
    }
    switch (m->contorno) {
    case EST_ARCO:
        if (nmax > 1) return -3.0f;
        rel = (float)imax / (float)(n - 1);
        return rel >= 0.5f && rel <= 0.75f ? 2.0f : 0.0f;
    case EST_DESCENDENTE:
        if (nmax > 1) return -3.0f;
        return imax <= 1 ? 2.0f : 0.0f;
    case EST_VALLE:
        if (nmin > 1) return -3.0f;
        rel = (float)imin / (float)(n - 1);
        return rel >= 0.3f && rel <= 0.7f ? 2.0f : 0.0f;
    default:
        if (nmax > 1) return -3.0f;
        rel = (float)imax / (float)(n - 1);
        return (rel >= 0.7f && rel <= 0.85f) || imax == n - 2 ? 2.0f : 0.0f;
    }
}

float est_distancia(const est_motivo *a, const est_motivo *b)
{
    /* distancia de edición sobre pares (intervalo, duración relativa) */
    float ra[EST_MAXN], rb[EST_MAXN], ma = 0.0f, mb = 0.0f;
    int ka[EST_MAXN], kb[EST_MAXN];
    int d[EST_MAXN + 1][EST_MAXN + 1];
    int i, j, na = a->n, nb = b->n;
    for (i = 0; i < na; i++) ma += (float)a->nt[i].dur;
    for (i = 0; i < nb; i++) mb += (float)b->nt[i].dur;
    ma /= (float)na;
    mb /= (float)nb;
    for (i = 0; i < na; i++) {
        ra[i] = (float)a->nt[i].dur / ma;
        ka[i] = i ? a->nt[i].g - a->nt[i - 1].g : 0;
    }
    for (i = 0; i < nb; i++) {
        rb[i] = (float)b->nt[i].dur / mb;
        kb[i] = i ? b->nt[i].g - b->nt[i - 1].g : 0;
    }
    for (i = 0; i <= na; i++) d[i][0] = i;
    for (j = 0; j <= nb; j++) d[0][j] = j;
    for (i = 1; i <= na; i++)
        for (j = 1; j <= nb; j++) {
            float x = ra[i - 1], y = rb[j - 1];
            int igual = ka[i - 1] == kb[j - 1] && absf(x - y) < 0.25f * maxf(x, y);
            int v = d[i - 1][j - 1] + !igual;
            if (d[i - 1][j] + 1 < v) v = d[i - 1][j] + 1;
            if (d[i][j - 1] + 1 < v) v = d[i][j - 1] + 1;
            d[i][j] = v;
        }
    return (float)d[na][nb] / (float)(na > nb ? na : nb);
}

float est_puntuar(const est_motivo *m, const est_ctx *c, const est_memoria *mem)
{
    float p = 0.0f, r;
    int i, n = m->n, pasos = 0, saltos_o_3 = 0, run = 0, maxrun = 0, dir0 = 0, distintas = 0;
    int mn = m->nt[0].g, mx = m->nt[0].g;

    for (i = 1; i < n; i++) {
        int k = m->nt[i].g - m->nt[i - 1].g;
        int s = semis_entre(c, m->nt[i - 1].g, m->nt[i].g);
        if (absi(k) == 1) pasos++;
        if (absi(k) >= 2) saltos_o_3 = 1;
        if (es_salto(s)) {                       /* salto compensado: vuelve por paso hacia dentro */
            if (i + 1 < n) {
                int k2 = m->nt[i + 1].g - m->nt[i].g;
                p += (absi(k2) == 1 && signo(k2) == -signo(k)) ? 1.0f : -2.0f;
            } else {
                p -= 2.0f;
            }
        }
        if (absi(k) == 1 && signo(k) == dir0) {
            run++;
        } else {
            run = absi(k) == 1 ? 1 : 0;
            dir0 = absi(k) == 1 ? signo(k) : 0;
        }
        if (run > maxrun) maxrun = run;
        if (m->nt[i].g < mn) mn = m->nt[i].g;
        if (m->nt[i].g > mx) mx = m->nt[i].g;
        if (m->nt[i].dur != m->nt[0].dur) distintas = 1;
    }
    /* proporción de pasos en 0,6-0,8; con pocas notas se acepta el número de pasos más cercano a ese margen
     * (con 2 intervalos, 1 o 2 pasos; con 3, 2 pasos), si no un motivo de 3 notas nunca podría puntuar */
    if (n > 1) {
        int plo = (int)(0.6f * (float)(n - 1) + 0.5f), phi = (int)(0.8f * (float)(n - 1) + 0.5f);
        r = (float)pasos / (float)(n - 1);
        if (pasos >= plo && pasos <= phi)
            p += 2.0f;
        else
            p -= 6.0f * (r < 0.6f ? 0.6f - r : r - 0.8f);
    }
    p += puntos_climax(m);
    if (!m->final_abierto && est_es_estable(c, m->nt[n - 1].g))
        p += 2.0f;
    if (n >= 5 && !saltos_o_3)
        p -= 1.0f;
    if (distintas)
        p += 1.0f;
    if (mx - mn <= 5)
        p += 1.0f;
    for (i = 0; i < n; i++)                      /* la primera nota en tiempo fuerte */
        if (es_fuerte(m->nt[i].ini)) {
            if (est_es_estable(c, m->nt[i].g))
                p += 0.5f;
            break;
        }
    if (maxrun >= 4)
        p -= 1.0f;
    if (mem)
        for (i = 0; i < mem->n; i++) {
            float d = est_distancia(m, &mem->m[i]);
            if (d < 0.35f)
                p -= 8.0f * (0.35f - d) / 0.35f;
        }
    return p;
}

/* ============================================================ generador === */
void est_generar_motivo(est_rng *r, const est_ctx *c, const est_memoria *mem, est_motivo *out, est_info *info)
{
    est_motivo cand;
    float mejor_p = -1e30f, p;
    int k, hay = 0, validos = 0;
    int n = 3 + est_pick(r, N_NOTAS, 5);
    int contorno = est_pick(r, CONTORNOS, EST_NCONTORNOS);
    int final_estable = est_frand(r) < P_FINAL_ESTABLE;
    for (k = 0; k < EST_K_CANDIDATOS; k++) {
        if (!candidato(r, c, n, contorno, final_estable, &cand) || !est_valido(&cand, c))
            continue;
        validos++;
        p = est_puntuar(&cand, c, mem);
        if (!hay || p > mejor_p) {
            *out = cand;
            mejor_p = p;
            hay = 1;
        }
    }
    if (!hay) {
        motivo_reserva(c, out);
        mejor_p = est_puntuar(out, c, mem);
    }
    if (info) {
        info->candidatos_validos = validos;
        info->reserva = !hay;
        info->puntos = mejor_p;
    }
}

void est_memoria_add(est_memoria *mem, const est_motivo *m)
{
    mem->m[mem->pos] = *m;
    mem->pos = (uint8_t)((mem->pos + 1) % EST_MEMORIA);
    if (mem->n < EST_MEMORIA)
        mem->n++;
}

int est_duracion(const est_motivo *m)
{
    const est_nota *u = &m->nt[m->n - 1];
    return u->ini + u->dur - m->nt[0].ini;
}

/* =========================================================== variaciones === */
/* mueve la última nota al tipo pedido (±1, ±2 grados), sin romper reglas duras */
void est_forzar_final(est_motivo *m, const est_ctx *c, int abierto)
{
    static const int DESP[5] = {0, -1, 1, -2, 2};
    int u = m->n - 1, orig = m->nt[u].g, i;
    for (i = 0; i < 5; i++) {
        int g = orig + DESP[i];
        int ok = abierto ? est_es_abierto(g) : est_es_estable(c, g);
        if (!ok)
            continue;
        m->nt[u].g = (int8_t)g;
        if (est_valido(m, c)) {
            m->final_abierto = (uint8_t)abierto;
            return;
        }
    }
    m->nt[u].g = (int8_t)orig;                   /* no se pudo: se queda como estaba */
}

int est_reajustar(est_motivo *m, const est_ctx *c)
{
    est_motivo prueba;
    static const int TRANS[5] = {0, 1, -1, 2, -2};
    int t, i;
    for (t = 0; t < 5; t++) {
        prueba = *m;
        for (i = 0; i < prueba.n; i++)
            prueba.nt[i].g = (int8_t)(prueba.nt[i].g + TRANS[t]);
        for (i = 0; i < prueba.n; i++) {
            int g = prueba.nt[i].g, d;
            if (!es_fuerte(prueba.nt[i].ini) || peso_fuerte(c, g) > 0.0f)
                continue;
            /* la nota del acorde más cercana; a igual distancia, la que conserva la dirección de llegada */
            d = (i > 0 && g < prueba.nt[i - 1].g) ? -1 : 1;
            if (est_es_estable(c, g + d))
                prueba.nt[i].g = (int8_t)(g + d);
            else if (est_es_estable(c, g - d))
                prueba.nt[i].g = (int8_t)(g - d);
        }
        if (est_valido(&prueba, c)) {
            *m = prueba;
            return 1;
        }
    }
    return 0;
}

void est_variar(est_rng *r, const est_motivo *m, int tecnica, const est_ctx *c, est_motivo *out)
{
    est_motivo v = *m;
    int i;
    switch (tecnica) {
    case EST_SECUENCIA: {
        static const int D[4] = {1, -1, 2, -2};
        int d = D[est_irand(r, 4)];
        for (i = 0; i < v.n; i++)
            v.nt[i].g = (int8_t)(v.nt[i].g + d);
        if (!est_valido(&v, c)) {                /* si se sale, hacia el otro lado */
            for (i = 0; i < v.n; i++)
                v.nt[i].g = (int8_t)(m->nt[i].g - d);
        }
        break;
    }
    case EST_CAMBIO_NOTA: {
        int cand[EST_MAXN], nc = 0;
        for (i = 1; i < v.n - 1; i++)
            if (!es_fuerte(v.nt[i].ini))
                cand[nc++] = i;
        if (nc) {
            i = cand[est_irand(r, nc)];
            v.nt[i].g = (int8_t)(v.nt[i].g + (est_frand(r) < 0.5f ? -1 : 1));
        }
        break;
    }
    case EST_FINAL_DISTINTO:
        est_forzar_final(&v, c, est_es_estable(c, v.nt[v.n - 1].g));
        break;
    case EST_FRAGMENTACION: {
        int k = v.n >= 4 ? 2 + est_irand(r, 2) : 2, desde = v.n - k, base;
        if (k >= v.n)
            break;
        base = m->nt[desde].ini;
        for (i = 0; i < k; i++) {
            v.nt[i] = m->nt[desde + i];
            v.nt[i].ini = (int16_t)(m->nt[desde + i].ini - base + (base % 8 + 8) % 8);
        }
        v.n = (uint8_t)k;
        v.anacrusa = 0;
        break;
    }
    case EST_AUMENTACION:
        for (i = 0; i < v.n; i++) {
            int d = v.nt[i].dur * 2;
            v.nt[i].dur = (uint8_t)(d > 255 ? 255 : d);
            v.nt[i].ini = (int16_t)(v.nt[i].ini * 2);
        }
        break;
    case EST_INVERSION:
        for (i = 1; i < v.n; i++)
            v.nt[i].g = (int8_t)(v.nt[i - 1].g - (m->nt[i].g - m->nt[i - 1].g));
        break;
    default:                                     /* repetición casi exacta: la microvariación va al tocar */
        break;
    }
    if (!est_reajustar(&v, c))
        v = *m;
    *out = v;
}

/* =============================================================== frase === */
static const float TABLA_VARIACION[EST_NTECNICAS] = {0.35f, 0.20f, 0.15f, 0.10f, 0.10f, 0.05f, 0.05f};
static const float TABLA_FINAL[EST_NTECNICAS] = {0.35f, 0.0f, 0.0f, 0.0f, 0.10f, 0.05f, 0.0f};

void est_construir_frase(est_rng *r, const est_motivo *m, const est_ctx *c, est_frase *f)
{
    int i, cuatro = est_frand(r) < (c->estilo == EST_PULSO ? 0.6f : 0.4f);
    if (cuatro) {
        static const int D[4] = {1, -1, 2, -2};
        int t;
        f->n = 4;
        f->ap[0] = *m;
        f->tecnica[0] = EST_REPETICION;
        t = est_pick(r, TABLA_VARIACION, EST_NTECNICAS);
        est_variar(r, m, t, c, &f->ap[1]);
        f->tecnica[1] = (uint8_t)t;
        est_forzar_final(&f->ap[1], c, 1);
        /* posición 3: secuencia diatónica obligatoria */
        f->ap[2] = *m;
        t = D[est_irand(r, 4)];
        for (i = 0; i < f->ap[2].n; i++)
            f->ap[2].nt[i].g = (int8_t)(m->nt[i].g + t);
        if (!est_reajustar(&f->ap[2], c)) {
            for (i = 0; i < f->ap[2].n; i++)
                f->ap[2].nt[i].g = (int8_t)(m->nt[i].g - t);
            if (!est_reajustar(&f->ap[2], c))
                f->ap[2] = *m;
        }
        f->tecnica[2] = EST_SECUENCIA;
        t = est_pick(r, TABLA_FINAL, EST_NTECNICAS);
        est_variar(r, m, t, c, &f->ap[3]);
        f->tecnica[3] = (uint8_t)t;
        est_forzar_final(&f->ap[3], c, 0);
    } else {
        f->n = 2;
        f->ap[0] = *m;
        est_forzar_final(&f->ap[0], c, 1);
        f->tecnica[0] = EST_REPETICION;
        f->ap[1] = *m;
        est_forzar_final(&f->ap[1], c, 0);
        f->tecnica[1] = EST_REPETICION;
    }
    for (i = 0; i < f->n; i++) {
        if (!est_valido(&f->ap[i], c)) {
            f->ap[i] = *m;
            f->tecnica[i] = EST_REPETICION;
        }
        f->hueco[i] = (uint8_t)(i == 0 ? 0 : (est_frand(r) < 0.5f ? 0 : 4));   /* 0 o 1 tiempo */
    }
}
