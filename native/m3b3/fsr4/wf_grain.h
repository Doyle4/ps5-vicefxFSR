/* wf_grain.h - WindyFilm step 5a: the grain, as the PC's film module (.3 kgport crates/larp-gpu/src/film.rs, the
 * owner 12-16: "tự làm tiếp windyfilm grain ... giống hệt .3"): Grain Fine / Normal / Strong follows the tone.
 *
 * Per frame a 512 px periodic template (f4_grain.comp, yg_grain.c synth_fields: per layer white noise, crosstalked
 * between the three layers, blurred by a fine and a cluster Gaussian, their weighted sum at unit variance x the layer's
 * kappa at this pitch over the tables' 35 mm, 5184 px); the last dispatch (f4_rcas.comp, wf_grain.glsl) reads it at an
 * offset per frame and adds it in display codes (WindyFilm's display model: a tanh shoulder over 0.55, sRGB, x255),
 * scaled by the stock's std at the pixel's code, back as a change of linear light. Only with a film ON (the owner:
 * "windyfilm off là tắt hết").
 *
 * This file: the template's constants (the PC's grain_template, yg_layer, yg_kernel), the grain word, and a CPU
 * mirror of the shader for the host test (tests/run_wf_film_test.sh). */
#pragma once
#include <math.h>
#include <stdint.h>
#include <string.h>

#define WF_GTILE 512u /* the template's side, px (the PC's GRAIN_TILE) */
#define WF_GR_MAX 11  /* yg_kernel's largest radius */

/* WindyFilm's grain stocks (yg_stocks.c): box speed, the layers' size factors, the crosstalk, the layers */
struct wf_gstock
{
    float iso, size[3], rho;
    int layers;
};
static const wf_gstock WF_GSTOCKS[4] = {
    {400.0f, {1.0f, 0.9f, 1.73f}, 0.25f, 3}, /* Neg 400 */
    {500.0f, {1.0f, 0.9f, 1.73f}, 0.25f, 3}, /* 800T */
    {50.0f, {1.0f, 0.9f, 1.73f}, 0.20f, 3},  /* Slide 50 */
    {400.0f, {1.1f, 1.1f, 1.1f}, 0.0f, 1},   /* B&W 400 */
};
/* the gauge: the frame's width on film, 36 mm x q8 / 256 (8 mm runs WindyFilm's models as 16 mm) */
static const uint32_t WF_GAUGE_Q8[4] = {128u, 128u, 256u, 474u};
/* the amount of Fine / Normal / Strong */
static const float WF_GAMOUNT[4] = {0.0f, 0.6f, 1.0f, 1.5f};

/* yg_grain.c make_kernel: a sampled Gaussian, radius ceil(3 sigma) in 1..11, summing to 1; *r its radius */
static inline void wf_gkernel(float sigma, float *h, int *r)
{
    int rr = (int)ceilf(3.0f * sigma);
    rr = rr < 1 ? 1 : rr > WF_GR_MAX ? WF_GR_MAX : rr;
    float tot = 0.0f;
    for (int n = 0; n <= 2 * rr; n++)
        tot += h[n] = expf(-((float)(n - rr) * (float)(n - rr)) / (2.0f * sigma * sigma));
    for (int n = 0; n <= 2 * rr; n++)
        h[n] /= tot;
    *r = rr;
}
static inline float wf_gss(const float *h, int r)
{
    float s = 0.0f;
    for (int n = 0; n <= 2 * r; n++)
        s += h[n] * h[n];
    return s;
}
struct wf_glayer
{
    float sf, sc, a1, a2, kappa;
    float hf[2 * WF_GR_MAX + 1], hc[2 * WF_GR_MAX + 1];
    int rf, rc;
};
/* one layer's fine and cluster kernels at `pitch` um per px (yg_layer) */
static inline wf_glayer wf_glayer_at(int stock, int c, float pitch)
{
    const wf_gstock &st = WF_GSTOCKS[stock];
    const float q = 0.3215f * powf(st.iso / 200.0f, 0.25f) * st.size[c] / pitch;
    wf_glayer l;
    l.sf = sqrtf((q * 6.5f) * (q * 6.5f) + 1.0f / 6.0f);
    l.sc = sqrtf((q * 15.0f) * (q * 15.0f) + 1.0f / 6.0f);
    wf_gkernel(l.sf, l.hf, &l.rf);
    wf_gkernel(l.sc, l.hc, &l.rc);
    const float s1 = powf(1.0f / wf_gss(l.hf, l.rf), 2.0f), s2 = powf(1.0f / wf_gss(l.hc, l.rc), 2.0f);
    const float a48 = 3.14159265358979f * 24.0f * 24.0f / (pitch * pitch);
    l.a1 = sqrtf(s2 / (s1 + s2));
    l.a2 = sqrtf(s1 / (s1 + s2));
    l.kappa = sqrtf(a48 / (2.0f * s1 * s2 / (s1 + s2)));
    return l;
}
/* the template's constants (the PC's grain_template, its K words 9..24), 16 words: UBO bytes 128..191 */
struct wf_gtemplate
{
    uint32_t reach, layers, radii; /* radii: per layer c, bits 8c..8c+3 the fine radius, 8c+4..8c+7 the cluster's */
    float beta, sf[3], sc[3], ga[3], gb[3];
};
static_assert(sizeof(wf_gtemplate) == 64, "the template's constants are 64 bytes of the block's UBO");
static inline float wf_gpitch(int gauge, uint32_t width)
{
    return 36000.0f * (float)WF_GAUGE_Q8[gauge & 3] / 256.0f / (float)(width ? width : 1u);
}
static inline wf_gtemplate wf_gtemplate_at(int stock, float pitch)
{
    const wf_gstock &st = WF_GSTOCKS[stock & 3];
    float beta;
    if (st.layers == 1 || st.rho <= 0.0f)
        beta = 0.0f;
    else if (fabsf(1.0f - 2.0f * st.rho) < 1e-4f)
        beta = 0.5f;
    else
        beta = (-2.0f + sqrtf(4.0f + 4.0f * st.rho * (1.0f - 2.0f * st.rho))) / (2.0f * (1.0f - 2.0f * st.rho));
    const float noise_var = st.layers == 3 ? 1.0f + 2.0f * beta * beta : 1.0f;
    wf_gtemplate k = {};
    uint32_t radii = 0u, reach = 0u;
    for (int c = 0; c < 3; c++)
    {
        const int lc = c < st.layers - 1 ? c : st.layers - 1;
        const wf_glayer l = wf_glayer_at(stock & 3, lc, pitch);
        const float k0 = wf_glayer_at(stock & 3, lc, 36000.0f / 5184.0f).kappa;
        const float sf2 = wf_gss(l.hf, l.rf), sc2 = wf_gss(l.hc, l.rc);
        /* the fine and cluster parts' correlation: their kernels' overlap, centred */
        const int d = l.rc - l.rf;
        float cross = 0.0f;
        for (int i = 0; i <= 2 * l.rf; i++)
            cross += l.hf[i] * l.hc[i + d];
        const float var = (l.a1 * l.a1 + l.a2 * l.a2 + 2.0f * l.a1 * l.a2 * cross * cross / (sf2 * sc2)) * noise_var;
        const float norm = l.kappa / k0 / sqrtf(var);
        /* the shader's weights are exp(-d^2 / 2 sigma^2): the kernels' normalisation squared into them */
        float tf = 0.0f, tc = 0.0f;
        for (int n = 0; n <= 2 * l.rf; n++)
            tf += expf(-((float)(n - l.rf) * (float)(n - l.rf)) / (2.0f * l.sf * l.sf));
        for (int n = 0; n <= 2 * l.rc; n++)
            tc += expf(-((float)(n - l.rc) * (float)(n - l.rc)) / (2.0f * l.sc * l.sc));
        k.sf[c] = l.sf, k.sc[c] = l.sc;
        k.ga[c] = l.a1 / sf2 / (tf * tf) * norm;
        k.gb[c] = l.a2 / sc2 / (tc * tc) * norm;
        radii |= ((uint32_t)l.rf & 15u) << (8 * c) | ((uint32_t)l.rc & 15u) << (8 * c + 4);
        reach = reach > (uint32_t)l.rc ? reach : (uint32_t)l.rc;
        reach = reach > (uint32_t)l.rf ? reach : (uint32_t)l.rf;
    }
    k.reach = reach, k.beta = beta, k.layers = (uint32_t)st.layers, k.radii = radii;
    return k;
}

