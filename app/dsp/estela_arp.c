/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 los autores de ESTELA */
/* ESTELA 0.2.0 (DISENO.md §6.2, §6.6, §6.7, §8.5): el bajo y la nota pedal, el arpegio y la secuencia grave de la
 * canción, incluido en amb.c después de la melodía.
 *
 *   BAJO      el bajo de AMB-1 (seno con suboctava y glide), pero con las notas de la canción: la del bajo de cada
 *             acorde (con sus inversiones), en 36-50, la más cercana a la anterior; con pedal, la misma nota se
 *             sostiene por encima de los cambios de acorde (como el exportador del PC). Calla donde el arreglo
 *             quita la capa. MIDI canal 3 (el de AMB-1).
 *   ARPEGIO   una voz sustractiva: sierra PolyBLEP por un paso bajo resonante (SVF) con su envolvente de filtro, que
 *             el acento abre más. Cuatro maneras, según la canción: ácido (resonancia alta, slide entre notas
 *             ligadas), puerta (tipo trance: notas cortas, al 55 %), rodante y eco (suave, mucho eco de cinta).
 *             Pasea despacio por el estéreo. MIDI canal 7.
 *   SECUENCIA la secuencia grave, la misma voz más oscura, en el centro. MIDI canal 8.
 *   CONTRA    0.2.10: en algunas canciones, un segundo arpegio una octava más bajo que toca en los huecos del primero
 *             (síncopa); la misma voz, algo más oscura, al otro lado del estéreo. MIDI canal 9.
 *   ALTO      0.2.12: en algunas de esas, un tercero una octava por encima del arpegio, en la parte media y
 *             medio-final; algo más brillante y más bajo de nivel. MIDI canal 11 (el 10 es la percusión).
 *
 * Las notas, sus acentos y sus slides salen de esc_nota_arreglo (el generador): aquí solo se tocan. Como las otras
 * voces de ESTELA: control cada 32 muestras en la flash, bucle de muestras (arp_kernel) en la RAM. El guardián: en
 * el paso 2 la secuencia grave no empieza notas; en el 3, tampoco el arpegio. */

/* ------------------------------------------------------------------ el bajo --- */
static int bajo_prev = 43, bajo_pedal = -1;
volatile uint8_t en_bass_note, en_bass_hits;    /* 0.2.2: para la pantalla */

static void bajo_nota(int n)
{
    n += 12 * par[P_BASSOCT];                   /* 0.2.6: Octava (LFO) */
    bass.target = (float)n;
    if (bass.amp < 1e-4f)
        bass.note = bass.target;
    if (en_playing && bass.midi_note != n) {
        if (bass.midi_note)
            midi(0x82, bass.midi_note, 0);
        midi(0x92, (uint32_t)n, 72);
    }
    bass.midi_note = (uint8_t)n;
    en_bass_note = (uint8_t)n;
    en_bass_hits++;
}

static void bajo_acorde(const esc_evento_acorde *e)   /* un acorde nuevo de la canción */
{
    int pc = (e->bajo + song->tonica_pc) % 12, k, nota = 36, mejor = 99;
    if (e->pedal && e->bajo == bajo_pedal)
        return;                                 /* pedal: la misma nota sigue */
    for (k = 36; k <= 50; k++)                  /* (0.2.6: la octava del mando, en bajo_nota) */
        if (k % 12 == pc && (k > bajo_prev ? k - bajo_prev : bajo_prev - k) < mejor) {
            mejor = k > bajo_prev ? k - bajo_prev : bajo_prev - k;
            nota = k;
        }
    bajo_pedal = e->pedal ? e->bajo : -1;
    bajo_prev = nota;
    bajo_nota(nota);
}

