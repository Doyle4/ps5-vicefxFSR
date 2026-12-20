/* fg_down_test.cpp - host test of fg_down.h (option C: frame generation at a render above MOTION's ring):
 *   bash native/m3b3/tests/run_fg_down_test.sh
 * (1) fg_size_pick with the FSR4 build's 1920x1080 ring, down on and off (off = option A), and with the other builds'
 *     2560x1440 ring and down off: every size gives the old gate's answer there.
 * (2) the footprints (fg_down_lo / fg_down_hi) for 2560 -> 1920, 1440 -> 1080, 2304 -> 1920, 1296 -> 1080: ordered, at
 *     most two texels, inside the source, the ends right, monotonic, every source texel covered, the 4:3 pattern; the
 *     identity when the source is the ring's size.
 * (3) fg_down_win: the nearest (largest) depth, the first on a tie, NaN / Inf never beating a finite depth.
 * (4) fg_down_mv: rescaled by 3/4, the -10000 marker and long vectors bit for bit, NaN / Inf -> the marker; "long at
 *     the source" == "long at the ring" over a sweep; bit for bit at sw == dw. */
#include "../fg_down.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>

static int g_checks = 0, g_failed = 0;
#define CHECK(c, what)                                                                                                 \
    do                                                                                                                 \
    {                                                                                                                  \
        g_checks++;                                                                                                    \
        if (!(c))                                                                                                      \
        {                                                                                                              \
            g_failed++;                                                                                                \
            printf("FAILED line %d: %s\n", __LINE__, what);                                                            \
        }                                                                                                              \
    } while (0)

static uint32_t bits(float f)
{
    uint32_t u;
    memcpy(&u, &f, 4);
    return u;
}

static void test_gate(void)
{
    struct Row
    {
        uint32_t w, h;
        int down_on, down_off;
    };
    static const Row rows[] = {
        {1920, 1080, FG_SZ_OK, FG_SZ_OK},     {1280, 720, FG_SZ_OK, FG_SZ_OK},      {1344, 756, FG_SZ_OK, FG_SZ_OK},
        {256, 144, FG_SZ_OK, FG_SZ_OK},       {1920, 800, FG_SZ_OK, FG_SZ_OK},      {2560, 1440, FG_SZ_DOWN, FG_SZ_BIG},
        {2304, 1296, FG_SZ_DOWN, FG_SZ_BIG},  {255, 144, FG_SZ_SMALL, FG_SZ_SMALL}, {256, 143, FG_SZ_SMALL, FG_SZ_SMALL},
        {3840, 2160, FG_SZ_BIG, FG_SZ_BIG},   {2561, 1440, FG_SZ_BIG, FG_SZ_BIG},   {2560, 1441, FG_SZ_BIG, FG_SZ_BIG},
        {2560, 1080, FG_SZ_BIG, FG_SZ_BIG},   {1920, 1440, FG_SZ_BIG, FG_SZ_BIG},   {2560, 1600, FG_SZ_BIG, FG_SZ_BIG},
        {1921, 1080, FG_SZ_BIG, FG_SZ_BIG},   {1920, 1081, FG_SZ_BIG, FG_SZ_BIG},   {2400, 1350, FG_SZ_DOWN, FG_SZ_BIG},
    };
    for (const Row &r : rows)
        for (int down = 0; down < 2; down++)
        {
            uint32_t w = 7, h = 7, src = 7;
            const int got = fg_size_pick(r.w, r.h, 1920u, 1080u, down != 0, &w, &h, &src);
            const int want = down ? r.down_on : r.down_off;
            char what[128];
            snprintf(what, sizeof(what), "ring 1920x1080 down %d: %ux%u -> %d (want %d)", down, r.w, r.h, got, want);
            CHECK(got == want, what);
            if (want == FG_SZ_DOWN)
            {
                CHECK(w == 1920u && h == 1080u, "DOWN: the snapshot is the ring's size");
                CHECK(src == ((r.w << 16) | r.h), "DOWN: src = (sw << 16) | sh");
            }
            else
            {
                CHECK(w == r.w && h == r.h, "not DOWN: the size is the source's");
                CHECK(src == 0u, "not DOWN: src 0");
            }
        }
    uint32_t w, h, src;
    CHECK(fg_size_pick(2560, 1440, 1920, 1080, true, &w, &h, &src) == FG_SZ_DOWN && src == 0x0A0005A0u,
          "2560x1440 -> src 0x0A0005A0");

    /* the other builds: ring 2560x1440, down off - the old expression, everywhere */
    static const uint32_t ws[] = {0, 255, 256, 1280, 1920, 2560, 2561, 3840, 5120};
    static const uint32_t hs[] = {0, 143, 144, 720, 1080, 1440, 1441, 2160, 2880};
    for (uint32_t sw : ws)
        for (uint32_t sh : hs)
            for (int down = 0; down < 2; down++)
            {
                /* down on with the 2560x1440 ring: nothing is above the ring and within FG_DOWN_MAX, so the same */
                const int got = fg_size_pick(sw, sh, 2560u, 1440u, down != 0, &w, &h, &src);
                const bool ok_old = sw >= 256u && sw <= 2560u && sh >= 144u && sh <= 1440u;
                const bool small_old = sw < 256u || sh < 144u;
                char what[128];
                snprintf(what, sizeof(what), "ring 2560x1440 down %d: %ux%u -> %d", down, sw, sh, got);
                CHECK((got == FG_SZ_OK) == ok_old, what);
                CHECK(got != FG_SZ_DOWN, what);
                CHECK((got == FG_SZ_SMALL) == small_old, what);
                CHECK(got != FG_SZ_OK || (w == sw && h == sh && src == 0u), what);
            }
}