/* ---- the grain word: UBO byte 120 (render thread: from atomics only); byte 124 the frame ----
 * bits 0..1 the level (0 off, 1 Fine, 2 Normal, 3 Strong), bits 2..3 the stock (0 Neg 400, 1 800T, 2 Slide 50,
 * 3 B&W 400), bit 4 B&W (the film is black and white, or the stock is: one luma grain), bits 5..6 the gauge (0 8 mm,
 * 1 16 mm, 2 35 mm, 3 65 mm); bits 10..11 the kind (step 5d, the owner 12-17: "grain ko co even fine hay even strong,
 * may cai even voi labfx dang thieu"): 0 the tone's (the template), 1 Even (its level in bits 0..1), 2 Lab (bits 0..1
 * 2, its numbers in the UBO's bytes 128..159: wf_glab). The menu's row (wf_menu.h WF_GRAIN_NAMES) 0..7 as the PC's
 * Knob::Grain: 1..3 Fine / Normal / Strong, 4..6 Even Fine / Normal / Strong, 7 Lab */
#define WF_GKIND_TONE 0u
#define WF_GKIND_EVEN 1u
#define WF_GKIND_LAB 2u
#define WF_GROW_MAX 7 /* the row's last pick (Lab) */
/* film_grain_highlights ("Even grain in highlights", the PC's row; handoff 12-18, Fable's design): the Even grains
 * fade off the bright parts by the largest channel's display code, dv *= 1 - fade * smoothstep(150, 250, max code)
 * (the PC's curve). Index 0 Kept (today, the default), 1..4 25 / 50 / 75 / 100 %. In the word only a flag (bit 7, Even
 * words only: bits 0-6 / 10-11 are wf_gword's, 8-9 / 12-14 / 16-31 the block's other passes'); the fade itself is a
 * float at UBO byte 128 (wf_grain.glsl gx0.x), a room only Tone and Lab use. Kept: no flag, every byte as before. */
#define WF_GHL_BIT 0x80u
#define WF_NGHL 5
static inline float wf_ghl_fade(int i)
{
    return 0.25f * (float)(i < 0 ? 0 : i > WF_NGHL - 1 ? WF_NGHL - 1 : i);
}
static inline uint32_t wf_gkind(uint32_t word)
{
    return word >> 10 & 3u;
}
static inline uint32_t wf_gword(int level, int stock, bool bw, int gauge, int hl = 0)
{
    if (level <= 0)
        return 0u;
    level = level > WF_GROW_MAX ? WF_GROW_MAX : level;
    const uint32_t kind = level >= 7 ? WF_GKIND_LAB : level >= 4 ? WF_GKIND_EVEN : WF_GKIND_TONE;
    const uint32_t lv = kind == WF_GKIND_LAB ? 2u : kind == WF_GKIND_EVEN ? (uint32_t)(level - 3) : (uint32_t)level;
    return lv | (uint32_t)(stock & 3) << 2 | (bw || (stock & 3) == 3 ? 16u : 0u) | (uint32_t)(gauge & 3) << 5 | kind << 10 |
           (kind == WF_GKIND_EVEN && hl > 0 ? WF_GHL_BIT : 0u);
}

