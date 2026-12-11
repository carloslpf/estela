/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 Charles Vestal
 * Modificado para ESTELA (c) 2026 Carlos Lopez-Paez */
/* AMB-1 UI: the panel and the screen. Part of the unity build (after gfx.c and project.c); the host
 * simulator includes it too.
 *
 *   keys           the scale: each key adds or removes its note from the pool (the root stays)
 *   PLAY           the garden grows / rests        ARP   the next chord, now
 *   REC            FREEZE: the chord holds, the reverb rings on    OCT- / OCT+   the bells' octave
 *   ENV            the pad's colour: Rhodes / Voices (lit: Voices), kept with the piece
 *   SELECT tempo   ALGORITHM mode (loads a pool)   PRESETS the piece (Root is on the Setup page)
 *   HOME SEQ FX SEL GLO   the pages: LAYERS, MOTION, SPACE, TONE, SETUP (EDIT steps through them)
 *   KNOB 1-4       the page's four values
 *   SAVE           saves (it also saves by itself a few seconds after a change, while resting);
 *                  held 1.5 s: the piece back to its recipe */
#include "fastmath.h"

/* the pages, one a layer (a button each); SELECT steps through them in this order */
enum { V_GARDEN, V_PAD, V_BELLS, V_BASS, V_PULSE, V_SPACE, V_SETUP, V_REG, NVIEWS };   /* 0.2.8: el Registro */
static const char *const VIEW_NAME[NVIEWS] = {"Viaje", "Mezcla", "Arpegios", "Bajo", "Secuencia", "Atmosfera", "Ajustes", "Registro"};   /* ESTELA */
static const uint8_t VIEW_BTN[NVIEWS] = {B_HOME, B_ENV, B_ARP, B_LFO, B_SEQ, B_FX, B_GLO, NB};   /* Registro: SAVE */
/* the four knobs of each page: a parameter, or one of these; and what the knob is called there */
/* ESTELA 0.4.5 (Carlos: "en glo hay que quitar las mediciones de cpu y cue esp y las demas"): los medidores de
 * desarrollo (la CPU arriba y en la voz, el reparto por partes en Ajustes, POLI en el Viaje) solo con esto a 1 */
#ifndef EN_MEDIDORES
#define EN_MEDIDORES 0
#endif
enum { K_LEDS = 100, K_CPU, K_NONE, K_VAR };      /* ESTELA 0.3.0: K_VAR, la variedad del generador */
static const uint8_t VIEW_KNOB[NVIEWS][4] = {
    {P_BRIGHT, P_DENSITY, P_MOTION, P_REVERB},  /* ESTELA 0.2.5: Brillo, Densidad, Deriva, Espacio (§11) */
    {P_PAD, P_SWELL, P_BRIGHT, P_DRIFT},        /* ESTELA 0.2.6: ENV, el pad: nivel, ataque, brillo, ensemble */
    {P_BELLS, P_BTONE, P_BOCT, P_EVOLVE},       /* ARP: el arpegio: nivel, filtro, octava, eco */
    {P_BASS, P_BASSOCT, P_GLIDE, K_NONE},       /* LFO: el bajo */
    {P_PULSE, P_HITS, P_HATS, K_NONE},          /* SEQ: la secuencia grave y la percusión */
    {P_ECHO, P_ETIME, P_REVERB, P_SIZE},
    {K_VAR, P_TUNE, P_MIDI, K_LEDS},             /* 0.3.0: la Variedad, donde estaba la Tónica (la pone la canción) */
    {K_NONE, K_NONE, K_NONE, K_NONE},           /* 0.2.8: el Registro no tiene mandos */
};
static const char *const KNOB_LABEL[NVIEWS][4] = {
    {"Brillo", "Densidad", "Deriva", "Espacio"},
    {"Nivel", "Ataque", "Brillo", "Ensemble"},
    {"Nivel", "Filtro", "Octava", "Eco"},
    {"Nivel", "Octava", "Glide", ""},
    {"Secuencia", "Percusion", "Tono", ""},
    {"Eco", "Tiempo eco", "Reverb", "Tamano"},
    {"Variedad", "Afinar", "MIDI", "Luces"},
    {"", "", "", ""},
};

/* ESTELA 0.2.2 (DISENO.md §11.1.2): la paleta "Nebulosa": espacio profundo, la consola de una nave. Un color por
 * capa, el mismo en todas partes: pad violeta, melodía oro, bajo azul, percusión rojo de enana roja; cada uno con un
 * tono apagado para lo que está en reposo. El cian es el acento: solo lo que se toca y dónde estamos. */
#define K_BG RGB(5, 7, 18)
#define K_PANEL RGB(18, 24, 48)
#define K_LINE RGB(30, 40, 70)
#define K_DIM RGB(120, 138, 180)
#define K_TEXT RGB(224, 232, 248)
#define K_ACC RGB(96, 222, 255)          /* the accent: the page, the knob being turned, a message's word */
#define K_BELL RGB(255, 200, 84)         /* ESTELA: la melodía, oro estelar */
#define K_BELL_T RGB(92, 74, 38)
#define K_PAD RGB(170, 124, 255)         /* el pad, violeta nebulosa */
#define K_PAD_T RGB(64, 48, 110)
#define K_PULSE RGB(255, 96, 80)         /* la percusión */
#define K_PULSE_T RGB(96, 40, 40)
#define K_BASS RGB(72, 132, 255)         /* el bajo, azul profundo */
#define K_BASS_T RGB(28, 48, 104)
#define K_FROST RGB(150, 200, 255)
#define K_FROST_T RGB(50, 70, 100)
#define K_DIAL RGB(150, 170, 215)        /* el valor de un mando en reposo */
#define K_STAR0 RGB(38, 44, 66)          /* estrellas: lejanas, medias, cercanas */
#define K_STAR1 RGB(92, 100, 132)
#define K_STAR2 RGB(210, 218, 240)

static struct {
    uint8_t view;
    uint32_t btn, keys, btn_used;
    uint32_t enc_t[NE];
    uint8_t enc_run[NE];               /* detents in the current quick run, per knob (accel) */
    uint32_t down_t[NB];               /* when each button went down */
    uint32_t turn_t;                   /* the last knob turn */
    uint8_t help;                      /* a button's card is up: the button + 1 */
    uint8_t reset_done;                /* SAVE held: the piece went back to its recipe this hold */
    uint8_t dirty;                     /* the project changed since the last save */
    uint32_t act_t, saved_t;
    char msg[2][24];
    uint32_t msg_until;
    int8_t touched;                    /* the knob turned last (0..3), shown bright for a moment */
    uint32_t touch_until;
    uint32_t frame;
    uint32_t sig[3];                   /* what each band shows: redrawn when it changes */
    uint32_t arranque;                 /* ESTELA 0.2.7: hasta cuándo se queda la pantalla de Arranque */
    int8_t reg_sel;                    /* ESTELA 0.2.8: la fila elegida del Registro (0: semilla nueva) */
    uint8_t reg_hecho;                 /* SEL mantenido: el favorito ya se borró */
    uint8_t mix_sel, arp_sel;          /* ESTELA 0.2.14.1: la capa elegida en ENV y el arpegio elegido en ARP (SELECT) */
    uint8_t vista_ant;                 /* la página de antes del Registro (SAVE vuelve a ella) */
    uint32_t vol_t;                    /* cuándo se tocó un volumen con SELECT o PRESETS (la pantalla lo enseña) */
    uint8_t nom_edit, nom_pos;         /* 0.2.16: escribiendo el nombre de un favorito; dónde está el cursor */
    char nom[FAV_NOMBRE + 1];
} ui;

/* ESTELA 0.2.14.1 (Carlos): el mezclador. En ENV, SELECT elige la capa y PRESETS cambia su volumen; en ARP, SELECT
 * elige el arpegio (grave, medio, alto) y PRESETS su volumen. Las capas, en el orden de sus barras (el ruido y los
 * cósmicos no tienen volumen propio) */
/* 0.2.30 (Carlos): y el teclado, el séptimo (sin barra: no es una capa de la canción) */
/* 0.3.1 (Carlos): y el ruido y los cósmicos, en el orden de sus barras */
#define MIX_N 9
#define MIX_TECLADO 8
static const uint8_t MIX_CAPA[MIX_N] = {CAPA_PAD, CAPA_MEL, CAPA_BAJO, CAPA_ARP, CAPA_SEQ, CAPA_RUIDO, CAPA_COSMICO, CAPA_PERC, CAPA_N};   /* 0.4.8: el teclado, su barra (la novena) */
static const uint8_t MIX_PAR[MIX_N] = {P_PAD, P_MEL, P_BASS, P_BELLS, P_PULSE, P_RUI, P_COS, P_HITS, P_TKLV};
static const char *const MIX_NOMBRE[MIX_N] = {"PAD", "MELODIA", "BAJO", "ARPEGIOS", "SECUENCIA", "RUIDO", "COSMICOS", "PERCUSION", "TECLADO"};
#define ARPV_N 3
static const uint8_t ARPV_PAR[ARPV_N] = {P_ARPG, P_ARPM, P_ARPA};
static const char *const ARPV_NOMBRE[ARPV_N] = {"GRAVE", "MEDIO", "ALTO"};
/* ESTELA 0.2.15 (Carlos): en ENV, los cuatro mandos son el canal de la capa elegida con SELECT; el primero, su volumen */
static const uint8_t MIX_KNOB[MIX_N][4] = {
    {P_PAD, P_SWELL, P_PADBRI, P_DRIFT},        /* pad: nivel, ataque, brillo (solo el pad), ensemble */
    {P_MELSON, P_MELBRI, P_MELECO, P_MELVIB},   /* melodía: sonido (0.2.27; el nivel, con PRESETS), brillo, eco, vibrato */
    {P_BASS, P_BASSOCT, P_GLIDE, K_NONE},       /* bajo: nivel, octava, glide */
    {P_ARPTB, P_BTONE, P_BOCT, P_EVOLVE},       /* arpegios: timbre (0.2.30; el nivel, con PRESETS), filtro, octava, eco */
    {P_SEQTB, P_SEQF, P_SEQECO, K_NONE},        /* secuencia: timbre (0.2.30; 0.4.8, Carlos: en el 1, como los demás sonidos;
                                                 * el nivel, con PRESETS), filtro, eco */
    {P_RUI, P_RUIF, P_RUIECO, P_RUIREV},        /* 0.3.1: ruido: nivel; 0.3.2: filtro, eco, reverb */
    {P_COS, P_COSF, P_COSECO, P_COSALT},        /* 0.3.1: cósmicos: nivel; 0.3.2: filtro, eco, altura */
    {P_HITS, P_HATS, K_NONE, K_NONE},           /* percusión: nivel, tono */
    {P_TKSON, P_TKBRI, P_TKECO, P_TKOCT},       /* 0.2.30: teclado: sonido, brillo, eco (el nivel, con PRESETS); 0.4.8: octava */
};
static const char *const MIX_LABEL[MIX_N][4] = {
    {"Nivel", "Ataque", "Brillo", "Ensemble"},
    {"Sonido", "Brillo", "Eco", "Vibrato"},
    {"Nivel", "Octava", "Glide", ""},
    {"Timbre", "Filtro", "Octava", "Eco"},
    {"Timbre", "Filtro", "Eco", ""},
    {"Nivel", "Filtro", "Eco", "Reverb"},
    {"Nivel", "Filtro", "Eco", "Altura"},
    {"Nivel", "Tono", "", ""},
    {"Sonido", "Brillo", "Eco", "Octava"},
};
static int view_knob(int v, int i) { return v == V_PAD ? MIX_KNOB[ui.mix_sel % MIX_N][i] : VIEW_KNOB[v][i]; }
static const char *knob_label(int v, int i) { return v == V_PAD ? MIX_LABEL[ui.mix_sel % MIX_N][i] : KNOB_LABEL[v][i]; }

/* the screen reader (announce.c; speak() below): a message went to it this frame, so speak() leaves what it
 * changed be; and the transport as last said (PLAY says its own: the engine takes it a block later) */
static uint8_t sp_said;
static struct {
    uint8_t playing;
    uint32_t play_t;                   /* when PLAY (or the start) set it: the engine catches up within ms */
} sp_tp;
static void sp_piece(void);
static void msg_text(const char *a, const char *b, char *t)   /* the message as a reader gets it: "a b" */
{
    uint32_t i, k = 0;
    for (i = 0; i < 23u && a && a[i]; i++)
        t[k++] = a[i];
    if (b && b[0])
        t[k++] = ' ';
    for (i = 0; i < 23u && b && b[i]; i++)
        t[k++] = b[i];
    while (k && t[k - 1] == '.')               /* "UPDATE MODE IN 3..": the dots are for the eye */
        k--;
    t[k] = 0;
}
/* a message for a moment in the header; flags: how a screen reader gets it (0: the caller tells it) */
static void say_as(const char *a, const char *b, uint32_t flags)
{
    uint32_t i;
    char t[48];
    for (i = 0; i < 23u && a && a[i]; i++)
        ui.msg[0][i] = a[i];
    ui.msg[0][i] = 0;
    for (i = 0; i < 23u && b && b[i]; i++)
        ui.msg[1][i] = b[i];
    ui.msg[1][i] = 0;
    ui.msg_until = plat_ms() + 1300u;
    if (flags && ann_on()) {
        msg_text(a, b, t);
        ann_say(t, 0, flags);
        sp_said = 1;
    }
}
static void say(const char *a, const char *b) { say_as(a, b, ANN_NOW); }
/* something did not happen: a screen reader says it whole (what follows does not cut it off) */
static void warn(const char *a, const char *b) { say_as(a, b, ANN_NOW | ANN_KEEP); }
void ui_say(const char *a, const char *b) { say(a, b); }

static void itoa_u(uint32_t v, char *b)
{
    char t[12];
    int n = 0;
    do {
        t[n++] = (char)('0' + v % 10u);
        v /= 10u;
    } while (v);
    while (n)
        *b++ = t[--n];
    *b = 0;
}

static void mark_dirty(void) { ui.dirty = 1; }
int ui_dirty(void) { return ui.dirty != 0; }

static int pool_count(uint32_t p)
{
    int n = 0, i;
    for (i = 0; i < 12; i++)
        n += (int)(p >> i & 1u);
    return n;
}
static uint32_t pool_abs(void)                 /* the pool as absolute pitch classes */
{
    uint32_t p = proj.pool, r = (uint32_t)proj.par[P_ROOT];
    return ((p << r) | (p >> (12u - r))) & 0xFFFu;
}
static const char *mode_name(void)
{
    return proj.pool == EN_MODE_POOL[proj.par[P_MODE]] ? EN_MODE_NAME[proj.par[P_MODE]] : "Custom";
}

/* ------------------------------------------------------------ values --- */
static int knob_get(int k)
{
    if (k < P_NPARAMS)
        return proj.par[k];
    if (k == K_LEDS)
        return proj.leds;
    if (k == K_VAR)
        return est_variedad();
    if (k == K_CPU)
        return (int)plat_cpu_pct();
    return 0;
}
static void knob_range(int k, int *lo, int *hi)
{
    if (k < P_NPARAMS) {
        *lo = en_param_info(k)->lo;
        *hi = en_param_info(k)->hi;
    } else {
        *lo = 0;
        *hi = k == K_LEDS || k == K_VAR ? 2 : k == K_CPU ? 100 : 0;
    }
}
static const char *knob_name(int k)
{
    if (k < P_NPARAMS)
        return en_param_info(k)->name;
    return k == K_LEDS ? "Luces" : k == K_VAR ? "Variedad" : k == K_CPU ? "CPU" : "";
}
static void knob_text(int k, char *b)
{
    int v = knob_get(k);
    if (k == P_DRIFT || k == P_EVOLVE) {          /* ESTELA 0.2.6: ya no son tiempos: un número */
        itoa_u((uint32_t)v, b);
    } else if (k < P_NPARAMS) {
        en_param_text(k, v, b);
    } else if (k == K_LEDS) {                    /* On: the keys, and the unlit buttons glow; Keys: no glow */
        const char *n = v == 2 ? "Teclas" : v ? "Si" : "No";
        while ((*b++ = *n++))
            ;
    } else if (k == K_VAR) {                     /* 0.3.0: el generador v1, o el v2 con poca o mucha novedad */
        const char *n = v == VAR_CLASICO ? "Clasico" : v == VAR_MEDIO ? "Medio" : "Aventura";
        while ((*b++ = *n++))
            ;
    } else if (k == K_CPU) {
        itoa_u((uint32_t)v, b);
        while (*b)
            b++;
        *b++ = '%';
        *b = 0;
    } else {
        b[0] = 0;
    }
}

static void knob_set(int k, int v)
{
    int lo, hi;
    if (k == K_CPU || k == K_NONE)
        return;
    knob_range(k, &lo, &hi);
    v = v < lo ? lo : v > hi ? hi : v;
    if (v == knob_get(k))
        return;
    if (k < P_NPARAMS) {
        proj.par[k] = (int16_t)v;
        en_set(k, v);
        if (k == P_MELSON)                       /* 0.4.9: "Tu" se guarda */
            proj.PROJ_TU = v == 12;
    } else if (k == K_LEDS) {
        proj.leds = (uint8_t)v;
    } else if (k == K_VAR) {                     /* 0.3.0: la siguiente, otra vez con la variedad nueva */
        est_variedad_poner(v);
        est_rehacer_pedir();
    }
    mark_dirty();
}

/* knob acceleration by speed (X0X's): a few clicks are one step each however quick, so small
 * corrections stay exact; a longer quick turn speeds up to 8 a detent, so half a turn sweeps 0-100.
 * Small ranges never accelerate. */
static uint8_t accel_off;              /* the host simulator's "spin": exact steps */
static int32_t accel(int role, int32_t s, int range)
{
    uint32_t now = plat_ms(), dt = now - ui.enc_t[role], a = (uint32_t)(s < 0 ? -s : s), m;
    ui.enc_t[role] = now;
    if (!a)
        return s;
    if (a > 1)
        dt /= a;                                      /* per detent */
    ui.enc_run[role] = (uint8_t)(dt < 60u ? (ui.enc_run[role] + a > 255u ? 255u : ui.enc_run[role] + a) : a);
    if (range <= 24 || accel_off || ui.enc_run[role] < 4u)
        return s;
    m = dt < 12u ? 8u : dt < 25u ? 5u : dt < 45u ? 3u : 1u;
    if (range < 100 && m > 3u)
        m = 3u;
    return s * (int32_t)m;
}

static void turn(int role, int k, int32_t e)
{
    int lo, hi;
    if (!e || k == K_NONE || k == K_CPU)
        return;
    knob_range(k, &lo, &hi);
    knob_set(k, knob_get(k) + accel(role, e, hi - lo));
}

/* ------------------------------------------------------------- the pool --- */
/* ESTELA 0.2.21 (Carlos): las teclas tocan encima de la canción (dsp/estela_teclado.c). La nota se ajusta a la escala
 * que suena (las teclas iluminadas): una tecla apagada toca la iluminada más cercana (si hay dos, la de abajo). Se
 * recuerda qué nota tocó cada tecla, para soltar esa aunque la escala cambie entretanto. */
