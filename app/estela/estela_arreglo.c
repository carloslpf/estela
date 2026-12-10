/* SPDX-License-Identifier: MPL-2.0
 * Copyright (c) 2026 los autores de ESTELA
 *
 * ESTELA: el arreglo de una canción (DISENO.md v5, §8.5, §6.7, §4.4, §5.1): qué capas suenan en cada sección y
 * desde qué compás (comienzos variados, entrada y salida de capas), patrones de arpegio y de secuencia grave
 * generados por reglas (estilo ácido, puerta, rodante y eco), efectos espaciales (ruido y cósmicos) y percusión
 * mínima o de doble latido. Nada se copia: todos los patrones salen de reglas y de la semilla (flujo de azar 2).
 *
 * Mismas reglas que el resto del núcleo: sin stdio, malloc, libm ni double, sin estado global.
 * Las notas del arpegio y de la secuencia no se guardan: se calculan paso a paso (esc_nota_arreglo), como hará el
 * secuenciador del aparato en tiempo real.
 */
#include "estela_cancion.h"

const char *const ESC_NOMBRE_INICIO[INI_N] = {"acordes", "efectos espaciales", "arpegio", "secuencia grave",
                                              "nota pedal sola"};
const char *const ESC_NOMBRE_ARP[ARP_N] = {"no", "acido (con ligados)", "puerta (tipo trance)", "rodante (3 contra 4)",
                                           "eco"};
const char *const ESC_NOMBRE_PERC[PERC_N] = {"ninguna", "latido minimo", "doble latido", "caja de ritmo de epoca"};
const char *const ESC_NOMBRE_FX[FX_N] = {"olas", "viento", "subida de ruido", "caida de ruido", "laser", "gorjeo",
                                         "lluvia de meteoritos", "sonda"};
const char *const ESC_NOMBRE_CAPA[CAPA_N] = {"pad", "melodia", "bajo", "arpegio", "secuencia grave", "ruido",
                                             "cosmicos", "percusion"};

static int mod12(int s) { return ((s % 12) + 12) % 12; }

/* ritmo euclidiano: k golpes repartidos en n pasos, girado rot pasos */
static int euclides(int k, int n, int rot, int i)
{
    i = ((i + rot) % n + n) % n;
    return (i * k) % n < k;
}

static int seccion_de(const esc_cancion *c, int t)
{
    int s, k = 0;
    for (s = 0; s < c->nsec; s++) if (c->sec[s].ini <= t) k = s;
    return k;
}

static const esc_nota *mel_en(const esc_cancion *c, int t)
{
    int i;
    for (i = c->nmel - 1; i >= 0; i--)
        if (c->mel[i].ini <= t) return c->mel[i].ini + c->mel[i].dur > t ? &c->mel[i] : 0;
    return 0;
}

static int choca(int a, int b)
{
    int iv = mod12(a - b);
    return iv == 1 || iv == 11 || iv == 6;
}

int esc_capa_activa(const esc_cancion *c, int capa, int t)
{
    int s, compas;
    if (t < 0 || t >= c->total) return 0;
    if (c->arr.escalera) {                              /* 0.3.6: la escalera manda en el arpegio; el bajo calla */
        if (capa == CAPA_ARP) return t >= c->arr.esc_m && t < c->arr.esc_mfin;
        if (capa == CAPA_BAJO && !c->pedal_cancion && c->arr.seq.estilo == ARP_NO && t >= c->arr.esc_g) return 0;
    }
    s = seccion_de(c, t);
    compas = (t - c->sec[s].ini) / ESC_CB(c);
    if (c->arr.desde[s][capa] < 0 || compas < c->arr.desde[s][capa]) return 0;
    if (c->arr.hasta[s][capa] > 0 && compas >= c->arr.hasta[s][capa]) return 0;
    return 1;
}

/* 0.3.9: el compás de la canción que se arregla (pasos por compás: 16, o 12 en 3/4 y 6/8) y si es 6/8 (dos tiempos
 * de tres corcheas). Se fijan al principio de esc_arreglar; en 4/4 todo sale como antes */
static int pn = 16, m68;

/* 0.3.10: polimetría. El ciclo de cada capa en pasos (0: el del compás): el arpegio, el grave (contra o escalera) y
 * la secuencia grave dan la vuelta cada N pasos contados desde el principio de la sección, y se desfasan del compás
 * hasta que la sección siguiente los vuelve a alinear. esc_ciclo: el simulador lo fuerza (0: el de la canción) */
int esc_ciclo[3];
int esc_perc68;                 /* el simulador: la percusión del 6/8; 0 solo el bombo (0.3.10.1), 1 la de la 0.3.9, 2 sin */
static int ciclo_de(const esc_cancion *c, int k) { return esc_ciclo[k] ? esc_ciclo[k] : c->arr.ciclo[k]; }

/* ============================================================ patrones === */
static void paso(esc_paso *p, int on, int tono, int oct, int acento, int largo)
{
    p->on = (uint8_t)on;
    p->tono = (uint8_t)tono;
    p->oct = (int8_t)oct;
    p->acento = (uint8_t)acento;
    p->slide = 0;
    p->largo = (uint8_t)largo;
}

/* Ácido (técnica general de secuenciador de bajo: silencios, acentos y ligados; por reglas): 16 semicorcheas con silencios, saltos de octava,
 * acentos y ligados; la segunda mitad repite la primera con un cambio (insistencia). */
static void patron_acido(est_rng *r, int grave, esc_patron *pt)
{
    static const float TONO[4] = {0.50f, 0.10f, 0.20f, 0.20f};
    static const float TONO_G[4] = {0.60f, 0.0f, 0.25f, 0.15f};
    int intento, i;
    for (intento = 0; intento < 30; intento++) {
        int silencios = 0, acentos = 0;
        for (i = 0; i < pn / 2; i++) {
            int on = i == 0 || est_frand(r) < 0.68f;
            int tono = i == 0 ? 0 : est_pick(r, grave ? TONO_G : TONO, 4);
            int oct = est_frand(r) < 0.22f ? 1 : (grave && est_frand(r) < 0.10f ? -1 : 0);
            paso(&pt->p[i], on, tono, i == 0 ? 0 : oct, est_frand(r) < 0.28f, 1);
        }
        for (i = pn / 2; i < pn; i++) {                   /* repetición con cambio */
            pt->p[i] = pt->p[i - pn / 2];
            if (est_frand(r) < 0.25f) {
                pt->p[i].on = (uint8_t)(i != pn / 2 && !pt->p[i].on);
                pt->p[i].oct = (int8_t)(pt->p[i].oct ? 0 : 1);
            }
        }
        for (i = 0; i < pn; i++) {
            silencios += !pt->p[i].on;
            acentos += pt->p[i].on && pt->p[i].acento;
            if (pt->p[i].on && pt->p[(i + 1) % pn].on && est_frand(r) < 0.22f &&
                (pt->p[i].tono != pt->p[(i + 1) % pn].tono || pt->p[i].oct != pt->p[(i + 1) % pn].oct))
                pt->p[i].slide = 1;
            if (pt->p[i].on && !pt->p[(i + 1) % pn].on && est_frand(r) < 0.3f) pt->p[i].largo = 2;
        }
        if (silencios >= 3 * pn / 16 && silencios <= 7 * pn / 16 && acentos >= 2) break;
    }
}

/* Puerta (inspirado en los arpegios con puerta del trance, por reglas): casi todas las semicorcheas, cortas, con
 * huecos euclidianos; una célula de 2 o 4 tonos que empieza en la raíz; acentos a contratiempo. */
static void patron_puerta(est_rng *r, int grave, esc_patron *pt)
{
    int k = (grave ? 8 : 10) + est_irand(r, 4), rot = est_irand(r, 16), L = est_frand(r) < 0.4f ? 2 : 4, cel[4], i;
    int oct_alto = est_frand(r) < 0.5f;
    cel[0] = 0;
    for (i = 1; i < L; i++) {
        static const float W[4] = {0.15f, 0.25f, 0.30f, 0.30f};
        static const float WG[4] = {0.30f, 0.0f, 0.25f, 0.45f};
        do { cel[i] = est_pick(r, grave ? WG : W, 4); } while (cel[i] == cel[i - 1]);
    }
    for (i = 0; i < 16; i++) {
        int on = i == 0 || euclides(k, 16, rot, i);
        int oct = oct_alto && !grave && i % 8 == 6;
        paso(&pt->p[i], on, cel[i % L], oct, i % 4 == 2, 1);
    }
}

