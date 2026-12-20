// wd_fov.h: G6's live field of view (FABLE-LIVEFOV-DESIGN.md section 6): the upscaler inputs' angle, its guards, the
// DOF's circle scale and natural vignetting's tan at it.
#include "../wd_fov.h"
#include <initializer_list>
#include <math.h>
#include <stdio.h>

static int g_fail = 0, g_checks = 0;
#define CHECK(c)                                                                                                       \
    do                                                                                                                 \
    {                                                                                                                  \
        g_checks++;                                                                                                    \
        if (!(c))                                                                                                      \
        {                                                                                                              \
            printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c);                                                         \
            g_fail++;                                                                                                  \
        }                                                                                                              \
    } while (0)
#define NEAR(a, b, e) CHECK(fabs((double)(a) - (double)(b)) <= (e))

static void test_tan_up(void)
{
    /* the logs' words: on foot at 120 % (near 0.05), the idle camera (near 0.15), on foot at 100 % (32.79 deg) */
    NEAR(wfv_tan_up(0.05f, 10000.f, 0.678776f), 0.35305, 1e-5);
    NEAR(wfv_tan_up(0.15f, 10000.f, 0.528164f), 0.27040, 2e-5);
    NEAR(wfv_tan_up(0.05f, 10000.f, 0.572295f), 0.29422, 2e-5);
    /* the PC's on-foot constant */
    NEAR(wfv_tan_up(0.05f, 10000.f, 32.79f * (float)M_PI / 180.f), tan(32.79 * M_PI / 360.0), 1e-6);
    /* the edges: 5 and 120 deg in */
    CHECK(wfv_tan_up(0.05f, 10000.f, WFV_RAD_MIN) > 0.f && wfv_tan_up(0.05f, 10000.f, WFV_RAD_MAX) > 0.f);
    /* the angle refused */
    for (float f : {NAN, INFINITY, -INFINITY, 0.f, -0.5f, 0.08f, 2.2f, 38.89f /* degrees by mistake */})
        CHECK(wfv_tan_up(0.05f, 10000.f, f) == 0.f);
    /* the planes refused */
    for (float n : {0.f, 0.004f, 2.5f, NAN, -0.05f, INFINITY})
        CHECK(wfv_tan_up(n, 10000.f, 0.6f) == 0.f);
    for (float f : {0.4f /* not 10 x near */, 0.5f, 1e8f, NAN, INFINITY, -1.f})
        CHECK(wfv_tan_up(0.05f, f, 0.6f) == 0.f);
    /* a word read as bits (g_mv_in[9]'s low half) */
    uint32_t bits;
    const float rad = 0.678776f;
    memcpy(&bits, &rad, 4);
    CHECK(wfv_f(bits) == rad);
}

static void test_cocs(void)
{
    const float e = 1.234f;
    NEAR(wfv_cocs(e, 0.577f, 0.577f), e, 1e-6);
    /* on foot at 100 %: 3.846 x today's */
    NEAR(wfv_cocs(e, 0.577f, 0.2942f) / e, (0.577 / 0.2942) * (0.577 / 0.2942), 1e-3 * 3.846);
    NEAR(wfv_cocs(e, 0.577f, 0.2942f) / e, 3.846, 0.004);
    /* 120 %: 2.67 x */
    NEAR(wfv_cocs(e, 0.577f, 0.35307f) / e, 2.671, 0.003);
    /* no built tan (the hidden file) or no live one: as built */
    for (float b : {0.f, -1.f, NAN})
        CHECK(wfv_cocs(e, b, 0.3f) == e);
    for (float l : {0.f, -1.f, NAN})
        CHECK(wfv_cocs(e, 0.577f, l) == e);
}

static void test_natvig(void)
{
    NEAR(wfv_natvig(0.2942f, false, 0.3531f), 0.3531, 1e-7);
    CHECK(wfv_natvig(0.f, false, 0.3531f) == 0.f); /* the row OFF stays 0 */
    CHECK(wfv_natvig(0.577f, true, 0.3531f) == 0.577f); /* the hidden file wins */
    CHECK(wfv_natvig(0.2942f, false, 0.f) == 0.2942f); /* not live: as the worker made it */
    CHECK(wfv_natvig(0.2942f, false, -1.f) == 0.2942f);
}

int main(void)
{
    test_tan_up();
    test_cocs();
    test_natvig();
    if (g_fail)
    {
        printf("wd_fov_test: %d of %d checks FAILED\n", g_fail, g_checks);
        return 1;
    }
    printf("wd_fov_test: all %d checks passed\n", g_checks);
    return 0;
}
