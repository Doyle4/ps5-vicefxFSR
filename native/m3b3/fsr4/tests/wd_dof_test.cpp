// wd_dof.h: Step B's plain parts (THIET-KE-DOF-B-1217.md section 12).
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

/* ---- B1: the order ---- */

/* the loop f4_build_slot had before B1, kept here as the reference (its tests, word for word) */
static int old_order(int nk, bool hist, bool rcas, bool gtile, int nhal, wd_step *out)
{
    const int pre_n = hist ? 2 : 1;
    const int ndisp = nk + pre_n + (rcas ? 1 : 0) + (gtile ? 1 : 0) + nhal;
    const int h0 = ndisp - 1 - (gtile ? 1 : 0) - nhal;
    for (int d = 0; d < ndisp; d++)
    {
        if (nhal && d >= h0 && d < h0 + nhal)
            out[d] = {WD_S_HAL, (uint8_t)(d - h0)};
        else if (gtile && d == ndisp - 2)
            out[d] = {WD_S_GTILE, 0};
        else if (rcas && d == ndisp - 1)
            out[d] = {WD_S_RCAS, 0};
        else if (hist && d == 1)
            out[d] = {WD_S_HIST, 0};
        else if (d == 0)
            out[d] = {WD_S_EXP, 0};
        else
            out[d] = {WD_S_CHAIN, (uint8_t)(d - pre_n)};
    }
    return ndisp;
}
/* the RCAS stamp's barrier count before B1 (grain: any grain, gtile: its template's dispatch) */
static uint32_t old_stamp(int ndisp, bool grain, int nhal)
{
    return (uint32_t)ndisp - 1u - (grain ? 1u : 0u) - (uint32_t)nhal;
}

static void test_order_today(void)
{
    static const int nks[] = {1, 13, 14};
    static const int nhals[] = {0, 3, 40};
    int combos = 0, stamp_moved = 0;
    for (int nk : nks)
        for (int hist = 0; hist < 2; hist++)
            for (int rcas = 0; rcas < 2; rcas++)
                for (int grain = 0; grain < 3; grain++) /* 0 none, 1 Even / Lab (no template), 2 Tone (template) */
                    for (int nhal : nhals)
                    {
                        if (!rcas && (grain || nhal)) /* the old code had neither without its RCAS dispatch */
                            continue;
                        const bool gtile = grain == 2;
                        wd_step a[WD_MAXSTEPS], b[WD_MAXSTEPS];
                        const int na = old_order(nk, hist, rcas, gtile, nhal, a);
                        const wd_plan_in in = {nk, hist != 0, rcas != 0, gtile, nhal, 0u};
                        const int nb = wd_order(in, b);
                        CHECK(na == nb);
                        for (int d = 0; d < na && d < nb; d++)
                            CHECK(a[d].kind == b[d].kind && a[d].q == b[d].q);
                        /* the stamp after the chain's last kernel: B1 puts it there; before, one barrier early with
                         * Even / Lab grain (grain counted, no template dispatch) */
                        if (rcas)
                        {
                            const uint32_t now = wd_after(b, nb, WD_S_CHAIN);
                            CHECK(now == (uint32_t)(nk + (hist ? 2 : 1)));
                            const uint32_t was = old_stamp(na, grain != 0, nhal);
                            if (grain == 1)
                            {
                                CHECK(was + 1u == now);
                                stamp_moved++;
                            }
                            else
                                CHECK(was == now);
                        }
                        CHECK(wd_after(b, nb, WD_S_DOF) == 0u && wd_after(b, nb, WD_S_RC1) == 0u);
                        combos++;
                    }
    CHECK(combos == 3 * 2 * (1 + 3 * 3));
    CHECK(stamp_moved == 3 * 2 * 3);
    printf("order without DOF: %d combinations equal to the old loop; the RCAS stamp moves one barrier later in %d "
           "(Even / Lab grain)\n",
           combos, stamp_moved);
}

static void test_order_bad(void)
{
    wd_step s[WD_MAXSTEPS];
    wd_plan_in in = {0, false, true, false, 0, 0u};
    CHECK(wd_order(in, s) == 0);
    in.nk = 14, in.nhal = -1;
    CHECK(wd_order(in, s) == 0);
    in.nhal = 70; /* more passes than the list holds (FILM3: WD_MAXSTEPS 80) */
    CHECK(wd_order(in, s) == 0);
    in.nhal = 40, in.hist = true, in.gtile = true, in.dof = WD_IN | WD_RC1 | WD_RC2;
    CHECK(wd_order(in, s) == 1 + 1 + 14 + 1 + 6 + 40 + 1 + 1);
    in.nhal = 48; /* FILM3: wf_hal.h WF_HMAXPASS, every halation pass with the mist, the depth of field, 14 kernels */
    CHECK(wd_order(in, s) == 1 + 1 + 14 + 1 + 6 + 48 + 1 + 1);
}

/* FILM-TAA step 1: FSR4's block order frozen. FNV-1a over wd_order's count and steps and the three wd_after places
 * for the whole FSR4 grid (nk 1..14, hist, rcas, gtile, nhal 0..40, dof 0..7), taken from the header at 4128750. The
 * TAA-film form must leave every FSR4 list as it was, step for step (FABLE-FILM-TAA-DESIGN.md 10.9) */
