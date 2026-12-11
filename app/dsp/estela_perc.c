/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 Carlos Lopez-Paez */
/* ESTELA 0.2.1 (DISENO.md §5, §5.1): la percusión de las canciones Pulso, incluido en amb.c después del arpegio.
 *
 * Los golpes salen de esc_golpes (el generador: reglas euclidianas por semilla, sin patrones guardados); aquí solo se
 * tocan, con cinco voces sencillas, una por instrumento (un golpe nuevo corta al anterior del mismo):
 *
 *   BOMBO    seno con caída de tono y de amplitud, afinado a la tónica de la canción (41-78 Hz); en el centro.
 *   CLAVES   seno corto agudo (~2,5 kHz) con caída rapidísima; a la derecha.
 *   MARACAS  ráfaga de ruido por un paso banda ancho y alto (30-60 ms), que hace de paso alto y de paso bajo suave;
 *            cada golpe cae en otro sitio del estéreo, alrededor de la izquierda.
 *   CONGA    seno con una pequeña caída de tono, afinado a la tónica (165-311 Hz); a la izquierda.
 *   GÜIRO    ruido paso banda con 4-8 micro-golpes muy seguidos, que raspan de un lado al otro del estéreo.
 *
 * Todo suave y de fondo (§5: por debajo del pad): velocidades bajas, nada por encima de ~6 kHz, algo de eco y de
 * placa (el bombo casi seco). MIDI canal 10 (el de la percusión de AMB-1, que con canción no suena), notas GM. Como
 * las otras voces de ESTELA: control cada 32 muestras en la flash, bucle de muestras en la RAM (pc_tono, pc_ruido).
 * Su propio azar (xorshift sembrado con la semilla): no consume rnd() de AMB-1. El guardián: en el paso 3 solo
 * suenan bombo y claves. */

#define PC_N GOLPE_N
typedef struct {
    uint8_t ruido, on;
    int32_t t, atk, len;                        /* muestras desde el golpe; subida; cuánto dura (el güiro) */
    float amp, dec, vel, gain;                  /* envolvente, su caída por trozo de 32; fuerza del golpe; nivel */
    float f0, fdrop, penv, pdec;                /* tono: Hz, cuánto más alto empieza, su envolvente y su caída */
    float bf, bq;                               /* ruido: coeficiente del paso banda y su 1/Q */
    float pan, pan1;                            /* dónde suena; el güiro va de pan a pan1 */
    int32_t micro, nmicro;                      /* güiro: muestras entre micro-golpes, y cuántos */
    float ph, s1, s2;
    float send_e, send_r;
} pc_t;
static pc_t pc[PC_N];
static float pc_inc[PC_N][STR_SB], pc_amp[PC_N][STR_SB + 1], pc_pl[PC_N][STR_SB], pc_pr[PC_N][STR_SB];
static uint32_t pc_x = 0x6A09E667u, pc_nz = 0x3C6EF372u;   /* el azar de los golpes; el ruido (LCG) */
static const uint8_t PC_NOTA_GM[PC_N] = {36, 75, 70, 63, 74};

static uint32_t pc_rnd(void)
{
    pc_x ^= pc_x << 13;
    pc_x ^= pc_x >> 17;
    pc_x ^= pc_x << 5;
    return pc_x;
}
static float pc_frand(void) { return (float)(pc_rnd() >> 8) * (1.0f / 16777216.0f); }
static float pc_dec(float tau) { return 1.0f - k32(tau); }   /* caída por trozo para una constante de tiempo */
static float pc_bp(float hz) { return 2.0f * fm_sin_pi(FM_PI * hz * (1.0f / EN_SR)); }

static float pc_afinar(int lo)                  /* la tónica de la canción en [lo, lo + 11], en Hz */
{
    const int t = song ? song->tonica_pc : 0;
    return mtof((float)(lo + (t - lo % 12 + 24) % 12));
}

