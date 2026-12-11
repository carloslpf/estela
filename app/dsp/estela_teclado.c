/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 Carlos Lopez-Paez */
/* ESTELA 0.2.21 (Carlos): tocar encima. Las teclas del FM-1 (y las notas MIDI que llegan por el canal 1) tocan una
 * voz propia sobre la canción; la nota ya llega ajustada a la escala que suena (ui.c, tk_ajustar), así que no
 * desafina. La voz: una sierra suave por un paso bajo (SVF), ataque de 40 ms y una cola larga de 1,5 s, con mucho
 * eco y reverb: un lead de sintetizador espacial, sin campana. Cuatro voces; la quinta nota quita la más vieja.
 * MIDI canal 12. Incluido en amb.c después del arpegio; el bucle de muestras, en la RAM.
 *
 * 0.2.30 (Carlos): su canal en la Mezcla (TECLADO): nivel (PRESETS), sonido, brillo y eco. Cuatro sonidos: SIERRA (el
 * de antes), ORGANO (cuadrada con su octava, ataque corto), SUAVE (triángulo, ataque y cola más lentos) y PULSO
 * (un pulso estrecho que se ensancha despacio).
 *
 * 0.4.8 (Carlos: "que se pudiera elegir entre mas sonidos" y la octava): cuatro más. SOLISTA (Carlos: en lugar de
 * una campana, "no encaja en la tematica"; y luego: "me suena a campana"): el lead analógico de época como lo
 * describen las recetas de ese sonido: dos pulsos estrechos (33 %) desafinados un 0,6 % (el grosor de unísono), un
 * paso bajo resonante casi fijo (~2,5 kHz) con un golpe de filtro muy corto (80 ms), sostenido entero y cola larga
 * (1,6 s), un phaser lento (dos pasa-todo) y el eco de cinta. Luego (Carlos: un sintetizador semimodular de la época
 * sin cables, "solo toco uno o dos parametros"): su camino de fábrica, osciladores -> paso bajo de 4 polos (24 dB,
 * dos SVF en serie) -> amplificador. Y por fin, medido en una grabación de referencia que pasó Carlos (solo para
 * medir; no se guarda nada de ella): armónicos que caen deprisa desde el 3.º (corte bajo, ~3 veces la nota, sin pico
 * de resonancia), algo más de impares que de pares, el 2.º casi tan fuerte como la nota (una octava encima), ataque
 * suave de 20-50 ms sin golpe de filtro, altura muy quieta (±3 cents a ~4,5 Hz) y sin glide. Así: un pulso casi
 * cuadrado (45 %) y una sierra una octava encima (0,35, un 0,3 % alta), el paso bajo de 4 polos poco resonante en
 * 3,2 veces la nota, ataque 30 ms, cola 1,2 s, ese temblor leve, un phaser suave y el eco; PIANO (FM 1:1, eléctrico:
 * un golpe brillante que se apaga), CUERDAS (dos sierras desafinadas ±0,4 %, ataque lento) y FLAUTA (seno con soplo:
 * ruido filtrado que sigue a la envolvente). OCTAVA: -2..+2 (en_tk_oct), solo la altura; el MIDI manda la tecla. */

#define TK_N 4
typedef struct {
    float ph, inc, idt, s1, s2, env, tgt, f, pl, pr, ph2;
    float mph, mi;                              /* 0.4.8: la moduladora de la FM y su índice (el solista: su filtro, 0..1);
                                                 * ph2, la otra sierra */
    float fb, z1, z2, s3, s4, inc0, vt;                   /* 0.4.8, el solista: su corte, el phaser (dos pasa-todo) y la
                                                 * segunda mitad de su filtro de 4 polos */
    uint32_t rs;                                /* 0.4.8: el soplo de la flauta */
    uint8_t nota, edad;
} tk_t;
static tk_t tk[TK_N];
static uint8_t tk_reloj;
static float tk_ka, tk_kr;                      /* por muestra: el ataque y la cola */
volatile uint8_t en_tk_n;                       /* las que suenan (el simulador y la pantalla) */
volatile float en_tk_nivel;                     /* 0.4.8: su nivel, para la barra de la Mezcla (como en_capa) */
#define TK_NSON 8
#define TK_SOLISTA 4
#define TK_PIANO 5
#define TK_CUERDAS 6
#define TK_FLAUTA 7

