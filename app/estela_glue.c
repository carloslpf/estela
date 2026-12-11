/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 los autores de ESTELA */
/* ESTELA 0.1.1: el lado del hilo principal de la canción (DISENO.md §8.4, §9.2) y del guardián de CPU. Parte del
 * build unidad (app.c), antes de ui.c.
 *
 * Dos canciones en memoria: la que suena y la siguiente, ya generada. Generar lleva tiempo (en el PC, de 1 a 25 ms;
 * en el FM-1 [no verificado], quizá diez o veinte veces más): se hace aquí, nunca en el audio, y la canción que
 * suena no se toca hasta que el render ha cogido la nueva. La semilla de la primera es fija en 0.1.1 (la de la
 * canción 1 de las de prueba v5, para poder compararlas); cada siguiente sale de la anterior (flujo 7).
 *
 * 0.2.1: Etéreo o Pulso (§8.1): la primera es Etéreo; tras una Etéreo, la siguiente es Pulso con P 0,6 (flujo 8 de
 * su semilla); tras una Pulso, siempre Etéreo (nunca dos Pulso seguidas). */
#include "estela_cancion.h"

#define EST_SEMILLA0 0x4806B9BCu
static esc_cancion est_buf[2];
static int est_cur;                             /* el búfer que suena */
static uint8_t est_lista, est_esperando;        /* la siguiente está generada; el render aún no cogió la última */
static uint32_t est_semilla, est_semilla_sig;   /* la que suena y la siguiente */
static uint8_t est_estilo, est_estilo_sig;      /* el perfil (0.3.0: ESC_PERFIL; 0 Etéreo y 1 Pulso del v1) */
static uint32_t est_semilla_ant;                /* 0.2.19: la de antes (el simulador: ¿la nueva es de la cadena?) */
static uint16_t est_n;                          /* 0.2.7: canciones que han empezado tras la primera (el Salto) */

/* ESTELA 0.2.19 (Carlos): las canciones al azar. Antes la siguiente salía siempre de la anterior (flujo 7), así que
 * tras la primera venían siempre las mismas (las de las pruebas). Ahora cada siguiente es una semilla nueva, del reloj
 * fino (plat_ticks24) y la semilla que suena; EDIT, además, la saca en el momento de pulsar. La cadena fija queda para
 * el simulador (est_cadena, el guion "cadena 0/1"; por defecto 1, para que los guiones de escucha den las mismas). */
#ifdef PLAT_HOST
static uint8_t est_cadena = 1;
#else
static const uint8_t est_cadena = 0;
#endif
static uint32_t est_semilla_nueva(uint32_t ruido);
static void hs_poner(uint32_t s, uint8_t e);
static uint32_t est_siguiente(uint32_t s)
{
    est_rng r;
    if (!est_cadena)
        return est_semilla_nueva(plat_ticks24() ^ plat_ms() << 8);
    est_rng_init(&r, s, 7u);
    return est_rnd(&r);
}

static uint8_t est_fijada;                      /* 0.2.22: la siguiente la puso est_viajar (no se rehace) */
static uint8_t est_pref;                        /* 0.2.22 (Carlos): ALGO, el estilo de las siguientes: 0 al azar */
/* ESTELA 0.3.0: el generador v2 (ESTUDIO_generador_v2.md). La variedad, de Ajustes (proj.variedad: 0 MEDIO,
 * 1 AVENTURERO, 2 CLASICO, para que lo guardado antes, que trae 0, ya use el v2) */
static int est_variedad(void) { return (proj.variedad % 3u + 1u) % 3u; }
static void est_variedad_poner(int v) { proj.variedad = (uint8_t)((v + 2) % 3); }
/* el perfil de la siguiente (ESC_PERFIL: el estilo y la variedad). Al azar: tras una Pulso (o Hipnótica), siempre
 * una Etérea (o Deriva, o Cántico); tras una Etérea, Pulso con P 0,6 (flujo 8, como en el v1). Con el v2, una parte
 * de las Pulso son Hipnóticas y una de las Etéreas, Deriva o Cántico (flujo 13: lo del v1 no cambia). ALGO: 1-5, el
 * estilo fijo (ESTX + 1) */