static uint8_t tk_tecla[NKEYS], tk_midi[128];
static int tk_ajustar(int n)
{
    uint32_t ap = pool_abs();
    int d, pc = n % 12;
    if (!ap || (ap >> pc & 1u))
        return n;
    for (d = 1; d < 7; d++) {
        if (ap >> ((pc + 12 - d) % 12) & 1u)
            return n - d;
        if (ap >> ((pc + d) % 12) & 1u)
            return n + d;
    }
    return n;
}
static int tk_tocar(int n, int vel)             /* la nota que suena de verdad */
{
    int m = tk_ajustar(n);
    if (m < 24 || m > 108)
        m = n;
    en_tecla(m, vel < 1 ? 1 : vel > 127 ? 127 : vel);
    return m;
}

static uint16_t estx_color(int ex)              /* 0.3.0: el color de cada estilo */
{
    static const uint16_t C[ESTX_N] = {K_PAD, K_PULSE, RGB(80, 224, 140), K_FROST, K_BELL};
    return C[ex % ESTX_N];
}

static void estilo_elegir(int d)                /* ESTELA 0.2.22 (Carlos): ALGO, el estilo de las canciones que vienen */
{                                               /* 0.3.0: y los tres nuevos */
    /* 0.4.2: y las suites (ESTUDIO_suites.md): AL AZAR (sin suites), SUITES, A VECES SUITE (0.4.2.1) */
    static const char *const NOM[ESTX_N + 3] = {"AL AZAR", "ETEREO", "PULSO", "HIPNOTICO", "DERIVA", "CANTICO", "SUITES", "A VECES SUITE"};
    static const uint8_t ORDEN[ESTX_N + 3] = {0, 1, 2, 3, 4, 5, PREF_AVECES, PREF_SUITE};   /* (a la izquierda de AL AZAR, SUITES) */
    int i = 0;
    while (i < ESTX_N + 3 && ORDEN[i] != est_pref)
        i++;
    i = (i + ESTX_N + 3 + (d > 0 ? 1 : -1)) % (ESTX_N + 3);
    est_pref = ORDEN[i];
    est_rehacer_pedir();                        /* la siguiente, otra vez con el estilo nuevo (0.3.0.1: al parar de girar) */
    say("ESTILO", NOM[est_pref]);
}

static void set_piece(int i)                    /* the piece playing kept as it is; piece i as it was left */
{
    project_piece(i);
    project_apply();
    en_seed(plat_ms());
    en_regrow();
    say_as("PIEZA", piece_name(proj.piece), 0);
    sp_piece();                                  /* a screen reader: the piece with its key and tempo */
    mark_dirty();
}

/* ESTELA 0.2.8 (DISENO.md §9.1): el Registro de favoritos. Mantener SAVE guarda la canción que suena (semilla,
 * Etéreo o Pulso, tonalidad, duración) y el proyecto; PRESETS abre la página y recorre la lista; SEL viaja a la fila
 * elegida (la primera: una semilla nueva); mantener SEL borra la fila */
static void hex8(uint32_t v, char *t)
{
    static const char HX[16] = {'0', '1', '2', '3', '4', '5', '6', '7', '8', '9', 'A', 'B', 'C', 'D', 'E', 'F'};
    int k;
    for (k = 0; k < 8; k++)
        t[k] = HX[v >> (28 - 4 * k) & 15u];
    t[8] = 0;
}

/* ESTELA 0.2.16: los mandos del favorito (todos menos Tune y MIDI out, que son del músico, no de la canción) */
static int fav_global(int p) { return p == P_TUNE || p == P_MIDI; }
static void fav_mandos(fav_t *f)
{
    int p;
    for (p = 0; p < P_NPARAMS && p < FAV_NPAR; p++)
        f->par[p] = (int8_t)proj.par[p];
    f->mandos = 1;
}

/* ESTELA 0.4.2: un favorito de suite guarda la suite entera (su semilla y rsv[0] bit 0); se carga desde el primero */
static uint32_t fav_id(void) { return est_sui ? est_sui : est_semilla; }
static int fav_es(const fav_t *f) { return f->semilla == fav_id() && (f->rsv[0] & 1u) == (est_sui != 0); }
static void reg_guardar(void)
{
    const esc_cancion *c = &est_buf[est_cur];
    char t[12];
    int i;
    hex8(fav_id(), t);
    for (i = 0; i < proj.nfav; i++)
        if (fav_es(&proj.fav[i])) {
            fav_mandos(&proj.fav[i]);           /* 0.2.16: ya estaba: se actualizan sus mandos */
            if (project_save() == 0) {          /* ESTELA 0.2.14.1: SAVE mantenido guarda los mandos igualmente */
                ui.dirty = 0;
                say("MANDOS GUARDADOS", proj.fav[i].nombre[0] ? proj.fav[i].nombre : t);
            } else
                warn("NO GUARDADO", "ERROR DE MEMORIA");
            return;
        }
    if (proj.nfav >= NFAV) {
        warn("REGISTRO LLENO", "16");
        return;
    }
    {
        fav_t *f = &proj.fav[proj.nfav];
        memset(f, 0, sizeof *f);
        f->semilla = est_semilla;
        f->estilo = c->perfil;                   /* 0.3.0: el perfil (0 y 1, Etéreo y Pulso del v1, como antes) */
        f->tonica_pc = c->tonica_pc;
        f->modo = c->modo;
        f->dur_s = (uint16_t)(c->bpm ? (uint32_t)c->total * 15u / c->bpm : 0u);
        if (est_sui) {                           /* 0.4.2: la suite entera */
            f->semilla = est_sui;
            f->estilo = est_mov_perfil(est_sui, 0, ESC_PERFIL_VAR(c->perfil));
            f->tonica_pc = su_ton;
            f->modo = su_modo;
            f->dur_s = 0;
            f->rsv[0] = 1;
        }
        f->rsv[0] |= 2u;                         /* 0.4.7: guardado con el carácter melódico */
        fav_mandos(f);
        proj.nfav++;
    }
    if (project_save() == 0) {
        ui.dirty = 0;
        say(est_sui ? "SUITE GUARDADA" : "FAVORITO", t);
    } else
        warn("NO GUARDADO", "ERROR DE MEMORIA");
}

static void reg_borrar(void)
{
    int i = ui.reg_sel - 1;
    char t[12];
    if (i < 0 || i >= proj.nfav)
        return;
    hex8(proj.fav[i].semilla, t);
    for (; i + 1 < proj.nfav; i++)
        proj.fav[i] = proj.fav[i + 1];
    proj.nfav--;
    if (ui.reg_sel > proj.nfav)
        ui.reg_sel = (int8_t)proj.nfav;
    if (project_save() == 0) {
        ui.dirty = 0;
        say("BORRADO", t);
    } else
        warn("NO GUARDADO", "ERROR DE MEMORIA");
}

/* ESTELA 0.2.16 (Carlos): el nombre de un favorito. En el Registro, EDIT sobre una fila empieza a escribir: SELECT mueve
 * el cursor, PRESETS cambia la letra; EDIT otra vez (o SAVE) lo guarda. Sin nombre, la fila enseña la semilla. */
static const char NOM_LETRAS[] = " ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-";
static void nom_decir(void)
{
    char t[FAV_NOMBRE + 4];
    int i;
    for (i = 0; i < FAV_NOMBRE; i++)
        t[i] = i == ui.nom_pos ? (ui.nom[i] == ' ' ? '_' : ui.nom[i]) : ui.nom[i];
    t[FAV_NOMBRE] = 0;
    say("NOMBRE", t);
}
static void nom_empezar(void)
{
    const fav_t *f = &proj.fav[ui.reg_sel - 1];
    int i, fin = 0;
    for (i = 0; i < FAV_NOMBRE; i++) {
        if (!f->nombre[i])
            fin = 1;
        ui.nom[i] = fin ? ' ' : f->nombre[i];
    }
    ui.nom[FAV_NOMBRE] = 0;
    ui.nom_pos = 0;
    ui.nom_edit = 1;
    nom_decir();
}
static void nom_terminar(void)
{
    fav_t *f = &proj.fav[ui.reg_sel - 1];
    int i, n = FAV_NOMBRE;
    ui.nom_edit = 0;
    while (n > 0 && ui.nom[n - 1] == ' ')
        n--;
    for (i = 0; i < FAV_NOMBRE + 2; i++)
        f->nombre[i] = i < n ? ui.nom[i] : 0;
    if (project_save() == 0) {
        ui.dirty = 0;
        say("NOMBRE GUARDADO", n ? f->nombre : 0);
    } else
        warn("NO GUARDADO", "ERROR DE MEMORIA");
}
static void nom_letra(int e)
{
    const int n = (int)sizeof NOM_LETRAS - 1;
    int i = 0;
    while (i < n && NOM_LETRAS[i] != ui.nom[ui.nom_pos])
        i++;
    i = ((i + (e > 0 ? 1 : -1)) % n + n) % n;
    ui.nom[ui.nom_pos] = NOM_LETRAS[i];
    nom_decir();
}

static void reg_viajar(void)
{
    uint32_t s, sui = 0;
    uint8_t e;
    char t[12];
    if (ui.reg_sel > 0 && ui.reg_sel <= proj.nfav) {
        const fav_t *f = &proj.fav[ui.reg_sel - 1];
        int p;
        s = f->semilla;
        e = f->estilo;
        if (f->rsv[0] & 1u)                      /* 0.4.2: una suite, desde el primer movimiento */
            sui = s;
        est_sin_mel3 = (f->rsv[0] & 2u) ? 0u : s;   /* 0.4.7: uno de antes suena como se guardó */
        if (f->mandos) {                         /* 0.2.16: el favorito trae sus mandos */
            for (p = 0; p < P_NPARAMS && p < FAV_NPAR; p++)
                if (!fav_global(p) && !(p == P_MELSON && (proj.PROJ_TU || f->par[p] == 12)))
                    knob_set(p, f->par[p]);      /* 0.4.9: "Tu" no lo cambia un favorito */
        }
    } else {
        s = est_semilla_nueva(plat_ms() ^ ui.keys << 7);
        e = ESC_PERFIL(ESTX_ETEREO, est_variedad());   /* como al encender: la primera, Etérea */
    }
    hex8(s, t);
    if (est_viajar_mov(s, e, sui, 0) == 0)
        say(sui ? "VIAJE A LA SUITE" : "VIAJE A", t);
    else
        say("UN MOMENTO", 0);
}

/* ------------------------------------------------------------ buttons --- */
static void set_view(int v)
{
    ui.view = (uint8_t)v;
    ui.touched = -1;
    ui.nom_edit = 0;                             /* ESTELA 0.2.16: salir del Registro deja el nombre sin cambiar */
}

static void vol_decir(void)                     /* ESTELA 0.2.14.1: la capa o el arpegio elegido y su volumen */
{
    char t[8];
    if (ui.view == V_PAD) {
        itoa_u((uint32_t)proj.par[MIX_PAR[ui.mix_sel]], t);
        say(MIX_NOMBRE[ui.mix_sel], t);
    } else {
        itoa_u((uint32_t)proj.par[ARPV_PAR[ui.arp_sel]], t);
        say(ARPV_NOMBRE[ui.arp_sel], t);
    }
    ui.vol_t = plat_ms();
}

static void reg_abrir(void)                     /* ESTELA 0.2.14.1: SAVE (corto) abre el Registro */
{
    int i;
    ui.vista_ant = ui.view;
    set_view(V_REG);
    ui.reg_sel = 0;                              /* la que suena, si es favorita */
    for (i = 0; i < proj.nfav; i++)
        if (fav_es(&proj.fav[i]))
            ui.reg_sel = (int8_t)(i + 1);
}

static const char *const ES_NOTA[12];
static void caps(char *d, const char *s, int n);
/* ESTELA 0.2.19: EDIT, una canción nueva, al azar. 0.2.22 (Carlos): con una tecla mantenida, en esa tónica: se busca
 * una semilla cuya canción la tenga (esc_tonica_de; una de cada 12, de media), así el historial y el Registro, que
 * guardan la semilla, la vuelven a dar igual. */
static void cancion_nueva(int tonica)
{
    uint32_t s;
    int i;
    char t[16];
    if (est_cadena && tonica < 0) {             /* (el simulador: la siguiente de la cadena fija) */
        en_next();
        say("SIGUIENTE CANCION", 0);
        return;
    }
    s = est_semilla_nueva(plat_ms() ^ (est_cadena ? 0u : plat_ticks24() << 5));
    for (i = 0; tonica >= 0 && i < 400 && esc_tonica_de(s) != tonica; i++)
        s = s * 0x9E3779B1u + 0x7F4A7C15u;
    if ((tonica >= 0 ? est_viajar(s, est_estilo_de(s, est_estilo)) : est_nueva(s)) != 0) {   /* 0.4.2: o una suite */
        say("UN MOMENTO", 0);
        return;
    }
    if (tonica >= 0) {
        caps(t, ES_NOTA[tonica], 8);
        say("CANCION NUEVA EN", t);
    } else {
        hex8(s, t);
        say("CANCION NUEVA", t);
    }
}

static void button(int b)
{
    int v;
    for (v = 0; v < NVIEWS; v++)                 /* a page's button: its page */
        if (VIEW_BTN[v] == b) {
            set_view(v);
            return;
        }
    switch (b) {
    case B_EDIT:
        if (ui.view == V_REG) {                 /* ESTELA 0.2.16: en el Registro, el nombre de la fila */
            if (ui.nom_edit)
                nom_terminar();
            else if (ui.reg_sel > 0 && ui.reg_sel <= proj.nfav)
                nom_empezar();
            else
                say("ELIGE UN FAVORITO", "PARA PONERLE NOMBRE");
            break;
        }
        {                                       /* 0.2.22: una tecla mantenida: la tónica (la más grave) */
            int i, tn = -1;
            for (i = 0; i < NKEYS && tn < 0; i++)
                if (ui.keys >> i & 1u)
                    tn = (5 + i) % 12;
            cancion_nueva(tn);
        }
        break;
    case B_PLAY:
        sp_tp.playing = !en_playing;
        sp_tp.play_t = plat_ms();
        if (en_playing) {
            en_play(0);
            say("EN PAUSA", 0);
        } else {
            en_seed(plat_ms());
            en_play(1);
            say("SONANDO", 0);
        }
        break;
    case B_REC:
        say("CONGELAR", en_frozen ? "NO" : "SI");
        en_freeze(!en_frozen);                   /* the engine takes it at its next block */
        break;
    case B_OCTDN: case B_OCTUP:                 /* ESTELA 0.2.20: el historial (la octava del arpegio: ARP, 3er mando) */
        {
            int r = est_historial(b == B_OCTUP ? 1 : -1);
            char t[12];
            if (r >= 0) {
                hex8(hs_sem[r], t);
                say(b == B_OCTUP ? "SIGUIENTE" : "ANTERIOR", t);
            } else if (r == -1) {
                say("UN MOMENTO", 0);
            } else if (b == B_OCTDN) {
                warn("NO HAY", "ANTERIOR");
            } else {                            /* desde la última, una nueva: como EDIT */
                cancion_nueva(-1);
            }
        }
        break;
    case B_SEL:                                 /* ESTELA 0.2.8: en el Registro, viajar a la fila elegida */
        if (ui.view == V_REG && !ui.nom_edit)
            reg_viajar();
        break;
    case B_SAVE:                                /* ESTELA 0.2.14.1: corto, el Registro (y otra vez, de vuelta); */
        if (ui.nom_edit) {                      /* 0.2.16: escribiendo un nombre, SAVE lo guarda */
            nom_terminar();
            break;
        }
        if (ui.view != V_REG)                   /* mantenido, guarda (más abajo, en input) */
            reg_abrir();
        else
            set_view(ui.vista_ant < V_REG ? ui.vista_ant : V_GARDEN);
        break;
    default: break;
    }
}

/* MIDI in (USB and the TRS jack): channel 1 notes play over the song (ESTELA 0.2.21); clock and
 * start / stop drive the grid */
static void midi_in(void)
{
    uint32_t pkt;
    while (plat_midi_in(&pkt, 0)) {
        uint32_t st = (pkt >> 8) & 0xFFu, n = (pkt >> 16) & 0x7Fu, v = pkt >> 24;
        if (st == 0xF8u || st == 0xFAu || st == 0xFBu || st == 0xFCu)
            en_clock(st == 0xF8u ? EN_CLK_TICK : st == 0xFAu ? EN_CLK_START : st == 0xFBu ? EN_CLK_CONTINUE : EN_CLK_STOP);
        else if (st == 0x90u && v)              /* ESTELA 0.2.21: las notas del canal 1 tocan encima */
            tk_midi[n] = (uint8_t)tk_tocar((int)n, (int)v);
        else if ((st == 0x80u || st == 0x90u) && tk_midi[n])
            en_tecla(tk_midi[n], 0), tk_midi[n] = 0;
    }
}

/* HELP CARDS (X0X's): hold one button alone for HELP_HOLD and a card says what it does. A key, a
 * turn or another button puts it away; letting go after its card does nothing else. PLAY acts on
 * its press, and SEL has no job here: neither has a card. */
#define HELP_HOLD 900u
#define RESET_HOLD 1500u
#define FAV_HOLD 1000u                          /* ESTELA 0.2.8.1: SAVE mantenido 1 s: al Registro (sin tarjeta) */
static void help_tick(uint32_t btn, uint32_t keys)
{
    uint32_t now = plat_ms();
    int i;
    if (ui.help) {
        uint32_t m = 1u << (ui.help - 1);
        if (btn != m || keys || (int32_t)(ui.turn_t - ui.down_t[ui.help - 1]) > 0)
            ui.help = 0;
        return;
    }
    if (!btn || (btn & (btn - 1u)) || keys)
        return;
    for (i = 0; i < NB; i++)
        if (btn == 1u << i && i != B_PLAY && i != B_SEL && i != B_SAVE && !(ui.btn_used & btn) && now - ui.down_t[i] >= HELP_HOLD &&
            (int32_t)(ui.turn_t - ui.down_t[i]) <= 0) {
            ui.help = (uint8_t)(i + 1);
            ui.btn_used |= btn;                  /* its release now does nothing */
        }
}

