// wl_view.h: #17 the lens's own view (THIET-KE-LENSVIEW-1218.md 8.1) - the focal length in a name, the lens's tangent,
// the percent, the pack, the words. Made-up names only (the lens list is private).
#include "../wl_view.h"
#include <initializer_list>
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
            printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c);                                                         \
            g_fail++;                                                                                                  \
        }                                                                                                              \
    } while (0)
#define NEAR(a, b, e) CHECK(fabs((double)(a) - (double)(b)) <= (e))

static float focal(const char *s)
{
    return wlv_focal_mm(s, strlen(s) + 1);
}
static void test_focal(void)
{
    NEAR(focal("AA BB 58 f2"), 58.0, 1e-6);
    NEAR(focal("AA 10x25HP 100 T3.7"), 100.0, 1e-6);
    NEAR(focal("AA 37 T2.9"), 37.0, 1e-6);
    NEAR(focal("AA 8.5 f3.5"), 8.5, 1e-5);
    NEAR(focal("AA 35 f2 85 f1.4"), 85.0, 1e-6); /* the last */
    NEAR(focal("AA  BB   50  f1.8  "), 50.0, 1e-6); /* spaces */
    CHECK(focal("AA BB") == 0.0f);
    CHECK(focal("AA 50 mm") == 0.0f);
    CHECK(focal("AA f2 58") == 0.0f);
    CHECK(focal("AA 50 f") == 0.0f);      /* f with no digit */
    CHECK(focal("AA 50 fx2") == 0.0f);
    CHECK(focal("AA 5O f2") == 0.0f);     /* a letter in the number */
    NEAR(focal("AA 50. f2"), 50.0, 1e-6); /* "50." reads as 50 (digits, then a point) */
    CHECK(focal("") == 0.0f && wlv_focal_mm("AA 58 f2", 0) == 0.0f);
    /* a 40-byte record name with no NUL: read to the cap only */
    char rec[48];
    memset(rec, 'X', sizeof rec);
    memcpy(rec, "AA ", 3), memset(rec + 3, 'B', 31), memcpy(rec + 34, " 50 f2", 6); /* 40 bytes, no NUL after */
    NEAR(wlv_focal_mm(rec, 40), 50.0, 1e-6);
    CHECK(wlv_focal_mm(rec, 38) == 0.0f && wlv_focal_mm(rec, 39) == 0.0f); /* "f2" cut off, then the digit */
    /* the NUL ends it */
    const char nul[] = "AA 58\0 f2";
    CHECK(wlv_focal_mm(nul, sizeof nul) == 0.0f);
}
static void test_tan(void)
{
    NEAR(wlv_tan(58.0f, 1.0f, 100), 0.174569, 1e-6); /* 19.81 deg */
    NEAR(2.0 * atan(wlv_tan(58.0f, 1.0f, 100)) * 180.0 / M_PI, 19.81, 0.01);
    NEAR(wlv_tan(58.0f, 1.0f, 200), 0.206897, 1e-6); /* any anamorphic: the 42.67 mm width */
    NEAR(wlv_tan(58.0f, 1.0f, 133), 0.206897, 1e-6);
    NEAR(2.0 * atan(wlv_tan(58.0f, 1.0f, 133)) * 180.0 / M_PI, 23.38, 0.01);
    NEAR(wlv_tan(58.0f, 1.0f, 118), 36.0 * 1.18 * 0.28125 / 58.0, 1e-6); /* under the width's cap */
    NEAR(wlv_tan(58.0f, 0.6944f, 100), 0.121221, 1e-6);
    CHECK(wlv_tan(0.0f, 1.0f, 100) == 0.0f && wlv_tan(1.0f, 1.0f, 100) == 0.0f && wlv_tan(NAN, 1.0f, 100) == 0.0f);
    NEAR(wlv_tan(58.0f, 0.01f, 100), wlv_tan(58.0f, 0.1f, 100), 1e-9); /* crop clamped */
    NEAR(wlv_tan(58.0f, 3.0f, 100), wlv_tan(58.0f, 1.0f, 100), 1e-9);
    NEAR(wlv_tan(58.0f, NAN, 100), wlv_tan(58.0f, 0.1f, 100), 1e-9);
    NEAR(wlv_tan(58.0f, 1.0f, 50), wlv_tan(58.0f, 1.0f, 100), 1e-9); /* under 100: none */
}
static void test_pct(void)
{
    CHECK(wlv_pct(0.174569f) == 59 && wlv_pct(0.206897f) == 70);
    CHECK(wlv_pct(0.0f) == 0 && wlv_pct(-1.0f) == 0 && wlv_pct(NAN) == 0 && wlv_pct(INFINITY) == 0);
    CHECK(wlv_pct(0.001f) == WLV_PCT_MIN && wlv_pct(5.0f) == WLV_PCT_MAX);
    CHECK(wlv_pct(WLV_PLAY_TAN) == 100);
    NEAR(tanf(32.79f * (float)M_PI / 360.0f), WLV_PLAY_TAN, 1e-6);
    /* the PC's rule in play (tan = lens_tan x tan(native / 2) / tan(32.79 / 2)) against the word's, within 0.6 % */
    for (float native : {32.79f, 20.0f, 45.0f})
    {
        const double t = tan(native * M_PI / 360.0), lt = wlv_tan(58.0f, 1.0f, 100);
        const double pc = lt * t / WLV_PLAY_TAN, ps5 = t * wlv_pct((float)lt) / 100.0;
        CHECK(fabs(ps5 - pc) / pc < 0.006);
    }
}
static void test_pack(void)
{
    const float t = wlv_tan(58.0f, 1.0f, 100);
    const uint32_t p = wlv_pack(43, t);
    CHECK(p != 0u && (p >> 22) == 43u && wlv_unpack_pct(p, 43) == 59);
    CHECK(wlv_unpack_pct(p, 42) == 0 && wlv_unpack_pct(p, 0) == 0 && wlv_unpack_pct(0u, 43) == 0); /* another lens's */
    CHECK(wlv_pack(0, t) == 0u && wlv_pack(-1, t) == 0u && wlv_pack(1024, t) == 0u && wlv_pack(43, 0.0f) == 0u &&
          wlv_pack(43, NAN) == 0u);
    CHECK(wlv_unpack_pct(wlv_pack(1023, 9.0f), 1023) == WLV_PCT_MAX); /* the tangent's cap */
    CHECK(wlv_unpack_pct(wlv_pack(112, wlv_tan(58.0f, 1.0f, 200)), 112) == 70);
}
static void test_words(void)
{
    CHECK(wlv_word(0, true, 110, 59) == 110u && wlv_word(2, false, 110, 59) == 59u && wlv_word(1, false, 110, 59) == 110u &&
          wlv_word(1, true, 110, 59) == 59u && wlv_word(2, true, 100, 0) == 100u);
    CHECK(wlv_word_fp(0, true, 59) == 0u && wlv_word_fp(2, false, 59) == 59u && wlv_word_fp(1, false, 59) == 0u &&
          wlv_word_fp(1, true, 59) == 59u && wlv_word_fp(2, true, 0) == 0u);
    CHECK(!wlv_applies(3, true, 59) && !wlv_applies(-1, true, 59) && !wlv_applies(2, true, 0));
    CHECK(!wlv_need_code(0) && wlv_need_code(1) && wlv_need_code(2) && !wlv_need_code(3));
    CHECK(WLV_N == 3 && !strcmp(WLV_FILE, "/data/viceFx/ps5-fg-lens-view"));
}

int main(void)
{
    test_focal();
    test_tan();
    test_pct();
    test_pack();
    test_words();
    if (g_fail)
    {
        printf("wl_view_test: %d of %d checks FAILED\n", g_fail, g_checks);
        return 1;
    }
    printf("wl_view_test: all %d checks passed\n", g_checks);
    return 0;
}
