// wx_fx.h: LENSFX's CPU part (THIET-KE-LENSFX-1217.md section 11): the floats of every row value, tan_y, the depth of
// field's two UBO copies and its plan with the effects alone.
#include "../wx_fx.h"
#include "../wd_dof.h"
#include "../wl_lens.h"
#include "../wd_fov.h"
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

/* the rows' values x 100 (settings_tab_rows.rs) */
static const int CA[] = {0, 25, 50, 100, 200}, VIG[] = {0, 25, 30, 35, 45}, NATVIG[] = {0, 50, 100},
                 RADIAL[] = {0, 10, 25, 50}, DISTORT[] = {0, 3, 6, 10};

static void test_ubo(void)
{
    const float ty = 0.2942f;
    for (int a : CA)
        for (int v : VIG)
            for (int n : NATVIG)
                for (int r : RADIAL)
                    for (int d : DISTORT)
                    {
                        float f[8];
                        wx_ubo(wx_rows{v, n, a, r, d}, ty, f);
                        /* the PC's floats: K_DISTORT, K_CA = row x 0.01, the radial blur's length 0.08 K */
                        NEAR(f[0], d * 0.01, 1e-6);
                        NEAR(f[1], a * 0.01 * 0.01, 1e-6);
                        NEAR(f[2], r * 0.01 * 0.08, 1e-6);
                        CHECK(f[3] == 0.0f && f[7] == 0.0f);
                        NEAR(f[4], v * 0.01, 1e-6);
                        NEAR(f[5], n * 0.01, 1e-6);
                        CHECK(n ? f[6] == ty : f[6] == 0.0f); /* natural vignetting OFF: tan_y 0 too */
                        CHECK(wx_geo(f) == (a || r || d));
                        CHECK(wx_vigs(f) == (v || n));
                    }
    /* all OFF: eight zeros, the kernel as before */
    float f[8];
    wx_ubo(wx_rows{}, 0.5f, f);
    static const float z[8] = {};
    CHECK(memcmp(f, z, 32) == 0);
    /* out of range: clamped to 0 .. the largest value */
    wx_ubo(wx_rows{-5, 900, 1000, 77, 50}, 0.3f, f);
    NEAR(f[4], 0.0, 1e-9);
    NEAR(f[5], 1.0, 1e-6);
    NEAR(f[1], 0.02, 1e-6);
    NEAR(f[2], 0.04, 1e-6);
    NEAR(f[0], 0.1, 1e-6);
    const wx_rows c = wx_clamp(wx_rows{46, 101, 201, 51, 11});
    CHECK(c.vig == 45 && c.natvig == 100 && c.ca == 200 && c.radial == 50 && c.distort == 10);
}