static void test_footprint(uint32_t s, uint32_t d)
{
    char what[128];
    snprintf(what, sizeof(what), "footprint %u -> %u", s, d);
    bool *seen = (bool *)calloc(s, 1);
    uint32_t prev_lo = 0, prev_hi = 0;
    for (uint32_t o = 0; o < d; o++)
    {
        const uint32_t lo = fg_down_lo(o, s, d), hi = fg_down_hi(o, s, d);
        CHECK(lo <= hi, what);
        CHECK(hi - lo <= 1u, what);
        CHECK(hi <= s - 1u, what);
        if (o > 0)
        {
            CHECK(lo >= prev_lo && hi >= prev_hi, what); /* monotonic */
            CHECK(lo <= prev_hi + 1u, what);            /* no gap */
        }
        for (uint32_t i = lo; i <= hi; i++)
            seen[i] = true;
        prev_lo = lo;
        prev_hi = hi;
    }
    CHECK(fg_down_lo(0, s, d) == 0u, what);
    CHECK(fg_down_hi(d - 1u, s, d) == s - 1u, what);
    uint32_t covered = 0;
    for (uint32_t i = 0; i < s; i++)
        covered += seen[i];
    CHECK(covered == s, what);
    free(seen);
}

static void test_footprints(void)
{
    test_footprint(2560, 1920);
    test_footprint(1440, 1080);
    test_footprint(2304, 1920);
    test_footprint(1296, 1080);
    test_footprint(2400, 1920);
    test_footprint(1350, 1080);
    /* the 4:3 pattern: {0,1} {1,2} {2,3} {4,5}, period 3 ring texels -> 4 source texels */
    for (uint32_t o = 0; o < 1920; o++)
    {
        const uint32_t base = (o / 3u) * 4u, r = o % 3u;
        CHECK(fg_down_lo(o, 2560, 1920) == base + r && fg_down_hi(o, 2560, 1920) == base + r + 1u, "4:3 pattern x");
    }
    for (uint32_t o = 0; o < 1080; o++)
    {
        const uint32_t base = (o / 3u) * 4u, r = o % 3u;
        CHECK(fg_down_lo(o, 1440, 1080) == base + r && fg_down_hi(o, 1440, 1080) == base + r + 1u, "4:3 pattern y");
    }
    /* s == d: the identity */
    for (uint32_t o = 0; o < 1920; o++)
        CHECK(fg_down_lo(o, 1920, 1920) == o && fg_down_hi(o, 1920, 1920) == o, "identity");
}

static void test_win(void)
{
    const float nan = std::numeric_limits<float>::quiet_NaN(), inf = std::numeric_limits<float>::infinity();
    {
        const float d[4] = {0.1f, 0.5f, 0.3f, 0.2f};
        CHECK(fg_down_win(d) == 1, "largest depth wins");
    }
    {
        const float d[4] = {0.5f, 0.5f, 0.5f, 0.5f};
        CHECK(fg_down_win(d) == 0, "tie: the first");
    }
    {
        const float d[4] = {0.2f, 0.7f, 0.7f, 0.1f};
        CHECK(fg_down_win(d) == 1, "tie between 1 and 2: 1");
    }
    {
        const float d[4] = {nan, 0.1f, 0.05f, 0.0f};
        CHECK(fg_down_win(d) == 1, "NaN at c0 loses to a finite tap");
    }
    {
        const float d[4] = {inf, 0.0f, 0.3f, 0.2f};
        CHECK(fg_down_win(d) == 2, "+Inf at c0 loses to finite taps (then the largest)");
    }
    {
        const float d[4] = {0.3f, inf, nan, 0.4f};
        CHECK(fg_down_win(d) == 3, "Inf / NaN later never win over finite");
    }
    {
        const float d[4] = {nan, nan, nan, nan};
        CHECK(fg_down_win(d) == 0, "all NaN: c0");
    }
    {
        const float d[4] = {0.0f, 0.0f, 0.0f, 1e-7f};
        CHECK(fg_down_win(d) == 3, "a finite 0 (sky) loses to any positive depth");
    }
    {
        const float d[4] = {-0.0f, 0.0f, 0.0f, 0.0f};
        CHECK(fg_down_win(d) == 0, "-0 and +0 tie: the first");
    }
}

