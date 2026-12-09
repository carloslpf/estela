/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 los autores de ESTELA
 * El guardián de CPU (en_load, en_overload) sigue al de SAMSARA: Copyright (C) 2026 Tomorrow's Man, MPL-2.0
 * (fm1-samsara app/dsp/amb.c, "the guard"): mismos umbrales, mismos ritmos, otros pasos. */
/* ESTELA 0.1.1 (DISENO.md §4.1, §8.4, §12): incluido en amb.c, dentro de su unidad -O2, para usar su estado.
 *
 *   CANCIÓN   la canción del generador (estela_cancion.c), generada fuera del audio (estela_glue.c) y entregada
 *             con en_song(): cada semicorchea (tick) avanza; cada evento de acorde cambia el pad; los retardos
 *             4-3 / 9-8 suenan y resuelven con un glide corto.
 *   CUERDAS   pad de máquina de cuerdas: por nota, dos sierras PolyBLEP en dos capas desafinadas entre sí; dentro
 *             de una capa todas las notas comparten afinación y deriva (como un divide-down). Envolvente lenta
 *             (Swell: ataque 0,5-8 s, release 2-15 s). Cada capa por su phaser (4 etapas paso todo, LFOs
 *             desfasados); suma; ensemble de 3 líneas moduladas (estéreo); y al bus del pad de AMB-1 (paso bajo
 *             suave por Bright, envíos al eco y a la placa).
 *   GUARDIÁN  si la CPU pasa del 62 % se quita un paso (cada 0,4 s, hasta 3); 20 s por debajo del 50 %, se
 *             devuelve uno. 1: colas cortas; 2: la segunda capa y su phaser fuera; 3: tres notas y sin ensemble.
 *             Todo con fundidos. En el simulador la CPU es 0 (salvo "load N"): no actúa solo. */

/* ------------------------------------------------------------ el guardián --- */
volatile uint8_t en_shed;
static volatile uint8_t shed_hit;
static uint32_t shed_up_ms, shed_calm_ms;
static uint8_t shed_begun;
void en_overload(void) { shed_hit = 1; }
void en_load(uint32_t pct, uint32_t ms)
{
    if (!shed_begun) {
        shed_begun = 1;
        shed_up_ms = ms - 400u;
        shed_calm_ms = ms;
    }
    if (shed_hit) {
        shed_hit = 0;
        pct = 100u;
    }
    if (pct >= EN_SHED_UP) {
        shed_calm_ms = ms;
        if (en_shed < 3u && ms - shed_up_ms >= 400u) {
            en_shed++;
            shed_up_ms = ms;
        }
    } else if (pct > EN_SHED_DOWN) {
        shed_calm_ms = ms;                      /* entre los dos umbrales: se queda donde está */
    } else if (en_shed && ms - shed_calm_ms >= 20000u) {
        en_shed--;
        shed_calm_ms = ms;
    }
}

/* ------------------------------------------------------------- las cuerdas --- */
#define NSTR 8                                  /* 4 que suenan + 4 colas */
#define STR_LO 48
#define STR_HI 74
typedef struct {
    float note, target;                         /* MIDI; target: a dónde va el glide de un retardo */
    float ph[2], inc[2];
    float amp, tgt, k;                          /* envolvente: un polo hacia tgt, coeficiente k por muestra */
    uint8_t on;                                 /* 0 libre, 1 suena, 2 se apaga */
    uint8_t slot, midi_note;
} str_t;
static str_t sv[NSTR];
static int8_t slot_v[EN_NPAD] = {-1, -1, -1, -1};
static float strA[BLK], strB[BLK];
static float lay_det[2];                        /* desafinación de cada capa, en semitonos */
static float gB = 1.0f, ens_g = 1.0f, ens_w2 = 0.0f;   /* 0.2.9: ens_w2, el ancho */           /* la segunda capa y el ensemble (el guardián los funde) */
static float ph_lfo[2], ph_a[2], ph_s[2][4], ph_fb[2];
/* 0.3.6: el búfer del ensemble en 16 bits: en los mismos 4 KB caben 46 ms (antes 23 en coma flotante), y así el retardo
 * de las cuerdas puede llegar a 35 ms sin gastar RAM */
#define ENS_N 2048
#define ENS_K 4096.0f                           /* (0.3.7.1: margen hasta 8; con 16384 recortaba a 2) */
static int16_t ens[ENS_N];
/* 0.2.17 (idea de Carlos, como en los arpegios): en algunas canciones (4 de cada 10, de la semilla) el centro del pad va
 * a un lado y su copia, 12-20 ms más tarde, al otro: más ancho sin sonar a eco. La copia se lee del búfer del ensemble
 * (que ya guarda el pad de los últimos 23 ms): no gasta memoria. El coro del ensemble sigue igual. */
