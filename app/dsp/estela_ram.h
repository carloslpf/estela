/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 los autores de ESTELA
 * Copias de fastmath.h de fm1-base (Charles Vestal, MPL-2.0), las mismas cuentas, pero always_inline: el código de
 * audio que corre desde la RAM no puede llamar a la flash, y a veces el compilador deja una función de fastmath.h
 * fuera de línea (su única copia, en la flash). */
#pragma once
#include "fastmath.h"

#define EN_INL static inline __attribute__((always_inline))

/* EN_RAM: una función en la RAM (como PLAT_RAM_CODE de plat.h); EN_FAR: llamarla desde la flash. En el ordenador
 * (el test de amb, el simulador) son funciones normales */
#if defined(EN_HOST) || defined(PLAT_HOST)
#define EN_RAM
#define EN_FAR(fn) (fn)
#else
#define EN_RAM __attribute__((section(".app_ram")))
EN_INL void *en_far_ptr(void *fn)
{
    void *volatile held = fn;                   /* leído de memoria: el compilador ya no sabe adónde va */
    return held;
}
#define EN_FAR(fn) ((__typeof__(&(fn)))en_far_ptr((void *)&(fn)))
#endif

EN_INL float en_fabsf(float x) { fm_bits_t b; b.f = x; b.u &= 0x7FFFFFFFu; return b.f; }
EN_INL float en_flush(float x) { return en_fabsf(x) < 1e-20f ? 0.0f : x; }
EN_INL float en_floorf(float x)
{
    int32_t i = (int32_t)x;
    float f = (float)i;
    return f > x ? f - 1.0f : f;
}
EN_INL float en_exp2f(float x)
{
    fm_bits_t b;
    float fl, f, p;
    int32_t n;
    if (x < -126.0f)
        return 0.0f;
    if (x > 127.0f)
        x = 127.0f;
    fl = en_floorf(x + 0.5f);
    n = (int32_t)fl;
    f = x - fl;
    if (n < -126)
        return 0.0f;
    p = 1.534580891e-04f;
    p = p * f + 1.339993158e-03f;
    p = p * f + 9.618488972e-03f;
    p = p * f + 5.550328776e-02f;
    p = p * f + 2.402264689e-01f;
    p = p * f + 6.931472057e-01f;
    p = p * f + 1.0f;
    b.f = p;
    b.i += n << 23;
    return b.f;
}
EN_INL float en_tanhf(float x)
{
    float a = en_fabsf(x), e, r;
    if (a < 0.0004f)
        return x;
    if (a < 0.5f) {
        float z = x * x;
        return x * (1.0f + z * (-0.333333333f + z * (0.133333333f + z * (-0.0539682540f + z * (0.0218694885f +
                    z * (-0.00886323552f + z * 0.00359212803f))))));
    }
    if (a > 9.0f)
        return x > 0.0f ? 1.0f : -1.0f;
    e = en_exp2f(2.0f * FM_LOG2E * a);
    r = 1.0f - 2.0f / (e + 1.0f);
    return x > 0.0f ? r : -r;
}