/* ---- Even (the PC's grain 4..6: film.rs even_tables, K_GRAIN 2): the same in display codes at every brightness ----
 * Genesis Pro 1.6.6's even-grain tables (display levels x 256), 64 a layer: per pixel, or per 2 px cell bilinear (8 and
 * 16 mm), a uniform hash read through the layer's table (its inverse distribution), x the amount / 256. The shader
 * reads the tables from a buffer (the film tables' room, behind the two tables: wf_grain.glsl WF_EVEN_BUF), never
 * from a constant array indexed by a hash (all26's crash: such arrays may sit in memory the payload's driver never
 * sets up) */
static const int WF_EVEN_UP[3][31] = {
    {29, 57, 86, 115, 141, 166, 190, 214, 239, 263, 287, 312, 337, 361, 386, 415, 445, 476, 506, 541, 581, 622, 665, 716,
     767, 822, 880, 948, 1032, 1157, 1343},
    {44, 69, 93, 117, 143, 171, 198, 226, 253, 282, 311, 340, 369, 399, 434, 469, 504, 541, 579, 617, 656, 701, 746, 792,
     847, 902, 974, 1055, 1163, 1299, 1518},
    {59, 132, 210, 287, 365, 442, 517, 662, 755, 851, 943, 1025, 1109, 1195, 1286, 1441, 1538, 1647, 1756, 1862, 1974,
     2103, 2229, 2356, 2506, 2681, 2853, 3138, 3362, 3724, 4348}};
static const int WF_EVEN_CENTRE[3] = {0, 0, -28};
static const int WF_EVEN_TAIL[3] = {2481, 2481, 6528};
#define WF_EVEN_N 64u
#define WF_EVEN_BYTES (3u * WF_EVEN_N * 4u) /* 768: three layers of 64 floats */
/* layer c's table (the PC's g_even[c]: the 31 up, mirrored below, the centre at 31, the tail at 63) */
static inline void wf_even_table(int c, float t[WF_EVEN_N])
{
    for (int i = 0; i < 31; i++)
        t[32 + i] = (float)WF_EVEN_UP[c][i];
    t[31] = (float)WF_EVEN_CENTRE[c];
    for (int i = 0; i < 31; i++)
        t[i] = -t[62 - i];
    t[63] = (float)WF_EVEN_TAIL[c];
}
/* the three tables as the shader reads them: float bits, layer c's entry i at c * 64 + i */
static inline void wf_even_pack(uint32_t out[3 * WF_EVEN_N])
{
    for (int c = 0; c < 3; c++)
    {
        float t[WF_EVEN_N];
        wf_even_table(c, t);
        memcpy(out + c * WF_EVEN_N, t, sizeof t);
    }
}
/* the Even cell (px) and amount at the gauge: WindyFilm's models run 8 mm as 16 mm (classic = max(gauge, 1)); 2 px
 * cells at 8 / 16 mm, 1 px at 35 / 65 mm; 65 mm x 256 / 474 */
static inline float wf_even_cell(int gauge)
{
    return (gauge & 3) <= 1 ? 2.0f : 1.0f;
}
static inline float wf_even_amount(int lv, int gauge)
{
    const float a = lv <= 1 ? 0.6f : lv == 2 ? 1.0f : 1.5f;
    return (gauge & 3) == 3 ? a * 256.0f / 474.0f : a;
}

/* ---- Lab (the PC's grain 7: WindyFilm labfx yl_grain, film-lab's lattice noise sized in micrometres of the film) ----
 * film.rs LAB_GP per gauge (0 8 mm .. 3 65 mm): cell, amount, zone weights (dark, mid, bright), chroma, clump x 10,
 * turn (left out, as on the camera) */
static const float WF_LAB_GP[4][8] = {{48.0f, 50.0f, 25.0f, 45.0f, 65.0f, 65.0f, 16.0f, 1.0f},
                                      {25.0f, 45.0f, 30.0f, 55.0f, 65.0f, 65.0f, 16.0f, 1.0f},
                                      {12.0f, 35.0f, 30.0f, 55.0f, 65.0f, 65.0f, 16.0f, 1.0f},
                                      {2.0f, 15.0f, 30.0f, 55.0f, 65.0f, 65.0f, 16.0f, 1.0f}};
/* film-lab's three boxes for a Gaussian of s px (boxSizesForGauss, n 3: film.rs lab_boxes) */
static inline void wf_lab_boxes(float s, int w[3])
{
    if (isnan(s) || s <= 0.01f)
    {
        w[0] = w[1] = w[2] = 1;
        return;
    }
    const float wi = sqrtf(12.0f * s * s / 3.0f + 1.0f);
    int wl = (int)floorf(wi);
    if ((wl & 1) == 0)
        wl -= 1;
    wl = wl < 1 ? 1 : wl;
    const int wu = wl + 2;
    const float mi = (12.0f * s * s - 3.0f * (float)(wl * wl) - 12.0f * (float)wl - 9.0f) / (-4.0f * (float)wl - 4.0f);
    const int m = (int)floorf(mi + 0.5f);
    for (int i = 0; i < 3; i++)
        w[i] = i < m ? wl : wu;
}
#define WF_LAB_HMAX 64
/* the clump blur of sigma px (film.rs lab_gkern): its kernel (*n taps), the sum of its squares (k1) and its sigma (none
 * under three-px boxes) */