static uint32_t pad_hs_sem = 1u;
static int pad_hs = 0, pad_hs_d = 700;          /* 0 sin retardo; +1 el pad a la izquierda y la copia a la derecha; -1 al revés */
/* 0.3.6 (Carlos: el seco a un lado y la copia retrasada al otro, como sonido de base): en 85 de cada 100 canciones,
 * 15-25 ms, que se mueve ±1,5 ms muy despacio (el sonido flota entre los dos lados); el coro, algo más bajo con él.
 * en_haas_ms, si no es 0, fija el retardo (para comparar: el simulador, "haas_ms N") */
volatile int en_haas_ms, en_haas_mel = -1;
static float pad_hs_lfo;
#define HS_MUEVE 0.0f                           /* 0.3.7.1: quieto, como en la 0.3.3 (0.3.6: 0,0015, ±1,5 ms) */
#define HS_CORO 1.0f                            /* 0.3.7.1: el coro, como en la 0.3.3 (0.3.6: 0,8 con retardo) */
static int ens_w;
static float ens_lfo[2];

/* ESTELA 0.2.26 (Carlos; ESTUDIO_cuerdas_phaser.md): el carácter de las cuerdas, uno por canción (de la semilla, sin
 * tocar el azar): la velocidad del phaser (de una vuelta cada ~30 s a un remolino de ~2 s), su color (la
 * realimentación, como el conmutador Color de aquel phaser de 4 etapas: de suave a hueco), su recorrido (grave,
 * normal o alto), al compás (una vuelta cada 2, 4 u 8 compases) o libre, en estéreo (cada capa a un lado, con su
 * phaser) o en el centro, cuerdas de cinta (un temblor lento e irregular de afinación) y cuánto ensemble. La mayoría,
 * cerca de como sonaba; unas pocas, en los extremos. Y dentro de la canción el phaser cambia con la sección: más
 * despacio en las estrofas, más rápido y con más color en el estribillo, casi quieto en el puente. */
enum { CC_VEL_NORMAL, CC_VEL_LENTA, CC_VEL_RAPIDA, CC_VEL_REMOLINO };
static struct {
    uint32_t sem;
    uint8_t vel, recorrido, compas, estereo, cinta, ens;   /* recorrido 0 normal, 1 grave, 2 alto; compas 0 libre, o 2/4/8 */
    float rate, color, f_lo, oct, ens_k;
} cc = {1u, 0, 0, 0, 0, 0, 2, 1.0f, 0.45f, 250.0f, 3.32f, 1.0f};
static float cc_sec_v = 1.0f, cc_sec_c = 0.0f, cc_col = 0.45f, cc_wow[2], cc_wow_v;
/* 0.2.29 (ESTUDIO_efectos.md): la fase lenta. En algunas canciones (45 %), una vez, en el puente (o si no hay, al
 * empezar), el pad entero pasa unos compases (4-8) por su phaser hondo y despacio, como si girara todo; y vuelve */
static int cc_fl_ini = -1, cc_fl_fin = -1;
/* 0.2.30 (Carlos): el registro de 4' (como en los órganos: la misma nota una octava arriba, el brillo de violines
 * sobre violas) en algunas canciones (~23 %): en la capa A, una sierra más al doble de la fase (sin oscilador nuevo).
 * El guardián lo quita el primero (paso 1) */
static uint8_t cc_r4;
volatile uint8_t en_cc_r4;
static float cc_fl;
volatile uint8_t en_fase_lenta;
volatile uint8_t en_cc_vel, en_cc_rec, en_cc_compas, en_cc_estereo, en_cc_cinta, en_cc_ens;   /* para la pantalla */

