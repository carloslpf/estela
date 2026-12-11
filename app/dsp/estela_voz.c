/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 Carlos Lopez-Paez */
/* ESTELA 0.1.3 (DISENO.md §7.7, §7.14): la melodía de la canción, en dos voces monofónicas, incluido en amb.c.
 *
 *   VOZ 0     la melodía (esc_cancion.mel): un color por canción, sorteado con la semilla (theremin 0,4, lead
 *             analógico 0,3, flauta sintética 0,3). Glide (portamento) según el color; un salto de 4ª o más llega
 *             desde 2 semitonos del lado de la nota anterior (150-300 ms); entrada desde abajo; apoyatura,
 *             mordente y trino como los toca el exportador MIDI del PC; vibrato retrasado en las notas largas
 *             (entra al 40 % y se hace más hondo en el último tercio); humanización de 0-12 ms y de ±10 % de fuerza;
 *             más fuerte en el estribillo. Mucho envío al eco y a la placa.
 *   VOZ 1     la imitación (esc_cancion.imi) o la contramelodía (esc_cancion.cm) de los estribillos: más suave,
 *             del otro lado del estéreo; la imitación se funde antes de su corte.
 *
 * Igual que las cuerdas: lo que llama a funciones (afinación, filtros, envolventes) se calcula en la flash cada 32
 * muestras, en tablas; el bucle de muestras (voz_kernel) corre en la RAM. Azar propio (sembrado con la semilla).
 * MIDI: la melodía por el canal 5, la segunda voz por el 6. El guardián: en el paso 3 la segunda voz calla; la
 * melodía no se toca nunca.
 *
 * 0.2.27 (Carlos; ESTUDIO_sonidos_melodia.md): siete colores. Los tres de antes (la flauta ahora de cinta, con temblor
 * y soplo; el lead con suboctava) y cuatro nuevos: lead con fase (sierra por un filtro resonante, glide lento y un
 * phaser de 4 etapas que gira despacio), cuerdas con fase (tres sierras desafinadas y el phaser marcado), coro de
 * cinta (un "aah": dos formantes, temblor de cinta, ataque blando) y synthi (un oscilador fino que deriva, un poco de
 * modulación en anillo y de ruido). La canción sortea uno (las Etéreas, más lead con fase y coro); el mando Sonido
 * de la Mezcla (canal Melodía) lo deja al azar o lo fija.
 * 0.2.30: y el octavo, metal (una sierra cuyo filtro se abre al atacar y se cierra despacio, entre trompeta y cuerda;
 * más en las Pulso). */

/* 0.3.8 (Carlos: el synthi no convence; tres colores más, de los leads de los 70 que le gustan; y que todos suenen
 * igual de fuertes): FLANGER (pulso estrecho con flanger), PWM (pulso cuyo ancho se mueve: rico, que canta) y CANTO
 * (dos sierras que planean de nota a nota, con vibrato hondo). El synthi, nuevo: sierra y pulso por un filtro con
 * envolvente */
enum { VC_THEREMIN, VC_LEAD, VC_FLAUTA, VC_LFASE, VC_CFASE, VC_CORO, VC_SYNTHI, VC_METAL, VC_FLANGER, VC_PWM, VC_CANTO, VC_N };
#define VZ_N 2
typedef struct {
    uint8_t sonando;                            /* hay nota (hasta len) */
    uint8_t midi_ch, midi_note;
    int32_t t, len;                             /* muestras desde el comienzo de la nota (negativo: humanización) */
    float pitch, target, porta;                 /* MIDI; porta: coeficiente por trozo de 32 */
    float bend, bend_step;                      /* semitonos que faltan; cuánto se recorre por trozo */
    float env, env_tgt, env_up, env_dn;         /* envolvente, por trozo de 32 */
    float gain;                                 /* fuerza de la nota (velocidad) */
    float vib_ph, vib_max;                      /* vibrato: fase; hondura máxima (semitonos) */
    uint8_t vib_on;
    /* trino: alterna tr_n / tr_p cada tr_per muestras hasta tr_end; mordente y apoyatura, dos cambios */
    int32_t tr_end, tr_per;
    float tr_n, tr_p;
    int32_t ch_at[2];
    float ch_pitch[2], ch_gain[2];
    float breath;                               /* flauta: soplo de ruido al empezar */
    float ph, s1, s2, lp;                       /* oscilador y filtro */
    float ph2, ph3;                             /* 0.2.27: suboctava, cuerdas, anillo, coro */
    float ap[4], apfb, alfo;                    /* 0.2.27: el phaser (lead y cuerdas con fase) */
    float f1a, f1b, f2a, f2b;                   /* 0.2.27: los formantes del coro */
    float drift, drift_tgt;                     /* 0.2.27: la deriva del synthi (semitonos) */
    float fenv;                                 /* 0.2.30: la envolvente del filtro del metal */
    float pan_l, pan_r;
    uint8_t color;
} voz_t;
static voz_t vz[VZ_N];
static uint32_t vz_x = 0x6A09E667u;             /* el azar de la interpretación */
static uint32_t vz_nz = 0xBB67AE85u;
static int song_m, song_i;                      /* próxima nota de la melodía y de la segunda voz */
static float vz_inc[VZ_N][STR_SB], vz_idt[VZ_N][STR_SB], vz_amp[VZ_N][STR_SB + 1], vz_f[VZ_N][STR_SB],
    vz_br[VZ_N][STR_SB + 1];
