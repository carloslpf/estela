/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 los autores de ESTELA */
/* ESTELA 0.2.21 (Carlos): tocar encima. Las teclas del FM-1 (y las notas MIDI que llegan por el canal 1) tocan una
 * voz propia sobre la canción; la nota ya llega ajustada a la escala que suena (ui.c, tk_ajustar), así que no
 * desafina. La voz: una sierra suave por un paso bajo (SVF), ataque de 40 ms y una cola larga de 1,5 s, con mucho
 * eco y reverb: un lead de sintetizador espacial, sin campana. Cuatro voces; la quinta nota quita la más vieja.
 * MIDI canal 12. Incluido en amb.c después del arpegio; el bucle de muestras, en la RAM. */

#define TK_N 4
typedef struct {
    float ph, inc, idt, s1, s2, env, tgt, f, pl, pr;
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
    if (tk_ka == 0.0f) {
        tk_ka = 1.0f - fm_expf(-1.0f / (0.04f * EN_SR));
        tk_kr = 1.0f - fm_expf(-1.0f / (1.5f * EN_SR));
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
    fc = fm_minf(mtof((float)n) * 4.0f, 2600.0f) * bri_k;   /* oscura en lo agudo; el Brillo del Viaje */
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
    float ph = a->ph, s1 = a->s1, s2 = a->s2, env = a->env;
    const float inc = a->inc, idt = a->idt, f = a->f, tgt = a->tgt, c = tgt > env ? tk_ka : tk_kr, pl = a->pl * g,
                pr = a->pr * g;
    for (j = 0; j < n; j++) {
        float x, hp;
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
        esend[j] += x * g * 0.5f;
        rsend[j] += x * g * 0.6f;
    }
    a->ph = ph;
    a->s1 = en_flush(s1);
    a->s2 = en_flush(s2);
    a->env = env < 1e-5f && tgt == 0.0f ? 0.0f : env;
}

static void render_teclado(uint32_t n)
{
    int k;
    for (k = 0; k < TK_N; k++)
        if (tk[k].tgt > 0.0f || tk[k].env > 0.0f)
            EN_FAR(tk_kernel)(n, k, 0.20f);
}
