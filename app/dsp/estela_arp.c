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
 * el paso 2 la secuencia grave no empieza notas; en el 3, tampoco el arpegio.
 *
 * 0.2.28 (Carlos; ESTUDIO_sonidos_arpegios.md): el timbre, aparte de la manera de tocar. Cada canción sortea uno para
 * cada voz (de la semilla, sin tocar ningún azar): SIERRA (la de siempre), BERLIN (filtro de 4 polos con un viaje lento
 * del corte a lo largo de minutos; solo la secuencia y el grave), BURBUJA (casi silbando, y cada nota abre el filtro a
 * su manera), PULSO (pulso que se estrecha y ensancha despacio), ORGANO (cuadrada con su octava, por un phaser que gira)
 * y METAL (un oscilador sincronizado que barre en cada nota; el medio y el alto). Y la manera eco, más pellizcada. */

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
    uint8_t tb;                                 /* 0.2.28: el timbre (TB_*) */
    float ph2, s3, s4, ap[4], apfb;             /* 0.2.28: el segundo oscilador, el 4 polos, el phaser */
} ar_t;
enum { TB_SIERRA, TB_BERLIN, TB_BURBUJA, TB_PULSO, TB_ORGANO, TB_METAL, TB_N };
volatile uint8_t en_ar_tb[AR_N];                /* 0.2.28: para la pantalla */
static uint8_t ar_azar[AR_N];                   /* 0.2.30: el que sorteó la canción para cada voz */
static float ar_x[AR_N][STR_SB];                /* 0.2.28: lo del timbre, cada 32: ancho del pulso, relación del metal,
                                                 * coeficiente del phaser */
static float ar_viaje, ar_viaje_r = 1.0f / 90.0f;   /* 0.2.28: el viaje lento del filtro de BERLIN (una vuelta, 60-150 s) */
static float ar_lfo;                            /* 0.2.28: el phaser del órgano y el pulso, un LFO para todos */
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
        if (a->estilo == ARP_ECO)               /* 0.2.28: el pellizco de eco: corto, el filtro se cierra de golpe */
            a->base *= 0.55f, a->depth = 2.6f, a->fdec = 0.94f, a->send_e = k == 1 ? 0.3f : 0.75f;
    }
    {   /* 0.2.28: el timbre de cada voz (de 100; de la semilla, sin tocar ningún azar). k: 0 medio, 1 secuencia,
         * 2 grave (el contra), 3 alto */
        static const uint8_t W[AR_N][TB_N] = {
            {30, 0, 15, 20, 20, 15},            /* medio */
            {15, 60, 10, 15, 0, 0},             /* secuencia: BERLIN por defecto */
            {20, 35, 20, 25, 0, 0},             /* grave */
            {25, 0, 0, 15, 30, 30},             /* alto */
        };
        uint32_t h = song->semilla * 0x2545F491u + 0x6C8E9CF5u;
        for (k = 0; k < AR_N; k++) {
            uint32_t u, c = 0;
            h ^= h >> 15;
            h *= 0x2C1B3C6Du;
            h ^= h >> 12;
            u = (h >> 8) % 100u;
            while (c < TB_N - 1 && u >= W[k][c])
                u -= W[k][c++];
            ar_azar[k] = (uint8_t)c;
        }
        ar_tb_set();
        ar_viaje = 0.75f;                       /* el viaje empieza en lo más cerrado y se abre */
        ar_viaje_r = 1.0f / (60.0f + 90.0f * (float)(h >> 24) * (1.0f / 255.0f));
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
        for (b = 0; b < 3; b++)                 /* 0.3.13.1: el más largo (24 ms, 1058 muestras) no cabía en el búfer
                                                 * (1024) y se quedaba en 34 muestras: ahora, 23 ms */
            if (ar_haas_d[b] > HAAS_N - 2) ar_haas_d[b] = HAAS_N - 2;
        ar_pan = 0.0f;                          /* 0.2.13: el barrido empieza con el contra a la izquierda */
        for (b = 0; b < 3; b++) {
            ar_hw[b] = 0;
            for (i = 0; i < HAAS_N; i++)
                ar_hbuf[b][i] = 0;
        }
    }
}