static void tk_contar(void)
{
    int k, c = 0;
    for (k = 0; k < TK_N; k++)
        c += tk[k].tgt > 0.0f;
    en_tk_n = (uint8_t)c;
}

static void tk_on(int n, int vel)
{
    static const float PAN[TK_N] = {-0.35f, 0.35f, -0.12f, 0.12f};
    int k, v = -1;
    float fc, pn;
    {                                           /* 0.2.30: el ataque y la cola, según el sonido */
        static const float AT[TK_NSON] = {0.04f, 0.012f, 0.18f, 0.03f, 0.012f, 0.003f, 0.35f, 0.06f},
                           RE[TK_NSON] = {1.5f, 0.9f, 2.5f, 1.4f, 1.2f, 1.2f, 2.0f, 0.8f};
        const int c = tk_son % TK_NSON;
        tk_ka = 1.0f - fm_expf(-1.0f / (AT[c] * EN_SR));
        tk_kr = 1.0f - fm_expf(-1.0f / (RE[c] * EN_SR));
    }
    for (k = 0; k < TK_N && v < 0; k++)         /* la misma nota: se vuelve a tocar en su voz */
        if (tk[k].nota == n && tk[k].env > 1e-4f)
            v = k;
    for (k = 0; k < TK_N && v < 0; k++)         /* una libre */
        if (tk[k].tgt == 0.0f && tk[k].env < 1e-3f)
            v = k;
    if (v < 0) {                                /* la más vieja */
        v = 0;
        for (k = 1; k < TK_N; k++)
            if ((uint8_t)(tk_reloj - tk[k].edad) > (uint8_t)(tk_reloj - tk[v].edad))
                v = k;
    }
    if (tk[v].tgt > 0.0f && tk[v].nota != n)
        midi(0x8B, tk[v].nota, 0);
    tk[v].nota = (uint8_t)n;
    tk[v].edad = tk_reloj++;
    {
        const int m = n + 12 * tk_oct, son = tk_son % TK_NSON;   /* 0.4.8: la octava */
        const float hz = mtof((float)(m < 24 ? 24 : m > 108 ? 108 : m));
        static const float FK[TK_NSON] = {4.0f, 4.0f, 4.0f, 4.0f, 5.0f, 8.0f, 3.0f, 3.0f},
                           FC[TK_NSON] = {2600.0f, 2600.0f, 2600.0f, 2600.0f, 3200.0f, 5000.0f, 2200.0f, 2400.0f};
        tk[v].inc = hz * (1.0f / EN_SR);
        tk[v].idt = 1.0f / tk[v].inc;
        tk[v].mi = son == TK_PIANO ? 1.6f : 0.0f;
        tk[v].inc0 = tk[v].inc, tk[v].vt = 0.0f;
        if (son == TK_PIANO)
            tk[v].ph = tk[v].mph = 0.0f;        /* el golpe, siempre igual */
        if (!tk[v].rs)
            tk[v].rs = 0x9E3779B9u * (uint32_t)(v + 1);
        fc = fm_minf(hz * FK[son], FC[son]) * bri_k * tk_bk;   /* oscura en lo agudo; el Brillo del Viaje (0.2.30: y el suyo) */
        tk[v].fb = fc;
    }
    tk[v].f = 2.0f * fm_sin_pi(FM_PI * fm_minf(fc * (1.0f / EN_SR), 0.12f));
    tk[v].tgt = 0.25f + 0.75f * (float)vel * (1.0f / 127.0f);
    pn = en_tu ? 0.25f * PAN[v] : PAN[v];        /* 0.4.9: con "Tu", el teclado es la melodía: al centro */
    tk[v].pl = fm_cosf((pn + 1.0f) * (FM_PI / 4.0f));
    tk[v].pr = fm_sinf((pn + 1.0f) * (FM_PI / 4.0f));
    midi(0x9B, (uint32_t)n, (uint32_t)vel);
    tk_contar();
}

