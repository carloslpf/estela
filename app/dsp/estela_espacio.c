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
 * es el suelo).
 *
 * 0.2.29 (Carlos; ESTUDIO_efectos.md): cada canción tiene su paisaje. Sortea (de la semilla, sin tocar ningún azar):
 *   PALETA    3 o 4 cósmicos de 7: los 4 de antes y LÁTIGO (un chasquido que cae en un eco que se realimenta mucho),
 *             LLUVIA (chispas finas y agudas por todo el estéreo) y ONDA CORTA (ruido de radio con un silbido que se
 *             busca entre emisoras). El generador sigue eligiendo entre 4; aquí cada uno es el de la paleta.
 *   LECHOS    las olas o la RESPIRACIÓN (ruido por un filtro resonante que sube y baja, "hhaa"); el viento o el SISEO
 *             de cinta (un soplo agudo que entra y sale).
 *   GOLPES    la subida o el ASPIRADO (crece desde nada, con la tónica y su quinta, y se corta: una reverb al revés);
 *             la caída o el ESTRUENDO (un golpe grave de ruido y subgrave, con mucha placa).
 *   ECO       cinta normal, oscura, clara o de ida y vuelta, y la placa más corta o más larga (amb.c).
 * Y la FASE LENTA (el pad entero por su phaser, hondo y despacio, unos compases) va en estela_cuerdas.c. */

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
static float rf_lp[2], cf_lp;                   /* 0.3.2: el filtro del ruido (estéreo) y el de los cósmicos */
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
/* 0.3.5 (Carlos: el látigo y el gorjeo sonaban a pájaro; fuera lo rápido): cósmicos lentos y expansivos, al estilo de
 * los sintetizadores de los 70 (ESTUDIO_cosmicos_arpegios.md). Todos entran y salen despacio (envolvente trapezoidal:
 * sube 2-4 s, se queda, cae 3-6 s) y duran 8-15 s: BURBUJAS (gotas graves de un resonador, que van subiendo), ANILLO
 * (dos senos multiplicados; el segundo se desliza), NEBULOSA (ruido por un filtro muy resonante que barre despacio),
 * DERIVA (tres osciladores casi juntos que se separan y se juntan), SONDA (la baliza, lenta y grave) y ONDA CORTA (la
 * radio, buscando más despacio). Fuera: haz, gorjeo, meteoritos, látigo y lluvia. */
/* 0.3.7 (Carlos, de los candidatos para el sitio de la sonda: "me gustan los dos, incluso planeo y armonicos"): FILTRO
 * (dos sierras graves por un filtro resonante que se abre y se cierra), VOCES (una sierra por dos formantes, de "u" a
 * "a"), PLANEO (un triángulo que baja una 4ª o una 8ª) y ARMONICOS (los de una nota grave, uno a uno). La sonda queda,
 * sin peso: solo con fxprobar 4 */
enum { CZ_NO, CZ_BURBUJAS, CZ_ANILLO, CZ_NEBULOSA, CZ_SONDA, CZ_DERIVA, CZ_ONDA, CZ_FILTRO, CZ_VOCES, CZ_PLANEO, CZ_ARMONICOS, CZ_N };
static struct {
    uint8_t tipo;
    float s1, s2, fc, ftgt;                     /* 0.2.29: el resonador de la lluvia y el filtro de la onda corta */
    float ph, mph, inc, inc_end, sweep, amp, dec, att, lvl, pan, pan0, pan1;   /* 0.1.3: el paneo se mueve */
    float lfo, lfo_inc, lfo_dep, ratio, idx, idec;
    uint32_t t, len, next, gap;                 /* muestras: desde que empezó, cuánto dura, al próximo golpe */
    float base, top;                            /* sonda: de base a top (una octava) */
    float sube, cae, ph3, lfo2, lfo2_inc;       /* 0.3.5: la envolvente (en muestras) y lo que deriva */
} cz;

/* 0.2.29: el paisaje de la canción */
static uint8_t sp_pal[4] = {CZ_BURBUJAS, CZ_ANILLO, CZ_NEBULOSA, CZ_DERIVA};
static uint8_t sp_resp, sp_cinta, sp_asp, sp_boom;   /* respiración, siseo, aspirado, estruendo (en vez de...) */
static uint8_t swp_asp;                         /* el barrido que suena es un aspirado */
static float asp_i1, asp_i2, asp_p1, asp_p2;    /* sus dos tonos */
static struct {
    float g, dec, lp, k, ph, inc, inc_end;
    uint32_t t;
    uint8_t on;
} boom;                                         /* 0.2.29: el estruendo */
volatile uint8_t en_sp_var;                     /* para la pantalla: 1 siseo, 2 respiración, 4 aspirado, 8 estruendo */
volatile uint8_t en_sp_pal[4], en_eco_tipo, en_rv_tipo;

