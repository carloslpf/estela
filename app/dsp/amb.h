/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 Charles Vestal
 * Modificado para ESTELA (c) 2026 Carlos Lopez-Paez */
/* The instrument: a generative ambient garden. Four layers draw on one pool of notes (a scale:
 * the root plus up to eleven more pitch classes) and one chord that drifts slowly through it:
 *
 *   PAD     four breathing voices: each swells in, hangs and fades on its own cycle (unequal lengths,
 *           as the loops of Music for Airports), taking its note of the chord as it starts, so the
 *           chord forms and dissolves. Two colours, by piece: a filtered Rhodes (FM, blooming brighter
 *           as it swells) or Voices (saws through two formants, as "2/1"); then a soft low-pass and an
 *           ensemble chorus. The chord moves every DRIFT (20 s .. 5 min): voices on shared
 *           notes hold, the others breathe in anew.
 *   BELLS   soft two-operator FM bells played by four tape loops of unequal length (13, 17, 23, 29
 *           quarter notes), each holding a short phrase that shifts against the others, each its own
 *           shade of bell. EVOLVE changes a note now and then; DENSITY sets how many notes a loop holds.
 *   BASS    a sine and its sub-octave on the chord's root (now and then its fifth), gliding.
 *   PULSE   a soft thump, a closed hat and an open hat, each on its own Euclidean pattern (16, 12 and 7
 *           sixteenths): polyrhythms. HITS sets how many; the patterns turn and change around it.
 *
 * Over it all, the ARC: a slow tide, minutes long, between sparse (fewer bells, a darker vowel, a quieter
 * pulse, more reverb) and full; MOTION sets how far it goes. And rests: with EVOLVE, the pulse
 * sits out a few bars, the bass a chord, a bell loop a pass.
 * Then, after Discreet Music's chain, an Echoplex (160 ms, fed back) and a tape loop (to ~5.6 s, two
 * heads, each repeat darker), and Dattorro's plate (from FoMni), fed generously: the space is most of
 * what is heard.
 * FREEZE holds the chord and lets the plate ring on forever.
 *
 * Threads: en_render() runs in the audio interrupt. Everything else posts commands, which the render
 * drains at the start of a block; the state below marked (UI) is written by the render and only read
 * elsewhere. Float only, no libm: fastmath.h. */
#pragma once
#include <stdint.h>

#define EN_SR 44100.0f
#define EN_NLOOP 4                     /* bell tape loops */
#define EN_LOOP_MAX 29
#define EN_NDRUM 3                     /* pulse: thump, closed hat, open hat */
#define EN_NPAD 4                      /* pad voices */

/* modes: pools relative to the root (bit i: root + i semitones) */
enum { MODE_IONIAN, MODE_DORIAN, MODE_PHRYGIAN, MODE_LYDIAN, MODE_MIXOLYDIAN, MODE_AEOLIAN, MODE_PENT_MAJ,
       MODE_PENT_MIN, EN_NMODES };
extern const char *const EN_MODE_NAME[EN_NMODES];
extern const uint16_t EN_MODE_POOL[EN_NMODES];
extern const char *const EN_NOTE_NAME[12];
extern const uint8_t EN_LOOP_LEN[EN_NLOOP];
extern const uint8_t EN_DRUM_N[EN_NDRUM];

/* parameters: value ranges in en_param_info() */
enum {
    P_PAD, P_BELLS, P_BASS, P_PULSE,                  /* layer levels */
    P_DENSITY, P_EVOLVE, P_DRIFT, P_HITS,             /* motion */
    P_ECHO, P_ETIME, P_REVERB, P_SIZE,                /* space */
    P_BRIGHT, P_SWELL, P_BTONE, P_MOTION,             /* tone */
    P_TUNE, P_MIDI, P_TEMPO, P_ROOT, P_MODE, P_BOCT,  /* setup, panel encoders, bell octave */
    P_PADTONE,                                        /* the pad's colour, set by the piece: Rhodes, Voices */
    P_BASSOCT, P_GLIDE, P_FIFTH,                      /* bass: its octave, its glide, how often it leans on the fifth */
    P_SWING, P_HATS,                                  /* pulse: swing, the hats' colour */
    P_MEL, P_ARPM, P_ARPG, P_ARPA,                    /* ESTELA 0.2.14, la Mezcla: melodía y cada arpegio */
    P_PADBRI, P_MELBRI, P_MELECO, P_MELVIB, P_SEQF, P_SEQECO,   /* ESTELA 0.2.15: el canal de cada capa (ENV) */
    P_MELSON,                                         /* ESTELA 0.2.27: el sonido de la melodía */
    P_TKLV, P_TKSON, P_TKBRI, P_TKECO,                /* ESTELA 0.2.30: el teclado: nivel, sonido, brillo, eco */
    P_ARPTB, P_SEQTB,                                 /* ESTELA 0.2.30: el timbre de los arpegios y de la secuencia */
    P_RUI, P_COS,                                     /* ESTELA 0.3.1: el nivel del ruido y de los cósmicos */
    P_RUIF, P_RUIECO, P_RUIREV, P_COSF, P_COSECO, P_COSALT,   /* ESTELA 0.3.2: su filtro, eco, reverb y altura */
    P_TKOCT,                                          /* ESTELA 0.4.8: la octava del teclado */
    P_NPARAMS
};
typedef struct {
    const char *name;
    int16_t lo, hi, def;
} en_param_t;
const en_param_t *en_param_info(int i);
void en_param_text(int i, int v, char *buf);   /* the value as the screen shows it (10 bytes) */