static void input(void)
{
    uint32_t btn = plat_buttons(), keys = plat_keys(), ch, i;
    int32_t e;
    ch = btn ^ ui.btn;
    ui.btn = btn;
    for (i = 0; i < NB; i++) {
        uint32_t m = 1u << i;
        if (!(ch & m))
            continue;
        if (btn & m) {
            ui.btn_used &= ~m;
            ui.down_t[i] = plat_ms();
            if (i == B_SAVE)
                ui.reset_done = 0;
            if (i == B_PLAY)                   /* transport on the press */
                button((int)i);
        } else if (!(ui.btn_used & m) && i != B_PLAY) {
            button((int)i);
        }
    }
    ch = keys ^ ui.keys;
    ui.keys = keys;
    for (i = 0; i < NKEYS; i++) {               /* key 0 is F3 (53); ESTELA 0.2.21: tocan encima */
        if ((ch & keys) >> i & 1u)
            tk_tecla[i] = (uint8_t)tk_tocar(53 + (int)i, 96);
        else if ((ch & ~keys) >> i & 1u && tk_tecla[i])
            en_tecla(tk_tecla[i], 0), tk_tecla[i] = 0;
    }
    if (btn || keys || ch)
        ui.act_t = plat_ms();
    midi_in();
    if ((e = plat_enc(EN_SELECT)) != 0) {        /* SELECT: the pages; with HOME held, the tempo */
        if (btn >> B_HOME & 1u) {
            turn(EN_SELECT, P_TEMPO, e);
            ui.btn_used |= 1u << B_HOME;
            {                                    /* ESTELA 0.2.5: ningún mando de página es ya el tempo */
                char t[8];
                itoa_u((uint32_t)proj.par[P_TEMPO], t);
                say("TEMPO", t);
            }
        } else if (ui.view == V_PAD || ui.view == V_BELLS) {   /* ESTELA 0.2.14.1: la capa o el arpegio */
            uint8_t *sel = ui.view == V_PAD ? &ui.mix_sel : &ui.arp_sel;
            const int n = ui.view == V_PAD ? MIX_N : ARPV_N, v = (int)*sel + (e > 0 ? 1 : -1);
            if (v >= 0 && v < n)
                *sel = (uint8_t)v;
            vol_decir();
        } else if (ui.view == V_REG && ui.nom_edit) {   /* 0.2.16: escribiendo un nombre, el cursor */
            int v = ui.nom_pos + (e > 0 ? 1 : -1);
            if (v >= 0 && v < FAV_NOMBRE)
                ui.nom_pos = (uint8_t)v;
            nom_decir();
        } else if (ui.view == V_REG) {           /* en el Registro, SELECT recorre la lista como PRESETS */
            int v = ui.reg_sel + (e > 0 ? 1 : -1);
            if (v >= 0 && v <= proj.nfav)
                ui.reg_sel = (int8_t)v;
        }                                        /* (0.2.14.1: SELECT ya no cambia de página) */
        ui.turn_t = plat_ms();
    }
    if ((e = plat_enc(EN_ALGO)) != 0) {
        estilo_elegir(e);                        /* ESTELA 0.2.22: ya no el modo (la canción lo pone) */
        ui.turn_t = plat_ms();
    }
    if ((e = plat_enc(EN_PRESET)) != 0) {        /* ESTELA 0.2.8: los favoritos (el Registro), no las piezas */
        if (ui.view == V_PAD || ui.view == V_BELLS) {   /* 0.2.14.1: el volumen de lo elegido con SELECT */
            turn(EN_PRESET, ui.view == V_PAD ? MIX_PAR[ui.mix_sel] : ARPV_PAR[ui.arp_sel], e);
            vol_decir();
            ui.act_t = plat_ms();
        } else if (ui.view == V_REG && ui.nom_edit) {   /* 0.2.16: escribiendo un nombre, la letra */
            nom_letra(e);
        } else if (ui.view == V_REG) {
            int v = ui.reg_sel + (e > 0 ? 1 : -1);
            if (v >= 0 && v <= proj.nfav)
                ui.reg_sel = (int8_t)v;
        }
        ui.turn_t = plat_ms();
    }
    if ((btn >> B_SEL & 1u) && ui.view == V_REG && !ui.nom_edit && !ui.reg_hecho && ui.reg_sel > 0 &&
        plat_ms() - ui.down_t[B_SEL] > RESET_HOLD) {
        ui.reg_hecho = 1;                        /* 0.2.8: SEL mantenido en el Registro: se borra la fila */
        ui.btn_used |= 1u << B_SEL;
        reg_borrar();
    }
    if (!(btn >> B_SEL & 1u))
        ui.reg_hecho = 0;
    if ((btn >> B_SAVE & 1u) && !ui.reset_done && plat_ms() - ui.down_t[B_SAVE] > FAV_HOLD) {
        ui.reset_done = 1;                     /* ESTELA 0.2.8: mantenido: la canción que suena, al Registro */
        ui.btn_used |= 1u << B_SAVE;
        ui.help = 0;
        reg_guardar();                         /* 0.2.14.1: guarda también los mandos (aunque ya fuera favorita) */
    }
    for (i = 0; i < 4; i++)
        if ((e = plat_enc(EN_K1 + (int)i)) != 0) {
            turn(EN_K1 + (int)i, view_knob(ui.view, (int)i), e);
            ui.touched = (int8_t)i;
            ui.touch_until = plat_ms() + 1200u;
            ui.act_t = ui.turn_t = plat_ms();
        }
    help_tick(btn, keys);
}

/* ------------------------------------------------------------- screen --- */
/* three bands: the header (28 px), the garden (144), the knobs (68) */
#define HDR_H 28
#define MAIN_Y 28
#define MAIN_H 144
#define KNB_Y 172
#define KNB_H 68

static uint32_t hash(uint32_t h, uint32_t v) { return (h ^ v) * 16777619u; }

/* a rectangle with rounded corners (radius r, up to 6) */
static void cv_round(int32_t x, int32_t y, int32_t w, int32_t h, int32_t r, uint16_t c)
{
    static const uint8_t IN[7][6] = {{0}, {1}, {1, 0}, {2, 1, 0}, {2, 1, 0, 0}, {3, 2, 1, 0, 0}, {4, 2, 1, 1, 0, 0}};
    int32_t j;
    if (r > 6)
        r = 6;
    if (r > h / 2)
        r = h / 2;
    cv_rect(x, y + r, w, h - 2 * r, c);
    for (j = 0; j < r; j++) {
        int32_t d = IN[r][j];
        cv_rect(x + d, y + j, w - 2 * d, 1, c);
        cv_rect(x + d, y + h - 1 - j, w - 2 * d, 1, c);
    }
}

/* a filled circle of radius r (0..6) centred on (cx, cy): HW[r][d] is the half width d rows from the middle */
static void cv_disc(int32_t cx, int32_t cy, int32_t r, uint16_t c)
{
    static const uint8_t HW[7][7] = {{0}, {1, 0}, {2, 1, 0}, {3, 2, 2, 0}, {4, 4, 3, 2, 0}, {5, 5, 4, 4, 3, 0},
                                     {6, 6, 5, 5, 4, 3, 0}};
    int32_t j;
    if (r <= 0) {
        cv_rect(cx, cy, 1, 1, c);
        return;
    }
    if (r > 6)
        r = 6;
    for (j = -r + 1; j < r; j++) {
        int32_t w = HW[r][j < 0 ? -j : j];
        cv_rect(cx - w, cy + j, 2 * w + 1, 1, c);
    }
}

static void text_c(int32_t cx, int32_t y, const felucca_font_t *f, const char *s, uint16_t c)
{
    cv_text(cx - text_w(f, s) / 2, y, f, s, c);
}

/* anti-aliased drawing (X0X's): a pixel blended over the canvas, a disc, and a knob's ring */
static void px_blend(int32_t x, int32_t y, uint16_t c, uint32_t a)
{
    uint16_t *q;
    uint32_t bg;
    y += cv_oy;
    if ((uint32_t)x >= cv_w || y < cv_y0 || y >= cv_y1 || !a)
        return;
    q = &cv_px[(uint32_t)y * cv_w + (uint32_t)x];
    if (a >= 16u) {
        *q = swap16(c);
        return;
    }
    bg = swap16(*q);
    *q = swap16((uint32_t)(((((c >> 11) * a + (bg >> 11) * (16u - a)) >> 4) << 11) |
                           (((((c >> 5) & 63u) * a + ((bg >> 5) & 63u) * (16u - a)) >> 4) << 5) |
                           (((c & 31u) * a + (bg & 31u) * (16u - a)) >> 4)));
}

static void disc(float cx, float cy, float r, uint16_t c)
{
    int32_t x0 = (int32_t)fm_floorf(cx - r - 1.0f), x1 = (int32_t)(cx + r + 1.0f);
    int32_t y0 = (int32_t)fm_floorf(cy - r - 1.0f), y1 = (int32_t)(cy + r + 1.0f), x, y;
    for (y = y0; y <= y1; y++)
        for (x = x0; x <= x1; x++) {
            float dx = (float)x + 0.5f - cx, dy = (float)y + 0.5f - cy, d = fm_sqrtf(dx * dx + dy * dy);
            px_blend(x, y, c, (uint32_t)(fm_clampf(r - d + 0.5f, 0.0f, 1.0f) * 16.0f + 0.5f));
        }
}

/* atan2 in turns, 0..1 from +x going clockwise on screen (y down) */
static float turns(float y, float x)
{
    float ax = fm_fabsf(x), ay = fm_fabsf(y), a = ax < ay ? ax / (ay + 1e-9f) : ay / (ax + 1e-9f), s = a * a, r;
    r = ((-0.0464964749f * s + 0.15931422f) * s - 0.327622764f) * s * a + a;   /* atan on [0, 1] */
    if (ay > ax)
        r = 1.57079637f - r;
    if (x < 0.0f)
        r = FM_PI - r;
    if (y < 0.0f)
        r = FM_TWO_PI - r;
    return r * (1.0f / FM_TWO_PI);
}

/* a knob: a 270-degree track from 7:30 to 4:30, anti-aliased, round ends; the value filled from
 * the start (or from the top, for a centred value) and a round handle */
static void arc(int32_t cx, int32_t cy, int32_t r, float v, uint16_t track, uint16_t fill, uint16_t bg, int bipolar)
{
    const float th = 3.4f, a0 = 0.375f, sweep = 0.75f;
    float ro = (float)r, ri = ro - th, rm = ro - th * 0.5f, fx = (float)cx + 0.5f, fy = (float)cy + 0.5f, lo, hi;
    int32_t x, y;
    v = fm_clampf(v, 0.0f, 1.0f);
    lo = bipolar ? (v < 0.5f ? v : 0.5f) : 0.0f;
    hi = bipolar ? (v < 0.5f ? 0.5f : v) : v;
    for (y = -r - 1; y <= r + 1; y++)
        for (x = -r - 1; x <= r + 1; x++) {
            float dx = (float)x, dy = (float)y, d = fm_sqrtf(dx * dx + dy * dy), t, a;
            a = fm_clampf(ro + 0.5f - d, 0.0f, 1.0f) * fm_clampf(d - ri + 0.5f, 0.0f, 1.0f);
            if (a <= 0.0f)
                continue;
            t = turns(dy, dx) - a0;
            if (t < 0.0f)
                t += 1.0f;
            t /= sweep;
            if (t > 1.0f)
                continue;
            px_blend(cx + x, cy + y, (t >= lo && t <= hi) ? fill : track, (uint32_t)(a * 16.0f + 0.5f));
        }
    {
        float e0 = a0 * FM_TWO_PI, e1 = (a0 + sweep) * FM_TWO_PI, ev = (a0 + sweep * v) * FM_TWO_PI;
        float el = (a0 + sweep * lo) * FM_TWO_PI;
        disc(fx + fm_cosf(e0) * rm - 0.5f, fy + fm_sinf(e0) * rm - 0.5f, th * 0.5f, lo <= 0.0f && hi > 0.0f ? fill : track);
        disc(fx + fm_cosf(e1) * rm - 0.5f, fy + fm_sinf(e1) * rm - 0.5f, th * 0.5f, hi >= 1.0f ? fill : track);
        if (hi > lo)
            disc(fx + fm_cosf(el) * rm - 0.5f, fy + fm_sinf(el) * rm - 0.5f, th * 0.5f, fill);
        disc(fx + fm_cosf(ev) * rm - 0.5f, fy + fm_sinf(ev) * rm - 0.5f, th * 0.5f + 1.3f, bg);
        disc(fx + fm_cosf(ev) * rm - 0.5f, fy + fm_sinf(ev) * rm - 0.5f, th * 0.5f + 0.6f, fill);
    }
}

static void caps(char *d, const char *s, int n)  /* s in capitals, at most n - 1 characters */
{
    int i;
    for (i = 0; i < n - 1 && s[i]; i++)
        d[i] = (char)(s[i] >= 'a' && s[i] <= 'z' ? s[i] - 32 : s[i]);
    d[i] = 0;
}

static uint16_t mix(uint16_t a, uint16_t b, int t)   /* t 0..16: a -> b */
{
    int r, g, bl;
    if (t <= 0)
        return a;
    if (t >= 16)
        return b;
    r = ((a >> 11) * (16 - t) + (b >> 11) * t) / 16;
    g = (((a >> 5) & 63) * (16 - t) + ((b >> 5) & 63) * t) / 16;
    bl = ((a & 31) * (16 - t) + (b & 31) * t) / 16;
    return (uint16_t)(r << 11 | g << 5 | bl);
}
static int q16(float x) { return x <= 0.0f ? 0 : x >= 1.0f ? 16 : (int)(x * 16.0f + 0.5f); }

static void tag(int32_t *x, const char *s, uint16_t bg, uint16_t fg)
{
    int32_t w = text_w(&FONT_XS, s) + 10;
    cv_round(*x, 6, w, 16, 6, bg);
    cv_text(*x + 5, 7, &FONT_XS, s, fg);
    *x += w + 4;
}

/* the battery (plat_battery): 0 (low) .. 3 bars, 4 a USB host powers the FM-1, -1 not read yet. The
 * simulator's "battery N" (host.c) stands in for it */
#ifdef PLAT_HOST
static int8_t batt_host = -2;                  /* -2: plat_battery's */
static int batt(void) { return batt_host > -2 ? batt_host : plat_battery(); }
#else
#define batt() plat_battery()
#endif
#define K_LOW RGB(255, 86, 70)                 /* the battery at one bar or none (ESTELA: la alarma) */
#define BATT_W 20                              /* the body 18 wide and its nub */
/* lying down at the header's right, its middle on the beat light's: three bars, rust at one or none; a
 * bolt instead on USB power; nothing until it is read */
static void draw_batt(int32_t x, int b)
{
    static const int8_t BOLT[7][2] = {{10, 2}, {9, 2}, {8, 2}, {7, 5}, {9, 2}, {8, 2}, {7, 2}};
    uint16_t c = b <= 1 ? K_LOW : K_DIM;
    int i;
    cv_round(x, 9, 18, 10, 2, c);
    cv_rect(x + 1, 10, 16, 8, K_BG);
    cv_rect(x + 18, 12, 2, 4, c);
    if (b == 4) {
        for (i = 0; i < 7; i++)
            cv_rect(x + BOLT[i][0], 10 + i, BOLT[i][1], 1, K_TEXT);
        return;
    }
    for (i = 0; i < b && i < 3; i++)
        cv_rect(x + 2 + i * 5, 11, 4, 6, b <= 1 ? K_LOW : K_DIM);
}
static const char *batt_words(int b)
{
    static const char *const W[5] = {"Battery low", "Battery one third", "Battery two thirds", "Battery full",
                                     "On USB power"};
    return b >= 0 && b <= 4 ? W[b] : 0;
}

/* ESTELA 0.2.2: los nombres en castellano, sin tildes (las letras de la pantalla son ASCII) */
static const char *const ES_NOTA[12] = {"Do", "Do#", "Re", "Mib", "Mi", "Fa", "Fa#", "Sol", "Lab", "La", "Sib", "Si"};
static const char *const ES_MODO[6] = {"jonico", "dorico", "frigio", "lidio", "mixolidio", "eolico"};
static void tonalidad(char *t)                  /* "Mi dorico" */
{
    const char *a = ES_NOTA[proj.par[P_ROOT] % 12], *b = proj.par[P_MODE] < 6 ? ES_MODO[proj.par[P_MODE]] : mode_name();
    while (*a)
        *t++ = *a++;
    *t++ = ' ';
    while (*b)
        *t++ = *b++;
    *t = 0;
}

static const char *const ARP_CORTO[ARP_N];      /* 0.2.3: las páginas, más abajo */
static const esc_patron *arp_patron(const esc_cancion *c);
static void atm_detalle(char *t);

/* the header (ESTELA 0.2.2): VIAJE in a tag, the key; on the right the seed, a dot while there is something
 * unsaved, and the battery. Messages take its place for a moment. */