static void pc_song_load(void)
{
    int v;
    if (song)
        pc_x = song->semilla ^ 0x510E527Fu;
    if (!pc_x)
        pc_x = 0x6A09E667u;
    for (v = 0; v < PC_N; v++) {
        pc_t *p = &pc[v];
        p->ruido = (uint8_t)(v == GOLPE_MARACAS || v == GOLPE_GUIRO);
        p->fdrop = 0.0f, p->pdec = 1.0f, p->micro = p->nmicro = 0, p->bf = p->bq = 0.0f, p->f0 = 0.0f;
        switch (v) {
        case GOLPE_BOMBO:
            p->f0 = pc_afinar(28), p->fdrop = 1.6f, p->pdec = pc_dec(0.03f);
            p->dec = pc_dec(0.16f), p->atk = 64, p->gain = 0.5f;
            p->pan = 0.0f, p->send_e = 0.04f, p->send_r = 0.08f;
            break;
        case GOLPE_CLAVES:
            p->f0 = 2500.0f, p->dec = pc_dec(0.016f), p->atk = 32, p->gain = 0.16f;
            p->pan = 0.45f, p->send_e = 0.35f, p->send_r = 0.3f;
            break;
        case GOLPE_MARACAS:
            p->bf = pc_bp(5200.0f), p->bq = 1.3f, p->atk = 160, p->gain = 0.34f;
            p->pan = -0.4f, p->send_e = 0.25f, p->send_r = 0.25f;
            break;
        case GOLPE_CONGA:
            p->f0 = pc_afinar(52), p->fdrop = 0.08f, p->pdec = pc_dec(0.04f);
            p->dec = pc_dec(0.09f), p->atk = 32, p->gain = 0.34f;
            p->pan = -0.3f, p->send_e = 0.25f, p->send_r = 0.22f;
            break;
        default:                                /* GOLPE_GUIRO */
            p->bf = pc_bp(2800.0f), p->bq = 0.45f, p->dec = pc_dec(0.005f), p->atk = 32, p->gain = 0.42f;
            p->send_e = 0.3f, p->send_r = 0.3f;
            break;
        }
        p->pan1 = p->pan;
    }
}

static void pc_golpe(int v, int vel)
{
    pc_t *p = &pc[v];
    if (en_shed >= 3u && v != GOLPE_BOMBO && v != GOLPE_CLAVES)
        return;                                 /* el guardián */
    if (en_playing) {
        midi(0x99, PC_NOTA_GM[v], (uint32_t)vel);
        midi(0x89, PC_NOTA_GM[v], 0);
    }
    p->on = 1;
    p->t = 0;
    p->penv = 1.0f;
    p->vel = (float)vel * (1.0f / 100.0f) * (0.92f + 0.16f * pc_frand());   /* cada golpe, un poco distinto */
    if (v == GOLPE_CLAVES)                      /* 0.2.6: Tono (SEQ) */
        p->f0 = 2500.0f * perc_tk;
    if (v == GOLPE_MARACAS)
        p->bf = pc_bp(fm_minf(5200.0f * perc_tk, 6500.0f));
    if (v == GOLPE_GUIRO)
        p->bf = pc_bp(fm_minf(2800.0f * perc_tk, 6500.0f));
    if (v == GOLPE_MARACAS) {                   /* 30-60 ms, cada vez en otro sitio */
        p->dec = pc_dec(0.010f + 0.010f * pc_frand());
        p->pan = p->pan1 = -0.4f + 0.5f * (pc_frand() - 0.5f) * 2.0f;
    } else if (v == GOLPE_GUIRO) {              /* 4-8 raspados, de un lado al otro */
        p->nmicro = 4 + (int32_t)(pc_rnd() % 5u);
        p->micro = (int32_t)((0.010f + 0.004f * pc_frand()) * EN_SR);
        p->len = p->micro * p->nmicro;
        p->pan = pc_frand() < 0.5f ? -0.6f : 0.6f;
        p->pan1 = -0.5f * p->pan;
    }
}

static void pc_song_tick(int t)
{
    uint8_t golpe[GOLPE_N], vel[GOLPE_N];
    int i, n = esc_golpes(song, t, golpe, vel);
    for (i = 0; i < n; i++)
        pc_golpe(golpe[i], vel[i]);
}

static void pc_quiet(void)
{
    int v;
    for (v = 0; v < PC_N; v++)
        pc[v].on = 0, pc[v].amp = 0.0f;
}

