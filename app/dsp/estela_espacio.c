/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 los autores de ESTELA
 * Ruido rosa "economy" de Paul Kellet (publicado en musicdsp.org): sus tres polos y sus coeficientes. */
/* ESTELA 0.1.2 (DISENO.md §4.2, §4.3, §4.4): incluido en amb.c después de las cuerdas, dentro de su unidad -O2.
 *
 *   BRUMA     ruido rosa (dos, uno por lado), un paso bajo suave: muy bajo y siempre, mientras suena.
 *   VIENTO    ruido rosa por un paso banda resonante (SVF) que un paseo aleatorio mueve (τ 8-30 s); ráfagas.
 *   OLAS      ruido por un paso bajo que se abre y se cierra con la envolvente de cada ola (sube 3-6 s, baja 4-8 s).
 *   BARRIDOS  subida de ruido (el filtro se abre y el volumen sube) antes de un estribillo; caída, al revés.
 *   CÓSMICOS  una voz: láser (caída de tono de 2-4 octavas), gorjeo (tono con un LFO rápido, en ráfagas), lluvia de
 *             meteoritos (pitidos FM cortos y cada vez más espaciados) y sonda (una baliza que sube una octava).
 *             Mucho envío al eco y a la placa.
 *
 * Cuándo suena cada cosa lo dice la canción (esc_arreglo.fx, del flujo de arreglo del generador): este fichero solo
 * lo toca. Tiene su propio azar (xorshift sembrado con la semilla de la canción): no consume rnd() de AMB-1.
 * El guardián: en el paso 2 no empieza ningún cósmico nuevo; en el 3, viento, olas y barridos se apagan (la bruma no:
 * es el suelo). */

/* ----------------------------------------------------- lo que se lleva cada parte --- */
/* en_set_clock(plat_ticks24) desde la app: el render mide, a 24 ticks por microsegundo, las cuerdas (el pad), el
 * resto de voces con el espacio, y el eco con la placa; cada segundo publica el % del tiempo de audio de cada una
 * (en_prof, para la página Setup). Sin reloj (el test de amb, el simulador sin él): nada. */
static uint32_t (*prof_clock)(void);
volatile uint8_t en_prof[4];
static uint32_t prof_acc[4], prof_n;
void en_set_clock(uint32_t (*fn)(void)) { prof_clock = fn; }
static void prof_add(uint32_t a, uint32_t b, uint32_t m, uint32_t c, uint32_t n)
{
    int i;
    prof_acc[0] += a, prof_acc[1] += b, prof_acc[2] += m, prof_acc[3] += c;
    prof_n += n;
    if (prof_n < (uint32_t)EN_SR)
        return;
    for (i = 0; i < 4; i++) {                   /* ticks / (muestras * 24e6/44100) * 100 */
        float p = (float)prof_acc[i] * 100.0f / ((float)prof_n * (24000000.0f / EN_SR));
        en_prof[i] = (uint8_t)fm_minf(p + 0.5f, 255.0f);
        prof_acc[i] = 0;
    }
    prof_n = 0;
}

/* ---------------------------------------------------------------- azar --- */
static uint32_t sp_x = 0x2545F491u;             /* el azar de los efectos */
static uint32_t sp_rnd(void)
{
    sp_x ^= sp_x << 13;
    sp_x ^= sp_x >> 17;
    sp_x ^= sp_x << 5;
    return sp_x;
}
static float sp_frand(void) { return (float)(sp_rnd() >> 8) * (1.0f / 16777216.0f); }
static float sp_range(float a, float b) { return a + (b - a) * sp_frand(); }
static uint32_t sp_nz[2] = {0x9E3779B9u, 0x7F4A7C15u};   /* el ruido blanco, uno por lado (LCG, como el de AMB-1) */

