/* SPDX-License-Identifier: MPL-2.0
 * Copyright (c) 2026 los autores de ESTELA
 *
 * ESTELA: canciones (DISENO.md v4: §6.4-6.5, §7.13-7.14, §8.4): armonía por funciones con paleta por canción,
 * bucles de 2 a 6 acordes, bajo con inversiones, lamento y pedales, retardos, cambio de zona tonal y V7; forma de
 * canción; melodías pregunta-respuesta que siguen los acordes, con secuencia barroca, nota repetida, imitación,
 * contramelodía, impulsos de escala y ornamentos al tocar.
 *
 * Mismas reglas que estela_mel.c: solo <stdint.h>, sin stdio, malloc, libm ni double, sin estado global.
 * En el prototipo la canción entera se genera de una vez en una estructura (unos 8 KB); en el firmware se podrá
 * generar sección a sección.
 *
 * Tiempos en semicorcheas desde el comienzo de la canción (compás de 4/4 = 16).
 * Alturas: grado del modo (posición de la letra) + la escala local del acorde que suena (§6.4): así un acorde
 * prestado (IV mayor en eólico, V mayor...) cambia la nota que le corresponde sin cromatismos de paso.
 */
#ifndef ESTELA_CANCION_H
#define ESTELA_CANCION_H

#include <stdint.h>
#include "estela_mel.h"

#define ESC_MAXSEC 8
#define ESC_MAXAB 6           /* acordes de un bucle */
#define ESC_MAXACS 150        /* acordes de toda la canción (0.3.13: 150; en 120 000 canciones, como mucho 105) */
#define ESC_MAXMEL 240        /* notas de melodía de toda la canción (con los impulsos de escala; 0.3.13: 240, máx. medido 163) */
#define ESC_MAXIMI 140        /* notas de la voz de imitación (0.3.13: 140, máx. medido 91) */
#define ESC_MAXCM 96          /* notas de la contramelodía */
#define ESC_MAXMARCAS 80      /* (0.3.13: máx. medido 55) */
#define ESC_FRASE 128         /* una frase = 8 compases: pregunta 4 + respuesta 4 */
#define ESC_MITAD 64
#define ESC_MAXNF 16          /* notas de una frase (pregunta ≤ 7 + respuesta ≤ 7, y ligaduras) */

enum { SEC_INICIO, SEC_ESTROFA, SEC_ESTRIBILLO, SEC_PUENTE, SEC_FINAL, SEC_N };
enum { FUN_CASA = 1, FUN_SOMBRA = 2, FUN_LUZ = 4, FUN_EMPUJE = 8, FUN_SORPRESA = 16 };
enum { COL_NADA, COL_SUS2, COL_SUS4, COL_ADD9, COL_SEPT };       /* COL_SEPT: V7, solo antes de volver a Casa */
enum { FRASE_OPUESTA, FRASE_CELULA, FRASE_SECUENCIA };
enum { PUENTE_SIN, PUENTE_FRAG_A, PUENTE_C };
enum { PEDAL_NO, PEDAL_TONICA, PEDAL_DOMINANTE };
enum { RET_NO, RET_43, RET_98 };                                  /* retardo del pad: sus4 -> 3, 9 -> 8 */
enum { ZONA_NO, ZONA_RELATIVO, ZONA_TONO, ZONA_DOMINANTE };       /* cambio de zona tonal (§6.5; 0.3.4: la dominante) */
enum { VEL_LENTA, VEL_MEDIA, VEL_RAPIDA };                        /* velocidad armónica de la canción */

/* ---- ESTELA 0.3.0, generador v2 (ESTUDIO_generador_v2.md, fase 1) ----
 * El perfil de una canción (un byte, el que guardan el historial y los favoritos): los bits 0-3, el estilo (ESTX_*);
 * los bits 4-5, la variedad (VAR_*). Un perfil 0 o 1 (Etéreo o Pulso, CLASICO) es el generador v1 tal cual: los
 * favoritos de antes, que guardaban 0 o 1, suenan igual. Los estilos nuevos montan sobre uno de los dos de siempre
 * (Hipnótico sobre Pulso; Deriva y Cántico sobre Etéreo): c->estilo sigue siendo EST_ETEREO o EST_PULSO, y lo nuevo
 * va en c->caracter. Las decisiones del v2 tiran de flujos propios (12 la canción, 13 el arreglo), así que lo que
 * el v2 no toca sale como en el v1. */