/* 0.2.30 (Carlos): el timbre de cada voz: el de la canción, o el que fijen los mandos Timbre de la Mezcla (Arpegios:
 * los tres arpegios; Secuencia: sierra, berlin, burbuja o pulso) */
static void ar_tb_set(void)
{
    int k, u;
    for (k = 0; k < AR_N; k++) {               /* (1-4 de la secuencia son los cuatro primeros timbres) */
        const int fijo = k == 1 ? par[P_SEQTB] % 5 : par[P_ARPTB] % 7;
        const uint8_t c = fijo ? (uint8_t)(fijo - 1) : ar_azar[k];
        if (ar[k].tb != c) {
            ar[k].s3 = ar[k].s4 = ar[k].apfb = 0.0f;
            for (u = 0; u < 4; u++)
                ar[k].ap[u] = 0.0f;
        }
        ar[k].tb = c;
        en_ar_tb[k] = c;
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
        if (k == 2 && song->arr.escalera) {     /* 0.3.6: el grave de la escalera es un bajo: la Octava lo mueve
                                                 * desde donde está (0, como sale) */
            n += 12 * par[P_BOCT];
            while (n < 31)
                n += 12;
            while (n > 60)
                n -= 12;
        } else if (k != 1) {                    /* 0.2.6: Octava del arpegio (ARP). 0.3.5 (Carlos: sonaban agudos, casi
                                                 * ácidos): una octava más abajo; el 0 suena como el -1 de antes. Sin
                                                 * meterse donde el bajo (36-50): lo que caería por debajo de 45 (el
                                                 * contra-arpegio, de 48) sube una octava */
            const int piso = k == 2 ? 48 : 45;
            n += 12 * (par[P_BOCT] - 1);
            while (n < piso)
                n += 12;
            while (n > 100)
                n -= 12;
        }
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
            if (a->tb == TB_BURBUJA) {          /* 0.2.28: cada nota burbujea a su manera (el azar de la percusión */
                uint32_t z = (uint32_t)t * 0x9E3779B9u ^ (uint32_t)k << 28 ^ song->semilla;   /* no: un hash) */
                z ^= z >> 15, z *= 0x85EBCA6Bu, z ^= z >> 13;
                a->fenv = 0.4f + 1.3f * (float)(z >> 24) * (1.0f / 255.0f) + 0.4f * a->acc;
                slide = 0;
            }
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
          pr = 0.0f, xx = 0.0f, ph2 = a->ph2, s3 = a->s3, s4 = a->s4;
    const uint8_t tb = a->tb;
    static const float TBG[TB_N] = {1.0f, 1.12f, 0.56f, 0.92f, 1.05f, 1.0f};   /* 0.2.28: igualados en el simulador */
    g *= TBG[tb < TB_N ? tb : 0];
    const float q = a->tb == TB_BURBUJA ? 0.11f : a->q, se = a->send_e * (k == 1 ? seq_eco : arp_eco), sr = a->send_r;   /* 0.2.15: Eco de la secuencia */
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
            xx = ar_x[k][sb];
        }
        if (tb == TB_PULSO || tb == TB_ORGANO) {   /* 0.2.28: pulso de dos sierras (sin continua); el órgano, cuadrada */
            float p2 = ph + (tb == TB_PULSO ? xx : 0.5f);   /* y su octava */
            if (p2 >= 1.0f)
                p2 -= 1.0f;
            x = 0.75f * (blep_saw_i(ph, inc, idt) - blep_saw_i(p2, inc, idt));
            if (tb == TB_ORGANO) {
                x = 0.6f * x + 0.45f * sine(ph2);
                ph2 += inc + inc;
                if (ph2 >= 1.0f)
                    ph2 -= 1.0f;
            }
        } else if (tb == TB_METAL) {            /* 0.2.28: el esclavo, sincronizado al maestro, xx veces más rápido */
            x = 0.5f * blep_saw_i(ph, inc, idt) + 0.6f * (2.0f * ph2 - 1.0f);
            ph2 += inc * xx;
            if (ph2 >= 1.0f)
                ph2 -= 1.0f;
        } else
            x = blep_saw_i(ph, inc, idt);
        ph += inc;
        if (ph >= 1.0f) {
            ph -= 1.0f;
            if (tb == TB_METAL)
                ph2 = ph * xx;                  /* la sincronía */
        }
        if (tb == TB_BERLIN) {                  /* 0.2.28: 4 polos: un SVF sin resonancia y luego el resonante */
            s4 += f * s3;
            hp = x - s4 - 1.4f * s3;
            s3 += f * hp;
            x = s4;
        }
        s2 += f * s1;                           /* SVF (Chamberlin): paso bajo resonante */
        hp = x - s2 - q * s1;
        s1 += f * hp;
        x = s2;
        if (tb == TB_ORGANO) {                  /* 0.2.28: el phaser */
            float y = x + 0.45f * a->apfb;
            int m;
            for (m = 0; m < 4; m++) {
                float o = xx * y + a->ap[m];
                a->ap[m] = y - xx * o;
                y = o;
            }
            a->apfb = y;
            x = 0.5f * (x + y);
        }
        x *= a0 * g;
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
    a->ph2 = ph2;
    a->s1 = en_flush(s1);
    a->s2 = en_flush(s2);
    a->s3 = en_flush(s3);
    a->s4 = en_flush(s4);
    if (tb == TB_ORGANO) {
        int m;
        a->apfb = en_flush(a->apfb);
        for (m = 0; m < 4; m++)
            a->ap[m] = en_flush(a->ap[m]);
    }
}