/* --------------------------------------------------------------- ruido --- */
static float pk[2][3];                          /* Kellet: tres polos por lado */
static float br_lp[2];                          /* la bruma: un polo */
static float br_g;                              /* su nivel: sube al tocar, baja al parar */
typedef struct {
    float g, tgt, k;                            /* envolvente: un polo hacia tgt */
    float s1, s2;                               /* SVF (Chamberlin) */
    float f, q;
} nz_t;
static nz_t wind, wave, swp;
static float wind_c, wind_ct, wind_gust, wind_gt, wind_pan, wind_pt;
static uint32_t wind_left;
/* una ola: sube durante up muestras, baja durante dn; si el evento sigue, otra */
static uint32_t wave_t, wave_up, wave_dn, wave_left;
static float wave_side = 1.0f;                  /* 0.1.3: cada ola cruza el estéreo, una hacia cada lado */
static float wave_peak;
/* un barrido: dir +1 subida, -1 caída; t de 0 a 1 en len muestras */
static int swp_dir;
static uint32_t swp_t, swp_len;
static float swp_peak, swp_pan0, swp_pan1;     /* 0.1.3.2: el barrido cruza el estéreo */
#define SWP_COLA 2.5f                           /* 0.1.3.2: segundos de cola después del barrido (antes ~0,1) */


/* -------------------------------------------------------------- cósmico --- */
enum { CZ_NO, CZ_LASER, CZ_GORJEO, CZ_METEOR, CZ_SONDA };
static struct {
    uint8_t tipo;
    float ph, mph, inc, inc_end, sweep, amp, dec, att, lvl, pan, pan0, pan1;   /* 0.1.3: el paneo se mueve */
    float lfo, lfo_inc, lfo_dep, ratio, idx, idec;
    uint32_t t, len, next, gap;                 /* muestras: desde que empezó, cuánto dura, al próximo golpe */
    float base, top;                            /* sonda: de base a top (una octava) */
} cz;

static float hz2inc(float hz) { return hz * (1.0f / EN_SR); }
static float note_hz(float n) { return 440.0f * fm_exp2f((n - 69.0f) * (1.0f / 12.0f)); }   /* sin Tune: van libres */

static float lvl_of(int fuerza) { return fm_clampf((float)fuerza * 0.01f, 0.3f, 1.0f); }

/* ----------------------------------------------- los eventos de la canción --- */
static void nz_set(nz_t *z, float tgt, float secs) { z->tgt = tgt, z->k = env_k(secs); }

static void sp_wave_next(void)
{
    wave_t = 0;
    wave_up = (uint32_t)(sp_range(3.0f, 6.0f) * EN_SR);
    wave_dn = (uint32_t)(sp_range(4.0f, 8.0f) * EN_SR);
    wave_peak = sp_range(0.7f, 1.0f);
    wave_side = -wave_side;
}

