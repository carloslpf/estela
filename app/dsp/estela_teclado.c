/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 los autores de ESTELA */
/* ESTELA 0.2.21 (Carlos): tocar encima. Las teclas del FM-1 (y las notas MIDI que llegan por el canal 1) tocan una
 * voz propia sobre la canción; la nota ya llega ajustada a la escala que suena (ui.c, tk_ajustar), así que no
 * desafina. La voz: una sierra suave por un paso bajo (SVF), ataque de 40 ms y una cola larga de 1,5 s, con mucho
 * eco y reverb: un lead de sintetizador espacial, sin campana. Cuatro voces; la quinta nota quita la más vieja.
 * MIDI canal 12. Incluido en amb.c después del arpegio; el bucle de muestras, en la RAM.
 *
 * 0.2.30 (Carlos): su canal en la Mezcla (TECLADO): nivel (PRESETS), sonido, brillo y eco. Cuatro sonidos: SIERRA (el
 * de antes), ORGANO (cuadrada con su octava, ataque corto), SUAVE (triángulo, ataque y cola más lentos) y PULSO
 * (un pulso estrecho que se ensancha despacio). */

#define TK_N 4
typedef struct {
    float ph, inc, idt, s1, s2, env, tgt, f, pl, pr, ph2;
    uint8_t nota, edad;
} tk_t;
static tk_t tk[TK_N];
static uint8_t tk_reloj;
static float tk_ka, tk_kr;                      /* por muestra: el ataque y la cola */
volatile uint8_t en_tk_n;                       /* las que suenan (el simulador y la pantalla) */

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
        static const float AT[4] = {0.04f, 0.012f, 0.18f, 0.03f}, RE[4] = {1.5f, 0.9f, 2.5f, 1.4f};
        const int c = tk_son & 3u;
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
    tk[v].inc = mtof((float)n) * (1.0f / EN_SR);
    tk[v].idt = 1.0f / tk[v].inc;
    fc = fm_minf(mtof((float)n) * 4.0f, 2600.0f) * bri_k * tk_bk;   /* oscura en lo agudo; el Brillo del Viaje (0.2.30: y el suyo) */
    tk[v].f = 2.0f * fm_sin_pi(FM_PI * fm_minf(fc * (1.0f / EN_SR), 0.12f));
    tk[v].tgt = 0.25f + 0.75f * (float)vel * (1.0f / 127.0f);
    pn = PAN[v];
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
                pr = a->pr * g, eco = 0.5f * tk_eco;
    const uint8_t son = tk_son & 3u;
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
        } else
            x = blep_saw_i(ph, inc, idt);
        ph += inc;
        if (ph >= 1.0f)
            ph -= 1.0f;
        s2 += f * s1;
        hp = x - s2 - 0.9f * s1;                /* poca resonancia: suave */
        s1 += f * hp;
        env += (tgt - env) * c;
        x = s2 * env;
        mixl[j] += x * pl;
        mixr[j] += x * pr;
        esend[j] += x * g * eco;
        rsend[j] += x * g * 0.6f;
    }
    a->ph = ph;
    a->ph2 = ph2;
    a->s1 = en_flush(s1);
    a->s2 = en_flush(s2);
    a->env = env < 1e-5f && tgt == 0.0f ? 0.0f : env;
}

static void render_teclado(uint32_t n)
{
    int k;
    for (k = 0; k < TK_N; k++)
        if (tk[k].tgt > 0.0f || tk[k].env > 0.0f)
            EN_FAR(tk_kernel)(n, k, 0.20f * tk_lv);   /* 0.2.30: su nivel (70 = como sonaba) */
}