static void test_mv(void)
{
    const float nan = std::numeric_limits<float>::quiet_NaN(), inf = std::numeric_limits<float>::infinity();
    int bad, lng;
    {
        float mv[2] = {8.0f, -4.0f};
        fg_down_mv(mv, 2560, 1920, &bad, &lng);
        CHECK(mv[0] == 6.0f && mv[1] == -3.0f && !bad && !lng, "(8,-4) -> (6,-3)");
    }
    {
        float mv[2] = {-10000.0f, -10000.0f};
        fg_down_mv(mv, 2560, 1920, &bad, &lng);
        CHECK(bits(mv[0]) == bits(-10000.0f) && bits(mv[1]) == bits(-10000.0f) && !bad && lng, "the marker kept, long");
    }
    {
        float mv[2] = {nan, 1.0f};
        fg_down_mv(mv, 2560, 1920, &bad, &lng);
        CHECK(mv[0] == -10000.0f && mv[1] == -10000.0f && bad && !lng, "NaN -> the marker");
    }
    {
        float mv[2] = {1.0f, inf};
        fg_down_mv(mv, 2560, 1920, &bad, &lng);
        CHECK(mv[0] == -10000.0f && mv[1] == -10000.0f && bad && !lng, "Inf -> the marker");
    }
    {
        float mv[2] = {2560.0f, 0.0f};
        fg_down_mv(mv, 2560, 1920, &bad, &lng);
        CHECK(mv[0] == 1920.0f && mv[1] == 0.0f && !bad && !lng, "(2560,0) -> (1920,0), not long");
    }
    {
        float mv[2] = {2561.0f, 0.0f};
        fg_down_mv(mv, 2560, 1920, &bad, &lng);
        CHECK(mv[0] == 2561.0f && mv[1] == 0.0f && lng, "(2561,0) unchanged, long");
    }
    {
        float mv[2] = {3000.0f, 0.0f};
        fg_down_mv(mv, 2560, 1920, &bad, &lng);
        CHECK(mv[0] == 3000.0f && lng, "(3000,0) unchanged");
    }
    /* long at the source == long at the ring, lengths 0..6000 in a few directions */
    for (int l = 0; l <= 6000; l++)
        for (int dir = 0; dir < 4; dir++)
        {
            const float a = 0.37f + 1.4f * (float)dir;
            float mv[2] = {(float)l * cosf(a), (float)l * sinf(a)};
            const bool long_src = mv[0] * mv[0] + mv[1] * mv[1] > 2560.0f * 2560.0f;
            fg_down_mv(mv, 2560, 1920, &bad, &lng);
            const bool long_ring = mv[0] * mv[0] + mv[1] * mv[1] > 1920.0f * 1920.0f;
            CHECK(lng == (int)long_src, "lng flags the source's long test");
            /* within one float step of the boundary the two tests may part; away from it they agree */
            if (std::fabs((float)l - 2560.0f) > 1.0f)
                CHECK(long_src == long_ring, "long at the source == long at the ring");
        }
    /* sw == dw: bit for bit */
    static const float vals[] = {0.0f, -0.0f, 1.0f, -1.5f, 1e-40f, -3.25e-39f, 123.456f, 1919.0f, -1920.0f};
    for (float x : vals)
        for (float y : vals)
        {
            float mv[2] = {x, y};
            fg_down_mv(mv, 1920, 1920, &bad, &lng);
            CHECK(bits(mv[0]) == bits(x) && bits(mv[1]) == bits(y), "sw == dw: bit for bit");
        }
}

int main()
{
    test_gate();
    test_footprints();
    test_win();
    test_mv();
    printf("fg_down_test: %s (%d checks, %d failed)\n", g_failed ? "FAIL" : "PASS", g_checks, g_failed);
    return g_failed ? 1 : 0;
}