/* ----------------------------------------------------------- arpegio y secuencia --- */
#define AR_N 4                                  /* 0 arpegio, 1 secuencia, 2 contra (0.2.10), 3 alto (0.2.12) */
typedef struct {
    uint8_t estilo, midi_ch, midi_note, sonando, slide;
    int32_t t, gate;                            /* muestras desde la nota; cuándo se suelta */
    float pitch, target, porta;
    float env, env_tgt;                         /* amplitud */
    float fenv, fdec;                           /* envolvente del filtro y su caída por trozo */
    float gain, acc;
    float base, depth, q;                       /* el filtro: corte base (Hz), octavas que abre la envolvente, 1/Q */
    float ph, s1, s2;
    float pan_ph, pan_w;                        /* paseo por el estéreo */
    float send_e, send_r;
} ar_t;
static ar_t ar[AR_N];
/* 0.2.11 (idea de Carlos): el estéreo de los arpegios, según la canción. 0.2.13 (Carlos): ya no hay modo fijo; la
 * canción elige, mitad y mitad, entre:
 *   BARRIDO  el contra (grave) empieza a la izquierda y el arpegio (medio) a la derecha, y van cruzándose en espejo
 *            (~20 s la vuelta): cuando uno va hacia la derecha el otro va hacia la izquierda
 *   RETARDO  quietos: el arpegio del todo a la derecha con una copia retrasada 12-24 ms a la izquierda, y el contra del
 *            todo a la izquierda con su copia a la derecha (efecto de precedencia: más ancho sin que se oiga como eco)
 * El alto elige por su cuenta (de la semilla) entre barrido (a un cuarto de vuelta de los otros) y retardo (a un lado,
 * con su copia al otro). La secuencia grave sigue en el centro. */
enum { PAN_BARRIDO, PAN_RETARDO };
#define ARP_BAJA 0.75f                          /* 0.2.13.1 (Carlos): los tres arpegios 2,5 dB más bajos, para la melodía */
#define HAAS_N 1024                             /* 23 ms a 44,1 kHz: cabe el retardo más largo */
#define HAAS_K 16384.0f                         /* 0.2.13: las copias en 16 bits (tres de 2 KB; en float no cabían) */
static uint8_t ar_pan_modo, ar_alto_modo;
static float ar_alto_lado = 1.0f, ar_pan;
static int ar_haas_d[3] = { 600, 700, 800 }, ar_hw[3];
static int16_t ar_hbuf[3][HAAS_N];              /* 0 arpegio, 1 contra, 2 alto */
static float ar_inc[AR_N][STR_SB], ar_idt[AR_N][STR_SB], ar_amp[AR_N][STR_SB + 1], ar_f[AR_N][STR_SB],
    ar_pl[AR_N][STR_SB], ar_pr[AR_N][STR_SB];