static void sp_fx_start(const esc_fx *f)
{
    float secs = (float)f->dur * step_len * (1.0f / EN_SR), lvl = lvl_of(f->fuerza);
    switch (f->tipo) {
    case FX_VIENTO:
        if (en_shed >= 3u)
            break;
        nz_set(&wind, lvl, fm_clampf(secs * 0.3f, 2.0f, 8.0f));
        break;
    case FX_OLAS:
        if (en_shed >= 3u)
            break;
        wave.tgt = lvl;
        wave_left = (uint32_t)(secs * EN_SR);
        sp_wave_next();
        break;
    case FX_SUBIDA:
    case FX_CAIDA:
        if (en_shed >= 3u)
            break;
        swp_dir = f->tipo == FX_SUBIDA ? 1 : -1;
        swp_t = 0;
        swp_len = (uint32_t)(fm_maxf(secs * (swp_dir < 0 ? 1.5f : 1.0f), 1.0f) * EN_SR);   /* 0.1.3.2: caída más larga */
        swp_pan0 = sp_frand() < 0.5f ? -0.9f : 0.9f;
        swp_pan1 = -swp_pan0;
        swp_peak = lvl;
        break;
    default: {                                  /* un cósmico: como mucho uno a la vez (el generador ya los separa) */
        float hz = note_hz((float)f->nota);
        if (en_shed >= 2u || cz.tipo != CZ_NO)
            break;
        cz.t = 0;
        cz.lvl = lvl;
        cz.pan0 = sp_frand() < 0.5f ? -0.9f : 0.9f;      /* 0.1.3: de un lado al otro (el láser cruza) */
        cz.pan1 = -cz.pan0 * sp_range(0.6f, 1.0f);
        cz.pan = cz.pan0;
        cz.ph = cz.mph = cz.lfo = 0.0f;
        cz.att = 0.0f;
        cz.amp = 0.0f;
        switch (f->tipo) {
        case FX_LASER: {                        /* 0.2.23 (Carlos: el láser no convencía): el Haz, un rayo lejano.
                                                 * Dos senos casi iguales que baten despacio, con un brillo una
                                                 * octava arriba y un temblor de 4-7 Hz; baja media octava o una en
                                                 * 2-4,5 s, crece y se apaga (seno al cuadrado) y cruza el estéreo */
            float d = fm_clampf(secs * 2.0f, 2.0f, 4.5f);
            cz.tipo = CZ_LASER;
            cz.len = (uint32_t)(d * EN_SR);
            cz.inc = hz2inc(fm_clampf(hz, 300.0f, 1800.0f));
            cz.sweep = fm_exp2f(-sp_range(0.5f, 1.0f) / (d * EN_SR));   /* por muestra */
            cz.ratio = 1.0f + sp_range(0.003f, 0.008f);                 /* el segundo, unos cents arriba: el batido */
            cz.lfo_inc = hz2inc(sp_range(4.0f, 7.0f));
            cz.amp = 0.0f;
            break;
        }
        case FX_GORJEO:                         /* ráfagas de 50-400 ms con un LFO de tono de 10-30 Hz */
            cz.tipo = CZ_GORJEO;
            cz.len = (uint32_t)(fm_clampf(secs, 0.4f, 2.0f) * EN_SR);
            cz.base = hz;
            cz.next = 0;
            break;
        case FX_METEORITOS:                     /* 5-20 pitidos, cada vez más espaciados */
            cz.tipo = CZ_METEOR;
            cz.len = (uint32_t)(fm_clampf(secs, 1.0f, 4.0f) * EN_SR);
            cz.base = hz;
            cz.next = 0;
            cz.gap = (uint32_t)(0.06f * EN_SR);
            break;
        default:                                /* FX_SONDA: una baliza que sube una octava, despacio */
            cz.tipo = CZ_SONDA;
            cz.len = (uint32_t)(fm_clampf(secs, 2.0f, 8.0f) * EN_SR);
            cz.base = hz * 0.5f;
            cz.top = hz;
            cz.next = 0;
            cz.ratio = 1.41f;
            break;
        }
    }
    }
}

static void sp_fx_end(const esc_fx *f)
{
    switch (f->tipo) {
    case FX_VIENTO: nz_set(&wind, 0.0f, 4.0f); break;
    default: break;                             /* olas, barridos y cósmicos acaban solos */
    }
}

/* cada semicorchea, desde song_tick: los efectos que empiezan o acaban en este paso */
static void sp_song_tick(int t)
{
    int i;
    for (i = 0; i < song->arr.nfx; i++) {
        const esc_fx *f = &song->arr.fx[i];
        if (f->ini == t)
            sp_fx_start(f);
        else if (f->ini + f->dur == t)
            sp_fx_end(f);
    }
}

static void sp_song_load(void)
{
    if (song)
        sp_x = song->semilla ^ 0x9E3779B9u;
    if (!sp_x)
        sp_x = 0x2545F491u;
}

static void sp_stop(void)                       /* PLAY para parar: todo se va, despacio */
{
    nz_set(&wind, 0.0f, 3.0f);
    wave.tgt = 0.0f;
    wave_left = 0;
    swp_dir = 0;
}

static void sp_quiet(void)
{
    wind.g = wind.tgt = wave.g = wave.tgt = swp.g = swp.tgt = 0.0f;
    wave_left = 0;
    swp_dir = 0;
    cz.tipo = CZ_NO;
    br_g = 0.0f;
}

/* ------------------------------------------------------------- el render --- */
EN_INL float pink(int c, float w)
{
    float *b = pk[c];
    b[0] = 0.99765f * b[0] + w * 0.0990460f;
    b[1] = 0.96300f * b[1] + w * 0.2965164f;
    b[2] = 0.57000f * b[2] + w * 1.0526913f;
    return (b[0] + b[1] + b[2] + w * 0.1848f) * 0.2f;
}

EN_INL float svf_step(nz_t *z, float x, float *bp)   /* Chamberlin: devuelve el paso bajo */
{
    float hp;
    z->s2 += z->f * z->s1;
    hp = x - z->s2 - z->q * z->s1;
    z->s1 += z->f * hp;
    *bp = z->s1;
    return z->s2;
}