static void render_arps(uint32_t n)
{
    uint32_t sb, nsb = (n + 31u) >> 5;
    int k;
    const float up = k32(0.002f), dn = k32(0.03f), pan0 = ar_pan;
    float org_a, pwm;
    ar_pan += 0.05f * (float)n / EN_SR;         /* 0.2.11: un solo paseo para los dos (en espejo), aunque uno calle */
    ar_viaje += ar_viaje_r * (float)n / EN_SR;  /* 0.2.28: el viaje de BERLIN */
    if (ar_viaje >= 1.0f)
        ar_viaje -= 1.0f;
    ar_lfo += 0.13f * (float)n / EN_SR;         /* 0.2.28: el phaser del órgano y el ancho del pulso */
    if (ar_lfo >= 1.0f)
        ar_lfo -= 1.0f;
    {
        const float fc = 350.0f * fm_exp2f(3.0f * (0.5f + 0.5f * sine(ar_lfo))), t = fm_tanf(FM_PI * fc * (1.0f / EN_SR));
        org_a = (t - 1.0f) / (t + 1.0f);
        pwm = 0.5f - 0.38f * (0.5f + 0.5f * sine(ar_lfo * 2.0f + 0.25f));
    }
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
            switch (a->tb) {                    /* 0.2.28 */
            case TB_BERLIN:                     /* el viaje: de una octava por debajo a una por encima, despacio */
                fc *= 1.3f * fm_exp2f(1.1f * sine(ar_viaje));
                break;
            case TB_BURBUJA:
                fc *= 0.8f;
                break;
            case TB_PULSO:
                ar_x[k][sb] = pwm;
                break;
            case TB_ORGANO:
                ar_x[k][sb] = org_a;
                fc *= 1.4f;
                break;
            case TB_METAL:                      /* barre de ~3 veces a ~1,2 con la envolvente del filtro */
                ar_x[k][sb] = 1.2f + 1.9f * fm_minf(a->fenv, 1.0f);
                fc *= 1.6f;
                break;
            default:
                ar_x[k][sb] = 0.5f;
            }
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