/* Rodante: una célula de 3 (o 5) tonos sobre 16 semicorcheas: el acento cae cada 4 y la célula cada 3, y el dibujo
 * "rueda" (3 contra 4). */
static void patron_rodante(est_rng *r, esc_patron *pt)
{
    int L = est_frand(r) < 0.7f ? 3 : 5, cel[5], i;
    cel[0] = 0;
    for (i = 1; i < L; i++) {
        static const float W[4] = {0.15f, 0.30f, 0.30f, 0.25f};
        do { cel[i] = est_pick(r, W, 4); } while (cel[i] == cel[i - 1]);
    }
    for (i = 0; i < 16; i++) paso(&pt->p[i], 1, cel[i % L], 0, i % 4 == 0, 1);
}

/* Eco: pocas corcheas (euclidianas) con notas largas; al tocar, cada una repite a corchea con puntillo (eco de
 * cinta), más baja. Para Etéreo. */
static void patron_eco(est_rng *r, int grave, esc_patron *pt)
{
    static const float W[4] = {0.20f, 0.30f, 0.30f, 0.20f};
    static const float WG[4] = {0.70f, 0.0f, 0.10f, 0.20f};
    int k = 2 + est_irand(r, 3), rot = est_irand(r, 8), i;
    for (i = 0; i < 16; i++) {
        int on = i % 2 == 0 && euclides(k, 8, rot, i / 2);
        paso(&pt->p[i], on, est_pick(r, grave ? WG : W, 4), 0, 0, 2);
    }
    for (i = 0; i < 16 && !pt->p[i].on; i++) {}
    if (i < 16) pt->p[i].acento = 1;
}

/* 0.3.9: los arpegios en 6/8 (12 semicorcheas, dos tiempos de tres corcheas). Rodante: corcheas, una célula de 3
 * tonos que vuelve en cada tiempo (o semicorcheas, de 6); puerta: casi todas las semicorcheas, euclidianas, acento a
 * mitad del tiempo; eco: pocas corcheas. El acento, en el 1 y en el 4 */
static void patron_68(est_rng *r, int estilo, int grave, esc_patron *pt)
{
    static const float W[4] = {0.15f, 0.30f, 0.30f, 0.25f};
    static const float WG[4] = {0.40f, 0.0f, 0.35f, 0.25f};
    int i, cel[6], L;
    for (i = 0; i < 12; i++)
        paso(&pt->p[i], 0, 0, 0, 0, 1);
    if (estilo == ARP_RODANTE || estilo == ARP_ACIDO) {
        const int semis = estilo == ARP_ACIDO || est_frand(r) < 0.3f;
        L = semis ? 6 : 3;
        cel[0] = 0;
        for (i = 1; i < L; i++)
            do { cel[i] = est_pick(r, grave ? WG : W, 4); } while (cel[i] == cel[i - 1]);
        for (i = 0; i < 12; i++) {
            const int on = semis || i % 2 == 0, j = semis ? i % 6 : (i / 2) % 3;
            paso(&pt->p[i], on, cel[j], estilo == ARP_ACIDO && !grave && j == 4 && est_frand(r) < 0.5f, i % 6 == 0, 1);
        }
        if (estilo == ARP_ACIDO)                /* el ácido, con huecos y algún ligado */
            for (i = 1; i < 12; i++) {
                if (i % 6 && est_frand(r) < 0.25f) pt->p[i].on = 0;
                if (pt->p[i].on && est_frand(r) < 0.15f) pt->p[i].slide = 1;
            }
    } else if (estilo == ARP_PUERTA) {
        const int k = (grave ? 6 : 8) + est_irand(r, 3), rot = est_irand(r, 12);
        L = est_frand(r) < 0.6f ? 3 : 2;
        cel[0] = 0;
        for (i = 1; i < L; i++)
            do { cel[i] = est_pick(r, grave ? WG : W, 4); } while (cel[i] == cel[i - 1]);
        for (i = 0; i < 12; i++)
            paso(&pt->p[i], i == 0 || i == 6 || euclides(k, 12, rot, i), cel[i % L], 0, i % 6 == 3, 1);
    } else {                                    /* eco: 2-4 corcheas, largas */
        const int k = 2 + est_irand(r, 3), rot = est_irand(r, 6);
        for (i = 0; i < 12; i++)
            paso(&pt->p[i], i % 2 == 0 && euclides(k, 6, rot, i / 2), est_pick(r, grave ? WG : W, 4), 0, 0, 2);
        for (i = 0; i < 12 && !pt->p[i].on; i++) {}
        if (i < 12) pt->p[i].acento = 1;
    }
}

static void gen_patron(est_rng *r, int estilo, int grave, esc_patron *pt)
{
    pt->estilo = (uint8_t)estilo;
    if (m68) patron_68(r, estilo, grave, pt);
    else if (estilo == ARP_ACIDO) patron_acido(r, grave, pt);
    else if (estilo == ARP_PUERTA) patron_puerta(r, grave, pt);
    else if (estilo == ARP_RODANTE) patron_rodante(r, pt);
    else patron_eco(r, grave, pt);
    pt->base = (uint8_t)(grave ? 31 : estilo == ARP_ECO ? 67 : 57);
}

/* variante del estribillo: un poco más densa y con alguna octava arriba */
static void variar_patron(est_rng *r, const esc_patron *a, esc_patron *b)
{
    int i, encendidos = 0;
    *b = *a;
    for (i = 0; i < pn; i++) {
        if (b->p[i].on && est_frand(r) < 0.2f && b->p[i].oct == 0) b->p[i].oct = 1;
        if (!b->p[i].on && encendidos < 2 && est_frand(r) < 0.35f && (b->estilo != ARP_ECO || i % 2 == 0)) {
            b->p[i].on = 1;
            b->p[i].tono = (uint8_t)(i % 3 == 0 ? 0 : 2);
            encendidos++;
        }
    }
}

/* ========================================================= percusión === */
/* 0.3.10 (idea de Carlos; MP3 de estudio 0.3.10): la polimetría, en algunas Pulso e Hipnóticas en 4/4: el arpegio
 * medio, el grave o los dos dan la vuelta cada 10, 12 o 14 pasos contra los 16 del compás, que el bajo, los acordes
 * y la percusión siguen marcando. Flujo propio (17): lo demás de la canción no cambia */
static void gen_poli(esc_cancion *c)
{
    static const uint8_t CA[3] = {12, 14, 10}, CG[3] = {12, 10, 14};
    esc_arreglo *a = &c->arr;
    est_rng r;
    int arp, grave, modo;
    a->ciclo[0] = a->ciclo[1] = a->ciclo[2] = 0;
    if (!(c->perfil & ESC_POLI) || !c->fase2 || c->estilo == EST_ETEREO || ESC_CB(c) != 16) return;
    est_rng_init(&r, c->semilla, 17);
    if (est_frand(&r) >= (c->caracter == CAR_HIPNOTICO ? 0.7f : 0.55f)) return;   /* 0.3.10.2: más (antes 0,5 y 0,35) */
    arp = a->arp[0].estilo != ARP_NO;
    grave = a->seq.estilo != ARP_NO ? 2 : (a->escalera || a->contra_en != CONTRA_NO) ? 1 : -1;
    {
        const float y = est_frand(&r);
        modo = y < 0.4f ? 0 : y < 0.8f ? 1 : 2;     /* el medio, el grave o los dos */
    }
    if (modo == 0 && !arp) modo = 1;
    if (modo >= 1 && grave < 0) modo = 0;
    if (modo == 0 && !arp) return;
    if (modo == 2 && !arp) modo = 1;
    if (modo == 2) {                                 /* los dos, en ciclos distintos */
        const int k = est_irand(&r, 2);
        a->ciclo[0] = k ? 14 : 12;
        a->ciclo[grave] = k ? 12 : 10;
    } else if (modo == 0)
        a->ciclo[0] = CA[est_irand(&r, 3)];
    else
        a->ciclo[grave] = CG[est_irand(&r, 3)];
}