static float svf_f(float hz) { return 2.0f * fm_sin_pi(FM_PI * fm_minf(hz * (1.0f / EN_SR), 0.15f)); }

static void sp_control(uint32_t n)              /* una vez por trozo: los paseos y las envolventes lentas */
{
    float kn = (float)n;
    /* el viento: el centro del filtro y las ráfagas pasean (τ 8-30 s) */
    if (wind_left <= n) {
        wind_ct = sp_range(0.0f, 1.0f);
        wind_gt = sp_range(0.4f, 1.0f);
        wind_pt = sp_range(-0.85f, 0.85f);      /* 0.1.3: más ancho (antes ±0,5) */
        wind_left = (uint32_t)(sp_range(8.0f, 30.0f) * EN_SR);
    } else {
        wind_left -= n;
    }
    wind_c += (wind_ct - wind_c) * fm_minf(kn / (6.0f * EN_SR), 1.0f);
    wind_gust += (wind_gt - wind_gust) * fm_minf(kn / (3.0f * EN_SR), 1.0f);
    wind_pan += (wind_pt - wind_pan) * fm_minf(kn / (5.0f * EN_SR), 1.0f);
    wind.f = svf_f(300.0f * fm_exp2f(2.3f * wind_c));          /* 300 Hz .. 1,5 kHz */
    wind.q = 0.22f;                                             /* resonante: Q ~ 4,5 */
    /* la bruma: sube en 4 s al tocar, baja en 5 al parar */
    br_g += ((en_playing ? 1.0f : 0.0f) - br_g) * fm_minf(kn / ((en_playing ? 4.0f : 5.0f) * EN_SR), 1.0f);
    /* el guardián, paso 3: el ruido que no es suelo, fuera */
    if (en_shed >= 3u) {
        nz_set(&wind, 0.0f, 1.0f);
        wave.tgt = 0.0f;
        wave_left = 0;
        swp_dir = 0;
    }
}

/* 0.1.2b: el bucle de muestras del ruido corre desde la RAM; lo que cambia cada 32 muestras (las olas, los barridos)
 * se calcula antes, en la flash, en tablas. Mismas cuentas, mismo orden. */
static float sb_wl[STR_SB], sb_wr[STR_SB], sb_sl[STR_SB], sb_sr[STR_SB];
static float sb_wgt[STR_SB], sb_wf[STR_SB], sb_sgt[STR_SB], sb_sf[STR_SB], sb_srate[STR_SB];

EN_RAM static void sp_kernel(uint32_t n, float bg, float kb, float wl, float wr, int on_w, int on_v, int on_s)
{
    uint32_t j;
    float wave_gt = 0.0f, swp_gt = 0.0f, srate = 0.0f, vl = 0.0f, vr = 0.0f, sl = 0.0f, sr = 0.0f;
    for (j = 0; j < n; j++) {
        float wa, wb, a, b, x = 0.0f, y = 0.0f, bp, na, nb;
        sp_nz[0] = sp_nz[0] * 1664525u + 1013904223u;
        sp_nz[1] = sp_nz[1] * 1664525u + 1013904223u;
        wa = (float)(int32_t)sp_nz[0] * (1.0f / 2147483648.0f);
        wb = (float)(int32_t)sp_nz[1] * (1.0f / 2147483648.0f);
        a = pink(0, wa);
        b = pink(1, wb);
        br_lp[0] += kb * (a - br_lp[0]);
        br_lp[1] += kb * (b - br_lp[1]);
        na = br_lp[0] * bg;
        nb = br_lp[1] * bg;
        if (on_w) {                             /* viento: paso banda, ráfagas, paneo lento */
            wind.g += (wind.tgt * wind_gust - wind.g) * wind.k;
            svf_step(&wind, a, &bp);
            x = bp * wind.g * 0.45f;            /* ~-10 dB bajo el pad */
            na += x * wl;
            nb += x * wr;
        }
        if (on_v) {                             /* olas: el filtro sigue a la envolvente */
            float lp;
            if (!(j & 31u)) {
                wave_gt = sb_wgt[j >> 5];
                wave.f = sb_wf[j >> 5];
                vl = sb_wl[j >> 5];
                vr = sb_wr[j >> 5];
            }
            wave.g += (wave_gt - wave.g) * 0.005f;
            lp = svf_step(&wave, b + 0.5f * a, &bp);
            y = lp * wave.g * 0.22f;            /* en la cresta, ~-8 dB bajo el pad */
            na += y * vl;
            nb += y * vr;
        }
        if (on_s) {                             /* subida o caída: volumen y filtro juntos */
            float lp;
            if (!(j & 31u)) {
                swp_gt = sb_sgt[j >> 5];
                swp.f = sb_sf[j >> 5];
                srate = sb_srate[j >> 5];
                sl = sb_sl[j >> 5];
                sr = sb_sr[j >> 5];
            }
            swp.g += (swp_gt - swp.g) * srate;
            lp = svf_step(&swp, 0.5f * (a + b), &bp);
            x = lp * swp.g * 0.42f;             /* 0.1.3.2: +3 dB; arriba del todo, ~-3 dB bajo los picos */
            na += x * sl;
            nb += x * sr;
        }
        mixl[j] += na;                          /* el ruido: seco y un poco a la placa y al eco */
        mixr[j] += nb;
        rsend[j] += (na + nb) * 0.25f;
        esend[j] += (na + nb) * 0.08f;
    }
}

