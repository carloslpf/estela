/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 Charles Vestal
 * Modificado para ESTELA (c) 2026 Carlos Lopez-Paez: identidad propia (0.1.0). */
/* AMB-1 app: the project (everything that is saved), the app's entry points and its half of the contract with
 * fm1-base (device/unity.c, host/plat_host.c). */
#pragma once
#include <stdint.h>
#include "plat.h"
#include "amb.h"

#define APP_NAME "ESTELA"
#ifndef APP_VERSION                      /* ESTELA: la versión va aquí (el build de desarrollo no la pone) */
#define APP_VERSION "1.1.1"
#endif
#define APP_SPLASH_RGB RGB(96, 222, 255) /* ESTELA: el cian de acento de DISENO.md §11.1.2 */
#define APP_SPLASH                       /* ESTELA 0.2.7: la pantalla de Arranque (ui.c app_splash) */
#define APP_BLOCK 256u                   /* frames per audio block: 5.8 ms at 44.1 kHz */
#ifdef APP_VERSION                       /* a release build passes its own (tools/build.py --release) */
#define EN_VERSION APP_VERSION
#else
#define EN_VERSION "DEV"
#endif

/* the store: the project at 0xFC000 and the panel calibration at 0xDC000, where AMB-1 0.9 kept them (an update keeps
 * the pieces) */
enum { OBJ_PROJ, OBJ_PANEL, OBJ_NOBJ };
/* ESTELA: el proyecto en su propia ranura (0xD2000, fuera de las de AMB-1 0xFC000 y SAMSARA 0xD8000), con su propia
 * magia, para no leer ni pisar lo que guardó otro firmware; la calibración del panel (de la plataforma) se comparte */
#define APP_STORE_MAP {0xD2000u, 0xDC000u}
#define PROJ_MAGIC 0x33545345u           /* "EST3" (0.2.6: los mandos cambian de sentido; lo guardado antes no se carga) */
#define PROJ_FORMAT 12u                   /* 4: the bass's and the pulse's own settings (3 is carried over;
                                          * older formats give the recipes). ESTELA 0.2.14: 5, la Mezcla; 0.2.15: 6, el canal
                                          * de cada capa; 0.2.16: 7, favoritos con mandos y nombre (4 y 5 se conservan: los mandos nuevos, de la receta; los
                                          * favoritos, intactos). 0.2.27: 8, el
                                          * sonido de la melodía (7 se conserva entero);
                                          * 0.2.30: 9, el teclado y los timbres (7 y 8 se conservan);
                                          * 0.3.1: 10, el nivel del ruido y de los cósmicos (9 se conserva);
                                          * 0.3.2: 11, su filtro, eco, reverb y altura, y los favoritos con 56 mandos;
                                          * 0.4.8: 12, la octava del teclado (11 se conserva entero) */
#define NPIECES EN_NPIECES

typedef struct {
    int16_t par[P_NPARAMS];
    uint16_t pool;
} slot_t;

#define NFAV 16                          /* ESTELA 0.2.8: favoritos */
typedef struct {                         /* hasta la 0.2.15.1 (formatos 4 a 6) */
    uint32_t semilla;
    uint16_t dur_s;
    uint8_t estilo, tonica_pc, modo, rsv[3];
} fav_v1_t;
#define FAV_NOMBRE 10                    /* ESTELA 0.2.16: el nombre, hasta 10 letras (A-Z, 0-9, espacio, guion) */
#define FAV_NPAR 56                      /* los mandos de cada favorito (sitio para crecer: hoy P_NPARAMS); 0.3.2: 48 -> 56 */
typedef struct {                         /* 0.2.16 a 0.3.1 (formatos 7 a 10): 48 mandos */
    uint32_t semilla;
    uint16_t dur_s;
    uint8_t estilo, tonica_pc, modo;
    uint8_t mandos;
    uint8_t rsv[2];
    char nombre[FAV_NOMBRE + 2];
    int8_t par[48];
} fav_v48_t;
typedef struct {
    uint32_t semilla;
    uint16_t dur_s;                      /* lo que dura la canción, en segundos */
    uint8_t estilo, tonica_pc, modo;
    uint8_t mandos;                      /* 0.2.16: 1 si guarda sus mandos (los de antes no los tienen) */
    uint8_t rsv[2];
    char nombre[FAV_NOMBRE + 2];         /* vacío: se ve la semilla */
    int8_t par[FAV_NPAR];                /* los mandos al guardarla (amb.h P_*; todos caben en -128..127) */
} fav_t;