static void gen_percusion(est_rng *r, esc_arreglo *a)
{
    int i, v;
    for (v = 0; v < GOLPE_N; v++) a->golpes[v] = 0;
    a->acentos = 0;
    if (m68) {                                          /* 0.3.9: en 6/8, el bombo en el 1 (y el 4), las corcheas */
        if (a->perc == PERC_NO) return;
        a->golpes[GOLPE_BOMBO] = 1u;
        a->acentos = 1u;
        if (a->perc != PERC_LATIDO || est_frand(r) < 0.5f) a->golpes[GOLPE_BOMBO] |= 1u << 6;
        if (a->perc == PERC_DOBLE) {                    /* el golpe flojo, una corchea después */
            a->golpes[GOLPE_BOMBO] |= 1u << 2;
            if (est_frand(r) < 0.5f) a->golpes[GOLPE_BOMBO] |= 1u << 8;
        }
        if (a->perc == PERC_CAJA) {
            a->acentos |= 1u << 6;
            a->golpes[GOLPE_CLAVES] = 1u << 6;          /* el 4, como la caja */
            for (i = 0; i < 12; i += 2) a->golpes[GOLPE_MARACAS] |= (uint16_t)(1u << i);   /* las corcheas */
            if (est_frand(r) < 0.5f) {
                const int k = 3 + est_irand(r, 3), rot = est_irand(r, 12);
                for (i = 0; i < 12; i++) if (euclides(k, 12, rot, i)) a->golpes[GOLPE_CONGA] |= (uint16_t)(1u << i);
            }
        } else if (est_frand(r) < 0.4f) {
            for (i = 2; i < 12; i += 2) if (i != 6) a->golpes[GOLPE_MARACAS] |= (uint16_t)(1u << i);
        }
        return;
    }
    if (a->perc == PERC_LATIDO) {                      /* §5: bombo suave, euclidiano y escaso */
        int k = 2 + est_irand(r, 2);
        for (i = 0; i < 16; i++) if (euclides(k, 16, 0, i)) a->golpes[GOLPE_BOMBO] |= (uint16_t)(1u << i);
        a->acentos = 1;
    } else if (a->perc == PERC_DOBLE) {                /* doble latido: golpe fuerte + golpe flojo 3 pasos después */
        int medio = est_frand(r) < 0.5f, d = est_frand(r) < 0.7f ? 3 : 2;
        a->golpes[GOLPE_BOMBO] = (uint16_t)((1u << 0) | (1u << d));
        a->acentos = 1;
        if (medio) {
            a->golpes[GOLPE_BOMBO] |= (uint16_t)((1u << 8) | (1u << (8 + d)));
            a->acentos |= 1u << 8;
        }
        if (est_frand(r) < 0.4f) {                     /* a veces, maracas muy suaves */
            int k = 5 + est_irand(r, 3), rot = est_irand(r, 16);
            for (i = 0; i < 16; i++) if (euclides(k, 16, rot, i)) a->golpes[GOLPE_MARACAS] |= (uint16_t)(1u << i);
        }
    } else if (a->perc == PERC_CAJA) {                 /* §5: dos "estilos" de reglas euclidianas sumados */
        static const uint8_t KMIN[GOLPE_N] = {2, 3, 6, 3, 2}, KVAR[GOLPE_N] = {3, 3, 5, 4, 2};
        int estilo;
        for (estilo = 0; estilo < 2; estilo++) {
            int voces = 0;
            for (v = 0; v < GOLPE_N; v++) {
                int k, rot;
                if (v != GOLPE_BOMBO && (voces >= 2 || est_frand(r) < 0.5f)) continue;
                if (v != GOLPE_BOMBO) voces++;
                k = KMIN[v] + est_irand(r, KVAR[v]);
                rot = v == GOLPE_BOMBO ? 0 : est_irand(r, 16);
                for (i = 0; i < 16; i++) if (euclides(k, 16, rot, i)) a->golpes[v] |= (uint16_t)(1u << i);
            }
        }
        a->acentos = (uint16_t)((1u << 0) | (1u << 8));
    }
}

int esc_golpes(const esc_cancion *c, int t, uint8_t *golpe, uint8_t *vel)
{
    int i = ((t % ESC_CB(c)) + ESC_CB(c)) % ESC_CB(c), v, n = 0;
    static const uint8_t VEL[GOLPE_N] = {78, 52, 34, 50, 40};
    if (c->arr.perc == PERC_NO || !esc_capa_activa(c, CAPA_PERC, t)) return 0;
    for (v = 0; v < GOLPE_N; v++) {
        if (!(c->arr.golpes[v] & (1u << i))) continue;
        golpe[n] = (uint8_t)v;
        vel[n] = (uint8_t)(VEL[v] + ((c->arr.acentos & (1u << i)) ? 18 : 0));
        if (c->arr.perc == PERC_DOBLE && v == GOLPE_BOMBO && !(c->arr.acentos & (1u << i))) vel[n] = 58;
        n++;
    }
    return n;
}

/* ================================================ notas de arpegio y secuencia === */
/* el tono del paso sobre el acorde que suena: raíz (para la secuencia grave, el bajo) e intervalo por encima */
static int intervalo_tono(const esc_evento_acorde *e, int grave, int tono, int *raiz)
{
    uint8_t pcs[4];
    esc_tonos(e->ac, pcs);
    *raiz = grave ? e->bajo : pcs[0];
    if (tono == 0) return 0;
    if (tono == 1 && !grave) return mod12(pcs[1] - *raiz);
    if (tono == 2) return mod12(pcs[2] - *raiz);
    return 12;
}

static int nota_paso(const esc_cancion *c, const esc_patron *pt, const esc_evento_acorde *e, int grave,
                     int tono, int oct, int t, int dur)
{
    int raiz, iv = intervalo_tono(e, grave, tono, &raiz), base = pt->base, R, n, k, s;
    R = base + mod12(c->tonica_pc + raiz - base);         /* la raíz, en [base, base + 11] */
    n = R + iv + 12 * oct;
    s = raiz + iv;                                        /* semitonos desde la tónica de la canción */
    if (grave && n > 50) n -= 12;
    /* que no choque con la melodía mientras dura, ni con el retardo del pad */
    for (k = 0; k < dur; k++) {
        const esc_nota *m = mel_en(c, t + k);
        if (m && choca(c->tonica + m->semi, n)) return -1;
    }
    if (e->retardo && t < e->ini + e->ret_dur) {
        int rz = ESC_VOCAB[e->ac.id].raiz + e->ac.trans;
        int res = e->retardo == RET_43 ? rz + (ESC_VOCAB[e->ac.id].mayor ? 4 : 3) : rz;
        int sus = e->retardo == RET_43 ? rz + 5 : rz + 2;
        if (mod12(s - res) == 0 || choca(s, sus)) return -1;
    }
    return n;
}

/* 0.2.13.2 (Carlos: el arpegio se cortaba ~1 s en la canción 5): si todos los tonos del acorde chocan con la
 * melodía, el arpegio callaba. 0.2.13.3 (Carlos: que los arpegios vayan siempre en la escala): ahora toca la nota de la
 * escala que suena (la local del acorde, la misma de la melodía) más cercana a la que quería, que no choque con la
 * melodía ni la doble; en 0.2.13.2 doblaba la de la melodía y se oía como si bajara el volumen. -1 si no hay. */
static int nota_de_escala(const esc_cancion *c, const esc_evento_acorde *e, int quiere, int t, int dur)
{
    uint8_t esc[7];
    int d, k, mejor = -1, dist = 99;
    esc_escala_local(c, e->ac, esc);
    for (d = -6; d <= 6; d++) {
        const int n = quiere + d, pc = mod12(n - c->tonica);
        int ok = 0, i;
        for (i = 0; i < 7; i++)
            if (mod12(esc[i]) == pc) ok = 1;
        for (k = 0; ok && k < dur; k++) {
            const esc_nota *m = mel_en(c, t + k);
            if (m && (choca(c->tonica + m->semi, n) || mod12(c->tonica + m->semi - n) == 0)) ok = 0;
        }
        if (ok && (d < 0 ? -d : d) < dist) mejor = n, dist = d < 0 ? -d : d;
    }
    return mejor;
}

/* la nota que el paso quería, sin mirar la melodía (para buscar la vecina de la escala) */
static int nota_querida(const esc_cancion *c, const esc_patron *pt, const esc_evento_acorde *e, int tono, int oct)
{
    int raiz, iv = intervalo_tono(e, 0, tono, &raiz);
    return pt->base + mod12(c->tonica_pc + raiz - pt->base) + iv + 12 * oct;
}