/* commands (main loop -> render) */
void en_init(void);
void en_set(int param, int value);
void en_pool(uint32_t pool);                   /* the scale, relative to the root (bit 0 always set) */
void en_play(int on);                          /* the garden grows / rests (the tails ring on) */
void en_next(void);                            /* the next chord: on the next bar (now while resting) */
void en_freeze(int on);
void en_seed(uint32_t s);                      /* stir some entropy into the generators */
void en_panic(void);                           /* everything quiet, now */
void en_regrow(void);                          /* a new piece: fresh loops, the home chord */
/* MIDI clock in (as FoMni): ticks drive the 1/16 grid (6 a step) while they keep coming */
enum { EN_CLK_TICK, EN_CLK_START, EN_CLK_CONTINUE, EN_CLK_STOP };
void en_clock(int msg);

/* the render (audio ISR): n stereo frames, 24-bit in int32; gain Q12 (the MASTER pot) */
void en_render(int32_t *out_lr, uint32_t n, uint32_t gain_q12);

/* MIDI out, from the render: the app sends it (USB); status, data 1, data 2 */
void en_midi_out(uint32_t st, uint32_t d1, uint32_t d2);

/* state for the screen (UI) */
extern volatile uint8_t en_playing, en_frozen, en_ext;
extern volatile uint8_t en_chord[EN_NPAD];     /* the chord's notes (MIDI), pad voices' targets */
extern volatile uint8_t en_chord_root;         /* the chord's root, MIDI pitch class 0..11 */
extern volatile uint8_t en_chord_n;            /* its distinct tones: 3 or 4 */
extern volatile float en_drift;                /* 0..1: how far to the next chord */
extern volatile float en_pad_level, en_bass_level;
extern volatile uint8_t en_loop_pos[EN_NLOOP];
extern volatile int8_t en_loop_note[EN_NLOOP][EN_LOOP_MAX];   /* -1 rest, else the slot's offset */
extern volatile float en_loop_glow[EN_NLOOP];  /* 0..1: a bell just rang from this loop */
extern volatile uint8_t en_drum_pos[EN_NDRUM];
extern volatile uint32_t en_drum_pat[EN_NDRUM];/* bit i: a hit on step i */
extern volatile float en_drum_glow[EN_NDRUM];
extern volatile uint32_t en_bars;              /* sixteenths played since start (for tests) */
extern volatile float en_arc;                  /* the arc, -1 sparse .. +1 full (times Motion) */
extern volatile uint8_t en_pulse_rest;         /* the pulse is sitting a few bars out */
extern volatile uint8_t en_pad_note[EN_NPAD];  /* the note each voice sings now (MIDI) */
extern volatile float en_pad_amp[EN_NPAD];     /* and how loud */

/* ESTELA (dsp/estela_cuerdas.c) ------------------------------------------------------------------------------ */
/* la canción del generador: el hilo principal la genera (estela_glue.c) y la entrega; el render la toca. Hasta que
 * acaba no se toca la memoria de esa canción. ARP (en_next) la da por acabada. */
struct esc_cancion_s;
void en_song(const struct esc_cancion_s *c);
extern volatile uint8_t en_song_done;           /* 1: acabó; el hilo principal entrega la siguiente */
extern volatile uint8_t en_song_sec;            /* sección que suena (SEC_*) */
int en_tempo_resp(void);
extern volatile int en_haas_ms, en_haas_mel;      /* ESTELA 0.3.6: el simulador fija el retardo (ms; 0 el de la canción) y el de la melodía (-1 el de la canción) */                         /* ESTELA 0.3.4: décimas de bpm del tempo que respira, ahora */
extern volatile uint8_t en_cc_vel, en_cc_rec, en_cc_compas, en_cc_estereo, en_cc_cinta, en_cc_ens;   /* ESTELA 0.2.26: el carácter de las cuerdas */
extern volatile uint8_t en_mel_color, en_cc_r4;   /* (0.2.30: en_cc_r4, las cuerdas con 4') */          /* ESTELA 0.2.27: el color de la melodía (VC_*: theremin, lead, flauta, lead fase, cuerdas, coro, synthi) */
extern volatile uint8_t en_ar_tb[4];           /* ESTELA 0.2.28: el timbre de cada arpegio (0 medio, 1 secuencia, 2 grave, 3 alto): sierra, berlin, burbuja, pulso, organo, metal */
extern volatile int16_t en_song_pos, en_song_len;   /* semicorcheas */
/* el guardián de CPU (como SAMSARA): el hilo principal da la carga cada cuadro; un bloque pasado de tiempo avisa
 * solo; el motor quita pasos (1 colas cortas, 2 sin segunda capa, 3 tres notas y sin ensemble) */