typedef struct {
    uint32_t magic, format;
    int16_t par[P_NPARAMS];              /* the piece playing, as it is now (amb.h P_*) */
    uint16_t pool;                       /* its scale, relative to the root (bit 0 = the root) */
    uint8_t leds;                        /* lights: 0 off, 1 keys and the buttons' glow, 2 keys only */
    uint8_t piece;                       /* which piece */
    uint8_t variedad;                    /* ESTELA 0.3.0: el generador (Ajustes): 0 MEDIO, 1 AVENTURERO, 2 CLASICO (lo
                                          * guardado antes trae 0: el v2, MEDIO); est_variedad() lo da como VAR_* */
    uint8_t rsv0;
    slot_t slot[NPIECES];                /* every piece as it was left (Tune and MIDI out are global) */
    uint8_t rsv[16];                     /* room to grow (ESTELA 0.4.9: rsv[0], PROJ_TU) */
    /* ESTELA 0.2.8 (DISENO.md §9.1): el Registro, las canciones favoritas. Al final del objeto: lo guardado por la
     * 0.2.6 y la 0.2.7 (más corto) se carga con el Registro vacío */
    uint8_t nfav, rsv1[3];
    fav_t fav[NFAV];
} project_t;

extern project_t proj;
#define PROJ_TU rsv[0]                   /* ESTELA 0.4.9 (Carlos): la melodía la tocas tú (Mezcla, Melodía, Sonido "Tu");
                                          * se queda al apagar, como Afinar y MIDI */

void project_defaults(void);
int project_load(void);                  /* 0 = loaded; else defaults are in place */
int project_save(void);                  /* 0 = saved and verified */
void project_fresh(void);                /* ESTELA 0.3.3: los mandos, de la receta (al encender) */
void project_apply(void);                /* every value to the engine (boot, load) */
const char *piece_name(int i);
void project_piece(int i);               /* the playing piece kept, piece i taken up as it was left */
void project_piece_reset(void);          /* the playing piece back to its recipe */

void ui_init(void);
void ui_frame(void);
void ui_input_only(void);
int ui_dirty(void);
void ui_say(const char *a, const char *b);

/* the contract: the platform calls these */
void app_init(void);                     /* boot: the engine, then the saved project (or the defaults) */
void app_render(int32_t *lr, uint32_t n, uint32_t gain_q12);   /* audio interrupt: n stereo frames, 24-bit */
void app_panic(void);                    /* silence now (before an update rewrites the flash) */
#define APP_OVERLOAD                     /* ESTELA: fm1-base llama a app_overload si un bloque pasa del 90 % */
void app_overload(void);
void app_ui_init(void);
void app_frame(void);
void app_input_only(void);
void app_say(const char *a, const char *b);

/* the host simulator's part (app/host.c): AMB-1's checks, its commands, the screen reader's dump */
#define APP_HOST_EXPECT
int app_expect(const char *what, int *got);
#define APP_HOST_CMD
int app_host_cmd(const char *cmd, const char *a, const char *b, const char *c, const char *d);
#define APP_HOST_SPEAKDUMP
void app_speak_dump(void);
#define APP_HOST_REBOOT
void app_host_reboot(void);              /* the project forgotten, as RAM is at a restart */