int esc_nota_arreglo(const esc_cancion *c, int voz, int t, int *vel, int *dur, int *slide)
{
    const esc_patron *pt;
    const esc_paso *ps;
    const esc_evento_acorde *e;
    int s, i, compas, n, eco = 0, k, oct, tono;
    static const int ALT[4] = {0, 1, 2, 3};   /* 0.2.13.3: también la 3ª (antes no se probaba) */
    if (voz == 3 && c->arr.escalera) {                  /* 0.3.6: el alto de la escalera */
        if (t < c->arr.esc_a || t >= c->arr.esc_afin) return 0;
        if (c->arr.escalera == ESCALERA_COPIA) {         /* el medio, una octava arriba, algo más suave */
            n = esc_nota_arreglo(c, 0, t, vel, dur, slide);
            if (!n) return 0;
            *vel = *vel > 14 ? *vel - 12 : 2;
            return n + 12;
        }
    }
    if (voz == 3) {                                     /* 0.2.12: el arpegio alto */
        int tipo;
        if (!c->arr.escalera) {
            if (!c->arr.alto_en || !esc_capa_activa(c, CAPA_ARP, t)) return 0;
            s = seccion_de(c, t);
            tipo = c->sec[s].tipo;
            if (tipo == SEC_INICIO || tipo == SEC_FINAL || 5 * s < 2 * c->nsec) return 0;
        }
        ps = &c->arr.alto.p[((t % ESC_CB(c)) + ESC_CB(c)) % ESC_CB(c)];
        if (!ps->on) return 0;
        *dur = ps->largo;
        if (t + *dur > c->total) *dur = c->total - t;
        if (*dur < 1) return 0;
        e = esc_acorde_en(c, t);
        if (e->ini + e->dur < t + *dur) *dur = e->ini + e->dur - t;
        if (*dur < 1) *dur = 1;
        *slide = 0;
        n = nota_paso(c, &c->arr.alto, e, 0, ps->tono, 1, t, *dur);
        for (k = 0; k < 4 && n < 0; k++)
            if (ALT[k] != ps->tono) n = nota_paso(c, &c->arr.alto, e, 0, ALT[k], 1, t, *dur);
        if (n < 0) n = nota_de_escala(c, e, nota_querida(c, &c->arr.alto, e, ps->tono, 1), t, *dur);
        if (n < 0) return 0;
        *vel = 80;                                      /* 0.2.12.1: más presente (antes 70, -6 con la melodía) */
        if (mel_en(c, t)) *vel -= 3;                    /* arriba, cerca de la melodía: un poco más bajo con ella */
        return n;
    }
    if (voz == 2 && c->arr.escalera) {                  /* 0.3.6: el grave de la escalera: un bajo con la nota del bajo */
        static const int ALTG[3] = {0, 3, 2};
        if (t < c->arr.esc_g) return 0;
        ps = &c->arr.contra.p[ciclo_de(c, 1) ? (t - c->sec[seccion_de(c, t)].ini) % ciclo_de(c, 1)
                                           : ((t % ESC_CB(c)) + ESC_CB(c)) % ESC_CB(c)];
        if (!ps->on) return 0;
        *dur = ps->largo;
        if (t + *dur > c->total) *dur = c->total - t;
        if (*dur < 1) return 0;
        e = esc_acorde_en(c, t);
        if (e->ini + e->dur < t + *dur) *dur = e->ini + e->dur - t;
        if (*dur < 1) *dur = 1;
        *slide = 0;
        n = nota_paso(c, &c->arr.contra, e, 1, ps->tono, -1, t, *dur);
        for (k = 0; k < 3 && n < 0; k++)
            if (ALTG[k] != ps->tono) n = nota_paso(c, &c->arr.contra, e, 1, ALTG[k], -1, t, *dur);
        if (n < 0) return 0;
        while (n > 52) n -= 12;                         /* en el registro del bajo (33-52) */
        while (n < 33) n += 12;
        *vel = ps->acento ? 96 : 78;
        return n;
    }
    if (voz == 2) {                                     /* 0.2.10: el contra-arpegio */
        if (c->arr.contra_en == CONTRA_NO || !esc_capa_activa(c, CAPA_ARP, t)) return 0;
        s = seccion_de(c, t);
        if (c->arr.contra_en == CONTRA_ESTRIBILLOS && c->sec[s].tipo != SEC_ESTRIBILLO) return 0;
        ps = &c->arr.contra.p[ciclo_de(c, 1) ? (t - c->sec[s].ini) % ciclo_de(c, 1)
                                           : ((t % ESC_CB(c)) + ESC_CB(c)) % ESC_CB(c)];
        if (!ps->on) return 0;
        *dur = 1;
        *slide = 0;
        e = esc_acorde_en(c, t);
        n = nota_paso(c, &c->arr.contra, e, 0, ps->tono, -1, t, 1);
        for (k = 0; k < 4 && n < 0; k++)
            if (ALT[k] != ps->tono) n = nota_paso(c, &c->arr.contra, e, 0, ALT[k], -1, t, 1);
        if (n < 0) n = nota_de_escala(c, e, nota_querida(c, &c->arr.contra, e, ps->tono, -1), t, 1);
        if (n < 0) return 0;
        *vel = ps->acento ? 86 : 66;
        if (mel_en(c, t)) *vel -= 2;
        return n;
    }
    if (!esc_capa_activa(c, voz ? CAPA_SEQ : CAPA_ARP, t)) return 0;
    s = seccion_de(c, t);
    pt = voz ? &c->arr.seq : &c->arr.arp[c->sec[s].tipo == SEC_ESTRIBILLO];
    if (pt->estilo == ARP_NO) return 0;
    {
        const int largo = voz && c->arr.seq15 ? 15 : 16;   /* 0.2.28: la secuencia, cada 15 pasos desde la sección */
        const int cy = ciclo_de(c, voz ? 2 : 0);
        i = cy ? (t - c->sec[s].ini) % cy
            : largo == 15 ? (t - c->sec[s].ini) % 15 : ((t % ESC_CB(c)) + ESC_CB(c)) % ESC_CB(c);   /* 0.3.9: o 12, en 3/4 */
    }
    compas = (t - c->sec[s].ini) / ESC_CB(c);
    ps = &pt->p[i];
    /* cada 4 compases, el último tiempo repite el anterior una octava arriba (variación de relleno) */
    oct = ps->oct;
    if (compas % 4 == 3 && i >= ESC_CB(c) - (c->metro == METRO_68 ? 6 : 4) && pt->estilo != ARP_ECO && !(voz && c->arr.seq15) &&
        !ciclo_de(c, voz ? 2 : 0)) {
        ps = &pt->p[i - (c->metro == METRO_68 ? 6 : 4)];   /* (0.3.9: en 6/8, el último tiempo repite el anterior) */
        if (!voz) oct = ps->oct + 1 > 1 ? 1 : ps->oct + 1;
    }
    if (!ps->on) {
        if (pt->estilo != ARP_ECO) return 0;
        /* eco de cinta: la nota de hace una corchea con puntillo (6 pasos), o de hace dos (12), más baja */
        for (k = 1; k <= 2 && !eco; k++) {
            const int L = ciclo_de(c, voz ? 2 : 0) ? ciclo_de(c, voz ? 2 : 0) : voz && c->arr.seq15 ? 15 : ESC_CB(c);   /* (0.3.10) */
            int j = ((i - 6 * k) % L + L) % L;
            if (pt->p[j].on && !(i % 2) && esc_capa_activa(c, voz ? CAPA_SEQ : CAPA_ARP, t - 6 * k)) {
                ps = &pt->p[j];
                oct = ps->oct;
                eco = k;
            }
        }
        if (!eco) return 0;
    }
    *dur = ps->largo;
    if (t + *dur > c->total) *dur = c->total - t;
    if (*dur < 1) return 0;
    e = esc_acorde_en(c, t);
    if (e->ini + e->dur < t + *dur) *dur = e->ini + e->dur - t;   /* no cruza el cambio de acorde */
    if (*dur < 1) *dur = 1;
    tono = ps->tono;
    n = nota_paso(c, pt, e, voz, tono, oct, t, *dur);
    for (k = 0; k < 4 && n < 0; k++)                    /* si choca, otro tono del acorde */
        if (ALT[k] != tono) n = nota_paso(c, pt, e, voz, ALT[k], oct, t, *dur);
    if (n < 0 && !voz) n = nota_de_escala(c, e, nota_querida(c, pt, e, tono, oct), t, *dur);   /* (la secuencia grave hace de bajo: calla) */
    if (n < 0) return 0;
    *slide = ps->slide && pt->estilo == ARP_ACIDO && !eco;
    *vel = voz ? (ps->acento ? 104 : 80) : (ps->acento ? 92 : 68);
    if (pt->estilo == ARP_ECO) *vel = 70;
    if (eco) *vel = eco == 1 ? 40 : 22;
    if (!voz && mel_en(c, t)) *vel -= 2;               /* debajo de la melodía (§6.2); 0.2.1.1: -6; 0.2.2.1: -2 (se perdía) */
    if (*vel < 1) *vel = 1;
    return n;
}