static void tk_off(int n)
{
    int k;
    for (k = 0; k < TK_N; k++)
        if (tk[k].nota == n && tk[k].tgt > 0.0f) {
            tk[k].tgt = 0.0f;
            midi(0x8B, (uint32_t)n, 0);
        }
    tk_contar();
}

static void tk_quiet(void)
{
    int k;
    for (k = 0; k < TK_N; k++)
        tk[k].env = tk[k].tgt = 0.0f, tk[k].s1 = tk[k].s2 = 0.0f;
    en_tk_n = 0;
}

EN_RAM static void tk_kernel(uint32_t n, int k, float g)
{
    tk_t *a = &tk[k];
    uint32_t j;
    float ph = a->ph, s1 = a->s1, s2 = a->s2, env = a->env, ph2 = a->ph2;
    const float inc = a->inc, idt = a->idt, f = a->f, tgt = a->tgt, c = tgt > env ? tk_ka : tk_kr, pl = a->pl * g,
                pr = a->pr * g, eco = en_tu ? 0.55f * mel_eco * tk_eco : 0.5f * tk_eco,
                rev = en_tu ? 0.45f : 0.6f;     /* 0.4.9: con "Tu", el eco y la reverb de la melodía */
    const uint8_t son = (uint8_t)(tk_son % TK_NSON);
    float mph = a->mph;
    uint32_t rs = a->rs;
    const float mi = a->mi, minc = inc, q = son == TK_SOLISTA ? 0.8f : 0.9f;   /* (el solista: poca, medida) */
    float z1 = a->z1, z2 = a->z2, s3 = a->s3, s4 = a->s4;
    const float apc = 0.55f + 0.35f * sine(ar_lfo * 0.6f);   /* 0.4.8: el phaser del solista, lento */
    const float pw = 0.5f - 0.35f * (0.5f + 0.5f * sine(ar_lfo * 1.5f));   /* el pulso: el LFO de los arpegios */
    for (j = 0; j < n; j++) {
        float x, hp;
        if (son == 1u || son == 3u) {           /* 0.2.30: órgano (cuadrada y su octava) o pulso */
            float p2 = ph + (son == 3u ? pw : 0.5f);
            if (p2 >= 1.0f)
                p2 -= 1.0f;
            x = 0.7f * (blep_saw_i(ph, inc, idt) - blep_saw_i(p2, inc, idt));
            if (son == 1u) {
                x = 0.65f * x + 0.4f * sine(ph2);
                ph2 += inc + inc;
                if (ph2 >= 1.0f)
                    ph2 -= 1.0f;
            }
        } else if (son == 2u) {                 /* 0.2.30: suave: triángulo */
            x = 1.1f * (ph < 0.5f ? 4.0f * ph - 1.0f : 3.0f - 4.0f * ph);
        } else if (son == TK_SOLISTA) {         /* 0.4.8: un pulso al 45 % y una sierra una octava encima */
            float p2 = ph + 0.45f;
            const float i2 = 2.006f * inc, d2 = 0.4985f * idt;
            if (p2 >= 1.0f)
                p2 -= 1.0f;
            x = 0.75f * (blep_saw_i(ph, inc, idt) - blep_saw_i(p2, inc, idt)) + 0.35f * blep_saw_i(ph2, i2, d2);
            ph2 += i2;
            if (ph2 >= 1.0f)
                ph2 -= 1.0f;
        } else if (son == TK_PIANO) {           /* 0.4.8: FM */
            x = 1.2f * sine(ph + 4.0f + mi * sine(mph));
            mph += minc;
            if (mph >= 1.0f)
                mph -= 1.0f;
        } else if (son == TK_CUERDAS) {         /* 0.4.8: dos sierras desafinadas */
            x = 0.6f * (blep_saw_i(ph, inc, idt) + blep_saw_i(ph2, inc * 1.008f, idt * 0.992f));
            ph2 += inc * 1.008f;
            if (ph2 >= 1.0f)
                ph2 -= 1.0f;
        } else if (son == TK_FLAUTA) {          /* 0.4.8: seno con soplo */
            rs ^= rs << 13, rs ^= rs >> 17, rs ^= rs << 5;
            x = 1.1f * sine(ph) + 0.22f * env * ((float)(int32_t)rs * (1.0f / 2147483648.0f));
        } else
            x = blep_saw_i(ph, inc, idt);
        ph += inc;
        if (ph >= 1.0f)
            ph -= 1.0f;
        s2 += f * s1;
        hp = x - s2 - q * s1;                   /* poca resonancia: suave (0.4.8: el solista, más) */
        s1 += f * hp;
        env += (tgt - env) * c;
        x = s2;
        if (son == TK_SOLISTA) {                /* 0.4.8: la segunda mitad del filtro (24 dB); el phaser: dos pasa-todo
                                                 * de primer orden, mitad y mitad */
            float y1, y2, h2;
            s4 += f * s3;
            h2 = x - s4 - 1.2f * s3;
            s3 += f * h2;
            x = 1.15f * s4;
            y1 = -apc * x + z1;
            z1 = x + apc * y1;
            y2 = -apc * y1 + z2;
            z2 = y1 + apc * y2;
            x = 1.25f * (0.75f * x + 0.25f * y2);   /* (suave) */
        }
        x *= env;
        mixl[j] += x * pl;
        mixr[j] += x * pr;
        esend[j] += x * g * eco;
        rsend[j] += x * g * rev;
    }
    a->ph = ph;
    a->ph2 = ph2;
    a->mph = mph;
    a->rs = rs;
    a->z1 = en_flush(z1);
    a->z2 = en_flush(z2);
    a->s3 = en_flush(s3);
    a->s4 = en_flush(s4);
    a->s1 = en_flush(s1);
    a->s2 = en_flush(s2);
    a->env = env < 1e-5f && tgt == 0.0f ? 0.0f : env;
}