/* softlens (THIET-KE-SOFTLENS-1218.md 8): lens softness's float (fxa.w), its clamp, its test and the shader's mix */
static const int SOFT[] = {0, 8, 10, 12, 15, 18};
static void test_soft(void)
{
    for (int sv : SOFT)
    {
        float f[8];
        wx_ubo(wx_rows{0, 0, 0, 0, 0, sv}, 0.2942f, f);
        NEAR(f[3], sv * 0.01, 1e-6);
        CHECK(f[0] == 0.0f && f[1] == 0.0f && f[2] == 0.0f && f[4] == 0.0f && f[5] == 0.0f && f[6] == 0.0f);
        CHECK(f[7] == 0.0f);
        CHECK(wx_soft(f) == (sv > 0));
        CHECK(!wx_geo(f) && !wx_vigs(f)); /* softness is neither geometry nor a vignette */
        /* beside every other row at its largest: the others' floats unchanged */
        float g[8], h[8];
        wx_ubo(wx_rows{45, 100, 200, 50, 10, sv}, 0.3f, g);
        wx_ubo(wx_rows{45, 100, 200, 50, 10}, 0.3f, h);
        for (int i = 0; i < 8; i++)
            CHECK(i == 3 ? g[i] == f[3] : g[i] == h[i]);
    }
    /* clamped: 0 .. 0.18 */
    float f[8];
    wx_ubo(wx_rows{0, 0, 0, 0, 0, 900}, 0.3f, f);
    NEAR(f[3], 0.18, 1e-6);
    wx_ubo(wx_rows{0, 0, 0, 0, 0, -5}, 0.3f, f);
    CHECK(f[3] == 0.0f && !wx_soft(f));
    CHECK(wx_clamp(wx_rows{0, 0, 0, 0, 0, 19}).soft == 18);
    /* wx_rows_eq sees it */
    CHECK(!wx_rows_eq(wx_rows{0, 0, 0, 0, 0, 12}, wx_rows{}));
    CHECK(wx_rows_eq(wx_rows{1, 2, 3, 4, 5, 12}, wx_rows{1, 2, 3, 4, 5, 12}));
    /* the mix: s 0 keeps o; G / k = o keeps o (a flat picture stays); linear in s */
    const float o[3] = {0.18f, 0.5f, 2.0f}, k = 0.04f;
    const float G[3] = {0.18f * k, 0.5f * k, 2.0f * k}, Gb[3] = {1.0f * k, 0.0f, 4.0f * k};
    float out[3], o1[3], o2[3];
    wx_soft_mix(o, Gb, k, 0.0f, out);
    for (int c = 0; c < 3; c++)
        NEAR(out[c], o[c], 1e-7);
    for (int sv : SOFT)
    {
        wx_soft_mix(o, G, k, sv * 0.01f, out);
        for (int c = 0; c < 3; c++)
            NEAR(out[c], o[c], 1e-6 * (1.0 + o[c]));
    }
    wx_soft_mix(o, Gb, k, 0.08f, o1);
    wx_soft_mix(o, Gb, k, 0.16f, o2);
    for (int c = 0; c < 3; c++)
        NEAR(o2[c] - o[c], 2.0 * (o1[c] - o[c]), 1e-5);
    NEAR(o1[0], 0.18 + (1.0 - 0.18) * 0.08, 1e-6);
}

static void test_tany(void)
{
    /* the on-foot view (32.79 deg): 0.2942 */
    NEAR(wx_tany(0, 100), 0.29420, 5e-5);
    /* the file wins when in range */
    NEAR(wx_tany(577, 100), 0.577, 1e-6);
    NEAR(wx_tany(10, 140), 0.010, 1e-6);
    NEAR(wx_tany(50000, 70), 50.0, 1e-3);
    /* the FOV row's percents: the angle scaled */
    for (int p : {70, 80, 90, 110, 120, 130, 140})
        NEAR(wx_tany(0, p), tan(32.79 * p / 100.0 * M_PI / 180.0 / 2.0), 1e-5);
    CHECK(wx_tany(0, 140) > wx_tany(0, 100) && wx_tany(0, 70) < wx_tany(0, 100));
    /* bad values: 0.2942 */
    for (int b : {-1, 9, 50001, 1000000})
        NEAR(wx_tany(b, 100), 0.29420, 5e-5);
    for (int p : {0, -100, 9, 301, 100000})
        NEAR(wx_tany(0, p), 0.29420, 5e-5);
    /* G6 (wd_fov.h): the render thread puts the live tan into UBO float 6 when natural vignetting is on and no hidden
     * file gave it. On foot at 100 % the live tan (32.79 deg from the upscaler) is the fallback's: no step on screen */
    for (int n : {50, 100})
    {
        float f[8];
        wx_ubo(wx_rows{30, n, 0, 0, 0}, wx_tany(0, 100), f);
        const float live = wfv_tan_up(0.05f, 10000.f, 0.572295f);
        NEAR(wfv_natvig(f[6], false, live), wx_tany(0, 100), 5e-5);
        NEAR(wfv_natvig(f[6], false, 0.35307f), 0.35307, 1e-7); /* 120 %: the live one */
        CHECK(wfv_natvig(f[6], true, 0.35307f) == f[6]);       /* the hidden file: as made */
    }
    {
        float f[8];
        wx_ubo(wx_rows{30, 0, 0, 0, 0}, wx_tany(0, 100), f); /* natural vignetting OFF: tan 0 stays 0 */
        CHECK(f[6] == 0.0f && wfv_natvig(f[6], false, 0.35307f) == 0.0f);
    }
}