/* ============================================================== efectos === */
static int es_ruido(int tipo) { return tipo <= FX_CAIDA; }

/* añade un efecto: como mucho uno de ruido y uno cósmico a la vez (2 en total, §4.2); un ruido que se solapa recorta
 * al anterior */
static void poner_fx(esc_cancion *c, int tipo, int ini, int dur, int nota, int fuerza)
{
    esc_arreglo *a = &c->arr;
    int i;
    if (a->nfx >= ESC_MAXFX || dur < 1 || ini < 0 || ini >= c->total) return;
    if (ini + dur > c->total) dur = c->total - ini;
    if (!esc_capa_activa(c, es_ruido(tipo) ? CAPA_RUIDO : CAPA_COSMICO, ini)) return;
    for (i = 0; i < a->nfx; i++) {
        esc_fx *f = &a->fx[i];
        if (es_ruido(f->tipo) != es_ruido(tipo)) continue;
        if (f->ini < ini + dur && ini < f->ini + f->dur) {
            if (!es_ruido(tipo) || f->ini >= ini) return;       /* cósmicos: no se pisan */
            f->dur = (int16_t)(ini - f->ini);                   /* el ruido anterior se recorta */
        }
    }
    a->fx[a->nfx].tipo = (uint8_t)tipo;
    a->fx[a->nfx].ini = (int16_t)ini;
    a->fx[a->nfx].dur = (int16_t)dur;
    a->fx[a->nfx].nota = (int8_t)nota;
    a->fx[a->nfx].fuerza = (uint8_t)fuerza;
    a->nfx++;
}

/* un compás sin notas de melodía (para no tapar una frase, §4.2) */
static int compas_libre(const esc_cancion *c, int t0)
{
    int i;
    for (i = 0; i < c->nmel; i++)
        if (c->mel[i].ini < t0 + ESC_CB(c) && c->mel[i].ini + c->mel[i].dur > t0) return 0;
    return 1;
}

static int nota_cosmica(est_rng *r, const esc_cancion *c)
{
    if (est_frand(r) < 0.6f) return 72 + est_irand(r, 24);            /* libre (§4.2) */
    return c->tonica + 12 + esc_semi_grado(c, 0, est_irand(r, 7));     /* o en el modo */
}

static void gen_efectos(est_rng *r, esc_cancion *c)
{
    int s, etereo = c->estilo == EST_ETEREO, deriva = c->caracter == CAR_DERIVA, B = ESC_CB(c);   /* 0.3.9: B, el compás */
    for (s = 0; s < c->nsec; s++) {
        const esc_seccion *se = &c->sec[s];
        int ini = se->ini, L = se->compases * B, fin = ini + L, tipo = se->tipo, k;
        /* lecho de ruido: viento en Inicio y Final; olas en Etéreo cada 4-8 compases en Inicio, Puente y Final */
        if (tipo == SEC_INICIO || tipo == SEC_FINAL) poner_fx(c, FX_VIENTO, ini, L, 0, etereo ? 70 : 55);
        if (etereo && (tipo == SEC_INICIO || tipo == SEC_PUENTE || tipo == SEC_FINAL || deriva))   /* 0.3.0: la Deriva, en todas */
            for (k = ini + B * est_irand(r, 2); k < fin - 2 * B; k += B * (4 + est_irand(r, 5)))
                poner_fx(c, FX_OLAS, k, B * (2 + est_irand(r, 2)), 0, 60 + est_irand(r, 30));
        /* subida de ruido antes del estribillo; caída al empezar el puente y el final */
        if (s + 1 < c->nsec && c->sec[s + 1].tipo == SEC_ESTRIBILLO && est_frand(r) < 0.6f) {
            int d = B * (etereo ? 2 : 1 + est_irand(r, 2));
            poner_fx(c, FX_SUBIDA, fin - d, d, 0, 90);
        }
        if ((tipo == SEC_PUENTE || tipo == SEC_FINAL) && est_frand(r) < 0.5f)
            poner_fx(c, FX_CAIDA, ini, B * (1 + est_irand(r, 2)), 0, 85);
        /* cósmicos: en un Inicio de efectos, 2-4; en las demás secciones, uno con P 0,5 en un compás sin melodía */
        if (tipo == SEC_INICIO && c->arr.inicio == INI_EFECTOS) {
            int n = 2 + est_irand(r, 3);
            for (k = 0; k < n; k++) {
                static const float W[FX_N] = {0, 0, 0, 0, 0.2f, 0.3f, 0.3f, 0.2f};
                int tp = est_pick(r, W, FX_N), t0 = ini + B * est_irand(r, se->compases);
                int d = tp == FX_SONDA ? 32 : tp == FX_METEORITOS ? 16 + B * est_irand(r, 2) : 4 + 4 * est_irand(r, 2);
                poner_fx(c, tp, t0, d, nota_cosmica(r, c), 70 + est_irand(r, 30));
            }
        } else if (est_frand(r) < (deriva ? 0.9f : 0.5f)) {   /* 0.3.0: la Deriva, casi en cada sección */
            static const float WE[FX_N] = {0, 0, 0, 0, 0.10f, 0.35f, 0.30f, 0.25f};
            static const float WP[FX_N] = {0, 0, 0, 0, 0.40f, 0.20f, 0.30f, 0.10f};
            int tp = est_pick(r, etereo ? WE : WP, FX_N), intento;
            for (intento = 0; intento < 8; intento++) {
                int t0 = ini + B * est_irand(r, se->compases);
                if (!compas_libre(c, t0)) continue;
                poner_fx(c, tp, t0 + 4 * est_irand(r, 3),
                         tp == FX_SONDA ? 24 : tp == FX_METEORITOS ? 16 : 4 + 4 * est_irand(r, 2),
                         nota_cosmica(r, c), 60 + est_irand(r, 30));
                break;
            }
        }
    }
}

/* 0.4.1 (estudio; Carlos: "muchas canciones estan como vacias, creo que necesitarian algo mas de efectos"): más
 * efectos, después de los de siempre y con su propio flujo (20): lo demás no cambia. Medido antes (Medio): un
 * cósmico por minuto, y el 85-95 % del tiempo sin ningún efecto (salvo la Deriva). Ahora: cósmicos en cada sección
 * (unos 2-3 por minuto, en compases sin melodía si los hay) y un lecho suave de olas en estrofas y estribillos de los
 * tranquilos; en los rítmicos, la subida antes de cada estribillo y viento suave en el puente */