static float vz_pa[VZ_N][STR_SB];               /* 0.2.27: el coeficiente del phaser */
static float vz_wow, vz_wow2;                   /* 0.2.27: las fases del temblor de cinta */
static uint8_t vz_azar = VC_THEREMIN;           /* 0.2.27: el color que sorteó la canción */
volatile uint8_t en_cfase_nueva = 1;              /* 0.4.1 (estudio): las cuerdas con fase, sin el batido */
volatile uint8_t en_fase_suave;                 /* 0.4.1 (estudio; Carlos: la melodía con "un vaivén de un pico que sube y
                                                 * baja"): el phaser de los colores con fase, más suave: menos realimentación,
                                                 * menos mezcla y un recorrido de 1,3 octavas en vez de 3,3 */
volatile uint8_t en_mel_color;                  /* 0.2.27: el color que suena (para la pantalla) */

static uint32_t vz_rnd(void)
{
    vz_x ^= vz_x << 13;
    vz_x ^= vz_x >> 17;
    vz_x ^= vz_x << 5;
    return vz_x;
}
static float vz_frand(void) { return (float)(vz_rnd() >> 8) * (1.0f / 16777216.0f); }
static float k32(float secs) { return 1.0f - fm_expf(-32.0f / (fm_maxf(secs, 0.001f) * EN_SR)); }

/* 0.2.27: el color de la melodía: el de la canción o el que fije el mando Sonido */
static void vz_color_set(void)
{
    uint8_t c = mel_son ? (uint8_t)(mel_son - 1) : vz_azar;
    if (c >= VC_N)
        c = VC_THEREMIN;
    if (vz[0].color != c) {
        int i;
        for (i = 0; i < 4; i++)
            vz[0].ap[i] = 0.0f;
        vz[0].apfb = vz[0].f1a = vz[0].f1b = vz[0].f2a = vz[0].f2b = 0.0f;
    }
    vz[0].color = c;
    en_mel_color = c;
}

/* 0.3.6 (Carlos): en algunas canciones (35 de 100) la melodía va seca a un lado y su copia, 15-22 ms más tarde, al otro;
 * al lado contrario que el seco de las cuerdas, para que no se amontone todo en un canal. 2 KB en 16 bits */
#define VZ_HN 1024
static int16_t vz_hbuf[VZ_HN] EN_POOL;          /* (0.3.13: en el pool, para dejar RAM libre) */
static int vz_hw, vz_hs, vz_hd = 800;           /* vz_hs: 0 sin retardo, 1 sí (el lado, de las cuerdas) */
static int8_t vz_hlado = 1;

static void vz_song_load(void)
{
    float r;
    if (!song)
        return;
    vz_x = song->semilla ^ 0x3C6EF372u;
    if (!vz_x)
        vz_x = 0x6A09E667u;
    r = vz_frand() * 100.0f;
    {                                           /* 0.2.27: con pesos (de 100); las Etéreas, más lead con fase y coro */
        static const uint8_t PESO[4][VC_N] = {{13, 10, 13, 19, 12, 19, 9, 5, 0, 0, 0}, {10, 18, 9, 20, 9, 11, 11, 12, 0, 0, 0},
                                              /* 0.3.8: con los tres nuevos (flanger, PWM, canto), solo en las canciones
                                               * de la fase 2: las de antes guardan su color */
                                              {11, 8, 11, 16, 10, 16, 8, 4, 6, 4, 6}, {8, 15, 7, 16, 7, 9, 9, 10, 6, 7, 6}};
        const uint8_t *w = PESO[(song->estilo == EST_PULSO ? 1 : 0) + (song->fase2 ? 2 : 0)];
        int c = 0;
        while (c < VC_N - 1 && r >= (float)w[c])
            r -= (float)w[c++];
        vz_azar = (uint8_t)c;
        if (song->suite_n) {                    /* 0.4.0 (estudio; Carlos: más contraste entre partes): en una suite, los
                                                 * rítmicos con un lead brillante; los tranquilos, con uno suave */
            static const uint8_t RIT[4] = {VC_LEAD, VC_METAL, VC_PWM, VC_SYNTHI};
            static const uint8_t TRQ[5] = {VC_CORO, VC_FLAUTA, VC_THEREMIN, VC_CFASE, VC_CANTO};
            const uint32_t h = song->semilla * 0x9E3779B1u >> 16;
            vz_azar = song->cumbre ? RIT[(h + song->suite_mov) % 4u] : TRQ[(h + song->suite_mov) % 5u];   /* (cada movimiento, otro) */
        }
    }
    vz_color_set();
    vz[1].color = VC_THEREMIN;
    vz[0].midi_ch = 4;
    vz[1].midi_ch = 5;
    vz[0].pan_l = fm_cosf(0.42f * FM_PI / 2.0f), vz[0].pan_r = fm_sinf(0.42f * FM_PI / 2.0f);   /* un poco a la izq. */
    vz[1].pan_l = fm_cosf(0.72f * FM_PI / 2.0f), vz[1].pan_r = fm_sinf(0.72f * FM_PI / 2.0f);   /* a la derecha */
    song_m = song_i = 0;
    {                                           /* 0.3.6: el retardo de la melodía (de la semilla, con un hash) */
        uint32_t h = song->semilla * 0x2C1B3C6Du + 0x297A2D39u;
        h ^= h >> 15, h *= 0x846CA68Bu, h ^= h >> 16;
        vz_hs = h % 100u < 35u;
        vz_hd = (int)((0.015f + 0.007f * (float)(h >> 10 & 15u) * (1.0f / 15.0f)) * EN_SR);
        vz_hlado = (int8_t)((h >> 20 & 1u) ? 1 : -1);
    }
}