#define WD_FROZEN_FSR4 0x8b7ab253f4277b85ull
static void test_order_frozen(void)
{
    uint64_t h = 0xcbf29ce484222325ull;
    const auto mix = [&h](uint32_t v) {
        for (int b = 0; b < 4; b++)
            h = (h ^ ((v >> (8 * b)) & 0xffu)) * 0x100000001b3ull;
    };
    int lists = 0;
    for (int nk = 1; nk <= 14; nk++)
        for (int hist = 0; hist < 2; hist++)
            for (int rcas = 0; rcas < 2; rcas++)
                for (int gtile = 0; gtile < 2; gtile++)
                    for (int nhal = 0; nhal <= 40; nhal++)
                        for (uint32_t dof = 0; dof < 8u; dof++)
                        {
                            wd_plan_in in = {};
                            in.nk = nk, in.hist = hist != 0, in.rcas = rcas != 0, in.gtile = gtile != 0;
                            in.nhal = nhal, in.dof = dof;
                            wd_step s[WD_MAXSTEPS];
                            const int n = wd_order(in, s);
                            mix((uint32_t)n);
                            for (int d = 0; d < n; d++)
                                mix((uint32_t)s[d].kind | (uint32_t)s[d].q << 8);
                            mix(wd_after(s, n, WD_S_CHAIN));
                            mix(wd_after(s, n, WD_S_RC1));
                            mix(wd_after(s, n, WD_S_DOF));
                            lists++;
                        }
    printf("order frozen: %d FSR4 lists, hash %#018llx (expected %#018llx)\n", lists, (unsigned long long)h,
           (unsigned long long)WD_FROZEN_FSR4);
    CHECK(h == WD_FROZEN_FSR4);
}

/* FILM-TAA step 2: the TAA-film block's list - EXP, [PASS], then the FSR4 list's tail (nk 1, no hist) step for step */
static void test_order_taa(void)
{
    int lists = 0, with_pass = 0;
    for (int taa = 1; taa <= 2; taa++)
        for (int rcas = 0; rcas < 2; rcas++)
            for (int gtile = 0; gtile < 2; gtile++)
                for (int nhal = 0; nhal <= 48; nhal++)
                    for (uint32_t dof = 0; dof < 8u; dof++)
                    {
                        wd_plan_in t = {};
                        t.nk = 0, t.hist = true, t.rcas = rcas != 0, t.gtile = gtile != 0, t.nhal = nhal, t.dof = dof;
                        t.taa = taa;
                        wd_plan_in f = t;
                        f.nk = 1, f.hist = false, f.taa = 0;
                        wd_step a[WD_MAXSTEPS], b[WD_MAXSTEPS];
                        const int na = wd_order(t, a), nb = wd_order(f, b);
                        const int head = taa == 2 ? 2 : 1;
                        CHECK(na >= 1 && nb >= 2 && na - head == nb - 2);
                        if (na < 1 || nb < 2)
                            continue;
                        CHECK(a[0].kind == WD_S_EXP && a[0].q == 0);
                        CHECK((taa == 2) == (na > 1 && a[1].kind == WD_S_PASS));
                        for (int d = 0; d < na; d++)
                            CHECK(a[d].kind != WD_S_CHAIN && a[d].kind != WD_S_HIST && (d == 1 || a[d].kind != WD_S_PASS));
                        for (int d = 0; d + head < na && d + 2 < nb; d++)
                            CHECK(a[d + head].kind == b[d + 2].kind && a[d + head].q == b[d + 2].q);
                        CHECK(wd_chain_end(a, na) == (uint32_t)head);
                        CHECK(wd_chain_end(b, nb) == wd_after(b, nb, WD_S_CHAIN) && wd_chain_end(b, nb) == 2u);
                        CHECK(wd_after(a, na, WD_S_DOF) == (wd_after(b, nb, WD_S_DOF) ? wd_after(b, nb, WD_S_DOF) - 2u + (uint32_t)head : 0u));
                        lists++;
                        with_pass += taa == 2;
                    }
    /* an EXP-only block (nothing but the exposure: CINEMATICS ONLY waiting) is a block; nk < 1 still refused for FSR4 */
    wd_plan_in e = {};
    e.taa = 1;
    wd_step s[WD_MAXSTEPS];
    CHECK(wd_order(e, s) == 1 && s[0].kind == WD_S_EXP && wd_chain_end(s, 1) == 1u);
    e.taa = 0;
    CHECK(wd_order(e, s) == 0);
    e.taa = 2, e.nhal = -1;
    CHECK(wd_order(e, s) == 0);
    /* the most a TAA-film list can hold: EXP, PASS, RC1, 6 DOF, 48 halation, template, last pass */
    e.nhal = 48, e.rcas = true, e.gtile = true, e.dof = WD_IN | WD_RC1 | WD_RC2;
    CHECK(wd_order(e, s) == 1 + 1 + 1 + 6 + 48 + 1 + 1);
    /* the truth tables */
    CHECK(wd_taa_want(true, false, 0, false, false, false, false));
    CHECK(wd_taa_want(false, true, 0, false, false, false, false));
    CHECK(!wd_taa_want(false, false, 0, true, true, true, true)); /* row OFF: lens, fx and DOF are off */
    CHECK(!wd_taa_want(false, false, 2, false, false, false, false));
    CHECK(wd_taa_want(false, false, 1, true, false, false, false)); /* CINEMATICS ONLY with DOF made: EXP-only blocks */
    CHECK(wd_taa_want(false, false, 2, false, true, false, false));
    CHECK(wd_taa_want(false, false, 2, false, false, true, false));
    CHECK(wd_taa_want(false, false, 2, false, false, false, true));
    CHECK(!wd_taa_pass(false, true, true));
    CHECK(!wd_taa_pass(true, false, false));
    CHECK(wd_taa_pass(true, true, false) && wd_taa_pass(true, false, true));
    printf("order TAA-film: %d lists (%d with PASS) equal to the FSR4 tail; EXP-only is a block\n", lists, with_pass);
}