static inline void wf_lab_gkern(int sigma, float h[WF_LAB_HMAX], int *n, float *k1, float *csd)
{
    int w[3];
    wf_lab_boxes((float)sigma, w);
    if (w[0] < 3 && w[1] < 3 && w[2] < 3)
    {
        h[0] = 1.0f, *n = 1, *k1 = 1.0f, *csd = 0.0f;
        return;
    }
    float a[WF_LAB_HMAX], b[WF_LAB_HMAX];
    int len = 1;
    a[0] = 1.0f;
    float v = 0.0f;
    for (int k = 0; k < 3; k++)
    {
        const int wk = w[k] < 1 ? 1 : w[k];
        const int m = len + wk - 1 < WF_LAB_HMAX ? len + wk - 1 : WF_LAB_HMAX;
        for (int i = 0; i < m; i++)
        {
            float s = 0.0f;
            for (int j = 0; j < len; j++)
                if (i >= j && i - j < wk)
                    s += a[j];
            b[i] = s / (float)wk;
        }
        memcpy(a, b, sizeof(float) * (size_t)m);
        len = m;
        v += (float)(wk * wk - 1) / 12.0f;
    }
    float s2 = 0.0f;
    for (int i = 0; i < len; i++)
        s2 += a[i] * a[i], h[i] = a[i];
    *n = len, *k1 = s2, *csd = sqrtf(v);
}
/* Lab's numbers for a block, UBO bytes 128..159 (in place of the template's, which Lab does not use): the lattice's
 * cell (px), the strength in display levels per unit of noise, the zones and chroma (bytes of percent: dark, mid,
 * bright, chroma), the clump's taps from the centre (nt + 1 of them, at most four). The composite's kernel
 * (wf_grain.glsl wf_grain_lab, labbake) takes nt <= 1 and cell >= 2 nt - all this gives under 8042 px of width (the
 * chain's output is at most 3840, wf_grain_test checks it); past that it cuts the clump to 3 taps */
struct wf_glab
{
    float cell, amount;
    uint32_t zones, nt;
    float taps[4];
};
static_assert(sizeof(wf_glab) == 32, "Lab's numbers are 32 bytes of the block's UBO");
/* labtile (perf 12-20): Lab's noise depends on the pixel and the frame only, so where the lattice's period divides the
 * 512 px template a block bakes it there once a frame (f4_grain.comp, 262 144 texels) and the composite reads a texel
 * a pixel in place of the lattice's sums and hashes (the 4K tail's largest part, the console's stamps 12-20). The nt
 * word carries it: bits 0..7 the taps past the centre (as before), 8..23 the tile's period in cells, bit 31 the tile
 * holds this frame's noise (only in a block whose template dispatch ran). wf_glab_at leaves both 0: the per-pixel form */
#define WF_GLAB_NT 0xffu
#define WF_GLAB_BAKED 0x80000000u
/* the template's side in cells when a whole number of them (at least 4, the kernel's three cells never the same one
 * twice) fills it and the clump is the composite kernel's (nt <= 1, cell >= 2 nt); else 0: per pixel */
static inline uint32_t wf_glab_period(const wf_glab &g)
{
    const uint32_t nt = g.nt & WF_GLAB_NT;
    if (!(g.cell >= 1.0f) || nt > 1u || g.cell < 2.0f * (float)nt)
        return 0u;
    const float pf = (float)WF_GTILE / g.cell;
    const uint32_t p = (uint32_t)floorf(pf + 0.5f);
    if (p < 4u || p > WF_GTILE || fabsf((float)p * g.cell - (float)WF_GTILE) > 1e-3f)
        return 0u;
    return p;
}
/* Lab's numbers for a block whose template dispatch bakes the noise (0 period: g as it is, nothing baked) */
static inline wf_glab wf_glab_baked(wf_glab g)
{
    const uint32_t p = wf_glab_period(g);
    if (p != 0u)
        g.nt = (g.nt & WF_GLAB_NT) | p << 8 | WF_GLAB_BAKED;
    return g;
}
/* film.rs lab_grain on a frame `width` px across 36 mm (yl_grain_init): cells at least 2 px of the lattice's 256 x d
 * period, as on the camera */