static void vz_midi_off(voz_t *v)
{
    if (v->midi_note) {
        midi(0x80u | v->midi_ch, v->midi_note, 0);
        v->midi_note = 0;
    }
}

/* una nota: P la nota MIDI; dur en semicorcheas; vel 1-127; bend0 semitonos de partida (glide o entrada desde
 * abajo) y bend_s en segundos */
static void vz_note(voz_t *v, int P, int dur, int vel, float bend0, float bend_s)
{
    const float S = step_len;
    const int legato = v->env > 0.3f;          /* la anterior aún suena (o se está apagando): ligado */
    int32_t delay = (int32_t)(vz_frand() * 0.012f * EN_SR);
    vz_midi_off(v);
    if (en_playing) {
        midi(0x90u | v->midi_ch, (uint32_t)P, (uint32_t)vel);
        v->midi_note = (uint8_t)P;
    }
    v->sonando = 1;
    v->t = -delay;
    v->len = (int32_t)((float)dur * S) - (int32_t)(0.01f * EN_SR);
    v->target = (float)P;
    v->gain = fm_minf((float)vel * (1.0f / 100.0f), 1.27f);
    v->gain *= v->gain;
    v->tr_end = 0;
    v->ch_at[0] = v->ch_at[1] = -1;
    switch (v->color) {                         /* portamento y ataque de cada color */
    case VC_THEREMIN:
        v->porta = k32(0.08f + 0.04f * vz_frand());
        v->env_up = k32(0.08f);
        v->env_dn = k32(0.25f);
        v->vib_max = 0.25f;
        break;
    case VC_LEAD:
        v->porta = legato ? k32(0.03f + 0.03f * vz_frand()) : 1.0f;
        v->env_up = k32(0.03f);
        v->env_dn = k32(0.15f);
        v->vib_max = 0.15f;
        break;
    case VC_LFASE:                              /* 0.2.27: glide lento, como aquel lead */
        v->porta = legato ? k32(0.09f + 0.05f * vz_frand()) : 1.0f;
        v->env_up = k32(0.02f);
        v->env_dn = k32(0.3f);
        v->vib_max = 0.18f;
        break;
    case VC_CFASE:                              /* 0.2.27: cuerdas: ataque y caída lentos */
        v->porta = legato ? k32(0.05f) : 1.0f;
        v->env_up = k32(0.12f);
        v->env_dn = k32(0.45f);
        v->vib_max = 0.08f;
        break;
    case VC_CORO:                               /* 0.2.27: ataque blando, cola larga */
        v->porta = legato ? k32(0.06f) : 1.0f;
        v->env_up = k32(0.16f);
        v->env_dn = k32(0.5f);
        v->vib_max = 0.06f;
        break;
    case VC_SYNTHI:                             /* 0.3.8: menos fuera de sitio (±4 cents); el filtro se abre al atacar */
        v->porta = legato ? k32(0.05f + 0.04f * vz_frand()) : 1.0f;
        v->env_up = k32(0.03f);
        v->env_dn = k32(0.3f);
        v->vib_max = 0.16f;
        v->drift_tgt = (vz_frand() - 0.5f) * 0.08f;
        if (!legato)
            v->fenv = 1.0f;
        else
            v->fenv = fm_maxf(v->fenv, 0.5f);
        break;
    case VC_FLANGER:                            /* 0.3.8 */
        v->porta = legato ? k32(0.04f) : 1.0f;
        v->env_up = k32(0.02f);
        v->env_dn = k32(0.3f);
        v->vib_max = 0.14f;
        break;
    case VC_PWM:                                /* 0.3.8 */
        v->porta = legato ? k32(0.05f) : 1.0f;
        v->env_up = k32(0.03f);
        v->env_dn = k32(0.35f);
        v->vib_max = 0.2f;
        break;
    case VC_CANTO:                              /* 0.3.8: planea siempre, también entre notas sueltas */
        v->porta = k32(0.1f + 0.05f * vz_frand());
        v->env_up = k32(0.05f);
        v->env_dn = k32(0.35f);
        v->vib_max = 0.32f;
        break;
    case VC_METAL:                              /* 0.2.30: el filtro se abre al atacar */
        v->porta = legato ? k32(0.04f) : 1.0f;
        v->env_up = k32(0.025f);
        v->env_dn = k32(0.25f);
        v->vib_max = 0.12f;
        if (!legato)
            v->fenv = 1.0f;
        else
            v->fenv = fm_maxf(v->fenv, 0.6f);
        break;
    default:                                    /* la flauta (0.2.27: de cinta) */
        v->porta = legato ? k32(0.03f) : 1.0f;
        v->env_up = k32(0.06f);
        v->env_dn = k32(0.14f);
        v->vib_max = 0.10f;
        v->breath = legato ? 0.4f : 1.2f;
        break;
    }
    if (!legato || v->env < 0.05f)
        v->pitch = v->target;                   /* desde el silencio: sin glide */
    v->bend = bend0;
    v->bend_step = bend0 != 0.0f ? -bend0 * 32.0f / (fm_maxf(bend_s, 0.01f) * EN_SR) : 0.0f;
    v->vib_on = dur >= 8;
    v->env_tgt = 0.0f;                          /* sube cuando t llega a 0 */
}