static void ar_song_load(void)
{
    int k;
    bajo_pedal = -1;
    if (!song)
        return;
    for (k = 0; k < AR_N; k++) {
        ar_t *a = &ar[k];
        const esc_patron *pt = k == 1 ? &song->arr.seq : &song->arr.arp[0];   /* (el contra: el estilo del arpegio) */
        a->estilo = pt->estilo;
        a->midi_ch = (uint8_t)(k == 3 ? 10 : 6 + k);   /* (canal 9 de 0-15 es la percusión) */
        switch (a->estilo) {
        case ARP_ACIDO:                         /* resonante, con slide */
            a->base = k ? 180.0f : 320.0f, a->depth = 4.2f, a->q = 0.18f, a->fdec = 0.985f;
            a->send_e = 0.3f, a->send_r = 0.2f;
            break;
        case ARP_PUERTA:                        /* tipo trance: corto y brillante */
            a->base = k ? 260.0f : 900.0f, a->depth = 2.0f, a->q = 0.6f, a->fdec = 0.975f;
            a->send_e = 0.35f, a->send_r = 0.3f;
            break;
        case ARP_RODANTE:
            a->base = k ? 220.0f : 520.0f, a->depth = 3.0f, a->q = 0.45f, a->fdec = 0.97f;
            a->send_e = 0.3f, a->send_r = 0.25f;
            break;
        default:                                /* ARP_ECO: suave, con mucho eco de cinta */
            a->base = k ? 240.0f : 1200.0f, a->depth = 1.2f, a->q = 0.8f, a->fdec = 0.99f;
            a->send_e = 0.7f, a->send_r = 0.35f;
            break;
        }
        if (k == 1)
            a->send_e *= 0.4f, a->send_r *= 0.5f;   /* la secuencia grave: más seca */
        if (k == 2)                                 /* 0.2.10: el contra, algo más seco (0.2.12.1: ya no más oscuro: */
            a->send_e *= 0.7f;                      /* se perdía, 8 dB por debajo del arpegio) */
        if (k == 3)                                 /* 0.2.12: el alto, más brillante (0.2.12.1: el filtro sigue a sus */
            a->base *= 3.0f, a->send_e *= 1.2f;     /* notas, una octava arriba: antes las tapaba, 16 dB por debajo) */
        a->pan_w = k == 1 ? 0.0f : k == 3 ? 0.7f : 0.85f;   /* 0.2.2.1: más abierto; 0.2.13: arpegio y contra, 0,85 */
    }
    {   /* 0.2.11: cómo se colocan los arpegios en esta canción (de la semilla, sin tocar el azar de nadie) */
        uint32_t h = song->semilla * 0x9E3779B9u;
        int i, b;
        h ^= h >> 15;
        h *= 0x85EBCA6Bu;
        h ^= h >> 13;
        ar_pan_modo = (uint8_t)(h % 10u < 5u ? PAN_BARRIDO : PAN_RETARDO);   /* 0.2.13: mitad y mitad, sin fijo */
        ar_alto_modo = (uint8_t)((h >> 20 & 1u) ? PAN_BARRIDO : PAN_RETARDO);   /* el alto, por su cuenta */
        ar_alto_lado = (h >> 21 & 1u) ? 1.0f : -1.0f;
        ar_haas_d[0] = (int)((0.012f + 0.012f * (float)(h >> 9 & 15u) * (1.0f / 15.0f)) * EN_SR);    /* 12-24 ms; */
        ar_haas_d[1] = (int)((0.012f + 0.012f * (float)(h >> 22 & 15u) * (1.0f / 15.0f)) * EN_SR);   /* cada uno el */
        ar_haas_d[2] = (int)((0.012f + 0.012f * (float)(h >> 26 & 15u) * (1.0f / 15.0f)) * EN_SR);   /* suyo */
        ar_pan = 0.0f;                          /* 0.2.13: el barrido empieza con el contra a la izquierda */
        for (b = 0; b < 3; b++) {
            ar_hw[b] = 0;
            for (i = 0; i < HAAS_N; i++)
                ar_hbuf[b][i] = 0;
        }
    }
}

static void ar_off(ar_t *a)
{
    if (a->midi_note) {
        midi(0x80u | a->midi_ch, a->midi_note, 0);
        a->midi_note = 0;
    }
}

static void ar_song_tick(int t)
{
    int k;
    for (k = 0; k < AR_N; k++) {
        ar_t *a = &ar[k];
        int vel, dur, slide, n;
        if (en_shed >= (k ? 2u : 3u))               /* (el contra se va con la secuencia) */
            continue;                           /* el guardián */
        n = esc_nota_arreglo(song, k, t, &vel, &dur, &slide);
        if (!n)
            continue;
        if (k != 1 && n + 12 * par[P_BOCT] >= 24 && n + 12 * par[P_BOCT] <= 100)
            n += 12 * par[P_BOCT];              /* 0.2.6: Octava del arpegio (ARP) */
        {
            const int ligada = a->slide && a->sonando;    /* la anterior pedía slide: se liga, sin volver a atacar */
            ar_off(a);
            if (en_playing) {
                midi(0x90u | a->midi_ch, (uint32_t)n, (uint32_t)vel);
                a->midi_note = (uint8_t)n;
            }
            a->target = (float)n;
            if (!ligada)
                a->pitch = a->target, a->porta = 1.0f;
            else
                a->porta = k32(0.06f);          /* el slide: ~60 ms */
            a->gain = (float)vel * (1.0f / 100.0f);
            a->acc = vel >= 90 ? 1.0f : 0.0f;
            if (!ligada || a->acc > 0.0f)
                a->fenv = 1.0f + 0.6f * a->acc;
            a->t = 0;
            a->gate = a->estilo == ARP_PUERTA ? (int32_t)((float)dur * step_len * 0.55f)
                      : slide                 ? (int32_t)((float)dur * step_len) + (int32_t)(0.003f * EN_SR)
                                              : (int32_t)((float)dur * step_len) - (int32_t)(0.012f * EN_SR);
            a->slide = (uint8_t)slide;
            a->sonando = 1;
            a->env_tgt = 1.0f;
        }
    }
}

