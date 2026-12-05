/* SPDX-License-Identifier: MPL-2.0
 * Copyright (c) 2026 los autores de ESTELA
 *
 * ESTELA: generador de motivos y frases melódicas (DISENO.md §7).
 *
 * Código pensado para pasar al firmware sin cambios:
 *   - solo <stdint.h>: sin stdio, sin malloc, sin libm;
 *   - solo float, nunca double (regla del build de fm1-base);
 *   - sin estado global: todo va en las estructuras que pasa quien llama;
 *   - determinista: la misma semilla y el mismo contexto dan el mismo resultado.
 *
 * Unidades: alturas en GRADOS del modo (0 = tónica, 7 = tónica una octava arriba);
 * tiempos en SEMICORCHEAS (compás de 4/4 = 16; tiempos fuertes en 0 y 8).
 */
#ifndef ESTELA_MEL_H
#define ESTELA_MEL_H

#include <stdint.h>

#define EST_MAXN 7          /* notas máximas de un motivo */
#define EST_MEMORIA 4       /* motivos recordados */
#define EST_K_CANDIDATOS 12 /* candidatos por motivo (8..16) */

enum { EST_JONICO, EST_DORICO, EST_FRIGIO, EST_LIDIO, EST_MIXOLIDIO, EST_EOLICO, EST_NMODOS };
enum { EST_ETEREO, EST_PULSO };
enum { EST_INV_A, EST_INV_B };                       /* variantes de la inversión tras salto (§7.3.2) */
enum { EST_ARCO, EST_DESCENDENTE, EST_VALLE, EST_ASC_RESUELVE, EST_NCONTORNOS };
enum {                                               /* técnicas de variación (§7.5) */
    EST_REPETICION, EST_SECUENCIA, EST_CAMBIO_NOTA, EST_FINAL_DISTINTO,
    EST_FRAGMENTACION, EST_AUMENTACION, EST_INVERSION, EST_NTECNICAS
};

/* ---------------------------------------------------------------- azar --- */
typedef struct { uint32_t s; } est_rng;

/* Un flujo independiente por (semilla, flujo): composición, interpretación, audio... (§9.2) */
void est_rng_init(est_rng *r, uint32_t semilla, uint32_t flujo);
uint32_t est_rnd(est_rng *r);                         /* xorshift32 (Marsaglia), como AMB-1 */
float est_frand(est_rng *r);                          /* [0, 1) */
int est_irand(est_rng *r, int n);                     /* 0..n-1 */
int est_pick(est_rng *r, const float *w, int n);      /* índice según pesos; -1 si todos son 0 */

/* ---------------------------------------------------------------- datos --- */
typedef struct {
    int8_t g;      /* grado */
    uint8_t dur;   /* semicorcheas */
    int16_t ini;   /* comienzo, en semicorcheas desde el compás 0 del motivo (la anacrusa es negativa) */
} est_nota;

typedef struct {
    uint8_t n;              /* 1..7 (la fragmentación puede dejar 2) */
    uint8_t contorno;       /* EST_ARCO... */
    uint8_t anacrusa;       /* 1 si la primera nota va antes del compás */
    uint8_t final_abierto;  /* 1 si termina en 2º, 4º o 6º grado */
    int8_t centro;          /* grado central del ámbito */
    int8_t semiamb;         /* semiámbito objetivo, en grados */
    est_nota nt[EST_MAXN];
} est_motivo;

typedef struct {
    uint8_t modo;       /* EST_EOLICO... */
    uint8_t tonica;     /* nota MIDI de la tónica (el grado 0) */
    uint8_t estilo;     /* EST_ETEREO o EST_PULSO */
    uint8_t inversion;  /* EST_INV_A o EST_INV_B */
    int8_t acorde;      /* grado de la raíz del acorde actual, 0..6 */
    uint8_t reg_lo;     /* registro de la melodía en MIDI: 60 */
    uint8_t reg_hi;     /* 79 */
} est_ctx;

typedef struct {
    est_motivo m[EST_MEMORIA];
    uint8_t n;          /* cuántos hay */
    uint8_t pos;        /* dónde va el siguiente */
} est_memoria;

typedef struct {        /* lo que pasó al generar un motivo: para la estadística */
    int candidatos_validos;
    int reserva;        /* 1 si ningún candidato sirvió y se usó el motivo de reserva */
    float puntos;
} est_info;

#define EST_MAXAP 4
typedef struct {
    uint8_t n;                  /* 2 o 4 apariciones */
    est_motivo ap[EST_MAXAP];
    uint8_t tecnica[EST_MAXAP]; /* la técnica de cada aparición */
    uint8_t hueco[EST_MAXAP];   /* silencio antes de cada aparición (semicorcheas, 0 o 4) */
} est_frase;

/* ------------------------------------------------------------ funciones --- */
int est_semitono(int modo, int g);                    /* semitonos desde la tónica */
int est_midi(const est_ctx *c, int g);                /* nota MIDI del grado g */
int est_grado_mod(int g);                             /* g mod 7, siempre 0..6 */
int est_es_estable(const est_ctx *c, int g);          /* raíz, 3ª o 5ª del acorde */
int est_es_abierto(int g);                            /* 2º, 4º o 6º grado del modo */

void est_generar_motivo(est_rng *r, const est_ctx *c, const est_memoria *mem, est_motivo *out, est_info *info);
float est_puntuar(const est_motivo *m, const est_ctx *c, const est_memoria *mem);
float est_distancia(const est_motivo *a, const est_motivo *b);  /* 0 = iguales .. 1 = nada que ver */
int est_valido(const est_motivo *m, const est_ctx *c);          /* reglas duras */
int est_reajustar(est_motivo *m, const est_ctx *c);             /* §7.6; 0 si no se pudo */
void est_variar(est_rng *r, const est_motivo *m, int tecnica, const est_ctx *c, est_motivo *out);
void est_forzar_final(est_motivo *m, const est_ctx *c, int abierto);
void est_construir_frase(est_rng *r, const est_motivo *m, const est_ctx *c, est_frase *f);
void est_memoria_add(est_memoria *mem, const est_motivo *m);
int est_duracion(const est_motivo *m);                /* desde la primera nota al final de la última */

#endif