static void draw_header(void)
{
    int msg = plat_ms() < ui.msg_until;
    uint32_t h = hash(hash(hash(2166136261u, proj.piece | (uint32_t)proj.par[P_ROOT] << 8 | (uint32_t)proj.pool << 12),
                           en_playing | ui.dirty << 4 | (uint32_t)msg << 5 | (uint32_t)en_ext << 6 | (uint32_t)proj.par[P_MODE] << 8),
                      (uint32_t)proj.par[P_TEMPO] | (EN_MEDIDORES && ui.view == V_SETUP ? plat_cpu_pct() << 8 : 0u) |
                      ((uint32_t)(batt() + 1) << 24 ^ est_semilla));   /* ESTELA: la semilla */
    h = hash(h, ui.view | (uint32_t)arp_patron(&est_buf[est_cur])->estilo << 8 | (uint32_t)proj.nfav << 16);   /* 0.2.3 */
    if (ui.view == V_SPACE)
        h = hash(h, en_cz_tipo | (uint32_t)(en_atm[1] * 8.0f) << 4 | (uint32_t)(en_atm[2] * 8.0f) << 8 | (uint32_t)(en_atm[3] * 8.0f) << 12 |
                        (uint32_t)en_sp_var << 16 | (uint32_t)en_fase_lenta << 24);   /* 0.2.29 */
    if (ui.view == V_PAD)                       /* 0.2.26-0.2.27: el rasgo de las cuerdas o el sonido de la melodía */
        h = hash(h, ui.mix_sel | (uint32_t)en_mel_color << 4 | (uint32_t)en_cc_vel << 8 | (uint32_t)en_cc_cinta << 10 |
                        (uint32_t)en_cc_r4 << 20 | (uint32_t)proj.par[P_TKSON] << 22 |
                        (uint32_t)en_cc_estereo << 11 | (uint32_t)en_cc_compas << 12 | (uint32_t)en_cc_ens << 16);
    if (msg)
        h = hash(hash(h, (uint32_t)ui.msg[0][0] << 8 | ui.msg[0][1]), ui.msg_until);
    if (en_playing)
        h = hash(h, (en_bars / 4u) & 1u);
    if (h == ui.sig[0])
        return;
    ui.sig[0] = h;
    cv_begin(240, HDR_H, K_BG);
    if (msg) {
        int32_t x = cv_text(10, 6, &FONT_B, ui.msg[0], K_TEXT);
        cv_text(x + 8, 6, &FONT_B, ui.msg[1], K_ACC);
    } else {                                     /* ESTELA 0.2.2: VIAJE en su cápsula, la tonalidad; a la derecha la
                                                  * semilla, lo no guardado y la batería (el tempo va en la carta) */
        int32_t x = 232, w;
        char ton[40];
        if (batt() >= 0) {
            x -= BATT_W;
            draw_batt(x, batt());
            x -= 8;
        }
        if (ui.dirty) {                            /* unsaved */
            cv_round(x - 5, 12, 5, 5, 2, K_DIM);
            x -= 11;
        }
        if (EN_MEDIDORES && ui.view == V_SETUP) {   /* Setup: the audio load too */
            char c[12] = "CPU ";
            itoa_u(plat_cpu_pct(), c + 4);
            x -= text_w(&FONT_XS, c);
            cv_text(x, 8, &FONT_XS, c, plat_cpu_pct() >= 65u ? K_LOW : K_DIM);
            x -= 8;
        }
        {
            static const char HX[16] = {'0', '1', '2', '3', '4', '5', '6', '7', '8', '9', 'A', 'B', 'C', 'D', 'E', 'F'};
            char sm[9];
            int k;
            for (k = 0; k < 8; k++)
                sm[k] = HX[est_semilla >> (28 - 4 * k) & 15u];
            sm[8] = 0;
            if (ui.view == V_REG) {               /* 0.2.8: en el Registro, cuántos favoritos */
                char n[12];
                itoa_u(proj.nfav, n);
                {
                    char *p = n;
                    const char *a = " de 16";
                    while (*p)
                        p++;
                    while (*a)
                        *p++ = *a++;
                    *p = 0;
                }
                x -= text_w(&FONT_XS, n);
                cv_text(x, 8, &FONT_XS, n, K_DIM);
                x -= 8;
            } else if (ui.view != V_SPACE) {      /* 0.2.4: en la Atmósfera, el sitio es para lo que suena */
                x -= text_w(&FONT_XS, sm);
                cv_text(x, 8, &FONT_XS, sm, K_DIM);
                x -= 8;
            }
        }
        {                                         /* 0.2.3: el nombre de la página y su detalle */
            /* 0.2.24 (Carlos): cada página con su nombre aquí, también Bajo, Secuencia y Ajustes */
            static const char *const TAG[NVIEWS] = {"VIAJE", "MEZCLA", "ARPEGIOS", "BAJO", "SECUENCIA", "ATMOSFERA",
                                                    "AJUSTES", "REGISTRO"};
            const char *tg = TAG[ui.view < NVIEWS ? ui.view : 0];
            w = text_w(&FONT_B, tg) + 14;
            cv_round(4, 4, w, 20, 6, en_playing ? K_ACC : K_DIM);
            cv_text(11, 6, &FONT_B, tg, K_BG);
            w += 12;
        }
        if (ui.view == V_PAD) {                 /* 0.2.26: el estilo y el rasgo principal de las cuerdas (no cabe más);
                                                 * 0.2.27: con la melodía elegida, su sonido */
            static const char *const EX[ESTX_N] = {"Etereo", "Pulso", "Hipnotico", "Deriva", "Cantico"};
            const char *a = EX[ESC_PERFIL_ESTX(est_buf[est_cur].perfil)], *r[6];
            int q = 0, nr = 0, i;
            static const char *const COLOR[11] = {"theremin", "lead", "flauta", "lead fase", "cuerdas", "coro", "modular", "metal",
                                                  "flanger", "pwm", "canto"};
            static const char *const TKS[8] = {"sierra", "organo", "suave", "pulso", "solista", "piano", "cuerdas", "flauta"};
            if (ui.mix_sel == 1) r[nr++] = COLOR[en_mel_color < 11 ? en_mel_color : 0];   /* 0.2.27: la melodía */
            else if (ui.mix_sel == MIX_TECLADO) r[nr++] = TKS[proj.par[P_TKSON] & 7];   /* 0.2.30 */
            else if (en_cc_r4) r[nr++] = "con 4'";   /* 0.2.30 */
            else if (en_cc_vel == 3) r[nr++] = "remolino";
            else if (en_cc_vel == 2) r[nr++] = "rapida";
            else if (en_cc_vel == 1) r[nr++] = "lenta";
            if (en_cc_cinta) r[nr++] = "cinta";
            if (en_cc_estereo) r[nr++] = "estereo";
            if (en_cc_compas) r[nr++] = "al compas";
            if (en_cc_ens == 0) r[nr++] = "seca";
            if (ui.mix_sel == MIX_TECLADO)      /* 0.2.30: el teclado no es de la canción: su nombre */
                a = "Teclado";
            while (a[q])
                ton[q] = a[q], q++;
            for (i = 0; i < nr && i < 1; i++) {
                const char *b = r[i];
                ton[q++] = i ? ' ' : ',';
                if (!i)
                    ton[q++] = ' ';
                while (*b)
                    ton[q++] = *b++;
            }
            ton[q] = 0;
        } else if (ui.view == V_BELLS) {        /* (0.2.28: los timbres, abajo: aquí no caben) */
            const char *a = ARP_CORTO[arp_patron(&est_buf[est_cur])->estilo % ARP_N];
            int q = 0;
            while (a[q])
                ton[q] = a[q], q++;
            ton[q] = 0;
        } else if (ui.view == V_SPACE)
            atm_detalle(ton);
        else if (ui.view == V_REG) {
            const char *a = "favoritos";
            int q = 0;
            while (a[q])
                ton[q] = a[q], q++;
            ton[q] = 0;
        } else
            tonalidad(ton);
        if (w + text_w(&FONT_S, ton) <= x)
            cv_text(w, 6, &FONT_S, ton, K_TEXT);
        else if (w + text_w(&FONT_XS, ton) <= x)
            cv_text(w, 8, &FONT_XS, ton, K_TEXT);
    }
    cv_blit(0, 0);
}

/* ESTELA 0.2.2 (DISENO.md §11.1.3): el Viaje, la página central de todas. Sobre un fondo de estrellas que se desplaza
 * con el tempo, la carta estelar: las doce notas como un reloj (Do arriba); el acorde es una constelación violeta
 * (sus notas, unidas), que se desliza a su sitio nuevo en medio segundo; la melodía es un cometa dorado con la estela
 * de sus últimas notas (con vibrato tiembla, con glide se desliza); el bajo, un anillo azul alrededor del nombre del
 * acorde que late con cada nota. Abajo, la ruta: la forma de la canción como planetas, y la nave avanzando.
 * Las estrellas salen de la semilla con su propio azar (flujo 3): mirar la pantalla no cambia lo que suena. */
#define CX 120
#define CY 66
#define CR 38                                   /* el radio de la carta */
#define RUTA_Y 127
#define NSTAR 110

static void polar(int32_t cx, int32_t cy, float r, int i, int n, int32_t *x, int32_t *y)
{
    float a = (float)i * (FM_TWO_PI / (float)n);  /* step i of n, clockwise from the top */
    float sx = fm_sinf(a) * r, sy = fm_cosf(a) * r;
    *x = cx + (int32_t)(sx + (sx < 0.0f ? -0.5f : 0.5f));
    *y = cy - (int32_t)(sy + (sy < 0.0f ? -0.5f : 0.5f));
}

static void polar_f(float turn, float r, float *x, float *y)   /* una vuelta = las doce notas, Do arriba */
{
    float a = turn * FM_TWO_PI;
    *x = (float)CX + fm_sinf(a) * r;
    *y = (float)CY - fm_cosf(a) * r;
}

static const char *chord_now(char *nm)          /* the chord's name, as the garden shows it ("Em7") */
{
    int pcs[EN_NPAD + 1], k;
    pcs[0] = en_chord_root;
    for (k = 0; k < EN_NPAD; k++)
        pcs[k + 1] = en_chord[k] % 12;
    return en_chord_name(pcs, EN_NPAD + 1, nm);
}

static void acorde_es(char *t)                  /* "Mim7": la raíz en castellano, el resto como lo nombra AMB-1 */
{
    char nm[16];
    const char *q = chord_now(nm), *r = EN_NOTE_NAME[en_chord_root % 12u], *a = ES_NOTA[en_chord_root % 12u];
    while (*r && *q == *r)
        q++, r++;
    while (*a)
        *t++ = *a++;
    while (*q)
        *t++ = *q++;
    *t = 0;
}

static struct {
    uint8_t x[NSTAR], y[NSTAR], plano[NSTAR];
    uint32_t semilla;
    float off[3];                               /* cuánto se ha desplazado cada plano (px) */
    uint32_t t;                                 /* el último cuadro (ms) */
    float ang[EN_NPAD];                         /* la constelación: dónde está cada estrella ahora (vueltas) */
    int8_t ang_ok;
    float cola[3];                              /* la melodía: sus tres notas anteriores (vueltas) y su brillo */
    float cola_g[3];
    int16_t mel_ult;                            /* la última nota entera de la melodía */
    uint8_t bajo_hits;
    uint32_t bajo_t;
} vj;

static void vj_estrellas(void)                  /* de la semilla, flujo 3: 70 lejanas, 31 medias, 9 cercanas */
{
    est_rng r;
    int i;
    est_rng_init(&r, est_semilla, 3u);
    for (i = 0; i < NSTAR; i++) {
        vj.x[i] = (uint8_t)est_irand(&r, 240);
        vj.y[i] = (uint8_t)est_irand(&r, RUTA_Y - 6);
        vj.plano[i] = (uint8_t)(i < 70 ? 0 : i < 101 ? 1 : 2);
    }
    vj.semilla = est_semilla;
}

static float vueltas_pc(float nota) { return (nota - 12.0f * fm_floorf(nota * (1.0f / 12.0f))) * (1.0f / 12.0f); }

static void vj_mover(uint32_t ms)               /* el paso del tiempo: estrellas, constelación, cometa, latido */
{
    float dt = (float)(ms - vj.t) * 0.001f;
    int i, n = 0;
    uint8_t pcs[EN_NPAD];
    vj.t = ms;
    if (dt > 0.25f)
        dt = 0.25f;
    if (vj.semilla != est_semilla)
        vj_estrellas();
    if (en_playing && !en_frozen && !en_shed) {   /* parado, congelado o con el guardián: quietas */
        static const float V[3] = {1.0f, 2.2f, 4.5f};   /* px/s a 90 de tempo */
        const float k = (float)proj.par[P_TEMPO] * (1.0f / 90.0f);
        for (i = 0; i < 3; i++) {
            vj.off[i] += V[i] * k * dt;
            if (vj.off[i] >= 240.0f)
                vj.off[i] -= 240.0f;
        }
    }
    for (i = 0; i < EN_NPAD; i++) {             /* la constelación: las notas distintas del acorde, en orden de vuelta */
        int pc = en_chord[i] % 12, j, dup = 0;
        for (j = 0; j < n; j++)
            dup |= pcs[j] == pc;
        if (!dup)
            pcs[n++] = (uint8_t)pc;
    }
    for (i = 1; i < n; i++) {
        uint8_t v = pcs[i];
        int j = i - 1;
        for (; j >= 0 && pcs[j] > v; j--)
            pcs[j + 1] = pcs[j];
        pcs[j + 1] = v;
    }
    for (i = 0; i < EN_NPAD; i++) {
        float tgt = (float)pcs[i < n ? i : n - 1] * (1.0f / 12.0f), d;
        if (!vj.ang_ok) {
            vj.ang[i] = tgt;
            continue;
        }
        d = tgt - vj.ang[i];                    /* por el camino corto */
        if (d > 0.5f)
            d -= 1.0f;
        if (d < -0.5f)
            d += 1.0f;
        vj.ang[i] += d * fm_minf(dt * 7.0f, 1.0f);   /* ~0,5 s */
        if (vj.ang[i] < 0.0f)
            vj.ang[i] += 1.0f;
        if (vj.ang[i] >= 1.0f)
            vj.ang[i] -= 1.0f;
    }
    vj.ang_ok = 1;
    if (en_mel_env > 0.05f) {                   /* el cometa: una nota nueva empuja la estela */
        int nota = (int)(en_mel_pitch + 0.5f);
        if (nota != vj.mel_ult) {
            if (vj.mel_ult > 0) {
                vj.cola[2] = vj.cola[1], vj.cola_g[2] = vj.cola_g[1];
                vj.cola[1] = vj.cola[0], vj.cola_g[1] = vj.cola_g[0];
                vj.cola[0] = vueltas_pc((float)vj.mel_ult), vj.cola_g[0] = 1.0f;
            }
            vj.mel_ult = (int16_t)nota;
        }
    }
    for (i = 0; i < 3; i++)                     /* la estela se apaga en ~3 s */
        vj.cola_g[i] = fm_maxf(vj.cola_g[i] - dt * 0.35f, 0.0f);
    if (vj.bajo_hits != en_bass_hits) {
        vj.bajo_hits = en_bass_hits;
        vj.bajo_t = ms;
    }
}

static void circulo(float r, uint16_t c, uint32_t a, int punteado)   /* una órbita, con antialias */
{
    int i, n = (int)(r * 6.3f);
    for (i = 0; i < n; i++) {
        float x, y;
        if (punteado && (i & 3))
            continue;
        polar_f((float)i / (float)n, r, &x, &y);
        px_blend((int32_t)x, (int32_t)y, c, a);
    }
}

static void draw_estrellas(void)
{
    static const uint16_t C[3] = {K_STAR0, K_STAR1, K_STAR2};
    int i;
    for (i = 0; i < NSTAR; i++) {
        int p = vj.plano[i];
        int32_t x = (int32_t)vj.x[i] - (int32_t)vj.off[p], y = vj.y[i];
        uint16_t c = en_playing ? C[p] : mix(K_BG, C[p], 9);
        if (x < 0)
            x += 240;
        if (p == 2) {                           /* las cercanas, en cruz */
            cv_rect(x - 1, y, 3, 1, mix(K_BG, c, 8));
            cv_rect(x, y - 1, 1, 3, mix(K_BG, c, 8));
        }
        cv_pset(x, y, c);
    }
}

static int seccion_ahora(const esc_cancion *c)
{
    int s;
    for (s = 0; s + 1 < c->nsec && c->sec[s + 1].ini <= en_song_pos; s++)
        ;
    return s;
}

/* ESTELA 0.4.4 (Carlos: las letras I A B C F podían confundirse con los nombres ingleses de las notas): cada tipo de
 * sección es un astro, como un viaje por un sistema solar. Inicio, una estrella con rayos; estrofa, un planeta rocoso
 * con un cráter; estribillo, un gigante con anillo; puente, una luna creciente; final, un planeta con halo. Los
 * visitados, apagados; el de ahora, entero y con un aro del color de acento; los que vienen, a media luz */
static void anillo(int32_t cx, int32_t cy, int32_t r, uint16_t c)   /* una circunferencia de puntos */
{
    int i;
    for (i = 0; i < 8 * r; i++) {
        float x, y;
        polar_f((float)i / (float)(8 * r), (float)r, &x, &y);
        cv_pset(cx + (int32_t)(x - (float)CX + (x >= (float)CX ? 0.5f : -0.5f)),
                cy + (int32_t)(y - (float)CY + (y >= (float)CY ? 0.5f : -0.5f)), c);
    }
}
static void draw_astro(int32_t x, int32_t y, int tipo, int estado)   /* estado: 0 visitado, 1 ahora, 2 por venir */
{
    /* 0.4.4.2 (Carlos: en el aparato el Saturno y sus colores rompían con la estética azul y negra): todos en los tonos
     * del firmware (el de ahora en el acento, los que vienen en el apagado, los visitados casi fundidos), y formas
     * sencillas y gruesas que se distinguen por la silueta en la pantalla pequeña */
    const uint16_t c = estado == 1 ? K_ACC : estado ? K_DIM : mix(K_BG, K_DIM, 7);
    const uint16_t osc = mix(K_BG, c, 7);
    switch (tipo % SEC_N) {
    case SEC_INICIO:                            /* la estrella: un rombo y cuatro rayos */
        cv_disc(x, y, 2, c);
        cv_rect(x - 6, y, 13, 1, c);
        cv_rect(x, y - 6, 1, 13, c);
        break;
    case SEC_ESTROFA:                           /* un planeta: el disco, con su lado de sombra */
        cv_disc(x, y, 4, c);
        cv_disc(x + 2, y + 1, 2, osc);
        break;
    case SEC_ESTRIBILLO: {                      /* el del anillo: un disco y una elipse ancha alrededor; la mitad de
                                                 * delante pasa por encima, separada por una raya de fondo */
        int i, pasada;
        for (pasada = 0; pasada < 2; pasada++) {
            if (pasada == 1)
                cv_disc(x, y, 4, c);
            for (i = 0; i < 48; i++) {
                const float t = (float)i * (FM_TWO_PI / 48.0f);
                const int32_t ex = x + (int32_t)(9.0f * fm_cosf(t) + (fm_cosf(t) >= 0.0f ? 0.5f : -0.5f)),
                              ey = y + (int32_t)(2.6f * fm_sinf(t) + (fm_sinf(t) >= 0.0f ? 0.5f : -0.5f));
                if ((fm_sinf(t) > 0.0f) != (pasada == 1))
                    continue;
                if (pasada == 1 && ex > x - 5 && ex < x + 5)
                    cv_pset(ex, ey - 1, K_BG);
                cv_pset(ex, ey, c);
            }
        }
        break;
    }
    case SEC_PUENTE:                            /* la luna: un disco hueco, un aro grueso */
        cv_disc(x, y, 5, c);
        cv_disc(x, y, 3, K_BG);
        break;
    default:                                    /* el final: un disco pequeño y su halo */
        anillo(x, y, 6, c);
        cv_disc(x, y, 2, c);
        break;
    }
    if (estado == 1)                            /* el de ahora, un poco más grande: un brillo debajo */
        cv_rect(x - 3, y + 8, 7, 1, mix(K_BG, K_ACC, 9));
}

static void draw_ruta(const esc_cancion *c)    /* la forma: planetas en línea y la nave */
{
    int s, n = c->nsec, ahora = seccion_ahora(c);
    int32_t x0 = 16, paso = n > 1 ? (240 - 2 * x0) / (n - 1) : 0;
    const int32_t y = RUTA_Y + 4;
    for (s = 0; s < n; s++) {
        int32_t x = x0 + s * paso;
        if (s + 1 < n) {                        /* el tramo hasta el siguiente: hecho, o por hacer */
            int32_t k;
            if (s < ahora)
                cv_rect(x + 12, y, paso - 24, 1, K_DIM);
            else
                for (k = x + 13; k < x + paso - 12; k += 4)
                    cv_pset(k, y, K_LINE);
        }
        draw_astro(x, y, c->sec[s].tipo, s < ahora ? 0 : s == ahora ? 1 : 2);
    }
    if (en_playing && n > 1 && ahora + 1 < n) {  /* la nave, entre el planeta de ahora y el siguiente */
        const int ini = c->sec[ahora].ini, fin = c->sec[ahora + 1].ini;
        float f = fin > ini ? (float)(en_song_pos - ini) / (float)(fin - ini) : 0.0f;
        int32_t x = x0 + ahora * paso + 13 + (int32_t)(fm_clampf(f, 0.0f, 1.0f) * (float)(paso - 26)), j;
        for (j = 0; j < 4; j++)                 /* un triángulo hacia la derecha, con su estela */
            cv_rect(x + j, y - 3 + j, 1, 7 - 2 * j, K_TEXT);
        cv_rect(x - 4, y, 3, 1, mix(K_BG, K_ACC, 8));
    }
}