static uint8_t est_estilo_de(uint32_t s, uint8_t anterior)
{
    est_rng r;
    const int var = est_variedad();
    int e;
    if (est_pref && est_pref <= ESTX_N)
        return ESC_PERFIL(est_pref - 1, var);
    if (ESC_PERFIL_BASE(anterior) == EST_PULSO) {
        e = ESTX_ETEREO;
    } else {
        est_rng_init(&r, s, 8u);
        e = est_frand(&r) < 0.6f ? ESTX_PULSO : ESTX_ETEREO;
    }
    if (var != VAR_CLASICO) {
        const float q = var == VAR_MEDIO ? 0.15f : 0.25f, x = (est_rng_init(&r, s, 13u), est_frand(&r));
        if (e == ESTX_PULSO && x < 2.0f * q)
            e = ESTX_HIPNOTICO;
        else if (e == ESTX_ETEREO && x < q)
            e = ESTX_DERIVA;
        else if (e == ESTX_ETEREO && x < 2.0f * q)
            e = ESTX_CANTICO;
    }
    return ESC_PERFIL(e, var);
}

/* ESTELA 0.3.0.1 (Carlos: al girar ALGO varias veces, el menú iba a saltos): cambiar el estilo o la Variedad ya no
 * rehace la siguiente canción en cada paso del mando (generarla en el aparato lleva su rato y frenaba la pantalla):
 * se apunta y se rehace una vez, 0,8 s después del último paso (o antes, si la canción se acaba) */
static uint8_t est_rehacer;
static uint32_t est_rehacer_t;
static void est_rehacer_pedir(void)
{
    est_rehacer = 1;
    est_rehacer_t = plat_ms();
}

/* 0.4.7: la canción (o la suite) de un favorito guardado antes de la 0.4.7 se genera sin el carácter melódico, para
 * que suene como cuando se guardó (también al volver a ella por el historial o en sus movimientos) */
static uint32_t est_sin_mel3;
static void est_mel3_para(uint32_t s, uint32_t sui)
{
    esc_mel3 = !(est_sin_mel3 && (s == est_sin_mel3 || (sui && sui == est_sin_mel3)));
}
/* ESTELA 0.4.2 (ESTUDIO_suites.md; Carlos: "homogeneo ... pero que haya contrastes entre una parte y otra"). Una suite
 * de 3 movimientos: cada uno con su estilo (siempre uno tranquilo y uno rítmico), su melodía y su estribillo; los
 * rítmicos, enérgicos, y uno de ellos la cumbre. La unen la tonalidad (el central, a menudo en la relativa o la
 * dominante), los tempos emparentados y el gancho del primero, que vuelve como guiño en el puente del segundo y al
 * final del tercero. Todo sale de la semilla de la suite (flujo 19): la semilla del primer movimiento es la de la
 * suite y la de los demás sale de ella, así que la misma suite suena siempre igual (favoritos, historial).
 * ALGO elige (0.4.2.1, Carlos: "seria mejor poner NO de entrada"): AL AZAR, sin suites (lo de siempre); SUITES, todo
 * suites; A VECES SUITE (en Medio, 1 de cada 10 canciones empieza una suite; en Aventura, 1 de cada 4); o un estilo
 * fijo (sin suites). En Clásico, nunca */