static inline wf_glab wf_glab_at(int gauge, uint32_t width)
{
    const float *gp = WF_LAB_GP[gauge & 3];
    const float um = (float)(width ? width : 1u) / 36000.0f * 15.0f / (1.0f + 11.0f / 47.0f * 11.0f);
    float sp = (1.0f + (gp[0] - 1.0f) / 47.0f * 11.0f) * um;
    sp = sp > 0.5f ? sp : 0.5f;
    const int clump = (int)floorf(gp[6] / 10.0f * um + 0.5f);
    float h[WF_LAB_HMAX], ck1, csd, rk1, rcsd, hr[WF_LAB_HMAX];
    int n, nr;
    wf_lab_gkern(clump, h, &n, &ck1, &csd);
    int d = 2 * (int)(0.575f * sqrtf(csd * csd + 0.22f * sp * sp) / 2.0f);
    d = d < 2 ? 2 : d > 16 ? 16 : d;
    const int lp = 256 * d;
    int p = (int)floorf((float)lp / sp + 0.5f);
    p = p < 2 ? 2 : p > 256 ? 256 : p;
    wf_glab g = {};
    g.cell = (float)lp / (float)p;
    wf_lab_gkern((int)floorf(gp[6] / 10.0f * 800.0f / 1080.0f + 0.5f), hr, &nr, &rk1, &rcsd);
    const float x = csd > 0.0f ? sqrtf(1.0f + 4.0f * 3.14159265358979f * (csd / g.cell) * (csd / g.cell) / 2.45f) : 1.0f;
    float gain = rk1 * (x < 1.0f / ck1 ? x : 1.0f / ck1);
    if (sp < 1.0f)
        gain *= sp;
    /* the kernel's centre and its taps outwards; past three each way cut and made whole again */
    const int r = n / 2;
    const int nt = n - r < 4 ? n - r : 4;
    float sum = 0.0f;
    for (int i = 0; i < nt; i++)
        sum += (i == 0 ? 1.0f : 2.0f) * h[r + i];
    for (int i = 0; i < nt; i++)
        g.taps[i] = h[r + i] / sum;
    g.nt = (uint32_t)(nt - 1);
    g.amount = gp[1] / 100.0f * 0.28f * gain * 255.0f;
    g.zones = (uint32_t)gp[2] | (uint32_t)gp[3] << 8 | (uint32_t)gp[4] << 16 | (uint32_t)gp[5] << 24;
    return g;
}

/* ---- a CPU mirror of wf_grain.glsl, for the host test ---- */
static inline uint32_t wf_hmix(uint32_t h)
{
    h ^= h >> 16;
    h *= 0x7FEB352Du;
    h ^= h >> 15;
    h *= 0x846CA68Bu;
    h ^= h >> 16;
    return h;
}
/* near-Gaussian unit noise from the four bytes of a hash (Irwin-Hall) */
static inline float wf_gauss(uint32_t h)
{
    const float s = (float)(h & 255u) + (float)((h >> 8) & 255u) + (float)((h >> 16) & 255u) + (float)(h >> 24);
    return (s / 255.0f - 2.0f) * 1.7320508f;
}
static inline float wf_tile_gauss(int x, int y, uint32_t c, uint32_t seed)
{
    const uint32_t qx = (uint32_t)x & (WF_GTILE - 1u), qy = (uint32_t)y & (WF_GTILE - 1u);
    return wf_gauss(wf_hmix(qx * 0x9E3779B1u ^ wf_hmix(qy * 0x85EBCA77u ^ (seed + c * 0x632BE5ABu))));
}
/* the template at (x, y) for the frame's seed (f4_grain.comp) */
static inline void wf_gtile_cpu(const wf_gtemplate &k, uint32_t seed, int x, int y, float out[3])
{
    const int r = (int)k.reach;
    double acc[3] = {0.0, 0.0, 0.0};
    for (int dy = -r; dy <= r; dy++)
        for (int dx = -r; dx <= r; dx++)
        {
            float n[3] = {wf_tile_gauss(x + dx, y + dy, 0u, seed), wf_tile_gauss(x + dx, y + dy, 1u, seed),
                          wf_tile_gauss(x + dx, y + dy, 2u, seed)};
            if (k.layers == 3u)
            {
                const float n0 = n[0], n1 = n[1], n2 = n[2];
                n[0] = n0 + k.beta * (n1 + n2);
                n[1] = n1 + k.beta * (n2 + n0);
                n[2] = n2 + k.beta * (n0 + n1);
            }
            const uint32_t ax = (uint32_t)(dx < 0 ? -dx : dx), ay = (uint32_t)(dy < 0 ? -dy : dy);
            for (int c = 0; c < 3; c++)
            {
                /* exp(-d^2 / 2 sigma^2) as the shader takes it: the product of its two axes' (the PC's one exp) */
                const uint32_t rf = (k.radii >> (8 * c)) & 15u, rc = (k.radii >> (8 * c + 4)) & 15u;
                float w = 0.0f;
                if (ax <= rf && ay <= rf)
                    w += k.ga[c] * (expf(-0.5f * (float)(ax * ax) / (k.sf[c] * k.sf[c])) *
                                    expf(-0.5f * (float)(ay * ay) / (k.sf[c] * k.sf[c])));
                if (ax <= rc && ay <= rc)
                    w += k.gb[c] * (expf(-0.5f * (float)(ax * ax) / (k.sc[c] * k.sc[c])) *
                                    expf(-0.5f * (float)(ay * ay) / (k.sc[c] * k.sc[c])));
                acc[c] += (double)(w * n[c]);
            }
        }
    out[0] = (float)acc[0], out[1] = (float)acc[1], out[2] = (float)acc[2];
}
/* WindyFilm's display model */
static inline float wf_shoulder(float L)
{
    return L <= 0.55f ? (L > 0.0f ? L : 0.0f) : 0.55f + 0.45f * tanhf((L - 0.55f) / 0.45f);
}
static inline float wf_ishoulder(float s)
{
    if (s <= 0.55f)
        return s;
    const float x = fminf((s - 0.55f) / 0.45f, 0.99999f);
    return 0.55f + 0.45f * 0.5f * logf((1.0f + x) / (1.0f - x));
}
static inline float wf_oetf(float x)
{
    return x <= 0.0031308f ? 12.92f * x : 1.055f * powf(x, 1.0f / 2.4f) - 0.055f;
}
static inline float wf_eotf(float v)
{
    return v <= 0.04045f ? v / 12.92f : powf((v + 0.055f) / 1.055f, 2.4f);
}
static inline float wf_to_code(float L)
{
    const float s = wf_shoulder(L);
    return 255.0f * wf_oetf(s < 0.0f ? 0.0f : s > 1.0f ? 1.0f : s);
}
static inline float wf_from_code(float v)
{
    return wf_ishoulder(wf_eotf((v < 0.0f ? 0.0f : v > 254.75f ? 254.75f : v) / 255.0f));
}
/* the std of the change in display codes at 7 code rows (amount 1, 35 mm, 5184 px wide), per stock and layer */
static const float WF_GROWS[7] = {35.5f, 67.5f, 115.5f, 163.5f, 195.5f, 227.5f, 251.5f};
static const float WF_GSTD[4][3][7] = {
    {{2.42f, 3.80f, 4.42f, 3.96f, 3.00f, 1.53f, 0.18f}, {2.75f, 4.56f, 5.51f, 5.02f, 3.89f, 2.17f, 0.26f},
     {5.05f, 8.12f, 9.24f, 7.96f, 6.08f, 3.24f, 0.35f}},
    {{3.49f, 4.94f, 5.69f, 4.77f, 3.61f, 1.88f, 0.23f}, {3.82f, 5.91f, 6.84f, 5.99f, 4.60f, 2.52f, 0.34f},
     {6.71f, 10.5f, 12.0f, 9.71f, 7.24f, 3.85f, 0.46f}},
    {{1.47f, 2.33f, 3.17f, 3.58f, 3.54f, 3.32f, 2.63f}, {1.84f, 2.91f, 3.98f, 4.50f, 4.44f, 4.15f, 3.13f},
     {1.75f, 2.77f, 3.78f, 4.27f, 4.24f, 3.96f, 2.99f}},
    {{2.49f, 5.75f, 8.57f, 8.66f, 7.15f, 4.21f, 0.71f}, {2.49f, 5.75f, 8.57f, 8.66f, 7.15f, 4.21f, 0.71f},
     {2.49f, 5.75f, 8.57f, 8.66f, 7.15f, 4.21f, 0.71f}}};