/* the two vignettes (f4_rcas.comp fx_vig): 1 in the middle; (1 - K) x cos^4 of the angle off the axis at the corners */
static void test_vig(void)
{
    const float asp = 16.0f / 9.0f, ty = wx_tany(0, 100);
    for (int v : VIG)
        for (int n : NATVIG)
        {
            float f[8];
            wx_ubo(wx_rows{v, n, 0, 0, 0}, ty, f);
            CHECK(wx_vig(0.5f, 0.5f, asp, f) == 1.0f);
            const double tc = (double)ty * sqrt((double)asp * asp + 1.0), c4 = 1.0 / ((1.0 + tc * tc) * (1.0 + tc * tc));
            const double corner = (1.0 + (c4 - 1.0) * n * 0.01) * (1.0 - v * 0.01);
            for (float u : {0.0f, 1.0f})
                for (float w : {0.0f, 1.0f})
                    NEAR(wx_vig(u, w, asp, f), corner, 1e-5);
            /* the top edge's middle: the radius^2 1 / (A^2 + 1), the angle's tan tan_y */
            const double e4 = 1.0 / ((1.0 + (double)ty * ty) * (1.0 + (double)ty * ty));
            NEAR(wx_vig(0.5f, 0.0f, asp, f), (1.0 + (e4 - 1.0) * n * 0.01) * (1.0 - v * 0.01 / (asp * asp + 1.0)), 1e-5);
            if (v || n)
                CHECK(wx_vig(0.0f, 0.0f, asp, f) < wx_vig(0.25f, 0.25f, asp, f) &&
                      wx_vig(0.25f, 0.25f, asp, f) < wx_vig(0.5f, 0.5f, asp, f));
        }
    /* the design's figures: the corners keep 0.54 of the light at natural 1 on foot, 1 - 0.45 at the lens vignette 0.45 */
    float f[8];
    wx_ubo(wx_rows{0, 100, 0, 0, 0}, ty, f);
    NEAR(wx_vig(0.0f, 0.0f, asp, f), 0.5407, 5e-4);
    wx_ubo(wx_rows{45, 0, 0, 0, 0}, ty, f);
    NEAR(wx_vig(1.0f, 1.0f, asp, f), 0.55, 1e-6);
    NEAR(wx_rn2(0.0f, 0.0f, asp), 1.0, 1e-6);
    CHECK(wx_rn2(0.5f, 0.5f, asp) == 0.0f);
}

/* barrel distortion: the middle and the four corners stay; an edge's middle moves by the PC's formula */
static void test_barrel(void)
{
    const float asp = 16.0f / 9.0f;
    for (int d : DISTORT)
    {
        const float K = d * 0.01f;
        float o[2];
        wx_barrel(0.5f, 0.5f, asp, K, o);
        CHECK(o[0] == 0.5f && o[1] == 0.5f);
        for (float u : {0.0f, 1.0f})
            for (float v : {0.0f, 1.0f})
            {
                wx_barrel(u, v, asp, K, o);
                NEAR(o[0], u, 1e-6);
                NEAR(o[1], v, 1e-6);
            }
        /* the left edge's middle: rn2 = A^2 / (A^2 + 1); uvd = 0.5 + d (1 + K rn2) / (1 + K) */
        const double r2 = (double)asp * asp / ((double)asp * asp + 1.0);
        wx_barrel(0.0f, 0.5f, asp, K, o);
        NEAR(o[0], 0.5 - 0.5 * (1.0 + K * r2) / (1.0 + K), 1e-6);
        CHECK(o[1] == 0.5f);
        if (d)
            CHECK(o[0] > 0.0f); /* the edge's middle comes from inside: the picture is magnified there */
        /* the middle magnified by 1 / (1 + K): a point near it */
        wx_barrel(0.51f, 0.5f, asp, K, o);
        NEAR(o[0] - 0.5, 0.01 * (1.0 + K * wx_rn2(0.51f, 0.5f, asp)) / (1.0 + K), 1e-6);
    }
}
/* the reads: 1 in the middle; 5 .. 9 for the aberration; the radial blur 1 inside a quarter of the radius, 16 at most,
 * and the aberration does nothing with it */