enum { ESTX_ETEREO, ESTX_PULSO, ESTX_HIPNOTICO, ESTX_DERIVA, ESTX_CANTICO, ESTX_N };
enum { CAR_NO, CAR_HIPNOTICO, CAR_DERIVA, CAR_CANTICO };
enum { VAR_CLASICO, VAR_MEDIO, VAR_AVENTURERO, VAR_N };
/* 0.3.4 (fase 2): el bit 6, que la canción lleva las novedades de la fase 2 (modulaciones y tempo que respira). Lo
 * ponen las canciones nuevas con MEDIO o AVENTURERO; los favoritos guardados antes no lo tienen y suenan igual */
#define ESC_FASE2 0x40
/* 0.3.9: el bit 7, que la canción puede ir en 3/4 (las nuevas con MEDIO o AVENTURERO; las guardadas antes, en 4/4) */
#define ESC_COMPAS 0x80
#define ESC_POLI 0x08                   /* 0.3.10: puede llevar polimetría (el estilo cabe en los bits 0-2) */
enum { METRO_44, METRO_34, METRO_68 };
enum { MOT_LENTO, MOT_INVERTIDO, MOT_RECORTADO, MOT_VOZ, MOT_N };
#define ESC_CB(c) ((c)->cb ? (int)(c)->cb : 16)   /* el compás de una canción (16 si no lo dice) */
#define ESC_PERFIL(estx, var) ((uint8_t)(((estx) & 15) | ((var) & 3) << 4 | ((var) & 3 ? ESC_FASE2 | ESC_COMPAS | ESC_POLI : 0)))
#define ESC_PERFIL_ESTX(p) ((int)((p) & 7) < ESTX_N ? (int)((p) & 7) : ESTX_ETEREO)
#define ESC_PERFIL_VAR(p) ((int)((p) >> 4 & 3) < VAR_N ? (int)((p) >> 4 & 3) : VAR_CLASICO)
#define ESC_ESTX_BASE(e) ((e) == ESTX_PULSO || (e) == ESTX_HIPNOTICO ? EST_PULSO : EST_ETEREO)
#define ESC_PERFIL_BASE(p) ESC_ESTX_BASE(ESC_PERFIL_ESTX(p))
enum { FORMA_ARCO = 5, FORMA_CRECE = 6 };                         /* formas nuevas (las 0-4 son las del v1) */
#define ESC_NFORMAS 7
extern const char *const ESC_NOMBRE_ESTX[ESTX_N];                 /* "ETEREO"... (pantalla) */

/* marcas de la melodía (esc_nota.orn) */
#define ORN_ESCALA 1u         /* nota de un impulso de escala (adorno de enlace, no cuenta como nota del motivo) */
#define ORN_APOY 2u           /* apoyatura antes de la nota (al tocar) */
#define ORN_MORD 4u           /* mordente (al tocar) */
#define ORN_TRINO 8u          /* trino de cadencia (al tocar) */
#define ORN_SCOOP 16u         /* entrada desde abajo (al tocar) */
#define ORN_FADE 32u          /* voz de imitación: compás que se apaga antes del corte */
#define ORN_APOY_ABAJO 64u    /* la apoyatura viene de abajo */
#define ORN_RETARDO 128u      /* contramelodía: nota que es un retardo y resuelve a la siguiente */

/* técnicas, para el resumen y los marcadores */
enum {
    MAR_SECUENCIA, MAR_GANCHO_REP, MAR_ESCALA, MAR_IMITACION, MAR_IMI_CORTE, MAR_CONTRA, MAR_LAMENTO, MAR_ZONA,
    MAR_V7, MAR_RETARDO, MAR_PEDAL_DOM, MAR_N
};

/* Un acorde del vocabulario (§6.4): raíz en semitonos desde la tónica, letra (posición en la escala), calidad */
typedef struct {
    const char *nombre;   /* "i", "bVI", "IV"... (ASCII: b = bemol) */
    uint8_t raiz;         /* semitonos desde la tónica */
    uint8_t letra;        /* 0..6 */
    uint8_t mayor;        /* 1 mayor, 0 menor */
    uint8_t funcion;      /* FUN_* (puede tener dos) */
} esc_tipo_acorde;

typedef struct {
    uint8_t id;
    uint8_t color;
    uint8_t modo;            /* modo de su zona tonal (el de la canción, o el del cambio de zona) */
    uint8_t trans;           /* semitonos de su zona sobre la tónica de la canción (0, 2 o 3) */
} esc_acorde;