/* ---- B2: the layout, the constants, the spiral, the easing, the focus, the plan ---- */

#define ROOM_4K 1727400u /* wf_hlayout_at(3840, 2160).words: wf_hbytes_max() / 4 */

static void test_layout(void)
{
    wd_layout l;
    CHECK(wd_layout_at(3840, 2160, ROOM_4K, &l));
    CHECK(l.W4 == 960 && l.H4 == 540 && l.N == 518400 && l.TW == 120 && l.TH == 68 && l.T == 8160);
    CHECK(l.words == 1563360 && l.words <= ROOM_4K);
    CHECK(l.offA == 0 && l.offB == l.N && l.offM == 2 * l.N && l.offT == 3 * l.N && l.offT + l.T == l.words);
    CHECK(wd_layout_at(2560, 1440, ROOM_4K, &l));
    CHECK(l.N == 230400 && l.T == 3600 && l.words == 694800);
    CHECK(wd_layout_at(1921, 1081, ROOM_4K, &l));
    CHECK(l.W4 == 481 && l.H4 == 271 && l.TW == 61 && l.TH == 34);
    CHECK(!wd_layout_at(3840, 2160, 1563359u, &l));
    CHECK(!wd_layout_at(0, 2160, ROOM_4K, &l) && !wd_layout_at(3840, 0, ROOM_4K, &l));
    printf("layout: 4K %u words, 1440p 694800\n", 1563360u);
}

static wd_k_in k_in_4k(void)
{
    wd_k_in in = {};
    in.W = 3840, in.H = 2160, in.RW = 1920, in.RH = 1080;
    in.scale_pct = 100, in.stop_row = 140;
    in.squeeze = 1.0f;
    return in;
}
static void test_constants(void)
{
    wd_layout L;
    wd_layout_at(3840, 2160, ROOM_4K, &L);
    wd_k_in in = k_in_4k();
    wd_k k;
    wd_k_make(in, L, &k);
    const double tx = 0.577 * 3840.0 / 2160.0;
    const double cocs = 0.036 * 960.0 / (8.0 * 1.4 * tx * tx);
    NEAR(k.e[2], cocs, 1e-4);
    NEAR(k.e[3], 12.0, 1e-6);
    in.scale_pct = 200;
    wd_k_make(in, L, &k);
    NEAR(k.e[2], 2.0 * cocs, 2e-4);
    in.scale_pct = 100, in.stop_row = 280;
    wd_k_make(in, L, &k);
    NEAR(k.e[2], cocs / 2.0, 1e-4);
    /* the planes: depth 1 = the near plane (20 dioptres), 0 = the far (0.0001) */
    NEAR(wd_dio(k, 1.0f), 1.0 / 0.05, 1e-3);
    NEAR(wd_dio(k, 0.0f), 1e-4, 1e-6);
    /* a depth value for 3 m inverted: n (f - z) / (z (f - n)) */
    const double d3 = 0.05 * (10000.0 - 3.0) / (3.0 * (10000.0 - 0.05));
    NEAR(wd_dio(k, (float)d3), 1.0 / 3.0, 1e-4);
    in.not_inverted = true;
    wd_k_make(in, L, &k);
    NEAR(wd_dio(k, 0.0f), 1.0 / 0.05, 1e-3);
    CHECK(k.c[1] & WD_F_NOTINV);
    in.not_inverted = false;
    wd_k_make(in, L, &k);
    /* reads: 64 -> SPIRAL 128, cap 80; the switch's bounds */
    CHECK(k.f[2] == 128.0f && k.c[2] == 80u);
    in.reads = 48;
    wd_k_make(in, L, &k);
    CHECK(k.f[2] == 96.0f && k.c[2] == 64u);
    in.reads = 5;
    wd_k_make(in, L, &k);
    CHECK(k.f[2] == 64.0f);
    in.reads = 900;
    wd_k_make(in, L, &k);
    CHECK(k.f[2] == 320.0f && k.c[2] == 176u);
    in.reads = 0;
    /* 1440p: COCMAX 8; a small output never under 4 */
    wd_layout L2;
    wd_layout_at(2560, 1440, ROOM_4K, &L2);
    in.W = 2560, in.H = 1440;
    wd_k_make(in, L2, &k);
    NEAR(k.e[3], 8.0, 1e-6);
    wd_layout L3;
    wd_layout_at(640, 360, ROOM_4K, &L3);
    in.W = 640, in.H = 360;
    wd_k_make(in, L3, &k);
    NEAR(k.e[3], 4.0, 1e-6);
    /* AS LENS: the lens's own (at least 0.7), no lens 1.4; a row never under the lens's own */
    CHECK(wd_stop(0, false, 0.0f) == 1.4f);
    NEAR(wd_stop(0, true, 1.2f), 1.2, 1e-6);
    NEAR(wd_stop(0, true, 0.5f), 0.7, 1e-6);
    NEAR(wd_stop(95, true, 1.2f), 1.2, 1e-6);
    NEAR(wd_stop(95, false, 0.0f), 0.95, 1e-6);
    NEAR(wd_stop(50, false, 0.0f), 0.7, 1e-6);
    NEAR(wd_stop(1600, true, 1.2f), 16.0, 1e-5);
    /* the focus row, the lens, the edge, the tint, the character's flag */
    in = k_in_4k();
    in.focus_cm = 300, in.lens = true, in.lens_own = 1.4f, in.lens_base = 384, in.tint = true;
    wd_k_make(in, L, &k);
    NEAR(k.f[0], 3.0, 1e-6);
    CHECK(k.d[3] == 384u && k.f[3] == 960.0f && (k.c[1] & (WD_F_LENS | WD_F_TINT)) == (WD_F_LENS | WD_F_TINT));
    in.focus_cm = -1, in.lens = false;
    wd_k_make(in, L, &k);
    CHECK(k.f[0] == 0.0f && (k.c[1] & WD_F_SUBJ) && k.d[3] == 0u && k.f[3] == 0.0f);
    /* dofmap: WD_F_MAP only with a lens and its map; the block otherwise the one without the map, word for word */
    for (int v = 0; v < 4; v++)
    {
        wd_k_in mi = k_in_4k();
        mi.lens = (v & 1) != 0, mi.lens_own = 1.4f, mi.lens_base = 384u, mi.map = (v & 2) != 0;
        wd_k km, k0;
        wd_k_make(mi, L, &km);
        mi.map = false;
        wd_k_make(mi, L, &k0);
        const bool want = v == 3;
        CHECK(((km.c[1] & WD_F_MAP) != 0u) == want && (k0.c[1] & WD_F_MAP) == 0u);
        km.c[1] &= ~WD_F_MAP;
        CHECK(memcmp(&km, &k0, sizeof km) == 0);
    }
    static_assert(WD_WM_HEAD == WM_HEAD && WD_WM_HALF_WORDS == WM_HALF_WORDS && WD_F_MAP == 16u,
                  "the map's flag and sizes as wd_dof.glsl has them");
    /* the live words start at 0 (the insert writes them), preExposure 1 */
    CHECK(k.f[1] == 0.0f && k.g[2] == 0.0f && k.g[3] == 0.0f && k.h[2] == 1.0f);
    /* the field of view's switch */
    in.tan_y = 0.4f;
    wd_k_make(in, L, &k);
    const double tx4 = 0.4 * 3840.0 / 2160.0;
    NEAR(k.e[2], 0.036 * 960.0 / (8.0 * 1.4 * tx4 * tx4), 1e-4);
    /* G6 (wd_fov.h): the block built at 0.577 and patched to the live tan on the render thread is the block built at
     * the live tan; the largest circle (e[3], the gather's cap) does not move */
    {
        wd_k k0, k1;
        in.tan_y = 0.0f;
        wd_k_make(in, L, &k0);
        for (float ty : {0.2942f, 0.35307f, 0.4f, 0.577f, 0.9f})
        {
            in.tan_y = ty;
            wd_k_make(in, L, &k1);
            NEAR(wfv_cocs(k0.e[2], WD_TAN_Y, ty), k1.e[2], 1e-5 * k1.e[2]);
            CHECK(k0.e[3] == k1.e[3]);
        }
        in.tan_y = 0.4f;
    }
    /* the layout's offsets */
    CHECK(k.c[3] == L.offA && k.d[0] == L.offB && k.d[1] == L.offM && k.d[2] == L.offT);
    CHECK(k.a[2] == 960 && k.a[3] == 540 && k.b[0] == 1920 && k.b[2] == 120 && k.b[3] == 68);
    printf("constants: COCS %.4f at 4K f/1.4 (x 2 at scale 2, / 2 at f/2.8), COCMAX 12 / 8 / 4\n", cocs);
}