static void cc_elegir(uint32_t sem)
{
    static const float VEL[4] = {1.0f, 0.3f, 1.9f, 4.2f}, COL[3] = {0.25f, 0.45f, 0.68f}, ENS[4] = {0.0f, 0.6f, 1.0f, 1.35f};
    uint32_t h = sem * 0x2C1B3C6Du + 0x297A2D39u, u;
    h ^= h >> 16;
    h *= 0x7FEB352Du;
    h ^= h >> 15;
    u = h % 100u;                               /* velocidad: 50 % la de siempre, 25 lenta, 17 rápida, 8 remolino */
    cc.vel = (uint8_t)(u < 50u ? CC_VEL_NORMAL : u < 75u ? CC_VEL_LENTA : u < 92u ? CC_VEL_RAPIDA : CC_VEL_REMOLINO);
    u = (h >> 7) % 100u;                        /* color: 25 suave, 50 medio, 25 hueco */
    cc.color = COL[u < 25u ? 0 : u < 75u ? 1 : 2];
    u = (h >> 12) % 100u;                       /* recorrido: 60 normal, 20 grave, 20 alto */
    cc.recorrido = (uint8_t)(u < 60u ? 0 : u < 80u ? 1 : 2);
    cc.f_lo = cc.recorrido == 1 ? 150.0f : cc.recorrido == 2 ? 600.0f : 250.0f;
    cc.oct = cc.recorrido == 1 ? 3.0f : cc.recorrido == 2 ? 3.06f : 3.32f;
    u = (h >> 17) % 100u;                       /* al compás: 30 % (una vuelta cada 2, 4 u 8 compases) */
    cc.compas = (uint8_t)(u < 30u ? (u < 10u ? 2 : u < 20u ? 4 : 8) : 0);
    cc.estereo = (uint8_t)((h >> 22) % 100u < 30u);
    cc.cinta = (uint8_t)((h >> 25) % 100u < 22u);
    u = (h >> 28) % 16u;                        /* ensemble: 1 de 16 seco, 3 poco, 9 como siempre, 3 ancho */
    cc.ens = (uint8_t)(u < 1u ? 0 : u < 4u ? 1 : u < 13u ? 2 : 3);
    cc.ens_k = ENS[cc.ens] * (cc.cinta ? 0.6f : 1.0f);   /* (la cinta, con menos coro) */
    cc.rate = VEL[cc.vel];
    cc.sem = sem;
    cc_r4 = (uint8_t)((h * 0x85EBCA6Bu >> 24) % 100u < 20u);   /* 0.2.30: el registro de 4' (~23 %) */
    en_cc_r4 = cc_r4;
    cc_fl_ini = cc_fl_fin = -1;                 /* 0.2.29: la fase lenta */
    if (song && (h * 0x9E3779B1u >> 25) % 100u < 45u) {
        int s, t0 = -1;
        for (s = 0; s < song->nsec && t0 < 0; s++)
            if (song->sec[s].tipo == SEC_PUENTE)
                t0 = song->sec[s].ini;
        if (t0 < 0 && song->nsec > 1)
            t0 = song->sec[0].ini + 16;         /* sin puente: al empezar, después del primer compás */
        if (t0 >= 0) {
            cc_fl_ini = t0;
            cc_fl_fin = t0 + 16 * (4 + (int)((h >> 3) % 5u));
        }
    }
    en_cc_vel = cc.vel, en_cc_rec = cc.recorrido, en_cc_compas = cc.compas, en_cc_estereo = cc.estereo;
    en_cc_cinta = cc.cinta, en_cc_ens = cc.ens;
}

static float env_k(float secs) { return 1.0f - fm_expf(-4.0f / (fm_maxf(secs, 0.05f) * EN_SR)); }
static float str_att(void) { return 0.5f * fm_exp2f(swell * 0.04f); }    /* Swell 0..100: 0,5 .. 8 s */
static float str_rel(void) { return 2.0f * fm_exp2f(swell * 0.0291f); }  /* 2 .. 15 s */

static void str_release(int v, float secs)
{
    str_t *s = &sv[v];
    if (s->on != 1)
        return;
    s->on = 2;
    s->tgt = 0.0f;
    s->k = env_k(secs);
    if (en_playing && s->midi_note)
        midi(0x80, s->midi_note, 0);
}

static int str_start(int slot, int note)
{
    int v, best = -1;
    float lo = 9.0f;
    for (v = 0; v < NSTR; v++) {                /* una libre, o la cola más baja */
        float a = sv[v].on == 0 ? -1.0f : sv[v].on == 2 ? sv[v].amp : 99.0f;
        if (a < lo) {
            lo = a;
            best = v;
        }
    }
    if (best < 0)
        return -1;
    {
        str_t *s = &sv[best];
        s->note = s->target = (float)note;
        s->on = 1;
        s->slot = (uint8_t)slot;
        s->tgt = 1.0f;
        s->k = env_k(str_att());
        if (lo < 0.0f) {                        /* libre: desde cero, con fase propia */
            s->amp = 0.0f;
            s->ph[0] = 0.137f * (float)best;    /* fases fijas: sin tocar el azar de AMB-1 (las campanas siguen igual) */
            s->ph[1] = 0.5f + 0.071f * (float)best;
        }
        s->midi_note = (uint8_t)note;
        if (en_playing)
            midi(0x90, (uint32_t)note, 70);
    }
    return best;
}