typedef struct {             /* un bucle de acordes: 2 a 6 acordes */
    uint8_t n;
    esc_acorde ac[ESC_MAXAB];
    uint8_t compases[ESC_MAXAB];
    uint8_t total;           /* compases del bucle: 4 u 8 */
    uint8_t lamento;         /* 1: bucle de bajo de lamento */
    int8_t bajo[ESC_MAXAB];  /* lamento: nota del bajo (semitonos desde la tónica); -1 = la que toque */
} esc_bucle;

typedef struct {
    int16_t ini;             /* semicorcheas desde el comienzo de la frase (o de la canción, en la melodía final) */
    uint8_t dur;
    int8_t g;                /* grado */
    int8_t semi;             /* semitonos desde la tónica, según la escala local del acorde al empezar */
    uint8_t liga;            /* 1: continúa la nota anterior (nota común mantenida en el cambio de acorde) */
    uint8_t mitad;           /* 0 pregunta, 1 respuesta */
    uint8_t orn;             /* ORN_* */
    uint8_t frase;           /* número de frase en la canción (para los ornamentos: como mucho 2 por frase) */
} esc_nota;

typedef struct {
    uint8_t n;
    esc_nota nt[ESC_MAXNF];
    uint8_t nq;              /* las nq primeras son la pregunta */
    uint8_t tipo;            /* FRASE_OPUESTA, FRASE_CELULA o FRASE_SECUENCIA */
    uint8_t elision;         /* la última nota cae en el primer tiempo de la frase siguiente */
    uint8_t gancho_rep;      /* la célula empieza con la nota repetida (§7.14.6) */
    uint8_t reps;            /* secuencia: repeticiones de la célula */
    float puntos;
} esc_frase;

typedef struct {
    int16_t ini;
    int16_t dur;
    esc_acorde ac;
    uint8_t pedal;           /* PEDAL_* */
    uint8_t inv;             /* 0 raíz en el bajo, 1 la 3ª, 2 la 5ª */
    int8_t bajo;             /* nota del bajo, semitonos desde la tónica de la canción (0..11, con la zona) */
    uint8_t retardo;         /* RET_* */
    uint8_t ret_dur;         /* semicorcheas que dura el retardo antes de resolver */
} esc_evento_acorde;

typedef struct {
    uint8_t tipo;            /* SEC_* */
    uint8_t compases;
    uint8_t pedal;           /* PEDAL_* */
    int16_t ini;             /* semicorcheas */
    uint8_t variante;        /* estribillo final con cadencia (§6.4) */
    uint8_t frases;          /* frases de melodía que suenan */
    uint8_t zona;            /* ZONA_* */
    int8_t resp;             /* 0.3.4: el tempo que respira: décimas de bpm sobre el de la canción al acabar la sección */
} esc_seccion;

typedef struct { uint8_t tipo; int16_t ini; } esc_marca;

/* ---- Arreglo (DISENO v5 §8.5): capas que entran y salen, arpegios, secuencia grave, efectos, percusión ---- */
enum { CAPA_PAD, CAPA_MEL, CAPA_BAJO, CAPA_ARP, CAPA_SEQ, CAPA_RUIDO, CAPA_COSMICO, CAPA_PERC, CAPA_N };
enum { INI_ACORDES, INI_EFECTOS, INI_ARPEGIO, INI_SECUENCIA, INI_PEDAL, INI_N };
enum { ARP_NO, ARP_ACIDO, ARP_PUERTA, ARP_RODANTE, ARP_ECO, ARP_N };       /* estilos de arpegio */
enum { PERC_NO, PERC_LATIDO, PERC_DOBLE, PERC_CAJA, PERC_N };
enum { GOLPE_BOMBO, GOLPE_CLAVES, GOLPE_MARACAS, GOLPE_CONGA, GOLPE_GUIRO, GOLPE_N };
enum { FX_OLAS, FX_VIENTO, FX_SUBIDA, FX_CAIDA, FX_LASER, FX_GORJEO, FX_METEORITOS, FX_SONDA, FX_N };
#define ESC_PASOS 16
#define ESC_MAXFX 96          /* (0.3.13: 64, máx. medido 37; 0.4.1, con más efectos, 96) */