static void ar_stop(void)
{
    int k;
    for (k = 0; k < AR_N; k++) {
        ar[k].sonando = 0;
        ar[k].env_tgt = 0.0f;
        ar_off(&ar[k]);
    }
    bajo_pedal = -1;
}

static void ar_quiet(void)
{
    int k;
    for (k = 0; k < AR_N; k++) {
        ar[k].sonando = 0;
        ar[k].env = ar[k].env_tgt = 0.0f;
        ar[k].midi_note = 0;
    }
}

EN_RAM static void arp_kernel(uint32_t n, int k, float g)
{
    ar_t *a = &ar[k];
    uint32_t j;
    float ph = a->ph, s1 = a->s1, s2 = a->s2, inc = 0.0f, idt = 1.0f, f = 0.0f, a0 = 0.0f, da = 0.0f, pl = 0.0f,
          pr = 0.0f;
    const float q = a->q, se = a->send_e * (k == 1 ? seq_eco : arp_eco), sr = a->send_r;   /* 0.2.15: Eco de la secuencia */
    const int hb = k == 0 ? 0 : k == 2 ? 1 : 2;
    const int haas = k != 1 && (k == 3 ? ar_alto_modo : ar_pan_modo) == PAN_RETARDO;
    /* la copia, al otro lado: el arpegio está a la derecha, el contra a la izquierda, el alto donde diga la semilla */
    const float lado = k == 0 ? 1.0f : k == 2 ? -1.0f : ar_alto_lado;
    const float hl = lado > 0.0f ? 0.75f / HAAS_K : 0.0f, hr = lado > 0.0f ? 0.0f : 0.75f / HAAS_K;
    int16_t *hbuf = ar_hbuf[hb];
    int hw = ar_hw[hb];
    const int hd = ar_haas_d[hb];
    for (j = 0; j < n; j++) {
        float x, hp;
        if (!(j & 31u)) {
            uint32_t sb = j >> 5;
            inc = ar_inc[k][sb], idt = ar_idt[k][sb], f = ar_f[k][sb], pl = ar_pl[k][sb], pr = ar_pr[k][sb];
            a0 = ar_amp[k][sb], da = (ar_amp[k][sb + 1] - a0) * (1.0f / 32.0f);
        }
        x = blep_saw_i(ph, inc, idt);
        ph += inc;
        if (ph >= 1.0f)
            ph -= 1.0f;
        s2 += f * s1;                           /* SVF (Chamberlin): paso bajo resonante */
        hp = x - s2 - q * s1;
        s1 += f * hp;
        x = s2 * a0 * g;
        a0 += da;
        mixl[j] += x * pl;
        mixr[j] += x * pr;
        if (haas) {                             /* 0.2.11: la copia retrasada (0.2.13: en 16 bits) */
            const float y = (float)hbuf[(hw - hd) & (HAAS_N - 1)];
            const float xc = x * HAAS_K;
            hbuf[hw] = (int16_t)(xc > 32767.0f ? 32767.0f : xc < -32767.0f ? -32767.0f : xc);
            hw = (hw + 1) & (HAAS_N - 1);
            mixl[j] += y * hl;
            mixr[j] += y * hr;
        }
        esend[j] += x * se;
        rsend[j] += x * sr;
    }
    if (haas)
        ar_hw[hb] = hw;
    a->ph = ph;
    a->s1 = en_flush(s1);
    a->s2 = en_flush(s2);
}