static float hz2inc(float hz) { return hz * (1.0f / EN_SR); }
static float svf_f(float hz) { return 2.0f * fm_sin_pi(FM_PI * fm_minf(hz * (1.0f / EN_SR), 0.15f)); }
static float note_hz(float n) { return 440.0f * fm_exp2f((n - 69.0f) * (1.0f / 12.0f)); }   /* sin Tune: van libres */
static int sp_tonica_en(const esc_cancion *c, int t)   /* 0.4.6.1: la tónica de la zona en t (con su transporte) */
{
    int i, tr = 0;
    if (!c)
        return 48;
    for (i = 0; i < c->nacs; i++)
        if (c->acs[i].ini <= t)
            tr = c->acs[i].ac.trans;
    return c->tonica + tr;
}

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
        if (f->tipo == FX_CAIDA && sp_boom) {   /* 0.2.29: el estruendo, en vez de la caída */
            boom.on = 1;
            boom.t = 0;
            boom.g = lvl;
            boom.dec = fm_expf(-1.0f / (sp_range(1.8f, 3.0f) * EN_SR));
            boom.inc = hz2inc(sp_range(50.0f, 58.0f));
            boom.inc_end = hz2inc(34.0f);
            boom.k = 1.0f - fm_expf(-FM_TWO_PI * 180.0f / EN_SR);
            break;
        }
        swp_asp = f->tipo == FX_SUBIDA && sp_asp;   /* 0.2.29: el aspirado, en vez de la subida */
        if (swp_asp && song) {
            asp_i1 = hz2inc(note_hz((float)(song->tonica + 12)));
            asp_i2 = hz2inc(note_hz((float)(song->tonica + 19)));
        }
        swp_dir = f->tipo == FX_SUBIDA ? 1 : -1;
        swp_t = 0;
        swp_len = (uint32_t)(fm_maxf(secs * (swp_dir < 0 ? 1.5f : 1.0f), 1.0f) * EN_SR);   /* 0.1.3.2: caída más larga */
        swp_pan0 = sp_frand() < 0.5f ? -0.9f : 0.9f;
        swp_pan1 = -swp_pan0;
        swp_peak = lvl;
        break;
    default: {                                  /* un cósmico: como mucho uno a la vez (el generador ya los separa) */
        float hz = note_hz((float)f->nota) * cos_alt;   /* 0.3.2: la Altura (una octava abajo o arriba) */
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
        cz.s1 = cz.s2 = 0.0f;
        cz.tipo = sp_pal[(f->tipo - FX_LASER) & 3];   /* 0.2.29: el de la paleta de la canción */
        (void)secs;                             /* 0.3.5: duran lo suyo, no lo que dura el hueco */
        cz.len = (uint32_t)(sp_range(8.0f, 15.0f) * EN_SR);
        cz.sube = sp_range(2.0f, 4.0f) * EN_SR;
        cz.cae = sp_range(3.0f, 6.0f) * EN_SR;
        cz.next = 0;
        cz.ph3 = cz.lfo2 = 0.0f;
        cz.lfo_inc = hz2inc(sp_range(0.05f, 0.12f));
        cz.lfo2_inc = hz2inc(sp_range(0.03f, 0.08f));
        switch (cz.tipo) {
        case CZ_BURBUJAS:                       /* gotas graves que suben poco a poco (una octava larga en todo) */
            cz.base = fm_clampf(hz * 0.25f, 150.0f * cos_alt, 420.0f * cos_alt);
            cz.top = cz.base * sp_range(1.6f, 2.2f);
            cz.fc = svf_f(cz.base);
            break;
        case CZ_ANILLO:                         /* el segundo oscilador se desliza de una razón a otra, despacio */
            cz.inc = hz2inc(fm_clampf(hz * 0.5f, 180.0f * cos_alt, 650.0f * cos_alt));
            cz.ratio = sp_range(1.3f, 1.5f);
            cz.top = sp_range(1.55f, 1.8f);
            if (sp_frand() < 0.5f) {
                const float r = cz.ratio;
                cz.ratio = cz.top, cz.top = r;
            }
            break;
        case CZ_NEBULOSA:                       /* el filtro, de 200 Hz a 2 kHz y vuelta, una vez o una y media */
            cz.base = 200.0f * cos_alt;
            cz.lfo_inc = (sp_frand() < 0.5f ? 1.0f : 1.5f) / (float)cz.len;
            break;
        case CZ_DERIVA:                         /* tres osciladores: la nota, casi la nota y su quinta, graves */
            {   /* 0.4.6.2: un sonido largo y quieto: sobre la tónica de la zona (110-220 Hz), como los de la 0.4.6.1 */
                float t = note_hz((float)sp_tonica_en(song, f->ini)) * tunefac;
                while (t > 220.0f)
                    t *= 0.5f;
                while (t < 110.0f)
                    t *= 2.0f;
                cz.inc = hz2inc(t * cos_alt);
            }
            break;
        case CZ_ONDA:                           /* 0.2.29: una emisora lejana (0.3.5: busca más despacio) */
            cz.base = fm_clampf(hz, 500.0f * cos_alt, 1500.0f * cos_alt);
            cz.inc = hz2inc(cz.base);
            cz.inc_end = cz.inc;
            cz.fc = cz.ftgt = sp_range(900.0f, 2200.0f) * cos_alt;
            cz.lfo_inc = hz2inc(sp_range(0.2f, 0.4f));
            break;
        default:                                /* CZ_SONDA: una baliza lejana que sube una octava (0.3.5: lenta) */
            if (cz.tipo >= CZ_FILTRO) {         /* 0.3.7: los nuevos, sobre una nota grave (55-130 Hz) */
                /* 0.4.6.1 (Carlos: el filtro y los armónicos, "solidos largos", desafinan): la nota del generador es
                 * libre (cualquiera de las 12) y se recortaba al rango, así que el sonido largo quedaba fuera de la
                 * escala. Ahora suenan sobre la tónica de la zona que suena (la del acorde en ese momento), bajada
                 * por octavas a 55-110 Hz, y con la afinación del aparato */
                float t = note_hz((float)sp_tonica_en(song, f->ini)) * tunefac;
                while (t > 110.0f)
                    t *= 0.5f;
                while (t < 55.0f)
                    t *= 2.0f;
                cz.base = t * cos_alt;
                cz.inc = hz2inc(cz.base * (cz.tipo == CZ_PLANEO ? 4.0f : 1.0f));
                cz.ratio = sp_frand() < 0.5f ? 0.75f : 0.5f;   /* planeo: baja una 4ª o una 8ª */
                cz.lfo_inc = (sp_frand() < 0.5f ? 1.0f : 1.5f) / (float)cz.len;   /* se abre y se cierra 1 o 1,5 veces */
                cz.ftgt = cz.dec = 0.0f;
                break;
            }
            cz.tipo = CZ_SONDA;
            cz.base = hz * 0.25f;
            cz.top = hz * 0.5f;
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
    if (song) {                                 /* 0.2.29: el paisaje (de la semilla, con un hash: el azar no se toca) */
        static const uint8_t W[2][CZ_N] = {      /* 0.3.5; 0.3.6.1 (Carlos: la sonda sonaba a campana): sin sonda; 0.3.7: y los nuevos */
            {0, 15, 12, 15, 0, 12, 8, 12, 12, 10, 12}, {0, 12, 18, 12, 0, 10, 10, 12, 8, 8, 10}};
        const uint8_t *w = W[song->estilo == EST_PULSO ? 1 : 0];
        uint32_t h = song->semilla * 0x7FEB352Du + 0x165667B1u, usado = 0, u;
        int i, n;
        h ^= h >> 15, h *= 0x846CA68Bu, h ^= h >> 16;
        n = (h & 7u) < 3u ? 3 : 4;              /* 3 (un 40 %) o 4 cósmicos */
        for (i = 0; i < n; i++) {
            uint32_t tot = 0, c;
            h ^= h << 13, h ^= h >> 17, h ^= h << 5;
            for (c = 1; c < CZ_N; c++)
                if (!(usado >> c & 1u))
                    tot += w[c];
            u = (h >> 8) % tot;
            for (c = 1; c < CZ_N - 1; c++) {
                if (usado >> c & 1u)
                    continue;
                if (u < w[c])
                    break;
                u -= w[c];
            }
            while ((usado >> c & 1u) || !w[c])  /* (el último, si los pesos se acabaron; nunca uno sin peso) */
                c = c % (CZ_N - 1) + 1;
            usado |= 1u << c;
            sp_pal[i] = (uint8_t)c;
        }
        if (n == 3)
            sp_pal[3] = sp_pal[0];
        h ^= h << 13, h ^= h >> 17, h ^= h << 5;
        sp_resp = (uint8_t)((h >> 4) % 100u < 40u);
        sp_cinta = (uint8_t)((h >> 11) % 100u < 30u);
        sp_asp = (uint8_t)((h >> 18) % 100u < 35u);
        sp_boom = (uint8_t)((h >> 25) % 100u < 40u);
        h ^= h << 13, h ^= h >> 17, h ^= h << 5;
        u = (h >> 6) % 100u;                    /* el eco: 40 normal, 25 oscuro, 20 claro, 15 ida y vuelta */
        eco_tipo = (uint8_t)(u < 40u ? ECO_NORMAL : u < 65u ? ECO_OSCURO : u < 85u ? ECO_CLARO : ECO_IDAVUELTA);
        eco_lp = eco_tipo == ECO_OSCURO ? 0.28f : eco_tipo == ECO_CLARO ? 0.85f : 0.55f;
        eco_fbk = eco_tipo == ECO_OSCURO ? 0.05f : eco_tipo == ECO_CLARO ? -0.04f : 0.0f;
        u = (h >> 14) % 100u;                   /* la placa: 25 corta, 50 como siempre, 25 larga */
        en_rv_tipo = (uint8_t)(u < 25u ? 1 : u < 75u ? 0 : 2);
        rv_k = en_rv_tipo == 1 ? 0.9f : en_rv_tipo == 2 ? 1.06f : 1.0f;
        en_eco_tipo = eco_tipo;
        for (i = 0; i < 4; i++)
            en_sp_pal[i] = sp_pal[i];
    }
}

/* 0.2.29: para escucharlos en el simulador (fxprobar N): 1-6 y 16-19 un cósmico (CZ_*; 0.3.5: los nuevos; 0.3.7: 16-19 filtro, voces, planeo, armónicos), 8 olas, 9 respiración, 10 viento,
 * 11 siseo, 12 subida, 13 aspirado, 14 caída, 15 estruendo. Con la fuerza 85 y unos 2 compases */
void en_fx_probar(int k)
{
    esc_fx f;
    f.ini = 0, f.dur = 32, f.nota = 84, f.fuerza = 85;
    if ((k >= 1 && k <= 6) || (k >= 16 && k <= 19)) {   /* 0.3.7: 16-19, los nuevos (CZ 7-10) */
        sp_pal[0] = (uint8_t)(k >= 16 ? k - 9 : k);
        cz.tipo = CZ_NO;
        f.tipo = FX_LASER;
    } else if (k == 7) {
        return;
    } else if (k <= 9) {
        sp_resp = (uint8_t)(k == 9), f.tipo = FX_OLAS, f.dur = 64;
    } else if (k <= 11) {
        sp_cinta = (uint8_t)(k == 11), f.tipo = FX_VIENTO, f.dur = 64;
    } else if (k <= 13) {
        sp_asp = (uint8_t)(k == 13), f.tipo = FX_SUBIDA;
    } else {
        sp_boom = (uint8_t)(k == 15), f.tipo = FX_CAIDA;
    }
    sp_fx_start(&f);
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
    boom.on = 0;
    eco_fbx = 0.0f;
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
    if (sp_cinta) {                             /* 0.2.29: el siseo de cinta: agudo y ancho */
        wind.f = svf_f(3800.0f + 2200.0f * wind_c);
        wind.q = 1.3f;
    } else {
        wind.f = svf_f(300.0f * fm_exp2f(2.3f * wind_c));      /* 300 Hz .. 1,5 kHz */
        wind.q = 0.22f;                                         /* resonante: Q ~ 4,5 */
    }
    eco_fbx *= fm_expf(-kn / (1.5f * EN_SR));   /* 0.2.29: el látigo de eco se va */
    en_sp_var = (uint8_t)(sp_cinta | sp_resp << 1 | (swp_asp && (swp_dir || swp.g > 0.01f)) << 2 | boom.on << 3);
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

EN_RAM static void sp_kernel(uint32_t n, float bg, float kb, float wl, float wr, int on_w, int on_v, int on_s, float rt,
                              float kr, float rr, float re)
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
            svf_step(&wind, sp_cinta ? wa : a, &bp);
            x = bp * wind.g * (sp_cinta ? 0.22f : 0.45f);   /* ~-10 dB bajo el pad (0.2.29: el siseo, más bajo) */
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
            y = (sp_resp ? bp * 1.2f : lp) * wave.g * 0.22f;   /* en la cresta, ~-8 dB bajo el pad (0.2.29: la respiración, */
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
            if (swp_asp) {                      /* 0.2.29: el aspirado: con la tónica y su quinta */
                lp = 0.6f * lp + 0.3f * (sine(asp_p1) + 0.7f * sine(asp_p2));
                asp_p1 += asp_i1;
                asp_p2 += asp_i2;
                if (asp_p1 >= 1.0f)
                    asp_p1 -= 1.0f;
                if (asp_p2 >= 1.0f)
                    asp_p2 -= 1.0f;
            }
            x = lp * swp.g * 0.42f;             /* 0.1.3.2: +3 dB; arriba del todo, ~-3 dB bajo los picos */
            na += x * sl;
            nb += x * sr;
        }
        rf_lp[0] += kr * (na - rf_lp[0]);       /* 0.3.2: el Filtro de RUIDO: inclina hacia los graves o los agudos */
        rf_lp[1] += kr * (nb - rf_lp[1]);
        na += rt * (na - rf_lp[0]);
        nb += rt * (nb - rf_lp[1]);
        mixl[j] += na;                          /* el ruido: seco y un poco a la placa y al eco */
        mixr[j] += nb;
        rsend[j] += (na + nb) * rr;             /* 0.3.2: con sus mandos (0,25 y 0,08 = como sonaba) */
        esend[j] += (na + nb) * re;
    }
}