static void vz_ornament(voz_t *v, const esc_nota *nt, int P)
{
    const float S = step_len;
    int32_t d = -v->t;                          /* la humanización */
    if (nt->orn & ORN_APOY) {                   /* la vecina (arriba o abajo) una semicorchea, luego la nota */
        int N = song->tonica + esc_semi_grado(song, nt->ini, nt->g + ((nt->orn & ORN_APOY_ABAJO) ? -1 : 1));
        v->target = v->pitch = (float)N;
        v->ch_at[0] = d + (int32_t)S, v->ch_pitch[0] = (float)P, v->ch_gain[0] = v->gain * 0.86f;
        v->gain *= 1.08f;
    } else if (nt->orn & ORN_MORD) {            /* nota, la de arriba, nota: fusas */
        int N = song->tonica + esc_semi_grado(song, nt->ini, nt->g + 1);
        v->ch_at[0] = d + (int32_t)(S * 0.5f), v->ch_pitch[0] = (float)N, v->ch_gain[0] = v->gain * 0.85f;
        v->ch_at[1] = d + (int32_t)S, v->ch_pitch[1] = (float)P, v->ch_gain[1] = v->gain;
    } else if (nt->orn & ORN_TRINO) {           /* desde la de arriba, fusas, la mitad de la nota */
        int N = song->tonica + esc_semi_grado(song, nt->ini, nt->g + 1);
        int32_t per = (int32_t)(S * 0.5f), pasos = (int32_t)((float)v->len * 0.5f / (float)per);
        if (pasos < 4)
            pasos = 4;
        if (pasos & 1)
            pasos++;
        v->tr_per = per;
        v->tr_end = d + pasos * per;
        v->tr_n = (float)N;
        v->tr_p = (float)P;
        v->vib_on = 0;
    }
}

/* glide: salto de 4ª o más entre dos notas seguidas (como el exportador, §7.14.7) */
static int vz_hay_glide(int i)
{
    const esc_nota *a = &song->mel[i], *b;
    if (i == 0 || (a->orn & ORN_ESCALA))
        return 0;
    b = &song->mel[i - 1];
    if (b->ini + b->dur + 2 < a->ini)
        return 0;
    return a->semi - b->semi >= 5 || b->semi - a->semi >= 5;
}

/* cada semicorchea, desde song_tick */
static void vz_song_tick(int t)
{
    while (song_m < song->nmel && song->mel[song_m].ini < t)
        song_m++;                               /* (después de un salto) */
    while (song_m < song->nmel && song->mel[song_m].ini == t) {
        const esc_nota *nt = &song->mel[song_m];
        int i = song_m++, j, fin = nt->ini + nt->dur, s, sec = SEC_ESTROFA, vel, P = song->tonica + nt->semi;
        float b0 = 0.0f, bs = 0.0f;
        if (nt->liga)
            continue;                           /* la continuación de la anterior: ya va dentro */
        for (j = i + 1; j < song->nmel && song->mel[j].liga; j++)
            fin = song->mel[j].ini + song->mel[j].dur;
        for (s = 0; s < song->nsec; s++)
            if (song->sec[s].ini <= nt->ini)
                sec = song->sec[s].tipo;
        vel = (int)((sec == SEC_ESTRIBILLO ? 92.0f : 80.0f) * (0.9f + 0.2f * vz_frand()));
        if (nt->orn & ORN_ESCALA)
            vel -= 12;
        if (!(nt->orn & (ORN_ESCALA | ORN_APOY | ORN_MORD | ORN_TRINO))) {
            if (vz_hay_glide(i)) {
                b0 = song->mel[i - 1].semi < nt->semi ? -2.0f : 2.0f;
                bs = 0.15f + 0.15f * vz_frand();
            } else if (nt->orn & ORN_SCOOP) {
                b0 = vz_frand() < 0.5f ? -1.0f : -2.0f;
                bs = 0.06f + 0.06f * vz_frand();
            }
        }
        vz_note(&vz[0], P, fin - nt->ini, vel, b0, bs);
        vz_ornament(&vz[0], nt, P);
    }
    if (en_shed >= 3u)
        return;                                 /* el guardián: la segunda voz no empieza notas */
    {
        const esc_nota *arr = song->contra ? song->cm : song->imi;
        const int na = song->contra ? song->ncm : song->nimi;
        while (song_i < na && arr[song_i].ini < t)
            song_i++;
        while (song_i < na && arr[song_i].ini == t) {
            const esc_nota *nt = &arr[song_i++];
            int vel = song->contra ? ((nt->orn & ORN_RETARDO) ? 62 : 54) : (int)(56.0f * (0.9f + 0.2f * vz_frand()));
            if (!song->contra && (nt->orn & ORN_FADE)) {   /* la imitación se funde hacia su corte */
                int k = song_i - 1, f0 = k, f1;
                while (f0 > 0 && (arr[f0 - 1].orn & ORN_FADE))
                    f0--;
                for (f1 = k; f1 + 1 < na && (arr[f1 + 1].orn & ORN_FADE); f1++)
                    ;
                {
                    float a = (float)(nt->ini - arr[f0].ini), b = (float)(arr[f1].ini + arr[f1].dur - arr[f0].ini);
                    vel = (int)((float)vel * (1.0f - a / fm_maxf(b, 1.0f)));
                }
                if (vel < 4)
                    continue;
            }
            vz_note(&vz[1], song->tonica + nt->semi, nt->dur, vel, 0.0f, 0.0f);
        }
    }
}