#define PREF_SUITE (ESTX_N + 1)
#define PREF_AVECES (ESTX_N + 2)
static uint32_t est_sui, est_sui_sig;           /* la suite de la que suena y de la siguiente (0: canción suelta) */
static uint8_t su_estx[4], su_n, su_cumbre, su_ton, su_modo, su_bpm, su_cb0;   /* su_n: 3, o 4 con el epílogo */
static int8_t su_trans;                         /* el central: 0, +3 (relativa mayor) o +7 (dominante) */
static uint32_t su_tema_de;                     /* de qué suite es su_tema (el gancho del primero) */
static esc_frase su_tema;
static void est_suite_plan(uint32_t semilla, int var)
{
    /* las formas: sube (T T R*), escalera (T R R*), baja (R* T T), valle (R T R*), cumbre en medio (T R* T) */
    static const uint8_t FORMA[5][3] = {{0, 0, 2}, {0, 1, 2}, {2, 0, 0}, {1, 0, 2}, {0, 2, 0}};   /* 0 tranquilo, 1 rítmico, 2 cumbre */
    static const uint8_t TRANQ[3] = {ESTX_ETEREO, ESTX_DERIVA, ESTX_CANTICO}, RITMO[2] = {ESTX_PULSO, ESTX_HIPNOTICO};
    static const uint8_t MODOS[3] = {EST_EOLICO, EST_DORICO, EST_EOLICO};
    est_rng r;
    int f, k, t0, r0;
    est_rng_init(&r, semilla, 19u);
    f = est_irand(&r, 5);
    t0 = est_irand(&r, 3);
    r0 = est_irand(&r, 2);
    for (k = 0; k < 3; k++) {
        if (FORMA[f][k] == 0) su_estx[k] = TRANQ[t0], t0 = (t0 + 1 + est_irand(&r, 2)) % 3;
        else su_estx[k] = RITMO[r0], r0 ^= 1;
        if (FORMA[f][k] == 2) su_cumbre = (uint8_t)k;
    }
    su_ton = (uint8_t)est_irand(&r, 12);
    su_modo = MODOS[est_irand(&r, 3)];
    su_bpm = (uint8_t)(62 + est_irand(&r, 11));         /* 62-72: los tranquilos; rítmicos 93-108; la cumbre 103-120 */
    {
        const float x = est_frand(&r);
        su_trans = (int8_t)(x < 0.35f && su_modo == EST_EOLICO ? 3 : x < 0.75f ? 7 : 0);
    }
    /* 0.4.3 (Carlos: "lo de suite a 4 en aventura me parece bien"): en Aventura, la mitad de las suites que acaban en
     * la cumbre llevan un cuarto movimiento, un epílogo tranquilo (Etéreo o Deriva, el que no haya sonado ya si se
     * puede). Las tiradas van al final: los tres primeros no cambian */
    su_n = 3;
    {
        const float x = est_frand(&r);
        const int y = est_irand(&r, 2);
        if (var == VAR_AVENTURERO && FORMA[f][2] == 2 && x < 0.5f) {
            uint8_t e = y ? ESTX_DERIVA : ESTX_ETEREO;
            if (e == su_estx[0] || e == su_estx[1]) e = e == ESTX_DERIVA ? ESTX_ETEREO : ESTX_DERIVA;
            su_estx[3] = e;
            su_n = 4;
        }
    }
}
static uint32_t est_mov_semilla(uint32_t sui, int m) /* la semilla del movimiento m */
{
    uint32_t z = sui + 0x9E3779B9u * (uint32_t)m;
    if (!m)
        return sui;
    z = (z ^ (z >> 16)) * 0x85EBCA6Bu;
    z = (z ^ (z >> 13)) * 0xC2B2AE35u;
    return z ^ (z >> 16);
}
static uint8_t est_mov_perfil(uint32_t sui, int m, int var) /* el perfil del movimiento m (con la variedad var) */
{
    if (var == VAR_CLASICO) var = VAR_MEDIO;
    est_suite_plan(sui, var);
    return (uint8_t)ESC_PERFIL(su_estx[m % 4], var);
}
/* el movimiento m de la suite sui, con el perfil p, en c. El primero deja el gancho; para otro, si el gancho no es
 * de esta suite (tras un viaje del historial o del Registro), antes se genera el primero en el mismo búfer */
static void est_gen_mov(uint32_t sui, int m, uint8_t p, esc_cancion *c)
{
    if (m > 0 && su_tema_de != sui)
        est_gen_mov(sui, 0, est_mov_perfil(sui, 0, ESC_PERFIL_VAR(p)), c);
    est_suite_plan(sui, ESC_PERFIL_VAR(p));
    esc_suite.mov = (uint8_t)m;
    esc_suite.nmov = su_n;
    esc_suite.cumbre = (uint8_t)(m == su_cumbre ? 2 : ESC_ESTX_BASE(su_estx[m]) == EST_PULSO);   /* 2 cumbre, 1 rítmico enérgico */
    esc_suite.bpm = su_bpm;
    esc_suite.tonica_pc = (uint8_t)((su_ton + (m == 1 ? su_trans : 0)) % 12);
    esc_suite.modo = (uint8_t)(m == 1 && su_trans == 3 ? EST_JONICO : su_modo);
    esc_suite.guino = (uint8_t)(m == 1 ? 1 : m == su_n - 1 ? 2 : 0);   /* el gancho: en el puente del 2.º y al final del último */
    esc_suite.cb0 = su_cb0;
    esc_suite.tema = su_tema;
    est_mel3_para(est_mov_semilla(sui, m), sui);
    esc_generar(est_mov_semilla(sui, m), p, EST_INV_A, c);
    if (m == 0) {
        su_tema = c->per[1];
        su_cb0 = c->cb;
        su_tema_de = sui;
    }
    esc_suite.nmov = 0;
    esc_suite.cumbre = 0;
}
/* ¿empieza una suite con la semilla s? */
static int est_suite_toca(uint32_t s)
{
    est_rng r;
    const int var = est_variedad();
    if (var == VAR_CLASICO || (est_pref != PREF_SUITE && est_pref != PREF_AVECES))
        return 0;
    if (est_pref == PREF_SUITE)
        return 1;
    if (est_cadena)                             /* (el simulador: la cadena fija no cambia; "algo 6" las fuerza) */
        return 0;
    est_rng_init(&r, s, 21u);
    return est_frand(&r) < (var == VAR_MEDIO ? 0.10f : 0.25f);
}