/* un acorde nuevo (o la resolución de un retardo, glide = 1): las notas comunes siguen; las demás se van con su
 * release y entran las nuevas con su ataque; en un glide, la voz se desliza a su nota (un semitono o dos) */
static void str_chord(const int *pcs, int nt, int glide)
{
    int from[EN_NPAD], to[EN_NPAD], i;
    for (i = 0; i < EN_NPAD; i++)
        from[i] = slot_v[i] >= 0 ? (int)(sv[slot_v[i]].target + 0.5f) : 55 + 5 * i;
    en_voice_lead(from, pcs, nt, to, STR_LO, STR_HI);
    for (i = 0; i < EN_NPAD; i++) {
        int v = slot_v[i];
        if (en_shed >= 3u && i == 3) {          /* el guardián: tres notas */
            if (v >= 0)
                str_release(v, 0.5f);
            slot_v[i] = -1;
            continue;
        }
        if (v >= 0 && sv[v].on == 1 && (int)(sv[v].target + 0.5f) == to[i])
            continue;                           /* nota común: sigue */
        if (v >= 0 && sv[v].on == 1 && glide && to[i] - (int)(sv[v].target + 0.5f) <= 2 &&
            (int)(sv[v].target + 0.5f) - to[i] <= 2) {
            if (en_playing) {
                midi(0x80, sv[v].midi_note, 0);
                midi(0x90, (uint32_t)to[i], 70);
            }
            sv[v].target = (float)to[i];
            sv[v].midi_note = (uint8_t)to[i];
            continue;
        }
        if (v >= 0)
            str_release(v, str_rel());
        slot_v[i] = (int8_t)(en_playing ? str_start(i, to[i]) : -1);
    }
    for (i = 0; i < nt && i < 4; i++)
        chord_pcs[i] = pcs[i];
    chord_nt = nt;
    for (i = 0; i < EN_NPAD; i++)
        en_chord[i] = (uint8_t)to[i];
    en_chord_root = (uint8_t)pcs[0];
    en_chord_n = (uint8_t)nt;
}

static void str_all_off(float secs)
{
    int v;
    for (v = 0; v < NSTR; v++)
        str_release(v, secs);
    for (v = 0; v < EN_NPAD; v++)
        slot_v[v] = -1;
}

static void str_control(void)                   /* cada 32 muestras: afinación de las capas */
{
    lay_det[0] = (-0.04f + 0.03f * motion * mod[0].v) ;   /* -4 y +4 cents, con ±3 de deriva por capa */
    lay_det[1] = (0.04f + 0.03f * motion * mod[1].v);
}

static void phaser_coef(int b)                  /* el LFO de cada capa: 0,11 y 0,07 Hz, de 250 Hz a 2,5 kHz (0.2.26: */
{                                               /* según el carácter de la canción y la sección) */
    float f, t, r;
    if (cc.compas && song && song->bpm)         /* al compás: una vuelta cada 2, 4 u 8 compases (la capa B, la mitad) */
        r = ((float)song->bpm + (float)tempo_resp * 0.1f) / (240.0f * (float)cc.compas) * (b ? 0.5f : 1.0f);
    else
        r = (b ? 0.07f : 0.11f) * cc.rate;
    r *= cc_sec_v;
    r += ((b ? 0.07f : 0.09f) - r) * cc_fl;     /* 0.2.29: en la fase lenta, una vuelta cada ~11-14 s */
    ph_lfo[b] += r * 32.0f / EN_SR;
    if (ph_lfo[b] >= 1.0f)
        ph_lfo[b] -= 1.0f;
    f = cc.f_lo * (1.0f - 0.3f * cc_fl) * fm_exp2f((cc.oct + 0.5f * cc_fl) * (0.5f + 0.5f * sine(ph_lfo[b] + (b ? 0.5f : 0.0f))));
    t = fm_tanf(FM_PI * f * (1.0f / EN_SR));
    ph_a[b] = (t - 1.0f) / (t + 1.0f);
}

/* 0.1.2: el bucle de muestras de las cuerdas corre desde la RAM (EN_RAM: fuera de los fallos de la caché de la
 * flash), y todo lo que llama a funciones (afinación, coeficientes del phaser, el ensemble) se calcula antes, en la
 * flash, una vez cada 32 muestras, y se le pasa en tablas. Las cuentas son las mismas y en el mismo orden: el sonido
 * de la 0.1.1 sale idéntico muestra a muestra (comprobado en el simulador). */