static void test_spiral(void)
{
    static float xs[256], ys[256];
    const float sp[3] = {96.0f, 128.0f, 192.0f};
    const int want[3] = {48, 64, 96};
    for (int j = 0; j < 3; j++)
    {
        const uint32_t cap = (uint32_t)sp[j] / 2u + 16u;
        for (float R : {2.0f, 6.0f, 12.0f})
        {
            const int n = wd_spiral(R, sp[j], cap, xs, ys);
            CHECK(n > 0 && (uint32_t)n <= cap);
            int quad[4] = {0, 0, 0, 0};
            for (int i = 0; i < n; i++)
            {
                CHECK(sqrtf(xs[i] * xs[i] + ys[i] * ys[i]) < R + 0.5f + 1e-4f);
                quad[(xs[i] >= 0.0f ? 0 : 1) + (ys[i] >= 0.0f ? 0 : 2)]++;
            }
            if (n >= 16)
                for (int q = 0; q < 4; q++)
                    CHECK(quad[q] * 5 >= n); /* no quarter of the disk under 20 % */
            if (R == 12.0f)
            {
                /* the loop runs out to R + 0.5 (the PC's): (R + 0.5)^2 / (2 R^2 / SPIRAL), not SPIRAL / 2 */
                const double ex = 12.5 * 12.5 * (double)sp[j] / (2.0 * 144.0);
                CHECK(n >= (int)ex - 2 && n <= (int)ex + 1 && n > want[j] && (uint32_t)n < cap);
                printf("spiral %3.0f: %d reads at R 12 (cap %u; SPIRAL / 2 = %d out to R)\n", (double)sp[j], n, cap, want[j]);
            }
        }
    }
    CHECK(wd_spiral(12.0f, 128.0f, 20u, nullptr, nullptr) == 20); /* the cap holds */
}

/* dofhalf (FABLE-DOFHALF-DESIGN.md 7 E): the layout at Half, the constants in quarter pixels at either quality, the
 * spiral's scale, the row's pick */