typedef struct {
    uint8_t on;              /* suena en este paso */
    uint8_t tono;            /* 0 raíz (o el bajo), 1 3ª, 2 5ª, 3 octava */
    int8_t oct;              /* -1, 0, +1 octavas */
    uint8_t acento;
    uint8_t slide;           /* se liga a la nota siguiente (portamento, estilo acido) */
    uint8_t largo;           /* pasos que dura (1-2) */
} esc_paso;

typedef struct {
    uint8_t estilo;          /* ARP_* */
    uint8_t base;            /* nota MIDI más grave del registro */
    esc_paso p[ESC_PASOS];
} esc_patron;

typedef struct { uint8_t tipo; int16_t ini; int16_t dur; int8_t nota; uint8_t fuerza; } esc_fx;

typedef struct {
    uint8_t inicio;                         /* INI_*: con qué empieza la canción */
    int8_t desde[ESC_MAXSEC][CAPA_N];       /* compás de la sección en que entra cada capa; -1 = no suena */
    int8_t hasta[ESC_MAXSEC][CAPA_N];       /* compás en que sale (en el Final); 0 = hasta el final de la sección */
    esc_patron arp[2];                      /* 0 estrofa/puente/inicio, 1 estribillo (variante) */
    esc_patron seq;                         /* secuencia grave */
    uint8_t perc;                           /* PERC_* */
    uint16_t golpes[GOLPE_N];               /* patrón de 16 pasos por voz (bit = paso) */
    uint16_t acentos;                       /* pasos acentuados */
    int nfx;
    esc_fx fx[ESC_MAXFX];
    /* 0.2.10: un segundo arpegio, una octava más bajo, que toca en los huecos del primero (síncopa); azar propio
     * (flujo 10), así las canciones sin él no cambian */
    uint8_t contra_en;                      /* CONTRA_*: dónde suena */
    esc_patron contra;
    /* 0.2.12: en algunas de esas, un tercer arpegio una octava por encima del primero, solo en la parte media y
     * medio-final (estrofas, estribillos y puente a partir del 40 % de la canción) */
    uint8_t alto_en;
    esc_patron alto;
    /* 0.2.28 (ESTUDIO_sonidos_arpegios.md): en algunas canciones la secuencia grave repite cada 15 pasos contra los 16
     * del arpegio: se desfasan y vuelven a encontrarse cada 15 compases (azar propio, flujo 11) */
    uint8_t seq15;
    /* 0.3.6 (idea de Carlos, ESTUDIO_cosmicos_arpegios.md §3): la escalera de arpegios. Empieza un arpegio grave que
     * hace de bajo (la voz del contra, con el patrón de un bajo; el bajo largo calla), luego entra el medio (el
     * arpegio de siempre) y, pasada la mitad, el alto (una copia del medio una octava arriba, o el contrapunto del
     * alto); en el final se van al revés. Azar propio (flujo 15): las canciones sin escalera no cambian */
    uint8_t escalera;                       /* ESCALERA_* */
    int16_t esc_g, esc_m, esc_a, esc_afin, esc_mfin;   /* semicorcheas: dónde entra y sale cada uno */
    /* 0.3.10 (idea de Carlos): polimetría. Cada cuántos pasos da la vuelta el arpegio, el grave (contra o escalera)
     * y la secuencia grave, contados desde el principio de la sección (0: el compás). Azar propio (flujo 17) */
    uint8_t ciclo[3];
} esc_arreglo;
enum { ESCALERA_NO, ESCALERA_COPIA, ESCALERA_CONTRA };
enum { CONTRA_NO, CONTRA_ESTRIBILLOS, CONTRA_SIEMPRE };

typedef struct {             /* para comprobar las reglas */
    int notas_ajustadas;     /* notas movidas al reajustar a los acordes reales */
    int notas_quitadas;
    int salto_4a_ok[3];      /* por melodía A, B, C */
    int gancho_ok;
    int puntillo_ok[3];
    int distancia_ab_x100;
    int climax_luz;
    int sorpresas;
    int imi_quitadas;        /* notas de la imitación que no encajaron */
    int retardos_saltados;   /* retardos que se quitaron por chocar con la melodía */
    int resp_amp;            /* 0.3.4: décimas de bpm que sube el tempo hacia el clímax (0: no respira) */
} esc_info;