static void draw_carta(void)
{
    int i;
    uint32_t ms = plat_ms();
    circulo((float)CR, K_LINE, 16u, 0);         /* la órbita de las notas, y una más fuera, punteada */
    circulo((float)CR + 8.0f, K_LINE, 12u, 1);
    for (i = 0; i < 12; i++) {                  /* las doce, como un reloj */
        float x, y;
        polar_f((float)i / 12.0f, (float)CR, &x, &y);
        cv_rect((int32_t)x, (int32_t)y, 1, 1, K_DIM);
    }
    {                                           /* la constelación del acorde */
        float px[EN_NPAD], py[EN_NPAD];
        const int g = 8 + q16(en_pad_level) / 2;
        for (i = 0; i < EN_NPAD; i++)
            polar_f(vj.ang[i], (float)CR, &px[i], &py[i]);
        for (i = 0; i < EN_NPAD; i++) {
            int j = (i + 1) % EN_NPAD;
            cv_line((int32_t)px[i], (int32_t)py[i], (int32_t)px[j], (int32_t)py[j], mix(K_BG, K_PAD, 7));
        }
        for (i = 0; i < EN_NPAD; i++) {
            float lx, ly;
            int k, ya = 0;
            for (k = 0; k < i; k++)             /* una nota repetida, un solo nombre */
                ya |= fm_fabsf(vj.ang[k] - vj.ang[i]) < 0.02f;
            disc(px[i], py[i], 3.0f, mix(K_PAD_T, K_PAD, g));
            if (ya)
                continue;
            polar_f(vj.ang[i], (float)CR + 11.0f, &lx, &ly);   /* 0.4.6.3: 13 -> 11 */
            {
                char t[6];
                caps(t, ES_NOTA[(int)(vj.ang[i] * 12.0f + 0.5f) % 12], sizeof t);
                text_c((int32_t)lx, (int32_t)ly - 7, &FONT_XS, t, K_DIM);
            }
        }
    }
    {                                           /* el anillo del bajo y el nombre del acorde */
        const float lat = en_bass_level > 0.02f ? fm_maxf(1.0f - (float)(ms - vj.bajo_t) * (1.0f / 500.0f), 0.0f) : 0.0f;
        const uint16_t c = mix(K_BASS_T, K_BASS, 6 + q16(en_bass_level) / 3 + (int)(lat * 6.0f));
        char nm[16];
        circulo(17.0f + 1.5f * lat, c, 16u, 0);
        circulo(16.0f + 1.5f * lat, c, 10u, 0);
        acorde_es(nm);
        if (text_w(&FONT_B, nm) <= 30)
            text_c(CX, CY - 10, &FONT_B, nm, en_frozen ? K_FROST : K_TEXT);
        else
            text_c(CX, CY - 7, &FONT_XS, nm, en_frozen ? K_FROST : K_TEXT);
    }
    for (i = 2; i >= 0; i--)                    /* la estela del cometa */
        if (vj.cola_g[i] > 0.0f) {
            float x, y;
            polar_f(vj.cola[i], (float)CR, &x, &y);
            disc(x, y, 1.6f, mix(K_BG, K_BELL, (int)(vj.cola_g[i] * (12 - 3 * i))));
        }
    if (en_mel_env > 0.05f) {                   /* y el cometa */
        float x, y, x1, y1;
        polar_f(vueltas_pc(en_mel_pitch), (float)CR, &x, &y);
        if (vj.cola_g[0] > 0.0f) {
            polar_f(vj.cola[0], (float)CR, &x1, &y1);
            cv_line((int32_t)x1, (int32_t)y1, (int32_t)x, (int32_t)y, mix(K_BG, K_BELL, (int)(vj.cola_g[0] * 7.0f)));
        }
        disc(x, y, 5.0f, mix(K_BG, K_BELL, (int)(en_mel_env * 5.0f)));
        disc(x, y, 2.8f, mix(K_BELL_T, K_BELL, q16(en_mel_env)));
    }
}

static void draw_viaje(void)
{
    const esc_cancion *c = &est_buf[est_cur];
    char t[24];
    draw_estrellas();
    draw_carta();
    {                                           /* arriba: Etéreo o Pulso y el tempo; la sección */
        const int ex = ESC_PERFIL_ESTX(c->perfil);
        int32_t x = cv_text(6, 0, &FONT_XS, ESC_NOMBRE_ESTX[ex], estx_color(ex));
        if (en_ext) {
            t[0] = 'E', t[1] = 'X', t[2] = 'T', t[3] = 0;
        } else
            itoa_u((uint32_t)proj.par[P_TEMPO], t);
        x = cv_text(x + 6, 0, &FONT_XS, t, en_playing ? K_TEXT : K_DIM);
        if (c->metro == METRO_68 || c->metro == METRO_34)   /* 0.3.9.1: el compás (0.4.5: Carlos lo deja, "lo veo util") */
            x = cv_text(x + 6, 0, &FONT_XS, c->doce ? "12/8" : c->metro == METRO_68 ? "6/8" : "3/4", K_ACC);
        if (EN_MEDIDORES && (c->arr.ciclo[0] || c->arr.ciclo[1] || c->arr.ciclo[2]))   /* 0.3.10: la polimetría */
            x = cv_text(x + 6, 0, &FONT_XS, "POLI", K_ACC);
        if (c->suite_n) {                       /* 0.4.2: la suite, el movimiento */
            char u[12] = "SUITE 1/3";
            u[6] = (char)('1' + c->suite_mov % 9);
            u[8] = (char)('0' + c->suite_n % 10);
            x = cv_text(x + 6, 0, &FONT_XS, u, K_ACC);
        }
        /* 0.3.0: las novedades del v2 que lleva: la forma nueva y el tema que vuelve */
        if (c->forma == FORMA_ARCO || c->forma == FORMA_CRECE)
            x = cv_text(x + 6, 0, &FONT_XS, c->forma == FORMA_ARCO ? "ARCO" : "CRECE", K_DIM);
        if (c->tema)
            x = cv_text(x + 6, 0, &FONT_XS, "TEMA", K_DIM);
        if (c->modula)                          /* 0.3.4: la modulación de la fase 2 */
            cv_text(x + 6, 0, &FONT_XS, "MOD", K_DIM);
    }
    if (en_frozen)
        cv_text(234 - text_w(&FONT_XS, "CONGELADO"), 0, &FONT_XS, "CONGELADO", K_FROST);
    else if (c->nsec) {
        static const char *const SEC[SEC_N] = {"INICIO", "ESTROFA", "ESTRIBILLO", "PUENTE", "FINAL"};
        int s = seccion_ahora(c), k, n = 0, tipo = c->sec[s].tipo % SEC_N;
        char *p = t;
        const char *a = SEC[tipo];
        for (k = 0; k <= s; k++)
            n += c->sec[k].tipo == c->sec[s].tipo;
        while (*a)
            *p++ = *a++;
        if (tipo == SEC_ESTROFA || tipo == SEC_ESTRIBILLO) {
            *p++ = ' ';
            itoa_u((uint32_t)n, p);
        } else
            *p = 0;
        /* 0.4.6.2 (Carlos: arriba chocaba con el estilo, el compás y la suite): encima de la ruta, a la derecha */
        cv_text(236 - text_w(&FONT_XS, t), RUTA_Y - 20, &FONT_XS, t, K_ACC);
    }
    if (c->nsec)
        draw_ruta(c);
}


/* ESTELA 0.2.7 (DISENO.md §11.1.3): el Salto entre canciones. En los últimos 16 s de la canción (sin salir del final)
 * las estrellas salen del centro cada vez más deprisa y más estiradas: "RUMBO A LA SIGUIENTE", la semilla y la
 * tonalidad de la que viene, y una barra con lo que falta. Al llegar, 3 s en que se frenan, con la semilla nueva.
 * Ocupa la banda del Viaje (y de las páginas que lo muestran); las demás páginas siguen igual. */
#define NSALTO 96
static int salto_fase(float *f)                 /* 0 nada, 1 saliendo, 2 llegando; f de 0 a 1: la velocidad */
{
    const esc_cancion *c = &est_buf[est_cur];
    int bpm = c->bpm ? c->bpm : proj.par[P_TEMPO], ini, pos = en_song_pos, lleg = bpm / 5;   /* 3 s en semicorcheas */
    if (!en_playing || en_frozen || !c->nsec || c->total <= 0)
        return 0;
    ini = c->total - bpm * 16 / 15;             /* 16 s */
    if (ini < c->sec[c->nsec - 1].ini)
        ini = c->sec[c->nsec - 1].ini;
    if (pos >= ini && c->total > ini) {
        *f = fm_clampf((float)(pos - ini) / (float)(c->total - ini), 0.0f, 1.0f);
        return 1;
    }
    if (est_n && pos < lleg && lleg > 0) {
        *f = 1.0f - (float)pos / (float)lleg;
        return 2;
    }
    return 0;
}

static void ton_de(const esc_cancion *c, char *t) /* "La frigio", la de una canción */
{
    const char *a = ES_NOTA[c->tonica_pc % 12], *b = ES_MODO[c->modo % 6];
    while (*a)
        *t++ = *a++;
    *t++ = ' ';
    while (*b)
        *t++ = *b++;
    *t = 0;
}

static void draw_salto(int fase, float f)
{
    static const uint16_t C[4] = {K_STAR2, K_STAR1, K_ACC, K_PAD};
    static float viaje;                         /* el camino recorrido: la velocidad cambia, las estrellas no saltan */
    static uint32_t t0;
    const int32_t cx = 120, cy = 54;
    const esc_cancion *n = fase == 1 ? &est_buf[est_cur ^ 1] : &est_buf[est_cur];
    uint32_t ms = plat_ms(), sem = fase == 1 ? est_semilla_sig : est_semilla;
    float dt = (float)(ms - t0) * 0.001f, v = 0.06f + 0.9f * f * f, larg = 0.05f + 0.55f * f;
    est_rng r;
    char t[40], *p = t;
    int i;
    static const char HX[16] = {'0', '1', '2', '3', '4', '5', '6', '7', '8', '9', 'A', 'B', 'C', 'D', 'E', 'F'};
    t0 = ms;
    if (dt > 0.25f)
        dt = 0.25f;
    viaje += v * dt;
    if (viaje > 1000.0f)
        viaje -= 1000.0f;
    est_rng_init(&r, est_semilla, 9u);
    for (i = 0; i < NSALTO; i++) {
        float a = est_frand(&r) * 6.2831853f, ph = est_frand(&r), sp = 0.6f + 0.8f * est_frand(&r), q, rd, l, sn, cs;
        uint16_t c = C[est_irand(&r, 4)];
        q = ph + viaje * sp;
        q -= fm_floorf(q);
        rd = 4.0f + q * q * 150.0f;             /* acelera hacia fuera */
        l = 1.0f + rd * larg;
        sn = fm_sinf(a);
        cs = fm_cosf(a);
        c = mix(K_BG, c, 3 + (int)(q * 13.0f));
        if (sn > 0.05f) {                       /* por debajo, solo hasta las letras */
            float rmax = (float)(88 - cy) / sn;
            if (rd - l >= rmax)
                continue;
            if (rd > rmax)
                rd = rmax;
        }
        cv_line(cx + (int32_t)(cs * (rd - l)), cy + (int32_t)(sn * (rd - l)), cx + (int32_t)(cs * rd), cy + (int32_t)(sn * rd), c);
    }
    cv_disc(cx, cy, 3 + (int32_t)(3.0f * f), K_TEXT);
    text_c(120, 98, &FONT_S, fase == 1 ? "RUMBO A LA SIGUIENTE" : "LLEGADA", K_TEXT);
    {
        const char *a = "SEMILLA ";
        while (*a)
            *p++ = *a++;
        for (i = 0; i < 8; i++)
            *p++ = HX[sem >> (28 - 4 * i) & 15u];
        *p++ = ' ', *p++ = ' ', *p++ = '-', *p++ = ' ', *p++ = ' ';
        ton_de(n, p);
    }
    text_c(120, 116, &FONT_XS, t, K_DIM);
    if (fase == 1) {                            /* lo que falta */
        cv_rect(40, 135, 160, 4, K_LINE);
        cv_rect(41, 136, (int32_t)(158.0f * f), 2, K_ACC);
    }
}

/* ESTELA 0.2.8 (DISENO.md §11.1.3): el Registro, un catálogo de estrellas. Cada favorito: una estrella violeta si es
 * Etéreo, roja si es Pulso; su semilla, su tonalidad y lo que dura. La fila elegida en una cápsula cian; la que suena,
 * con una marca. La primera fila, "+ semilla nueva". Seis filas a la vista. */
#define REG_FILA 24
static void draw_registro(void)
{
    int n = proj.nfav + 1, prim = 0, i;
    draw_estrellas();
    if (ui.reg_sel > 3)
        prim = ui.reg_sel - 3;
    if (prim > n - 6)
        prim = n - 6;
    if (prim < 0)
        prim = 0;
    for (i = prim; i < n && i < prim + 6; i++) {
        int32_t y = (int32_t)(i - prim) * REG_FILA + 1;
        int sel = i == ui.reg_sel;
        char t[24];
        if (sel) {
            cv_round(3, y, 234, REG_FILA - 2, 6, K_ACC);
            cv_round(4, y + 1, 232, REG_FILA - 4, 5, mix(K_BG, K_ACC, 4));
        }
        if (i == 0) {
            text_c(14, y + 3, &FONT_B, "+", K_ACC);
            cv_text(28, y + 4, sel ? &FONT_B : &FONT_S, "semilla nueva", K_TEXT);
            continue;
        }
        {
            const fav_t *f = &proj.fav[i - 1];
            uint16_t c = estx_color(ESC_PERFIL_ESTX(f->estilo));   /* 0.3.0: el perfil */
            int32_t cy = y + (REG_FILA - 2) / 2;
            cv_rect(10, cy, 9, 1, mix(K_BG, c, 6));      /* una estrella en cruz */
            cv_rect(14, cy - 4, 1, 9, mix(K_BG, c, 6));
            cv_disc(14, cy, 2, c);
            if (fav_es(f))                       /* la que suena */
                cv_rect(0, cy - 3, 2, 7, en_playing ? K_ACC : K_DIM);
            if (sel && ui.nom_edit) {            /* ESTELA 0.2.16: escribiendo su nombre, con el cursor */
                int32_t x = 26;
                int k;
                for (k = 0; k < FAV_NOMBRE; k++) {
                    char ch[2] = {ui.nom[k], 0};
                    const int32_t w = text_w(&FONT_S, "M");
                    if (k == ui.nom_pos)
                        cv_rect(x, y + 17, w - 1, 2, K_ACC);
                    else if (ch[0] == ' ')
                        cv_rect(x + 1, y + 17, w - 3, 1, K_DIM);
                    if (ch[0] != ' ')
                        cv_text(x + (w - text_w(&FONT_S, ch)) / 2, y + 4, &FONT_S, ch, K_TEXT);
                    x += w;
                }
            } else if (f->nombre[0])             /* 0.2.16: con nombre, el nombre; si no, la semilla */
                cv_text(26, y + 4, sel ? &FONT_B : &FONT_S, f->nombre, sel ? K_TEXT : K_DIM);
            else {
                hex8(f->semilla, t);
                cv_text(26, y + 4, sel ? &FONT_B : &FONT_S, t, sel ? K_TEXT : K_DIM);
            }
            {
                char *p = t;
                const char *a = ES_NOTA[f->tonica_pc % 12], *b = ES_MODO[f->modo % 6];
                while (*a)
                    *p++ = *a++;
                *p++ = ' ';
                while (*b)
                    *p++ = *b++;
                *p = 0;
            }
            cv_text(118, y + 6, &FONT_XS, t, sel ? K_TEXT : K_DIM);
            if (f->rsv[0] & 1u) {                /* 0.4.2: una suite */
                t[0] = 'S', t[1] = 'U', t[2] = 'I', t[3] = 'T', t[4] = 'E', t[5] = 0;
            } else {
                uint32_t m = f->dur_s / 60u, sg = f->dur_s % 60u;
                char *p;
                itoa_u(m, t);
                p = t;
                while (*p)
                    p++;
                *p++ = ':';
                *p++ = (char)('0' + sg / 10u);
                *p++ = (char)('0' + sg % 10u);
                *p = 0;
            }
            cv_text(230 - text_w(&FONT_XS, t), y + 6, &FONT_XS, t, sel ? K_TEXT : K_DIM);
        }
    }
    if (n == 1)
        text_c(120, 2 * REG_FILA + 8, &FONT_XS, "manten SAVE para guardar la que suena", K_DIM);
}


/* ESTELA 0.2.3 (DISENO.md §11.1.3): las páginas Capas (ENV) y Arpegio (ARP), sobre el mismo fondo de estrellas */
#define K_ARP RGB(64, 206, 230)          /* arpegio cian */
#define K_SEQ RGB(80, 224, 140)          /* secuencia grave verde aurora */
#define K_RUI RGB(140, 142, 156)         /* ruido gris polvo */
#define K_COS RGB(236, 92, 204)          /* cósmicos magenta */
static const uint16_t CAPA_COLOR[CAPA_N] = {K_PAD, K_BELL, K_BASS, K_ARP, K_SEQ, K_RUI, K_COS, K_PULSE};
static const char *const CAPA_CORTO[CAPA_N + 1] = {"PAD", "MEL", "BAJ", "ARP", "SEQ", "RUI", "COS", "PER", "TEC"};
#define K_TEC K_TEXT                     /* 0.4.8: el teclado (el que toca: blanco) */

static int capa_en_cancion(const esc_cancion *c, int k)
{
    int s;
    for (s = 0; s < c->nsec; s++)
        if (c->arr.desde[s][k] >= 0)
            return 1;
    return 0;
}

static int capa_entra(const esc_cancion *c, int k, int dentro)   /* en cuántos compases entra (1..), 0 si no pronto */
{
    int t = en_song_pos, b;
    if (esc_capa_activa(c, k, t))
        return 0;
    for (b = 1; b <= dentro; b++) {
        int u = (t / ESC_CB(c) + b) * ESC_CB(c);
        if (esc_capa_activa(c, k, u))
            return b;
    }
    return 0;
}

static void estrella(int32_t x, int32_t y, uint16_t c)   /* una estrella en cruz */
{
    cv_rect(x - 2, y, 5, 1, mix(K_BG, c, 9));
    cv_rect(x, y - 2, 1, 5, mix(K_BG, c, 9));
    cv_rect(x - 1, y, 3, 1, c);
    cv_rect(x, y - 1, 1, 3, c);
}

