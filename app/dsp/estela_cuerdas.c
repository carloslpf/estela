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
static float gB = 1.0f, ens_g = 1.0f;           /* la segunda capa y el ensemble (el guardián los funde) */
static float ph_lfo[2], ph_a[2], ph_s[2][4], ph_fb[2];
#define ENS_N 1024
static float ens[ENS_N];
static int ens_w;
static float ens_lfo[2], ens_d[3];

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

static void phaser_coef(int b)                  /* el LFO de cada capa: 0,11 y 0,07 Hz, de 250 Hz a 2,5 kHz */
{
    float f, t;
    ph_lfo[b] += (b ? 0.07f : 0.11f) * 32.0f / EN_SR;
    if (ph_lfo[b] >= 1.0f)
        ph_lfo[b] -= 1.0f;
    f = 250.0f * fm_exp2f(3.32f * (0.5f + 0.5f * sine(ph_lfo[b] + (b ? 0.5f : 0.0f))));
    t = fm_tanf(FM_PI * f * (1.0f / EN_SR));
    ph_a[b] = (t - 1.0f) / (t + 1.0f);
}

static inline float phaser(int b, float x)
{
    float a = ph_a[b], y = x + 0.45f * ph_fb[b];
    int k;
    for (k = 0; k < 4; k++) {
        float o = a * y + ph_s[b][k];
        ph_s[b][k] = y - a * o;
        y = o;
    }
    ph_fb[b] = y;
    return 0.5f * (x + y);
}

static void render_strings(uint32_t n, float g)
{
    uint32_t j;
    int v, b;
    const int two = gB > 1e-3f;
    const float rel_short = env_k(0.3f);
    int tails = 0;
    for (j = 0; j < n; j++)
        strA[j] = strB[j] = 0.0f;
    for (v = 0; v < NSTR; v++) {
        str_t *s = &sv[v];
        float p0 = s->ph[0], p1 = s->ph[1], amp = s->amp;
        if (!s->on)
            continue;
        if (s->on == 2 && en_shed >= 1u && ++tails > 1)
            s->k = fm_maxf(s->k, rel_short);    /* el guardián: una cola larga como mucho */
        for (j = 0; j < n; j++) {
            float a;
            if (!(j & 31u)) {
                float f;
                s->note += (s->target - s->note) * 0.04f;          /* glide de un retardo: ~20 ms por paso */
                f = mtof(s->note) * (1.0f / EN_SR);
                s->inc[0] = f * fm_exp2f(lay_det[0] * (1.0f / 12.0f));
                s->inc[1] = f * fm_exp2f(lay_det[1] * (1.0f / 12.0f));
            }
            amp += (s->tgt - amp) * s->k;
            a = blep_saw(p0, s->inc[0]);
            p0 += s->inc[0];
            if (p0 >= 1.0f)
                p0 -= 1.0f;
            strA[j] += a * amp;
            if (two) {
                float c = blep_saw(p1, s->inc[1]);
                p1 += s->inc[1];
                if (p1 >= 1.0f)
                    p1 -= 1.0f;
                strB[j] += c * amp;
            }
        }
        s->ph[0] = p0;
        s->ph[1] = p1;
        s->amp = amp;
        if (s->on == 2 && amp < 1e-4f) {
            s->on = 0;
            s->amp = 0.0f;
        }
    }
    gB += ((en_shed >= 2u ? 0.0f : 1.0f) - gB) * fm_minf((float)n / (0.5f * EN_SR), 1.0f);
    ens_g += ((en_shed >= 3u ? 0.0f : 1.0f) - ens_g) * fm_minf((float)n / (0.5f * EN_SR), 1.0f);
    for (j = 0; j < n; j++) {
        float m, t[3], l, r;
        if (!(j & 31u)) {
            for (b = 0; b < 2; b++)
                phaser_coef(b);
            ens_lfo[0] += 0.6f * 32.0f / EN_SR;  /* ensemble: un LFO lento y uno rápido, tres fases */
            ens_lfo[1] += 6.1f * 32.0f / EN_SR;
            for (b = 0; b < 2; b++)
                if (ens_lfo[b] >= 1.0f)
                    ens_lfo[b] -= 1.0f;
            for (b = 0; b < 3; b++)
                ens_d[b] = (6.0f + 3.0f * (float)b) * 0.001f * EN_SR +
                           (1.5f * sine(ens_lfo[0] + 0.3333f * (float)b) + 0.2f * sine(ens_lfo[1] + 0.3333f * (float)b)) *
                               0.001f * EN_SR;
        }
        m = phaser(0, strA[j]);
        if (two)
            m += gB * phaser(1, strB[j]);
        m *= 0.5f;                              /* ~ el nivel de AMB-1 con todas sus capas */
        ens[ens_w] = m;
        for (b = 0; b < 3; b++) {
            float d = (float)ens_w - ens_d[b];
            int i0;
            float f;
            if (d < 0.0f)
                d += (float)ENS_N;
            i0 = (int)d;
            f = d - (float)i0;
            i0 &= ENS_N - 1;                    /* (d puede redondear a ENS_N justo) */
            t[b] = ens[i0] + (ens[(i0 + 1) & (ENS_N - 1)] - ens[i0]) * f;
        }
        if (++ens_w >= ENS_N)
            ens_w = 0;
        l = m * (1.0f - 0.5f * ens_g) + ens_g * 0.45f * (t[0] + 0.6f * t[1]);
        r = m * (1.0f - 0.5f * ens_g) + ens_g * 0.45f * (t[2] + 0.6f * t[1]);
        padl[j] += l * g;
        padr[j] += r * g;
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

static void song_load(void)
{
    song = song_next;
    song_t = song_e = 0;
    song_ev = 0;
    en_song_done = 0;
    en_song_pos = 0;
    en_song_len = song ? song->total : 0;
    if (song && song->bpm)
        apply(P_TEMPO, song->bpm);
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
    while (song_e < song->nacs && song->acs[song_e].ini <= song_t) {
        song_ev = &song->acs[song_e++];
        song_chord(song_ev, 1, 0);
    }
    if (song_ev && song_ev->retardo != RET_NO && song_t == song_ev->ini + song_ev->ret_dur)
        song_chord(song_ev, 0, 1);              /* el retardo resuelve */
    for (s = 0; s + 1 < song->nsec && song->sec[s + 1].ini <= song_t; s++)
        ;
    en_song_sec = song->sec[s].tipo;
    song_t++;
    en_song_pos = (int16_t)song_t;
}

static void song_resume(void)                   /* PLAY: las cuerdas entran en el acorde que toca */
{
    if (song && song_ev)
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