typedef struct esc_cancion_s {
    uint32_t semilla;
    uint8_t estilo;          /* EST_ETEREO o EST_PULSO (con el v2, el de base del estilo) */
    uint8_t perfil;          /* 0.3.0: ESC_PERFIL(estilo, variedad), el que se pidió (lo guardan los favoritos) */
    uint8_t caracter;        /* 0.3.0: CAR_* (CAR_NO: Etéreo o Pulso) */
    uint8_t gen;             /* 1 o 2: con qué generador salió */
    uint8_t melcar;          /* 0.4.7: el carácter melódico (0 ninguno; 1 + alt + 3 rit) */
    uint8_t tema;            /* 0.3.0: el tema vuelve (el puente lo desarrolla, el final lo recuerda) */
    uint8_t crece;           /* 0.3.0: forma que crece: una capa más en cada sección */
    uint8_t fase2;           /* 0.3.4: 1 si lleva las novedades de la fase 2 (ESC_FASE2 en el perfil) */
    uint8_t cb;              /* 0.3.9: el compás, en semicorcheas: 16 (4/4) o 12 (3/4 y 6/8) */
    uint8_t metro;           /* 0.3.9: METRO_* */
    uint8_t doce;            /* 0.3.12: 12/8 (METRO_68 con la armonía el doble de lenta y el bombo en el 1 y el 3) */
    uint8_t modula;          /* 0.3.4: 1 si la modulación salió del presupuesto de sorpresa (c->zona la dice) */
    uint8_t respira;         /* 0.3.4: 1 si el tempo respira (sec[].resp) */
    uint8_t modo;            /* EST_EOLICO... */
    uint8_t menor;           /* 1 si la tonalidad es menor (eólico, dórico, frigio) */
    uint8_t tonica_pc;       /* 0 = Do */
    uint8_t tonica;          /* nota MIDI de la tónica de la melodía */
    uint8_t bpm;
    uint8_t forma;           /* índice de la forma */
    uint8_t inversion;       /* EST_INV_A / B */
    uint32_t paleta;         /* acordes que puede usar esta canción (bit = id) */
    uint8_t vel_arm;         /* VEL_* */
    uint8_t v7;              /* 1: V7 como último acorde antes de Casa */
    uint8_t zona;            /* ZONA_* (como mucho una por canción) */
    uint8_t imitacion;       /* 1: voz de imitación en los estribillos */
    uint8_t imi_retraso;     /* compases */
    int8_t imi_grados;       /* -7 octava, -4 quinta, -3 cuarta por debajo */
    uint8_t contra;          /* 1: contramelodía en los estribillos */
    uint8_t motivo;          /* 0.3.11: MOT_*, cómo vuelve el tema en el puente */
    uint8_t suite_mov, suite_n; /* 0.4.0 (estudio): movimiento de una suite (suite_n 0: canción suelta) */
    uint8_t cumbre;          /* 0.4.0 (estudio): el movimiento más intenso de la suite */
    uint8_t pedal_cancion;   /* 1: toda la canción sobre una nota pedal (v5): los acordes se montan encima */
    uint8_t nsec;
    esc_seccion sec[ESC_MAXSEC];
    esc_bucle bucle[3];      /* 0 estrofa, 1 estribillo, 2 puente */
    esc_frase per[3];        /* melodías base: 0 A (estrofa), 1 B (estribillo), 2 C (puente: solo pregunta) */
    uint8_t puente_mel;      /* PUENTE_* */
    uint8_t final_mel;       /* 1: fragmento de B en el final */
    uint8_t estribillo_largo;/* 1: el último estribillo alarga la última nota */
    int nacs;
    esc_evento_acorde acs[ESC_MAXACS];
    int nmel;
    esc_nota mel[ESC_MAXMEL];/* ini en semicorcheas desde el comienzo de la canción */
    int nimi;
    esc_nota imi[ESC_MAXIMI];/* voz de imitación (semi desde la tónica; puede ir por debajo) */
    int ncm;
    esc_nota cm[ESC_MAXCM];  /* contramelodía */
    int nmarcas;
    esc_marca marcas[ESC_MAXMARCAS];
    int16_t total;           /* duración en semicorcheas */
    esc_info info;
    esc_arreglo arr;         /* v5 */
} esc_cancion;

extern const esc_tipo_acorde ESC_VOCAB[];
extern const char *const ESC_NOMBRE_SECCION[SEC_N];
extern const char *const ESC_NOMBRE_FORMA[];
extern const char *const ESC_NOMBRE_MARCA[MAR_N];
#define ESC_NVOCAB 20

/* Genera la canción entera de la semilla (flujo de azar 0). estilo: el perfil (ESC_PERFIL; 0 Etéreo y 1 Pulso, del
 * v1, como antes). inversion: A o B. */