/* --------------------------------------------------------------- los bucles de muestras, en la RAM --- */
EN_RAM static void pc_tono(uint32_t n, int v, float g)   /* bombo, claves, conga: un seno */
{
    pc_t *p = &pc[v];
    uint32_t j;
    float ph = p->ph, inc = 0.0f, a0 = 0.0f, da = 0.0f, pl = 0.0f, pr = 0.0f;
    const float se = p->send_e, sr = p->send_r;
    for (j = 0; j < n; j++) {
        float x;
        if (!(j & 31u)) {
            uint32_t sb = j >> 5;
            inc = pc_inc[v][sb], pl = pc_pl[v][sb], pr = pc_pr[v][sb];
            a0 = pc_amp[v][sb], da = (pc_amp[v][sb + 1] - a0) * (1.0f / 32.0f);
        }
        x = sine(ph) * a0 * g;
        ph += inc;
        a0 += da;
        mixl[j] += x * pl;
        mixr[j] += x * pr;
        esend[j] += x * se;
        rsend[j] += x * sr;
    }
    p->ph = ph - (float)(int)ph;
}

EN_RAM static void pc_ruido(uint32_t n, int v, float g)  /* maracas, güiro: ruido por un paso banda */
{
    pc_t *p = &pc[v];
    uint32_t j, nz = pc_nz;
    float s1 = p->s1, s2 = p->s2, a0 = 0.0f, da = 0.0f, pl = 0.0f, pr = 0.0f;
    const float f = p->bf, q = p->bq, se = p->send_e, sr = p->send_r;
    for (j = 0; j < n; j++) {
        float x, hp;
        if (!(j & 31u)) {
            uint32_t sb = j >> 5;
            pl = pc_pl[v][sb], pr = pc_pr[v][sb];
            a0 = pc_amp[v][sb], da = (pc_amp[v][sb + 1] - a0) * (1.0f / 32.0f);
        }
        nz = nz * 1664525u + 1013904223u;
        x = (float)(int32_t)nz * (1.0f / 2147483648.0f);
        s2 += f * s1;                           /* SVF (Chamberlin): la salida paso banda */
        hp = x - s2 - q * s1;
        s1 += f * hp;
        x = s1 * a0 * g;
        a0 += da;
        mixl[j] += x * pl;
        mixr[j] += x * pr;
        esend[j] += x * se;
        rsend[j] += x * sr;
    }
    pc_nz = nz;
    p->s1 = en_flush(s1);
    p->s2 = en_flush(s2);
}

static void render_perc(uint32_t n)
{
    uint32_t sb, nsb = (n + 31u) >> 5;
    int v;
    for (v = 0; v < PC_N; v++) {
        pc_t *p = &pc[v];
        if (!p->on)
            continue;
        for (sb = 0; sb <= nsb; sb++) {
            float pn = p->pan, a_ant, pe_ant;
            /* el último trozo puede ser corto (el render se parte en los pulsos de reloj): ahí la envolvente avanza
             * solo lo que dura, o un trozo de 2 muestras subiría el ataque entero de golpe (un chasquido) */
            const int32_t len = (sb + 1u == nsb && (n & 31u)) ? (int32_t)(n & 31u) : 32;
            pc_amp[v][sb] = p->amp * p->vel * p->gain;
            if (sb == nsb)
                break;
            a_ant = p->amp, pe_ant = p->penv;
            if (p->nmicro) {                    /* güiro: cada micro-golpe sube y cae; el raspado se apaga */
                const int32_t m = p->t / p->micro, loc = p->t - m * p->micro;
                if (m < p->nmicro && loc < p->atk)
                    p->amp = 1.0f - 0.45f * (float)m / (float)p->nmicro;
                else
                    p->amp *= p->dec;
                pn = p->pan + (p->pan1 - p->pan) * fm_minf((float)p->t / (float)p->len, 1.0f);
                if (m >= p->nmicro && p->amp < 1e-4f)
                    p->on = 0;
            } else {
                if (p->t < p->atk)
                    p->amp = fm_minf((float)(p->t + 32) / (float)p->atk, 1.0f);
                else
                    p->amp *= p->dec;
                if (p->t >= p->atk && p->amp < 1e-4f)
                    p->on = 0;
            }
            if (!p->ruido) {
                pc_inc[v][sb] = p->f0 * (1.0f + p->fdrop * p->penv) * (1.0f / EN_SR);
                p->penv *= p->pdec;
            }
            pc_pl[v][sb] = fm_cosf((pn + 1.0f) * (FM_PI / 4.0f));
            pc_pr[v][sb] = fm_sinf((pn + 1.0f) * (FM_PI / 4.0f));
            p->t += len;
            if (len < 32) {                     /* trozo corto: el bucle llega a su parte de la rampa, y ahí se queda */
                pc_amp[v][nsb] = p->amp * p->vel * p->gain;
                p->amp = a_ant + (p->amp - a_ant) * (float)len * (1.0f / 32.0f);
                p->penv = pe_ant + (p->penv - pe_ant) * (float)len * (1.0f / 32.0f);
                break;
            }
        }
        if (p->ruido)
            EN_FAR(pc_ruido)(n, v, dens_g * perc_lv);   /* 0.2.5: Densidad; 0.2.6: nivel (SEQ) */
        else
            EN_FAR(pc_tono)(n, v, dens_g * perc_lv);
        if (!p->on)
            p->amp = 0.0f;
    }
}