static void test_half(void)
{
    wd_layout q, h;
    CHECK(wd_layout_at(3840, 2160, ROOM_4K, &q) && q.ds == 4u);
    CHECK(!wd_layout_at(3840, 2160, ROOM_4K, &h, 2u)); /* Half never fits the halation's buffer */
    CHECK(wd_layout_at(3840, 2160, 6228960u, &h, 2u));
    CHECK(h.W4 == 1920 && h.H4 == 1080 && h.TW == 120 && h.TH == 68 && h.T == 8160 && h.ds == 2u);
    CHECK(h.words == 6228960u && h.offT + h.T == h.words);
    CHECK(!wd_layout_at(3840, 2160, 6228959u, &h, 2u));
    CHECK(wd_layout_at(2560, 1440, 1u << 24, &h, 2u) && h.words == 2768400u);
    CHECK(wd_layout_at(1921, 1081, 1u << 24, &h, 2u) && h.W4 == 961 && h.H4 == 541 && h.TW == 61 && h.TH == 34);
    CHECK(!wd_layout_at(3840, 2160, 1u << 24, &h, 3u) && !wd_layout_at(3840, 2160, 1u << 24, &h, 1u));
    wd_layout_at(3840, 2160, 6228960u, &h, 2u);
    wd_k_in in = k_in_4k();
    in.lens = true, in.lens_own = 1.4f, in.lens_base = 384;
    wd_k kq, kh;
    wd_k_make(in, q, &kq);
    wd_k_make(in, h, &kh);
    CHECK(kq.h[3] == 1.0f && kh.h[3] == 2.0f);
    CHECK(kh.a[2] == 1920u && kh.a[3] == 1080u && kh.b[2] == 120u && kh.b[3] == 68u);
    CHECK(kh.e[2] == kq.e[2] && kh.e[3] == kq.e[3] && kh.f[3] == kq.f[3] && kh.f[3] == 960.0f);
    CHECK(memcmp(&kq.b[0], &kh.b[0], 8) == 0 && memcmp(kq.c, kh.c, 12) == 0 && memcmp(&kq.e, &kh.e, 48) == 0 &&
          memcmp(kq.h, kh.h, 12) == 0);
    /* the spiral at g 1 is today's bit for bit; at g 2 the density floor's counts (design 1), the places x 2 */
    static float xa[256], ya[256], xb[256], yb[256];
    for (float R : {1.0f, 2.0f, 3.0f, 6.0f, 12.0f})
    {
        const float rs = fmaxf(0.5f, R * R / 128.0f);
        float r = rs, ang = 0.0f;
        int n0 = 0;
        for (uint32_t i = 0; i < 80u && r < R + 0.5f; i++)
        {
            xb[n0] = cosf(ang) * r, yb[n0] = sinf(ang) * r;
            n0++, ang += 2.39996323f, r += rs / r;
        }
        const int n1 = wd_spiral(R, 128.0f, 80u, xa, ya);
        CHECK(n1 == n0 && memcmp(xa, xb, sizeof(float) * (size_t)n0) == 0 && memcmp(ya, yb, sizeof(float) * (size_t)n0) == 0);
        const int n2 = wd_spiral(R, 128.0f, 80u, xa, ya, 1.0f, 2.0f);
        float mx = 0.0f;
        for (int i = 0; i < n2; i++)
            mx = fmaxf(mx, sqrtf(xa[i] * xa[i] + ya[i] * ya[i]));
        CHECK(mx < 2.0f * R + 1.0f + 1e-4f); /* inside R + half a DOF texel, in DOF texels */
        printf("spiral at Half: R %4.1f quarter px: %2d reads (Quarter %2d)\n", (double)R, n2, n1);
        if (R <= 2.0f)
            CHECK(n2 >= 4 * n1 - 2);
        if (R >= 12.0f)
            CHECK(n2 * 10 >= n1 * 9 && n2 <= n1); /* the first radius x G, the end half a texel sooner: 64 of 68 */
    }
    /* the row: AUTO is Half on a Pro only */
    CHECK(wd_model_of(0) == 0 && wd_model_of(INT64_C(12) << 30) == 1 && wd_model_of(INT64_C(14) << 30) == 2);
    CHECK(wd_model_of((INT64_C(8) << 30) - 1) == 0 && wd_model_of((INT64_C(13056) << 20) - 1) == 1 &&
          wd_model_of(INT64_C(13056) << 20) == 2);
    for (int m = 0; m < 3; m++)
    {
        CHECK(!wd_quality_half(WD_Q_QUARTER, m) && wd_quality_half(WD_Q_HALF, m));
        CHECK(wd_quality_half(WD_Q_AUTO, m) == (m == 2));
    }
    printf("half: 4K %ux%u, %u words (%.2f MiB), tiles %ux%u\n", h.W4, h.H4, h.words, (double)h.words * 4.0 / 1048576.0,
           h.TW, h.TH);
}

static void test_easing(void)
{
    bool rs;
    NEAR(wd_frate(1.0 / 60.0, &rs), 0.080, 0.001);
    CHECK(!rs);
    NEAR(wd_frate(1.0 / 30.0, &rs), 0.154, 0.001);
    CHECK(!rs);
    NEAR(wd_frate(1.0 / 40.0, &rs), 0.118, 0.001);
    CHECK(wd_frate(1.0 / 1000.0, &rs) == wd_frate(1.0 / 240.0, &rs));
    const float half = wd_frate(0.5, &rs);
    CHECK(!rs);
    CHECK(wd_frate(0.6, &rs) == half && rs);
    wd_frate(0.0, &rs);
    CHECK(rs);
    wd_frate(-1.0, &rs);
    CHECK(rs);
    float last = 0.0f;
    for (int i = 1; i <= 120; i++)
    {
        const float v = wd_frate(i / 240.0, &rs);
        CHECK(v > last);
        last = v;
    }
}

