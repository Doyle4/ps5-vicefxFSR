/* wl_lens_test.cpp - lens Step A (the lighting handoff 1217, section 3): wl_lens.h on the CPU and f4_rcas.comp, the very
 * kernel the console runs, on lavapipe.
 *   - made-up lens files (no lens data): one lens read forward (wl_mini_read) bakes as the whole file does, bit for bit,
 *     every lens at five settings; the reader never goes back; a short file, a wrong header, a lens out of range, a
 *     value not finite are refused; the rows' values are clamped; the word's bits stay off the grade's;
 *   - G4 (lensstop-1218): the Aperture row in the bake's key; the PC's own unit-test lens stopped down to f/2.8 .. f/16
 *     against the PC's formula (opening, edge blur, light), only what the PC scales moves;
 *   - f4_rcas.comp with made-up tables in binding 7: the lens OFF changes nothing; a lens that does nothing gives the
 *     history's picture (Sharpness OFF) or RCAS's own picture (Sharpness ON) back; the light, the half bit, a
 *     distortion and a colour fringe against a CPU mirror of wl_glass.glsl; the alpha is the pixel's own;
 *   - the owner's file, when its folder is given (WL_DIR): every lens at five settings, the one-lens read against the
 *     whole file's bake; dofmap's pack of every lens's map (test G);
 *   - dofmap G (FABLE-DOFMAP-DESIGN.md 5): wl_map_pack on made-up maps - the bytes' bilinear x 1 / one against the
 *     table's, the header against row 130, nothing that is not 0 beyond the reach, the refusals, every word written;
 *   - trioplan P (notes-2/trioplan FABLE-TRIOPLAN-DESIGN.md 6): wl_map_pack's kind - 0 the words of the function before,
 *     1 the light map's 1 / one and gain, 3 the round word, the rest kind 0's; X the extra lenses' file (wl_x_rec,
 *     wl_x_kind, a two-lens file read by number); F wl_curves_flat (trioplan 4);
 *   - biotar P / X (notes-2/biotar FABLE-BIOTAR-DESIGN.md 6): a thin made-up swirl map packed by the measured rule; a
 *     two-lens, two-map extra file whose lens 146 is a measured-rule record with map 1.
 * usage: wl_lens_test <f4_rcas.spv> [<folder with windylens.wld>] */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <vector>
#include <algorithm>
#include <vulkan/vulkan.h>
#include "../wl_lens.h"
#include "../wx_fx.h"
#include "../wf_grain.h"
#include "dof_map_maps.h"

static int g_checks = 0, g_fail = 0;
#define CHECK(c)                                                                                                       \
    do                                                                                                                 \
    {                                                                                                                  \
        g_checks++;                                                                                                    \
        if (!(c))                                                                                                      \
        {                                                                                                              \
            g_fail++;                                                                                                  \
            if (g_fail < 40)                                                                                           \
                fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #c);                                           \
        }                                                                                                              \
    } while (0)