static void est_preparar(void)                  /* la siguiente, en el otro búfer */
{
    const esc_cancion *c = &est_buf[est_cur];
    esc_cancion *n = &est_buf[est_cur ^ 1];
    if (est_sui && c->suite_n && c->suite_mov + 1 < c->suite_n && est_variedad() != VAR_CLASICO &&
        (est_pref == PREF_SUITE || est_pref == PREF_AVECES)) {   /* el movimiento siguiente */
        const int m = c->suite_mov + 1;
        est_sui_sig = est_sui;
        est_semilla_sig = est_mov_semilla(est_sui, m);
        est_estilo_sig = est_mov_perfil(est_sui, m, ESC_PERFIL_VAR(c->perfil));
        est_gen_mov(est_sui, m, est_estilo_sig, n);
    } else {
        est_semilla_sig = est_siguiente(est_semilla);
        if (est_suite_toca(est_semilla_sig)) {  /* empieza una suite */
            est_sui_sig = est_semilla_sig;
            est_estilo_sig = est_mov_perfil(est_sui_sig, 0, est_variedad());
            est_gen_mov(est_sui_sig, 0, est_estilo_sig, n);
        } else {
            est_sui_sig = 0;
            est_estilo_sig = est_estilo_de(est_semilla_sig, est_estilo);
            est_mel3_para(est_semilla_sig, 0);
            esc_generar(est_semilla_sig, est_estilo_sig, EST_INV_A, n);
        }
    }
    est_lista = 1;
}

/* la escala del proyecto (pantalla y luces de las teclas) sigue a la canción: tónica y modo; los modos de ESTELA y
 * los de AMB-1 van en el mismo orden (jónico, dórico, frigio, lidio, mixolidio, eólico) */
static void est_escala(void)
{
    const esc_cancion *c = &est_buf[est_cur];
    static uint32_t tempo_de;                   /* 0.2.2: el tempo de cada canción nueva, también en la pantalla y el mando */
    if (tempo_de != est_semilla + 1u) {
        tempo_de = est_semilla + 1u;
        if (c->bpm)
            proj.par[P_TEMPO] = c->bpm;
    }
    if (proj.par[P_ROOT] == c->tonica_pc && proj.par[P_MODE] == c->modo)
        return;
    proj.par[P_ROOT] = c->tonica_pc;
    proj.par[P_MODE] = c->modo;
    proj.pool = EN_MODE_POOL[c->modo];
    en_set(P_ROOT, c->tonica_pc);
    en_set(P_MODE, c->modo);
    en_pool(proj.pool);
}

static void estela_init(void)                   /* tras cargar el proyecto */
{
    en_set_clock(plat_ticks24);                 /* 0.1.2: el medidor por partes (Setup) */
    est_cur = 0;
    est_semilla = EST_SEMILLA0;
    est_estilo = EST_ETEREO;
    esc_generar(est_semilla, EST_ETEREO, EST_INV_A, &est_buf[0]);
    en_song(&est_buf[0]);
    est_escala();
    hs_poner(est_semilla, est_estilo);          /* 0.2.20 */
    est_preparar();
}

/* la carga del audio, para el guardián y la página Setup: en el simulador es la del ordenador y no dice nada del
 * FM-1, así que allí vale 0 salvo que un guion la ponga ("load N"): el guardián no actúa solo y el audio se repite */
#ifdef PLAT_HOST
static uint32_t est_carga_host;
static uint32_t est_carga(void) { return est_carga_host; }
#else
static uint32_t est_carga(void) { return plat_cpu_pct(); }
#endif

/* ESTELA 0.2.8: el Registro. Viajar a una canción: se genera en el búfer de la siguiente (que el render no lee) y se
 * pasa a ella como con EDIT; desde ella sigue la cadena de siguientes. -1: todavía se está entregando la anterior */