static void test_focus(void)
{
    wd_layout L;
    wd_layout_at(3840, 2160, ROOM_4K, &L);
    wd_k_in in = k_in_4k();
    wd_k k;
    wd_k_make(in, L, &k);
    k.f[1] = 0.1f;
    float dio[16];
    for (int i = 0; i < 16; i++)
        dio[i] = 0.05f + 0.001f * (float)i; /* far */
    dio[2] = 2.0f, dio[7] = 1.0f, dio[9] = 0.5f, dio[13] = 0.25f; /* four near: the 4th nearest is 0.25 */
    const wd_fstate none = {0.0f, 0.0f, 0.0f, 0.0f};
    wd_fstate s = wd_focus_cpu(k, dio, none);
    NEAR(s.fo, 0.25, 1e-6);
    CHECK(s.valid == 1.0f && s.target == 0.25f);
    dio[13] = 0.75f; /* now 2, 1, 0.75, 0.5: the 4th is 0.5 */
    const wd_fstate s2 = wd_focus_cpu(k, dio, s);
    NEAR(s2.target, 0.5, 1e-6);
    NEAR(s2.fo, 0.25 + (0.5 - 0.25) * 0.1, 1e-6);
    k.c[1] |= WD_F_RESTART; /* flag 8: jump */
    NEAR(wd_focus_cpu(k, dio, s).fo, 0.5, 1e-6);
    k.c[1] &= ~WD_F_RESTART;
    k.g[2] = 4.0f; /* THE CHARACTER's metres win over the points, 0 falls back */
    NEAR(wd_focus_cpu(k, dio, none).fo, 0.25, 1e-6);
    k.g[2] = 0.0f;
    NEAR(wd_focus_cpu(k, dio, none).fo, 0.5, 1e-6);
    k.f[0] = 2.0f, k.g[2] = 4.0f; /* a fixed distance wins over all */
    NEAR(wd_focus_cpu(k, dio, none).fo, 0.5, 1e-6);
    k.f[0] = 0.0f, k.g[2] = 0.0f;
    float bad[16];
    for (int i = 0; i < 16; i++)
        bad[i] = NAN;
    const wd_fstate s3 = wd_focus_cpu(k, bad, s2); /* a NaN target keeps the last */
    CHECK(s3.fo == s2.fo && s3.target == s2.target);
    float u, v;
    wd_focus_uv(0, &u, &v);
    NEAR(u, 0.41, 1e-6);
    NEAR(v, 0.3625, 1e-6);
    wd_focus_uv(15, &u, &v);
    NEAR(u, 0.59, 1e-6);
    NEAR(v, 0.7375, 1e-6);
}

static void test_mword(void)
{
    for (float c : {-12.0f, -3.5f, -0.25f, 0.0f, 0.5f, 7.75f, 12.0f})
        for (float cov : {0.0f, 0.5f, 1.0f})
        {
            const uint32_t m = wd_mpack(c, cov);
            NEAR(wd_mcoc(m), c, fabs(c) * 1e-3 + 1e-6);
            NEAR(wd_mcover(m), cov, 0.5 / 255.0 + 1e-6);
            CHECK((m >> 24) == 0u);
            const uint32_t m2 = (m & 0xffffu) | 200u << 16; /* D4 rewrites the cover only: the circle's bits stay */
            CHECK(wd_mcoc(m2) == wd_mcoc(m));
        }
}

static void test_plan(void)
{
    wd_plan_q q = {};
    CHECK(wd_plan(q) == 0u);
    q.want = true;
    CHECK(wd_plan(q) == WD_IN); /* no RCAS pass at all: sharpness, colour, lens, film OFF */
    q.rcas_ok = true;
    CHECK(wd_plan(q) == WD_IN);
    q.sharp = true;
    CHECK(wd_plan(q) == (WD_IN | WD_RC1));
    q.sharp = false, q.colour = true;
    CHECK(wd_plan(q) == (WD_IN | WD_RC1));
    q.colour = false, q.film = true;
    CHECK(wd_plan(q) == (WD_IN | WD_RC2));
    q.film = false, q.lens = true;
    CHECK(wd_plan(q) == (WD_IN | WD_RC1 | WD_RC2));
    q.lens = false, q.geo = true; /* LENSFX: the geometry bends before the blur, a vignette darkens after it */
    CHECK(wd_plan(q) == (WD_IN | WD_RC1));
    q.geo = false, q.vig = true;
    CHECK(wd_plan(q) == (WD_IN | WD_RC2));
    q.geo = true;
    CHECK(wd_plan(q) == (WD_IN | WD_RC1 | WD_RC2));
    q.rcas_ok = false;
    CHECK(wd_plan(q) == WD_IN);
    /* O17 (THIET-KE-EV-1218.md 6): the live exposure is the last pass's alone - once, after the blur */
    wd_plan_q e = {};
    CHECK(!e.ev);
    e.want = e.rcas_ok = e.ev = true;
    CHECK(wd_plan(e) == (WD_IN | WD_RC2));
    e.sharp = true;
    CHECK(wd_plan(e) == (WD_IN | WD_RC1 | WD_RC2));
    e.rcas_ok = false;
    CHECK(wd_plan(e) == WD_IN);
    /* the row's three values x the cinematic test's two states (D2: OFF never, CINEMATICS ONLY with the test, WHOLE GAME
     * always); a value out of the row never */
    static const bool NOW[3][2] = {{false, false}, {false, true}, {true, true}};
    for (int row = 0; row < 3; row++)
        for (int cine = 0; cine < 2; cine++)
            CHECK(wd_now(row, cine != 0) == NOW[row][cine]);
    for (int row : {-1, 3, 7})
        CHECK(!wd_now(row, false) && !wd_now(row, true));
    /* lens 12-18: the lens's look follows the row as the blur does - the lens's word and LENSFX's eight floats as asked
     * while wd_now says so, else all 0 (the owner's lens 43 with OFF: none of it in play) */
    for (int row = -1; row < 4; row++)
        for (int cine = 0; cine < 2; cine++)
            for (uint32_t lw : {0u, 0x00200000u, 0x00600000u})
            {
                const float asked[8] = {0.06f, 0.005f, 0.04f, 0.12f, 0.35f, 1.0f, 0.294f, 0.0f}; /* softlens: 0.12 */
                float fx[8];
                memcpy(fx, asked, sizeof(fx));
                const bool now = wd_now(row, cine != 0);
                const uint32_t got = wd_lens_gate(row, cine != 0, lw, fx);
                CHECK(got == (now ? lw : 0u));
                for (int k = 0; k < 8; k++)
                    CHECK(fx[k] == (now ? asked[k] : 0.0f));
            }
}