static void test_reads(void)
{
    const float W = 3840.0f, H = 2160.0f, asp = W / H;
    for (int a : CA)
        for (int r : RADIAL)
            for (int d : DISTORT)
            {
                float f[8];
                wx_ubo(wx_rows{0, 0, a, r, d}, 0.3f, f);
                float amt;
                CHECK(wx_reads(0.5f, 0.5f, 0.5f, 0.5f, W, H, f, false, 0.0f, &amt) == 1);
                int most = 0, inner = 0;
                for (int y = 0; y <= 16; y++)
                    for (int x = 0; x <= 16; x++)
                    {
                        const float u = x / 16.0f, v = y / 16.0f;
                        float b[2];
                        wx_barrel(u, v, asp, f[0], b);
                        const int n = wx_reads(u, v, b[0], b[1], W, H, f, false, 0.0f, &amt);
                        most = n > most ? n : most;
                        if (r)
                        {
                            CHECK(n >= 1 && n <= 16 && amt <= 0.0f);
                            if (wx_rn2(u, v, asp) < 0.0625f)
                                inner += n != 1;
                            float amt2;
                            float g[8];
                            wx_ubo(wx_rows{0, 0, 0, r, d}, 0.3f, g);
                            CHECK(wx_reads(u, v, b[0], b[1], W, H, g, false, 0.0f, &amt2) == n && amt2 == amt);
                        }
                        else if (a)
                            CHECK(n == 1 || (n >= 5 && n <= 9));
                        else
                            CHECK(n == 1);
                    }
                CHECK(inner == 0);
                if (r == 50)
                    CHECK(most == 16); /* K 0.5 at 4K: 88 px at the corner, a read every 1.5 px: the cap */
                if (a && !r)
                    CHECK(most >= 5);
            }
    /* the PC's sizes at 4K: aberration 2 spreads 88 px over the corner (n 9), 0.25 11 px (n 9 too: 1.4 a px, cap 9) */
    float f[8], amt;
    wx_ubo(wx_rows{0, 0, 200, 0, 0}, 0.3f, f);
    CHECK(wx_reads(0.0f, 0.0f, 0.0f, 0.0f, W, H, f, false, 0.0f, &amt) == 9);
    NEAR(amt, 0.02, 1e-6);
    /* a read's place and weights: the radial blur goes inwards with weights 1; the colour's red from the outer */
    float at[2], wt[3];
    wx_read_at(1.0f, 1.0f, -0.04f, 15, 16, at, wt);
    NEAR(at[0], 0.5 + 0.5 * (1.0 - 0.04 * 15.5 / 16.0), 1e-6);
    CHECK(wt[0] == 1.0f && wt[1] == 1.0f && wt[2] == 1.0f);
    wx_read_at(1.0f, 1.0f, 0.02f, 8, 9, at, wt);
    NEAR(at[0], 0.5 + 0.5 * 1.02, 1e-6);
    CHECK(wt[0] > wt[2]);
    wx_read_at(1.0f, 1.0f, 0.02f, 0, 9, at, wt);
    CHECK(wt[2] > wt[0] && at[0] < 1.0f);
}

static void put32(uint8_t *u, int at, uint32_t v) { memcpy(u + at, &v, 4); }
static void test_split(void)
{
    static_assert(WD_UBO_BYTES == 256u, "two vec4 behind the grain template's words, hdrsdr's trim, O17's exposure");
    uint8_t main[WD_UBO_BYTES], first[WD_UBO_BYTES], last[WD_UBO_BYTES];
    for (int i = 0; i < (int)WD_UBO_BYTES; i++)
        main[i] = (uint8_t)(i * 5 + 1);
    put32(main, 100, WL_WORD_ON);
    float f[8];
    wx_ubo(wx_rows{45, 100, 200, 50, 10, 12}, 0.2942f, f);
    memcpy(main + 192, f, 32);
    wd_split_ubo(main, first, last);
    static const uint8_t z[16] = {};
    /* the first copy: the geometry, no vignette, no softness (before the blur) */
    CHECK(memcmp(first + 192, f, 12) == 0 && memcmp(first + 204, z, 4) == 0 && memcmp(first + 208, z, 16) == 0);
    /* the last copy: the vignettes and softlens's softness (after the blur), no geometry (the picture is bent already) */
    CHECK(memcmp(last + 192, z, 12) == 0 && memcmp(last + 204, f + 3, 4) == 0 && memcmp(last + 208, f + 4, 16) == 0);
    NEAR(f[3], 0.12, 1e-6);
    /* O17: the exposure (240..255) once - none in the first pass, the block's own in the last */
    CHECK(memcmp(first + 240, z, 16) == 0 && memcmp(last + 240, main + 240, 16) == 0 && main[240] != 0);
    /* in place, as the render thread does it */
    uint8_t inpl[WD_UBO_BYTES];
    memcpy(inpl, main, WD_UBO_BYTES);
    wd_split_ubo(inpl, nullptr, inpl);
    CHECK(memcmp(inpl, last, WD_UBO_BYTES) == 0);
}