static inline float wf_gstd(int stock, int ch, float v)
{
    const float *s = WF_GSTD[stock & 3][ch];
    if (v <= WF_GROWS[0])
    {
        const float t = v / WF_GROWS[0];
        return s[0] * (t < 0.0f ? 0.0f : t > 1.0f ? 1.0f : t);
    }
    if (v >= WF_GROWS[6])
    {
        const float t = (255.0f - v) / (255.0f - WF_GROWS[6]);
        return s[6] * (t < 0.0f ? 0.0f : t > 1.0f ? 1.0f : t);
    }
    for (int i = 0; i < 6; i++)
        if (v < WF_GROWS[i + 1])
            return s[i] + (s[i + 1] - s[i]) * (v - WF_GROWS[i]) / (WF_GROWS[i + 1] - WF_GROWS[i]);
    return 0.0f;
}
static inline void wf_grain_delta_cpu(const float v[3], const float dv[3], float out[3]);
/* the grain on one pixel's light L (0.18 grey), with the template's values at its two reads (n0 at the pixel, n1 at
 * its pair x ^ 1): the change of L (wf_grain.glsl wf_grain_add) */
static inline void wf_grain_cpu(uint32_t word, const float L[3], const float n0[3], const float n1[3], float out[3])
{
    const int stock = (int)(word >> 2 & 3u);
    const float amt = WF_GAMOUNT[word & 3u];
    float v[3], dv[3];
    for (int a = 0; a < 3; a++)
        v[a] = wf_to_code(L[a]);
    if (word & 16u)
    {
        const float y = wf_to_code(L[0] * 0.30f + L[1] * 0.59f + L[2] * 0.11f);
        dv[0] = dv[1] = dv[2] = n0[0] * wf_gstd(3, 0, y) * amt;
    }
    else
    {
        float d0[3], dp[3];
        for (int a = 0; a < 3; a++)
        {
            const float sd = wf_gstd(stock, a, v[a]) * amt;
            d0[a] = n0[a] * sd;
            dp[a] = 0.5f * (d0[a] + n1[a] * sd);
        }
        const float w0 = 77.0f / 256.0f, w1 = 150.0f / 256.0f, w2 = 29.0f / 256.0f;
        const float y0 = d0[0] * w0 + d0[1] * w1 + d0[2] * w2, yp = dp[0] * w0 + dp[1] * w1 + dp[2] * w2;
        for (int a = 0; a < 3; a++)
            dv[a] = y0 + (dp[a] - yp) * 0.5f;
    }
    float vv[3], d[3];
    for (int a = 0; a < 3; a++)
        vv[a] = v[a] < 254.75f ? v[a] : 254.75f;
    wf_grain_delta_cpu(vv, dv, d);
    for (int a = 0; a < 3; a++)
        out[a] = L[a] + d[a];
}
/* the template's offset for the frame, and its seed (the PC's K_FRAME and K_GSEED) */
static inline void wf_goffset(uint32_t frame, int *ox, int *oy)
{
    const uint32_t h = wf_hmix(frame * 0x9E3779B1u + 0x632BE5ABu);
    *ox = (int)(h & (WF_GTILE - 1u));
    *oy = (int)((h >> 12) & (WF_GTILE - 1u));
}
static inline uint32_t wf_gseed(uint32_t frame)
{
    return wf_hmix(frame);
}