static void test_order_dof(void)
{
    /* with DOF: [RC1] D0..D5 between the chain and the halation; the template right before the last pass */
    for (uint32_t dof : {WD_IN, WD_IN | WD_RC1, WD_IN | WD_RC2, WD_IN | WD_RC1 | WD_RC2})
        for (int nhal : {0, 3, 40})
            for (int gt = 0; gt < 2; gt++)
                for (int hist = 0; hist < 2; hist++)
                {
                    const wd_plan_in in = {13, hist != 0, true, gt != 0, nhal, dof};
                    wd_step s[WD_MAXSTEPS];
                    const int n = wd_order(in, s);
                    const int pre = hist ? 2 : 1, rc1 = dof & WD_RC1 ? 1 : 0, rc2 = dof & WD_RC2 ? 1 : 0;
                    CHECK(n == pre + 13 + rc1 + 6 + nhal + gt + rc2);
                    int d = pre + 13;
                    CHECK(s[d - 1].kind == WD_S_CHAIN && s[d - 1].q == 12);
                    if (rc1)
                        CHECK(s[d++].kind == WD_S_RC1);
                    for (int q = 0; q < 6; q++, d++)
                        CHECK(s[d].kind == WD_S_DOF && s[d].q == q);
                    for (int q = 0; q < nhal; q++, d++)
                        CHECK(s[d].kind == WD_S_HAL && s[d].q == q);
                    if (gt)
                        CHECK(s[d++].kind == WD_S_GTILE);
                    if (rc2)
                        CHECK(s[d++].kind == WD_S_RCAS);
                    CHECK(d == n);
                    /* the stamps: m after the chain, d0 after the first pass (or the chain), d1 after D5 */
                    const uint32_t m = wd_after(s, n, WD_S_CHAIN);
                    const uint32_t d0 = rc1 ? wd_after(s, n, WD_S_RC1) : m;
                    const uint32_t d1 = wd_after(s, n, WD_S_DOF);
                    CHECK(m == (uint32_t)(pre + 13) && d0 == m + (uint32_t)rc1 && d1 == d0 + 6u);
                }
}

/* ---- B3: the UBO split ---- */
static_assert(WD_WORD_ON == WL_WORD_ON && WD_WORD_HALF == WL_WORD_HALF && WD_WORD_FLAT == WL_WORD_FLAT &&
                  WD_WORD_NOLIGHT == WL_WORD_NOLIGHT,
              "wd_dof.h's lens bits are wl_lens.h's");