/* ------------------------------------------------------------- 0.2.3: las capas, para la pantalla --- */
/* el nivel de cada capa (0..1, en el orden de CAPA_*), cada trozo del render: sube al momento y cae en ~0,3 s. Lo
 * que mira la página Capas; no cambia el sonido. */
volatile float en_capa[CAPA_N];
/* 0.2.4, para la página Atmósfera: bruma, viento, olas, barrido (niveles) y el brillo del viento (0..1); el cósmico
 * que suena (CZ_*), su envolvente, su paneo y cuánto lleva (0..1) */
volatile float en_atm[5], en_cz_amp, en_cz_pan, en_cz_prog;
volatile uint8_t en_cz_tipo;
static void capas_publicar(uint32_t n)
{
    float v[CAPA_N], k = (float)n * (1.0f / (0.3f * EN_SR));
    int i;
    v[CAPA_PAD] = 0.0f;
    for (i = 0; i < NSTR; i++)
        if (sv[i].on == 1)
            v[CAPA_PAD] = fm_maxf(v[CAPA_PAD], sv[i].amp);
    v[CAPA_MEL] = en_tu ? en_tk_nivel : vz[0].env;   /* 0.4.9: con "Tu", lo que tocas */
    v[CAPA_BAJO] = bass.rest || !en_playing ? 0.0f : fm_minf(bass.amp * 1.5f, 1.0f);
    v[CAPA_ARP] = ar[0].env * ar[0].gain;
    v[CAPA_SEQ] = ar[1].env * ar[1].gain;
    v[CAPA_RUIDO] = fm_minf(0.25f * br_g + wind.g + wave.g + swp.g + (boom.on ? boom.g : 0.0f), 1.0f);
    v[CAPA_COSMICO] = cz.tipo != CZ_NO ? fm_minf(cz.amp * cz.lvl * 1.5f, 1.0f) : 0.0f;
    v[CAPA_PERC] = 0.0f;
    for (i = 0; i < PC_N; i++)
        if (pc[i].on)
            v[CAPA_PERC] = fm_maxf(v[CAPA_PERC], fm_minf(pc[i].amp * pc[i].vel, 1.0f));
    en_atm[0] = br_g, en_atm[1] = wind.g, en_atm[2] = wave.g, en_atm[3] = fm_maxf(swp.g, boom.on ? boom.g : 0.0f), en_atm[4] = wind_c;
    en_cz_tipo = cz.tipo, en_cz_amp = cz.amp, en_cz_pan = cz.pan;
    en_cz_prog = cz.len ? fm_minf((float)cz.t / (float)cz.len, 1.0f) : 0.0f;
    for (i = 0; i < CAPA_N; i++) {
        float x = fm_clampf(v[i], 0.0f, 1.0f), y = en_capa[i];
        en_capa[i] = x > y ? x : y + (x - y) * fm_minf(k, 1.0f);
    }
}