static void vz_stop(void)
{
    int k;
    for (k = 0; k < VZ_N; k++) {
        vz[k].sonando = 0;
        vz[k].env_tgt = 0.0f;
        vz_midi_off(&vz[k]);
    }
}

static void vz_quiet(void)
{
    int k;
    for (k = 0; k < VZ_N; k++) {
        vz[k].sonando = 0;
        vz[k].env = vz[k].env_tgt = 0.0f;
        vz[k].midi_note = 0;
    }
}

/* ---------------------------------------------------------------- el render --- */
#define VZ_FLN 512                              /* 0.3.8: el flanger (1 KB en 16 bits; hasta 11 ms) */
static int16_t vz_fl[VZ_FLN] EN_POOL;            /* (0.3.13: en el pool) */
static int vz_flw;
static float vz_fld = 100.0f, vz_fll, vz_pwm;   /* el retardo del flanger (muestras), su LFO y el del PWM */

EN_INL float vz_blep(float t, float dt, float idt)
{
    float y = 2.0f * t - 1.0f;
    if (t < dt) {
        float x = t * idt;
        y -= x + x - x * x - 1.0f;
    } else if (t > 1.0f - dt) {
        float x = (t - 1.0f) * idt;
        y -= x * x + x + x + 1.0f;
    }
    return y;
}