#define CAPA_Y0 20                              /* la barra: de aquí... */
#define CAPA_SEG 22                             /* ...22 segmentos de 4 px (3 + 1) */
static void draw_capas(void)
{
    const esc_cancion *c = &est_buf[est_cur];
    int k, pronto = 0, pk = -1;
    const int sel = MIX_CAPA[ui.mix_sel % MIX_N], vol_reciente = plat_ms() - ui.vol_t < 2500u;
    draw_estrellas();
    for (k = 0; k <= CAPA_N; k++) {             /* 0.4.8: y la novena, el teclado (siempre en la canción; suena si tocas) */
        const int tec = k == CAPA_N;
        const int32_t x = 6 + k * 26, w = 14, cx = x + w / 2;
        const int tu = k == CAPA_MEL && en_tu;  /* 0.4.9: con "Tu", la barra MEL es lo que tocas */
        const int en = tec || tu || capa_en_cancion(c, k),
                  ahora = tec || tu ? en_tk_n > 0 : en && esc_capa_activa(c, k, en_song_pos);
        const int nivel = (int)(fm_clampf(tec ? en_tk_nivel : en_capa[k], 0.0f, 1.0f) * (float)CAPA_SEG + 0.5f);
        const int ent = en && !tec && !tu ? capa_entra(c, k, 8) : 0;
        int s;
        uint16_t col = tec ? K_TEC : CAPA_COLOR[k];
        if (ahora)                              /* encima: suena (estrella) o va a entrar (anillo) */
            estrella(cx, CAPA_Y0 - 9, col);
        else if (ent) {
            cv_disc(cx, CAPA_Y0 - 9, 4, col);
            cv_disc(cx, CAPA_Y0 - 9, 3, K_BG);
            if (!pronto || ent < pronto)
                pronto = ent, pk = k;
        }
        cv_round(x, CAPA_Y0 - 2, w, CAPA_SEG * 4 + 3, 3, en ? K_LINE : K_BG);
        cv_round(x + 1, CAPA_Y0 - 1, w - 2, CAPA_SEG * 4 + 1, 2, K_BG);
        for (s = 0; s < CAPA_SEG; s++) {        /* de abajo arriba */
            const int32_t y = CAPA_Y0 + (CAPA_SEG - 1 - s) * 4;
            if (!en)
                cv_rect(x + 4, y + 1, w - 8, 1, K_LINE);   /* no está en esta canción: rayas */
            else if (s < nivel)
                cv_rect(x + 3, y, w - 6, 3, mix(col, K_TEXT, s * 5 / CAPA_SEG));
            else
                cv_rect(x + 3, y, w - 6, 3, mix(K_BG, col, 2));
        }
        if (k == sel) {                         /* ESTELA 0.2.14.1: la elegida con SELECT: un marco, y su volumen */
            int m;                              /* como una muesca a la derecha de la barra (0 abajo, 100 arriba) */
            const int32_t vy = CAPA_Y0 + CAPA_SEG * 4 - 1 - (int32_t)proj.par[MIX_PAR[ui.mix_sel % MIX_N]] * (CAPA_SEG * 4 - 2) / 100;
            for (m = 0; m < 2; m++) {
                cv_rect(x - 4 + m, CAPA_Y0 - 4 + m, 1, CAPA_SEG * 4 + 7 - 2 * m, K_TEXT);   /* 0.4.8: 9 barras: */
                cv_rect(x + w + 3 - m, CAPA_Y0 - 4 + m, 1, CAPA_SEG * 4 + 7 - 2 * m, K_TEXT);   /* más juntas, el marco sobre la barra */
            }
            cv_rect(x + w - 1, vy - 1, 5, 3, K_TEXT);
        }
        text_c(cx, CAPA_Y0 + CAPA_SEG * 4 + 3, &FONT_XS, tu ? "TU" : CAPA_CORTO[k], en ? col : K_LINE);
    }
    if (vol_reciente || pk < 0) {               /* 0.2.14.1: el volumen de la elegida (o siempre, si nada va a entrar) */
        char t[32], *p = t, v[8];
        const char *a = MIX_NOMBRE[ui.mix_sel % MIX_N];
        while (*a)
            *p++ = *a++;
        *p++ = ' ';
        itoa_u((uint32_t)proj.par[MIX_PAR[ui.mix_sel % MIX_N]], v);
        a = v;
        while (*a)
            *p++ = *a++;
        *p = 0;
        text_c(120, 128, &FONT_XS, t, vol_reciente ? K_TEXT : K_DIM);
    } else if (pk >= 0) {                              /* la próxima en entrar */
        char t[32] = "+ ", *p = t + 2;
        const char *a = CAPA_CORTO[pk];
        while (*a)
            *p++ = *a++;
        *p++ = ' ', *p++ = 'e', *p++ = 'n', *p++ = ' ';
        itoa_u((uint32_t)pronto, p);
        while (*p)
            p++;
        a = pronto == 1 ? " compas" : " compases";
        while (*a)
            *p++ = *a++;
        *p = 0;
        text_c(120, 128, &FONT_XS, t, CAPA_COLOR[pk]);
    }
}

static const char *const ARP_CORTO[ARP_N] = {"sin arpegio", "acido", "puerta", "rodante", "eco"};
static const esc_patron *arp_patron(const esc_cancion *c)   /* el del arpegio que toca ahora (el estribillo cambia) */
{
    const int s = c->nsec ? seccion_ahora(c) : 0;
    return &c->arr.arp[c->nsec && c->sec[s].tipo == SEC_ESTRIBILLO];
}

#define RD_CX 120
#define RD_CY 62
static int rd_n = ESC_PASOS;                    /* 0.3.9: los pasos del radar: los del compás (16, o 12 en 3/4) */
static void radar_anillo(const esc_patron *pt, float r, uint16_t col, int activo, int paso)
{
    int i;
    circulo(r, K_LINE, activo ? 14u : 7u, 0);
    if (pt->estilo == ARP_NO)
        return;
    for (i = 0; i < rd_n; i++) {
        const esc_paso *ps = &pt->p[i];
        float x, y, a = (float)i / (float)rd_n, rr = r + (ps->oct > 0 ? 6.0f : ps->oct < 0 ? -6.0f : 0.0f);
        float px = (float)RD_CX + fm_sinf(a * FM_TWO_PI) * rr, py = (float)RD_CY - fm_cosf(a * FM_TWO_PI) * rr;
        uint16_t c = activo ? col : mix(K_BG, col, 6);
        (void)x, (void)y;
        if (!ps->on) {
            cv_pset((int32_t)px, (int32_t)py, K_LINE);
            continue;
        }
        if (ps->slide) {                        /* ligada: un arco hasta la siguiente */
            int j;
            for (j = 1; j < 6; j++) {
                float b = (a + (float)j / (6.0f * rd_n)) * FM_TWO_PI;
                px_blend(RD_CX + (int32_t)(fm_sinf(b) * (r + 4.0f)), RD_CY - (int32_t)(fm_cosf(b) * (r + 4.0f)), c, 10u);
            }
        }
        if (activo && i == paso && en_playing)
            disc(px, py, ps->acento ? 4.0f : 3.0f, K_TEXT);
        else
            disc(px, py, ps->acento ? 3.2f : 2.2f, c);
    }
}

static void draw_radar(void)
{
    const esc_cancion *c = &est_buf[est_cur];
    const esc_patron *ap = arp_patron(c), *sq = &c->arr.seq;
    const int paso = ((en_song_pos % ESC_CB(c)) + ESC_CB(c)) % ESC_CB(c);
    const int a_on = ap->estilo != ARP_NO && esc_capa_activa(c, CAPA_ARP, en_song_pos);
    const int s_on = sq->estilo != ARP_NO && esc_capa_activa(c, CAPA_SEQ, en_song_pos);
    int i;
    rd_n = ESC_CB(c) ? ESC_CB(c) : ESC_PASOS;
    draw_estrellas();
    if (en_playing) {                           /* el barrido, con su estela */
        for (i = 0; i < 6; i++) {
            float a = ((float)paso - (float)i * 0.25f) / (float)rd_n * FM_TWO_PI;
            cv_line(RD_CX + (int32_t)(fm_sinf(a) * 16.0f), RD_CY - (int32_t)(fm_cosf(a) * 16.0f),
                    RD_CX + (int32_t)(fm_sinf(a) * 54.0f), RD_CY - (int32_t)(fm_cosf(a) * 54.0f),
                    mix(K_BG, K_ARP, 7 - i));
        }
    }
    for (i = 0; i < ARPV_N; i++) {   /* ESTELA 0.4.4 (Carlos: mejorar los volúmenes grave/medio/alto): cada voz con su
                                      * barra de nivel; la elegida con SELECT, clara y con su marca; la que no toca en
                                      * esta canción, apagada */
        const esc_arreglo *arr = &c->arr;
        const int sel = i == ui.arp_sel, v = proj.par[ARPV_PAR[i]] < 0 ? 0 : proj.par[ARPV_PAR[i]] > 100 ? 100 : proj.par[ARPV_PAR[i]];
        const int toca = ap->estilo != ARP_NO && (i == 1 || (i == 0 ? arr->contra_en != CONTRA_NO : arr->alto_en));
        const int32_t y = 2 + i * 18, bw = 56, lleno = (bw * v + 50) / 100;
        const uint16_t cb = toca ? K_ARP : K_DIM;
        char n[8];
        cv_rect(0, y, 6 + bw + 2, 17, K_BG);   /* sin estrellas detrás */
        if (sel)
            cv_rect(1, y + 1, 2, 15, K_ACC);
        cv_text(6, y, &FONT_XS, ARPV_NOMBRE[i], sel ? K_TEXT : K_DIM);
        itoa_u((uint32_t)v, n);
        cv_text(6 + bw - text_w(&FONT_XS, n), y, &FONT_XS, n, sel ? K_TEXT : K_DIM);
        cv_rect(6, y + 13, bw, 3, K_LINE);       /* la barra: el fondo y lo lleno */
        if (lleno)
            cv_rect(6, y + 13, lleno, 3, sel ? cb : mix(K_BG, cb, 9));
    }
    radar_anillo(ap, 48.0f, K_ARP, a_on, paso);
    radar_anillo(sq, 30.0f, K_SEQ, s_on, paso);
    circulo(14.0f, K_LINE, 12u, 0);
    {                                           /* en el centro: el acorde y los tonos que usa el arpegio */
        static const char *const TONO[4] = {"R", "3", "5", "8"};
        char t[16], nm[16];
        int u = 0, k;
        for (i = 0; i < rd_n; i++)
            if (ap->p[i].on)
                u |= 1 << (ap->p[i].tono & 3);
        t[0] = 0;
        for (k = 0, i = 0; k < 4; k++)
            if (u >> k & 1) {
                if (i)
                    t[i++] = ' ';
                t[i++] = TONO[k][0];
                t[i] = 0;
            }
        if (i)
            text_c(RD_CX, RD_CY - 14, &FONT_XS, t, K_DIM);
        acorde_es(nm);
        text_c(RD_CX, RD_CY - 4, &FONT_XS, nm, en_frozen ? K_FROST : K_TEXT);
    }
    {   /* 0.2.28: con la manera de tocar, el timbre (el del arpegio elegido con SELECT, si toca en esta canción; el de
         * la secuencia, y 15/16 si se desfasa) */
        static const char *const TB[6] = {"sierra", "berlin", "burbuja", "pulso", "organo", "metal"};
        static const uint8_t VOZ[ARPV_N] = {2, 0, 3};   /* grave (el contra), medio, alto */
        const esc_arreglo *arr = &c->arr;
        const int sel = ui.arp_sel % ARPV_N,
                  toca = ap->estilo != ARP_NO && (sel == 1 || (sel == 0 ? arr->contra_en != CONTRA_NO : arr->alto_en));
        char t[32], *p = t;
        const char *a = ARP_CORTO[ap->estilo % ARP_N];
        int32_t x = cv_text(6, 128, &FONT_XS, "ARP", ap->estilo != ARP_NO ? K_ARP : K_LINE);
        while (*a)
            *p++ = *a++;
        if (toca) {
            *p++ = ' ';
            for (a = TB[en_ar_tb[VOZ[sel]] % 6u]; *a;)
                *p++ = *a++;
        }
        *p = 0;
        cv_text(x + 4, 128, &FONT_XS, t, K_DIM);
        p = t;
        a = ARP_CORTO[sq->estilo % ARP_N];
        while (*a)
            *p++ = *a++;
        if (sq->estilo != ARP_NO) {
            *p++ = ' ';
            for (a = TB[en_ar_tb[1] % 6u]; *a;)
                *p++ = *a++;
            if (arr->seq15)
                for (a = " 15/16"; *a;)
                    *p++ = *a++;
        }
        *p = 0;
        x = 234 - text_w(&FONT_XS, t);
        cv_text(x, 128, &FONT_XS, t, K_DIM);
        cv_text(x - 4 - text_w(&FONT_XS, "SEQ"), 128, &FONT_XS, "SEQ", sq->estilo != ARP_NO ? K_SEQ : K_LINE);
    }
}


/* ESTELA 0.2.4 (DISENO.md §11.1.3): la Atmósfera (FX). El horizonte curvo de un planeta abajo y, encima, una aurora
 * que se mueve con el ruido: su altura es la bruma, el viento, las olas y el barrido; su color va del verde al
 * magenta con el brillo del viento. Cada cósmico se dibuja mientras suena (el láser, una estela que cae; los
 * meteoritos, rayas cortas; la sonda, un punto que sube; el gorjeo, una estrella que parpadea), con su nombre. */
#define K_AUR0 RGB(70, 220, 140)                 /* la aurora: verde... */
#define K_AUR1 RGB(236, 92, 204)                 /* ...a magenta */
static int32_t horizonte(int32_t x)             /* la curva del planeta: más alta en el centro */
{
    const int32_t d = x - 120;
    return 112 + d * d / 1600;
}

static const char *const CZ_NOMBRE[11] = {"", "BURBUJAS", "ANILLO", "NEBULOSA", "SONDA", "DERIVA", "ONDA CORTA", "FILTRO", "VOCES", "PLANEO", "ARMONICOS"};   /* 0.3.5; 0.3.7 */

static void atm_detalle(char *t)                /* la cabecera: lo que suena ("olas + laser") */
{
    /* 0.2.29: con los lechos y los golpes de la canción (siseo, respiración, aspirado, estruendo) y la fase lenta */
    const char *const N[4] = {"bruma", (en_sp_var & 1u) ? "cinta" : "viento", (en_sp_var & 2u) ? "respira" : "olas",
                              (en_sp_var & 8u) ? "estruendo" : (en_sp_var & 4u) ? "aspirado" : "barrido"};
    static const char *const CZ[11] = {"", "burbujas", "anillo", "nebulosa", "sonda", "deriva", "onda corta", "filtro", "voces", "planeo", "armonicos"};
    const char *a[4];
    int n = 0, i, best = -1;
    float m = 0.05f;
    for (i = 1; i < 4; i++)                     /* el ruido que más suena (la bruma, solo si no hay otro) */
        if (en_atm[i] > m)
            m = en_atm[i], best = i;
    if (best < 0 && en_atm[0] > 0.05f)
        best = 0;
    if (best >= 0)
        a[n++] = N[best];
    if (en_cz_tipo && en_cz_tipo < 11)
        a[n++] = CZ[en_cz_tipo];
    if (en_fase_lenta && n < 2)
        a[n++] = "fase";
    if (!n)
        a[n++] = "calma";
    for (i = 0; i < n; i++) {
        const char *s = a[i];
        if (i)
            *t++ = ' ', *t++ = '+', *t++ = ' ';
        while (*s)
            *t++ = *s++;
    }
    *t = 0;
}

static void draw_atmosfera(void)
{
    const float s = (float)plat_ms() * 0.001f;
    const float alto = 6.0f + 18.0f * en_atm[0] + 34.0f * en_atm[1] + 44.0f * en_atm[2] + 30.0f * en_atm[3];
    const int tinte = (int)(fm_clampf(en_atm[4] * 1.3f + 0.15f * en_atm[3], 0.0f, 1.0f) * 16.0f);
    int32_t x, y;
    draw_estrellas();
    for (x = 0; x < 240; x += 2) {              /* la aurora, en columnas de 2 px */
        const float fx = (float)x * (1.0f / 240.0f);
        float h = alto * (0.55f + 0.25f * fm_sinf(fx * 9.0f + s * 0.7f) + 0.2f * fm_sinf(fx * 23.0f - s * 1.3f));
        const int32_t y0 = horizonte(x), hh = (int32_t)(h * (en_playing ? 1.0f : 0.3f));
        const uint16_t c = mix(K_AUR0, K_AUR1, tinte * (6 + (int)(fx * 10.0f)) / 16);
        for (y = 0; y < hh && y0 - y >= 0; y++) {
            const uint32_t a = (uint32_t)(12 * (hh - y) / (hh + 1));   /* más fuerte abajo */
            px_blend(x, y0 - y, c, a);
            px_blend(x + 1, y0 - y, c, a);
        }
    }
    for (x = 0; x < 240; x++) {                 /* el planeta: su borde y su noche */
        const int32_t y0 = horizonte(x);
        cv_pset(x, y0, mix(K_BG, K_DIM, 7));
        if (y0 + 1 < MAIN_H)
            cv_rect(x, y0 + 1, 1, MAIN_H - y0 - 1, K_PANEL);
    }
    if (en_cz_tipo && en_cz_tipo < 11 && en_cz_amp > 0.01f) {   /* el cósmico que suena */
        const float p = en_cz_prog, cx = 120.0f + en_cz_pan * 90.0f;
        const uint16_t c = K_COS;
        float hx = cx, hy = 40.0f;
        int i;
        switch (en_cz_tipo) {                   /* 0.3.5: los cósmicos lentos */
        case 1:                                 /* burbujas: círculos que suben despacio */
            hx = cx, hy = 70.0f - 40.0f * p;
            for (i = 0; i < 6; i++) {
                const float by = 96.0f - (float)((plat_ms() / 100u + (uint32_t)i * 15u) % 90u);
                const float bx = cx - 12.0f + 5.0f * (float)i + 3.0f * fm_sinf(by * 0.15f + (float)i);
                int k;
                for (k = 0; k < 8; k++)
                    px_blend((int32_t)(bx + 2.5f * fm_cosf((float)k * 0.785f)), (int32_t)(by + 2.5f * fm_sinf((float)k * 0.785f)), c,
                             (uint32_t)(12.0f * en_cz_amp));
            }
            break;
        case 2:                                 /* anillo: un aro que late */
            hx = cx, hy = 40.0f;
            for (i = 0; i < 48; i++) {
                const float a = (float)i * (FM_TWO_PI / 48.0f), rr = 12.0f + 3.0f * fm_sinf((float)plat_ms() * 0.002f);
                px_blend((int32_t)(hx + rr * fm_cosf(a)), (int32_t)(hy + 0.5f * rr * fm_sinf(a)), c, (uint32_t)(14.0f * en_cz_amp));
            }
            disc(hx, hy, 1.5f, K_TEXT);
            break;
        case 3:                                 /* nebulosa: una nube que respira */
            hx = cx, hy = 40.0f;
            for (i = 0; i < 40; i++) {
                const uint32_t q = (uint32_t)i * 2654435761u;
                const float a = (float)(q >> 8 & 0xFFu) * (FM_TWO_PI / 256.0f), rr = (float)(q >> 16 & 15u) * (1.0f + 0.3f * fm_sinf((float)plat_ms() * 0.001f));
                px_blend((int32_t)(hx + 1.6f * rr * fm_cosf(a)), (int32_t)(hy + rr * fm_sinf(a)), c, (uint32_t)(10.0f * en_cz_amp));
            }
            break;
        case 5:                                 /* deriva: dos ondas que se separan y se juntan */
            hx = cx, hy = 40.0f;
            for (i = 0; i < 60; i++) {
                const float w = (float)i * 0.2f + (float)plat_ms() * 0.002f;
                px_blend((int32_t)(hx - 30.0f + (float)i), (int32_t)(hy + 5.0f * fm_sinf(w)), c, (uint32_t)(12.0f * en_cz_amp));
                px_blend((int32_t)(hx - 30.0f + (float)i), (int32_t)(hy + 5.0f * fm_sinf(w * 1.07f + 1.0f)), K_TEXT, (uint32_t)(8.0f * en_cz_amp));
            }
            break;
        case 6:                                 /* 0.2.29: onda corta: una onda que tiembla */
            hx = cx, hy = 40.0f;
            for (i = 0; i < 60; i++)
                px_blend((int32_t)(hx - 30.0f + (float)i), (int32_t)(hy + 4.0f * fm_sinf((float)i * 0.5f + (float)plat_ms() * 0.02f)),
                         c, 12u);
            break;
        case 7:                                 /* 0.3.7: filtro: una onda que se afila y se suaviza */
            hx = cx, hy = 40.0f;
            for (i = 0; i < 60; i++) {
                const float ph = (float)i * 0.25f + (float)plat_ms() * 0.004f, sh = 0.5f + 0.5f * fm_sinf(p * 9.42f);
                const float fr = ph * (1.0f / 6.2832f) - (float)(int)(ph * (1.0f / 6.2832f));
                px_blend((int32_t)(hx - 30.0f + (float)i), (int32_t)(hy + 7.0f * (sh * (2.0f * fr - 1.0f) + (1.0f - sh) * fm_sinf(ph))), c,
                         (uint32_t)(13.0f * en_cz_amp));
            }
            break;
        case 8:                                 /* voces: dos bocas que se abren y se cierran */
            hx = cx, hy = 40.0f;
            for (i = 0; i < 40; i++) {
                const float a = (float)i * (FM_TWO_PI / 40.0f), o = 3.0f + 5.0f * (0.5f - 0.5f * fm_cosf(p * 9.42f));
                px_blend((int32_t)(hx - 9.0f + 6.0f * fm_cosf(a)), (int32_t)(hy + o * fm_sinf(a)), c, (uint32_t)(13.0f * en_cz_amp));
                px_blend((int32_t)(hx + 9.0f + 6.0f * fm_cosf(a)), (int32_t)(hy + 0.8f * o * fm_sinf(a)), c, (uint32_t)(10.0f * en_cz_amp));
            }
            break;
        case 9:                                 /* planeo: un punto que baja despacio, con su estela */
            hx = cx, hy = 24.0f + 50.0f * p;
            for (i = 1; i < 14; i++)
                px_blend((int32_t)(hx - (float)i * 2.0f), (int32_t)(hy - (float)i * 1.2f + fm_sinf((float)i * 0.6f)), c, (uint32_t)(14 - i));
            disc(hx, hy, 2.0f, c);
            break;
        case 10:                                /* armónicos: rayas de la serie, que se encienden de abajo arriba */
            hx = cx, hy = 40.0f;
            for (i = 1; i <= 8; i++) {
                const float pos = 1.0f + 7.0f * (0.5f - 0.5f * fm_cosf(p * 4.71f)), d = (float)i - pos;
                const float lu = fm_maxf(0.0f, 1.0f - 0.45f * d * d);
                int k;
                for (k = -10; k <= 10; k++)
                    px_blend((int32_t)(hx + (float)k * 1.5f), (int32_t)(hy + 16.0f - 4.0f * (float)i), c, (uint32_t)(2.0f + 13.0f * lu * en_cz_amp));
            }
            break;
        default:                                /* sonda: un punto que sube */
            hx = cx, hy = 96.0f - 80.0f * p;
            for (i = 1; i < 10; i++)
                px_blend((int32_t)hx, (int32_t)(hy + (float)i * 2.0f), c, (uint32_t)(12 - i));
            disc(hx, hy, 2.2f, c);
            break;
        }
        {
            const char *nm = CZ_NOMBRE[en_cz_tipo];
            int32_t tx = (int32_t)hx + 8, ty = (int32_t)hy - 14;
            if (tx + text_w(&FONT_XS, nm) > 236)
                tx = (int32_t)hx - 8 - text_w(&FONT_XS, nm);
            if (ty < 0)
                ty = 0;
            cv_text(tx, ty, &FONT_XS, nm, c);
        }
    }
    {                                           /* el nombre del ruido, junto a la aurora */
        if (en_playing && (en_atm[1] > 0.05f || en_atm[2] > 0.05f || en_atm[3] > 0.05f)) {
            const char *nm = en_atm[2] >= en_atm[1] && en_atm[2] >= en_atm[3] ? ((en_sp_var & 2u) ? "RESPIRA" : "OLAS")
                             : en_atm[1] >= en_atm[3]                         ? ((en_sp_var & 1u) ? "CINTA" : "VIENTO")
                             : (en_sp_var & 8u)                               ? "ESTRUENDO"
                             : (en_sp_var & 4u)                               ? "ASPIRADO"
                                                                              : "BARRIDO";   /* 0.2.29 */
            cv_text(6, horizonte(6) - (int32_t)alto - 4, &FONT_XS, nm, K_DIM);
        }
    }
}