static void render_space(uint32_t n)
{
    uint32_t j, sb, nsb = (n + 31u) >> 5;
    const float bg = br_g * 0.012f;             /* bruma: unos -32 dB por debajo del pad (medido en el simulador) */
    const float wl = dens_g * fm_cosf((wind_pan + 1.0f) * (FM_PI / 4.0f)), wr = dens_g * fm_sinf((wind_pan + 1.0f) * (FM_PI / 4.0f));   /* 0.2.5: Densidad */
    const int on_w = wind.g > 1e-4f || wind.tgt > 0.0f, on_v = wave.g > 1e-4f || wave_left, on_s = swp.g > 1e-4f || swp_dir;
    const float kb = 1.0f - fm_expf(-FM_TWO_PI * 1100.0f / EN_SR);
    if (bg < 1e-6f && !on_w && !on_v && !on_s && cz.tipo == CZ_NO)
        return;
    for (sb = 0; on_v && sb < nsb; sb++) {     /* las olas, cada 32 */
        float e;
        if (wave_t < wave_up)
            e = (float)wave_t / (float)wave_up;
        else if (wave_t < wave_up + wave_dn)
            e = 1.0f - (float)(wave_t - wave_up) / (float)wave_dn;
        else
            e = 0.0f;
        e = e * e * (3.0f - 2.0f * e) * wave_peak;              /* suave arriba y abajo */
        sb_wgt[sb] = e * wave.tgt;
        {                                       /* 0.1.3: la ola cruza mientras sube y baja */
            float x = (float)wave_t / (float)(wave_up + wave_dn), pn = wave_side * 0.75f * (2.0f * fm_minf(x, 1.0f) - 1.0f);
            sb_wl[sb] = 1.3f * dens_g * fm_cosf((pn + 1.0f) * (FM_PI / 4.0f));
            sb_wr[sb] = 1.3f * dens_g * fm_sinf((pn + 1.0f) * (FM_PI / 4.0f));
        }
        sb_wf[sb] = svf_f(150.0f * fm_exp2f(4.0f * e));         /* 150 Hz .. 2,4 kHz */
        wave.q = 1.2f;
        wave_t += 32u;
        if (wave_t >= wave_up + wave_dn) {
            if (wave_left > wave_up + wave_dn)
                sp_wave_next();                 /* otra ola, con su propio sorteo */
            else
                wave_left = 0, wave.tgt = 0.0f;
        }
        if (wave_left > 32u)
            wave_left -= 32u;
    }
    for (sb = 0; on_s && sb < nsb; sb++) {     /* los barridos, cada 32 */
        float t = swp_dir ? fm_minf((float)swp_t / (float)swp_len, 1.0f) : 0.0f, e;
        if (swp_dir > 0) {                      /* 0.1.3.2: curvas más llenas (antes t² y (1-t)²: sonaban cortas) */
            e = t * (0.4f + 0.6f * t);
            sb_sgt[sb] = e * swp_peak;
        } else if (swp_dir < 0) {
            e = 1.0f - t * (0.6f + 0.4f * t);
            sb_sgt[sb] = e * swp_peak;
        } else {
            sb_sgt[sb] = 0.0f;                  /* acabó: la cola se apaga en SWP_COLA segundos */
            e = 0.0f;
        }
        if (swp_dir)
            sb_sf[sb] = svf_f(200.0f * fm_exp2f(5.0f * e));      /* 200 Hz .. 6 kHz */
        else                                    /* en la cola, el filtro se va cerrando */
            sb_sf[sb] = fm_maxf((sb ? sb_sf[sb - 1] : swp.f) * 0.9995f, svf_f(300.0f));
        {                                       /* 0.1.3.2: de un lado al otro, durante el barrido y su cola */
            float pr = fm_minf((float)swp_t / ((float)swp_len + SWP_COLA * EN_SR), 1.0f), pn;
            pr = pr * pr * (3.0f - 2.0f * pr);
            pn = swp_pan0 + (swp_pan1 - swp_pan0) * pr;
            sb_sl[sb] = 1.4f * dens_g * fm_cosf((pn + 1.0f) * (FM_PI / 4.0f));
            sb_sr[sb] = 1.4f * dens_g * fm_sinf((pn + 1.0f) * (FM_PI / 4.0f));
        }
        swp.q = 0.8f;
        swp_t += 32u;
        if (swp_dir && swp_t >= swp_len)
            swp_dir = 0;
        sb_srate[sb] = swp_dir ? 0.005f : 1.0f / (0.5f * SWP_COLA * EN_SR);
    }
    EN_FAR(sp_kernel)(n, bg, kb, wl, wr, on_w, on_v, on_s);
    wind.s1 = fm_flush(wind.s1), wind.s2 = fm_flush(wind.s2);
    wave.s1 = fm_flush(wave.s1), wave.s2 = fm_flush(wave.s2);
    swp.s1 = fm_flush(swp.s1), swp.s2 = fm_flush(swp.s2);
    for (j = 0; j < 2; j++)
        br_lp[j] = fm_flush(br_lp[j]);
    if (cz.tipo == CZ_NO)
        return;
    {
        float gl = 0.0f, gr = 0.0f;
        const float g = cz.lvl * 0.4f * dens_g; /* picos ~8 dB bajo los del pad, y el eco; 0.2.5: Densidad */
        for (j = 0; j < n; j++) {
            float x;
            if (!(j & 31u)) {                   /* 0.1.3: el estéreo se mueve (Carlos: "que jueguen con el estéreo") */
                if (cz.tipo == CZ_LASER)        /* cruza de un lado al otro mientras cae */
                    cz.pan = cz.pan0 + (cz.pan1 - cz.pan0) * fm_minf((float)cz.t / (float)cz.len, 1.0f);
                else if (cz.tipo == CZ_SONDA)   /* la baliza se aleja de un lado al otro, despacio */
                    cz.pan = cz.pan0 + (cz.pan1 - cz.pan0) * fm_minf((float)cz.t / (float)cz.len, 1.0f);
                gl = fm_cosf((cz.pan + 1.0f) * (FM_PI / 4.0f));
                gr = fm_sinf((cz.pan + 1.0f) * (FM_PI / 4.0f));
            }
            if (cz.t >= cz.len && cz.amp < 1e-4f) {
                cz.tipo = CZ_NO;
                break;
            }
            switch (cz.tipo) {
            case CZ_LASER: {                    /* 0.2.23: el Haz */
                if (!(j & 31u)) {
                    const float u = fm_minf((float)cz.t / (float)cz.len, 1.0f), e = sine(u * 0.5f);
                    cz.amp = e * e;
                }
                x = (0.5f * sine(cz.ph) + 0.4f * sine(cz.mph) + 0.15f * sine(cz.ph * 2.0f)) *
                    (0.75f + 0.25f * sine(cz.lfo)) * 0.8f;
                cz.ph += cz.inc;
                cz.mph += cz.inc * cz.ratio;
                if (cz.mph >= 1.0f)
                    cz.mph -= 1.0f;
                cz.lfo += cz.lfo_inc;
                if (cz.lfo >= 1.0f)
                    cz.lfo -= 1.0f;
                cz.inc *= cz.sweep;
                break;
            }
            case CZ_GORJEO:
                if (cz.t >= cz.next && cz.t < cz.len) {        /* una ráfaga nueva */
                    float d = sp_range(0.05f, 0.4f);
                    cz.inc = hz2inc(cz.base * fm_exp2f(sp_range(-0.25f, 0.5f)));
                    cz.lfo_inc = hz2inc(sp_range(10.0f, 30.0f));
                    cz.lfo_dep = sp_range(1.0f, 7.0f) * (1.0f / 12.0f);
                    cz.amp = 1.0f;
                    cz.dec = fm_expf(-5.0f / (d * EN_SR));
                    cz.next = cz.t + (uint32_t)((d + sp_range(0.05f, 0.3f)) * EN_SR);
                    cz.pan = sp_range(-0.9f, 0.9f);   /* 0.1.3: cada ráfaga, en otro sitio */
                }
                cz.lfo += cz.lfo_inc;
                if (cz.lfo >= 1.0f)
                    cz.lfo -= 1.0f;
                {
                    float p = cz.ph, tri = p < 0.5f ? 4.0f * p - 1.0f : 3.0f - 4.0f * p;
                    x = 0.6f * sine(p) + 0.4f * tri;
                    if (!(cz.t & 15u))
                        cz.sweep = fm_exp2f(cz.lfo_dep * sine(cz.lfo));
                    cz.ph += cz.inc * cz.sweep;
                }
                cz.amp *= cz.dec;
                break;
            case CZ_METEOR:
                if (cz.t >= cz.next && cz.t < cz.len) {        /* un pitido: FM inarmónica, 20-120 ms */
                    float d = sp_range(0.02f, 0.12f);
                    cz.inc = hz2inc(cz.base * fm_exp2f(sp_range(-1.0f, 1.0f)));
                    cz.ratio = sp_frand() < 0.5f ? 1.41f : 3.7f;
                    cz.idx = sp_range(0.3f, 1.2f);
                    cz.amp = sp_range(0.5f, 1.0f);
                    cz.dec = fm_expf(-5.0f / (d * EN_SR));
                    cz.idec = fm_expf(-8.0f / (d * EN_SR));
                    cz.next = cz.t + cz.gap;
                    cz.pan = sp_range(-1.0f, 1.0f);   /* 0.1.3: cada meteorito cae en otro sitio */
                    cz.gap = (uint32_t)((float)cz.gap * sp_range(1.1f, 1.5f));   /* cada vez más espaciados */
                }
                {
                    float m = sine(cz.mph) * cz.idx;
                    x = sine(cz.ph + m + 2.0f);
                    cz.ph += cz.inc;
                    cz.mph += cz.inc * cz.ratio;
                    if (cz.mph >= 1.0f)
                        cz.mph -= 1.0f;
                    cz.idx *= cz.idec;
                }
                cz.amp *= cz.dec;
                break;
            default:                            /* CZ_SONDA: un pitido de 80 ms cada medio segundo, que sube */
                if (cz.t >= cz.next && cz.t < cz.len) {
                    float t = (float)cz.t / (float)cz.len;
                    cz.inc = hz2inc(cz.base * fm_exp2f(t));
                    cz.idx = 0.5f;
                    cz.amp = 1.0f - 0.6f * t;
                    cz.dec = fm_expf(-5.0f / (0.08f * EN_SR));
                    cz.next = cz.t + (uint32_t)(0.5f * EN_SR);
                }
                {
                    float m = sine(cz.mph) * cz.idx;
                    x = sine(cz.ph + m + 2.0f);
                    cz.ph += cz.inc;
                    cz.mph += cz.inc * cz.ratio;
                    if (cz.mph >= 1.0f)
                        cz.mph -= 1.0f;
                }
                cz.amp *= cz.dec;
                break;
            }
            if (cz.ph >= 1.0f)
                cz.ph -= (float)(int)cz.ph;
            cz.att += (1.0f - cz.att) * 0.01f;  /* ~2 ms: sin clic */
            x *= cz.amp * cz.att * g;
            mixl[j] += x * gl;
            mixr[j] += x * gr;
            rsend[j] += x * 0.7f;               /* como las campanas de AMB-1: mucho eco y placa */
            esend[j] += x * 0.85f;
            cz.t++;
        }
    }
}