static int8_t hs_ir = -1;                       /* 0.2.20: el historial: a qué fila se viaja (-1: a una nueva) */
static int est_viajar_mov(uint32_t s, uint8_t estilo, uint32_t sui, int m)   /* 0.4.2: sui, la suite (0: suelta) */
{
    if (est_esperando)
        return -1;
    hs_ir = -1;
    est_fijada = 1;
    est_sui_sig = sui;
    est_semilla_sig = sui ? est_mov_semilla(sui, m) : s;
    est_estilo_sig = estilo;
    if (sui)
        est_gen_mov(sui, m, estilo, &est_buf[est_cur ^ 1]);
    else {
        est_mel3_para(s, 0);
        esc_generar(s, estilo, EST_INV_A, &est_buf[est_cur ^ 1]);
    }
    est_lista = 1;
    en_next();
    return 0;
}
static int est_viajar(uint32_t s, uint8_t estilo) { return est_viajar_mov(s, estilo, 0, 0); }
/* una canción nueva desde la semilla s (EDIT): suelta o, si toca, el primer movimiento de una suite */
static int est_nueva(uint32_t s)
{
    if (est_suite_toca(s))
        return est_viajar_mov(s, est_mov_perfil(s, 0, est_variedad()), s, 0);
    return est_viajar(s, est_estilo_de(s, est_estilo));
}

/* ESTELA 0.2.20 (Carlos): el historial. Las últimas 8 canciones que han sonado; OCT- vuelve a la anterior, OCT+
 * avanza (y desde la última, una nueva, como EDIT). Volver no añade filas; una canción nueva desde en medio corta
 * las de delante, como el "atrás" de un navegador. */
#define HS_N 8
static uint32_t hs_sem[HS_N], hs_sui[HS_N];    /* 0.4.2: y su suite (0: suelta) y el movimiento */
static uint8_t hs_est[HS_N], hs_mov[HS_N], hs_n, hs_pos;
static void hs_poner(uint32_t s, uint8_t e)
{
    int i;
    if (hs_n && hs_pos + 1 < hs_n)
        hs_n = (uint8_t)(hs_pos + 1);
    if (hs_n == HS_N) {
        for (i = 1; i < HS_N; i++)
            hs_sem[i - 1] = hs_sem[i], hs_est[i - 1] = hs_est[i], hs_sui[i - 1] = hs_sui[i], hs_mov[i - 1] = hs_mov[i];
        hs_n--;
    }
    hs_sem[hs_n] = s;
    hs_est[hs_n] = e;
    hs_sui[hs_n] = est_sui;
    hs_mov[hs_n] = est_sui ? est_buf[est_cur].suite_mov : 0;
    hs_pos = hs_n++;
}
static int est_historial(int d)                 /* d -1 o +1: la fila (>= 0), -1 un momento, -2 no hay */
{
    int t = (int)hs_pos + d;
    if (t < 0 || t >= hs_n)
        return -2;
    if (est_viajar_mov(hs_sem[t], hs_est[t], hs_sui[t], hs_mov[t]))
        return -1;
    hs_ir = (int8_t)t;
    return t;
}

static uint32_t est_semilla_nueva(uint32_t ruido)   /* splitmix: del reloj y la semilla de ahora */
{
    uint32_t z = est_semilla + 0x9E3779B9u * (ruido | 1u);
    z = (z ^ (z >> 16)) * 0x85EBCA6Bu;
    z = (z ^ (z >> 13)) * 0xC2B2AE35u;
    return z ^ (z >> 16);
}

static void estela_frame(void)                  /* cada cuadro del hilo principal */
{
    en_load(est_carga(), plat_ms());
    if (est_rehacer && (en_song_done || plat_ms() - est_rehacer_t >= 800u)) {   /* 0.3.0.1 */
        est_rehacer = 0;
        if (est_lista && !est_esperando && !est_fijada)
            est_preparar();
    }
    if (est_esperando) {
        if (en_song_done)
            return;                             /* el render aún no ha cogido la nueva */
        est_esperando = 0;
        est_preparar();                         /* ahora sí: la siguiente en el búfer que quedó libre */
        return;
    }
    if (en_song_done && est_lista) {
        est_cur ^= 1;
        est_fijada = 0;
        est_semilla_ant = est_semilla;
        est_semilla = est_semilla_sig;
        est_estilo = est_estilo_sig;
        est_sui = est_sui_sig;
        if (hs_ir >= 0)                         /* 0.2.20: una del historial: no se añade */
            hs_pos = (uint8_t)hs_ir;
        else
            hs_poner(est_semilla, est_estilo);
        hs_ir = -1;
        est_n++;
        est_lista = 0;
        est_esperando = 1;
        en_song(&est_buf[est_cur]);
    }
    est_escala();
}