int esc_mas_fx = 1;                             /* 0.4.1: activado (Carlos lo prueba en el aparato) */
static void gen_efectos_mas(esc_cancion *c)
{
    est_rng r;
    const int etereo = c->estilo == EST_ETEREO, B = ESC_CB(c), car = c->caracter;
    const float rate = car == CAR_DERIVA ? 3.0f : etereo ? 2.5f : 2.0f;   /* cósmicos por minuto */
    const float paso_min = 15.0f / (float)(c->bpm ? c->bpm : 70) / 60.0f;
    int s, k;
    est_rng_init(&r, c->semilla, 20u);
    for (s = 0; s < c->nsec; s++) {
        const esc_seccion *se = &c->sec[s];
        const int ini = se->ini, L = se->compases * B, fin = ini + L, tipo = se->tipo;
        const float x = rate * (float)L * paso_min;
        int n = (int)x + (est_frand(&r) < x - (float)(int)x);
        for (k = 0; k < n; k++) {
            static const float WE[FX_N] = {0, 0, 0, 0, 0.10f, 0.35f, 0.30f, 0.25f};
            static const float WP[FX_N] = {0, 0, 0, 0, 0.40f, 0.20f, 0.30f, 0.10f};
            const int tp = est_pick(&r, etereo ? WE : WP, FX_N);
            int intento, t0 = ini;
            for (intento = 0; intento < 8; intento++) {
                t0 = ini + B * est_irand(&r, se->compases);
                if (compas_libre(c, t0)) break;
            }
            poner_fx(c, tp, t0 + 4 * est_irand(&r, 3), tp == FX_SONDA ? 24 : tp == FX_METEORITOS ? 16 : 4 + 4 * est_irand(&r, 2),
                     nota_cosmica(&r, c), (intento < 8 ? 60 : 45) + est_irand(&r, 25));
        }
        if (etereo && car != CAR_DERIVA && (tipo == SEC_ESTROFA || tipo == SEC_ESTRIBILLO))
            for (k = ini + B * (1 + est_irand(&r, 2)); k < fin - 2 * B; k += B * (6 + est_irand(&r, 5)))
                poner_fx(c, FX_OLAS, k, B * (2 + est_irand(&r, 2)), 0, 40 + est_irand(&r, 16));
        if (!etereo) {
            if (s + 1 < c->nsec && c->sec[s + 1].tipo == SEC_ESTRIBILLO)
                poner_fx(c, FX_SUBIDA, fin - B, B, 0, 80);
            if (tipo == SEC_PUENTE)
                poner_fx(c, FX_VIENTO, ini, L, 0, 40);
        }
    }
}

/* ========================================================= el arreglo === */
static void capa(esc_arreglo *a, int s, int cp, int desde, int hasta)
{
    a->desde[s][cp] = (int8_t)desde;
    a->hasta[s][cp] = (int8_t)hasta;
}


/* 0.2.10: el contra-arpegio. En algunas canciones (con arpegio ácido, de puerta o rodante: el de eco ya tiene sus
 * repeticiones), un segundo arpegio una octava por debajo que toca a contratiempo: un ritmo euclidiano de 3 a 6
 * golpes, girado a donde menos pisa los golpes del primero y los tiempos fuertes. Tonos de raíz, 5ª y octava.
 * Azar propio (flujo 10): no cambia nada del resto de la canción. */
static void gen_contra(esc_cancion *c)
{
    est_rng r;
    esc_arreglo *a = &c->arr;
    const esc_patron *p1 = &a->arp[0];
    int k, rot, mejor = -1, mejor_c = 1000, i, etereo = c->estilo == EST_ETEREO;
    static const float W[4] = {0.45f, 0.0f, 0.35f, 0.20f};
    est_rng_init(&r, c->semilla, 10);
    {                                            /* (sin string.h en el aparato) */
        unsigned char *z = (unsigned char *)&a->contra;
        for (i = 0; i < (int)sizeof a->contra; i++)
            z[i] = 0;
    }
    a->contra_en = CONTRA_NO;
    a->alto_en = 0;                              /* 0.2.12 */
    {
        unsigned char *z = (unsigned char *)&a->alto;
        for (i = 0; i < (int)sizeof a->alto; i++)
            z[i] = 0;
    }
    if (p1->estilo == ARP_NO || p1->estilo == ARP_ECO)
        return;
    if (est_frand(&r) >= (etereo ? 0.35f : 0.5f))
        return;
    a->contra_en = (uint8_t)(est_frand(&r) < 0.5f ? CONTRA_ESTRIBILLOS : CONTRA_SIEMPRE);
    k = 3 + est_irand(&r, 4);
    for (rot = 0; rot < pn; rot++) {             /* el giro que menos pisa: golpes del primero y tiempos */
        int coste = 0;
        for (i = 0; i < pn; i++)
            if (euclides(pn == 16 ? k : k * 3 / 4 + 1, pn, rot, i))
                coste += 2 * (p1->p[i].on != 0) + (i % (m68 ? 6 : 4) == 0) * 3 + (i % 2 == 0);
        coste = coste * 16 + est_irand(&r, pn); /* (a igual coste, al azar) */
        if (coste < mejor_c)
            mejor_c = coste, mejor = rot;
    }
    a->contra.estilo = p1->estilo;
    a->contra.base = p1->base;
    for (i = 0; i < pn; i++) {
        int on = euclides(pn == 16 ? k : k * 3 / 4 + 1, pn, mejor, i);
        paso(&a->contra.p[i], on, on ? est_pick(&r, W, 4) : 0, -1, 0, 1);
    }
    for (i = 0; i < pn && !a->contra.p[i].on; i++) {}
    if (i < pn)
        a->contra.p[i].acento = 1;
    /* 0.2.12 (idea de Carlos): el arpegio alto, una octava por encima del primero, en algunas de estas canciones: pocas
     * notas (2 a 4 por compás, euclidianas, donde menos pisan a los otros dos), más 3ª y 5ª que raíz, alguna larga.
     * Las tiradas van después de las del contra: el contra de cada canción no cambia */
    {
        static const float WA[4] = {0.15f, 0.40f, 0.30f, 0.15f};
        int ka = 2 + est_irand(&r, 3);
        a->alto_en = (uint8_t)(est_frand(&r) < 0.6f);
        mejor = 0, mejor_c = 100000;
        for (rot = 0; rot < pn; rot++) {
            int coste = 0;
            for (i = 0; i < pn; i++)
                if (euclides(ka, pn, rot, i))
                    coste += 2 * (p1->p[i].on != 0) + 3 * (a->contra.p[i].on != 0) + (i % (m68 ? 6 : 4) == 0) * 2;
            coste = coste * 16 + est_irand(&r, pn);
            if (coste < mejor_c)
                mejor_c = coste, mejor = rot;
        }
        a->alto.estilo = p1->estilo;
        a->alto.base = p1->base;
        for (i = 0; i < pn; i++) {
            int on = euclides(ka, pn, mejor, i);
            paso(&a->alto.p[i], on, on ? est_pick(&r, WA, 4) : 0, 1, 0, 1);
        }
        for (i = 0; i < pn; i++)
            if (a->alto.p[i].on && !a->alto.p[(i + 1) % pn].on && est_frand(&r) < 0.4f)
                a->alto.p[i].largo = 2;
        if (!a->alto_en)
            a->alto.estilo = ARP_NO;
    }
}

/* 0.3.0 (v2): la forma que crece. Las capas entran de una en una, cada una en una sección (a mitad de ella), y ninguna
 * se va hasta el final: pad, bajo, arpegio, secuencia y percusión, las que tenga la canción */
static void arreglo_crece(esc_cancion *c, int hay_arp, int hay_seq)
{
    esc_arreglo *a = &c->arr;
    uint8_t cp[5];
    int n = 0, j, s, tramo = c->nsec - 2;
    cp[n++] = CAPA_PAD;
    if (c->caracter == CAR_HIPNOTICO && hay_seq) {      /* el Hipnótico: la secuencia, lo primero tras el pad */
        cp[n++] = CAPA_SEQ;
        if (c->pedal_cancion) cp[n++] = CAPA_BAJO;
        if (hay_arp) cp[n++] = CAPA_ARP;
    } else {
        cp[n++] = CAPA_BAJO;
        if (hay_arp) cp[n++] = CAPA_ARP;
        if (hay_seq) cp[n++] = CAPA_SEQ;
    }
    if (a->perc) cp[n++] = CAPA_PERC;
    if (tramo < 1) return;
    for (s = 0; s + 1 < c->nsec; s++) {
        const int h = c->sec[s].compases / 2;
        for (j = 0; j < n; j++) {
            const int entra = j * tramo / n;
            if (s < entra) capa(a, s, cp[j], -1, 0);
            else capa(a, s, cp[j], s == entra && j > 0 ? h : 0, 0);
        }
        /* la secuencia grave hace de bajo (como en el resto): el bajo largo calla desde que entra, salvo el pedal */
        if (a->desde[s][CAPA_SEQ] >= 0 && !c->pedal_cancion && a->desde[s][CAPA_BAJO] >= 0) {
            if (a->desde[s][CAPA_BAJO] >= a->desde[s][CAPA_SEQ]) a->desde[s][CAPA_BAJO] = -1;
            else a->hasta[s][CAPA_BAJO] = a->desde[s][CAPA_SEQ];
        }
    }
}