#define VZ_F1 0.1067f                           /* 2 sin(pi 750/44100) */
#define VZ_F2 0.1636f                           /* 2 sin(pi 1150/44100) */
EN_RAM static void voz_kernel(uint32_t n, int k, float g)
{
    const int hs = k == 0 && (en_haas_mel >= 0 ? en_haas_mel : vz_hs);
    const int lado = pad_hs ? -pad_hs : vz_hlado;  /* +1: el seco a la izquierda */
    int hw = vz_hw;
    voz_t *v = &vz[k];
    uint32_t j;
    float ph = v->ph, s1 = v->s1, s2 = v->s2, lp = v->lp, inc = 0.0f, idt = 1.0f, f = 0.0f, a0 = 0.0f, da = 0.0f,
          b0 = 0.0f, db = 0.0f, pa = 0.0f, ph2 = v->ph2, ph3 = v->ph3;
    const uint8_t color = v->color;
    const float damp = color == VC_LFASE ? 0.45f : color == VC_SYNTHI ? 0.55f : color == VC_METAL || color == VC_PWM ? 0.8f : 1.1f;   /* 0.2.27: la resonancia */
    const float pw = 0.5f + 0.38f * sine(vz_pwm);   /* 0.3.8: el ancho del PWM (y el del pulso del synthi: 0,3) */
    int fw = vz_flw;
    for (j = 0; j < n; j++) {
        float x, hp;
        if (!(j & 31u)) {
            uint32_t sb = j >> 5;
            inc = vz_inc[k][sb], idt = vz_idt[k][sb], f = vz_f[k][sb];
            a0 = vz_amp[k][sb], da = (vz_amp[k][sb + 1] - a0) * (1.0f / 32.0f);
            b0 = vz_br[k][sb], db = (vz_br[k][sb + 1] - b0) * (1.0f / 32.0f);
            pa = vz_pa[k][sb];
        }
        if (color == VC_THEREMIN) {             /* seno y un poco de triángulo */
            float tri = ph < 0.5f ? 4.0f * ph - 1.0f : 3.0f - 4.0f * ph;
            x = 0.85f * sine(ph) + 0.15f * tri;
        } else if (color == VC_LEAD) {          /* sierra, por un paso bajo que se abre con la envolvente */
            x = 0.6f * vz_blep(ph, inc, idt) + 0.42f * sine(ph2);   /* 0.2.27: y la suboctava */
            ph2 += 0.5f * inc;
        } else if (color == VC_METAL) {         /* 0.2.30: sierra y un poco de su quinta arriba: más metal */
            x = 0.75f * vz_blep(ph, inc, idt) + 0.2f * vz_blep(ph2, inc * 1.5f, idt * (1.0f / 1.5f));
            ph2 += inc * 1.5f;
        } else if (color == VC_LFASE) {         /* 0.2.27: sierra por el filtro resonante (y luego el phaser) */
            x = 1.2f * vz_blep(ph, inc, idt);
        } else if (color == VC_CFASE) {         /* 0.2.27: tres sierras desafinadas (±6 cents) */
            if (en_cfase_nueva) {               /* 0.4.1 (estudio; Carlos: "un pico de volumen que sube cada segundo"):
                                                 * las tres sierras a ±6 cents batían a ~1-2 Hz con toda su hondura. Ahora
                                                 * las de los lados más flojas y menos desafinadas (+3 y -4 cents, que no
                                                 * coinciden): el batido es lento y apenas se nota */
                x = 1.05f * (vz_blep(ph, inc, idt) + 0.45f * (vz_blep(ph2, inc, idt) + vz_blep(ph3, inc, idt)));
                ph2 += inc * 1.0017f;
                ph3 += inc * 0.9977f;
            } else {
                x = 0.8f * (vz_blep(ph, inc, idt) + vz_blep(ph2, inc, idt) + vz_blep(ph3, inc, idt));
                ph2 += inc * 1.0035f;
                ph3 += inc * 0.9965f;
            }
            if (ph3 >= 1.0f)
                ph3 -= 1.0f;
        } else if (color == VC_CORO) {          /* 0.2.27: dos sierras (un poco desafinadas) por dos formantes, "aah" */
            float src = vz_blep(ph, inc, idt) + vz_blep(ph2, inc, idt), h1, h2;
            ph2 += inc * 1.004f;
            vz_nz = vz_nz * 1664525u + 1013904223u;
            src += 0.15f * (float)(int32_t)vz_nz * (1.0f / 2147483648.0f);   /* el aire de la voz */
            v->f1b += VZ_F1 * v->f1a;           /* SVF paso banda a ~750 Hz y a ~1,15 kHz (Q ~3) */
            h1 = src - v->f1b - 0.35f * v->f1a;
            v->f1a += VZ_F1 * h1;
            v->f2b += VZ_F2 * v->f2a;
            h2 = src - v->f2b - 0.35f * v->f2a;
            v->f2a += VZ_F2 * h2;
            x = 0.35f * v->f1a + 0.22f * v->f2a;
        } else if (color == VC_SYNTHI) {        /* 0.3.8: una sierra y un pulso (30 %) 5 cents más alto, como dos
                                                 * osciladores de los 70 por su filtro (antes: triángulo y anillo) */
            float q = ph2 + 0.3f;
            if (q >= 1.0f)
                q -= 1.0f;
            x = 0.5f * vz_blep(ph, inc, idt) + 0.45f * (vz_blep(ph2, inc, idt) - vz_blep(q, inc, idt));
            ph2 += inc * 1.003f;
        } else if (color == VC_FLANGER || color == VC_PWM) {   /* 0.3.8: un pulso: estrecho (20 %) o que se mueve */
            float q = ph + (color == VC_PWM ? pw : 0.2f);
            if (q >= 1.0f)
                q -= 1.0f;
            x = 0.75f * (vz_blep(ph, inc, idt) - vz_blep(q, inc, idt));
            if (color == VC_PWM)
                x += 0.25f * sine(ph2), ph2 += 0.5f * inc;   /* y una suboctava suave */
        } else if (color == VC_CANTO) {         /* 0.3.8: dos sierras, una 7 cents más alta */
            /* 0.4.3.1 (Carlos: "bombeo" en el canto): las dos sierras iguales a 7 cents batían a ~1-2 Hz con toda su
             * hondura; ahora la segunda más floja (0,45) y a 3 cents: como las cuerdas con fase (0.4.1) */
            /* 0.4.3.2 (Carlos: "todavia lo tiene pero minimamente"): sin desafinar nada: la segunda sierra, una octava
             * arriba exacta y suave; ya no hay batido (el movimiento lo pone el vibrato) */
            x = 0.75f * (vz_blep(ph, inc, idt) + 0.22f * vz_blep(ph2, inc * 2.0f, idt * 0.5f));
            ph2 += inc * 2.0f;
        } else {                                /* flauta (0.2.27: de cinta): triángulo, soplo al empezar y siempre un poco */
            float tri = ph < 0.5f ? 4.0f * ph - 1.0f : 3.0f - 4.0f * ph;
            vz_nz = vz_nz * 1664525u + 1013904223u;
            x = 0.8f * tri + (b0 * 0.35f + 0.05f) * (float)(int32_t)vz_nz * (1.0f / 2147483648.0f);
        }
        ph += inc;
        if (ph >= 1.0f)
            ph -= 1.0f;
        if (ph2 >= 1.0f)
            ph2 -= 1.0f;
        s2 += f * s1;                           /* SVF: el paso bajo */
        hp = x - s2 - damp * s1;
        s1 += f * hp;
        lp = s2;
        if (color == VC_LFASE || color == VC_CFASE) {   /* 0.2.27: el phaser, 4 etapas paso todo con realimentación */
            float y = lp + (en_fase_suave ? 0.2f : color == VC_CFASE ? 0.55f : 0.4f) * v->apfb;
            int q;
            for (q = 0; q < 4; q++) {
                float o = pa * y + v->ap[q];
                v->ap[q] = y - pa * o;
                y = o;
            }
            v->apfb = y;
            lp = en_fase_suave ? 0.7f * lp + 0.3f * y : 0.5f * (lp + y);
        }
        if (color == VC_FLANGER && !k) {        /* 0.3.8: el flanger: una copia 1-4 ms más tarde que va y viene */
            float d, fr, y, w;
            int i0;
            d = (float)fw - vz_fld;
            if (d < 0.0f)
                d += (float)VZ_FLN;
            i0 = (int)d;
            fr = d - (float)i0;
            i0 &= VZ_FLN - 1;
            y = ((float)vz_fl[i0] + (float)(vz_fl[(i0 + 1) & (VZ_FLN - 1)] - vz_fl[i0]) * fr) * (1.0f / 4096.0f);
            /* 0.4.3.1 (Carlos: el flanger "tiene un pico, satura y baja"): con realimentación 0,55 el peine resonaba al
             * pasar por un armónico; ahora 0,25, la copia más baja en la mezcla y el barrido más corto (2-3,5 ms) */
            w = (lp + 0.25f * y) * 4096.0f;     /* con realimentación: el silbido del flanger */
            vz_fl[fw] = (int16_t)(w > 32767.0f ? 32767.0f : w < -32767.0f ? -32767.0f : w);
            fw = (fw + 1) & (VZ_FLN - 1);
            lp = 0.8f * lp + 0.45f * y;
        }
        x = lp * a0 * g;
        a0 += da;
        b0 += db;
        if (hs) {                               /* 0.3.6: el seco a un lado, la copia al otro */
            float xd;
            const float q = x * 4096.0f;               /* (margen hasta 8) */
            vz_hbuf[hw] = (int16_t)(q > 32767.0f ? 32767.0f : q < -32767.0f ? -32767.0f : q);
            xd = (float)vz_hbuf[(hw - vz_hd) & (VZ_HN - 1)] * (1.0f / 4096.0f);
            hw = (hw + 1) & (VZ_HN - 1);
            if (lado > 0) {
                mixl[j] += x * 0.95f;
                mixr[j] += xd * 0.85f;
            } else {
                mixl[j] += xd * 0.85f;
                mixr[j] += x * 0.95f;
            }
        } else {
            mixl[j] += x * v->pan_l;
            mixr[j] += x * v->pan_r;
        }
        rsend[j] += x * 0.45f;
        esend[j] += x * 0.55f * mel_eco;       /* 0.2.15: Eco de la melodía (ENV) */
    }
    if (hs)
        vz_hw = hw;
    if (!k)
        vz_flw = fw;
    v->ph = ph;
    v->ph2 = ph2, v->ph3 = ph3;
    v->apfb = en_flush(v->apfb);
    v->f1a = en_flush(v->f1a), v->f1b = en_flush(v->f1b), v->f2a = en_flush(v->f2a), v->f2b = en_flush(v->f2b);
    {
        int q;
        for (q = 0; q < 4; q++)
            v->ap[q] = en_flush(v->ap[q]);
    }
    v->s1 = en_flush(s1);
    v->s2 = en_flush(s2);
    v->lp = lp;
}