#define STR_SB (BLK / 32)
static float hs_dl[STR_SB];                     /* 0.3.6: el retardo de las cuerdas, cada 32 muestras */
static float sb_inc[NSTR][STR_SB][2], sb_idt[NSTR][STR_SB][2];
static float sb_pa[2][STR_SB], sb_ed[STR_SB][3];

static inline __attribute__((always_inline)) float phaser(int b, float a, float x)
{
    float y = x + cc_col * ph_fb[b];          /* 0.2.26: el color (antes siempre 0,45) */
    int k;
    for (k = 0; k < 4; k++) {
        float o = a * y + ph_s[b][k];
        ph_s[b][k] = y - a * o;
        y = o;
    }
    ph_fb[b] = y;
    return 0.5f * (x + y);
}

static inline __attribute__((always_inline)) float blep_saw_i(float t, float dt, float idt)   /* blep_saw de AMB-1, con 1/dt */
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

EN_RAM static void str_kernel(uint32_t n, float g, int two)
{
    uint32_t j;
    int v, b;
    const int hs = en_haas_ms > 0 && !pad_hs ? 1 : pad_hs;
    const float est = cc.estereo ? 0.3f * gB : 0.0f;   /* 0.2.26 (sin la capa B, el guardián: al centro) */
    const float r4 = cc_r4 && en_shed == 0u ? 0.38f : 0.0f;   /* 0.2.30: el 4' */
    for (j = 0; j < n; j++)
        strA[j] = strB[j] = 0.0f;
    for (v = 0; v < NSTR; v++) {
        str_t *s = &sv[v];
        float p0 = s->ph[0], p1 = s->ph[1], amp = s->amp, i0 = 0.0f, i1 = 0.0f, d0 = 1.0f, d1 = 1.0f;
        const float tgt = s->tgt, k = s->k;
        if (!s->on)
            continue;
        for (j = 0; j < n; j++) {
            float a;
            if (!(j & 31u)) {
                i0 = sb_inc[v][j >> 5][0], i1 = sb_inc[v][j >> 5][1];
                d0 = sb_idt[v][j >> 5][0], d1 = sb_idt[v][j >> 5][1];
            }
            amp += (tgt - amp) * k;
            a = blep_saw_i(p0, i0, d0);
            if (r4 > 0.0f) {                    /* 0.2.30: la octava: la misma fase, al doble */
                float p2 = p0 + p0;
                if (p2 >= 1.0f)
                    p2 -= 1.0f;
                a += r4 * blep_saw_i(p2, i0 + i0, 0.5f * d0);
            }
            p0 += i0;
            if (p0 >= 1.0f)
                p0 -= 1.0f;
            strA[j] += a * amp;
            if (two) {
                float c = blep_saw_i(p1, i1, d1);
                p1 += i1;
                if (p1 >= 1.0f)
                    p1 -= 1.0f;
                strB[j] += c * amp;
            }
        }
        s->ph[0] = p0;
        s->ph[1] = p1;
        s->amp = amp;
    }
    for (j = 0; j < n; j++) {
        float m, md, t[3], l, r, pa0 = sb_pa[0][j >> 5], pa1 = sb_pa[1][j >> 5];
        const float *ed = sb_ed[j >> 5];
        float qa = phaser(0, pa0, strA[j]), qb = two ? gB * phaser(1, pa1, strB[j]) : 0.0f, dif;
        m = 0.5f * (qa + qb);                   /* ~ el nivel de AMB-1 con todas sus capas */
        dif = est * (qa - qb);                  /* 0.2.26: en estéreo, cada capa hacia su lado */
        {                                       /* (sin llamar a nada: corre desde la RAM) */
            const float q = m * ENS_K;
            ens[ens_w] = (int16_t)(q > 32767.0f ? 32767.0f : q < -32767.0f ? -32767.0f : q);
        }
        if (hs) {                               /* 0.2.17: el pad, retrasado (0.3.6: que se mueve; con fracción) */
            float d = (float)ens_w - hs_dl[j >> 5];
            int i0;
            float f;
            if (d < 0.0f)
                d += (float)ENS_N;
            i0 = (int)d;
            f = d - (float)i0;
            i0 &= ENS_N - 1;
            md = ((float)ens[i0] + (float)(ens[(i0 + 1) & (ENS_N - 1)] - ens[i0]) * f) * (1.0f / ENS_K);
        } else
            md = m;
        for (b = 0; b < 3; b++) {
            float d = (float)ens_w - ed[b];
            int i0;
            float f;
            if (d < 0.0f)
                d += (float)ENS_N;
            i0 = (int)d;
            f = d - (float)i0;
            i0 &= ENS_N - 1;                    /* (d puede redondear a ENS_N justo) */
            t[b] = ((float)ens[i0] + (float)(ens[(i0 + 1) & (ENS_N - 1)] - ens[i0]) * f) * (1.0f / ENS_K);
        }
        if (++ens_w >= ENS_N)
            ens_w = 0;
        {                                       /* 0.2.9: con ancho, menos centro, más coro y cada lado resta el otro */
            const float c0 = 0.8f - 0.3f * ens_g - 0.15f * ens_w2, c2 = 0.25f * ens_w2;
            const float c1 = ens_g * (0.45f + 0.15f * ens_w2) * (hs ? HS_CORO : 1.0f);   /* 0.3.6: con el retardo, menos coro */
            const float ml = (hs < 0 ? md : m) + dif, mr = (hs > 0 ? md : m) - dif;   /* 0.2.17: la copia al otro lado */
            l = ml * c0 + c1 * (t[0] + 0.6f * t[1]) - c2 * t[2];
            r = mr * c0 + c1 * (t[2] + 0.6f * t[1]) - c2 * t[0];
        }
        padl[j] += l * g;
        padr[j] += r * g;
    }
}