static void test_plan(void)
{
    wd_plan_q q = {};
    q.want = q.rcas_ok = true;
    CHECK(wd_plan(q) == WD_IN);
    q.geo = true; /* the geometry alone: the first pass bends */
    CHECK(wd_plan(q) == (WD_IN | WD_RC1));
    q.geo = false, q.vig = true; /* a vignette alone: the last pass darkens */
    CHECK(wd_plan(q) == (WD_IN | WD_RC2));
    q.geo = true;
    CHECK(wd_plan(q) == (WD_IN | WD_RC1 | WD_RC2));
    q.rcas_ok = false;
    CHECK(wd_plan(q) == WD_IN);
    /* softlens: softness alone - after the blur (the last pass); with sharpening, both */
    q = {};
    q.want = q.rcas_ok = q.soft = true;
    CHECK(wd_plan(q) == (WD_IN | WD_RC2));
    q.sharp = true;
    CHECK(wd_plan(q) == (WD_IN | WD_RC1 | WD_RC2));
    q.rcas_ok = false;
    CHECK(wd_plan(q) == WD_IN);
    /* the gate: softness follows the Depth of field row with the other seven */
    for (int row = 0; row < 3; row++)
        for (int cine = 0; cine < 2; cine++)
        {
            float g[8];
            wx_ubo(wx_rows{0, 0, 0, 0, 0, 15}, 0.3f, g);
            wd_lens_gate(row, cine != 0, 0u, g);
            NEAR(g[3], wd_now(row, cine != 0) ? 0.15 : 0.0, 1e-6);
        }
}

/* O17: the live exposure's float (THIET-KE-EV-1218.md 4) */
static float ev_of(int x100)
{
    const uint32_t b = wx_ev_bits(x100);
    float m;
    memcpy(&m, &b, sizeof m);
    return m;
}
static void test_ev(void)
{
    CHECK(wx_ev_bits(0) == 0u); /* none: the shader's 0.0, as every default block */
    CHECK(ev_of(100) == 2.0f && ev_of(-100) == 0.5f && ev_of(200) == 4.0f && ev_of(-200) == 0.25f); /* exact */
    CHECK(wx_ev_bits(300) == wx_ev_bits(200) && wx_ev_bits(-999) == wx_ev_bits(-200) && wx_ev_clamp(-201) == -200);
    /* the PC's 13 (settings.rs): 2^EV within a float's step */
    for (int x : {-200, -150, -100, -75, -50, -25, 25, 50, 75, 100, 150, 200})
        NEAR(ev_of(x), pow(2.0, x / 100.0), 1e-6 * pow(2.0, x / 100.0));
    float prev = 0.0f;
    bool up = true;
    for (int x = -200; x <= 200; x++)
        if (x != 0)
            up = up && ev_of(x) > prev, prev = ev_of(x);
    CHECK(up);
    CHECK(strcmp(WX_FILE_EV, "/data/viceFx/ps5-fg-ev") == 0 && WX_EV_MAX == 200);
}

int main(void)
{
    test_ev();
    test_ubo();
    test_soft();
    test_tany();
    test_vig();
    test_barrel();
    test_reads();
    test_split();
    test_plan();
    if (g_fail)
    {
        printf("wx_fx_test: %d of %d checks FAILED\n", g_fail, g_checks);
        return 1;
    }
    printf("wx_fx_test: all %d checks passed\n", g_checks);
    return 0;
}