extern volatile uint8_t en_shed;
/* 0.1.2: lo que se lleva cada parte del render, en % del tiempo de audio (media de 1 s): 0 cuerdas, 1 el resto de
 * voces y el espacio (ruido y cósmicos), 2 (0.1.3) la melodía, 3 el eco y la placa. Hace falta un reloj:
 * en_set_clock(plat_ticks24) */
extern volatile uint8_t en_prof[4];
/* 0.2.2, para la pantalla: la melodía (nota MIDI con su bend y vibrato, y su envolvente) y el bajo (nota MIDI, 0
 * callado; en_bass_hits cuenta las notas, para el latido del anillo) */
extern volatile float en_mel_pitch, en_mel_env;
extern volatile uint8_t en_bass_note, en_bass_hits;
void en_tecla(int n, int vel);                  /* ESTELA 0.2.21: tocar encima (vel 0: se suelta) */
extern volatile uint8_t en_tk_n;
/* 0.2.3: el nivel de cada capa de la canción (0..1, en el orden de CAPA_*: pad, melodía, bajo, arpegio, secuencia,
 * ruido, cósmicos, percusión) */
extern volatile float en_capa[8];
extern volatile uint8_t en_tu;                  /* ESTELA 0.4.9: la melodía la tocas tú */
extern volatile float en_tk_nivel;              /* ESTELA 0.4.8: el nivel del teclado, para su barra */
/* 0.2.4: la atmósfera: bruma, viento, olas, barrido y el brillo del viento; el cósmico que suena (1 láser, 2 gorjeo,
 * 3 meteoritos, 4 sonda; 0 ninguno), su envolvente, paneo (-1..1) y progreso (0..1) */
extern volatile float en_atm[5], en_cz_amp, en_cz_pan, en_cz_prog;
extern volatile uint8_t en_cz_tipo;
void en_fx_probar(int k);                      /* ESTELA 0.2.29: el simulador, para escuchar los efectos */
extern volatile uint8_t en_sp_var, en_sp_pal[4], en_eco_tipo, en_rv_tipo, en_fase_lenta;   /* ESTELA 0.2.29: el paisaje de la
                                                 * canción (en_sp_var: 1 siseo, 2 respiración, 4 aspirado, 8 estruendo;
                                                 * la paleta, CZ_*; el eco: normal, oscuro, claro, ida y vuelta; la placa:
                                                 * como siempre, corta, larga) */
void en_set_clock(uint32_t (*fn)(void));
#if defined(PLAT_HOST) || defined(EN_HOST)
int en_amb_voices(void);
#endif
void en_load(uint32_t pct, uint32_t ms);
void en_overload(void);
/* 0.4.7.1 (Carlos: Pulso 12/8 y 4 teclas, media 45-50 %, pico 62 %, y el guardián llegó a G2 quitando la segunda capa,
 * el contra y la secuencia): de 62/50 a 72/58. El de 62 venía de la base con mucho margen: la carga es la media de ~16
 * bloques, y un bloque que pasa del 90 % ya avisa al guardián al instante (app_overload), así que sigue protegido */
#define EN_SHED_UP 72u                          /* % : a partir de aquí, un paso más (cada 0,4 s) */
#define EN_SHED_DOWN 58u                        /* % : 20 s por debajo, un paso menos */

/* the pure parts, for the tests and the screen */
uint32_t en_euclid(int k, int n, int rot);     /* Bjorklund's pattern, as a bitmask (bit 0 = step 0) */
int en_scale(uint32_t pool, int *steps);       /* the pool's pitch classes (relative), ascending; count */
/* the chord on scale degree deg: its tones (MIDI pitch classes, absolute), 3 or 4 of them; count */
int en_chord_tones(uint32_t pool, int root, int deg, int *pcs);
/* voice leading: new pad notes for the tones, each voice moving as little as possible, all in lo..hi */
void en_voice_lead(const int *from, const int *pcs, int ntones, int *to, int lo, int hi);
const char *en_chord_name(const int *pcs, int n, char *buf);   /* "Em7", "Dsus4", "C" ... */

/* the pieces: recipes for every parameter (Tune and MIDI out included, but they are the player's) */
#define EN_NPIECES 8
const char *en_piece_name(int i);
void en_piece(int i, int16_t *par, uint16_t *pool);