static void render_strings(uint32_t n, float g)
{
    uint32_t sb, nsb = (n + 31u) >> 5;
    int v, b;
    if (song && song->semilla != pad_hs_sem) {  /* 0.2.17: el retardo del pad, de la semilla (sin tocar el azar) */
        uint32_t h = song->semilla * 0x9E3779B1u;
        h ^= h >> 15;
        h *= 0x846CA68Bu;
        h ^= h >> 16;
        pad_hs_sem = song->semilla;
        /* 0.3.7.1 (Carlos: "me gustaba mas como sonaba en la 0.3.3"): otra vez 4 de 10 y 12-20 ms, quieto */
        pad_hs = h % 10u < 4u ? ((h >> 8 & 1u) ? 1 : -1) : 0;
        pad_hs_d = (int)((0.012f + 0.008f * (float)(h >> 12 & 15u) * (1.0f / 15.0f)) * EN_SR);   /* 12-20 ms */
    }
    if (song && song->semilla != cc.sem)        /* 0.2.26: el carácter de las cuerdas de esta canción */
        cc_elegir(song->semilla);
    {                                           /* 0.2.26: el phaser con la sección (se desliza en ~2 s) */
        static const float SV[SEC_N] = {0.7f, 0.8f, 1.4f, 0.4f, 0.7f}, SC[SEC_N] = {0.0f, -0.08f, 0.12f, -0.05f, 0.0f};
        const int sec = song && en_song_sec < SEC_N ? en_song_sec : SEC_ESTROFA;
        const float k = fm_minf((float)n / (2.0f * EN_SR), 1.0f);
        cc_sec_v += ((song ? SV[sec] : 1.0f) - cc_sec_v) * k;
        cc_sec_c += ((song ? SC[sec] : 0.0f) - cc_sec_c) * k;
        {                                       /* 0.2.29: la fase lenta entra y sale en ~3 s */
            const int en = song && en_song_pos >= cc_fl_ini && en_song_pos < cc_fl_fin && cc_fl_ini >= 0;
            cc_fl += ((en ? 1.0f : 0.0f) - cc_fl) * fm_minf((float)n / (3.0f * EN_SR), 1.0f);
            en_fase_lenta = cc_fl > 0.3f;
        }
        cc_col = fm_clampf(cc.color + cc_sec_c + 0.3f * cc_fl, 0.1f, 0.82f);
    }
    if (cc.cinta) {                             /* 0.2.26: la cinta: dos LFO lentos sin relación, ±8 cents */
        cc_wow[0] += 0.53f * (float)n / EN_SR;
        cc_wow[1] += 0.17f * (float)n / EN_SR;
        if (cc_wow[0] >= 1.0f)
            cc_wow[0] -= 1.0f;
        if (cc_wow[1] >= 1.0f)
            cc_wow[1] -= 1.0f;
        cc_wow_v = 0.05f * sine(cc_wow[0]) + 0.035f * sine(cc_wow[1] + 0.3f);
    } else {
        cc_wow_v = 0.0f;
    }
    const int two = gB > 1e-3f;
    const float rel_short = env_k(0.3f);
    int tails = 0;
    for (v = 0; v < NSTR; v++) {                /* en la flash: las colas, la afinación de cada trozo de 32 */
        str_t *s = &sv[v];
        if (!s->on)
            continue;
        if (s->on == 2 && ++tails > (en_shed >= 1u ? 1 : 2))
            s->k = fm_maxf(s->k, rel_short);    /* 0.1.2: dos colas largas como mucho (una con el guardián) */
        for (sb = 0; sb < nsb; sb++) {
            float f;
            s->note += (s->target - s->note) * 0.04f;          /* glide de un retardo: ~20 ms por paso */
            f = mtof(s->note) * (1.0f / EN_SR);
            s->inc[0] = f * fm_exp2f((lay_det[0] + cc_wow_v) * (1.0f / 12.0f));   /* 0.2.26: + la cinta */
            s->inc[1] = f * fm_exp2f((lay_det[1] + cc_wow_v) * (1.0f / 12.0f));
            sb_inc[v][sb][0] = s->inc[0];
            sb_inc[v][sb][1] = s->inc[1];
            sb_idt[v][sb][0] = 1.0f / s->inc[0];   /* 0.1.2: el PolyBLEP sin dividir en cada muestra */
            sb_idt[v][sb][1] = 1.0f / s->inc[1];
        }
    }
    gB += ((en_shed >= 2u ? 0.0f : 1.0f) - gB) * fm_minf((float)n / (0.5f * EN_SR), 1.0f);
    ens_g += ((en_shed >= 3u ? 0.0f : ens_amt * cc.ens_k) - ens_g) * fm_minf((float)n / (0.5f * EN_SR), 1.0f);   /* 0.2.26: x el carácter */
    ens_w2 += ((en_shed >= 3u ? 0.0f : ens_ancho) - ens_w2) * fm_minf((float)n / (0.5f * EN_SR), 1.0f);
    for (sb = 0; sb < nsb; sb++) {              /* los phasers y el ensemble, cada 32 */
        for (b = 0; b < 2; b++) {
            phaser_coef(b);
            sb_pa[b][sb] = ph_a[b];
        }
        ens_lfo[0] += 0.6f * 32.0f / EN_SR;     /* ensemble: un LFO lento y uno rápido, tres fases */
        ens_lfo[1] += 6.1f * 32.0f / EN_SR;
        for (b = 0; b < 2; b++)
            if (ens_lfo[b] >= 1.0f)
                ens_lfo[b] -= 1.0f;
        for (b = 0; b < 3; b++)
            sb_ed[sb][b] = (6.0f + 3.0f * (float)b) * 0.001f * EN_SR +
                           (1.0f + 0.6f * ens_w2) *   /* 0.2.9: hasta 1,6 veces la profundidad (unos 16 cents) */
                               (1.5f * sine(ens_lfo[0] + 0.3333f * (float)b) + 0.2f * sine(ens_lfo[1] + 0.3333f * (float)b)) *
                               0.001f * EN_SR;
        pad_hs_lfo += 0.07f * 32.0f / EN_SR;    /* 0.3.6: una vuelta cada ~14 s */
        if (pad_hs_lfo >= 1.0f)
            pad_hs_lfo -= 1.0f;
        hs_dl[sb] = (en_haas_ms > 0 ? (float)en_haas_ms * 0.001f * EN_SR : (float)pad_hs_d) +
                    HS_MUEVE * EN_SR * sine(pad_hs_lfo);
    }
    EN_FAR(str_kernel)(n, g, two);
    for (v = 0; v < NSTR; v++) {
        str_t *s = &sv[v];
        if (s->on == 2 && s->amp < 1e-3f) {      /* 0.1.2: -60 dB basta (antes -80): las colas duran menos */
            s->on = 0;
            s->amp = 0.0f;
        }
    }
    for (b = 0; b < 2; b++) {
        int k;
        ph_fb[b] = fm_flush(ph_fb[b]);
        for (k = 0; k < 4; k++)
            ph_s[b][k] = fm_flush(ph_s[b][k]);
    }
}