/* 0.3.6: la escalera de arpegios (flujo 15). En 1 de cada 3 canciones con arpegio (la mitad, en la forma que crece) */
static void gen_escalera(esc_cancion *c)
{
    static const uint8_t PG[3][16][3] = {        /* el grave: (on, tono, largo) por paso; tono 0 el bajo, 2 la 5ª, 3 la 8ª */
        {{1, 0, 3}, {0}, {0}, {0}, {0}, {0}, {1, 3, 2}, {0}, {1, 0, 3}, {0}, {0}, {0}, {1, 2, 2}, {0}, {0}, {0}},
        {{1, 0, 6}, {0}, {0}, {0}, {0}, {0}, {0}, {0}, {1, 2, 4}, {0}, {0}, {0}, {1, 0, 2}, {0}, {1, 3, 2}, {0}},
        {{1, 0, 2}, {0}, {0}, {1, 0, 2}, {0}, {0}, {1, 2, 2}, {0}, {1, 0, 2}, {0}, {0}, {1, 3, 2}, {0}, {0}, {1, 2, 2}, {0}},
    };
    est_rng r;
    const uint8_t (*PGX)[3];
    esc_arreglo *a = &c->arr;
    int s, i, pg, g = -1, m = -1, al = -1, fin = c->total;
    est_rng_init(&r, c->semilla, 15);
    a->escalera = ESCALERA_NO;
    if (a->arp[0].estilo == ARP_NO || c->nsec < 4) return;
    if (est_frand(&r) >= (c->crece ? 0.5f : 0.33f)) return;
    for (s = 0; s < c->nsec; s++) if (c->sec[s].tipo == SEC_FINAL) fin = c->sec[s].ini;
    /* el grave, 2 compases antes de la primera sección después del inicio; el medio, en la siguiente sección; el
     * alto, en la primera sección que empieza pasada la mitad (antes del final) */
    g = c->sec[1].ini - 2 * ESC_CB(c) > 0 ? c->sec[1].ini - 2 * ESC_CB(c) : 0;
    m = c->sec[2].ini;
    for (s = 3; s < c->nsec; s++)
        if (c->sec[s].tipo != SEC_FINAL && 2 * c->sec[s].ini >= c->total) { al = c->sec[s].ini; break; }
    if (m >= fin) return;
    a->escalera = (uint8_t)(est_frand(&r) < 0.5f ? ESCALERA_CONTRA : ESCALERA_COPIA);
    if (a->escalera == ESCALERA_CONTRA && a->alto.estilo == ARP_NO) {
        /* el contrapunto, si la canción no tenía alto: 3 o 4 notas por compás donde el medio calla, más 3ª y 5ª */
        const esc_patron *p1 = &a->arp[0];
        int ka = 3 + est_irand(&r, 2), rot, mejor = 0, mejor_c = 100000;
        for (rot = 0; rot < pn; rot++) {
            int coste = 0;
            for (i = 0; i < pn; i++)
                if (euclides(ka, pn, rot, i)) coste += 3 * (p1->p[i].on != 0) + (i % (m68 ? 6 : 4) == 0);
            if (coste < mejor_c) mejor_c = coste, mejor = rot;
        }
        a->alto.estilo = p1->estilo;
        a->alto.base = p1->base;
        for (i = 0; i < pn; i++) {
            const int on = euclides(ka, pn, mejor, i);
            paso(&a->alto.p[i], on, on ? 1 + est_irand(&r, 2) : 0, 1, 0, on && est_frand(&r) < 0.3f ? 2 : 1);
        }
    }
    a->esc_g = (int16_t)g;
    a->esc_m = (int16_t)m;
    a->esc_a = (int16_t)(al >= 0 ? al : c->total);
    a->esc_afin = (int16_t)fin;                         /* en el final se van: el alto al empezar, */
    a->esc_mfin = (int16_t)(fin + (c->total - fin) / 2 / ESC_CB(c) * ESC_CB(c));   /* el medio a mitad; el grave cierra */
    pg = est_irand(&r, 3);
    {
        static const uint8_t PG68[16][3] = {   /* 0.3.9: en 6/8, la raíz en el 1, la 5ª en el 4 y la 8ª al final */
            {1, 0, 6}, {0}, {0}, {0}, {0}, {0}, {1, 2, 4}, {0}, {0}, {0}, {1, 3, 2}, {0}, {0}, {0}, {0}, {0}};
        PGX = m68 ? PG68 : PG[pg];
    }
    a->contra.estilo = a->arp[0].estilo;
    a->contra.base = a->arp[0].base;
    for (i = 0; i < pn; i++)                    /* (con secuencia grave, ella es el peldaño de abajo: sin otro bajo) */
        paso(&a->contra.p[i], a->seq.estilo == ARP_NO && PGX[i][0], PGX[i][1], -1, i == 0, PGX[i][2] ? PGX[i][2] : 1);
}