#define CK(x)                                                                                                          \
    do                                                                                                                 \
    {                                                                                                                  \
        const VkResult r_ = (x);                                                                                       \
        if (r_ != VK_SUCCESS)                                                                                          \
        {                                                                                                              \
            fprintf(stderr, "%s:%d: %s = %d\n", __FILE__, __LINE__, #x, (int)r_);                                      \
            exit(2);                                                                                                   \
        }                                                                                                              \
    } while (0)

/* ---------------------------------------------------------------- made-up lens files */
static void putf(std::vector<uint8_t> &b, size_t at, float v)
{
    memcpy(b.data() + at, &v, 4);
}
/* L lenses, M maps, n samples a curve; every value made up */
static std::vector<uint8_t> make_wld(uint32_t L, uint32_t M, uint32_t n)
{
    const size_t each = 88 + 24 * (size_t)n;
    std::vector<uint8_t> b(16 + L * each + (size_t)M * WL_MAP_BYTES, 0);
    memcpy(b.data(), "WLD1", 4);
    memcpy(b.data() + 4, &L, 4);
    memcpy(b.data() + 8, &M, 4);
    memcpy(b.data() + 12, &n, 4);
    for (uint32_t i = 0; i < L; i++)
    {
        const size_t r = 16 + i * each;
        snprintf((char *)b.data() + r, 40, "TEST LENS %u", i + 1);
        putf(b, r + 40, 1.4f + 0.3f * (float)i);                    /* its own f-stop */
        putf(b, r + 44, 0.6f + 0.08f * (float)(i % 5));             /* crop */
        putf(b, r + 48, -0.09f + 0.045f * (float)(i % 5));           /* k1 */
        putf(b, r + 52, 0.012f * (float)(i % 3) - 0.01f);            /* k2 */
        putf(b, r + 56, 2.0f + (float)i);                            /* edge blur */
        putf(b, r + 60, 1.5f * (float)(i % 4));                      /* lateral colour */
        putf(b, r + 68, 0.3f + 0.1f * (float)(i % 7));               /* fall-off */
        putf(b, r + 72, 0.5f);                                       /* tint */
        putf(b, r + 76, i == L - 1 ? (float)(M + 3) : (float)(i % M)); /* its map (the last one asks past the end) */
        for (uint32_t j = 0; j < n; j++)
        {
            const float x = (float)j / (float)(n - 1);
            putf(b, r + 88 + 4 * (0 * n + j), 1.0f - (0.5f + 0.04f * (float)i) * x * x);
            putf(b, r + 88 + 4 * (1 * n + j), x * x * (1.0f + 0.1f * (float)i));
            putf(b, r + 88 + 4 * (2 * n + j), 0.5f * x * x * x);
            for (int c = 0; c < 3; c++)
                putf(b, r + 88 + 4 * ((3 + c) * n + j), 1.0f + 0.08f * (float)(c - 1) * x);
        }
    }
    for (uint32_t m = 0; m < M; m++)
    {
        uint8_t *p = b.data() + 16 + L * each + (size_t)m * WL_MAP_BYTES;
        const float rad = 30.0f + 10.0f * (float)m;
        for (int y = 0; y < (int)WLG_SIDE; y++)
            for (int x = 0; x < (int)WLG_SIDE; x++)
            {
                const float dx = (float)x - 64.0f - (float)m, dy = (float)y - 60.0f, d = sqrtf(dx * dx + dy * dy);
                p[y * WLG_SIDE + x] = d < rad ? (uint8_t)(120 + (x * 7 + y * 3 + m * 11) % 100) : 0;
            }
    }
    return b;
}
/* a forward reader over a file in memory that remembers how far it went */
struct Fwd
{
    const std::vector<uint8_t> *f;
    size_t at = 0;
    long cut = -1; /* fail once this many bytes are asked for */
    bool operator()(void *p, size_t n)
    {
        if (at + n > f->size() || (cut >= 0 && (long)(at + n) > cut))
            return false;
        if (p)
            memcpy(p, f->data() + at, n);
        at += n;
        return true;
    }
};
static const struct
{
    int amt, ana;
    uint32_t w, h;
    int stop; /* G4: the Aperture row (0 AS THE LENS) */
} SET[5] = {{100, 100, 3840, 2160, 0}, {100, 200, 3840, 2160, 280}, {200, 100, 2560, 1440, 0}, {50, 133, 1920, 1080, 140},
            {150, 180, 3440, 1440, 560}};

static uint32_t g_tmp[WLG_WORDS], g_ref[WLG_WORDS];
static uint8_t g_mini[WL_MINI_MAX];

/* every lens of a file at the five settings: the one-lens read and bake against the whole file's */
static int mini_against_full(const std::vector<uint8_t> &file, bool all_rows)
{
    wlg_file f;
    if (!wlg_open(f, file.data(), file.size()))
        return -1;
    int bad = 0;
    for (uint32_t l = 1; l <= f.lenses; l++)
        for (const auto &s : SET)
        {
            const wl_key k{(int)l, s.amt, s.ana, wl_asp(s.w, s.h), s.stop};
            CHECK(wlg_bake(f, l, (uint32_t)s.amt, wl_fstop(s.stop), s.w, s.h, g_ref, (float)s.ana * 0.01f));
            Fwd rd{&file};
            uint64_t bytes = 0;
            const char *why = wl_mini_read(rd, file.size(), l, g_mini, &bytes);
            CHECK(why == nullptr);
            if (why)
            {
                fprintf(stderr, "  lens %u: %s\n", l, why);
                bad++;
                continue;
            }
            CHECK(rd.at <= file.size());
            uint32_t c3[WL_HALF_WORDS];
            CHECK(wl_bake_curves(g_mini, bytes, 1u, k, g_tmp, c3) == nullptr);
            const bool same3 = memcmp(c3, g_ref + WLG_CURVES_AT, WL_HALF_BYTES) == 0;
            CHECK(same3);
            if (all_rows)
                CHECK(memcmp(g_tmp, g_ref, WLG_BYTES) == 0); /* the bokeh map and its box too */
            /* the whole file through the same call (lens l, not 1) */
            uint32_t c3b[WL_HALF_WORDS];
            CHECK(wl_bake_curves(file.data(), file.size(), l, k, g_tmp, c3b) == nullptr);
            CHECK(memcmp(c3, c3b, WL_HALF_BYTES) == 0);
            bad += !same3;
        }
    return bad;
}
static void test_cpu(void)
{
    /* the rows' values */
    CHECK(wl_amt_clamp(0) == 25 && wl_amt_clamp(25) == 25 && wl_amt_clamp(100) == 100 && wl_amt_clamp(999) == 200);
    CHECK(wl_ana_clamp(-5) == 100 && wl_ana_clamp(100) == 100 && wl_ana_clamp(116) == 100 && wl_ana_clamp(133) == 133 &&
          wl_ana_clamp(150) == 150 && wl_ana_clamp(180) == 180 && wl_ana_clamp(200) == 200 && wl_ana_clamp(500) == 200);
    CHECK(wl_word(false, 1) == 0u && wl_word(true, 0) == WL_WORD_ON && wl_word(true, 1) == (WL_WORD_ON | WL_WORD_HALF));
    CHECK(((WL_WORD_ON | WL_WORD_HALF) & 0x1fffffu) == 0u);
    CHECK(wl_asp(3840, 2160) == 1777u && wl_asp(2560, 1440) == 1777u && wl_asp(0, 0) == 1777u && wl_asp(3440, 1440) == 2388u);
    /* halves back to floats */
    const float hv[] = {0.f, 1.f, -2.5f, 0.0009765625f, 65504.f, 1.35f, 0.333f};
    for (float v : hv)
        CHECK(fabsf(wl_half_f(wlg_half(v)) - v) <= fabsf(v) * 1e-3f + 1e-7f);
    /* made-up files: two shapes */
    for (const auto &shape : {std::vector<uint32_t>{7, 3, 33}, std::vector<uint32_t>{4, 1, 2}, std::vector<uint32_t>{3, 5, 1024}})
    {
        const std::vector<uint8_t> f = make_wld(shape[0], shape[1], shape[2]);
        CHECK(mini_against_full(f, true) == 0);
    }
    const std::vector<uint8_t> f = make_wld(6, 3, 17);
    uint64_t bytes = 0;
    CHECK(!wl_why_whole_file(nullptr));
    {
        Fwd rd{&f};
        const char *w = wl_mini_read(rd, f.size(), 0, g_mini, &bytes);
        CHECK(w != nullptr && bytes == 0 && !wl_why_whole_file(w)); /* one lens: the menu keeps its rows open */
    }
    {
        Fwd rd{&f};
        const char *w = wl_mini_read(rd, f.size(), 7, g_mini, &bytes);
        CHECK(w != nullptr && !wl_why_whole_file(w));
    }
    {
        Fwd rd{&f};
        CHECK(wl_why_whole_file(wl_mini_read(rd, f.size() - 1, 2, g_mini, &bytes))); /* size against the header: the file */
    }
    for (long cut : {0L, 10L, 16L + 100L, (long)f.size() - 5})
    {
        Fwd rd{&f};
        rd.cut = cut;
        CHECK(wl_why_whole_file(wl_mini_read(rd, f.size(), 6, g_mini, &bytes))); /* a read that fails anywhere: the file */
    }
    {
        std::vector<uint8_t> g = f;
        g[0] = 'X';
        Fwd rd{&g};
        CHECK(wl_why_whole_file(wl_mini_read(rd, g.size(), 1, g_mini, &bytes)));
    }
    {
        std::vector<uint8_t> g = f;
        putf(g, 16 + 1 * (88 + 24 * 17) + 88 + 4 * 5, NAN); /* lens 2's light curve */
        Fwd rd{&g};
        CHECK(wl_mini_read(rd, g.size(), 2, g_mini, &bytes) == nullptr);
        uint32_t c3[WL_HALF_WORDS];
        CHECK(wl_bake_curves(g_mini, bytes, 1u, wl_key{2, 100, 100, 1777u, 0}, g_tmp, c3) != nullptr);
        Fwd rd3{&g};
        CHECK(wl_mini_read(rd3, g.size(), 3, g_mini, &bytes) == nullptr); /* the other lenses are taken */
        CHECK(wl_bake_curves(g_mini, bytes, 1u, wl_key{3, 100, 100, 1777u, 0}, g_tmp, c3) == nullptr);
    }
    /* the figures: no lens bends 0 px; a lens with k1 > 0 moves the corner */
    {
        uint32_t c3[WL_HALF_WORDS] = {};
        memset(g_tmp, 0, WLG_BYTES);
        wlg_put(g_tmp, 0, 130, 0.f, 0.f, 1.f, 1.f);
        for (int x = 0; x < (int)WLG_SIDE; x++)
            wlg_put(g_tmp, x, 129, 1.f, 1.f, 1.f, 0.f);
        memcpy(c3, g_tmp + WLG_CURVES_AT, WL_HALF_BYTES);
        const wl_figs a = wl_figures(c3, 1777u, 3840u);
        CHECK(a.light == 1.f && a.shift_px == 0.f && a.fringe_px == 0.f && a.scale == 1.f);
        wlg_put(g_tmp, 0, 130, 0.1f, 0.f, 1.f / 1.1f, 1.f);
        memcpy(c3, g_tmp + WLG_CURVES_AT, WL_HALF_BYTES);
        CHECK(wl_figures(c3, 1777u, 3840u).shift_px < 1.f); /* the corners are kept */
        wlg_put(g_tmp, 0, 130, 0.1f, 0.f, 1.f, 1.f);
        memcpy(c3, g_tmp + WLG_CURVES_AT, WL_HALF_BYTES);
        CHECK(fabsf(wl_figures(c3, 1777u, 3840u).shift_px - 0.1f * 0.5f * sqrtf(3840.f * 3840.f + 2160.f * 2160.f)) < 3.f);
    }
}

/* G4 (lensstop-1218): the lens stopped down by the Aperture row. The PC's own unit-test lens (glass.rs tests lens():
 * own f/2, crop 1, k 0.1 / -0.05, blur 40, fringe 8, vignette 1, cast 1, 64 samples, light 1 -> 0.25, blur and colour
 * 0 -> 1, tint 1 1 / 1 1 / 1 0.9) as a one-lens file */
static std::vector<uint8_t> make_pc_lens(void)
{
    const uint32_t L = 1, M = 1, n = 64;
    const size_t each = 88 + 24 * (size_t)n;
    std::vector<uint8_t> b(16 + L * each + (size_t)M * WL_MAP_BYTES, 0);
    memcpy(b.data(), "WLD1", 4);
    memcpy(b.data() + 4, &L, 4);
    memcpy(b.data() + 8, &M, 4);
    memcpy(b.data() + 12, &n, 4);
    const size_t r = 16;
    snprintf((char *)b.data() + r, 40, "PC TEST LENS");
    putf(b, r + 40, 2.0f);
    putf(b, r + 44, 1.0f);
    putf(b, r + 48, 0.1f);
    putf(b, r + 52, -0.05f);
    putf(b, r + 56, 40.0f);
    putf(b, r + 60, 8.0f);
    putf(b, r + 68, 1.0f);
    putf(b, r + 72, 1.0f);
    putf(b, r + 76, 0.0f);
    const float ends[6][2] = {{1.0f, 0.25f}, {0.0f, 1.0f}, {0.0f, 1.0f}, {1.0f, 1.0f}, {1.0f, 1.0f}, {1.0f, 0.9f}};
    for (uint32_t c = 0; c < 6; c++)
        for (uint32_t j = 0; j < n; j++)
            putf(b, r + 88 + 4 * (c * n + j), ends[c][0] + (ends[c][1] - ends[c][0]) * (float)j / 63.0f);
    uint8_t *p = b.data() + 16 + L * each;
    for (int y = 0; y < (int)WLG_SIDE; y++)
        for (int x = 0; x < (int)WLG_SIDE; x++)
            p[y * WLG_SIDE + x] = (x - 64) * (x - 64) + (y - 64) * (y - 64) < 40 * 40 ? 200 : 0;
    return b;
}
static void test_stop(void)
{
    /* the key and the row's f-number */
    CHECK(wl_fstop(0) == 0.f && wl_fstop(-1) == 0.f && wl_fstop(50) == 0.7f && wl_fstop(70) == 0.7f &&
          fabsf(wl_fstop(280) - 2.8f) < 1e-6f && fabsf(wl_fstop(1600) - 16.f) < 1e-6f);
    CHECK(!wl_key_eq(wl_key{1, 100, 100, 1777u, 0}, wl_key{1, 100, 100, 1777u, 280}));
    CHECK(wl_key_eq(wl_key{1, 100, 100, 1777u, 280}, wl_key{1, 100, 100, 1777u, 280}));
    CHECK(!wl_key_eq(wl_key{1, 100, 100, 1777u, 0}, wl_key{4, 100, 100, 1777u, 0})); /* AS THE LENS + another lens */

    /* the PC's lens: the corner texel 127 against the PC's formula (glass.rs bake: open = min(own / N, 1) in
     * thousandths; row 128 r = 0.5 blur px open, row 129 = light^open, row 130 texel 2 a = open) */
    const std::vector<uint8_t> f = make_pc_lens();
    uint32_t wide[WL_HALF_WORDS], c3[WL_HALF_WORDS];
    CHECK(wl_bake_curves(f.data(), f.size(), 1u, wl_key{1, 100, 100, 1777u, 0}, g_tmp, wide) == nullptr);
    CHECK(fabsf(wl_cv(wide, 127, 128, 0) * WLG_WIDE - 20.f) < 0.1f);   /* the PC's assert: 20 px of 3840 */
    CHECK(fabsf(wl_cv(wide, 127, 129, 0) - 0.25f) < 1e-3f && wl_cv(wide, 127, 129, 2) < 0.23f);
    CHECK(wl_cv(wide, 2, 130, 3) == 1.f);
    for (int stop : {95, 140, 200}) /* wider than the lens's own f/2: wide open, the same bytes */
    {
        CHECK(wl_bake_curves(f.data(), f.size(), 1u, wl_key{1, 100, 100, 1777u, stop}, g_tmp, c3) == nullptr);
        CHECK(memcmp(c3, wide, WL_HALF_BYTES) == 0);
    }
    const struct
    {
        int stop;
        float open, px, light;
    } want[] = {{280, 0.714f, 14.28f, 0.37163f}, {400, 0.5f, 10.f, 0.5f},     {560, 0.357f, 7.14f, 0.60961f},
                {800, 0.25f, 5.f, 0.70711f},     {1600, 0.125f, 2.5f, 0.84090f}};
    for (const auto &w : want)
    {
        CHECK(wl_bake_curves(f.data(), f.size(), 1u, wl_key{1, 100, 100, 1777u, w.stop}, g_tmp, c3) == nullptr);
        const float open = wl_cv(c3, 2, 130, 3), px = wl_cv(c3, 127, 128, 0) * WLG_WIDE, li = wl_cv(c3, 127, 129, 0);
        CHECK(fabsf(open - w.open) < 5e-4f);
        CHECK(fabsf(px - w.px) < 0.02f);
        CHECK(fabsf(li - w.light) < 1e-3f && fabsf(wl_cv(c3, 127, 129, 1) - w.light) < 1e-3f);
        if (fabsf(open - w.open) >= 5e-4f || fabsf(px - w.px) >= 0.02f || fabsf(li - w.light) >= 1e-3f)
            fprintf(stderr, "  stop %d: open %.4f px %.3f light %.4f\n", w.stop, open, px, li);
        /* only what the PC scales moves: lateral colour (row 128 g), the distortion, the box, the squeeze are the
         * wide-open bytes */
        bool same = true;
        for (uint32_t x = 0; x < WLG_SIDE; x++)
            same = same && (c3[2 * x] >> 16) == (wide[2 * x] >> 16) && c3[2 * x + 1] == wide[2 * x + 1];
        for (uint32_t x : {0u, 1u, 3u})
        {
            const uint32_t i = 2 * (2 * WLG_SIDE + x);
            same = same && c3[i] == wide[i] && c3[i + 1] == wide[i + 1];
        }
        CHECK(same);
        /* the bake the row asks for is wlg_bake at its f-number */
        wlg_file wf;
        CHECK(wlg_open(wf, f.data(), f.size()) && wlg_bake(wf, 1u, 100u, (float)w.stop * 0.01f, 3840u, 2160u, g_ref));
        CHECK(memcmp(c3, g_ref + WLG_CURVES_AT, WL_HALF_BYTES) == 0);
    }
    /* the PC's own stopped-down assert (open 250): a quarter of the blur, the light near even */
    CHECK(wl_bake_curves(f.data(), f.size(), 1u, wl_key{1, 100, 100, 1777u, 800}, g_tmp, c3) == nullptr);
    CHECK(fabsf(wl_cv(c3, 127, 128, 0) * WLG_WIDE - 5.f) < 0.05f && fabsf(wl_cv(c3, 127, 129, 0) - powf(0.25f, 0.25f)) < 2e-3f);

    /* made-up lenses (own f/1.4 .. f/2.9): the opening is min(own / N, 1) in thousandths, the edge blur x it */
    const std::vector<uint8_t> m = make_wld(6, 3, 17);
    for (uint32_t l = 1; l <= 6; l++)
    {
        const float own = 1.4f + 0.3f * (float)(l - 1);
        CHECK(wl_bake_curves(m.data(), m.size(), l, wl_key{(int)l, 100, 100, 1777u, 0}, g_tmp, wide) == nullptr);
        for (int stop : {280, 560})
        {
            CHECK(wl_bake_curves(m.data(), m.size(), l, wl_key{(int)l, 100, 100, 1777u, stop}, g_tmp, c3) == nullptr);
            const float open = roundf(fminf(own / ((float)stop * 0.01f), 1.f) * 1000.f) * 1e-3f;
            CHECK(fabsf(wl_cv(c3, 2, 130, 3) - open) < 5e-4f);
            /* under the half's smallest normal (6.1e-5 = 0.23 px of 3840) wlg_half writes 0 */
            const float b0 = wl_cv(wide, 127, 128, 0), b1 = wl_cv(c3, 127, 128, 0), want_b = b0 * open;
            const bool ok = want_b < 6.104e-5f ? b1 < 6.104e-5f : fabsf(b1 - want_b) <= 2e-3f * b0 + 1e-7f;
            CHECK(ok);
            if (!ok)
                fprintf(stderr, "  lens %u stop %d: wide %.6g stopped %.6g open %.3f\n", l, stop, b0, b1, open);
        }
    }
}

/* ---------------------------------------------------------------- lavapipe: f4_rcas.comp itself */
static VkPhysicalDevice g_pd;
static VkDevice g_dev;
static VkQueue g_q;
static uint32_t g_qf;
static VkCommandPool g_cpool;
static VkDescriptorPool g_dpool;
static VkDescriptorSetLayout g_dsl;
static VkPipelineLayout g_pl;
static VkPipeline g_pipe;
static uint32_t mem_type(uint32_t bits, VkMemoryPropertyFlags want)
{
    VkPhysicalDeviceMemoryProperties mp;
    vkGetPhysicalDeviceMemoryProperties(g_pd, &mp);
    for (uint32_t t = 0; t < mp.memoryTypeCount; t++)
        if ((bits >> t & 1u) && (mp.memoryTypes[t].propertyFlags & want) == want)
            return t;
    fprintf(stderr, "no memory type\n");
    exit(2);
}
struct Buf
{
    VkBuffer b = VK_NULL_HANDLE;
    VkDeviceMemory m = VK_NULL_HANDLE;
    void *p = nullptr;
};
static Buf buf_make(VkDeviceSize n, VkBufferUsageFlags u)
{
    Buf b;
    VkBufferCreateInfo bi{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};
    bi.size = n < 16 ? 16 : n;
    bi.usage = u;
    CK(vkCreateBuffer(g_dev, &bi, nullptr, &b.b));
    VkMemoryRequirements mr;
    vkGetBufferMemoryRequirements(g_dev, b.b, &mr);
    VkMemoryAllocateInfo ai{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
    ai.allocationSize = mr.size;
    ai.memoryTypeIndex = mem_type(mr.memoryTypeBits, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
    CK(vkAllocateMemory(g_dev, &ai, nullptr, &b.m));
    CK(vkBindBufferMemory(g_dev, b.b, b.m, 0));
    CK(vkMapMemory(g_dev, b.m, 0, VK_WHOLE_SIZE, 0, &b.p));
    memset(b.p, 0, (size_t)bi.size);
    return b;
}
static void buf_free(Buf &b)
{
    vkUnmapMemory(g_dev, b.m);
    vkDestroyBuffer(g_dev, b.b, nullptr);
    vkFreeMemory(g_dev, b.m, nullptr);
    b = Buf();
}
struct Img
{
    VkImage i = VK_NULL_HANDLE;
    VkDeviceMemory m = VK_NULL_HANDLE;
    VkImageView v = VK_NULL_HANDLE;
};
static Img img_make(uint32_t w, uint32_t h, VkFormat fmt, VkImageUsageFlags u)
{
    Img o;
    VkImageCreateInfo ici{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
    ici.imageType = VK_IMAGE_TYPE_2D;
    ici.format = fmt;
    ici.extent = {w, h, 1};
    ici.mipLevels = ici.arrayLayers = 1;
    ici.samples = VK_SAMPLE_COUNT_1_BIT;
    ici.tiling = VK_IMAGE_TILING_OPTIMAL;
    ici.usage = u | VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT;
    CK(vkCreateImage(g_dev, &ici, nullptr, &o.i));
    VkMemoryRequirements mr;
    vkGetImageMemoryRequirements(g_dev, o.i, &mr);
    VkMemoryAllocateInfo ai{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
    ai.allocationSize = mr.size;
    ai.memoryTypeIndex = mem_type(mr.memoryTypeBits, 0);
    CK(vkAllocateMemory(g_dev, &ai, nullptr, &o.m));
    CK(vkBindImageMemory(g_dev, o.i, o.m, 0));
    VkImageViewCreateInfo vci{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
    vci.image = o.i;
    vci.viewType = VK_IMAGE_VIEW_TYPE_2D;
    vci.format = fmt;
    vci.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
    CK(vkCreateImageView(g_dev, &vci, nullptr, &o.v));
    return o;
}
static void img_free(Img &o)
{
    vkDestroyImageView(g_dev, o.v, nullptr);
    vkDestroyImage(g_dev, o.i, nullptr);
    vkFreeMemory(g_dev, o.m, nullptr);
    o = Img();
}
static VkPipeline make_pipe(const char *spv_path)
{
    FILE *f = fopen(spv_path, "rb");
    if (!f)
    {
        fprintf(stderr, "cannot read %s\n", spv_path);
        exit(2);
    }
    std::vector<uint32_t> w;
    uint32_t x;
    while (fread(&x, 4, 1, f) == 1)
        w.push_back(x);
    fclose(f);
    VkShaderModuleCreateInfo sci{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO};
    sci.codeSize = w.size() * 4;
    sci.pCode = w.data();
    VkShaderModule sm;
    CK(vkCreateShaderModule(g_dev, &sci, nullptr, &sm));
    VkComputePipelineCreateInfo cci{VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO};
    cci.stage = {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO};
    cci.stage.stage = VK_SHADER_STAGE_COMPUTE_BIT;
    cci.stage.module = sm;
    cci.stage.pName = "main";
    cci.layout = g_pl;
    VkPipeline pipe;
    CK(vkCreateComputePipelines(g_dev, VK_NULL_HANDLE, 1, &cci, nullptr, &pipe));
    return pipe;
}
static void gpu_init(const char *spv_path)
{
    VkApplicationInfo app{VK_STRUCTURE_TYPE_APPLICATION_INFO};
    app.apiVersion = VK_API_VERSION_1_1;
    VkInstanceCreateInfo ici{VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO};
    ici.pApplicationInfo = &app;
    VkInstance inst;
    CK(vkCreateInstance(&ici, nullptr, &inst));
    uint32_t n = 0;
    vkEnumeratePhysicalDevices(inst, &n, nullptr);
    if (!n)
    {
        fprintf(stderr, "no Vulkan device (lavapipe: VK_ICD_FILENAMES=/usr/share/vulkan/icd.d/lvp_icd.json)\n");
        exit(2);
    }
    std::vector<VkPhysicalDevice> pds(n);
    vkEnumeratePhysicalDevices(inst, &n, pds.data());
    g_pd = pds[0];
    uint32_t qn = 0;
    vkGetPhysicalDeviceQueueFamilyProperties(g_pd, &qn, nullptr);
    std::vector<VkQueueFamilyProperties> qf(qn);
    vkGetPhysicalDeviceQueueFamilyProperties(g_pd, &qn, qf.data());
    for (g_qf = 0; g_qf < qn && !(qf[g_qf].queueFlags & VK_QUEUE_COMPUTE_BIT); g_qf++)
        ;
    const float prio = 1.0f;
    VkDeviceQueueCreateInfo qci{VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO};
    qci.queueFamilyIndex = g_qf;
    qci.queueCount = 1;
    qci.pQueuePriorities = &prio;
    VkDeviceCreateInfo dci{VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO};
    dci.queueCreateInfoCount = 1;
    dci.pQueueCreateInfos = &qci;
    CK(vkCreateDevice(g_pd, &dci, nullptr, &g_dev));
    vkGetDeviceQueue(g_dev, g_qf, 0, &g_q);
    VkCommandPoolCreateInfo cpi{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO};
    cpi.queueFamilyIndex = g_qf;
    cpi.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
    CK(vkCreateCommandPool(g_dev, &cpi, nullptr, &g_cpool));
    VkDescriptorPoolSize ps[4] = {{VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, 2}, {VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, 1},
                                  {VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 1}, {VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 4}};
    VkDescriptorPoolCreateInfo dpi{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};
    dpi.flags = VK_DESCRIPTOR_POOL_CREATE_FREE_DESCRIPTOR_SET_BIT;
    dpi.maxSets = 1;
    dpi.poolSizeCount = 4;
    dpi.pPoolSizes = ps;
    CK(vkCreateDescriptorPool(g_dev, &dpi, nullptr, &g_dpool));
    /* f4_rcas.comp's eight bindings, as fsr4_f4.inc k_f4_rcas_b */
    const VkDescriptorType T[8] = {VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE,  VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE,
                                   VK_DESCRIPTOR_TYPE_STORAGE_IMAGE,  VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,
                                   VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
                                   VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER};
    VkDescriptorSetLayoutBinding lb[8];
    for (uint32_t i = 0; i < 8; i++)
        lb[i] = {i, T[i], 1, VK_SHADER_STAGE_COMPUTE_BIT, nullptr};
    VkDescriptorSetLayoutCreateInfo lci{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};
    lci.bindingCount = 8;
    lci.pBindings = lb;
    CK(vkCreateDescriptorSetLayout(g_dev, &lci, nullptr, &g_dsl));
    VkPipelineLayoutCreateInfo plci{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
    plci.setLayoutCount = 1;
    plci.pSetLayouts = &g_dsl;
    CK(vkCreatePipelineLayout(g_dev, &plci, nullptr, &g_pl));
    g_pipe = make_pipe(spv_path);
}
static uint16_t to_half(float v)
{
    return (uint16_t)wlg_half(v);
}
static void barrier(VkCommandBuffer cb, VkImage i, VkImageLayout from, VkImageLayout to, VkAccessFlags sa, VkAccessFlags da,
                    VkPipelineStageFlags ss, VkPipelineStageFlags ds)
{
    VkImageMemoryBarrier b{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER};
    b.oldLayout = from;
    b.newLayout = to;
    b.srcAccessMask = sa;
    b.dstAccessMask = da;
    b.srcQueueFamilyIndex = b.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    b.image = i;
    b.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
    vkCmdPipelineBarrier(cb, ss, ds, 0, 0, nullptr, 0, nullptr, 1, &b);
}

#define TW 64u
#define TH 36u
#define UBO_BYTES 256u /* fsr4_f4.inc F4_UBO_BYTES (LENSFX: + fxa, fxb at 192; hdrsdr: the trim at 224..239, 0 here;
                        * O17: the exposure at 240) */
/* the made-up frame: the history (mu-law model colour), the post kernel's picture in the output (7, alpha 0.25) */
static float hist_at(uint32_t x, uint32_t y, int c)
{
    return 0.35f + 0.18f * sinf(0.37f * (float)x + 1.1f * (float)c) * cosf(0.29f * (float)y - 0.4f * (float)c) +
           0.002f * (float)((x * 7 + y * 13) % 5);
}
struct Run
{
    float sharp = 0.f;
    uint32_t grade = 0u;
    uint32_t film = 0u;
    float film_k = 0.f;
    std::vector<uint32_t> ftab; /* binding 4, the film's two tables (none: 16 bytes of 0) */
    float fx[8] = {}; /* LENSFX: UBO bytes 192..223 (wx_fx.h wx_ubo) */
    float evmul = 0.f; /* O17: UBO byte 240, 2^EV (0 = none) */
    VkPipeline pipe = VK_NULL_HANDLE; /* another kernel (the one before LENSFX); none: the worktree's */
    std::vector<uint32_t> lens = std::vector<uint32_t>(2 * WL_HALF_WORDS, 0u); /* the two halves */
    /* G1 (THIET-KE-FILMOFF-1218.md 5): WindyFilm's effects - UBO byte 120 the grain word (wf_grain.h wf_gword | the
     * halation / streak / Lab / mist bits), 124 the block's frame, 128..191 the grain's constants; binding 5 the grain template,
     * binding 6 the halation's levels (none: 16 bytes of 0) */
    uint32_t grain = 0u, frame = 0u;
    uint32_t gx[16] = {}; /* 128..191: the tone's template constants (64 bytes) or Lab's numbers (32) */
    std::vector<uint32_t> gtile, hal;
    float ex0 = 1.0f; /* the exposure texel (G1's k 0 case: 0) */
};
/* f4_rcas.comp over the frame: rgba of every pixel (floats from the rgba16f output) */
static std::vector<float> gpu_run(const Run &r)
{
    Img hist = img_make(TW, TH, VK_FORMAT_R16G16B16A16_SFLOAT, VK_IMAGE_USAGE_SAMPLED_BIT);
    Img expo = img_make(8, 1, VK_FORMAT_R32_SFLOAT, VK_IMAGE_USAGE_SAMPLED_BIT);
    Img out = img_make(TW, TH, VK_FORMAT_R16G16B16A16_SFLOAT, VK_IMAGE_USAGE_STORAGE_BIT);
    Buf up = buf_make(TW * TH * 8 * 2 + 64, VK_BUFFER_USAGE_TRANSFER_SRC_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT);
    Buf down = buf_make(TW * TH * 8, VK_BUFFER_USAGE_TRANSFER_DST_BIT);
    Buf ubo = buf_make(UBO_BYTES, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT);
    const size_t fbytes = r.ftab.empty() ? 16u : r.ftab.size() * 4u;
    const size_t gbytes = r.gtile.empty() ? 16u : r.gtile.size() * 4u, hbytes = r.hal.empty() ? 16u : r.hal.size() * 4u;
    Buf film = buf_make(fbytes, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT), grain = buf_make(gbytes, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT),
        hal = buf_make(hbytes, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT);
    if (!r.gtile.empty())
        memcpy(grain.p, r.gtile.data(), gbytes);
    if (!r.hal.empty())
        memcpy(hal.p, r.hal.data(), hbytes);
    Buf lens = buf_make(2 * WL_HALF_BYTES, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT);
    memcpy(lens.p, r.lens.data(), 2 * WL_HALF_BYTES);
    if (!r.ftab.empty())
        memcpy(film.p, r.ftab.data(), fbytes);
    uint16_t *hp = (uint16_t *)up.p;
    for (uint32_t y = 0; y < TH; y++)
        for (uint32_t x = 0; x < TW; x++)
        {
            uint16_t *q = hp + 4 * (y * TW + x), *o = hp + 4 * (TW * TH + y * TW + x);
            for (int c = 0; c < 3; c++)
                q[c] = to_half(hist_at(x, y, c)), o[c] = to_half(7.0f);
            q[3] = to_half(1.0f), o[3] = to_half(0.25f);
        }
    const float ex[8] = {r.ex0, 0.18f, 0, 0, 0, 0, 0, 0}; /* the exposure (1 but in the k 0 case), the scene's mean 0.18 */
    memcpy((uint8_t *)up.p + TW * TH * 16, ex, 32);
    uint8_t *u = (uint8_t *)ubo.p;
    const uint32_t ui[5] = {TW, TH, 0u, TW / 2, TH / 2};
    memcpy(u + 64, ui, 20);
    const float pe[2] = {1.0f, 1.0f};
    memcpy(u + 84, pe, 8);
    const float rs[2] = {0.0f, r.sharp};
    memcpy(u + 92, rs, 8);
    memcpy(u + 100, &r.grade, 4);
    memcpy(u + 112, &r.film, 4);
    memcpy(u + 116, &r.film_k, 4);
    memcpy(u + 120, &r.grain, 4);
    memcpy(u + 124, &r.frame, 4);
    memcpy(u + 128, r.gx, 64);
    memcpy(u + 192, r.fx, 32);
    memcpy(u + 240, &r.evmul, 4);

    VkDescriptorSetAllocateInfo dai{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};
    dai.descriptorPool = g_dpool;
    dai.descriptorSetCount = 1;
    dai.pSetLayouts = &g_dsl;
    VkDescriptorSet set;
    CK(vkAllocateDescriptorSets(g_dev, &dai, &set));
    VkDescriptorImageInfo ii[3] = {{VK_NULL_HANDLE, hist.v, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL},
                                   {VK_NULL_HANDLE, expo.v, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL},
                                   {VK_NULL_HANDLE, out.v, VK_IMAGE_LAYOUT_GENERAL}};
    VkDescriptorBufferInfo bi[5] = {{ubo.b, 0, UBO_BYTES}, {film.b, 0, VK_WHOLE_SIZE}, {grain.b, 0, VK_WHOLE_SIZE},
                                    {hal.b, 0, VK_WHOLE_SIZE}, {lens.b, 0, VK_WHOLE_SIZE}};
    VkWriteDescriptorSet wr[8];
    for (uint32_t i = 0; i < 8; i++)
    {
        wr[i] = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};
        wr[i].dstSet = set;
        wr[i].dstBinding = i;
        wr[i].descriptorCount = 1;
        wr[i].descriptorType = i < 2 ? VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE : i == 2 ? VK_DESCRIPTOR_TYPE_STORAGE_IMAGE
                               : i == 3 ? VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER
                                        : VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
        if (i < 3)
            wr[i].pImageInfo = &ii[i];
        else
            wr[i].pBufferInfo = &bi[i - 3];
    }
    vkUpdateDescriptorSets(g_dev, 8, wr, 0, nullptr);
    VkCommandBufferAllocateInfo cai{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};
    cai.commandPool = g_cpool;
    cai.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    cai.commandBufferCount = 1;
    VkCommandBuffer cb;
    CK(vkAllocateCommandBuffers(g_dev, &cai, &cb));
    VkCommandBufferBeginInfo cbi{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
    CK(vkBeginCommandBuffer(cb, &cbi));
    const VkPipelineStageFlags TOP = VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, XF = VK_PIPELINE_STAGE_TRANSFER_BIT,
                               CS = VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT;
    for (VkImage im : {hist.i, expo.i, out.i})
        barrier(cb, im, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 0, VK_ACCESS_TRANSFER_WRITE_BIT, TOP, XF);
    VkBufferImageCopy c{};
    c.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
    c.imageExtent = {TW, TH, 1};
    vkCmdCopyBufferToImage(cb, up.b, hist.i, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &c);
    c.bufferOffset = TW * TH * 8;
    vkCmdCopyBufferToImage(cb, up.b, out.i, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &c);
    c.bufferOffset = TW * TH * 16;
    c.imageExtent = {8, 1, 1};
    vkCmdCopyBufferToImage(cb, up.b, expo.i, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &c);
    for (VkImage im : {hist.i, expo.i})
        barrier(cb, im, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                VK_ACCESS_TRANSFER_WRITE_BIT, VK_ACCESS_SHADER_READ_BIT, XF, CS);
    barrier(cb, out.i, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_GENERAL, VK_ACCESS_TRANSFER_WRITE_BIT,
            VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_SHADER_WRITE_BIT, XF, CS);
    vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_COMPUTE, r.pipe != VK_NULL_HANDLE ? r.pipe : g_pipe);
    vkCmdBindDescriptorSets(cb, VK_PIPELINE_BIND_POINT_COMPUTE, g_pl, 0, 1, &set, 0, nullptr);
    vkCmdDispatch(cb, (TW + 7) / 8, (TH + 7) / 8, 1);
    barrier(cb, out.i, VK_IMAGE_LAYOUT_GENERAL, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_ACCESS_SHADER_WRITE_BIT,
            VK_ACCESS_TRANSFER_READ_BIT, CS, XF);
    c.bufferOffset = 0;
    c.imageExtent = {TW, TH, 1};
    vkCmdCopyImageToBuffer(cb, out.i, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, down.b, 1, &c);
    VkMemoryBarrier mb{VK_STRUCTURE_TYPE_MEMORY_BARRIER};
    mb.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
    mb.dstAccessMask = VK_ACCESS_HOST_READ_BIT;
    vkCmdPipelineBarrier(cb, XF, VK_PIPELINE_STAGE_HOST_BIT, 0, 1, &mb, 0, nullptr, 0, nullptr);
    CK(vkEndCommandBuffer(cb));
    VkSubmitInfo si{VK_STRUCTURE_TYPE_SUBMIT_INFO};
    si.commandBufferCount = 1;
    si.pCommandBuffers = &cb;
    CK(vkQueueSubmit(g_q, 1, &si, VK_NULL_HANDLE));
    CK(vkQueueWaitIdle(g_q));
    std::vector<float> o(TW * TH * 4);
    const uint16_t *d = (const uint16_t *)down.p;
    for (size_t i = 0; i < o.size(); i++)
        o[i] = wl_half_f(d[i]);
    vkFreeCommandBuffers(g_dev, g_cpool, 1, &cb);
    CK(vkFreeDescriptorSets(g_dev, g_dpool, 1, &set));
    img_free(hist), img_free(expo), img_free(out);
    buf_free(up), buf_free(down), buf_free(ubo), buf_free(film), buf_free(grain), buf_free(hal), buf_free(lens);
    return o;
}

/* a made-up lens's rows 128-130 into a half: the distortion (k1 k2 scale), the light at the corner (falling as h^2),
 * the colour spread at the corner (growing as h), the anamorphic */
static void lens_half(std::vector<uint32_t> &t, int half, float a, float b, float z, float light_corner, float ca_corner,
                      float squeeze = 1.f)
{
    std::vector<uint32_t> full(WLG_WORDS, 0u);
    for (int x = 0; x < (int)WLG_SIDE; x++)
    {
        const float h = (float)x / (float)(WLG_SIDE - 1);
        wlg_put(full.data(), x, 128, 0.f, ca_corner * h, 0.f, 0.f);
        const float l = 1.f + (light_corner - 1.f) * h * h, tint = 0.05f * (1.f - light_corner) * h * h; /* warmer out */
        wlg_put(full.data(), x, 129, l, l * (1.f - tint), l * (1.f + tint), 0.f);
    }
    wlg_put(full.data(), 0, 130, a, b, z, 1.f);
    wlg_put(full.data(), 3, 130, squeeze, 0.f, 0.f, 0.f);
    memcpy(t.data() + (size_t)half * WL_HALF_WORDS, full.data() + WLG_CURVES_AT, WL_HALF_BYTES);
}
/* the CPU mirror of wl_glass.glsl (WL_CURVES_ONLY) and of f4_rcas.comp's plain read */
struct Mirror
{
    const uint32_t *c3;
    float tex(int x, int y, int c) const { return wl_cv(c3, x, y, c); }
    float curve(float h, int row, int c) const
    {
        const float p = fminf(fmaxf(h, 0.f), 1.f) * 127.f;
        const int i = (int)p < 126 ? (int)p : 126;
        const float f = p - (float)i, a = tex(i, row, c), b = tex(i + 1, row, c);
        return a + (b - a) * f;
    }
    void field(float u, float v, float aspect, float &fx, float &fy) const
    {
        const float sq = fmaxf(tex(3, 130, 0), 1.f), ax = aspect / sq, l = sqrtf(ax * ax + 1.f);
        fx = (u * 2.f - 1.f) * ax / l, fy = (v * 2.f - 1.f) / l;
    }
    void warp(float u, float v, float aspect, float &ud, float &vd) const
    {
        float fx, fy;
        field(u, v, aspect, fx, fy);
        const float r2 = fx * fx + fy * fy, m = (1.f + tex(0, 130, 0) * r2 + tex(0, 130, 1) * r2 * r2) * tex(0, 130, 2);
        ud = 0.5f + (u - 0.5f) * m, vd = 0.5f + (v - 0.5f) * m;
    }
};
static float lin(float c)
{
    return fmaxf(exp2f(c * (8.51788f * 1.4426950409f)) - 1.f, 0.f) * (1.f / 150.f);
}
static float hist_q(int x, int y, int c) /* the history as the GPU holds it (half floats), held at the edge */
{
    x = x < 0 ? 0 : x > (int)TW - 1 ? (int)TW - 1 : x;
    y = y < 0 ? 0 : y > (int)TH - 1 ? (int)TH - 1 : y;
    return wl_half_f(to_half(hist_at((uint32_t)x, (uint32_t)y, c)));
}
static float bil(float u, float v, int c)
{
    const float qx = u * (float)TW - 0.5f, qy = v * (float)TH - 0.5f;
    const int ix = (int)floorf(qx), iy = (int)floorf(qy);
    const float fx = qx - (float)ix, fy = qy - (float)iy;
    const float a = hist_q(ix, iy, c), b = hist_q(ix + 1, iy, c), d = hist_q(ix, iy + 1, c), e = hist_q(ix + 1, iy + 1, c);
    return (a + (b - a) * fx) + ((d + (e - d) * fx) - (a + (b - a) * fx)) * fy;
}
/* the expected rgb at p with Sharpness OFF, no grade, no film */
static void expect(const Mirror &m, uint32_t x, uint32_t y, float o[3], int *nreads)
{
    const float aspect = (float)TW / (float)TH;
    const float u = ((float)x + 0.5f) / (float)TW, v = ((float)y + 0.5f) / (float)TH;
    float ud, vd, fx, fy;
    m.warp(u, v, aspect, ud, vd);
    m.field(u, v, aspect, fx, fy);
    const float hl = sqrtf(fx * fx + fy * fy);
    const float amt = m.curve(hl, 128, 1);
    const float dx = (ud - 0.5f) * (float)TW, dy = (vd - 0.5f) * (float)TH;
    int n = (int)ceilf(amt * sqrtf(dx * dx + dy * dy) * 1.4f) + 1;
    n = n < 2 ? 1 : n < 5 ? 5 : n > 9 ? 9 : n;
    *nreads = n;
    float acc[3] = {0, 0, 0}, ws[3] = {0, 0, 0};
    for (int k = 0; k < n; k++)
    {
        float w[3] = {1, 1, 1}, au = ud, av = vd;
        if (n > 1)
        {
            const float t = (float)k / (float)(n - 1) * 2.f - 1.f;
            w[0] = fminf(fmaxf(t * 0.5f + 0.5f, 0.f), 1.f) + 0.001f;
            w[1] = 1.f - fabsf(t) + 0.001f;
            w[2] = fminf(fmaxf(-t * 0.5f + 0.5f, 0.f), 1.f) + 0.001f;
            au = 0.5f + (ud - 0.5f) * (1.f + amt * t), av = 0.5f + (vd - 0.5f) * (1.f + amt * t);
        }
        for (int c = 0; c < 3; c++)
            acc[c] += lin(bil(au, av, c)) * w[c], ws[c] += w[c];
    }
    for (int c = 0; c < 3; c++)
        o[c] = acc[c] / fmaxf(ws[c], 1e-6f) * m.curve(hl, 129, c);
}
static bool near_(float a, float b, float rel)
{
    return fabsf(a - b) <= rel * fabsf(b) + 2e-4f;
}
static void test_gpu(void)
{
    const size_t N = TW * TH;
    /* 1. the lens bits clear, everything OFF: the post kernel's picture stays */
    {
        Run r;
        lens_half(r.lens, 0, 0.3f, 0.f, 0.8f, 0.2f, 0.02f); /* a strong lens in the buffer, not asked for */
        const std::vector<float> o = gpu_run(r);
        bool all7 = true;
        for (size_t i = 0; i < N; i++)
            all7 = all7 && o[4 * i] == 7.f && o[4 * i + 1] == 7.f && o[4 * i + 2] == 7.f && o[4 * i + 3] == 0.25f;
        CHECK(all7);
    }
    /* 2. a lens that does nothing, Sharpness OFF: the history's own picture (as the post kernel makes it), alpha kept */
    std::vector<float> plain;
    {
        Run r;
        lens_half(r.lens, 0, 0.f, 0.f, 1.f, 1.f, 0.f);
        r.grade = WL_WORD_ON;
        plain = gpu_run(r);
        int bad = 0;
        for (uint32_t y = 0; y < TH; y++)
            for (uint32_t x = 0; x < TW; x++)
            {
                const float *q = &plain[4 * (y * TW + x)];
                for (int c = 0; c < 3; c++)
                    bad += !near_(q[c], lin(hist_q((int)x, (int)y, c)), 2e-3f);
                bad += q[3] != 0.25f;
            }
        CHECK(bad == 0);
        if (bad)
            fprintf(stderr, "  2: %d values off\n", bad);
    }
    /* 3. the half bit: half 0 a strong lens, half 1 the one that does nothing - bit 22 reads half 1 */
    {
        Run r;
        lens_half(r.lens, 0, 0.3f, 0.f, 0.8f, 0.2f, 0.02f);
        lens_half(r.lens, 1, 0.f, 0.f, 1.f, 1.f, 0.f);
        r.grade = WL_WORD_ON | WL_WORD_HALF;
        const std::vector<float> o = gpu_run(r);
        CHECK(memcmp(o.data(), plain.data(), o.size() * 4) == 0);
    }
    /* 4. RCAS: a lens that does nothing gives F4l's own sharpened picture back (inside the frame: F4l reads 0 outside it,
     * the lens holds the edge) */
    {
        Run a, b;
        a.sharp = b.sharp = 0.7f;
        lens_half(b.lens, 0, 0.f, 0.f, 1.f, 1.f, 0.f);
        b.grade = WL_WORD_ON;
        const std::vector<float> oa = gpu_run(a), ob = gpu_run(b);
        int bad = 0, sharpened = 0;
        for (uint32_t y = 1; y + 1 < TH; y++)
            for (uint32_t x = 1; x + 1 < TW; x++)
                for (int c = 0; c < 4; c++)
                {
                    const size_t i = 4 * (y * TW + x) + c;
                    bad += !near_(ob[i], oa[i], 2e-3f);
                    sharpened += c < 3 && fabsf(oa[i] - plain[i]) > 1e-3f * plain[i];
                }
        CHECK(bad == 0);
        CHECK(sharpened > (int)(TW * TH / 2)); /* RCAS did change the picture */
        if (bad)
            fprintf(stderr, "  4: %d values off\n", bad);
    }
    /* 5. the light alone: the corner at 30 %, the middle as it was */
    {
        Run r;
        lens_half(r.lens, 0, 0.f, 0.f, 1.f, 0.3f, 0.f);
        r.grade = WL_WORD_ON;
        const std::vector<float> o = gpu_run(r);
        Mirror m{r.lens.data()};
        int bad = 0;
        for (uint32_t y = 0; y < TH; y++)
            for (uint32_t x = 0; x < TW; x++)
            {
                float e[3];
                int n;
                expect(m, x, y, e, &n);
                for (int c = 0; c < 3; c++)
                    bad += !near_(o[4 * (y * TW + x) + c], e[c], 3e-3f);
            }
        CHECK(bad == 0);
        const float mid = o[4 * (18 * TW + 32)], cor = o[0];
        CHECK(near_(mid, plain[4 * (18 * TW + 32)], 3e-3f) && cor < 0.45f * plain[0]);
    }
    /* 6. a distortion (barrel, the middle enlarged to keep the corners) and 7. a colour fringe: against the mirror */
    struct L
    {
        float a, b, z, light, ca, sq;
        bool fringe;
    };
    const L lenses[] = {{0.12f, 0.02f, 1.f / 1.14f, 1.f, 0.f, 1.f, false},
                        {-0.15f, 0.03f, 1.f, 0.6f, 0.f, 1.f, false},
                        {0.05f, 0.f, 1.f / 1.05f, 0.8f, 0.03f, 1.f, true},
                        {0.1f, 0.f, 1.f / 1.1f, 0.7f, 0.05f, 2.f, true},
                        {0.02f, 0.f, 1.f / 1.02f, 0.9f, 0.12f, 1.f, true}}; /* 5 to 9 reads */
    for (const L &l : lenses)
    {
        Run r;
        lens_half(r.lens, 1, l.a, l.b, l.z, l.light, l.ca, l.sq);
        r.grade = WL_WORD_ON | WL_WORD_HALF;
        const std::vector<float> o = gpu_run(r);
        Mirror m{r.lens.data() + WL_HALF_WORDS};
        int bad = 0, many = 0, moved = 0;
        for (uint32_t y = 0; y < TH; y++)
            for (uint32_t x = 0; x < TW; x++)
            {
                float e[3];
                int n;
                expect(m, x, y, e, &n);
                many += n > 1;
                for (int c = 0; c < 3; c++)
                {
                    const float g = o[4 * (y * TW + x) + c];
                    bad += !near_(g, e[c], 4e-3f);
                    moved += fabsf(g - plain[4 * (y * TW + x) + c]) > 0.01f * plain[4 * (y * TW + x) + c];
                }
                bad += o[4 * (y * TW + x) + 3] != 0.25f;
            }
        CHECK(bad == 0);
        CHECK(moved > (int)N / 4);
        CHECK(l.fringe ? many > 0 : many == 0);
        if (bad)
            fprintf(stderr, "  lens a %.2f ca %.2f sq %.1f: %d values off (%d pixels with several reads)\n", (double)l.a,
                    (double)l.ca, (double)l.sq, bad, many);
    }
    /* 8. with Sharpness ON and a fringe: RCAS where one read is enough, the mean of the reads where the colour spreads */
    {
        Run r;
        r.sharp = 0.7f;
        lens_half(r.lens, 0, 0.05f, 0.f, 1.f / 1.05f, 1.f, 0.03f);
        r.grade = WL_WORD_ON;
        const std::vector<float> o = gpu_run(r);
        Mirror m{r.lens.data()};
        int bad = 0, many = 0;
        for (uint32_t y = 0; y < TH; y++)
            for (uint32_t x = 0; x < TW; x++)
            {
                float e[3];
                int n;
                expect(m, x, y, e, &n);
                if (n == 1)
                    continue;
                many++;
                for (int c = 0; c < 3; c++)
                    bad += !near_(o[4 * (y * TW + x) + c], e[c], 4e-3f);
            }
        CHECK(many > 0 && bad == 0);
    }
    /* 9. RCAS on the warped picture (no fringe): finite, the alpha kept, near the warped picture without sharpening */
    {
        Run a, b;
        lens_half(a.lens, 0, 0.12f, 0.02f, 1.f / 1.14f, 0.6f, 0.f);
        b.lens = a.lens;
        a.grade = b.grade = WL_WORD_ON;
        b.sharp = 0.7f;
        const std::vector<float> oa = gpu_run(a), ob = gpu_run(b);
        int bad = 0;
        double rel = 0.0;
        for (size_t i = 0; i < N; i++)
        {
            for (int c = 0; c < 3; c++)
            {
                bad += !(ob[4 * i + c] >= 0.f && ob[4 * i + c] < 64000.f);
                rel += fabs((double)ob[4 * i + c] - (double)oa[4 * i + c]) / fmax((double)oa[4 * i + c], 1e-4);
            }
            bad += ob[4 * i + 3] != 0.25f;
        }
        rel /= (double)(3 * N);
        CHECK(bad == 0 && rel > 1e-3 && rel < 0.25);
        if (bad || !(rel > 1e-3 && rel < 0.25))
            fprintf(stderr, "  9: %d bad, mean relative change %.4f\n", bad, rel);
    }
}

/* LENSFX (THIET-KE-LENSFX-1217.md 11): with the eight floats 0 the kernel's output is the one before LENSFX (the
 * branch's base, compiled by the runner), bit for bit: Sharpness OFF and ON, with and without a lens, a fringe, a grade */
static void test_fx_zero(VkPipeline old)
{
    std::vector<uint32_t> lz(2 * WL_HALF_WORDS, 0u), lf = lz;
    lens_half(lf, 1, 0.05f, 0.f, 1.f / 1.05f, 0.8f, 0.03f);
    int same = 0, cases = 0;
    for (int lens = 0; lens < 2; lens++)
        for (float sharp : {0.f, 0.7f})
            for (uint32_t grade : {0u, 200u | 300u << 10})
            {
                Run a;
                a.sharp = sharp;
                a.lens = lens ? lf : lz;
                a.grade = grade | (lens ? WL_WORD_ON | WL_WORD_HALF : 0u);
                Run b = a;
                b.pipe = old;
                const std::vector<float> oa = gpu_run(a), ob = gpu_run(b);
                cases++;
                same += memcmp(oa.data(), ob.data(), oa.size() * 4) == 0;
            }
    CHECK(same == cases);
    printf("fx 0: the kernel before LENSFX, bit for bit, in %d of %d cases\n", same, cases);
}

/* LENSFX's vignettes (THIET-KE-LENSFX-1217.md 2, 3, 11) against wx_fx.h's mirror: each, both, Sharpness OFF and ON, with
 * and without a lens, with a film (an identity table: the vignette comes after the film colour). The rest of the picture
 * is the run without them */
static std::vector<uint32_t> film_identity(void)
{
    /* + Even grain's three tables behind the two (fsr4_f4.inc WF_EVEN_AT, written once with the room: film ON or OFF) */
    std::vector<uint32_t> t(2u * 35937u * 2u + 3u * WF_EVEN_N);
    wf_even_pack(t.data() + 2u * 35937u * 2u);
    for (uint32_t h = 0; h < 2; h++)
        for (uint32_t z = 0; z < 33; z++)
            for (uint32_t y = 0; y < 33; y++)
                for (uint32_t x = 0; x < 33; x++)
                {
                    const size_t i = 2u * (h * 35937u + x + 33u * (y + 33u * z));
                    t[i] = (uint32_t)to_half((float)x / 32.f) | (uint32_t)to_half((float)y / 32.f) << 16;
                    t[i + 1] = (uint32_t)to_half((float)z / 32.f);
                }
    return t;
}
static void test_fx_vig(void)
{
    const float asp = (float)TW / (float)TH, ty = wx_tany(0, 100);
    std::vector<uint32_t> lz(2 * WL_HALF_WORDS, 0u), lf = lz;
    lens_half(lf, 0, 0.05f, 0.f, 1.f / 1.05f, 0.8f, 0.03f);
    const std::vector<uint32_t> ft = film_identity();
    const wx_rows rows[] = {{45, 0, 0, 0, 0}, {0, 100, 0, 0, 0}, {30, 50, 0, 0, 0}};
    int bad = 0, cases = 0, darker = 0;
    for (const wx_rows &rw : rows)
        for (int lens = 0; lens < 2; lens++)
            for (float sharp : {0.f, 0.7f})
                for (int film = 0; film < 2; film++)
                {
                    Run a;
                    a.sharp = sharp;
                    a.lens = lens ? lf : lz;
                    a.grade = lens ? WL_WORD_ON : 0u;
                    if (film)
                        a.ftab = ft, a.film = 100u | 3u << 8, a.film_k = 0.1f; /* 100 %, EI 0, contrast as graded, k 0.1 */
                    Run b = a;
                    wx_ubo(rw, ty, b.fx);
                    const std::vector<float> oa = gpu_run(a), ob = gpu_run(b);
                    cases++;
                    for (uint32_t y = 0; y < TH; y++)
                        for (uint32_t x = 0; x < TW; x++)
                        {
                            const size_t i = 4 * (y * TW + x);
                            const float k = wx_vig(((float)x + 0.5f) / (float)TW, ((float)y + 0.5f) / (float)TH, asp, b.fx);
                            for (int c = 0; c < 3; c++)
                                bad += !near_(ob[i + c], oa[i + c] * k, 2e-3f);
                            bad += ob[i + 3] != oa[i + 3];
                        }
                    darker += ob[0] < 0.8f * oa[0] && ob[4 * (18 * TW + 32)] > 0.99f * oa[4 * (18 * TW + 32)];
                }
    CHECK(bad == 0);
    CHECK(darker == cases);
    if (bad)
        fprintf(stderr, "  fx vignettes: %d values off in %d cases\n", bad, cases);
    /* the identity film: the film ON gives the picture back (so the cases above had the film's dispatch in) */
    Run a, b;
    b.ftab = film_identity(), b.film = 100u | 3u << 8, b.film_k = 0.1f; /* the picture x k under the table's top (WF_CAP) */
    const std::vector<float> oa = gpu_run(a), ob = gpu_run(b);
    int off = 0;
    for (size_t i = 0; i < oa.size(); i++)
        off += !near_(ob[i], oa[i], 3e-3f);
    CHECK(off == 0);
    printf("fx vignettes: %d cases against the mirror (%d values off), the film's identity table %d values off\n", cases,
           bad, off);
}

/* LENSFX's geometry (THIET-KE-LENSFX-1217.md 4-6, 11): barrel, aberration, radial blur, alone, together, over a lens,
 * against wx_fx.h's mirror of the reads (Sharpness OFF everywhere; Sharpness ON where the colour spreads) */
static void expect_fx(const Mirror *m, const float f[8], uint32_t x, uint32_t y, float o[3], int *nreads)
{
    const float aspect = (float)TW / (float)TH;
    const float u = ((float)x + 0.5f) / (float)TW, v = ((float)y + 0.5f) / (float)TH;
    float ud = u, vd = v, lamt = 0.f;
    if (m)
    {
        m->warp(u, v, aspect, ud, vd);
        float fx, fy;
        m->field(u, v, aspect, fx, fy);
        lamt = m->curve(sqrtf(fx * fx + fy * fy), 128, 1);
    }
    if (f[0] > 0.f)
    {
        const float k = (1.f + f[0] * wx_rn2(u, v, aspect)) / (1.f + f[0]);
        ud = 0.5f + (ud - 0.5f) * k, vd = 0.5f + (vd - 0.5f) * k;
    }
    float amt;
    const int n = wx_reads(u, v, ud, vd, (float)TW, (float)TH, f, m != nullptr, lamt, &amt);
    *nreads = n;
    float acc[3] = {0, 0, 0}, ws[3] = {0, 0, 0};
    for (int k = 0; k < n; k++)
    {
        float at[2], w[3];
        wx_read_at(ud, vd, amt, k, n, at, w);
        for (int c = 0; c < 3; c++)
            acc[c] += lin(bil(at[0], at[1], c)) * w[c], ws[c] += w[c];
    }
    float fx, fy;
    if (m)
        m->field(u, v, aspect, fx, fy);
    for (int c = 0; c < 3; c++)
        o[c] = acc[c] / fmaxf(ws[c], 1e-6f) * (m ? m->curve(sqrtf(fx * fx + fy * fy), 129, c) : 1.f);
}
static void test_fx_geo(void)
{
    std::vector<uint32_t> lz(2 * WL_HALF_WORDS, 0u), lf = lz;
    lens_half(lf, 0, 0.05f, 0.f, 1.f / 1.05f, 0.8f, 0.03f);
    /* the rows x 100 (at 64 x 36 a corner is 36.7 px out: the radial blur 0.5 there spreads 1.5 px); and floats past
     * the rows (ca, rad > 0 replace fxa.y / fxa.z) so the reads reach their caps at this size: 9 and 13 at the corner */
    struct G
    {
        wx_rows rw;
        float ca, rad;
    };
    const G rows[] = {{{0, 0, 0, 0, 10}, 0.f, 0.f}, {{0, 0, 50, 0, 0}, 0.f, 0.f},  {{0, 0, 200, 0, 0}, 0.f, 0.f},
                      {{0, 0, 0, 50, 0}, 0.f, 0.f}, {{0, 0, 0, 25, 6}, 0.f, 0.f},  {{0, 0, 100, 0, 3}, 0.f, 0.f},
                      {{0, 0, 0, 0, 0}, 0.2f, 0.f}, {{0, 0, 0, 0, 10}, 0.f, 0.5f}};
    int bad = 0, cases = 0, spread = 0, moved = 0, inf_n = 0, most = 0;
    for (const G &gq : rows)
        for (int lens = 0; lens < 2; lens++)
            for (float sharp : {0.f, 0.7f})
            {
                Run r;
                r.sharp = sharp;
                r.lens = lens ? lf : lz;
                r.grade = lens ? WL_WORD_ON : 0u;
                const std::vector<float> o0 = gpu_run(r); /* the same without the rows */
                const wx_rows &rw = gq.rw;
                wx_ubo(rw, 0.3f, r.fx);
                if (gq.ca > 0.f)
                    r.fx[1] = gq.ca;
                if (gq.rad > 0.f)
                    r.fx[2] = gq.rad;
                const std::vector<float> o = gpu_run(r);
                const Mirror m{r.lens.data()};
                cases++;
                int many = 0, mv = 0;
                for (uint32_t y = 0; y < TH; y++)
                    for (uint32_t x = 0; x < TW; x++)
                    {
                        float e[3];
                        int n;
                        expect_fx(lens ? &m : nullptr, r.fx, x, y, e, &n);
                        many += n > 1;
                        most = n > most ? n : most;
                        const size_t i = 4 * (y * TW + x);
                        for (int c = 0; c < 3; c++)
                        {
                            inf_n += !(o[i + c] >= 0.f && o[i + c] < 64000.f);
                            if (sharp == 0.f || n > 1) /* Sharpness ON: RCAS where one read is enough */
                                bad += !near_(o[i + c], e[c], 4e-3f);
                            mv += o[i + c] != o0[i + c];
                        }
                        bad += o[i + 3] != 0.25f;
                    }
                spread += (lens || r.fx[1] > 0.f || r.fx[2] > 0.f) == (many > 0);
                moved += mv > 0;
                if (bad)
                    fprintf(stderr, "  fx geo ca %d radial %d distort %d lens %d sharp %.1f: %d values off so far\n", rw.ca,
                            rw.radial, rw.distort, lens, (double)sharp, bad);
            }
    CHECK(bad == 0 && inf_n == 0);
    CHECK(spread == cases);
    CHECK(moved == cases);
    CHECK(most == 13);
    /* the radial blur takes the aberration's place: with both, the radial blur's picture bit for bit */
    {
        Run a, b;
        wx_ubo(wx_rows{0, 0, 0, 50, 0}, 0.3f, a.fx);
        wx_ubo(wx_rows{0, 0, 200, 50, 0}, 0.3f, b.fx);
        for (int lens = 0; lens < 2; lens++)
        {
            if (lens)
            {
                lens_half(a.lens, 0, 0.05f, 0.f, 1.f / 1.05f, 0.8f, 0.03f);
                b.lens = a.lens, a.grade = b.grade = WL_WORD_ON;
            }
            const std::vector<float> oa = gpu_run(a), ob = gpu_run(b);
            CHECK(memcmp(oa.data(), ob.data(), oa.size() * 4) == 0);
        }
    }
    printf("fx geometry: %d cases against the mirror (%d values off, %d not finite; up to %d reads a pixel)\n", cases, bad,
           inf_n, most);
}


/* ---------------------------------------------------------------- dofmap G: wl_map_pack */
static uint32_t g_g_seed = 12345u;
static float g_rand(void)
{
    g_g_seed = g_g_seed * 1664525u + 1013904223u;
    return (float)(g_g_seed >> 8) * (1.0f / 16777216.0f);
}
static float wm_f(const uint32_t *h, uint32_t w)
{
    float v;
    memcpy(&v, &h[w], 4);
    return v;
}
struct GStat
{
    int maps = 0, packed = 0;
    float bil = 0.f, outside = 0.f; /* the worst bilinear difference over the top; the largest map value beyond the reach */
};
/* one lens's map (its bytes, its bake): the pack's half against the table. false when a check failed */
static bool g_check(const uint8_t *map, const MapBaked &bk, uint32_t lens, GStat &st)
{
    int fail0 = g_fail;
    st.maps++;
    /* every word written: two canary fills give the same half */
    std::vector<uint32_t> a(WM_HALF_WORDS, 0xa5a5a5a5u), b(WM_HALF_WORDS, 0x5a5a5a5au);
    const bool pa = wl_map_pack(map, bk.c3, lens, a.data()), pb = wl_map_pack(map, bk.c3, lens, b.data());
    CHECK(pa == pb && a == b && a == bk.half && pa == bk.pack);
    CHECK(bk.half[WM_W_LENS] == lens);
    for (uint32_t w = 10; w < WM_HEAD; w++)
        CHECK(bk.half[w] == 0u);
    if (!bk.pack)
    {
        for (uint32_t w = 0; w < WM_HALF_WORDS; w++)
            CHECK(w == WM_W_LENS || bk.half[w] == 0u);
        return g_fail == fail0;
    }
    st.packed++;
    const uint32_t *h = bk.half.data(), *t = bk.table.data();
    /* the header: words 0-3 and 8 are row 130's texels; e from the sides and the opening */
    float box[4], sides[4];
    tab_texel(t, 1, 130, box);
    tab_texel(t, 2, 130, sides);
    for (int c = 0; c < 4; c++)
        CHECK(memcmp(&h[WM_W_BOX + (uint32_t)c], &box[c], 4) == 0);
    CHECK(memcmp(&h[WM_W_GAIN], &sides[2], 4) == 0);
    CHECK(wm_f(h, WM_W_E) == (sides[0] - 1.f) * sides[3] && wm_f(h, WM_W_E + 1) == (sides[1] - 1.f) * sides[3]);
    /* row and column 127 of the words are 0 (read through 126) */
    for (int i = 0; i < (int)WLG_SIDE; i++)
        CHECK(h[WM_HEAD + 127u * WLG_SIDE + (uint32_t)i] == 0u && h[WM_HEAD + (uint32_t)i * WLG_SIDE + 127u] == 0u);
    /* the bytes' bilinear x 1 / one against the table's at 2 000 places (and the corners, the edges) */
    float top = 0.f;
    for (int i = 0; i < (int)(WLG_SIDE * WLG_SIDE); i++)
        top = fmaxf(top, wl_half_f(t[2 * i] & 0xffffu));
    float worst = 0.f;
    for (int i = 0; i < 2000; i++)
    {
        const float x = i < 8 ? (float)(i & 1) * 128.f : g_rand() * 128.f, y = i < 8 ? (float)(i >> 1 & 1) * 128.f : g_rand() * 128.f;
        worst = fmaxf(worst, fabsf(wm_bil(h, x, y) - tab_bil(t, x, y)) / top);
    }
    st.bil = fmaxf(st.bil, worst);
    CHECK(worst <= 1e-3f);
    /* the reach: no texel that is not 0 beyond it (its footprint counted), and the kernel's read 0 beyond it at any
     * field place and opening */
    const float reach = wm_f(h, WM_W_REACH);
    for (int y = 0; y < (int)WLG_SIDE; y++)
        for (int x = 0; x < (int)WLG_SIDE; x++)
            if (map[y * WLG_SIDE + x])
            {
                const float u = (fabsf((float)x + 0.5f - box[0]) + 1.f) / box[2], v = (fabsf((float)y + 0.5f - box[1]) + 1.f) / box[3];
                CHECK(sqrtf(u * u + v * v) <= reach);
            }
    for (int i = 0; i < 2000; i++)
    {
        const float ang = 6.2831853f * g_rand(), rq = reach * (1.0001f + 0.5f * g_rand());
        const float dang = 6.2831853f * g_rand(), dl = i < 8 ? 2e-5f * (float)i : 1.5f * g_rand(); /* the middle too */
        const float qx = rq * cosf(ang), qy = rq * sinf(ang), dx = dl * cosf(dang), dy = dl * sinf(dang);
        /* the kernel's: l2 held at 1e-8, no turn under it */
        const float l2 = fmaxf(dx * dx + dy * dy, 1e-8f), il = 1.f / sqrtf(l2);
        const bool turn = l2 > 1e-8f;
        const float rx = turn ? dx * il : 1.f, ry = turn ? dy * il : 0.f, l = fminf(l2 * il, 1.f);
        const float mx = box[0] + (qx * rx + qy * ry) * box[2] / (1.f + wm_f(h, WM_W_E) * l);
        const float my = box[1] + (qy * rx - qx * ry) * box[3] / (1.f + wm_f(h, WM_W_E + 1) * l);
        const float m = wm_bil(h, mx, my);
        st.outside = fmaxf(st.outside, m);
        CHECK(m == 0.f);
        if (m != 0.f && g_fail < 10)
            fprintf(stderr, "  G reach: lens %u, q %.4f %.4f (reach %.4f), d %.6f %.6f -> map %.4f at %.3f %.3f\n", lens,
                    (double)qx, (double)qy, (double)reach, (double)dx, (double)dy, (double)m, (double)mx, (double)my);
    }
    return g_fail == fail0;
}
static void test_map_pack(void)
{
    GStat st;
    uint8_t map[WL_MAP_BYTES];
    for (int kind = 0; kind < MAP_N; kind++)
    {
        map_make(kind, map);
        for (int stop : {0, 400})
        {
            const MapBaked bk = map_bake(map_wld(map, 2.0f), 1, stop);
            CHECK(bk.ok && bk.pack == (kind != MAP_EMPTY));
            g_check(map, bk, 1, st);
        }
    }
    /* the refusals: a half side under 0.5, a header value not finite (row 130 changed by hand) */
    map_make(MAP_DISC, map);
    const MapBaked bk = map_bake(map_wld(map, 2.0f), 1, 0);
    std::vector<uint32_t> out(WM_HALF_WORDS);
    for (int bad = 0; bad < 3; bad++)
    {
        uint32_t c3[WL_HALF_WORDS];
        memcpy(c3, bk.c3, sizeof c3);
        uint32_t &w = c3[2 * (2 * WLG_SIDE + (bad == 0 ? 1 : 2)) + 1]; /* texel 1's (half x, half y), texel 2's (gain, open) */
        w = bad == 0 ? (w & 0xffffu) | wlg_half(0.25f) << 16 : bad == 1 ? (w & 0xffff0000u) | 0x7c00u : (w & 0xffffu) | 0x7e00u << 16;
        std::fill(out.begin(), out.end(), 0xdeadbeefu);
        CHECK(!wl_map_pack(map, c3, 9u, out.data()));
        for (uint32_t i = 0; i < WM_HALF_WORDS; i++)
            CHECK(out[i] == (i == WM_W_LENS ? 9u : 0u));
    }
    printf("dofmap G: %d made-up maps (2 stops), %d packed (the empty one refused), bytes x 1 / one against the table "
           "<= %.2e of the top, beyond the reach 0 (largest %.3g); the refusals (side < 0.5, inf, NaN) write 0\n",
           st.maps, st.packed, (double)st.bil, (double)st.outside);
}

/* ---------------------------------------------------------------- trioplan P: wl_map_pack's kind */
/* wl_map_pack as dofmap 2 (4b97949) left it, word for word: kind 0 must give its words */
static bool map_pack_4b97949(const uint8_t map[WL_MAP_BYTES], const uint32_t c3[WL_HALF_WORDS], uint32_t lens,
                             uint32_t out[WM_HALF_WORDS])
{
    memset(out, 0, WM_HALF_BYTES);
    out[WM_W_LENS] = lens;
    const int S = WLG_SIDE;
    int top = 1;
    for (int i = 0; i < S * S; i++)
        top = map[i] > top ? map[i] : top;
    float sum = 0.f, count = 0.f;
    for (int i = 0; i < S * S; i++)
        if ((float)map[i] > 0.05f * (float)top)
            sum += (float)map[i], count += 1.f;
    if (!(count > 0.f))
        return false;
    const float one = sum / count;
    float h[9];
    for (int c = 0; c < 4; c++)
        h[c] = wl_cv(c3, 1, 130, c);
    const float sx = wl_cv(c3, 2, 130, 0), sy = wl_cv(c3, 2, 130, 1), open = wl_cv(c3, 2, 130, 3);
    h[4] = (sx - 1.f) * open, h[5] = (sy - 1.f) * open;
    h[6] = 1.f / one;
    h[8] = wl_cv(c3, 2, 130, 2);
    if (!(h[2] >= 0.5f && h[3] >= 0.5f))
        return false;
    float reach = 0.f;
    for (int y = 0; y < S; y++)
        for (int x = 0; x < S; x++)
            if (map[y * S + x])
            {
                const float u = (fabsf((float)x + 0.5f - h[0]) + 1.f) / h[2], v = (fabsf((float)y + 0.5f - h[1]) + 1.f) / h[3];
                reach = fmaxf(reach, sqrtf(u * u + v * v));
            }
    h[7] = reach;
    for (int c = 0; c < 9; c++)
        if (!(h[c] > -1e30f && h[c] < 1e30f))
            return false;
    for (int c = 0; c < 9; c++)
        memcpy(&out[c], &h[c], 4);
    for (int y = 0; y < S - 1; y++)
        for (int x = 0; x < S - 1; x++)
        {
            const uint8_t *p = map + y * S + x;
            out[WM_HEAD + (uint32_t)(y * S + x)] =
                (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[S] << 16 | (uint32_t)p[S + 1] << 24;
        }
    return true;
}
/* a soap bubble's map, made up (not the tool's numbers): a dim middle, a bright rim, an anti-aliased edge */
static void bubble_map(uint8_t m[WL_MAP_BYTES], float rad, float lo)
{
    for (int y = 0; y < (int)WLG_SIDE; y++)
        for (int x = 0; x < (int)WLG_SIDE; x++)
        {
            float s = 0.f;
            for (int j = 0; j < 4; j++)
                for (int i = 0; i < 4; i++)
                {
                    const float dx = (float)x + ((float)i + 0.5f) / 4.f - 64.f, dy = (float)y + ((float)j + 0.5f) / 4.f - 64.f;
                    const float d = sqrtf(dx * dx + dy * dy), u = fminf(d / rad, 1.f);
                    const float p = lo + (255.f - lo) * expf(-(u - 1.f) * (u - 1.f) / 0.01f);
                    s += p * fminf(fmaxf(rad - d + 0.5f, 0.f), 1.f);
                }
            m[y * WLG_SIDE + x] = (uint8_t)lroundf(s / 16.f);
        }
}
static void test_map_kind(void)
{
    int maps = 0, same0 = 0;
    float worst_gain = 0.f;
    uint8_t map[WL_MAP_BYTES];
    std::vector<uint32_t> a(WM_HALF_WORDS), b(WM_HALF_WORDS), o(WM_HALF_WORDS);
    for (int kind = 0; kind < MAP_N + 2; kind++)
    {
        if (kind < MAP_N)
            map_make(kind, map);
        else
            bubble_map(map, kind == MAP_N ? 60.f : 40.f, kind == MAP_N ? 60.f : 30.f);
        for (int stop : {0, 400})
        {
            const MapBaked bk = map_bake(map_wld(map, 2.0f), 1, stop);
            CHECK(bk.ok);
            maps++;
            /* kind 0: the words of the function before, every one; and the default argument is kind 0 */
            std::fill(a.begin(), a.end(), 0xa5a5a5a5u), std::fill(o.begin(), o.end(), 0x5a5a5a5au);
            const bool p0 = wl_map_pack(map, bk.c3, 7u, a.data(), 0u), po = map_pack_4b97949(map, bk.c3, 7u, o.data());
            CHECK(p0 == po && a == o && p0 == bk.pack);
            same0 += p0 == po && a == o;
            /* kind 1 and 3: every word written (two canaries), 1 / one 1, the gain from the bytes, the rest kind 0's */
            for (uint32_t kd : {1u, 3u, 2u})
            {
                std::fill(a.begin(), a.end(), 0xa5a5a5a5u), std::fill(b.begin(), b.end(), 0x5a5a5a5au);
                const bool pa = wl_map_pack(map, bk.c3, 7u, a.data(), kd), pb = wl_map_pack(map, bk.c3, 7u, b.data(), kd);
                CHECK(pa == pb && a == b && pa == po);
                if (!pa)
                {
                    for (uint32_t w = 0; w < WM_HALF_WORDS; w++)
                        CHECK(a[w] == (w == WM_W_LENS ? 7u : 0u));
                    continue;
                }
                double nz = 0.0, all = 0.0;
                for (int i = 0; i < (int)WL_MAP_BYTES; i++)
                    nz += map[i] ? 1.0 : 0.0, all += map[i];
                const float g = wm_f(a.data(), WM_W_GAIN);
                if (kd & 1u)
                {
                    CHECK(wm_f(a.data(), WM_W_IONE) == 1.f);
                    CHECK(fabs((double)g - nz / all) <= 1e-6 * (nz / all));
                    worst_gain = fmaxf(worst_gain, (float)fabs((double)g / (nz / all) - 1.0));
                }
                else
                    CHECK(a[WM_W_IONE] == o[WM_W_IONE] && a[WM_W_GAIN] == o[WM_W_GAIN]);
                CHECK(a[WM_W_ROUND] == ((kd & 2u) ? 1u : 0u));
                for (uint32_t w = 0; w < WM_HALF_WORDS; w++)
                    if (w != WM_W_IONE && w != WM_W_GAIN && w != WM_W_ROUND)
                        CHECK(a[w] == o[w]); /* box, e, reach, lens, the texels: kind 0's */
            }
        }
    }
    /* a map of zeros: refused at any kind, the half 0 but its lens word */
    memset(map, 0, sizeof map);
    const MapBaked bz = map_bake(map_wld(map, 2.0f), 1, 0);
    for (uint32_t kd : {0u, 1u, 3u})
    {
        std::fill(a.begin(), a.end(), 0xdeadbeefu);
        CHECK(!wl_map_pack(map, bz.c3, 9u, a.data(), kd));
        for (uint32_t w = 0; w < WM_HALF_WORDS; w++)
            CHECK(a[w] == (w == WM_W_LENS ? 9u : 0u));
    }
    printf("trioplan P: %d maps (2 stops): kind 0 the words of 4b97949's wl_map_pack in %d; kind 1 / 3: 1 / one 1.0, the "
           "gain (texels not 0) / (bytes' sum) within %.1e, word 10 the round bit, every other word kind 0's; zeros "
           "refused\n",
           maps, same0, (double)worst_gain);
}

/* ---------------------------------------------------------------- trioplan X: the extra lenses' file */
static void test_extra(void)
{
    CHECK(wl_x_rec(WL_X_BASE, true) == 1u && wl_x_rec(WL_X_BASE + 1, true) == 2u && wl_x_rec(WL_X_BASE + 15, true) == 16u);
    CHECK(wl_x_rec(7, false) == 7u && wl_x_rec(WL_X_BASE, false) == (uint32_t)WL_X_BASE); /* the owner's: as before */
    /* a two-lens extra file (made up): lens 146 is its record 2 and that record's map; 147 is no lens of it */
    const uint32_t n = 64;
    const size_t each = 88 + 24 * (size_t)n;
    std::vector<uint8_t> f = make_wld(2, 2, n);
    putf(f, 16 + 80, 3.f), putf(f, 16 + each + 80, 1.f); /* the kinds */
    uint64_t bytes = 0;
    Fwd r2{&f};
    CHECK(wl_mini_read(r2, f.size(), wl_x_rec(WL_X_BASE + 1, true), g_mini, &bytes) == nullptr);
    CHECK(bytes == 16 + each + WL_MAP_BYTES && memcmp(g_mini + 16, f.data() + 16 + each, each) == 0);
    /* its map: record 2 (the last) asks past the end, clamped to map 2 */
    CHECK(memcmp(g_mini + 16 + each, f.data() + 16 + 2 * each + WL_MAP_BYTES, WL_MAP_BYTES) == 0);
    CHECK(wl_x_kind(g_mini + 16) == 1u);
    Fwd r1{&f};
    CHECK(wl_mini_read(r1, f.size(), wl_x_rec(WL_X_BASE, true), g_mini, &bytes) == nullptr && wl_x_kind(g_mini + 16) == 3u);
    Fwd r3{&f};
    const char *w = wl_mini_read(r3, f.size(), wl_x_rec(WL_X_BASE + 2, true), g_mini, &bytes);
    CHECK(w != nullptr && strcmp(w, WL_WHY_NO_LENS) == 0 && !wl_why_whole_file(w));
    /* the kind clamped to 0..3 (a float, truncated) */
    uint8_t rec[88] = {};
    const float kv[][2] = {{-2.f, 0.f}, {0.f, 0.f}, {1.f, 1.f}, {2.9f, 2.f}, {3.f, 3.f}, {7.5f, 3.f}};
    for (const auto &k : kv)
    {
        memcpy(rec + 80, &k[0], 4);
        CHECK(wl_x_kind(rec) == (uint32_t)k[1]);
    }
    printf("trioplan X: numbers %d.. are the extra file's records 1..; lens %d read as record 2 with its map and kind, "
           "%d no lens of it (the lens's reason, not the file's)\n",
           WL_X_BASE, WL_X_BASE + 1, WL_X_BASE + 2);
}

/* ---------------------------------------------------------------- biotar P: a thin measured-rule map */
/* (notes-2/biotar FABLE-BIOTAR-DESIGN.md 6) the made-up swirl map (dof_map_maps.h bio_map) packed by kind 0, the measured
 * rule: packed, its box's sides a within a texel, e.x = sides - 1 at opening 1 (and x the opening stopped down), 1 / one
 * the bytes' own, word 10 0. The thinnest a byte map can be (one texel column: half side 0.5, wl_map_pack's least)
 * packs with every header word finite; a map squeezed to nothing (no texel over 5 % of the top) is refused: round */
static void test_bio_pack(void)
{
    uint8_t map[WL_MAP_BYTES];
    std::vector<uint32_t> h(WM_HALF_WORDS);
    float worst = 0.f;
    int maps = 0;
    for (float a : {0.12f, 0.19f, 0.25f, 0.4f, 0.726f})
    {
        bio_map(a, map);
        for (int stop : {0, 280})
        {
            const MapBaked bk = map_bake(map_wld(map, 1.5f), 1, stop);
            CHECK(bk.ok && bk.pack);
            std::fill(h.begin(), h.end(), 0xa5a5a5a5u);
            CHECK(wl_map_pack(map, bk.c3, 1u, h.data(), 0u));
            CHECK(h == bk.half); /* kind 0 is the default */
            const float hx = wm_f(h.data(), WM_W_BOX + 2), hy = wm_f(h.data(), WM_W_BOX + 3);
            const float open = wl_cv(bk.c3, 2, 130, 3), sides = hx / hy;
            CHECK(fabsf(hx - a * 60.f) <= 1.f && fabsf(hy - 60.f) <= 1.f);
            CHECK(fabsf(wm_f(h.data(), WM_W_E) - (wl_cv(bk.c3, 2, 130, 0) - 1.f) * open) <= 1e-6f);
            CHECK(fabsf(wl_cv(bk.c3, 2, 130, 0) - sides) <= 1e-3f && wm_f(h.data(), WM_W_E + 1) == 0.f);
            CHECK(stop ? fabsf(open - 0.536f) <= 1e-3f : open == 1.f);
            double sum = 0.0, cnt = 0.0;
            int top = 1;
            for (int i = 0; i < (int)WL_MAP_BYTES; i++)
                top = std::max(top, (int)map[i]);
            for (int i = 0; i < (int)WL_MAP_BYTES; i++)
                if ((float)map[i] > 0.05f * (float)top)
                    sum += map[i], cnt += 1.0;
            CHECK(fabs(wm_f(h.data(), WM_W_IONE) * sum / cnt - 1.0) <= 1e-5);
            CHECK(h[WM_W_ROUND] == 0u && h[WM_W_LENS] == 1u);
            worst = fmaxf(worst, fabsf(hx - a * 60.f));
            maps++;
        }
    }
    /* one texel column, 120 high: the least box a byte map can have (half side 0.5) */
    memset(map, 0, sizeof map);
    for (int y = 4; y < 124; y++)
        map[y * WLG_SIDE + 64] = 200;
    const MapBaked b1 = map_bake(map_wld(map, 1.5f), 1, 0);
    CHECK(b1.ok && b1.pack && wm_f(b1.half.data(), WM_W_BOX + 2) == 0.5f);
    for (uint32_t w = 0; w < 9; w++)
        CHECK(std::isfinite(wm_f(b1.half.data(), w)));
    CHECK(fabsf(wm_f(b1.half.data(), WM_W_E) - (0.5f / 60.f - 1.f)) <= 1e-3f);
    /* squeezed to nothing: refused, the half 0 but its lens word (the gather keeps round bokeh) */
    memset(map, 0, sizeof map);
    const MapBaked b0 = map_bake(map_wld(map, 1.5f), 1, 0);
    CHECK(b0.ok && !b0.pack);
    for (uint32_t w = 0; w < WM_HALF_WORDS; w++)
        CHECK(b0.half[w] == (w == WM_W_LENS ? 1u : 0u));
    printf("biotar P: %d swirl maps (a 0.12 .. 0.726, 2 stops) packed by the measured rule: half side x within %.2f texel "
           "of a x 60, e.x = sides - 1 x the opening, 1 / one the bytes', word 10 0; one texel column packs (e.x %.4f); "
           "nothing refused\n",
           maps, (double)worst, (double)wm_f(b1.half.data(), WM_W_E));
}
/* ---------------------------------------------------------------- biotar X: two lenses, two maps */
/* a made-up extra file as the private tool writes it with the Biotar: record 1 the modelled round lens (kind 3, boost
 * 1, flat curves, map 0), record 2 a measured-rule lens (kind 0, boost 0, curves that bend and shade, map 1). Lens 146
 * reads as record 2 with map 1; its kind 0, boost 0, curves not flat; lens 145 as before */
static void test_bio_extra(void)
{
    const uint32_t n = 64;
    const size_t each = 88 + 24 * (size_t)n;
    std::vector<uint8_t> f = make_wld(2, 2, n);
    snprintf((char *)f.data() + 16, 40, "Round Test 100 f2.8");
    snprintf((char *)f.data() + 16 + each, 40, "Swirl Test 75 f1.5");
    const size_t r1 = 16, r2 = 16 + each;
    putf(f, r1 + 48, 0.f), putf(f, r1 + 52, 0.f), putf(f, r1 + 60, 0.f);
    putf(f, r1 + 76, 0.f), putf(f, r1 + 80, 3.f), putf(f, r1 + 84, 1.f);
    for (uint32_t j = 0; j < n; j++)
        for (int c = 0; c < 6; c++)
            putf(f, r1 + 88 + 4 * (c * n + j), c == 1 || c == 2 ? 0.f : 1.f);
    putf(f, r2 + 40, 1.5f), putf(f, r2 + 76, 1.f), putf(f, r2 + 80, 0.f), putf(f, r2 + 84, 0.f);
    uint8_t *m1 = f.data() + 16 + 2 * each + WL_MAP_BYTES;
    bio_map(0.19f, m1);
    uint64_t bytes = 0;
    Fwd rd{&f};
    CHECK(wl_mini_read(rd, f.size(), wl_x_rec(WL_X_BASE + 1, true), g_mini, &bytes) == nullptr);
    CHECK(bytes == 16 + each + WL_MAP_BYTES && memcmp(g_mini + 16, f.data() + r2, each) == 0);
    CHECK(memcmp(g_mini + 16 + each, m1, WL_MAP_BYTES) == 0);
    CHECK(wl_x_kind(g_mini + 16) == 0u && wl_x_boost(g_mini + 16) == 0.f);
    uint32_t c3[WL_HALF_WORDS];
    CHECK(wl_bake_curves(g_mini, bytes, 1u, wl_key{WL_X_BASE + 1, 100, 100, 1777u, 0}, g_tmp, c3) == nullptr);
    CHECK(!wl_curves_flat(c3));
    std::vector<uint32_t> h(WM_HALF_WORDS);
    CHECK(wl_map_pack(g_mini + 16 + each, c3, (uint32_t)WL_X_BASE + 1, h.data(), wl_x_kind(g_mini + 16)));
    CHECK(h[WM_W_ROUND] == 0u && wm_f(h.data(), WM_W_E) < -0.7f);
    Fwd r0{&f};
    CHECK(wl_mini_read(r0, f.size(), wl_x_rec(WL_X_BASE, true), g_mini, &bytes) == nullptr);
    CHECK(wl_x_kind(g_mini + 16) == 3u && wl_x_boost(g_mini + 16) == 1.f &&
          memcmp(g_mini + 16 + each, f.data() + 16 + 2 * each, WL_MAP_BYTES) == 0);
    CHECK(wl_bake_curves(g_mini, bytes, 1u, wl_key{WL_X_BASE, 100, 100, 1777u, 0}, g_tmp, c3) == nullptr && wl_curves_flat(c3));
    printf("biotar X: a two-lens, two-map extra file - lens %d is record 2 with map 1 (kind 0, boost 0, curves not flat, "
           "packed, e.x %.3f); lens %d record 1 with map 0 (kind 3, boost 1, flat)\n",
           WL_X_BASE + 1, (double)wm_f(h.data(), WM_W_E), WL_X_BASE);
}

/* ---------------------------------------------------------------- trioplan F: a lens whose curves do nothing */
static void test_flat(void)
{
    /* a made-up record with the modelled lens's curves (light 1, blur 0, colour 0, tint 1 1 1; no distortion) */
    const uint32_t n = 64;
    std::vector<uint8_t> f = make_wld(3, 1, n);
    const size_t r = 16;
    putf(f, r + 48, 0.f), putf(f, r + 52, 0.f); /* k1, k2 */
    putf(f, r + 60, 1.5f);                      /* a lateral colour that its curve (0) leaves at nothing */
    for (uint32_t j = 0; j < n; j++)
    {
        putf(f, r + 88 + 4 * (0 * n + j), 1.f);
        putf(f, r + 88 + 4 * (1 * n + j), 0.f);
        putf(f, r + 88 + 4 * (2 * n + j), 0.f);
        for (int c = 0; c < 3; c++)
            putf(f, r + 88 + 4 * ((3 + c) * n + j), 1.f);
    }
    uint32_t c3[WL_HALF_WORDS];
    int flat = 0, kept = 0;
    for (int amt : {25, 100, 200})
        for (int stop : {0, 140, 280, 800})
            for (uint32_t asp : {1333u, 1777u, 2400u})
            {
                CHECK(wl_bake_curves(f.data(), f.size(), 1, wl_key{1, amt, 100, asp, stop}, g_tmp, c3) == nullptr);
                flat += wl_curves_flat(c3);
                /* an anamorphic over it: the squeeze is the last pass's - not flat */
                CHECK(wl_bake_curves(f.data(), f.size(), 1, wl_key{1, amt, 150, asp, stop}, g_tmp, c3) == nullptr);
                kept += !wl_curves_flat(c3);
                /* the other made-up lenses bend and shade */
                for (uint32_t l = 2; l <= 3; l++)
                {
                    CHECK(wl_bake_curves(f.data(), f.size(), l, wl_key{(int)l, amt, 100, asp, stop}, g_tmp, c3) == nullptr);
                    kept += !wl_curves_flat(c3);
                }
            }
    CHECK(flat == 36 && kept == 3 * 36);
    /* one thing off: not flat (a tint, a distortion, a fringe) */
    const auto one = [&](size_t at, float v) {
        std::vector<uint8_t> g = f;
        putf(g, at, v);
        CHECK(wl_bake_curves(g.data(), g.size(), 1, wl_key{1, 100, 100, 1777u, 0}, g_tmp, c3) == nullptr);
        return !wl_curves_flat(c3);
    };
    /* (a point a quarter along: the curves are read up to the crop, 0.6 here) */
    CHECK(one(r + 88 + 4 * (3 * n + n / 4), 0.8f));
    CHECK(one(r + 48, 0.05f));
    CHECK(one(r + 88 + 4 * (2 * n + n / 4), 0.3f));
    CHECK(one(r + 88 + 4 * (1 * n + n / 4), 0.5f));
    CHECK(one(r + 88 + 4 * (0 * n + n / 4), 0.5f));
    /* by hand: one half-float exponent bit off in row 129 or row 130's texels */
    CHECK(wl_bake_curves(f.data(), f.size(), 1, wl_key{1, 100, 100, 1777u, 0}, g_tmp, c3) == nullptr && wl_curves_flat(c3));
    for (uint32_t w : {2u * (1u * WLG_SIDE + 77u), 2u * (2u * WLG_SIDE + 0u), 2u * (2u * WLG_SIDE + 0u) + 1u,
                       2u * (2u * WLG_SIDE + 3u), 2u * (0u * WLG_SIDE + 5u)})
    {
        uint32_t d[WL_HALF_WORDS];
        memcpy(d, c3, sizeof d);
        d[w] ^= 0x400u; /* an exponent bit: 0 -> 2^-14, 1 -> 0.5 */
        CHECK(!wl_curves_flat(d));
    }
    printf("trioplan F: the modelled curves flat at 36 settings, not with an anamorphic, the made-up lenses never; one "
           "thing off or one bit off: not flat\n");
}

/* ---------------------------------------------------------------- the owner's file (WL_DIR) */
static bool read_file(const std::string &p, std::vector<uint8_t> &b)
{
    FILE *f = fopen(p.c_str(), "rb");
    if (!f)
        return false;
    fseek(f, 0, SEEK_END);
    const long n = ftell(f);
    rewind(f);
    b.resize((size_t)n);
    const bool ok = fread(b.data(), 1, b.size(), f) == b.size();
    fclose(f);
    return ok;
}
static void test_owner(const char *dir)
{
    std::vector<uint8_t> f;
    if (!read_file(std::string(dir) + "/windylens.wld", f))
    {
        fprintf(stderr, "FAIL WL_DIR: no windylens.wld in %s\n", dir);
        g_fail++;
        return;
    }
    wlg_file wf;
    CHECK(wlg_open(wf, f.data(), f.size()));
    const int bad = mini_against_full(f, true);
    CHECK(bad == 0);
    /* the figures of every lens at 3840 wide, 100 %: the handoff's table (3.3) by its quantiles */
    std::vector<float> shift, fringe, light;
    for (uint32_t l = 1; l <= wf.lenses; l++)
    {
        uint32_t c3[WL_HALF_WORDS];
        CHECK(wl_bake_curves(f.data(), f.size(), l, wl_key{(int)l, 100, 100, 1777u, 0}, g_tmp, c3) == nullptr);
        const wl_figs g = wl_figures(c3, 1777u, 3840u);
        shift.push_back(g.shift_px), fringe.push_back(g.fringe_px), light.push_back(g.light);
        CHECK(!wl_curves_flat(c3)); /* trioplan F: no measured lens is flat */
    }
    /* dofmap G: every lens's map packed against its table */
    {
        GStat st;
        int bad = 0;
        for (uint32_t l = 1; l <= wf.lenses; l++)
        {
            const MapBaked bk = map_bake(f, l, 0);
            CHECK(bk.ok);
            const uint32_t n = wlg_u(g_map_mini + 12);
            bad += !g_check(g_map_mini + 16 + 88 + 24ull * n, bk, l, st);
        }
        printf("owner's file, dofmap G: %d lenses, %d with a map, %d failed; bytes against the table <= %.2e of the top\n",
               st.maps, st.packed, bad, (double)st.bil);
    }
    for (auto *v : {&shift, &fringe, &light})
        std::sort(v->begin(), v->end());
    const auto q = [](const std::vector<float> &v, float p) { return v[(size_t)(p * (float)(v.size() - 1))]; };
    printf("owner's file: %u lenses, the one-lens read = the whole file's bake at 5 settings; at the corner, median / 90 %% "
           "/ worst: shift %.1f / %.1f / %.1f px, colour %.1f / %.1f / %.1f px, light (median, quarter) %.0f / %.0f %%\n",
           wf.lenses, (double)q(shift, 0.5f), (double)q(shift, 0.9f), (double)q(shift, 1.f), (double)q(fringe, 0.5f),
           (double)q(fringe, 0.9f), (double)q(fringe, 1.f), (double)q(light, 0.5f) * 100.0, (double)q(light, 0.25f) * 100.0);
}

/* O17, the live exposure (THIET-KE-EV-1218.md 7): evmul 0 is every case above (their expectations, and fx 0's bit for bit,
 * are the proof the kernel is unchanged at 0 EV). Here: with every row OFF the texel is left alone at 0 and multiplied
 * at 2; over Sharpness, a lens, a film (the identity table) and a vignette the picture is the 0-EV run's x 2^EV bit for
 * bit (powers of two: no rounding in the half floats); the alpha is kept; a huge factor clamps at 64000, no infinity */
static void test_ev(void)
{
    std::vector<uint32_t> lz(2 * WL_HALF_WORDS, 0u), lf = lz;
    lens_half(lf, 0, 0.05f, 0.f, 1.f / 1.05f, 0.8f, 0.03f);
    const std::vector<uint32_t> ft = film_identity();
    int bad = 0, cases = 0;
    {
        Run a, b;
        b.evmul = 2.0f;
        const std::vector<float> oa = gpu_run(a), ob = gpu_run(b);
        for (size_t i = 0; i < oa.size(); i++)
            bad += i % 4 == 3 ? ob[i] != 0.25f || oa[i] != 0.25f : oa[i] != 7.0f || ob[i] != 14.0f;
        cases++;
    }
    for (float m : {0.25f, 0.5f, 2.0f, 4.0f})
        for (int what = 0; what < 4; what++)
        {
            Run a;
            if (what == 0)
                a.sharp = 0.7f;
            else if (what == 1)
                a.lens = lf, a.grade = WL_WORD_ON;
            else if (what == 2)
                a.ftab = ft, a.film = 100u | 3u << 8, a.film_k = 0.1f;
            else
                wx_ubo(wx_rows{30, 50, 0, 0, 0}, wx_tany(0, 100), a.fx), a.sharp = 0.7f;
            Run b = a;
            b.evmul = m;
            const std::vector<float> oa = gpu_run(a), ob = gpu_run(b);
            for (size_t i = 0; i < oa.size(); i++)
                bad += ob[i] != (i % 4 == 3 ? oa[i] : oa[i] * m);
            cases++;
        }
    {
        Run b;
        b.evmul = 1e30f;
        const std::vector<float> ob = gpu_run(b);
        for (size_t i = 0; i < ob.size(); i++)
            bad += ob[i] != (i % 4 == 3 ? 0.25f : 64000.0f);
        cases++;
    }
    CHECK(bad == 0);
    printf("ev: %d cases (OFF alone, x 1/4 .. 4 over Sharpness, a lens, a film, the vignettes; the clamp), %d values off\n",
           cases, bad);
}
/* ---- G1 (THIET-KE-FILMOFF-1218.md 4-5): WindyFilm's effects with the film colour OFF ----
 * made-up inputs for them: the halation buffer's levels (R11G11B10, each channel under ~0.6, enough words for every
 * level, temp A and temp B at TW x TH), the grain template (512 x 512 texels, halves within +-0.5) */
static uint32_t fo_hash(uint32_t x)
{
    x ^= x >> 16, x *= 0x7feb352du, x ^= x >> 15, x *= 0x846ca68bu, x ^= x >> 16;
    return x;
}
static std::vector<uint32_t> fo_hal(void)
{
    std::vector<uint32_t> h(4u * TW * TH);
    for (uint32_t i = 0; i < h.size(); i++)
    {
        const uint32_t a = fo_hash(i * 3u + 1u);
        h[i] = (a % 0x3a0u) | ((a >> 10) % 0x3a0u) << 11 | ((a >> 20) % 0x1d0u) << 22;
    }
    return h;
}
static std::vector<uint32_t> fo_gtile(void)
{
    std::vector<uint32_t> t(2u * 512u * 512u);
    for (uint32_t i = 0; i < 512u * 512u; i++)
    {
        const uint32_t a = fo_hash(i + 77u);
        const float r = ((float)(a & 1023u) / 1023.f - 0.5f), g = ((float)(a >> 10 & 1023u) / 1023.f - 0.5f),
                    b = ((float)(a >> 20 & 1023u) / 1023.f - 0.5f);
        t[2 * i] = (uint32_t)to_half(r) | (uint32_t)to_half(g) << 16;
        t[2 * i + 1] = (uint32_t)to_half(b);
    }
    return t;
}
/* the grain words of the cases: each effect alone and some together (bits: wf_grain.h wf_gword 0-11; 8 halo / bloom, 9
 * streak, 12 Lab's bloom (ease x 1000 in 16..23), 13 Lab's halo, 14 mist (K x 100 in 24..30, 31 black)); 0x42 = the
 * tone's grain Normal, Neg 400, 35 mm */
static const uint32_t FO_WORDS[] = {0u,     0x100u,          0x200u,          0x4000u | 40u << 24, 0x4000u | 40u << 24 | 0x80000000u,
                                    0x1000u | 200u << 16, 0x2000u, 0x3000u | 150u << 16, 0x42u, 0x342u | 0x4000u | 25u << 24,
                                    /* the grain kinds (wf_gword, Neg 400, 35 mm): Even fine 0x441, Even strong 0x443, Lab
                                     * 0x842; Even with the halo, Lab with Lab's bloom */
                                    0x441u, 0x443u, 0x842u, 0x541u, 0x1842u | 200u << 16};
#define FO_NWORDS (sizeof(FO_WORDS) / sizeof(FO_WORDS[0]))
/* one case: the film (identity table, k 0.1) or none, a grain word, the lens / the vignettes / Sharpness */
static Run fo_run(bool film, uint32_t gw, bool lens, bool vig, float sharp, const std::vector<uint32_t> &lf,
                  const std::vector<uint32_t> &ft, const std::vector<uint32_t> &hal, const std::vector<uint32_t> &gt,
                  uint32_t lab_width = TW)
{
    Run r;
    r.sharp = sharp;
    if (lens)
        r.lens = lf, r.grade = WL_WORD_ON;
    if (vig)
        wx_ubo(wx_rows{30, 50, 0, 0, 0}, wx_tany(0, 100), r.fx);
    r.film_k = 0.1f; /* fixed k: the picture x k under the table's top */
    if (film)
        r.ftab = ft, r.film = 100u | 3u << 8;
    else
        r.ftab = ft; /* the room is there with the film OFF too (films.json): Even's tables behind the film's */
    r.grain = gw, r.frame = 5u, r.hal = hal, r.gtile = gt;
    /* bytes 128..159 as fsr4_f4.inc writes them: the tone's template constants, or Lab's numbers (Even: none) */
    if ((gw & 3u) != 0u && wf_gkind(gw) == WF_GKIND_TONE)
    {
        const wf_gtemplate g = wf_gtemplate_at((int)(gw >> 2 & 3u), wf_gpitch((int)(gw >> 5 & 3u), TW));
        memcpy(r.gx, &g, sizeof g);
    }
    else if ((gw & 3u) != 0u && wf_gkind(gw) == WF_GKIND_LAB)
    {
        const wf_glab g = wf_glab_at((int)(gw >> 5 & 3u), lab_width); /* labbake: a wider block's numbers (3 taps) */
        memcpy(r.gx, &g, sizeof g);
    }
    return r;
}
/* the kernel before G1's shader step (run_wl_lens_test.sh: WF_FILMOFF_OLD_SPV) against the worktree's, bit for bit:
 * every case with a film ON (the effects in the film's order, as before), and the film OFF with no effect (the lens /
 * LENSFX / grade paths as before) */
static void test_filmoff_old(VkPipeline old)
{
    std::vector<uint32_t> lf(2 * WL_HALF_WORDS, 0u);
    lens_half(lf, 0, 0.05f, 0.f, 1.f / 1.05f, 0.8f, 0.03f);
    const std::vector<uint32_t> ft = film_identity(), hal = fo_hal(), gt = fo_gtile();
    int same = 0, cases = 0;
    for (uint32_t gw : FO_WORDS)
        for (int lens = 0; lens < 2; lens++)
            for (int vig = 0; vig < 2; vig++)
                for (float sharp : {0.f, 0.5f})
                {
                    Run a = fo_run(true, gw, lens, vig, sharp, lf, ft, hal, gt), b = a;
                    b.pipe = old;
                    const std::vector<float> oa = gpu_run(a), ob = gpu_run(b);
                    cases++;
                    same += memcmp(oa.data(), ob.data(), oa.size() * 4) == 0;
                }
    for (int lens = 0; lens < 2; lens++)
        for (int vig = 0; vig < 2; vig++)
            for (float sharp : {0.f, 0.5f})
                for (uint32_t grade : {0u, 200u | 300u << 10})
                {
                    Run a = fo_run(false, 0u, lens, vig, sharp, lf, ft, hal, gt);
                    a.grade |= grade;
                    Run b = a;
                    b.pipe = old;
                    const std::vector<float> oa = gpu_run(a), ob = gpu_run(b);
                    cases++;
                    same += memcmp(oa.data(), ob.data(), oa.size() * 4) == 0;
                }
    CHECK(same == cases);
    printf("filmoff old kernel: bit for bit in %d of %d cases (film ON x %zu effect words x lens x vignettes x "
           "Sharpness; film OFF, no effect x lens x vignettes x Sharpness x grade)\n",
           same, cases, FO_NWORDS);
}
/* the default: no film, no effect, Sharpness OFF, no lens: the post kernel's picture (7, alpha 0.25) stays, exactly */
static void test_filmoff_default(void)
{
    Run r;
    r.hal = fo_hal(), r.gtile = fo_gtile(), r.film_k = 0.1f;
    const std::vector<float> o = gpu_run(r);
    int off = 0;
    for (size_t i = 0; i < o.size(); i++)
        off += o[i] != ((i & 3u) == 3u ? 0.25f : 7.0f);
    CHECK(off == 0);
    printf("filmoff default: the picture untouched (%d values off)\n", off);
}

/* the effects with the film OFF (THIET-KE-FILMOFF-1218.md 4, the PC's composite: film_step is no step with no film): each
 * effect word, with and without the lens, the vignettes and Sharpness, against the same case over the identity film
 * (the film ON gives its picture back, test_fx_vig): the same effect in the same order (mist, halo, streak, the lens's
 * light, [the film], Lab, the vignettes, grain); and the effect is there (the picture differs from the film OFF without
 * it) */
static void test_filmoff_fx(void)
{
    std::vector<uint32_t> lf(2 * WL_HALF_WORDS, 0u);
    lens_half(lf, 0, 0.05f, 0.f, 1.f / 1.05f, 0.8f, 0.03f);
    const std::vector<uint32_t> ft = film_identity(), hal = fo_hal(), gt = fo_gtile();
    int bad = 0, cases = 0, seen = 0, nonfinite = 0;
    float worst = 0.f;
    for (uint32_t gw : FO_WORDS)
    {
        if (gw == 0u)
            continue;
        for (int lens = 0; lens < 2; lens++)
            for (int vig = 0; vig < 2; vig++)
                for (float sharp : {0.f, 0.5f})
                {
                    const std::vector<float> off = gpu_run(fo_run(false, gw, lens, vig, sharp, lf, ft, hal, gt)),
                                             on = gpu_run(fo_run(true, gw, lens, vig, sharp, lf, ft, hal, gt)),
                                             none = gpu_run(fo_run(false, 0u, lens, vig, sharp, lf, ft, hal, gt));
                    cases++;
                    int diff = 0;
                    for (size_t i = 0; i < off.size(); i++)
                    {
                        nonfinite += !std::isfinite(off[i]);
                        if ((i & 3u) == 3u)
                        {
                            bad += off[i] != none[i];
                            continue;
                        }
                        const float e = fabsf(off[i] - on[i]) / (fabsf(on[i]) + 1e-3f);
                        worst = e > worst ? e : worst;
                        bad += !near_(off[i], on[i], 6e-3f);
                        diff += fabsf(off[i] - none[i]) > 1e-3f * (fabsf(none[i]) + 1e-3f);
                    }
                    seen += diff > 0;
                }
    }
    CHECK(bad == 0);
    CHECK(nonfinite == 0);
    CHECK(seen == cases);
    printf("filmoff effects: %d cases (%zu effect words x lens x vignettes x Sharpness), film OFF = the identity film's "
           "within 0.6 %% (%d values off, worst %.2g), the effect seen in %d, %d not finite\n",
           cases, FO_NWORDS - 1, bad, (double)worst, seen, nonfinite);
}

/* k 0 (THIET-KE-FILMOFF-1218.md 5, "filmoff k 0"): the film OFF, no exposure yet and no k sent (film_k 0, the exposure
 * texel 0): every effect keeps its k guard, so each word gives the same picture as every other (the pass runs, nothing is
 * added), finite - with and without the lens, the vignettes and Sharpness */
static void test_filmoff_k0(void)
{
    std::vector<uint32_t> lf(2 * WL_HALF_WORDS, 0u);
    lens_half(lf, 0, 0.05f, 0.f, 1.f / 1.05f, 0.8f, 0.03f);
    const std::vector<uint32_t> ft = film_identity(), hal = fo_hal(), gt = fo_gtile();
    int cases = 0, differ = 0, nonfinite = 0;
    for (int lens = 0; lens < 2; lens++)
        for (int vig = 0; vig < 2; vig++)
            for (float sharp : {0.f, 0.5f})
            {
                std::vector<float> first;
                for (uint32_t gw : FO_WORDS)
                {
                    if (gw == 0u)
                        continue;
                    Run r = fo_run(false, gw, lens, vig, sharp, lf, ft, hal, gt);
                    r.film_k = 0.f, r.ex0 = 0.f;
                    const std::vector<float> o = gpu_run(r);
                    cases++;
                    for (size_t i = 0; i < o.size(); i++)
                        nonfinite += !std::isfinite(o[i]);
                    if (first.empty())
                        first = o;
                    else
                        differ += memcmp(first.data(), o.data(), o.size() * 4) != 0;
                }
            }
    CHECK(differ == 0);
    CHECK(nonfinite == 0);
    printf("filmoff k 0: %d cases (%zu effect words x lens x vignettes x Sharpness), %d unlike the first word's, %d not "
           "finite\n",
           cases, FO_NWORDS - 1, differ, nonfinite);
}

/* labbake (THIET-KE-LABBAKE-1219.md 4, 5.1): Lab's grain in the frame, the kernel against the one before (09d6e16,
 * run_wl_lens_test.sh: WF_LAB_OLD_SPV): 4 gauges x {colour, B&W, + Lab's bloom} x film ON / OFF x lens x vignettes x
 * Sharpness x 3 frames. A 2560 block's numbers (1 tap): bit for bit; a 3840 block's (3 taps): no value more than one
 * fp16 step off, at most 1 in 10 000 off */
static void test_lab_old(VkPipeline old)
{
    std::vector<uint32_t> lf(2 * WL_HALF_WORDS, 0u);
    lens_half(lf, 0, 0.05f, 0.f, 1.f / 1.05f, 0.8f, 0.03f);
    const std::vector<uint32_t> ft = film_identity(), hal = fo_hal(), gt = fo_gtile();
    for (uint32_t lw : {2560u, 3840u})
    {
        int cases = 0, same = 0;
        size_t values = 0, off = 0, far = 0;
        for (int gg = 0; gg < 4; gg++)
            for (int v = 0; v < 3; v++)
            {
                const uint32_t gw = wf_gword(7, v == 1 ? 3 : 0, v == 1, gg) | (v == 2 ? 0x1000u | 200u << 16 : 0u);
                for (int film = 0; film < 2; film++)
                    for (int lens = 0; lens < 2; lens++)
                        for (int vig = 0; vig < 2; vig++)
                            for (float sharp : {0.f, 0.5f})
                                for (uint32_t fr : {5u, 0u, 0xFFFFFFFFu})
                                {
                                    Run a = fo_run(film != 0, gw, lens, vig, sharp, lf, ft, hal, gt, lw), b;
                                    a.frame = fr, b = a, b.pipe = old;
                                    const std::vector<float> oa = gpu_run(a), ob = gpu_run(b);
                                    cases++;
                                    same += memcmp(oa.data(), ob.data(), oa.size() * 4) == 0;
                                    for (size_t i = 0; i < oa.size(); i++)
                                    {
                                        values++;
                                        if (oa[i] == ob[i])
                                            continue;
                                        off++;
                                        const int d = (int)to_half(oa[i]) - (int)to_half(ob[i]);
                                        far += d > 1 || d < -1;
                                    }
                                }
            }
        if (lw == 2560u)
            CHECK(same == cases);
        else
            CHECK(far == 0 && off * 10000u <= values);
        printf("Lab vs the kernel before (%u block, %s): %d of %d cases bit for bit, %zu of %zu values off (%zu past one "
               "fp16 step)\n",
               lw, lw == 2560u ? "1 tap" : "3 taps", same, cases, off, values, far);
    }
}

int main(int ac, char **av)
{
    if (ac < 2)
    {
        fprintf(stderr, "usage: wl_lens_test <f4_rcas.spv> [<folder with windylens.wld>]\n");
        return 2;
    }
    test_cpu();
    test_stop();
    test_map_pack();
    test_map_kind();
    test_extra();
    test_bio_pack();
    test_bio_extra();
    test_flat();
    gpu_init(av[1]);
    test_gpu();
    test_fx_vig();
    test_fx_geo();
    test_ev();
    const char *old = getenv("WL_OLD_SPV");
    if (old && old[0])
        test_fx_zero(make_pipe(old));
    else
        printf("fx 0: no WL_OLD_SPV, the kernel before LENSFX not compared\n");
    test_filmoff_default();
    test_filmoff_fx();
    test_filmoff_k0();
    const char *fold = getenv("WF_FILMOFF_OLD_SPV");
    if (fold && fold[0])
        test_filmoff_old(make_pipe(fold));
    else
        printf("filmoff old kernel: no WF_FILMOFF_OLD_SPV, not compared\n");
    const char *lold = getenv("WF_LAB_OLD_SPV");
    if (lold && lold[0])
        test_lab_old(make_pipe(lold));
    else
        printf("Lab vs the kernel before: no WF_LAB_OLD_SPV, not compared\n");
    if (ac > 2 && av[2][0])
        test_owner(av[2]);
    printf("wl_lens: %d checks, %d failed\n", g_checks, g_fail);
    return g_fail ? 1 : 0;
}