/* ------------------------------------------------------------- la canción --- */
volatile uint8_t en_song_done, en_song_sec;
volatile int16_t en_song_pos, en_song_len;
static const esc_cancion *volatile song_next;
static int song_t, song_e;
static uint8_t song_pad;                        /* 0.2.0: el pad suena en este momento de la canción */
static const esc_evento_acorde *song_ev;
void en_song(const esc_cancion *c)
{
    song_next = c;
    BARRIER();
    post(C_SONG, 0, 0);
}

static void song_chord(const esc_evento_acorde *e, int con_retardo, int glide)
{
    uint8_t p[4];
    int pcs[4], nt = esc_tonos(e->ac, p), i;
    for (i = 0; i < nt; i++)
        pcs[i] = (song->tonica_pc + p[i]) % 12;
    if (con_retardo && e->retardo != RET_NO) {  /* la nota que resuelve, sustituida por la suspendida */
        int rz = ESC_VOCAB[e->ac.id].raiz + e->ac.trans;
        int res = e->retardo == RET_43 ? rz + (ESC_VOCAB[e->ac.id].mayor ? 4 : 3) : rz;
        int sus = e->retardo == RET_43 ? rz + 5 : rz + 2;
        res = (song->tonica_pc + res) % 12;
        sus = (song->tonica_pc + sus) % 12;
        for (i = 0; i < nt; i++)
            if (pcs[i] == res && i > 0) {       /* (la raíz se queda en su sitio para el nombre del acorde) */
                pcs[i] = sus;
                break;
            }
        if (i == nt && pcs[0] == res && nt < 4)
            pcs[nt++] = sus;                    /* 9-8 sobre la raíz: la 9ª se suma y la raíz resuelve después */
    }
    str_chord(pcs, nt, glide);
}