void esc_arreglar(esc_cancion *c)
{
    est_rng r, r2;
    esc_arreglo *a = &c->arr;
    int s, k, etereo = c->estilo == EST_ETEREO, hay_arp, hay_seq, primera_estrofa = 1, car = c->caracter;
    est_rng_init(&r, c->semilla, 2);
    est_rng_init(&r2, c->semilla, 13);              /* 0.3.0: lo del v2, aparte */
    pn = ESC_CB(c);                                     /* 0.3.9: el compás */
    m68 = c->metro == METRO_68;
    for (s = 0; s < ESC_MAXSEC; s++)
        for (k = 0; k < CAPA_N; k++) { a->desde[s][k] = -1; a->hasta[s][k] = 0; }
    a->nfx = 0;

    /* qué lleva la canción (valores de partida, §8.5) */
    hay_arp = est_frand(&r) < (etereo ? 0.65f : 0.9f);
    hay_seq = est_frand(&r) < (etereo ? 0.3f : 0.75f);
    if (car == CAR_HIPNOTICO) {                         /* 0.3.0: el Hipnótico vive de la secuencia */
        hay_seq = 1;
        hay_arp = est_frand(&r2) < 0.6f;
    } else if (car == CAR_DERIVA) {                     /* sin pulso */
        hay_arp = hay_seq = 0;
    } else if (car == CAR_CANTICO) {                    /* poco que le tape a la melodía */
        hay_arp = est_frand(&r2) < 0.5f;
        hay_seq = 0;
    }
    if (c->crece && car != CAR_DERIVA) {                /* que tenga qué crecer */
        hay_arp = 1;
        if (!etereo) hay_seq = 1;
    }
    if (c->cumbre) hay_arp = hay_seq = 1;               /* 0.4.0 (estudio): la cumbre de la suite, con todo */
    a->arp[0].estilo = a->arp[1].estilo = a->seq.estilo = ARP_NO;
    if (hay_arp) {
        static const float WE[ARP_N] = {0, 0, 0.20f, 0.30f, 0.50f};
        static const float WP[ARP_N] = {0, 0.15f, 0.50f, 0.35f, 0};   /* 0.3.5: menos ácido (antes 0,35) */
        gen_patron(&r, est_pick(&r, etereo ? WE : WP, ARP_N), 0, &a->arp[0]);
        variar_patron(&r, &a->arp[0], &a->arp[1]);
    }
    gen_contra(c);                                      /* 0.2.10 (flujo 10) */
    if (hay_seq) {
        static const float WE[ARP_N] = {0, 0, 0.3f, 0, 0.7f};
        static const float WP[ARP_N] = {0, 0.5f, 0.5f, 0, 0};
        gen_patron(&r, est_pick(&r, etereo ? WE : WP, ARP_N), 1, &a->seq);
    }
    a->seq15 = 0;                                       /* 0.2.28: 15 contra 16 (flujo 11: no cambia nada más) */
    if (hay_seq) {
        est_rng r15;
        est_rng_init(&r15, c->semilla, 11);
        a->seq15 = (uint8_t)(est_frand(&r15) < 0.3f);
        if (car == CAR_HIPNOTICO) a->seq15 = (uint8_t)(est_frand(&r2) < 0.5f);
    }
    a->perc = PERC_NO;                                  /* §5: nunca en Etéreo */
    if (!etereo && est_frand(&r) < 0.85f) {
        static const float W[PERC_N] = {0, 0.2f, 0.5f, 0.3f};
        a->perc = (uint8_t)est_pick(&r, W, PERC_N);
    }
    if (car == CAR_HIPNOTICO)                           /* 0.3.0: latidos, nunca la caja */
        a->perc = (uint8_t)(est_frand(&r2) < 0.65f ? (est_frand(&r2) < 0.5f ? PERC_LATIDO : PERC_DOBLE) : PERC_NO);
    if (c->cumbre) a->perc = car == CAR_HIPNOTICO ? PERC_DOBLE : PERC_CAJA;
    gen_percusion(&r, a);
    if (m68 && esc_perc68 == 2) {                       /* (estudio 0.3.10.1: el 6/8 sin percusión) */
        for (k = 0; k < GOLPE_N; k++) a->golpes[k] = 0;
        a->perc = PERC_NO;
    }
    if (m68 && esc_perc68 != 1 && a->perc != PERC_NO) {  /* 0.3.10.1 (Carlos: el bombo con el shaker sonaba a vals):
                                                     * en 6/8, solo el bombo, en el 1 y en el 4, igual de fuertes.
                                                     * (El azar de antes se tira igual: lo demás no cambia) */
        for (k = 0; k < GOLPE_N; k++) a->golpes[k] = 0;
        a->golpes[GOLPE_BOMBO] = 1u | 1u << 6;
        a->acentos = 1u | 1u << 6;
    }
    if (c->doce && a->perc != PERC_NO) {               /* 0.3.12: en 12/8, el bombo en el 1 y el 3 (una vez por medio compás) */
        a->golpes[GOLPE_BOMBO] = 1u;
        a->acentos = 1u;
    }
    {   /* con qué empieza */
        float w[INI_N];
        w[INI_ACORDES] = etereo ? 0.30f : 0.15f;
        w[INI_EFECTOS] = etereo ? 0.35f : 0.20f;
        w[INI_ARPEGIO] = hay_arp ? (etereo ? 0.15f : 0.30f) : 0.0f;
        w[INI_SECUENCIA] = hay_seq ? (etereo ? 0.05f : 0.30f) : 0.0f;
        w[INI_PEDAL] = c->pedal_cancion ? (etereo ? 0.30f : 0.20f) : 0.0f;
        a->inicio = (uint8_t)est_pick(&r, w, INI_N);
        if (car == CAR_HIPNOTICO && est_frand(&r2) < 0.6f) a->inicio = INI_SECUENCIA;
        if (c->cumbre) a->inicio = INI_SECUENCIA;
    }

    /* capas por sección: desde qué compás suena cada una */
    for (s = 0; s < c->nsec; s++) {
        int tipo = c->sec[s].tipo, L = c->sec[s].compases, h = L / 2, q = L / 4, seq_aqui = -1;
        capa(a, s, CAPA_MEL, 0, 0);
        capa(a, s, CAPA_RUIDO, 0, 0);
        capa(a, s, CAPA_COSMICO, 0, 0);
        switch (tipo) {
        case SEC_INICIO:
            switch (a->inicio) {
            case INI_ACORDES:
                capa(a, s, CAPA_PAD, 0, 0); capa(a, s, CAPA_BAJO, 0, 0);
                if (hay_arp && est_frand(&r) < 0.5f) capa(a, s, CAPA_ARP, h, 0);
                break;
            case INI_EFECTOS:
                capa(a, s, CAPA_PAD, h, 0); capa(a, s, CAPA_BAJO, h, 0);
                if (hay_arp) capa(a, s, CAPA_ARP, L - q, 0);
                break;
            case INI_ARPEGIO:
                capa(a, s, CAPA_ARP, 0, 0); capa(a, s, CAPA_PAD, q, 0); capa(a, s, CAPA_BAJO, h, 0);
                if (hay_seq) seq_aqui = h;
                break;
            case INI_SECUENCIA:
                seq_aqui = 0; capa(a, s, CAPA_PAD, q, 0);
                if (hay_arp) capa(a, s, CAPA_ARP, h, 0);
                if (a->perc) capa(a, s, CAPA_PERC, h, 0);
                break;
            default:                                    /* INI_PEDAL: la nota pedal sola, y encima va entrando todo */
                capa(a, s, CAPA_BAJO, 0, 0); capa(a, s, CAPA_PAD, q, 0);
                if (hay_arp) capa(a, s, CAPA_ARP, h, 0);
                if (hay_seq) seq_aqui = h;
                break;
            }
            break;
        case SEC_ESTROFA:
            capa(a, s, CAPA_PAD, 0, 0); capa(a, s, CAPA_BAJO, 0, 0);
            if (hay_arp) {
                /* 0.2.13.1 (Carlos): si el arpegio ya sonaba al final del inicio, sigue; antes la primera estrofa
                 * podía dejarlo entrar a mitad y se oía callar y volver (la tirada se hace igual: el azar no cambia) */
                const int tarde = primera_estrofa && est_frand(&r) < 0.5f && !c->cumbre;
                const int ya = s > 0 && a->desde[s - 1][CAPA_ARP] >= 0 && a->hasta[s - 1][CAPA_ARP] == 0;
                capa(a, s, CAPA_ARP, tarde && !ya ? h : 0, 0);
            }
            if (hay_seq) seq_aqui = 0;
            if (a->perc) capa(a, s, CAPA_PERC, primera_estrofa && est_frand(&r) < 0.5f ? (L >= 8 ? 4 : 0) : 0, 0);
            if (c->cumbre && a->perc) capa(a, s, CAPA_PERC, 0, 0);
            primera_estrofa = 0;
            break;
        case SEC_ESTRIBILLO:
            capa(a, s, CAPA_PAD, 0, 0); capa(a, s, CAPA_BAJO, 0, 0);
            if (hay_arp) capa(a, s, CAPA_ARP, 0, 0);
            if (hay_seq) seq_aqui = 0;
            if (a->perc) capa(a, s, CAPA_PERC, 0, 0);
            break;
        case SEC_PUENTE:                                 /* respiro: sin percusión; la secuencia casi nunca */
            capa(a, s, CAPA_PAD, 0, 0); capa(a, s, CAPA_BAJO, 0, 0);
            if (c->cumbre == 2 && a->perc) capa(a, s, CAPA_PERC, L / 2, 0);   /* 0.4.0: la cumbre no descansa del todo */
            if (hay_arp && (etereo || est_frand(&r) < 0.5f)) capa(a, s, CAPA_ARP, 0, 0);
            if (hay_seq && est_frand(&r) < 0.3f) seq_aqui = h;
            if (car == CAR_HIPNOTICO && hay_seq) seq_aqui = 0;   /* 0.3.0: la secuencia no para */
            if (c->cumbre) seq_aqui = 0;
            break;
        default:                                         /* Final: las capas se van yendo */
            capa(a, s, CAPA_PAD, 0, 0); capa(a, s, CAPA_BAJO, 0, 0);
            if (hay_arp) capa(a, s, CAPA_ARP, 0, h);
            if (hay_seq) capa(a, s, CAPA_SEQ, 0, q > 0 ? q : 1);
            break;
        }
        if (seq_aqui >= 0) {
            capa(a, s, CAPA_SEQ, seq_aqui, 0);
            /* la secuencia grave hace de bajo: el bajo largo calla desde que entra, salvo la nota pedal */
            if (!c->pedal_cancion && a->desde[s][CAPA_BAJO] >= 0) {
                if (a->desde[s][CAPA_BAJO] >= seq_aqui) a->desde[s][CAPA_BAJO] = -1;
                else a->hasta[s][CAPA_BAJO] = (int8_t)seq_aqui;
            }
        }
    }
    if (c->crece) arreglo_crece(c, hay_arp, hay_seq);
    gen_efectos(&r, c);
    if (esc_mas_fx && c->gen == 2) gen_efectos_mas(c);  /* 0.4.1: solo el generador v2 (Clásico no cambia) */
    gen_escalera(c);                                    /* 0.3.6 (flujo 15) */
    gen_poli(c);                                        /* 0.3.10 (flujo 17) */
    /* 0.3.4 preparaba la modulación con una subida y una caída de ruido; 0.3.5 (Carlos: el ruido sonaba dos veces y
     * el cambio se notaba): sin nada propio, con lo que ya trae el arreglo */
}