/* ---- CPU mirrors of Even and Lab (wf_grain.glsl wf_grain_add's kinds 1 and 2) ---- */
static inline float wf_gsat(float t)
{
    return t < 0.0f ? 0.0f : t > 1.0f ? 1.0f : t;
}
static inline float wf_gsmooth(float a, float b, float x)
{
    const float t = wf_gsat((x - a) / (b - a));
    return t * t * (3.0f - 2.0f * t);
}
/* the code change of a code change dv at code v (v at most 254.75), back as a change of light */
static inline float wf_gdelta(float v, float dv)
{
    return wf_from_code(v + dv) - wf_from_code(v);
}
/* grain's light from its code change (PC d68b5d25, 12-20, the owner: grain in highlights made purple / green / blue
 * confetti on lit walls, Lab worst): wf_gdelta at the pixel's own code ran away near the top code (from_code's slope at
 * 254 is ~17x that at 236) and each channel went its own way; a channel at the top code (light over the cap) could only
 * go down (wf_from_code clamps v + dv). Now exact under code 236 (WF_GRAIN_KNEE), linear at the slope there over it for
 * the pixel's code and the excursion alike (C1, symmetric, no clamp), and grey (W601 luma) from code 225 to 254 of the
 * brightest channel. Every grain kind (tone, Even, Lab); the halation keeps wf_gdelta (it only raises codes).
 * (wf_code.glsl wf_grain_delta) */
#define WF_GRAIN_KNEE 236.0f
#define WF_GRAIN_SLOPE 0.01367f
static inline void wf_grain_delta_cpu(const float v[3], const float dv0[3], float out[3])
{
    const float vm = fmaxf(v[0], fmaxf(v[1], v[2]));
    const float t = wf_gsmooth(225.0f, 254.0f, vm);
    const float y = dv0[0] * 0.299f + dv0[1] * 0.587f + dv0[2] * 0.114f;
    for (int c = 0; c < 3; c++)
    {
        const float dv = dv0[c] + (y - dv0[c]) * t;
        const float a = v[c] < WF_GRAIN_KNEE ? v[c] : WF_GRAIN_KNEE;
        const float e = a + dv < WF_GRAIN_KNEE ? a + dv : WF_GRAIN_KNEE;
        out[c] = wf_gdelta(a, e - a) + (a + dv - e) * WF_GRAIN_SLOPE;
    }
}
static inline float wf_even_value_cpu(const float t[WF_EVEN_N], float u)
{
    const float x = u * 64.0f - 1.0f;
    if (x < 0.0f)
        return -t[63] + (t[0] + t[63]) * (u * 64.0f);
    uint32_t i = (uint32_t)x;
    i = i < 62u ? i : 62u;
    return t[i] + (t[i + 1] - t[i]) * wf_gsat(x - (float)i);
}
static inline float wf_even_at_cpu(const float t[3][WF_EVEN_N], int cx, int cy, uint32_t ch, uint32_t seed)
{
    uint32_t h = (uint32_t)cx * 374761393u + (uint32_t)cy * 668265263u + seed * 2654435761u + ch * 2246822519u;
    h ^= h >> 13;
    h *= 1274126177u;
    h ^= h >> 16;
    return wf_even_value_cpu(t[ch], (float)(h & 0xFFFFFFu) / 16777216.0f);
}
static inline uint32_t wf_even_seed(uint32_t frame)
{
    return 0x67656E31u ^ wf_hmix(frame + 1u);
}
/* Even on one pixel's light L at (x, y) (film.rs composite K_GRAIN 2) */
static inline void wf_grain_even_cpu(uint32_t word, const float L[3], int x, int y, uint32_t frame, float out[3],
                                     float fade = 0.0f)
{
    float t[3][WF_EVEN_N];
    for (int c = 0; c < 3; c++)
        wf_even_table(c, t[c]);
    const int gauge = (int)(word >> 5 & 3u);
    const float cell = wf_even_cell(gauge), amt = wf_even_amount((int)(word & 3u), gauge);
    const uint32_t seed = wf_even_seed(frame);
    const float qx = (float)x / cell, qy = (float)y / cell;
    const int ix = (int)floorf(qx), iy = (int)floorf(qy);
    const float fx = cell > 1.0f ? qx - floorf(qx) : 0.0f, fy = cell > 1.0f ? qy - floorf(qy) : 0.0f;
    float hlk = 1.0f; /* film_grain_highlights (wf_grain.glsl wf_grain_even): only with the word's flag */
    if (word & WF_GHL_BIT)
    {
        const float vm = fmaxf(wf_to_code(L[0]), fmaxf(wf_to_code(L[1]), wf_to_code(L[2])));
        const float f = fade < 0.0f ? 0.0f : fade > 1.0f ? 1.0f : fade;
        const float t = vm <= 150.0f ? 0.0f : vm >= 250.0f ? 1.0f : (vm - 150.0f) / 100.0f;
        hlk = 1.0f - f * (t * t * (3.0f - 2.0f * t));
    }
    float vs[3], dvs[3], d[3];
    for (uint32_t ch = 0; ch < 3; ch++)
    {
        float dv;
        if (cell > 1.0f)
        {
            const float a = wf_even_at_cpu(t, ix, iy, ch, seed), b = wf_even_at_cpu(t, ix + 1, iy, ch, seed);
            const float e = wf_even_at_cpu(t, ix, iy + 1, ch, seed), g = wf_even_at_cpu(t, ix + 1, iy + 1, ch, seed);
            const float top = a + (b - a) * fx, bot = e + (g - e) * fx;
            dv = top + (bot - top) * fy;
        }
        else
            dv = wf_even_at_cpu(t, x, y, ch, seed);
        dv *= amt / 256.0f;
        if (word & WF_GHL_BIT)
            dv *= hlk;
        const float v = wf_to_code(L[ch]);
        vs[ch] = v < 254.75f ? v : 254.75f, dvs[ch] = dv;
    }
    wf_grain_delta_cpu(vs, dvs, d);
    for (uint32_t ch = 0; ch < 3; ch++)
        out[ch] = L[ch] + d[ch];
}
/* wp: labtile's period in cells (the cells modulo it: the template, f4_grain.comp), 0 none (per pixel) */
static inline float wf_lab_u_cpu(int cx, int cy, uint32_t s, int wp = 0)
{
    if (wp > 0)
        cx = (cx + 4 * wp) % wp, cy = (cy + 4 * wp) % wp;
    return (float)(wf_hmix((uint32_t)cx * 0x9E3779B1u ^ wf_hmix((uint32_t)cy + s)) & 0xFFFFFFu) / 8388608.0f - 1.0f;
}
/* film-lab's lattice noise: a uniform value in [-1, 1) per whole cell, bilinear in between over the weights' root sum
 * of squares (per axis: the variance kept) */