/* a button's card (help_tick): its name, then what it does, in the garden's place. A line starting with a
 * space goes on from the one before (a screen reader joins them: sp_line) */
#define HELP_LINES 4
static const char *const BTN_LABEL[NB] = {"FX", "SEL", "ENV", "LFO", "EDIT", "GLO", "HOME", "SAVE", "ARP", "SEQ",
                                          "PLAY", "REC", "OCT-", "OCT+"};
static int help_lines(int b, const char *l[HELP_LINES])
{
    int n = 0;
#define L(t) (l[n++] = (t))
    switch (b) {
    case B_HOME: L("EL VIAJE"); L("BRILLO, DENSIDAD, DERIVA,"); L(" ESPACIO"); L("MANTENLO + SELECT: TEMPO"); break;
    case B_ENV: L("MEZCLA: SELECT ELIGE"); L("PRESETS: SU VOLUMEN"); L("MANDOS: LOS DE ESA CAPA"); break;
    case B_ARP: L("ARPEGIOS"); L("SELECT: GRAVE, MEDIO, ALTO"); L("PRESETS: SU VOLUMEN"); break;
    case B_LFO: L("EL BAJO"); L("NIVEL, OCTAVA, GLIDE"); break;
    case B_SEQ: L("LA SECUENCIA"); L("SECUENCIA, PERCUSION, TONO"); break;
    case B_FX: L("LA ATMOSFERA"); L("ECO, TIEMPO DE ECO,"); L(" REVERB, TAMANO"); break;
    case B_GLO: L("AJUSTES"); L("VARIEDAD, AFINACION,"); L(" SALIDA MIDI, LUCES"); break;
    case B_EDIT: L("UNA CANCION NUEVA, AL AZAR"); L("CON UNA TECLA: EN ESA TONICA"); L("EN EL REGISTRO: EL NOMBRE"); break;
    case B_REC: L("CONGELAR: LA CANCION"); L(" SE QUEDA EN SU ACORDE"); L("OTRA VEZ: SIGUE"); break;
    case B_OCTDN: L("LA CANCION ANTERIOR"); L("(LAS ULTIMAS 8)"); L("CON OCT+, 5 S: ACTUALIZAR"); break;
    case B_OCTUP: L("LA SIGUIENTE DEL HISTORIAL"); L(" O, DESDE LA ULTIMA, UNA NUEVA"); L("CON OCT-, 5 S: ACTUALIZAR"); break;
    case B_SAVE: L("PULSA: EL REGISTRO"); L("MANTENLO: GUARDA LOS MANDOS"); L(" Y LA CANCION AL REGISTRO"); break;
    default: break;
    }
#undef L
    return n;
}

static void draw_help(void)
{
    const char *l[HELP_LINES];
    int n = help_lines(ui.help - 1, l), k;
    cv_round(16, 14, 208, 116, 6, K_PANEL);
    cv_round(16, 14, 208, 26, 6, K_TEXT);
    cv_rect(16, 34, 208, 6, K_TEXT);
    text_c(120, 18, &FONT_B, BTN_LABEL[ui.help - 1], K_BG);
    for (k = 0; k < n; k++)
        text_c(120, 56 + k * 20, &FONT_S, l[k] + (l[k][0] == ' '), K_TEXT);
}

static void draw_main(void)
{
    uint32_t h = hash(2166136261u, pool_abs() | (uint32_t)proj.par[P_ROOT] << 12 | (uint32_t)en_frozen << 16 | proj.piece << 24 |
                                        (uint32_t)en_playing << 17 | (uint32_t)proj.par[P_MODE] << 20), i;
    if (ui.frame % 3u)                           /* the garden moves slowly: 20 frames a second is plenty */
        return;
    if (ui.help) {
        h = hash(0x48454C50u, ui.help);
        if (h != ui.sig[1]) {
            ui.sig[1] = h;
            cv_begin(240, MAIN_H, K_BG);
            draw_help();
            cv_blit(0, MAIN_Y);
        }
        return;
    }
    vj_mover(plat_ms());                         /* ESTELA 0.2.2: el Viaje */
    for (i = 0; i < EN_NPAD; i++)
        h = hash(h, (uint32_t)(vj.ang[i] * 720.0f));
    for (i = 0; i < 3; i++)
        h = hash(h, (uint32_t)vj.off[i] | (uint32_t)q16(vj.cola_g[i]) << 16);
    h = hash(h, (uint32_t)(en_mel_pitch * 24.0f) | (uint32_t)q16(en_mel_env) << 16 | (uint32_t)en_ext << 21);
    h = hash(h, (uint32_t)q16(en_pad_level) | (uint32_t)q16(en_bass_level) << 5 | (uint32_t)fm_minf((float)(plat_ms() - vj.bajo_t) * 0.01f, 6.0f) << 10 |
                    (uint32_t)en_song_pos << 11);
    h = hash(h, est_semilla ^ (uint32_t)proj.par[P_TEMPO]);
    h = hash(h, ui.view);
    if (ui.view == V_PAD)
        for (i = 0; i <= CAPA_N; i++)           /* 0.4.8: y el teclado */
            h = hash(h, (uint32_t)((i < CAPA_N ? en_capa[i] : en_tk_nivel) * 22.0f));
    if (ui.view == V_PAD || ui.view == V_BELLS) {   /* ESTELA 0.2.14.1: el mezclador */
        h = hash(h, (uint32_t)ui.mix_sel | (uint32_t)ui.arp_sel << 4 | (uint32_t)(plat_ms() - ui.vol_t < 2500u) << 8 |
                        (uint32_t)en_mel_color << 12);
        for (i = 0; i < MIX_N; i++)
            h = hash(h, (uint32_t)proj.par[MIX_PAR[i]]);
        for (i = 0; i < ARPV_N; i++)
            h = hash(h, (uint32_t)proj.par[ARPV_PAR[i]]);
    }
    if (ui.view == V_REG)                       /* 0.2.8 */
        h = hash(h, (uint32_t)ui.reg_sel | (uint32_t)proj.nfav << 8 | (uint32_t)en_playing << 16);
    if (ui.view == V_REG) {                      /* 0.2.16: los nombres y el que se escribe */
        h = hash(h, (uint32_t)ui.nom_edit | (uint32_t)ui.nom_pos << 8);
        for (i = 0; i < FAV_NOMBRE; i++)
            h = hash(h, (uint8_t)ui.nom[i]);
        for (i = 0; i < proj.nfav; i++)
            h = hash(h, (uint8_t)proj.fav[i].nombre[0] | (uint32_t)(uint8_t)proj.fav[i].nombre[1] << 8 |
                            (uint32_t)(uint8_t)proj.fav[i].nombre[2] << 16 | (uint32_t)(uint8_t)proj.fav[i].nombre[3] << 24);
    }
    if (ui.view == V_SPACE && en_playing)       /* la aurora se mueve siempre */
        h = hash(h, plat_ms() / 50u);
    {                                           /* 0.2.7: el Salto se mueve siempre */
        float f;
        int fs = salto_fase(&f);
        if (fs)
            h = hash(h, plat_ms() / 50u | (uint32_t)fs << 28);
    }
    if (h == ui.sig[1])
        return;
    ui.sig[1] = h;
    cv_begin(240, MAIN_H, K_BG);
    if (ui.view == V_PAD)                       /* ENV: las capas; ARP: el radar; las demás, el Viaje */
        draw_capas();
    else if (ui.view == V_BELLS)
        draw_radar();
    else if (ui.view == V_SPACE)
        draw_atmosfera();
    else if (ui.view == V_REG)
        draw_registro();
    else {
        float f;
        int fs = salto_fase(&f);
        if (fs)
            draw_salto(fs, f);                  /* 0.2.7 */
        else
            draw_viaje();
    }
    cv_blit(0, MAIN_Y);
}

/* the knob strip (X0X's): a rule with the page's name and five page dots at its right end; under
 * it a cell a knob: its name, a ring (or pips, for a switch of a few positions), the value. The
 * knob being turned is drawn on a tint. Only redrawn when what it shows changes (the rings cost a
 * square root and an arctangent per pixel). */
static void draw_knobs(void)
{
    uint32_t h = hash(hash(2166136261u, ui.view | (uint32_t)ui.touched << 8), ui.nom_edit), i;   /* 0.2.16: + nombre (aparte: touched es -1 y llena los bits altos) */
    int now_touch = plat_ms() < ui.touch_until;
    for (i = 0; i < 4; i++)
        h = hash(h, (uint32_t)knob_get(view_knob(ui.view, (int)i)));
    h = hash(h, ui.view == V_PAD ? ui.mix_sel : 0u);   /* ESTELA 0.2.15: los mandos de ENV siguen a la capa */
    h = hash(h, (uint32_t)now_touch);
    if (EN_MEDIDORES && ui.view == V_SETUP)     /* ESTELA 0.1.2: el medidor por partes */
        h = hash(hash(h, (uint32_t)en_prof[0] | (uint32_t)en_prof[1] << 8 | (uint32_t)en_prof[2] << 16 | (uint32_t)en_prof[3] << 24), en_shed);
    if (h == ui.sig[2])
        return;
    ui.sig[2] = h;
    cv_begin(240, KNB_H, K_BG);
    {   /* the rule; at its right end, where you are: the page, then the dots */
        char t[12];
        int32_t xd = 241, xt;                     /* ESTELA 0.2.20: sin los puntos de página (SELECT ya no pasa de página) */
        caps(t, VIEW_NAME[ui.view], sizeof t);
        xt = xd - 5 - text_w(&FONT_XS, t);
        if (EN_MEDIDORES && ui.view == V_SETUP) {   /* ESTELA: cuerdas, espacio, melodía, eco y placa (%), y el guardián */
            char m[40], *p = m;
            const char *lab[4] = {"CUE ", " ESP ", " MEL ", " ECO "};
            int q;
            for (q = 0; q < 4; q++) {
                const char *l = lab[q];
                while (*l)
                    *p++ = *l++;
                itoa_u(en_prof[q], p);
                while (*p)
                    p++;
            }
            *p++ = ' ';
            *p++ = 'G';
            *p++ = (char)('0' + en_shed);
            *p = 0;
            cv_text(4, -1, &FONT_XS, m, K_DIM);
        } else {
            cv_rect(4, 5, xt - 9, 1, K_LINE);
        }
        cv_text(xt, -1, &FONT_XS, t, K_ACC);
    }
    if (ui.view == V_REG) {                     /* 0.2.8: el Registro no tiene mandos: cómo se usa */
        if (ui.nom_edit) {                      /* 0.2.16: escribiendo un nombre */
            text_c(120, 16, &FONT_XS, "SELECT: letra    PRESETS: cambiarla", K_TEXT);
            text_c(120, 32, &FONT_XS, "EDIT o SAVE: guardar el nombre", K_DIM);
        } else {
            text_c(120, 16, &FONT_XS, "PRESETS: elegir    SEL: viajar", K_TEXT);
            text_c(120, 32, &FONT_XS, "EDIT: nombre   manten SEL: borrar", K_DIM);
            text_c(120, 48, &FONT_XS, "manten SAVE: guardar la que suena", K_DIM);
        }
    }
    for (i = 0; i < 4; i++) {
        int k = view_knob(ui.view, (int)i), lo, hi, v, hot = now_touch && ui.touched == (int)i;
        int32_t x = (int32_t)i * 60, cx = x + 30;
        char t[16];
        uint16_t bg = hot ? K_PANEL : K_BG, fill = hot ? K_ACC : K_DIAL;
        if (k == K_NONE)
            continue;
        if (i)
            cv_rect(x, 16, 1, 46, K_LINE);
        if (hot)
            cv_round(x + 3, 11, 54, 57, 6, K_PANEL);
        knob_range(k, &lo, &hi);
        v = knob_get(k);
        caps(t, knob_label(ui.view, (int)i), sizeof t);
        text_c(cx, 12, &FONT_XS, t, hot ? K_TEXT : K_DIM);
        if (k != K_CPU && hi - lo < 6) {         /* a switch: its positions as pips */
            int n = hi - lo + 1, j, pw = n > 4 ? 6 : 9, gap = 3, w0 = n * (pw + gap) - gap;
            for (j = 0; j < n; j++)
                cv_round(cx - w0 / 2 + j * (pw + gap), 33, pw, 8, 2, j == v - lo ? fill : K_LINE);
        } else if (k != K_CPU) {
            arc(cx, 37, 12, hi > lo ? (float)(v - lo) / (float)(hi - lo) : 0.0f, K_LINE, fill, bg, lo < 0);
        }
        knob_text(k, t);
        text_c(cx, 50, &FONT_B, t, hot ? K_ACC : K_TEXT);
    }
    cv_blit(0, KNB_Y);
}

static void leds(void)
{
    uint32_t b = 0, k = 0, i, ap = pool_abs();
    if (VIEW_BTN[ui.view] < NB)                  /* (el Registro no tiene botón) */
        b |= 1u << VIEW_BTN[ui.view];
    if (en_playing)
        b |= 1u << B_PLAY;
    if (en_frozen)
        b |= 1u << B_REC;
    if (proj.leds)
        for (i = 0; i < NKEYS; i++)
            if (ap >> ((5u + i) % 12u) & 1u)
                k |= 1u << i;
    plat_glow(proj.leds == 1);
    plat_leds(b, k);
}

/* AUTOSAVE: a few seconds after a change, while resting and quiet, nothing touched (a flash erase
 * silences the audio for a moment: never while the garden grows; SAVE saves then) */
#define AUTOSAVE_QUIET 4000u
static void autosave(void)
{
    uint32_t now = plat_ms();
    if (!ui.dirty || en_playing || ui.btn || ui.keys || now - ui.act_t < AUTOSAVE_QUIET || en_pad_level > 0.01f)
        return;
    if (project_save() == 0) {
        ui.dirty = 0;
        ui.saved_t = now;
    }
}

/* ------------------------------------------------------ screen reader --- */
/* The screen as text for a screen reader on the computer (announce.c; fm1-reader): a page once it settles,
 * with its knobs; a knob's value as it turns; a help card as it comes up; the chord as it moves (queued: the
 * garden moves it by itself, every 20 s at the quickest); growing and resting from MIDI, and a MIDI clock
 * arriving or going; what a button did (say). WHERE (the reader asks, or it has just started listening) is
 * the whole screen in two: the page, its knobs and the header, then the garden (the chord, the scale).
 * Nothing is built while no reader listens. */
static struct {
    uint8_t view, help, ext, started;
    int16_t val[4];
    uint32_t chord;                            /* the chord's name, hashed */
} sp;
static char sp_buf[ANN_MAX + 1];
static uint32_t sp_n;
/* the chord names (en_chord_name's, after the root) in words: "m" and "M7" differ only in capitals, which
 * the words file ignores */
static const char *const CHORD_Q[][2] = {
    {"", "major"}, {"m", "minor"}, {"7", "7"}, {"M7", "major 7"}, {"m7", "minor 7"}, {"6", "6"},
    {"m6", "minor 6"}, {"add9", "add 9"}, {"madd9", "minor add 9"}, {"aug", "augmented"}, {"dim", "diminished"},
    {"dim7", "diminished 7"}, {"m7b5", "half diminished"}, {"mM7", "minor major 7"}, {"sus2", "suspended 2"},
    {"sus4", "suspended 4"}, {"7sus4", "7 suspended 4"}, {"5", "5"},
};
#define NCHORD_Q (sizeof CHORD_Q / sizeof CHORD_Q[0])