static void put32(uint8_t *u, int at, uint32_t v) { memcpy(u + at, &v, 4); }
static uint32_t get32(const uint8_t *u, int at)
{
    uint32_t v;
    memcpy(&v, u + at, 4);
    return v;
}
static void test_split(void)
{
    for (int lens = 0; lens < 3; lens++) /* off, on half 0, on half 1 */
        for (int grade = 0; grade < 2; grade++)
        {
            uint8_t main[WD_UBO_BYTES], first[WD_UBO_BYTES], last[WD_UBO_BYTES];
            for (int i = 0; i < (int)WD_UBO_BYTES; i++)
                main[i] = (uint8_t)(i * 7 + 3);
            const float sharp = 0.6f;
            memcpy(main + 96, &sharp, 4);
            const uint32_t lw = lens == 0 ? 0u : WL_WORD_ON | (lens == 2 ? WL_WORD_HALF : 0u);
            const uint32_t gw = (grade ? 0x000abcdeu : 0u) | 0x40000000u | lw;
            put32(main, 100, gw);
            put32(main, 112, 0x1234u), put32(main, 116, 0x3f800000u), put32(main, 120, 0x3305u);
            wd_split_ubo(main, first, last);
            /* the first pass: film 0, grain 0, no light; the rest as the block's */
            CHECK(get32(first, 112) == 0u && get32(first, 120) == 0u && get32(first, 116) == 0x3f800000u);
            CHECK(get32(first, 100) == (gw | WL_WORD_NOLIGHT));
            CHECK(memcmp(first, main, 100) == 0 && memcmp(first + 104, main + 104, 8) == 0 &&
                  memcmp(first + 124, main + 124, 204 - 124) == 0);
            static const uint8_t z16[16] = {};
            CHECK(memcmp(first + 204, z16, 4) == 0); /* softlens: fxa.w, no softness before the blur */
            CHECK(memcmp(first + 208, z16, 16) == 0); /* LENSFX fxb: no vignette before the blur */
            /* the last pass: sharpness 0, byte 100 the lens bits (+ bent already with a lens), film and grain kept */
            float s;
            memcpy(&s, last + 96, 4);
            CHECK(s == 0.0f);
            CHECK(get32(last, 100) == (lw ? lw | WL_WORD_FLAT : 0u));
            CHECK((get32(last, 100) & 0x1fffffu) == 0u && (get32(last, 100) & 0xe0000000u) == 0u);
            CHECK(memcmp(last, main, 96) == 0 && memcmp(last + 104, main + 104, 192 - 104) == 0 &&
                  memcmp(last + 192, z16, 12) == 0 && memcmp(last + 208, main + 208, 16) == 0); /* LENSFX: fxa.xyz 0 */
            CHECK(memcmp(last + 204, main + 204, 4) == 0); /* softlens: softness after the blur */
            /* in place */
            uint8_t inpl[WD_UBO_BYTES];
            memcpy(inpl, main, WD_UBO_BYTES);
            wd_split_ubo(inpl, nullptr, inpl);
            CHECK(memcmp(inpl, last, WD_UBO_BYTES) == 0);
        }
    /* the shader's three booleans (f4_rcas.comp): with bits 23 and 24 clear they are today's one */
    for (uint32_t w : {0u, WL_WORD_ON, WL_WORD_ON | WL_WORD_FLAT, WL_WORD_ON | WL_WORD_NOLIGHT, WL_WORD_FLAT})
    {
        const bool on = (w & 0x200000u) != 0u, lensed = on && (w & 0x800000u) == 0u, lit = on && (w & 0x1000000u) == 0u;
        if ((w & (WL_WORD_FLAT | WL_WORD_NOLIGHT)) == 0u)
            CHECK(on == lensed && on == lit);
        if (w == (WL_WORD_ON | WL_WORD_FLAT))
            CHECK(on && !lensed && lit);
        if (w == (WL_WORD_ON | WL_WORD_NOLIGHT))
            CHECK(on && lensed && !lit);
        if (w == WL_WORD_FLAT)
            CHECK(!on && !lensed && !lit);
    }
}
/* ---- B4: the focus pick against the PC's sort (16 good values) and with too few good points ---- */
static void test_focus_pick(void)
{
    wd_layout L;
    wd_layout_at(3840, 2160, ROOM_4K, &L);
    wd_k_in in = k_in_4k();
    wd_k k;
    wd_k_make(in, L, &k);
    const wd_fstate none = {0.0f, 0.0f, 0.0f, 0.0f};
    uint32_t x = 12345u;
    for (int n = 0; n < 2000; n++)
    {
        float v[16], s[16];
        for (int i = 0; i < 16; i++)
        {
            x = x * 1664525u + 1013904223u;
            v[i] = (float)(x >> 8 & 1023u) * 0.01f; /* ties too */
            s[i] = v[i];
        }
        for (int a = 0; a < 4; a++) /* the PC's dof_focus */
            for (int b = a + 1; b < 16; b++)
                if (s[b] > s[a])
                {
                    const float t = s[a];
                    s[a] = s[b], s[b] = t;
                }
        CHECK(wd_focus_cpu(k, v, none).target == s[3]);
    }
    /* three good points and thirteen NaN: the last stays */
    float v[16];
    for (int i = 0; i < 16; i++)
        v[i] = NAN;
    v[0] = 1.0f, v[5] = 2.0f, v[9] = 3.0f;
    const wd_fstate last = {0.4f, 1.0f, 0.4f, 0.0f};
    const wd_fstate o = wd_focus_cpu(k, v, last);
    CHECK(o.fo == 0.4f && o.target == 0.4f);
    v[12] = 0.5f;
    CHECK(wd_focus_cpu(k, v, none).target == 0.5f);
}
/* ---- trioplan 3: the lens's own Bokeh boost (notes-2/trioplan FABLE-TRIOPLAN-DESIGN.md 3.4) ---- */
static void test_boost(void)
{
    /* the PC's d.boost[0].max(l.boost): the row's, at least the lens's; 0 (every owner's lens) leaves the row's */
    for (int row = 0; row <= 300; row += 25)
    {
        CHECK(wd_boost_pct(row, 0) == (uint32_t)row);
        CHECK(wd_boost_pct(row, 150) == (uint32_t)(row > 150 ? row : 150));
        CHECK(wd_boost_pct(row, 800) == 800u);
        CHECK(wd_boost_pct(row, -5) == (uint32_t)row);
    }
    CHECK(wd_boost_pct(-3, 0) == 0u && wd_boost_pct(0, 0) == 0u);
    printf("trioplan 3: the block's boost = max(row, lens): 0 -> the row's, 150 over a row of 100 -> 150, under 200 -> 200\n");
}

int main(void)
{
    test_order_today();
    test_order_bad();
    test_order_frozen();
    test_order_taa();
    test_layout();
    test_constants();
    test_spiral();
    test_half();
    test_easing();
    test_focus();
    test_mword();
    test_plan();
    test_order_dof();
    test_split();
    test_focus_pick();
    test_boost();
    if (g_fail)
    {
        printf("wd_dof_test: %d of %d checks FAILED\n", g_fail, g_checks);
        return 1;
    }
    printf("wd_dof_test: all %d checks passed\n", g_checks);
    return 0;
}