volatile float en_mel_pitch, en_mel_env;  /* 0.2.2: para la pantalla */

static void render_voices(uint32_t n)
{
    uint32_t sb, nsb = (n + 31u) >> 5;
    int k;
    vz_wow += 0.55f * (float)n / EN_SR;         /* 0.2.27: el temblor de cinta, común */
    if (vz_wow >= 1.0f)
        vz_wow -= 1.0f;
    vz_wow2 += 0.21f * (float)n / EN_SR;
    if (vz_wow2 >= 1.0f)
        vz_wow2 -= 1.0f;
    for (k = 0; k < VZ_N; k++) {
        voz_t *v = &vz[k];
        if (!v->sonando && v->env < 1e-4f) {
            v->env = 0.0f;
            continue;
        }
        for (sb = 0; sb <= nsb; sb++) {
            float p, fr, e_ant, b_ant, p_ant;
            /* 0.2.1: el último trozo puede ser corto (el render se parte en los pulsos de reloj); ahí todo avanza solo
             * lo que dura (antes avanzaba un trozo entero: ataques a saltos en trozos de pocas muestras) */
            const int32_t len = (sb + 1u == nsb && (n & 31u)) ? (int32_t)(n & 31u) : 32;
            vz_amp[k][sb] = v->env * v->gain;
            vz_br[k][sb] = v->breath;
            if (sb == nsb)
                break;
            e_ant = v->env, b_ant = v->breath, p_ant = v->pitch;
            if (v->sonando) {
                int c;
                if (v->t >= 0 && v->env_tgt == 0.0f && v->t < v->len)
                    v->env_tgt = 1.0f;          /* la nota entra (tras la humanización) */
                for (c = 0; c < 2; c++)         /* mordente y apoyatura: los cambios de nota */
                    if (v->ch_at[c] >= 0 && v->t >= v->ch_at[c]) {
                        v->target = v->pitch = v->ch_pitch[c];
                        v->gain = v->ch_gain[c];
                        v->ch_at[c] = -1;
                    }
                if (v->tr_end > 0) {            /* el trino */
                    if (v->t < v->tr_end)
                        v->target = v->pitch = (v->t / v->tr_per) & 1 ? v->tr_p : v->tr_n;
                    else
                        v->target = v->pitch = v->tr_p, v->tr_end = 0;
                }
                if (v->t >= v->len) {           /* acaba */
                    v->sonando = 0;
                    v->env_tgt = 0.0f;
                    vz_midi_off(v);
                }
                v->t += len;
            }
            v->env += (v->env_tgt - v->env) * (v->env_tgt > v->env ? v->env_up : v->env_dn);
            v->pitch += (v->target - v->pitch) * v->porta;
            if (v->bend != 0.0f) {
                v->bend += v->bend_step;
                if ((v->bend_step > 0.0f && v->bend > 0.0f) || (v->bend_step < 0.0f && v->bend < 0.0f))
                    v->bend = 0.0f;
            }
            v->breath *= 0.93f;                 /* el soplo: ~40 ms */
            v->fenv *= 0.9965f;                 /* 0.2.30: el filtro del metal se cierra en ~0,7 s */
            p = v->pitch + v->bend;
            if (v->color == VC_FLAUTA || v->color == VC_CORO)   /* 0.2.27: el temblor de la cinta (±8 cents, lento) */
                p += 0.055f * sine(vz_wow) + 0.03f * sine(vz_wow2);
            else if (v->color == VC_SYNTHI) {   /* 0.2.27: la deriva */
                v->drift += (v->drift_tgt - v->drift) * 0.004f;
                p += v->drift;
            }
            if (!k) {                           /* 0.3.8: el flanger (0,2 Hz, 1-4 ms) y el PWM (0,6 Hz) */
                vz_fll += 0.2f * (float)len / EN_SR;
                if (vz_fll >= 1.0f)
                    vz_fll -= 1.0f;
                vz_fld = (0.00275f + 0.00075f * sine(vz_fll)) * EN_SR;
                vz_pwm += 0.6f * (float)len / EN_SR;
                if (vz_pwm >= 1.0f)
                    vz_pwm -= 1.0f;
            }
            if (v->color == VC_LFASE || v->color == VC_CFASE) {   /* 0.2.27: el phaser gira (0,16 y 0,09 Hz) */
                float fc, t;
                v->alfo += (v->color == VC_LFASE ? 0.16f : 0.09f) * (float)len / EN_SR;
                if (v->alfo >= 1.0f)
                    v->alfo -= 1.0f;
                fc = en_fase_suave ? 600.0f * fm_exp2f(1.3f * (0.5f + 0.5f * sine(v->alfo)))
                                   : 300.0f * fm_exp2f(3.3f * (0.5f + 0.5f * sine(v->alfo)));
                t = fm_tanf(FM_PI * fc * (1.0f / EN_SR));
                vz_pa[k][sb] = (t - 1.0f) / (t + 1.0f);
            }
            if (v->vib_on && v->len > 0) {      /* vibrato retrasado: desde el 40 %, más hondo en el último tercio */
                float x = (float)v->t / (float)v->len, d;
                d = x < 0.4f ? 0.0f : x < 0.667f ? (x - 0.4f) * (0.53f / 0.267f) : 0.53f + (x - 0.667f) * (0.47f / 0.333f);
                v->vib_ph += 5.2f * (float)len / EN_SR;
                if (v->vib_ph >= 1.0f)
                    v->vib_ph -= 1.0f;
                p += fm_minf(d, 1.0f) * v->vib_max * mel_vib * sine(v->vib_ph);   /* 0.2.15: Vibrato (ENV) */
            }
            vz_inc[k][sb] = mtof(p) * (1.0f / EN_SR);
            vz_idt[k][sb] = 1.0f / vz_inc[k][sb];
            {                                   /* 0.2.5: Brillo; 0.2.27: el filtro de cada color */
                static const float F0[VC_N] = {4500.0f, 700.0f, 2600.0f, 900.0f, 3400.0f, 4200.0f, 800.0f, 550.0f, 2800.0f, 1400.0f, 2600.0f},
                                   FE[VC_N] = {0.0f, 2600.0f, 0.0f, 2400.0f, 0.0f, 0.0f, 1200.0f, 0.0f, 0.0f, 1800.0f, 1200.0f};
                const int c = v->color < VC_N ? v->color : 0;
                fr = bri_k * mel_bk * (F0[c] + FE[c] * v->env + (c == VC_METAL ? 4200.0f * v->fenv * v->env :
                                                                c == VC_SYNTHI ? 2600.0f * v->fenv * v->env : 0.0f));
            }
            vz_f[k][sb] = 2.0f * fm_sin_pi(FM_PI * fm_minf(fr * (1.0f / EN_SR), 0.15f));
            if (len < 32) {                     /* el bucle llega a su parte de la rampa, y ahí se queda */
                const float f = (float)len * (1.0f / 32.0f);
                vz_amp[k][nsb] = v->env * v->gain;
                vz_br[k][nsb] = v->breath;
                v->env = e_ant + (v->env - e_ant) * f;
                v->breath = b_ant + (v->breath - b_ant) * f;
                if (v->pitch != v->target)      /* (un trino o un mordente saltan: eso no se suaviza) */
                    v->pitch = p_ant + (v->pitch - p_ant) * f;
                break;
            }
        }
        {                                       /* 0.3.8 (Carlos: "la percepcion de cada sonido es muy distinta"): cada
                                                 * color, a la misma sonoridad (LUFS, dos canciones, 2 min de melodía
                                                 * sola cada una: había 4,4 dB entre el coro y el PWM) */
            static const float GN[VC_N] = {0.95f, 1.23f, 1.18f, 1.07f, 1.08f, 1.42f, 1.04f, 1.22f, 0.99f, 0.86f, 1.32f};
            if (!en_tu)                         /* 0.4.9: con "Tu" la melodía y su segunda voz siguen (la canción no cambia),
                                                 * pero no suenan: la tocas tú */
                EN_FAR(voz_kernel)(n, k, (k ? 0.3f : 0.48f * GN[v->color < VC_N ? v->color : 0]) * mel_lv);   /* 0.2.14: Melodía (Mezcla) */
        }
        if (!k)
            en_mel_pitch = v->pitch + v->bend, en_mel_env = en_tu ? 0.0f : v->env;   /* la melodía, ~1 dB sobre el pad (medido en el simulador) */
    }
}