static void render_teclado(uint32_t n)
{
    int k;
    const int son = tk_son % TK_NSON;
    float nv = 0.0f;
    if (son == TK_PIANO) {                      /* 0.4.8: el golpe se apaga aunque se mantenga; el índice, antes */
        const float cae = fm_expf(-(float)n / (2.2f * EN_SR)), ci = fm_expf(-(float)n / (0.35f * EN_SR)), piso = 0.15f;
        for (k = 0; k < TK_N; k++) {
            if (tk[k].tgt > 0.0f)
                tk[k].tgt = fm_maxf(tk[k].tgt * cae, 1e-4f);
            tk[k].mi = piso + (tk[k].mi - piso) * ci;
        }
    } else if (son == TK_SOLISTA) {             /* 0.4.8: el temblor leve, ±0,17 % (3 cents) a 4,5 Hz */
        const float dt = (float)n * (1.0f / EN_SR);
        for (k = 0; k < TK_N; k++) {
            tk_t *a = &tk[k];
            if (a->tgt == 0.0f && a->env == 0.0f)
                continue;
            a->vt += dt;
            a->inc = a->inc0 * (1.0f + 0.0017f * sine(a->vt * 4.5f + 0.25f * (float)k));
            a->idt = 1.0f / a->inc;
        }
    }
    for (k = 0; k < TK_N; k++)
        if (tk[k].tgt > 0.0f || tk[k].env > 0.0f) {
            EN_FAR(tk_kernel)(n, k, (en_tu ? 0.30f : 0.20f) * tk_lv);   /* 0.2.30: su nivel (70 = como sonaba); 0.4.9:
                                                                           * con "Tu", delante, donde iba la melodía */
            nv = fm_maxf(nv, tk[k].env);
        }
    nv = fm_minf(nv * tk_lv, 1.0f);      /* 0.4.8: la barra, como las de las capas: sube al momento, cae en 0,3 s */
    en_tk_nivel = nv > en_tk_nivel ? nv : en_tk_nivel + (nv - en_tk_nivel) * fm_minf((float)n / (0.3f * EN_SR), 1.0f);
}