static void sp_cat(const char *s)
{
    while (*s && sp_n < ANN_MAX)
        sp_buf[sp_n++] = *s++;
    sp_buf[sp_n] = 0;
}
static void sp_int(uint32_t v)
{
    char t[12];
    itoa_u(v, t);
    sp_cat(t);
}
static int sp_same(const char *a, const char *b)
{
    while (*a && *a == *b)
        a++, b++;
    return *a == *b;
}

/* a value as it is said: Drift in minutes and seconds (the screen's "1:05", "45s"), the rest as shown */
static void sp_value(int k)
{
    char t[16];
    knob_text(k, t);
    if (k == P_DRIFT) {
        uint32_t m = 0, s = 0, i;
        for (i = 0; t[i] >= '0' && t[i] <= '9'; i++)
            s = s * 10u + (uint32_t)(t[i] - '0');
        if (t[i] == ':') {
            m = s;
            s = 0;
            for (i++; t[i] >= '0' && t[i] <= '9'; i++)
                s = s * 10u + (uint32_t)(t[i] - '0');
        }
        if (m) {
            sp_int(m);
            sp_cat(m == 1u ? " minute" : " minutes");
            if (!s)
                return;
            sp_cat(" ");
        }
        sp_int(s);
        sp_cat(s == 1u ? " second" : " seconds");
        return;
    }
    sp_cat(t);
}
static void sp_knob(int view, int i)           /* "Swell 60": the name the page gives it, then its value */
{
    sp_cat(knob_label(view, i));
    sp_cat(" ");
    sp_value(view_knob(view, i));
}

static void sp_chord_q(int root, const char *q)   /* "E minor 7" */
{
    uint32_t i;
    sp_cat(EN_NOTE_NAME[root % 12]);
    sp_cat(" ");
    for (i = 0; i < NCHORD_Q; i++)
        if (sp_same(q, CHORD_Q[i][0])) {
            sp_cat(CHORD_Q[i][1]);
            return;
        }
    sp_cat(q);
}
static void sp_chord(void)                     /* the chord in the middle of the garden */
{
    char nm[16];
    const char *q = chord_now(nm), *r = EN_NOTE_NAME[en_chord_root % 12u];
    while (*r && *q == *r)
        q++, r++;
    sp_chord_q(en_chord_root % 12u, q);
}

/* the page: its name and its knobs; all: the header too (the piece, its key, the tempo, growing or resting) */
static void sp_page(int all)
{
    int i;
    sp_n = 0;
    sp_buf[0] = 0;
    sp_cat(VIEW_NAME[ui.view]);
    sp_cat(" page");
    for (i = 0; i < 4; i++) {
        sp_cat(i ? ", " : ": ");
        sp_knob(ui.view, i);
    }
    if (!all)
        return;
    sp_cat(". Piece ");
    sp_cat(piece_name(proj.piece));
    sp_cat(", ");
    sp_cat(EN_NOTE_NAME[proj.par[P_ROOT]]);
    sp_cat(" ");
    sp_cat(mode_name());
    if (en_ext) {
        sp_cat(", tempo EXT");
    } else {
        sp_cat(", tempo ");
        sp_int((uint32_t)proj.par[P_TEMPO]);
    }
    sp_cat(sp_tp.playing ? ", growing" : ", resting");
    if (ui.dirty)
        sp_cat(", not saved yet");
    if (EN_MEDIDORES && ui.view == V_SETUP) {
        sp_cat(". CPU ");
        sp_int(plat_cpu_pct());
        sp_cat("%");
    }
    if (batt_words(batt())) {
        sp_cat(". ");
        sp_cat(batt_words(batt()));
    }
}

/* the garden: the chord and how far to the next, the scale from the root up ("F and F sharp": one letter's
 * two notes joined, so they are heard as two), the pulse sitting out */
static void sp_garden(void)
{
    uint32_t ap = pool_abs();
    int i, last = -1;
    sp_n = 0;
    sp_buf[0] = 0;
    sp_cat("Chord ");
    sp_chord();
    if (en_frozen) {
        sp_cat(", frozen");
    } else {
        sp_cat(", next chord ");
        sp_int((uint32_t)(fm_clampf(en_drift, 0.0f, 1.0f) * 100.0f + 0.5f));
        sp_cat("% of the way");
    }
    sp_cat(". Scale");
    for (i = 0; i < 12; i++) {
        int pc = (proj.par[P_ROOT] + i) % 12;
        if (ap >> pc & 1u) {
            sp_cat(last < 0 ? " " : EN_NOTE_NAME[last][0] == EN_NOTE_NAME[pc][0] ? " and " : ", ");
            sp_cat(EN_NOTE_NAME[pc]);
            last = pc;
        }
    }
    if (en_pulse_rest && proj.par[P_PULSE])
        sp_cat(". Pulse resting");
}

/* a help card: its button, then its lines ("ENV button. THE PAD. LEVEL, SWELL, BRIGHT, COLOUR") */
static void sp_line(const char *s)
{
    char p = sp_n ? sp_buf[sp_n - 1] : 0;
    if (*s == ' ')                             /* it goes on from the line before */
        s++;
    else if (p != ',' && p != ':')
        sp_cat(".");
    sp_cat(" ");
    sp_cat(s);
}
static void sp_help(void)
{
    const char *l[HELP_LINES];
    int n = help_lines(ui.help - 1, l), k;
    sp_n = 0;
    sp_buf[0] = 0;
    sp_cat(BTN_LABEL[ui.help - 1]);
    sp_cat(" button");
    for (k = 0; k < n; k++)
        sp_line(l[k]);
}

static void sp_piece_text(void)                /* "PIECE Departures, C# Ionian, tempo 60" */
{
    sp_n = 0;
    sp_buf[0] = 0;
    sp_cat("PIECE ");
    sp_cat(piece_name(proj.piece));
    sp_cat(", ");
    sp_cat(EN_NOTE_NAME[proj.par[P_ROOT]]);
    sp_cat(" ");
    sp_cat(mode_name());
    sp_cat(", tempo ");
    sp_int((uint32_t)proj.par[P_TEMPO]);
}
static void sp_piece(void)
{
    if (!ann_on())
        return;
    sp_piece_text();
    ann_say(sp_buf, 0, ANN_NOW);
    sp_said = 1;
}

static uint32_t sp_chord_sig(void)
{
    char nm[16];
    const char *s = chord_now(nm);
    uint32_t h = 2166136261u;
    while (*s)
        h = hash(h, (uint8_t)*s++);
    return h;
}
static void sp_snap(void)
{
    int i;
    for (i = 0; i < 4; i++)
        sp.val[i] = (int16_t)knob_get(view_knob(ui.view, i));
    sp.view = ui.view;
    sp.help = ui.help;
    sp.ext = en_ext;
    sp.chord = sp_chord_sig();
}

static void speak(void)
{
    uint32_t now = plat_ms(), c;
    int where = ann_where(), i, changed = -1;
    if (!ann_on()) {
        sp.started = 0;
        sp_said = 0;
        return;
    }
    if (!sp.started || where) {                       /* everything on the screen, in two */
        sp.started = 1;
        sp_snap();
        if (ui.help) {
            sp_help();
            ann_say(sp_buf, 0, ANN_NOW);
            sp_page(1);
        } else {
            sp_page(1);
            ann_say(sp_buf, 0, ANN_NOW);
            sp_garden();
        }
        ann_say(sp_buf, 0, 0);
        sp_said = 0;
        return;
    }
    if (sp_said) {                                    /* a button said what it did (and what it changed) */
        sp_said = 0;
        sp_snap();
        return;
    }
    if (en_playing != sp_tp.playing && now - sp_tp.play_t > 150u) {   /* MIDI start / stop */
        sp_tp.playing = en_playing;
        ann_say(en_playing ? "SONANDO" : "EN PAUSA", 0, 0);
    }
    if (en_ext != sp.ext) {                           /* a MIDI clock arrived, or stopped */
        sp.ext = en_ext;
        sp_n = 0;
        sp_cat("Tempo ");
        if (en_ext)
            sp_cat("EXT");
        else
            sp_int((uint32_t)proj.par[P_TEMPO]);
        ann_say(sp_buf, 0, 0);
    }
    if (ui.help != sp.help) {                         /* a help card: at once */
        sp.help = ui.help;
        if (ui.help) {
            sp_help();
            ann_say(sp_buf, 0, ANN_NOW);
            return;
        }
    }
    if (ui.view != sp.view) {                         /* a new page: said when it settles */
        sp_snap();
        sp_page(0);
        ann_later(sp_buf, ANN_NOW, 200u, now);
        return;
    }
    for (i = 0; i < 4; i++) {                         /* a knob turning */
        int v = knob_get(view_knob(ui.view, i));
        if (v != sp.val[i]) {
            sp.val[i] = (int16_t)v;
            if (changed < 0)
                changed = i;
        }
    }
    if (changed >= 0) {
        sp_n = 0;
        sp_knob(ui.view, changed);
        ann_later(sp_buf, ANN_NOW, 120u, now);
    }
    c = sp_chord_sig();
    if (c != sp.chord) {                              /* the chord moved: queued, after what is being said */
        sp.chord = c;
        sp_n = 0;
        sp_cat("Chord ");
        sp_chord();
        ann_say(sp_buf, 0, 0);
    }
}

#ifdef PLAT_HOST
/* every page, knob value, help card, chord and message as a screen reader gets them (the "speakdump"
 * command): KIND <tab> the text sent (fm1-reader/tools/audit.mjs puts it in words with web/words/ and checks it) */
static void sp_print(const char *kind, const char *t) { printf("%s\t%s\n", kind, t); }
static void speak_dump(void)
{
    static const char *const MSG[][2] = {{"UPDATE MODE IN", "3.."}, {"UPDATE MODE", "CANCELLED"},
                                         {"SIGUIENTE CANCION", 0}, {"EN PAUSA", 0},
                                         {"SONANDO", 0}, {"CONGELAR", "SI"}, {"CONGELAR", "NO"}, {"SAVED", 0}};
    static const char *const WARN[][2] = {{"LA TONICA", "SE QUEDA"}, {"AL MENOS", "3 NOTAS"},
                                          {"NO GUARDADO", "ERROR DE MEMORIA"}};
    project_t keep = proj;
    uint8_t keep_view = ui.view, keep_help = ui.help, keep_dirty = ui.dirty, keep_play = sp_tp.playing;
    uint8_t keep_ext = en_ext, keep_frozen = en_frozen, keep_rest = en_pulse_rest;
    int v, i, x, lo, hi;
    char t[48];
    for (v = 0; v < NVIEWS; v++) {
        ui.view = (uint8_t)v;
        sp_page(0);
        sp_print("SCREEN", sp_buf);
        for (i = 0; i < 4; i++) {
            int k = view_knob(v, i);
            knob_range(k, &lo, &hi);
            for (x = lo; x <= hi; x++) {
                if (k < P_NPARAMS)
                    proj.par[k] = (int16_t)x;
                else
                    proj.leds = (uint8_t)x;
                sp_n = 0;
                sp_knob(v, i);
                sp_print("KNOB", sp_buf);
            }
            proj = keep;
        }
    }
    for (x = 0; x < 8; x++) {                         /* WHERE: growing, resting, unsaved, a clock, frozen, custom */
        ui.view = (uint8_t)(x * 3 % NVIEWS);
        sp_tp.playing = (uint8_t)(x & 1);
        ui.dirty = (uint8_t)(x >> 1 & 1);
        en_ext = (uint8_t)(x == 3);
        en_frozen = (uint8_t)(x == 5);
        en_pulse_rest = (uint8_t)(x == 2);
        proj.pool = x == 6 ? 0xFFFu : x == 7 ? 0x91u : keep.pool;
        proj.par[P_ROOT] = (int16_t)(x * 5 % 12);
        sp_page(1);
        sp_print("WHERE", sp_buf);
        sp_garden();
        sp_print("WHERE", sp_buf);
    }
    proj = keep;
    ui.dirty = keep_dirty;
    sp_tp.playing = keep_play;
    en_ext = keep_ext;
    en_frozen = keep_frozen;
    en_pulse_rest = keep_rest;
    ui.view = keep_view;
    for (i = 0; i < NB; i++) {
        const char *l[HELP_LINES];
        if (!help_lines(i, l))
            continue;
        ui.help = (uint8_t)(i + 1);
        sp_help();
        sp_print("HELP", sp_buf);
    }
    ui.help = keep_help;
    for (x = 0; x < 12; x++)
        for (i = 0; i < (int)NCHORD_Q; i++) {
            sp_n = 0;
            sp_cat("Chord ");
            sp_chord_q(x, CHORD_Q[i][0]);
            sp_print("CHORD", sp_buf);
        }
    for (i = 0; i < (int)(sizeof MSG / sizeof MSG[0]); i++) {
        msg_text(MSG[i][0], MSG[i][1], t);
        sp_print("MSG", t);
    }
    for (i = 0; i < (int)(sizeof WARN / sizeof WARN[0]); i++) {
        msg_text(WARN[i][0], WARN[i][1], t);
        sp_print("WARN", t);
    }
    for (x = 0; x < 12; x++) {
        msg_text("ANADIDA", EN_NOTE_NAME[x], t);
        sp_print("MSG", t);
        msg_text("QUITADA", EN_NOTE_NAME[x], t);
        sp_print("MSG", t);
    }
    for (x = 0; x < EN_NMODES; x++) {
        msg_text("MODO", EN_MODE_NAME[x], t);
        sp_print("MSG", t);
    }
    for (x = -2; x <= 2; x++) {
        char o[8];
        en_param_text(P_BOCT, x, o);
        msg_text("OCTAVA DEL ARPEGIO", o, t);
        sp_print("MSG", t);
    }
    for (x = 30; x <= 120; x += 45) {
        char o[8];
        itoa_u((uint32_t)x, o);
        msg_text("TEMPO", o, t);
        sp_print("MSG", t);
    }
    for (x = 0; x < NPIECES; x++) {
        project_piece(x);
        sp_piece_text();
        sp_print("MSG", sp_buf);
        msg_text("RESET", piece_name(x), t);
        sp_print("MSG", t);
    }
    proj = keep;
    sp_print("MSG", "Tempo EXT");
    sp_print("MSG", "Tempo 72");
    for (x = 0; x <= 4; x++)                          /* the battery, at the end of WHERE's first part */
        sp_print("WHERE", batt_words(x));
}
#endif

/* ESTELA 0.2.7 (DISENO.md §11.1.3): el Arranque. Estrellas de la primera semilla, un cometa que cruza (la estela del
 * nombre), ESTELA en grande, la semilla y la versión. Se dibuja al encender, antes que la app, en dos bandas del
 * lienzo, y se queda 2,5 s mientras el sonido empieza (ui_frame). */
static void arranque_banda(int32_t oy)          /* lo que cae en la banda que empieza en la fila oy */
{
    est_rng r;
    int i;
    char t[24], *p = t;
    static const char HX[16] = {'0', '1', '2', '3', '4', '5', '6', '7', '8', '9', 'A', 'B', 'C', 'D', 'E', 'F'};
    est_rng_init(&r, EST_SEMILLA0, 3u);
    for (i = 0; i < 120; i++) {                 /* tres planos de estrellas */
        int32_t x = est_irand(&r, 240), y = est_irand(&r, 240) - oy, k = i < 80 ? 0 : i < 110 ? 1 : 2;
        uint16_t c = k == 0 ? K_STAR0 : k == 1 ? K_STAR1 : K_STAR2;
        if (k == 2) {
            cv_rect(x - 1, y, 3, 1, mix(K_BG, c, 8));
            cv_rect(x, y - 1, 1, 3, mix(K_BG, c, 8));
        }
        cv_pset(x, y, c);
    }
    for (i = 0; i < 60; i++) {                  /* el cometa: la cabeza arriba a la derecha, la cola se apaga */
        float u = (float)i / 60.0f;
        int32_t x = 186 - (int32_t)(150.0f * u), y = 70 + (int32_t)(40.0f * u * u + 6.0f * fm_sinf(u * 6.0f)) - oy;
        int32_t rr = (int32_t)(2.0f * (1.0f - u) + 0.5f);
        uint16_t c = mix(K_BELL, K_BG, (int)(u * 16.0f));
        if (rr > 0)
            cv_disc(x, y, rr + 1, c);
        else
            cv_pset(x, y, c);
        if (i % 3 == 0)
            cv_pset(x + 3, y - 3, mix(K_ACC, K_BG, (int)(u * 16.0f)));
    }
    cv_disc(186, 70 - oy, 4, mix(K_BG, RGB(255, 236, 190), 8));
    cv_disc(186, 70 - oy, 2, RGB(255, 236, 190));
    text_c(120, 98 - oy, &APP_BIG_FONT, "ESTELA", K_TEXT);
    {
        int32_t w = text_w(&APP_BIG_FONT, "ESTELA"), x;
        for (x = 120 - w / 2; x < 120 + w / 2; x++) {
            int32_t d = x > 120 ? x - 120 : 120 - x;
            cv_pset(x, 140 - oy, mix(K_ACC, K_BG, (int)(d * 16 / (w / 2 + 1))));
        }
    }
    text_c(120, 148 - oy, &FONT_XS, "space ambient generativo", K_DIM);
    {
        const char *a = "SEMILLA ";
        while (*a)
            *p++ = *a++;
        for (i = 0; i < 8; i++)
            *p++ = HX[EST_SEMILLA0 >> (28 - 4 * i) & 15u];
        *p = 0;
    }
    text_c(120, 194 - oy, &FONT_S, t, K_TEXT);
    text_c(120, 216 - oy, &FONT_XS, "v" APP_VERSION "  -  MPL-2.0", mix(K_BG, K_DIM, 9));
}

void app_splash(void)
{
    cv_begin(240, 144, K_BG);
    arranque_banda(0);
    cv_blit(0, 0);
    cv_begin(240, 96, K_BG);
    arranque_banda(144);
    cv_blit(0, 144);
}

void ui_init(void)
{
    memset(&ui, 0, sizeof ui);
    ui.touched = -1;
    {                                           /* ESTELA 0.2.7: al encender, el Arranque se queda un poco; el fondo,
                                                 * después. Las otras veces (tras restaurar), el fondo ya */
        static uint8_t ya;
        if (!ya) {
            ya = 1;
            ui.arranque = plat_ms() + 2500u;
        } else
            lcd_fill(0, 0, 240, 240, K_BG);
    }
    if (!en_playing)
        en_play(1);                              /* it grows from the start */
    sp_tp.playing = 1;
    sp_tp.play_t = plat_ms();
}

void ui_frame(void)
{
    input();
    autosave();
    if (ui.arranque) {                          /* ESTELA 0.2.7: el Arranque, mientras empieza a sonar */
        if ((int32_t)(plat_ms() - ui.arranque) < 0) {
            leds();
            speak();
            ann_tick(plat_ms());
            ui.frame++;
            return;
        }
        ui.arranque = 0;
        lcd_fill(0, 0, 240, 240, K_BG);
    }
    draw_header();
    draw_main();
    draw_knobs();
    leds();
    speak();
    ann_tick(plat_ms());
    ui.frame++;
}

void ui_input_only(void) { input(); }
