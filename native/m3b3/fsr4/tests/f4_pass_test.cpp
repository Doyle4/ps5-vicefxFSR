// FILM-TAA step 3: f4_pass.comp's encode against f4_rcas.comp's decode (their CPU mirror, f4_pass.h), through the
// copy's half float. Plain C++, no console.
#include "../f4_pass.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

static int g_fail = 0, g_checks = 0;
#define CHECK(c)                                                                                                       \
    do                                                                                                                 \
    {                                                                                                                  \
        g_checks++;                                                                                                    \
        if (!(c))                                                                                                      \
        {                                                                                                              \
            if (g_fail < 20)                                                                                           \
                printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c);                                                     \
            g_fail++;                                                                                                  \
        }                                                                                                              \
    } while (0)

/* a float rounded to the nearest IEEE half (rgba16f: 10 mantissa bits, subnormals below 2^-14, the top at 65504) */
static float to_half(float v)
{
    if (!(v > 0.0f))
        return v == 0.0f ? 0.0f : -to_half(-v);
    if (v >= 65520.0f)
        return INFINITY;
    int e;
    frexpf(v, &e);                        /* v = m 2^e, m in [0.5, 1) */
    const int ex = e - 1 < -14 ? -14 : e - 1; /* the half's exponent (subnormals share -14) */
    const float step = ldexpf(1.0f, ex - 10);
    return nearbyintf(v / step) * step;
}

int main(void)
{
    double worst = 0.0;
    int n = 0;
    for (int ee = -10; ee <= 6; ee++)
    {
        const float ev = ldexpf(1.0f, ee);
        for (double x = 1e-5; x <= 64000.0; x *= 1.0137)
        {
            const float c = wp_encode((float)x, ev);
            const float h = to_half(c);
            CHECK(c >= 0.0f && !isinf(h));
            const float back = wp_decode(h, ev);
            /* the copy's half float: half its step in c, times the decode's slope MU (150 ev x + 1) / (150 ev); + the
             * literals' 1e-4 (below). About 0.42 % of x while c < 2, 0.83 % above (x ev > ~1.7e5, far past a frame) */
            int he;
            frexpf(h, &he);
            const double hstep = ldexp(1.0, (he - 1 < -14 ? -14 : he - 1) - 11);
            const double tol = 8.51788 * hstep * 1.05 * (x + 1.0 / (150.0 * ev)) + 1e-4 * x + 1e-6 / (150.0 * ev);
            CHECK(fabs((double)back - x) <= tol);
            const double rel = fabs((double)back - x) / x;
            if (x > 1e-2 && rel > worst)
                worst = rel;
            /* without the half float: inverse up to the literals (0.117399998 x 8.51788 = 1 + 3.1e-6, so ~3e-6 x ln(1 + y)
             * relative) and float log(1 + y) for a tiny y (1 + y rounds at 6e-8: 1e-6 / (150 ev) in x) */
            CHECK(fabs((double)wp_decode(c, ev) - x) <= 1e-4 * x + 1e-6 / (150.0 * ev));
            n++;
        }
    }
    /* nothing below zero, no NaN out */
    CHECK(wp_encode(-1.0f, 1.0f) == 0.0f && wp_encode(0.0f, 1.0f) == 0.0f);
    CHECK(wp_encode(NAN, 1.0f) == 0.0f);
    CHECK(wp_decode(0.0f, 1.0f) == 0.0f);
    if (g_fail)
    {
        printf("f4_pass_test: %d of %d checks FAILED\n", g_fail, g_checks);
        return 1;
    }
    printf("f4_pass_test: %d values x 17 exposures, worst error through the half float %.3f %% (x > 0.01); all %d "
           "checks passed\n",
           n / 17, worst * 100.0, g_checks);
    return 0;
}