static inline float wf_lab_lattice_cpu(float qx, float qy, uint32_t s, int wp = 0)
{
    const float cx = floorf(qx), cy = floorf(qy), fx = qx - cx, fy = qy - cy;
    const float nx = 1.0f / sqrtf((1.0f - fx) * (1.0f - fx) + fx * fx), ny = 1.0f / sqrtf((1.0f - fy) * (1.0f - fy) + fy * fy);
    const float w0x = (1.0f - fx) * nx, w1x = fx * nx, w0y = (1.0f - fy) * ny, w1y = fy * ny;
    const int ix = (int)cx, iy = (int)cy;
    return w0y * (w0x * wf_lab_u_cpu(ix, iy, s, wp) + w1x * wf_lab_u_cpu(ix + 1, iy, s, wp)) +
           w1y * (w0x * wf_lab_u_cpu(ix, iy + 1, s, wp) + w1x * wf_lab_u_cpu(ix + 1, iy + 1, s, wp));
}
static inline uint32_t wf_lab_seed(uint32_t frame)
{
    return wf_hmix(frame * 0x9E3779B1u + 0x7F4A7C15u);
}
/* Lab on one pixel's light L at (x, y) (film.rs composite K_GRAIN 3): the lattice noise of g.cell px, R G B on shifted
 * lattices, the clump blur, a new draw each frame; chroma, then the zones by the pixel's display luma, in codes */
/* labtile: the noise alone (wf_grain.glsl wf_lab_noise), the three layers after the chroma mix; wp as wf_lab_u_cpu's */
static inline void wf_lab_noise_cpu(const wf_glab &g, int x, int y, uint32_t frame, int wp, float m[3])
{
    const uint32_t fs = wf_lab_seed(frame);
    const int r = (int)((g.nt & WF_GLAB_NT) < 3u ? (g.nt & WF_GLAB_NT) : 3u);
    double n[3] = {0.0, 0.0, 0.0};
    const float q0x = ((float)x + 0.5f) / g.cell, q0y = ((float)y + 0.5f) / g.cell;
    for (int ky = -r; ky <= r; ky++)
        for (int kx = -r; kx <= r; kx++)
        {
            const float w = g.taps[ky < 0 ? -ky : ky] * g.taps[kx < 0 ? -kx : kx];
            const float qx = q0x - (float)kx / g.cell, qy = q0y - (float)ky / g.cell;
            n[0] += w * wf_lab_lattice_cpu(qx, qy, fs, wp);
            n[1] += w * wf_lab_lattice_cpu(qx - 0.87f, qy - 0.71f, fs + 0x632BE5ABu, wp);
            n[2] += w * wf_lab_lattice_cpu(qx - 0.37f, qy - 0.81f, fs + 0x85157AF5u, wp);
        }
    const float zw = (float)(g.zones >> 24 & 255u) / 100.0f;
    const float mono = (float)((n[0] + n[1] + n[2]) / 3.0);
    for (int a = 0; a < 3; a++)
        m[a] = mono + ((float)n[a] - mono) * zw;
}
/* m: labtile's template texel of this pixel (the baked noise) in place of the lattice's own, or null */
static inline void wf_grain_lab_cpu(uint32_t word, const wf_glab &g, const float L[3], int x, int y, uint32_t frame,
                                    float out[3], const float *tile = nullptr)
{
    const float zx = (float)(g.zones & 255u) / 100.0f, zy = (float)(g.zones >> 8 & 255u) / 100.0f,
                zz = (float)(g.zones >> 16 & 255u) / 100.0f;
    float m[3];
    if (tile)
        m[0] = tile[0], m[1] = tile[1], m[2] = tile[2];
    else
        wf_lab_noise_cpu(g, x, y, frame, 0, m);
    float v[3];
    for (int a = 0; a < 3; a++)
    {
        const float c = wf_to_code(L[a]);
        v[a] = c < 254.75f ? c : 254.75f;
    }
    const float lm = (v[0] * 0.299f + v[1] * 0.587f + v[2] * 0.114f) / 255.0f;
    const float z = (1.0f - wf_gsmooth(0.0f, 0.35f, lm)) * zx +
                    wf_gsmooth(0.12f, 0.45f, lm) * (1.0f - wf_gsmooth(0.55f, 0.88f, lm)) * zy +
                    wf_gsmooth(0.62f, 1.0f, lm) * zz;
    const float y601 = m[0] * 0.299f + m[1] * 0.587f + m[2] * 0.114f;
    float dv[3], d[3];
    for (int a = 0; a < 3; a++)
        dv[a] = ((word & 16u) ? y601 : m[a]) * (g.amount * z);
    wf_grain_delta_cpu(v, dv, d);
    for (int a = 0; a < 3; a++)
        out[a] = L[a] + d[a];
}