static void render_arps(uint32_t n)
{
    uint32_t sb, nsb = (n + 31u) >> 5;
    int k;
    const float up = k32(0.002f), dn = k32(0.03f), pan0 = ar_pan;
    ar_pan += 0.05f * (float)n / EN_SR;         /* 0.2.11: un solo paseo para los dos (en espejo), aunque uno calle */
    if (ar_pan >= 1.0f)
        ar_pan -= 1.0f;
    for (k = 0; k < AR_N; k++) {
        ar_t *a = &ar[k];
        if (!a->sonando && a->env < 1e-4f) {
            a->env = 0.0f;
            continue;
        }
        for (sb = 0; sb <= nsb; sb++) {
            float fc, pn, e_ant, p_ant, f_ant;
            /* 0.2.1: el último trozo puede ser corto (el render se parte en los pulsos de reloj); ahí todo avanza solo
             * lo que dura: antes, un trozo de 2 muestras subía de golpe un tercio del ataque (un chasquido) */
            const int32_t len = (sb + 1u == nsb && (n & 31u)) ? (int32_t)(n & 31u) : 32;
            ar_amp[k][sb] = a->env * a->gain;
            if (sb == nsb)
                break;
            e_ant = a->env, p_ant = a->pitch, f_ant = a->fenv;
            if (a->sonando) {
                if (a->t >= a->gate) {          /* se suelta */
                    a->sonando = 0;
                    a->env_tgt = 0.0f;
                    ar_off(a);
                }
                a->t += len;
            }
            a->env += (a->env_tgt - a->env) * (a->env_tgt > a->env ? up : dn);
            a->pitch += (a->target - a->pitch) * a->porta;
            a->fenv *= a->fdec;
            ar_inc[k][sb] = mtof(a->pitch) * (1.0f / EN_SR);
            ar_idt[k][sb] = 1.0f / ar_inc[k][sb];
            fc = a->base * bri_k * (k == 1 ? seq_fk : arp_fk) * fm_exp2f(a->depth * a->fenv + 0.3f * motion * mod[2].v);   /* 0.2.5: Brillo */
            ar_f[k][sb] = 2.0f * fm_sin_pi(FM_PI * fm_minf(fc * (1.0f / EN_SR), 0.12f));
            if (k == 1)                         /* la secuencia, en el centro */
                pn = 0.0f;
            else if ((k == 3 ? ar_alto_modo : ar_pan_modo) == PAN_BARRIDO) {
                /* 0.2.13: pasean (~20 s la vuelta): el arpegio empieza a la derecha, el contra a la izquierda, en
                 * espejo; el alto, a un cuarto de vuelta de los dos */
                float ph = pan0 + 0.05f * (float)(sb * 32u) / EN_SR + (k == 0 ? 0.25f : k == 2 ? 0.75f : 0.0f);
                if (ph >= 1.0f)
                    ph -= 1.0f;
                pn = a->pan_w * sine(ph);
            } else                              /* con retardo: el original del todo a su lado */
                pn = k == 0 ? 1.0f : k == 2 ? -1.0f : ar_alto_lado;
            ar_pl[k][sb] = fm_cosf((pn + 1.0f) * (FM_PI / 4.0f));
            ar_pr[k][sb] = fm_sinf((pn + 1.0f) * (FM_PI / 4.0f));
            if (len < 32) {                     /* el bucle llega a su parte de la rampa, y ahí se queda */
                const float fr = (float)len * (1.0f / 32.0f);
                ar_amp[k][nsb] = a->env * a->gain;
                a->env = e_ant + (a->env - e_ant) * fr;
                a->pitch = p_ant + (a->pitch - p_ant) * fr;
                a->fenv = f_ant + (a->fenv - f_ant) * fr;
                break;
            }
        }
        EN_FAR(arp_kernel)(n, k, (k == 1 ? 0.22f * seq_lv : k == 2 ? 0.30f * ARP_BAJA * arp_lv * arpg_lv : k == 3 ? 0.34f * ARP_BAJA * arp_lv * arpa_lv : 0.24f * ARP_BAJA * arp_lv * arpm_lv) * dens_g);   /* 0.2.14: y la Mezcla */   /* 0.2.6: niveles de ARP y SEQ */   /* bajo la melodía; 0.2.1.1 y 0.2.2.1: más alto, se perdía con ella */
    }
}