static void render_space(uint32_t n)
{
    uint32_t j, sb, nsb = (n + 31u) >> 5;
    const float rg = dens_g * rui_lv;           /* 0.3.1: el ruido con su nivel de la Mezcla (y la Densidad) */
    const float bg = br_g * 0.012f * rui_lv;    /* bruma: unos -32 dB por debajo del pad (medido en el simulador) */
    const float wl = rg * fm_cosf((wind_pan + 1.0f) * (FM_PI / 4.0f)), wr = rg * fm_sinf((wind_pan + 1.0f) * (FM_PI / 4.0f));   /* 0.2.5: Densidad */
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
            sb_wl[sb] = 1.3f * rg * fm_cosf((pn + 1.0f) * (FM_PI / 4.0f));
            sb_wr[sb] = 1.3f * rg * fm_sinf((pn + 1.0f) * (FM_PI / 4.0f));
        }
        if (sp_resp) {                          /* 0.2.29: la respiración: un "hhaa" de 350 Hz a 1,1 kHz, resonante */
            sb_wf[sb] = svf_f(350.0f * fm_exp2f(1.6f * e / fm_maxf(wave_peak, 0.1f)));
            wave.q = 0.3f;
        } else {
            sb_wf[sb] = svf_f(150.0f * fm_exp2f(4.0f * e));     /* 150 Hz .. 2,4 kHz */
            wave.q = 1.2f;
        }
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
        if (swp_dir > 0 && swp_asp) {           /* 0.2.29: el aspirado crece cada vez más deprisa */
            e = t * t * t;
            sb_sgt[sb] = e * swp_peak * 1.2f;
        } else if (swp_dir > 0) {               /* 0.1.3.2: curvas más llenas (antes t² y (1-t)²: sonaban cortas) */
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
            sb_sl[sb] = 1.4f * rg * fm_cosf((pn + 1.0f) * (FM_PI / 4.0f));
            sb_sr[sb] = 1.4f * rg * fm_sinf((pn + 1.0f) * (FM_PI / 4.0f));
        }
        swp.q = 0.8f;
        swp_t += 32u;
        if (swp_dir && swp_t >= swp_len)
            swp_dir = 0;
        sb_srate[sb] = swp_dir ? (swp_asp ? 0.02f : 0.005f) : swp_asp ? 1.0f / (0.03f * EN_SR) : 1.0f / (0.5f * SWP_COLA * EN_SR);   /* (el aspirado se corta) */
    }
    EN_FAR(sp_kernel)(n, bg, kb, wl, wr, on_w, on_v, on_s, rui_tilt, 1.0f - fm_expf(-FM_TWO_PI * 600.0f / EN_SR),
                      0.25f * rui_rev, 0.08f * rui_eco);
    wind.s1 = fm_flush(wind.s1), wind.s2 = fm_flush(wind.s2);
    wave.s1 = fm_flush(wave.s1), wave.s2 = fm_flush(wave.s2);
    swp.s1 = fm_flush(swp.s1), swp.s2 = fm_flush(swp.s2);
    for (j = 0; j < 2; j++)
        br_lp[j] = fm_flush(br_lp[j]), rf_lp[j] = fm_flush(rf_lp[j]);
    if (boom.on) {                              /* 0.2.29: el estruendo: ruido grave y un subgrave que baja, mucha placa */
        const float g = 0.3f * boom.g * rg;
        for (j = 0; j < n; j++) {
            float x, at = fm_minf((float)boom.t * (1.0f / (0.012f * EN_SR)), 1.0f);
            sp_nz[0] = sp_nz[0] * 1664525u + 1013904223u;
            boom.lp += boom.k * ((float)(int32_t)sp_nz[0] * (1.0f / 2147483648.0f) - boom.lp);
            x = (2.2f * boom.lp + 0.6f * sine(boom.ph)) * at * g;
            boom.ph += boom.inc;
            if (boom.ph >= 1.0f)
                boom.ph -= 1.0f;
            boom.inc += (boom.inc_end - boom.inc) * 0.00005f;
            boom.g *= boom.dec;
            mixl[j] += x;
            mixr[j] += x;
            rsend[j] += x * 1.1f * rui_rev;    /* 0.3.2 */
            boom.t++;
        }
        boom.k *= 0.995f;                       /* se oscurece */
        boom.lp = fm_flush(boom.lp);
        if (boom.g < 1e-4f)
            boom.on = 0;
    }
    if (cz.tipo == CZ_NO)
        return;
    {
        float gl = fm_cosf((cz.pan + 1.0f) * (FM_PI / 4.0f)), gr = fm_sinf((cz.pan + 1.0f) * (FM_PI / 4.0f));
        const float ckf = 1.0f - fm_expf(-FM_TWO_PI * 1500.0f / EN_SR);
        const float g = cz.lvl * 0.4f * dens_g * cos_lv; /* 0.3.1: y su nivel de la Mezcla; picos ~8 dB bajo los del pad, y el eco; 0.2.5: Densidad */
        for (j = 0; j < n; j++) {
            float x;
            if (cz.t >= cz.len && cz.amp < 1e-4f) {
                cz.tipo = CZ_NO;
                break;
            }
            if (!(cz.t & 31u)) {                /* 0.3.5: la envolvente trapezoidal, suave en las esquinas */
                const float t = (float)cz.t, fin = (float)cz.len;
                float e = t < cz.sube ? t / cz.sube : t > fin - cz.cae ? (fin - t) / cz.cae : 1.0f;
                e = fm_clampf(e, 0.0f, 1.0f);
                cz.amp = e * e * (3.0f - 2.0f * e);
                if (cz.t >= cz.len)
                    cz.amp = 0.0f;
                cz.pan = cz.pan0 + (cz.pan1 - cz.pan0) * fm_minf(t / fin, 1.0f);   /* cruza el estéreo, despacio */
                gl = fm_cosf((cz.pan + 1.0f) * (FM_PI / 4.0f));
                gr = fm_sinf((cz.pan + 1.0f) * (FM_PI / 4.0f));
            }
            cz.lfo += cz.lfo_inc;
            if (cz.lfo >= 1.0f)
                cz.lfo -= 1.0f;
            cz.lfo2 += cz.lfo2_inc;
            if (cz.lfo2 >= 1.0f)
                cz.lfo2 -= 1.0f;
            switch (cz.tipo) {
            case CZ_BURBUJAS: {                 /* un resonador grave que recibe un golpe suave de vez en cuando */
                const float u = fm_minf((float)cz.t / (float)cz.len, 1.0f);
                if (cz.t >= cz.next && cz.t + (uint32_t)(0.5f * EN_SR) < cz.len) {
                    const float hzb = cz.base * fm_exp2f(u * 1.0f) * fm_exp2f(sp_range(-0.15f, 0.15f));
                    cz.fc = svf_f(fm_minf(hzb, cz.top));
                    cz.ftgt = cz.fc * sp_range(1.15f, 1.3f);   /* cada gota sube un poco al sonar */
                    cz.idx = sp_range(0.3f, 0.6f);   /* el golpe: medio ciclo de seno, sin clic */
                    cz.gap = (uint32_t)(0.5f * EN_SR / fm_minf(hzb, cz.top));
                    cz.mph = 0.0f;
                    cz.next = cz.t + (uint32_t)(sp_range(0.35f, 1.0f) * EN_SR);
                }
                {
                    float in = 0.0f;
                    if (cz.mph < 0.5f) {
                        in = cz.idx * sine(cz.mph);
                        cz.mph += 0.5f / (float)(cz.gap ? cz.gap : 1u);
                    }
                    cz.fc += (cz.ftgt - cz.fc) * 0.0003f;
                    cz.s2 += cz.fc * cz.s1;
                    cz.s1 += cz.fc * (in - cz.s2 - 0.004f * cz.s1);
                }
                x = 1.15f * cz.s1;
                break;
            }
            case CZ_ANILLO: {                   /* sen(a) x sen(b): las sumas y las diferencias, un brillo de nave */
                const float u = fm_minf((float)cz.t / (float)cz.len, 1.0f), r = cz.ratio + (cz.top - cz.ratio) * u;
                const float a = sine(cz.ph), b = sine(cz.mph);
                x = 0.45f * a * b + 0.12f * a;
                cz.ph += cz.inc * (1.0f + 0.004f * sine(cz.lfo));   /* un vibrato lentísimo */
                cz.mph += cz.inc * r;
                if (cz.mph >= 1.0f)
                    cz.mph -= (float)(int)cz.mph;
                break;
            }
            case CZ_NEBULOSA: {                 /* ruido por un paso banda que casi silba */
                float w, hp;
                if (!(cz.t & 31u)) {
                    const float c = 0.5f - 0.5f * fm_cosf(FM_TWO_PI * cz.lfo_inc * (float)cz.t);
                    cz.lfo_dep = svf_f(cz.base * fm_exp2f(3.3f * c));
                }
                sp_nz[1] = sp_nz[1] * 1664525u + 1013904223u;
                w = (float)(int32_t)sp_nz[1] * (1.0f / 2147483648.0f);
                cz.s2 += cz.lfo_dep * cz.s1;
                hp = w - cz.s2 - 0.06f * cz.s1;
                cz.s1 += cz.lfo_dep * hp;
                x = 0.4f * cz.s1;
                break;
            }
            case CZ_DERIVA: {                   /* la nota, otra que se aleja y vuelve (±18 cents), y la quinta, que
                                                 * modula un poco a la primera: late, flota y se va */
                const float d = 1.0f + 0.011f * sine(cz.lfo), q = 1.5f * (1.0f + 0.004f * sine(cz.lfo2));
                const float c3 = sine(cz.ph3);
                x = 0.22f * sine(cz.ph + 0.08f * (1.0f + sine(cz.lfo2)) * c3 + 2.0f) + 0.19f * sine(cz.mph) + 0.14f * c3;
                cz.ph += cz.inc;
                cz.mph += cz.inc * d;
                cz.ph3 += cz.inc * q;
                if (cz.mph >= 1.0f)
                    cz.mph -= (float)(int)cz.mph;
                if (cz.ph3 >= 1.0f)
                    cz.ph3 -= (float)(int)cz.ph3;
                break;
            }
            case CZ_ONDA: {                     /* 0.2.29: ruido de radio por un filtro estrecho, y un silbido que busca */
                float w, hp;
                if (cz.t >= cz.next && cz.t < cz.len) {   /* buscando: el silbido y la emisora van a otro sitio */
                    cz.inc_end = hz2inc(cz.base * fm_exp2f(sp_range(-1.0f, 1.0f)));
                    cz.ftgt = sp_range(700.0f, 2600.0f) * cos_alt;
                    cz.next = cz.t + (uint32_t)(sp_range(1.2f, 2.5f) * EN_SR);   /* 0.3.5: antes, 0,3-0,9 s */
                }
                if (!(cz.t & 31u)) {
                    cz.fc += (cz.ftgt - cz.fc) * 0.005f;
                    cz.idx = svf_f(cz.fc);
                    cz.amp *= 0.7f + 0.3f * sine(cz.lfo);   /* se apaga y vuelve, como la radio */
                }
                cz.inc += (cz.inc_end - cz.inc) * 0.0001f;
                sp_nz[1] = sp_nz[1] * 1664525u + 1013904223u;
                w = (float)(int32_t)sp_nz[1] * (1.0f / 2147483648.0f);
                cz.s2 += cz.idx * cz.s1;
                hp = w - cz.s2 - 0.12f * cz.s1;
                cz.s1 += cz.idx * hp;
                x = 0.22f * cz.s1 + 0.3f * sine(cz.ph);
                cz.ph += cz.inc;
                break;
            }
            default: {                          /* CZ_SONDA: un tono de campana de 0,6 s cada 1,5-2 s, que sube */
                const float u = fm_minf((float)cz.t / (float)cz.len, 1.0f);
                if (cz.tipo == CZ_FILTRO) {          /* FILTRO: dos dientes de sierra graves, casi juntos, por un filtro
                                                 * resonante que se abre y se cierra despacio */
                    float a, hp;
                    if (!(cz.t & 31u)) {
                        const float c = 0.5f - 0.5f * fm_cosf(FM_TWO_PI * cz.lfo_inc * (float)cz.t);
                        cz.fc = svf_f(cz.base * 2.0f * fm_exp2f(4.0f * c));
                    }
                    a = (2.0f * cz.ph - 1.0f) + (2.0f * cz.mph - 1.0f);
                    cz.ph += cz.inc;
                    cz.mph += cz.inc * 2.0f;    /* 0.4.6.1: la segunda, la octava exacta (a 10 cents batía) */
                    if (cz.mph >= 1.0f)
                        cz.mph -= 1.0f;
                    cz.s2 += cz.fc * cz.s1;
                    hp = a - cz.s2 - 0.8f * cz.s1;   /* 0.4.6.1: menos resonancia (0,35): ya no canta cada armónico,
                                                      * también el 5.º y el 7.º, al pasar */
                    cz.s1 += cz.fc * hp;
                    x = 0.36f * cz.s2;
                    break;
                }
                if (cz.tipo == CZ_VOCES) {          /* VOCES: una sierra por dos formantes que pasan de "u" a "a" y vuelven */
                    float a, b1, b2, f1, f2, hp;
                    const float c = 0.5f - 0.5f * fm_cosf(FM_TWO_PI * cz.lfo_inc * (float)cz.t);
                    a = 2.0f * cz.ph - 1.0f + 0.6f * (2.0f * cz.mph - 1.0f);
                    cz.ph += cz.inc * 2.0f * (1.0f + 0.003f * sine(cz.lfo));
                    cz.mph += cz.inc * 2.0f * 1.004f;
                    if (cz.mph >= 1.0f)
                        cz.mph -= 1.0f;
                    if (!(cz.t & 31u)) {
                        cz.idx = svf_f(300.0f + 450.0f * c);   /* 1.er formante: 300 -> 750 Hz */
                        cz.idec = svf_f(870.0f + 330.0f * c);  /* 2.º: 870 -> 1200 Hz */
                    }
                    f1 = cz.idx, f2 = cz.idec;
                    cz.s2 += f1 * cz.s1;
                    hp = a - cz.s2 - 0.12f * cz.s1;
                    cz.s1 += f1 * hp;
                    b1 = cz.s1;
                    cz.ftgt += f2 * cz.dec;
                    hp = a - cz.ftgt - 0.15f * cz.dec;
                    cz.dec += f2 * hp;
                    b2 = cz.dec;
                    x = 0.16f * b1 + 0.09f * b2;
                    break;
                }
                if (cz.tipo == CZ_PLANEO) {          /* PLANEO: un triángulo que baja despacio (una 4ª o una 8ª) con vibrato lento */
                    const float tri = cz.ph < 0.5f ? 4.0f * cz.ph - 1.0f : 3.0f - 4.0f * cz.ph;
                    const float e = u * u * (3.0f - 2.0f * u);
                    x = 0.4f * tri;
                    cz.ph += cz.inc * (1.0f + (cz.ratio - 1.0f) * e) * (1.0f + 0.006f * sine(cz.lfo2 * 40.0f));
                    cz.s1 += 0.08f * (x - cz.s1);        /* un paso bajo suave */
                    x = cz.s1 * 1.2f;
                    break;
                }
                if (cz.tipo == CZ_ARMONICOS) {          /* ARMONICOS: los armónicos de una nota grave aparecen uno a uno,
                                                 * subiendo, y se apagan (un filtro que recorre la serie) */
                    float acc = 0.0f;
                    int k;
                    const float pos = 1.0f + 7.0f * (0.5f - 0.5f * fm_cosf(FM_TWO_PI * cz.lfo_inc * 0.5f * (float)cz.t));
                    /* 0.4.6.1: sin el 5.º y el 7.º armónico (una 3ª mayor, que choca en las canciones menores, y una
                     * 7ª baja, fuera de toda escala): solo octavas y quintas, que caben en cualquier modo */
                    for (k = 1; k <= 8; k++) {
                        float d = (float)k - pos, ph = cz.ph * (float)k;
                        if (k == 5 || k == 7)
                            continue;
                        ph -= (float)(int)ph;
                        d = 1.0f - 0.45f * d * d;
                        if (d > 0.0f)
                            acc += d * sine(ph);
                    }
                    x = 0.2f * acc + 0.08f * sine(cz.ph);
                    cz.ph += cz.inc;
                    break;
                }
                if (cz.t >= cz.next && cz.t + (uint32_t)(0.8f * EN_SR) < cz.len) {
                    cz.inc = hz2inc(cz.base * fm_exp2f(u));
                    cz.idx = 0.5f;
                    cz.ftgt = 1.0f;
                    cz.idec = 1.0f;                     /* (y entra en ~10 ms, sin clic) */
                    cz.dec = fm_expf(-4.0f / (0.6f * EN_SR));
                    cz.next = cz.t + (uint32_t)(sp_range(1.5f, 2.0f) * EN_SR);
                }
                {
                    const float m = sine(cz.mph) * cz.idx;
                    x = 1.4f * sine(cz.ph + m + 2.0f) * cz.ftgt * (1.0f - cz.idec);
                    cz.idec *= 0.9955f;
                    cz.ph += cz.inc;
                    cz.mph += cz.inc * cz.ratio;
                    if (cz.mph >= 1.0f)
                        cz.mph -= 1.0f;
                }
                cz.ftgt *= cz.dec;
                break;
            }
            }
            if (cz.ph >= 1.0f)
                cz.ph -= (float)(int)cz.ph;
            cz.att += (1.0f - cz.att) * 0.01f;  /* ~2 ms: sin clic */
            x *= cz.amp * cz.att * g;
            cf_lp += ckf * (x - cf_lp);         /* 0.3.2: el Filtro de COSMICOS */
            x += cos_tilt * (x - cf_lp);
            mixl[j] += x * gl;
            mixr[j] += x * gr;
            rsend[j] += x * 0.7f;               /* como las campanas de AMB-1: mucho eco y placa */
            esend[j] += x * 0.85f * cos_eco;    /* 0.3.2: su Eco */
            cz.t++;
        }
        cz.s1 = fm_flush(cz.s1), cz.s2 = fm_flush(cz.s2);
        cf_lp = fm_flush(cf_lp);
    }
}