int en_tempo_resp(void) { return tempo_resp; }

static void song_load(void)
{
    song = song_next;
    song_t = song_e = 0;
    song_pad = 1;                               /* lo que sonaba se va si la canción nueva empieza sin pad */
    song_ev = 0;
    en_song_done = 0;
    en_song_pos = 0;
    en_song_len = song ? song->total : 0;
    tempo_resp = 0;                             /* 0.3.4: cada canción empieza en su tempo */
    if (song && song->bpm)
        apply(P_TEMPO, song->bpm);
    sp_song_load();
    vz_song_load();
    ar_song_load();
    pc_song_load();
}

static void song_tick(void)                     /* cada semicorchea */
{
    int s;
    if (!song || en_frozen)
        return;
    if (song_t >= song->total) {
        en_song_done = 1;
        return;
    }
    {                                           /* 0.2.0: el pad entra y sale donde lo dice el arreglo */
        int on = esc_capa_activa(song, CAPA_PAD, song_t);
        if (!on && song_pad)
            str_all_off(str_rel());
        else if (on && !song_pad && song_ev)
            song_chord(song_ev, 0, 0);
        song_pad = (uint8_t)on;
    }
    while (song_e < song->nacs && song->acs[song_e].ini <= song_t) {
        song_ev = &song->acs[song_e++];
        if (song_pad)
            song_chord(song_ev, 1, 0);
        bajo_acorde(song_ev);                   /* 0.2.0: el bajo y la nota pedal */
    }
    if (song_pad && song_ev && song_ev->retardo != RET_NO && song_t == song_ev->ini + song_ev->ret_dur)
        song_chord(song_ev, 0, 1);              /* el retardo resuelve */
    bass.rest = (uint8_t)!esc_capa_activa(song, CAPA_BAJO, song_t);
    for (s = 0; s + 1 < song->nsec && song->sec[s + 1].ini <= song_t; s++)
        ;
    en_song_sec = song->sec[s].tipo;
    if (song->respira) {                        /* 0.3.4: el tempo que respira, poco a poco a lo largo de la sección */
        const int v = esc_resp_en(song, song_t);
        if (v != tempo_resp && par[P_TEMPO] > 0) {
            tempo_resp = v;
            tempo_set();
        }
    }
    sp_song_tick(song_t);                       /* 0.1.2: los efectos de la canción */
    vz_song_tick(song_t);                       /* 0.1.3: la melodía */
    ar_song_tick(song_t);                       /* 0.2.0: arpegio y secuencia grave */
    pc_song_tick(song_t);                       /* 0.2.1: la percusión */
    song_t++;
    en_song_pos = (int16_t)song_t;
}

static void song_resume(void)                   /* PLAY: las cuerdas entran en el acorde que toca */
{
    if (song && song_ev && song_pad)
        song_chord(song_ev, 0, 0);
    else if (!song && chord_nt && par[P_PADTONE] == 2)
        str_chord(chord_pcs, chord_nt, 0);       /* sin canción: el acorde de AMB-1 */
}

static void str_quiet(void)
{
    int v;
    for (v = 0; v < NSTR; v++)
        sv[v].on = 0, sv[v].amp = 0.0f;
    for (v = 0; v < EN_NPAD; v++)
        slot_v[v] = -1;
}
