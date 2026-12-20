/* f4_pass.h - FILM-TAA: the CPU mirror of f4_pass.comp's encode and f4_rcas.comp's decode (FABLE-FILM-TAA-DESIGN.md
 * 2.2), held to each other by tests/f4_pass_test.cpp. The literals are the kernels' (8.51788, 0.117399998, 150). */
#pragma once
#include <math.h>

/* f4_pass.comp: the TAA output x into the mu-law copy, at exposureValue ev */
static inline float wp_encode(float x, float ev)
{
    const float c = logf(1.0f + (150.0f * ev) * (x > 0.0f ? x : 0.0f)) * 0.117399998f;
    return isnan(c) || isinf(c) ? 0.0f : (c > 0.0f ? c : 0.0f);
}
/* f4_rcas.comp (CurrFilter, wl_plain): the copy back into linear light */
static inline float wp_decode(float c, float ev)
{
    const float o = exp2f(c * (8.51788f * 1.4426950409f)) - 1.0f;
    return (o > 0.0f ? o : 0.0f) * (1.0f / (150.0f * ev));
}