extern int esc_compas_forzado;
extern int esc_ciclo[3];         /* 0.3.10 (estudio): el ciclo del arpegio, el contra y la secuencia; 0, el del compás */   /* 0.3.9: el simulador: 12 o 16 fuerza el compás (0: el de la canción) */
extern int esc_perc68;
/* 0.4.0 (estudio, ESTUDIO_suites.md): la suite. Lo que un movimiento hereda del primero: tónica, modo, tempo y el
 * estribillo (acordes y gancho). nmov 0: canción suelta (lo de siempre) */
typedef struct {
    uint8_t mov, nmov;
    uint8_t tonica_pc, modo, bpm;   /* la tonalidad del movimiento y el tempo base de la suite (tranquilos: ese;
                                     * rítmicos, 4/3; la cumbre, 3/2) */
    uint8_t cumbre;          /* 1: este movimiento es la cumbre */
    uint8_t guino;           /* 1: el gancho del primero vuelve en el puente; 2: en el final */
    uint8_t cb0;             /* el compás del primero (el guiño solo si es el mismo) */
    esc_frase tema;          /* el gancho del primer movimiento (su estribillo) */
} esc_suite_t;
extern esc_suite_t esc_suite;
extern int esc_mas_fx;           /* 0.4.1 (estudio): 1, más efectos */
extern int esc_mel3;             /* 0.4.7: el carácter melódico y la elección entre las buenas (A + B) */
extern int esc_motivo;           /* 0.3.11: el simulador fuerza el desarrollo del tema (0: el de la canción; 1-4: MOT_* + 1) */
void esc_generar(uint32_t semilla, int estilo, int inversion, esc_cancion *c);
int esc_tonica_de(uint32_t semilla);            /* ESTELA 0.2.22: la tónica de esa semilla (0 = Do) */

/* Interpretación (flujo 1, al tocar): marca ornamentos (apoyatura, mordente, trino de cadencia) y entradas desde
 * abajo en la melodía. Como mucho 2 ornamentos por frase, nunca en notas cortas. */
void esc_interpretar(esc_cancion *c, est_rng *r);

/* Escala local (7 alturas, semitonos desde la tónica de la canción, con la zona) del acorde */
void esc_escala_local(const esc_cancion *c, esc_acorde a, uint8_t esc[7]);
/* Tonos del acorde como semitonos desde la tónica (0..11, con la zona); devuelve cuántos (3 o 4) */
int esc_tonos(esc_acorde a, uint8_t pcs[4]);
/* 0.3.4: el tempo que respira en el instante t: décimas de bpm sobre c->bpm (0 si no respira) */
int esc_resp_en(const esc_cancion *c, int t);
/* El acorde que suena en el instante t de la canción */
const esc_evento_acorde *esc_acorde_en(const esc_cancion *c, int t);
/* Semitonos (desde la tónica) del grado g con la escala local del acorde que suena en t */
int esc_semi_grado(const esc_cancion *c, int t, int g);

/* ---- Arreglo (estela_arreglo.c, flujo de azar 2). esc_generar lo llama al final. ---- */
void esc_arreglar(esc_cancion *c);
/* 1 si la capa suena en el instante t (semicorcheas) */
int esc_capa_activa(const esc_cancion *c, int capa, int t);
/* Nota del arpegio (voz 0) o de la secuencia grave (voz 1) que empieza en la semicorchea t: devuelve la nota MIDI
 * o 0 si no suena; vel (1-127), dur en semicorcheas, slide (1: ligada a la siguiente). Nunca choca con la melodía
 * (2ª menor, 7ª mayor ni tritono) ni con un retardo del pad. */
int esc_nota_arreglo(const esc_cancion *c, int voz, int t, int *vel, int *dur, int *slide);   /* voz 0 arpegio, 1 secuencia, 2 contra (0.2.10), 3 alto (0.2.12) */
/* Golpes de percusión en la semicorchea t: devuelve cuántos (0-GOLPE_N); golpe[] = GOLPE_*, vel[] 1-127 */
int esc_golpes(const esc_cancion *c, int t, uint8_t *golpe, uint8_t *vel);
extern const char *const ESC_NOMBRE_INICIO[INI_N];
extern const char *const ESC_NOMBRE_ARP[ARP_N];
extern const char *const ESC_NOMBRE_PERC[PERC_N];
extern const char *const ESC_NOMBRE_FX[FX_N];
extern const char *const ESC_NOMBRE_CAPA[CAPA_N];

#endif
