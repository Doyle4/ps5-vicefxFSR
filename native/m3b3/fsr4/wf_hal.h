/* wf_hal.h - WindyFilm step 5b: halation and bloom, the PC module's (film.rs plan(): Halation Wide / Tight, Bloom
 * Low / Normal / Strong; film_dof.full.hlsl prefilter / downsample / blur and the composite's HALMODE 1), on the PS5.
 *
 * The PC: the drive (light x k over the knee 0.36, at most 32) at half size, halved down to 1/64; each of WindyFilm's
 * seven bases (BASE_SIGMA px of a 5184 px frame at 35 mm, x the width / 5184, / the gauge) a separable Gaussian at the
 * level where its sigma is at most 6 texels, its 3x3 colour weights (the stock's profile x the crosstalk, + the bloom)
 * on the second pass; the composite adds their sum (its luma capped at 2) to the light before the film colour.
 *
 * The PS5 (FSR4's reservation has ~14 MiB left at a 4K output): the drive at a quarter of the output, the levels 1/4
 * to 1/64 and two Q0-size temporaries in one storage buffer, a texel packed as R11G11B10 floats (4 bytes: 6.6 MiB at
 * 4K); a base runs at the level where its sigma is at most 3 texels (two bases a level at the most: a third goes a
 * level down), a base under 0.75 texels of the 1/4 level is the drive itself; the levels are summed coarse to fine
 * (each level's second pass adds the coarser one, bilinear) into level 0, in place of its drive, and the composite
 * (f4_rcas.comp) reads that one level bilinear. Up to 15 dispatches (f4_hal.comp), each with its own 256-byte UBO slice.
 *
 * Step 5c, the anamorphic streak (film.rs Streak: Short / Normal / Long, its strength and colour; film_dof.full.hlsl
 * streak_src / streak_down / streak_up): the PC's light over 4.0 at (W/4, H/2), each level half as wide (4 to 6
 * levels), summed back up with a horizontal Gaussian (sigma 2 texels) x the level's weight, tinted at the last. Here
 * at (W/4, H/4), in the halation's two temporaries (free once its passes ran): level 0 in A, the others side by side
 * in B - no room of its own. The sum is written in place, a row a workgroup (the row in shared memory first); the
 * composite adds level 0 (bilinear) to the light after the halo. Up to 12 more dispatches.
 *
 * The flare (the PC's Streak value 4, "Lens flare, UDS style"; ps5-fsr4-lite flare-1217/THIET-KE-FLARE-1217.md): the
 * streak's source goes to temp B, one more pass (mode 10) writes it + four mirrored copies of it (each light again at
 * its place from the middle x (fx, fy), x z) into temp A, and the streak runs on from there with 6 levels at 1.45: each
 * copy gets its own streak. No rays yet. 13 dispatches, no new room; the composite reads temp A as for a streak.
 *
 * Step 5e (Fable's FABLE-WINDYFILM-LABFX-1217.md), Halation = Lab and Bloom = Lab (film.rs: WindyFilm labfx, film-lab's
 * presets LAB_HP / LAB_BP per gauge; its composite's HALMODE >= 4, after the film colour, on display codes): in the same
 * buffer, no new room. The bloom's drive (display codes of the light over the knee) at level 0, halved down, its four
 * Gaussians (three-box sigmas) summed coarse to fine into level 1 (1/8 of the output) x its weights x the amount; then
 * the halation's layer (the bloomed light's red-weighted codes over a stops mask, ^ curve) into level 0, its 1/8 level
 * in temp B, its far Gaussian below, its near one at level 0, coloured (1, kg, kb), summed into level 0. The streak
 * then runs in A and B as before. The composite (wf_hal.glsl wf_lab) reads level 1 and level 0 after the film.
 *
 * Halation Wrap (the PC's Halation 3, film.rs HALMODE 3; ps5-fsr4-lite cfg-1217/THIET-KE-LENSFX-1217.md 7): mode 13
 * writes the highlight mask (wrap_a of each pixel's mean display code, the mean of 4 x 4) at level 0, halved once into
 * level 1 when its blur is wider than 6 texels there; one Gaussian (the PC's from its cells and gauge, edges held) in
 * place through temp A. The composite (wf_hal.glsl wf_wrap, after the film colour and Lab) lifts the codes of pixels
 * next to a highlight, not on it, in green-grey. 3 or 4 dispatches, no new room.
 *
 * Host-tested (tests/run_wf_hal_test.sh): the passes on lavapipe against wf_hal_cpu below. */
#pragma once
#include <math.h>
#include <stdint.h>
#include <string.h>
#include "wf_k.h"
#include "wf_grain.h" /* 5e: the display model (wf_to_code, wf_from_code, wf_gdelta) and film-lab's boxes */

#define WF_HLEVELS 5u   /* 1/4, 1/8, 1/16, 1/32, 1/64 of the output */
#define WF_HMAXPASS 51u /* the prefilter, 4 halvings, 2 passes a level (15); the streak's source, 5 halvings, 6 sums;
                         * 5e: Lab's bloom 13 + halo 12 + the streak 12 = 37; the flare 13: 13 + 12 + 13 = 38;
                         * FILM3: + the mist's 11 at 4K = 49 (pcint: the flare and the mist together);
                         * fx3: + the streak grid's 2 = 51 (int-1218: all of them together, the mist still last);
                         * Wrap: its 4 in place of the halation and bloom's 25 at most - never more */
#define WF_HPSTRIDE 256u /* a pass's UBO slice (std140 208 bytes used; the UBO offset alignment) */
#define WF_HMAXR 18      /* a blur's radius at the most (texels): sigma <= 4 (5e: Lab's at level 4 <= 6) */
#define WF_HKNEE 0.36f   /* film.rs: the knee in display light (grey 0.18) */
#define WF_HCAP 32.0f
#define WF_HHALCAP 2.0f  /* the composite's cap on the sum's luma (0.30 0.59 0.11) */
#define WF_HMAXW 3840u   /* the room is made for a 4K output */
#define WF_HMAXH 2160u
#define WF_SLEVELS 6u    /* the streak's levels at the most (film.rs STREAK_LEVELS) */
#define WF_STHR 4.0f     /* the light it starts from (film.rs STREAK_THRESHOLD: 18 % grey x 22) */
#define WF_SROWMAX 960u  /* its level 0's width at the most (W / 4 of 3840): f4_hal.comp's shared row */
static const float WF_SG[3] = {1.25f, 1.45f, 1.65f}; /* the level weights' growth: Short, Normal, Long */
#define WF_SG_FLARE 1.45f /* the flare's (ADD-1 2): 6 levels as Long's count */
/* the flare's four copies (ADD-1 section 2; PRIVATE numbers, the private build only - a public cut drops the value):
 * a light at v from the picture's middle shows again at v x (fx, fy), x z. Each copy is 21 bilinear taps (7 down x 3
 * across); the taps' weights add to WF_FLARE_WS = (1 + 2 x 0.7) x sum_j exp(-0.195 j^2), j -3..3 */
static const float WF_FLARE[4][3] = {{-0.40f, -0.40f, 0.13f}, {-0.356f, -0.87f, 0.26f}, {0.22f, 0.20f, 0.60f},
                                     {-0.60f, -0.60f, 0.19f}};
#define WF_FLARE_WS 9.3799f
#define WF_NSSTR 6
/* StreakStrength x 100 (1 = ours): the PC's six (settings_tab_rows.rs), 0.25 .. 3; the file holds the index (an old 3 /
 * 4, 200 / 400 %, reads as 1.5 / 2) */
static const int WF_SSTR_PCT[WF_NSSTR] = {25, 50, 100, 150, 200, 300};
#define WF_SSTR_DEF 2
/* FILM3 (THIET-KE-FILM3-1217.md 2): the halation's strength, film.rs Knob::HalationStrength, the PC's row 0.25 .. 3 (1 =
 * ours) x 100. Held in the setting word's bits 16..18 as the index XOR WF_HSTR_DEF, so 0 there is strength 1 (every
 * word built before the row means what it meant) */
#define WF_NHSTR 7
static const int WF_HSTR_PCT[WF_NHSTR] = {25, 50, 75, 100, 150, 200, 300};
#define WF_HSTR_DEF 3
/* FILM3 (THIET-KE-FILM3-1217.md 3): the mist filter, film.rs Knob::Mist 0..8 - 0 OFF, 1..4 White 1/8 1/4 1/2 1, 5..8
 * Black the same; its amount K, the three Gaussians' mix (White, Black) and sigmas (full-size pixels at 5184 wide) */
#define WF_NMIST 9
static const float WF_MIST_K[4] = {0.08f, 0.15f, 0.28f, 0.45f};
static const float WF_MIST_MIX[2][3] = {{0.25f, 0.35f, 0.40f}, {0.55f, 0.35f, 0.10f}};
static const float WF_MIST_SIGMA[3] = {32.0f, 128.0f, 484.0f};
#define WF_MIST_CAP 16.0f /* the source's light at the most (film.rs mist_src) */
/* Black's weight of light L (film.rs: ln = luma / 1.8996, ln^2 / (ln^2 + 0.0144)); White's is 1 */
static inline float wf_mist_w(const float L[3])
{
    const float ln = (0.30f * L[0] + 0.59f * L[1] + 0.11f * L[2]) / 1.8996f;
    return ln * ln / (ln * ln + 0.0144f);
}
/* the mist pick a setting word holds (0 OFF) */
static inline int wf_mist_of(uint32_t hword)
{
    const uint32_t m = hword >> 12 & 15u;
    return m < (uint32_t)WF_NMIST ? (int)m : 0;
}
static inline float wf_mist_k(int m)
{
    return m > 0 && m < WF_NMIST ? WF_MIST_K[(m - 1) & 3] : 0.0f;
}
/* softlens (THIET-KE-SOFTLENS-1218.md 2): lens softness, film.rs K_SOFT - "a White mist with one Gaussian": the mist's
 * source (mode 9, 1/8) and one Gaussian of sigma 0.005 x W at level 1, in the mist's room; never with a mist. The 1/8
 * pyramid's own blur (box + bilinear read, 16 px^2) over the PC's (its 1/4 level, 4 px^2) is taken off the sigma */
#define WF_SOFT_SIGMA 0.005f /* x the output width (film.rs: Blur {from: Mist, sigma: 0.005 * width}) */
#define WF_SOFT_VAR 12.0f    /* px^2 */
static inline float wf_soft_sl(uint32_t W) /* the Gaussian's sigma in level 1's texels (1/8) */
{
    const float sig = WF_SOFT_SIGMA * (float)W, v = sig * sig - WF_SOFT_VAR;
    const float sl = (v > 0.0f ? sqrtf(v) : 0.0f) / 8.0f;
    return sl < 0.3f ? 0.3f : sl > 3.0f ? 3.0f : sl;
}
/* the streak's tint at luma 1 (film.rs streak_tint): 0 blue (coated anamorphic glass), 1 the light's own (none),
 * 2 amber */
static inline bool wf_stint(int c, float t[3])
{
    if (c != 0 && c != 2)
        return false;
    const float b[3] = {c == 0 ? 0.35f : 1.0f, c == 0 ? 0.60f : 0.62f, c == 0 ? 1.0f : 0.30f};
    const float l = b[0] * 0.30f + b[1] * 0.59f + b[2] * 0.11f;
    t[0] = b[0] / l, t[1] = b[1] / l, t[2] = b[2] / l;
    return true;
}

/* ---- film.rs's tables (yh_weights.h): sigma in px of a 5184 px wide frame at 35 mm; per layer R, G, B the
 * fraction of the drive's energy per basis ---- */
static const float WF_HBASE_SIGMA[7] = {4.0f, 6.9f, 15.5f, 31.7f, 63.9f, 128.0f, 256.0f};
typedef float wf_hprofile[3][7];
static const wf_hprofile WF_HP_NEG = {{0.0f, 0.020249f, 0.011749f, 0.001963f, 0.001038f, 0.0f, 0.0f},
                                      {0.001722f, 0.006515f, 0.000834f, 0.001429f, 0.0f, 0.0f, 0.0f},
                                      {0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f}};
static const wf_hprofile WF_HP_C800T = {{0.0f, 0.015444f, 0.082224f, 0.030978f, 0.081537f, 0.000179f, 0.009638f},
                                        {0.0f, 0.010775f, 0.017781f, 0.012784f, 0.012685f, 0.000975f, 0.0f},
                                        {0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f}};
static const wf_hprofile WF_HP_SLIDE = {{0.0021f, 0.007977f, 0.000377f, 0.001546f, 0.0f, 0.0f, 0.0f},
                                        {0.002091f, 0.001034f, 0.000421f, 0.000054f, 0.0f, 0.0f, 0.0f},
                                        {0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f}};
static const wf_hprofile WF_HP_BW = {{0.000976f, 0.013025f, 0.003097f, 0.002902f, 0.0f, 0.0f, 0.0f},
                                     {0.000976f, 0.013025f, 0.003097f, 0.002902f, 0.0f, 0.0f, 0.0f},
                                     {0.000976f, 0.013025f, 0.003097f, 0.002902f, 0.0f, 0.0f, 0.0f}};
static const wf_hprofile WF_HP_SPK_S = {{0.0f, 0.004959f, 0.010041f, 0.0f, 0.0f, 0.0f, 0.0f},
                                        {0.0f, 0.001653f, 0.003347f, 0.0f, 0.0f, 0.0f, 0.0f},
                                        {0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f}};
static const wf_hprofile WF_HP_SPK_N = {{0.000207f, 0.203992f, 0.095801f, 0.0f, 0.0f, 0.0f, 0.0f},
                                        {0.000069f, 0.067997f, 0.031934f, 0.0f, 0.0f, 0.0f, 0.0f},
                                        {0.00001f, 0.0102f, 0.00479f, 0.0f, 0.0f, 0.0f, 0.0f}};
static const wf_hprofile WF_HP_SPK_BW = {{0.0f, 0.004959f, 0.010041f, 0.0f, 0.0f, 0.0f, 0.0f},
                                         {0.0f, 0.004959f, 0.010041f, 0.0f, 0.0f, 0.0f, 0.0f},
                                         {0.0f, 0.004959f, 0.010041f, 0.0f, 0.0f, 0.0f, 0.0f}};
static const float WF_HBLOOM_W[7] = {0.0f, 0.044156f, 0.201819f, 0.324679f, 0.163993f, 0.193697f, 0.071657f};
static const float WF_HXT_COLOUR[3][3] = {{0.90f, 0.10f, 0.0f}, {0.05f, 0.95f, 0.0f}, {0.0f, 0.0f, 1.0f}};
static const float WF_HXT_BW[3][3] = {{0.30f, 0.59f, 0.11f}, {0.30f, 0.59f, 0.11f}, {0.30f, 0.59f, 0.11f}};
static const float WF_HXT_ID[3][3] = {{1.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f}, {0.0f, 0.0f, 1.0f}};
/* the gauge's scale of the sigmas: 8 mm runs as 16 mm (WF_GAUGE_CLASSIC), 35 mm 1 */
static const float WF_HGAUGE_G[4] = {0.5f, 0.5f, 1.0f, 1.85f};
static const float WF_HBLOOM_BETA[4] = {0.0f, 1.0f, 2.0f, 3.5f};

/* ---- 5e: film-lab's presets (film.rs LAB_HP / LAB_BP, labfx yl_lab.c), one per gauge (0 8 mm .. 3 65 mm); read on
 * the CPU only (the passes get numbers in their UBO slices) ----
 * halation (percent): core, mask ramp ends, near spread, far spread, warmth, curve, blue cut, mix, width */
static const float WF_LAB_HP[4][10] = {{80.0f, 15.0f, 80.0f, 25.0f, 45.0f, 50.0f, 70.0f, 100.0f, 80.0f, 50.0f},
                                       {80.0f, 15.0f, 80.0f, 20.0f, 35.0f, 50.0f, 70.0f, 0.0f, 80.0f, 50.0f},
                                       {80.0f, 15.0f, 80.0f, 15.0f, 25.0f, 50.0f, 70.0f, 100.0f, 70.0f, 50.0f},
                                       {80.0f, 15.0f, 80.0f, 10.0f, 20.0f, 50.0f, 70.0f, 100.0f, 70.0f, 50.0f}};
/* bloom: start, gain (EV x 10), spread, decay per level, levels, edge mask, edge reach, amount, chroma, span, ease */
static const float WF_LAB_BP[4][11] = {{80.0f, 8.0f, 100.0f, 40.0f, 4.0f, 15.0f, 50.0f, 45.0f, 100.0f, 100.0f, 20.0f},
                                       {80.0f, 0.0f, 80.0f, 20.0f, 4.0f, 20.0f, 55.0f, 55.0f, 100.0f, 100.0f, 20.0f},
                                       {80.0f, 0.0f, 50.0f, 30.0f, 4.0f, 20.0f, 60.0f, 50.0f, 100.0f, 100.0f, 20.0f},
                                       {80.0f, -2.0f, 35.0f, 20.0f, 4.0f, 25.0f, 70.0f, 40.0f, 100.0f, 100.0f, 20.0f}};
/* a source in scene light: from the develop's white (633 steps of 1/256 stop over grey) to a normal exposure's clip
 * (845); the bloom's knee from halfway (film.rs LAB_SRC0 / LAB_SRC1) */
#define WF_LAB_SRC0 633.0f
#define WF_LAB_SRC1 845.0f
static inline float wf_lab_knee(void)
{
    return 0.18f * exp2f(floorf((WF_LAB_SRC0 + WF_LAB_SRC1) / 2.0f) / 256.0f);
}
/* the Gaussian film-lab's three boxes for s px make: its sigma (px; film.rs lab_gvar's root) */
static inline float wf_lab_gsigma(float s)
{
    int w[3];
    wf_lab_boxes(s, w);
    return sqrtf((float)(w[0] * w[0] - 1 + w[1] * w[1] - 1 + w[2] * w[2] - 1) / 12.0f);
}
/* the bloom of a gauge at H output rows: its four blurs' sigmas (full-size px, three-box) and weights (x 2^gain, the
 * amount not in them), the amount and the ease */
struct wf_lab_bloom_set
{
    int n;
    float sig[6], w[6], amount, ease;
};
static inline wf_lab_bloom_set wf_lab_bloom_at(int gauge, uint32_t H)
{
    const float *bp = WF_LAB_BP[gauge & 3];
    const float scale = (float)H / 1080.0f, base = (0.5f + bp[2] / 100.0f * 19.5f) * scale * bp[9] / 100.0f;
    wf_lab_bloom_set b = {};
    b.n = bp[4] < 1.0f ? 1 : bp[4] > 6.0f ? 6 : (int)bp[4];
    float ws = 0.0f;
    for (int i = 0; i < b.n; i++)
        ws += powf(bp[3] / 100.0f, (float)i);
    const float gain = exp2f(bp[1] / 10.0f);
    for (int i = 0; i < b.n; i++)
    {
        const float sg = base * exp2f((float)i) * 1.12f;
        b.w[i] = powf(bp[3] / 100.0f, (float)i) / ws * gain;
        b.sig[i] = wf_lab_gsigma(sg > 0.3f ? sg : 0.3f);
    }
    b.amount = bp[7] / 100.0f * 1.6f, b.ease = bp[10] / 100.0f * 0.35f;
    return b;
}
/* the halation of a gauge at H output rows: near / far sigmas (full-size px, three-box), their weights x the mix, the
 * halo's colour (1, kg, kb), the mask's ends (stops over grey) and its curve */
struct wf_lab_halo_set
{
    float sn, sf, lw, gw, kg, kb, lo, hi, curve;
};
static inline wf_lab_halo_set wf_lab_halo_at(int gauge, uint32_t H, float strength = 1.0f)
{
    const float *hp = WF_LAB_HP[gauge & 3];
    const float scale = (float)H / 1080.0f, sm = 0.5f + hp[9] / 100.0f * 1.5f;
    const float sl = (1.0f + hp[3] / 100.0f * 10.0f) * scale * sm, sg = (6.0f + hp[4] / 100.0f * 90.0f) * scale * sm;
    float lw = hp[3] / 100.0f, gw = hp[4] / 100.0f;
    if (lw + gw < 1e-4f)
        lw = 1.0f, gw = 0.0f;
    const float mix = hp[8] / 100.0f * strength, warm = hp[5] / 100.0f; /* film.rs: x HalationStrength (FILM3) */
    wf_lab_halo_set h;
    h.sn = wf_lab_gsigma(sl > 0.3f ? sl : 0.3f), h.sf = wf_lab_gsigma(sg > 0.3f ? sg : 0.3f);
    h.lw = lw / (lw + gw) * mix, h.gw = gw / (lw + gw) * mix;
    h.kg = 0.10f + (0.48f - 0.10f) * warm, h.kb = (0.03f + (0.10f - 0.03f) * warm) * (1.0f - hp[7] / 100.0f * 0.85f);
    h.lo = WF_LAB_SRC0 / 256.0f, h.hi = WF_LAB_SRC1 / 256.0f;
    h.curve = hp[6] / 100.0f > 0.05f ? hp[6] / 100.0f : 0.05f;
    return h;
}

/* the setting word (the worker's rows -> the build): hal is the Halation row's value in the PC's numbers (0 OFF, 1 Wide,
 * 2 Tight, 3 Wrap, 4 Lab; LENSFX 7.3): bits 0..1 the halation (0 OFF, 1 Wide, 2 Tight; 5e: 3 Lab), bit 20 Wrap (bits
 * 0..1 0), 2..3 the bloom (0 OFF, 1 Low, 2 Normal, 3 Strong; 5e: the row's 4, Lab, is bit 11); step 5c: 4..5 the streak
 * (0 OFF, 1 Short, 2 Normal, 3 Long), and only with it 6..7 its colour (0 blue, 1 own, 2 amber), 8..10 its strength
 * (WF_SSTR_PCT). The PC's rules in its order (film.rs WF_HALO_RUN / WF_BLOOM_RUN): Halation Lab turns Bloom Low /
 * Normal / Strong off, Bloom Lab turns Halation Wide / Tight and Wrap off, then Wrap turns the bloom off. FILM3: 16..18
 * the halation's strength (index in WF_HSTR_PCT XOR WF_HSTR_DEF), only with a halation in the word (Wrap's too: its
 * K_WRAP); 12..15 the mist 0..8 (with or without the rest); 19 the flare. 0: nothing runs */
static inline uint32_t wf_hword(int hal, int bloom, int streak = 0, int scol = 0, int sstr = WF_SSTR_DEF,
                                int hstr = WF_HSTR_DEF, int mist = 0)
/* the flare (streak 4): bits 4..5 = 3 and bit 19 (as Bloom Lab's bit 11) */
{
    const uint32_t mi = (uint32_t)(mist < 0 ? 0 : mist >= WF_NMIST ? WF_NMIST - 1 : mist) << 12;
    const int hv = hal < 0 ? 0 : hal > 4 ? 4 : hal;
    uint32_t h = hv == 4 ? 3u : hv == 3 ? 0u : (uint32_t)hv, b = (uint32_t)(bloom < 0 ? 0 : bloom > 4 ? 4 : bloom);
    const uint32_t lb = b == 4u ? 1u : 0u;
    uint32_t wr = hv == 3 && !lb ? 1u : 0u;
    if (lb || h == 3u || wr)
    {
        b = 0u;
        h = h == 3u ? 3u : lb ? 0u : h;
    }
    const uint32_t hs =
        h != 0u || wr ? ((uint32_t)(hstr < 0 ? 0 : hstr >= WF_NHSTR ? WF_NHSTR - 1 : hstr) ^ (uint32_t)WF_HSTR_DEF) << 16 : 0u;
    const uint32_t sk = (uint32_t)(streak < 0 ? 0 : streak > 4 ? 4 : streak), st = sk > 3u ? 3u : sk;
    const uint32_t fl = sk == 4u ? 1u << 19 : 0u;
    wr <<= 20;
    if (st == 0u)
        return h | b << 2 | lb << 11 | hs | mi | wr;
    const uint32_t c = (uint32_t)(scol < 0 ? 0 : scol > 2 ? 2 : scol);
    const uint32_t g = (uint32_t)(sstr < 0 ? 0 : sstr >= WF_NSSTR ? WF_NSSTR - 1 : sstr);
    return h | b << 2 | st << 4 | c << 6 | g << 8 | lb << 11 | hs | mi | fl | wr;
}
/* the halation's strength a setting word holds (1 with none) */
static inline int wf_hstr_idx(uint32_t hword)
{
    const uint32_t i = (hword >> 16 & 7u) ^ (uint32_t)WF_HSTR_DEF;
    return i < (uint32_t)WF_NHSTR ? (int)i : WF_HSTR_DEF;
}
static inline float wf_hstr_of(uint32_t hword)
{
    return (float)WF_HSTR_PCT[wf_hstr_idx(hword)] / 100.0f;
}
/* the Halation row's value a word holds (the PC's numbers): 0 OFF, 1 Wide, 2 Tight, 3 Wrap, 4 Lab */
static inline int wf_hhal_of(uint32_t hword)
{
    return (hword >> 20 & 1u) ? 3 : (hword & 3u) == 3u ? 4 : (int)(hword & 3u);
}
/* the Streak row's value a word holds: 0 OFF, 1..3, 4 the flare */
static inline int wf_hstreak_of(uint32_t hword)
{
    return (hword >> 4 & 3u) == 0u ? 0 : (hword >> 19 & 1u) ? 4 : (int)(hword >> 4 & 3u);
}

/* the seven bases' 3x3 weights, m[b][row * 3 + col] (film.rs plan: h = min(gain x HalationStrength, 4) x hs, x profile x
 * crosstalk + the bloom on the diagonal, not scaled by the strength); false: nothing to add */
static inline bool wf_hbases(int hal, int bloom, int stock, float m[7][9], float strength = 1.0f)
{
    const wf_hprofile *prof = &WF_HP_NEG;
    const float(*xt)[3] = WF_HXT_ID;
    float gain = 0.0f, hs = 0.0f;
    stock &= 3;
    if (hal == 1)
    {
        prof = stock == 0 ? &WF_HP_NEG : stock == 1 ? &WF_HP_C800T : stock == 2 ? &WF_HP_SLIDE : &WF_HP_BW;
        gain = stock == 0 ? 3.0f : stock == 1 ? 1.5f : stock == 2 ? 4.0f : 2.5f;
        xt = stock == 3 ? WF_HXT_BW : WF_HXT_COLOUR;
        hs = 0.75f;
    }
    else if (hal == 2)
    {
        prof = stock == 1 ? &WF_HP_SPK_N : stock == 3 ? &WF_HP_SPK_BW : &WF_HP_SPK_S;
        gain = 1.0f;
        xt = stock == 3 ? WF_HXT_BW : WF_HXT_ID;
        hs = 1.0f;
    }
    const float gs = gain * strength, h = (gs < 4.0f ? gs : 4.0f) * hs;
    const float beta = WF_HBLOOM_BETA[bloom < 0 ? 0 : bloom > 3 ? 3 : bloom];
    bool any = false;
    for (int b = 0; b < 7; b++)
        for (int c = 0; c < 3; c++)
            for (int j = 0; j < 3; j++)
            {
                const float v = h * (*prof)[c][b] * xt[c][j] + (c == j ? beta * 0.06f * WF_HBLOOM_W[b] : 0.0f);
                m[b][c * 3 + j] = v;
                any = any || v != 0.0f;
            }
    return any;
}

/* the levels' sizes and their offsets (uints) in the buffer: level l is ceil(W / 4 / 2^l) x ceil(H / 4 / 2^l) */
struct wf_hlayout
{
    uint32_t w[WF_HLEVELS], h[WF_HLEVELS], off[WF_HLEVELS];
    uint32_t ta, tb, words;
};
static inline wf_hlayout wf_hlayout_at(uint32_t W, uint32_t H)
{
    wf_hlayout L = {};
    uint32_t w = (W + 3u) / 4u, h = (H + 3u) / 4u, o = 0u;
    for (uint32_t l = 0; l < WF_HLEVELS; l++)
    {
        L.w[l] = w ? w : 1u, L.h[l] = h ? h : 1u, L.off[l] = o;
        o += L.w[l] * L.h[l];
        w = (w + 1u) / 2u, h = (h + 1u) / 2u;
    }
    L.ta = o, L.tb = o + L.w[0] * L.h[0], L.words = o + 2u * L.w[0] * L.h[0];
    return L;
}
/* FILM3: the mist's room, in temp B (free once the halation, Lab and the streak have run): its levels 1..4 (the
 * halation's sizes) one after the other from L.tb, then two temporaries of level 1's size; its sum ends in level 1 */
struct wf_mlayout
{
    uint32_t off[WF_HLEVELS], t0, t1, end;
};
static inline wf_mlayout wf_mlayout_at(const wf_hlayout &L)
{
    wf_mlayout M = {};
    uint32_t o = L.tb;
    for (uint32_t l = 1; l < WF_HLEVELS; l++)
        M.off[l] = o, o += L.w[l] * L.h[l];
    M.t0 = o, M.t1 = o + L.w[1] * L.h[1], M.end = M.t1 + L.w[1] * L.h[1];
    return M;
}
static inline uint32_t wf_hbytes_max(void)
{
    return wf_hlayout_at(WF_HMAXW, WF_HMAXH).words * 4u;
}
/* fx3 (Fable's FABLE-FLARE-1217.md 2.1): the streak's energy steadied on a grid of nodes, one per 8 x 8 texels of its
 * source, 3 floats a node (B, E, a), kept in the halation's buffer past the levels at the most (wf_fe_off); the
 * buffer is made WF_FE_BYTES larger. fx3: 0 off (fx2's passes), 1 measure (mode 11 only), 2 on (11 and 12) */
#define WF_FT 8u
#define WF_FE_STRIDE 3u
#define WF_FE_MAXN ((((WF_HMAXW + 3u) / 4u + 7u) / 8u) * (((WF_HMAXH + 3u) / 4u + 7u) / 8u))
#define WF_FE_WORDS (WF_FE_MAXN * WF_FE_STRIDE)
#define WF_FE_BYTES (WF_FE_WORDS * 4u)
#define WF_FE_A0 0.25f   /* the mean's rate: about 3.5 frames (the TAA's step and lag 1 on the ring) */
#define WF_FE_MLO 0.20f  /* |E - B| / (E + B): 0.2 = a ratio 1.5, steadied in full; */
#define WF_FE_MHI 0.50f  /* 0.5 = a ratio 3, released (a = 1, g = 1) */
#define WF_FE_GMIN 0.60f /* the gain's clamp (safety only) */
#define WF_FE_GMAX 1.67f
#define WF_FE_EPS 0.02f
static inline uint32_t wf_fe_off(void)
{
    return wf_hbytes_max() / 4u;
}

/* one pass's UBO (f4_hal.comp's P, std140): 13 vec4 */
struct wf_hpass
{
    uint32_t mode, dw, dh, dst;  /* 0 prefilter, 1 halve, 2 across, 3 down (+ weights, + the coarser level); 5c: 4 the
                                  * streak's source, 5 its halving, 6 its sum (in place, a row a group); 5e: 7 Lab's
                                  * bloom drive, 8 Lab's halation layer; FILM3: 9 the mist's source; flare: 10 the
                                  * copies (ma[0..2], ma[4..6], ma[8..10], mb[0..2]: fx, fy, z / WF_FLARE_WS); Wrap: 13 its mask; its size */
    uint32_t sw, sh, src, flags; /* the source's size and offset; flags: 1 temp B, 2 the drive itself (weights mi),
                                  * 4 + the coarser level (5e mode 8: the glow), 8 temp A, 16 the streak's tint
                                  * (ma[0..2]); 5e: 32 the blur holds the edge (clamped reads, film-lab's), 64 B&W;
                                  * FILM3: 128 the mist Black (mode 9) */
    uint32_t ta, tb, up, upwh;   /* the temporaries; the coarser level's offset, its size (w | h << 16); flareskip, mode
                                  * 10: fx3's grid, its offset and size in nodes (0: none, no copy skipped) */
    float sa, sb, k, knee;       /* the two blurs' sigmas in this level's texels; the film's k; the knee (5c: the
                                  * level's weight, the gain at level 0; k; the threshold). k is UBO byte 116's film_k
                                  * (wf_k.h: > 0 fixed, 0 auto, < 0 auto capped): f4_hal.comp resolves it with the
                                  * block's exposure, as f4_rcas.comp does */
    float ma[12], mb[12], mi[12]; /* 3 rows (vec4) each */
};
static_assert(sizeof(wf_hpass) == 208, "f4_hal.comp's UBO: 13 vec4");

struct wf_hplan
{
    uint32_t npass;
    wf_hpass p[WF_HMAXPASS];
    wf_hlayout L;
    int top;          /* the coarsest level that runs */
    int lv[7];        /* each base's level (-1: the drive itself at level 0, -2: none) */
    float sig[7];     /* its sigma in its level's texels */
    uint32_t ran;     /* 1: the halation / bloom's passes, 2: the streak's (f4_rcas.comp: the grain word's bits 8, 9);
                       * 5e: 4 Lab's glow in level 1, 8 Lab's halo in level 0 (the grain word's bits 12, 13); 32 the
                       * flare's copies (with 2; the logs and the tests only); FILM3: 16 the mist; 64 Wrap's mask (the
                       * grain word's bit 7); softlens: 128 lens softness's Gaussian in level 1 of temp B (the logs, the
                       * tests and f4_slot.soft) */
    uint32_t sn, sw[WF_SLEVELS], soff[WF_SLEVELS]; /* 5c: the streak's levels, their widths (at L.h[0] rows), offsets */
    int wlv;          /* Wrap: the level its mask is blurred in, 0 or 1 (the grain word's bit 15); -1 not made */
    float wsig;       /* its sigma in output px when asked (wlv -1 with it: over 6 texels at level 1, not made) */
    /* 5e: Lab's bloom blurs' levels and sigmas (level texels), its top level; the halo's near / far levels and sigmas
     * (near -1: the layer itself); the bloom's ease (the composite's: the grain word's bits 16..23 x 1000) */
    int lbn, llv[6], ltop, lnear, lfar;
    float lsig[6], lsn, lsf, lease;
    uint32_t fmode, fe, fgw, fgh; /* fx3: 0 off, 1 measure, 2 on; the grid's offset and size (nodes) */
    /* FILM3: the mist's Gaussians' levels and sigmas (level texels), its top level (ran bit 16) */
    int mn, mlv[3], mtop;
    float msig[3];
    float ssig; /* softlens: lens softness's Gaussian in level 1's texels (ran bit 128; 0 = not made) */
};
/* streakfuse: 1 (the payload) the streak's levels in one pass, mode 14; 0 the passes as before (the tests) */
static int wf_hfuse = 1;
/* a pass's workgroups (f4_hal.comp: 64 threads; 8 x 8 texels, or a row for the streak's sums) */
static inline void wf_hgroups(const wf_hpass &q, uint32_t *gx, uint32_t *gy)
{
    if (q.mode == 6u || q.mode == 14u)
        *gx = 1u, *gy = q.dh;
    else
        *gx = (q.dw + 7u) / 8u, *gy = (q.dh + 7u) / 8u;
}
static inline void wf_hrow(float *dst, const float m[9])
{
    for (int r = 0; r < 3; r++)
        dst[r * 4] = m[r * 3], dst[r * 4 + 1] = m[r * 3 + 1], dst[r * 4 + 2] = m[r * 3 + 2], dst[r * 4 + 3] = 0.0f;
}
/* the halation / bloom's passes (step 5b), from pass *np on */
static inline void wf_hplan_hal(wf_hplan *pl, uint32_t W, uint32_t H, const float m[7][9], int gauge, float k, uint32_t *np)
{
    (void)H;
    const float s = (float)W / 5184.0f, g = WF_HGAUGE_G[gauge & 3];
    int nb[WF_HLEVELS] = {0, 0, 0, 0, 0}, slot[7];
    float mi[9] = {0, 0, 0, 0, 0, 0, 0, 0, 0}, ma[WF_HLEVELS][9] = {}, mb[WF_HLEVELS][9] = {};
    float sa[WF_HLEVELS] = {}, sb[WF_HLEVELS] = {};
    bool ident = false;
    pl->top = 0;
    for (int b = 0; b < 7; b++)
    {
        pl->lv[b] = -2, pl->sig[b] = 0.0f, slot[b] = -1;
        bool z = true;
        for (int i = 0; i < 9; i++)
            z = z && m[b][i] == 0.0f;
        if (z)
            continue;
        const float sf = WF_HBASE_SIGMA[b] * s / g; /* full-size px */
        if (sf / 4.0f < 0.75f)
        {
            for (int i = 0; i < 9; i++)
                mi[i] += m[b][i];
            pl->lv[b] = -1, ident = true;
            continue;
        }
        int l = 0;
        while (l + 1 < (int)WF_HLEVELS && sf / (float)(4u << l) > 3.0f)
            l++;
        while (l + 1 < (int)WF_HLEVELS && nb[l] == 2)
            l++;
        if (nb[l] == 2)
            continue; /* two bases at 1/64 already: none of these settings gets here (the widest is base 6 alone) */
        float sl = sf / (float)(4u << l);
        sl = sl < 0.3f ? 0.3f : sl > 4.0f ? 4.0f : sl;
        float *const dm = nb[l] == 0 ? ma[l] : mb[l];
        for (int i = 0; i < 9; i++)
            dm[i] = m[b][i];
        (nb[l] == 0 ? sa[l] : sb[l]) = sl;
        slot[b] = nb[l]++;
        pl->lv[b] = l, pl->sig[b] = sl;
        pl->top = l > pl->top ? l : pl->top;
    }
    (void)slot;
    if (!ident && nb[0] + nb[1] + nb[2] + nb[3] + nb[4] == 0)
        return;
    const wf_hlayout &L = pl->L;
    uint32_t &n = *np;
    wf_hpass *q = &pl->p[n++];
    q->mode = 0, q->dw = L.w[0], q->dh = L.h[0], q->dst = L.off[0], q->sw = W, q->sh = H, q->k = k, q->knee = WF_HKNEE;
    for (int l = 1; l <= pl->top; l++)
    {
        q = &pl->p[n++];
        q->mode = 1, q->dw = L.w[l], q->dh = L.h[l], q->dst = L.off[l];
        q->sw = L.w[l - 1], q->sh = L.h[l - 1], q->src = L.off[l - 1];
    }
    for (int l = pl->top; l >= 0; l--)
    {
        const uint32_t fl = (nb[l] >= 1 ? 8u : 0u) | (nb[l] == 2 ? 1u : 0u);
        if (nb[l] > 0)
        {
            q = &pl->p[n++];
            q->mode = 2, q->dw = L.w[l], q->dh = L.h[l], q->src = L.off[l], q->sw = L.w[l], q->sh = L.h[l];
            q->ta = L.ta, q->tb = L.tb, q->sa = sa[l], q->sb = sb[l], q->flags = fl;
        }
        q = &pl->p[n++];
        q->mode = 3, q->dw = L.w[l], q->dh = L.h[l], q->dst = L.off[l], q->src = L.off[l], q->sw = L.w[l], q->sh = L.h[l];
        q->ta = L.ta, q->tb = L.tb, q->sa = sa[l], q->sb = sb[l];
        q->flags = fl | (l == 0 && ident ? 2u : 0u) | (l < pl->top ? 4u : 0u);
        if (l < pl->top)
            q->up = L.off[l + 1], q->upwh = L.w[l + 1] | L.h[l + 1] << 16;
        wf_hrow(q->ma, ma[l]);
        wf_hrow(q->mb, mb[l]);
        if (l == 0)
            wf_hrow(q->mi, mi);
    }
    pl->ran |= 1u;
}

/* the streak's passes (step 5c), from pass *np on: in the halation's temporaries, after its passes */
/* flareskip (perf 12-20): the taps' weights from the CPU, not an exp() a tap in the kernel. Mode 6, the streak's sum:
 * exp(-0.125 t^2), t 0..6, in mb[0..6]; mode 10, the flare's copies: exp(-0.195 j^2), j 0..3, in mb[4..7] (row 1) */
static inline void wf_hstreak_taps(wf_hpass *q)
{
    for (int t = 0; t <= 6; t++)
        q->mb[t] = expf(-0.125f * (float)(t * t));
}
static inline void wf_hflare_taps(wf_hpass *q)
{
    for (int j = 0; j <= 3; j++)
        q->mb[4 + j] = expf(-0.195f * (float)(j * j));
}
static inline void wf_hplan_streak(wf_hplan *pl, uint32_t W, uint32_t H, uint32_t hword, float k, uint32_t *np,
                                   int fx3 = 0, uint32_t fe = 0, uint32_t words = 0)
{
    const wf_hlayout &L = pl->L;
    const uint32_t st = hword >> 4 & 3u, nl = 3u + st, w0 = L.w[0], h0 = L.h[0];
    const bool fl = (hword >> 19 & 1u) != 0u && st == 3u; /* the flare: + mode 10 */
    if (w0 > WF_SROWMAX || *np + 2u * nl + (fl ? 1u : 0u) > WF_HMAXPASS)
        return;
    /* fx3: the grid (gw x gh nodes) past the levels, inside the buffer, and two more passes' room - else none */
    const uint32_t gw = (w0 + WF_FT - 1u) / WF_FT, gh = (h0 + WF_FT - 1u) / WF_FT;
    const uint32_t fm = fx3 > 0 && fe >= L.words && (uint64_t)fe + (uint64_t)gw * gh * WF_FE_STRIDE <= words &&
                                *np + 2u * nl + 2u + (fl ? 1u : 0u) <= WF_HMAXPASS
                            ? (fx3 > 1 ? 2u : 1u)
                            : 0u;
    uint32_t used = 0;
    pl->sw[0] = w0, pl->soff[0] = L.ta;
    for (uint32_t i = 1; i < nl; i++)
    {
        const uint32_t w = (pl->sw[i - 1] + 1u) / 2u;
        pl->sw[i] = w ? w : 1u, pl->soff[i] = L.tb + used * h0;
        used += pl->sw[i];
    }
    if (used > w0)
        return; /* the levels above 0 side by side wider than temp B: a tiny output only */
    uint32_t &n = *np;
    wf_hpass *q = &pl->p[n++];
    const uint32_t s0 = fl ? L.tb : L.ta; /* the source: temp A, or with the flare temp B (its copies read it) */
    q->mode = 4, q->dw = w0, q->dh = h0, q->dst = s0, q->sw = W, q->sh = H, q->k = k, q->knee = WF_STHR;
    if (fm) /* fx3: on the source, before the flare's copies (they are made from the steadied source) */
    {
        q = &pl->p[n++];
        q->mode = 11, q->dw = gw, q->dh = gh, q->dst = fe, q->sw = w0, q->sh = h0, q->src = s0;
        q->sa = WF_FE_A0, q->sb = WF_FE_EPS, q->k = k;
        q->ma[0] = WF_FE_MLO, q->ma[1] = WF_FE_MHI, q->ma[2] = WF_FE_GMIN, q->ma[3] = WF_FE_GMAX;
        if (fm == 2u)
        {
            q = &pl->p[n++];
            q->mode = 12, q->dw = w0, q->dh = h0, q->dst = s0, q->sw = gw, q->sh = gh, q->up = fe;
            q->sa = WF_FE_A0, q->sb = WF_FE_EPS, q->k = k;
            q->ma[0] = WF_FE_MLO, q->ma[1] = WF_FE_MHI, q->ma[2] = WF_FE_GMIN, q->ma[3] = WF_FE_GMAX;
        }
        pl->fmode = fm, pl->fe = fe, pl->fgw = gw, pl->fgh = gh;
    }
    if (fl) /* the copies: the bright pass in temp B, it + its four copies into temp A (B is free again after) */
    {
        q = &pl->p[n++];
        q->mode = 10, q->dw = q->sw = w0, q->dh = q->sh = h0, q->src = L.tb, q->dst = L.ta;
        float *const row[4] = {q->ma, q->ma + 4, q->ma + 8, q->mb};
        for (int c = 0; c < 4; c++)
            row[c][0] = WF_FLARE[c][0], row[c][1] = WF_FLARE[c][1], row[c][2] = WF_FLARE[c][2] / WF_FLARE_WS;
        wf_hflare_taps(q);
        /* flareskip (perf 12-20): with fx3's grid of this frame's source (mode 11 above ran on this very buffer) a copy
         * whose taps would read only texels of 0 is skipped - the grid's place and size here; none without the grid */
        if (fm)
            q->up = fe, q->upwh = gw | gh << 16;
    }
    /* streakfuse (perf 12-20): the levels' halvings and sums in one pass (f4_hal.comp mode 14, a row a group, the
 * levels in shared memory; only level 0 is written, temp B keeps the source): 1 dispatch for 2 nl - 1. wf_hfuse 0
 * (the tests) makes the passes as before, modes 5 and 6 - the same words in level 0 */
    if (wf_hfuse)
    {
        const float g = fl ? WF_SG_FLARE : WF_SG[st - 1u];
        float total = 0.0f, gi = 1.0f;
        for (uint32_t i = 0; i < nl; i++, gi *= g)
            total += gi;
        float tint[3];
        const bool tinted = wf_stint((int)(hword >> 6 & 3u), tint);
        q = &pl->p[n++];
        q->mode = 14, q->dw = q->sw = w0, q->dh = q->sh = h0, q->dst = q->src = pl->soff[0], q->upwh = nl;
        for (uint32_t i = 0; i < nl; i++)
            q->mi[i] = powf(g, (float)i) / total; /* as mode 6's sa */
        wf_hstreak_taps(q);
        q->sb = 0.25f * (float)WF_SSTR_PCT[(hword >> 8 & 7u) < WF_NSSTR ? (hword >> 8 & 7u) : WF_SSTR_DEF] / 100.0f;
        if (tinted)
        {
            q->flags |= 16u;
            q->ma[0] = tint[0], q->ma[1] = tint[1], q->ma[2] = tint[2];
        }
        pl->sn = nl;
        pl->ran |= 2u | (fl ? 32u : 0u);
        return;
    }
    for (uint32_t i = 1; i < nl; i++)
    {
        q = &pl->p[n++];
        q->mode = 5, q->dw = pl->sw[i], q->dh = h0, q->dst = pl->soff[i];
        q->sw = pl->sw[i - 1], q->sh = h0, q->src = pl->soff[i - 1];
    }
    const float g = fl ? WF_SG_FLARE : WF_SG[st - 1u];
    float total = 0.0f, gi = 1.0f;
    for (uint32_t i = 0; i < nl; i++, gi *= g)
        total += gi;
    float tint[3];
    const bool tinted = wf_stint((int)(hword >> 6 & 3u), tint);
    const float gain = 0.25f * (float)WF_SSTR_PCT[(hword >> 8 & 7u) < WF_NSSTR ? (hword >> 8 & 7u) : WF_SSTR_DEF] / 100.0f;
    for (int i = (int)nl - 1; i >= 0; i--)
    {
        q = &pl->p[n++];
        q->mode = 6, q->dw = pl->sw[i], q->dh = h0, q->dst = q->src = pl->soff[i], q->sw = pl->sw[i], q->sh = h0;
        q->sa = powf(g, (float)i) / total;
        wf_hstreak_taps(q);
        if (i + 1 < (int)nl)
            q->flags |= 4u, q->up = pl->soff[i + 1], q->upwh = pl->sw[i + 1] | h0 << 16;
        if (i == 0)
        {
            q->sb = gain;
            if (tinted)
            {
                q->flags |= 16u;
                q->ma[0] = tint[0], q->ma[1] = tint[1], q->ma[2] = tint[2];
            }
        }
    }
    pl->sn = nl;
    pl->ran |= 2u | (fl ? 32u : 0u);
}
/* ---- 5e: Lab's bloom and halation (Fable's FABLE-WINDYFILM-LABFX-1217.md 2.3) ---- */
/* a diagonal 3x3 of w as wf_hrow's rows */
static inline void wf_hdiag(float *dst, float w)
{
    const float m[9] = {w, 0, 0, 0, w, 0, 0, 0, w};
    wf_hrow(dst, m);
}
/* the halo's colour rows x w: the layer is in red, out (w, w kg, w kb) of it */
static inline void wf_hcolour(float *dst, float w, float kg, float kb)
{
    const float m[9] = {w, 0, 0, w * kg, 0, 0, w * kb, 0, 0};
    wf_hrow(dst, m);
}
/* the bloom: the drive (mode 7) at level 0, halved down to its top; the blurs from level 1 (sigma at most 3 texels, two
 * a level, a third a level down; at level 4 at most 6), each x its weight x the amount; summed coarse to fine into
 * level 1 (no pass at level 0: the glow stays at 1/8). Nothing when its passes do not fit */
static inline void wf_hplan_lab_bloom(wf_hplan *pl, uint32_t W, uint32_t H, int gauge, bool bw, float k, uint32_t *np)
{
    const wf_lab_bloom_set B = wf_lab_bloom_at(gauge, H);
    int nb[WF_HLEVELS] = {0, 0, 0, 0, 0}, top = 1;
    float sa[WF_HLEVELS] = {}, sb[WF_HLEVELS] = {}, wa[WF_HLEVELS] = {}, wb[WF_HLEVELS] = {};
    pl->lbn = 0;
    for (int i = 0; i < B.n && i < 6; i++)
    {
        int l = 1;
        while (l + 1 < (int)WF_HLEVELS && B.sig[i] / (float)(4u << l) > 3.0f)
            l++;
        while (l + 1 < (int)WF_HLEVELS && nb[l] == 2)
            l++;
        if (nb[l] == 2)
            continue; /* two at 1/64 already: no preset gets here */
        float sl = B.sig[i] / (float)(4u << l);
        const float smax = l == (int)WF_HLEVELS - 1 ? 6.0f : 3.0f;
        sl = sl < 0.3f ? 0.3f : sl > smax ? smax : sl;
        (nb[l] == 0 ? sa[l] : sb[l]) = sl;
        (nb[l] == 0 ? wa[l] : wb[l]) = B.w[i] * B.amount;
        nb[l]++;
        pl->llv[pl->lbn] = l, pl->lsig[pl->lbn] = sl, pl->lbn++;
        top = l > top ? l : top;
    }
    uint32_t need = 1u + (uint32_t)top;
    for (int l = top; l >= 1; l--)
        need += nb[l] > 0 ? 2u : 1u;
    if (*np + need > WF_HMAXPASS)
    {
        pl->lbn = 0;
        return;
    }
    const wf_hlayout &L = pl->L;
    uint32_t &n = *np;
    wf_hpass *q = &pl->p[n++];
    q->mode = 7, q->dw = L.w[0], q->dh = L.h[0], q->dst = L.off[0], q->sw = W, q->sh = H, q->k = k;
    q->knee = wf_lab_knee(), q->flags = bw ? 64u : 0u;
    for (int l = 1; l <= top; l++)
    {
        q = &pl->p[n++];
        q->mode = 1, q->dw = L.w[l], q->dh = L.h[l], q->dst = L.off[l];
        q->sw = L.w[l - 1], q->sh = L.h[l - 1], q->src = L.off[l - 1];
    }
    for (int l = top; l >= 1; l--)
    {
        const uint32_t fl = (nb[l] >= 1 ? 8u : 0u) | (nb[l] == 2 ? 1u : 0u) | 32u;
        if (nb[l] > 0)
        {
            q = &pl->p[n++];
            q->mode = 2, q->dw = L.w[l], q->dh = L.h[l], q->src = L.off[l], q->sw = L.w[l], q->sh = L.h[l];
            q->ta = L.ta, q->tb = L.tb, q->sa = sa[l], q->sb = sb[l], q->flags = fl;
        }
        q = &pl->p[n++];
        q->mode = 3, q->dw = L.w[l], q->dh = L.h[l], q->dst = L.off[l], q->src = L.off[l], q->sw = L.w[l], q->sh = L.h[l];
        q->ta = L.ta, q->tb = L.tb, q->sa = sa[l], q->sb = sb[l];
        q->flags = (nb[l] > 0 ? fl : 0u) | (l < top ? 4u : 0u);
        if (l < top)
            q->up = L.off[l + 1], q->upwh = L.w[l + 1] | L.h[l + 1] << 16;
        wf_hdiag(q->ma, wa[l]);
        wf_hdiag(q->mb, wb[l]);
    }
    pl->ltop = top, pl->lease = B.ease;
    pl->ran |= 4u;
}
/* the halo's levels: h0 level 0, h1 the start of temp B (level 1's size: level 1 holds the bloom's glow), h2..h4 the
 * levels 2..4 */
static inline uint32_t wf_hl_off(const wf_hlayout &L, int l)
{
    return l == 1 ? L.tb : L.off[l];
}
/* the halation: the layer (mode 8, the bloom's glow in it when that ran) at level 0, halved down to the far blur's
 * level; the far blur there (one blur a level, from level 0, sigma at most 3 texels; at level 4 at most 6) x its colour
 * rows, brought up level by level to h1; the near blur at level 0 x its colour rows + h1, in place. Nothing when its
 * passes do not fit */
static inline void wf_hplan_lab_halo(wf_hplan *pl, uint32_t W, uint32_t H, int gauge, bool bw, float k, uint32_t *np,
                                     float strength = 1.0f)
{
    const wf_lab_halo_set S = wf_lab_halo_at(gauge, H, strength);
    const bool glow = (pl->ran & 4u) != 0u, ident = S.sn / 4.0f < 0.75f;
    float sn = S.sn / 4.0f;
    sn = sn < 0.3f ? 0.3f : sn > 4.0f ? 4.0f : sn;
    int lf = 0;
    while (lf + 1 < (int)WF_HLEVELS && S.sf / (float)(4u << lf) > 3.0f)
        lf++;
    if (lf == 0)
        lf = 1; /* the near blur has level 0 (a tiny output only) */
    float sf = S.sf / (float)(4u << lf);
    const float smax = lf == (int)WF_HLEVELS - 1 ? 6.0f : 3.0f;
    sf = sf < 0.3f ? 0.3f : sf > smax ? smax : sf;
    const uint32_t need = 1u + (uint32_t)lf + 2u + (uint32_t)(lf - 1) + (ident ? 1u : 2u);
    if (*np + need > WF_HMAXPASS)
        return;
    const wf_hlayout &L = pl->L;
    uint32_t &n = *np;
    wf_hpass *q = &pl->p[n++];
    q->mode = 8, q->dw = L.w[0], q->dh = L.h[0], q->dst = L.off[0], q->sw = W, q->sh = H, q->k = k;
    q->flags = (bw ? 64u : 0u) | (glow ? 4u : 0u), q->sb = glow ? pl->lease : 0.0f;
    if (glow)
        q->up = L.off[1], q->upwh = L.w[1] | L.h[1] << 16;
    q->ma[0] = S.lo, q->ma[1] = S.hi, q->ma[2] = S.curve;
    for (int l = 1; l <= lf; l++)
    {
        q = &pl->p[n++];
        q->mode = 1, q->dw = L.w[l], q->dh = L.h[l], q->dst = wf_hl_off(L, l);
        q->sw = L.w[l - 1], q->sh = L.h[l - 1], q->src = wf_hl_off(L, l - 1);
    }
    q = &pl->p[n++];
    q->mode = 2, q->dw = L.w[lf], q->dh = L.h[lf], q->src = wf_hl_off(L, lf), q->sw = L.w[lf], q->sh = L.h[lf];
    q->ta = L.ta, q->tb = L.tb, q->sa = sf, q->flags = 8u | 32u;
    q = &pl->p[n++];
    q->mode = 3, q->dw = L.w[lf], q->dh = L.h[lf], q->dst = q->src = wf_hl_off(L, lf), q->sw = L.w[lf], q->sh = L.h[lf];
    q->ta = L.ta, q->tb = L.tb, q->sa = sf, q->flags = 8u | 32u;
    wf_hcolour(q->ma, S.gw, S.kg, S.kb);
    for (int l = lf - 1; l >= 1; l--)
    {
        q = &pl->p[n++];
        q->mode = 3, q->dw = L.w[l], q->dh = L.h[l], q->dst = q->src = wf_hl_off(L, l), q->sw = L.w[l], q->sh = L.h[l];
        q->ta = L.ta, q->tb = L.tb, q->flags = 4u;
        q->up = wf_hl_off(L, l + 1), q->upwh = L.w[l + 1] | L.h[l + 1] << 16;
    }
    if (!ident)
    {
        q = &pl->p[n++];
        q->mode = 2, q->dw = L.w[0], q->dh = L.h[0], q->src = L.off[0], q->sw = L.w[0], q->sh = L.h[0];
        q->ta = L.ta, q->tb = L.tb, q->sa = sn, q->flags = 8u | 32u;
    }
    q = &pl->p[n++];
    q->mode = 3, q->dw = L.w[0], q->dh = L.h[0], q->dst = q->src = L.off[0], q->sw = L.w[0], q->sh = L.h[0];
    q->ta = L.ta, q->tb = L.tb, q->sa = sn, q->flags = (ident ? 2u : 8u | 32u) | 4u;
    q->up = wf_hl_off(L, 1), q->upwh = L.w[1] | L.h[1] << 16;
    wf_hcolour(ident ? q->mi : q->ma, S.lw, S.kg, S.kb);
    pl->lnear = ident ? -1 : 0, pl->lfar = lf, pl->lsn = ident ? S.sn / 4.0f : sn, pl->lsf = sf;
    pl->ran |= 8u;
}
/* FILM3 (THIET-KE-FILM3-1217.md 3.3): the mist - its source (mode 9) at level 1 (1/8), halved down to its top; its three
 * Gaussians from level 1 by Lab's bloom rule (sigma at most 3 texels, two a level; at level 4 at most 6), edges held,
 * each x its mix, summed coarse to fine into level 1. Last in the plan, in temp B (wf_mlayout). Nothing when it does
 * not fit (room or passes) */
static inline void wf_hplan_mist(wf_hplan *pl, uint32_t W, uint32_t H, int mist, float k, uint32_t *np)
{
    (void)H;
    const wf_hlayout &L = pl->L;
    const wf_mlayout M = wf_mlayout_at(L);
    pl->mn = 0, pl->mtop = 0;
    if (mist <= 0 || mist >= WF_NMIST || M.end > L.words)
        return;
    const bool black = mist > 4;
    const float s = (float)W / 5184.0f;
    int nb[WF_HLEVELS] = {0, 0, 0, 0, 0}, top = 1;
    float sa[WF_HLEVELS] = {}, sb[WF_HLEVELS] = {}, wa[WF_HLEVELS] = {}, wb[WF_HLEVELS] = {};
    for (int i = 0; i < 3; i++)
    {
        const float sig = WF_MIST_SIGMA[i] * s;
        int l = 1;
        while (l + 1 < (int)WF_HLEVELS && sig / (float)(4u << l) > 3.0f)
            l++;
        while (l + 1 < (int)WF_HLEVELS && nb[l] == 2)
            l++;
        if (nb[l] == 2)
            continue; /* two at 1/64 already: no size gets here */
        float sl = sig / (float)(4u << l);
        const float smax = l == (int)WF_HLEVELS - 1 ? 6.0f : 3.0f;
        sl = sl < 0.3f ? 0.3f : sl > smax ? smax : sl;
        (nb[l] == 0 ? sa[l] : sb[l]) = sl;
        (nb[l] == 0 ? wa[l] : wb[l]) = WF_MIST_MIX[black ? 1 : 0][i];
        nb[l]++;
        pl->mlv[pl->mn] = l, pl->msig[pl->mn] = sl, pl->mn++;
        top = l > top ? l : top;
    }
    uint32_t need = (uint32_t)top;
    for (int l = top; l >= 1; l--)
        need += nb[l] > 0 ? 2u : 1u;
    if (*np + need > WF_HMAXPASS)
    {
        pl->mn = 0;
        return;
    }
    uint32_t &n = *np;
    wf_hpass *q = &pl->p[n++];
    q->mode = 9, q->dw = L.w[1], q->dh = L.h[1], q->dst = M.off[1], q->sw = W, q->sh = H, q->k = k;
    q->knee = WF_MIST_CAP, q->flags = black ? 128u : 0u;
    for (int l = 2; l <= top; l++)
    {
        q = &pl->p[n++];
        q->mode = 1, q->dw = L.w[l], q->dh = L.h[l], q->dst = M.off[l];
        q->sw = L.w[l - 1], q->sh = L.h[l - 1], q->src = M.off[l - 1];
    }
    for (int l = top; l >= 1; l--)
    {
        const uint32_t fl = (nb[l] >= 1 ? 8u : 0u) | (nb[l] == 2 ? 1u : 0u) | 32u;
        if (nb[l] > 0)
        {
            q = &pl->p[n++];
            q->mode = 2, q->dw = L.w[l], q->dh = L.h[l], q->src = M.off[l], q->sw = L.w[l], q->sh = L.h[l];
            q->ta = M.t0, q->tb = M.t1, q->sa = sa[l], q->sb = sb[l], q->flags = fl;
        }
        q = &pl->p[n++];
        q->mode = 3, q->dw = L.w[l], q->dh = L.h[l], q->dst = M.off[l], q->src = M.off[l], q->sw = L.w[l], q->sh = L.h[l];
        q->ta = M.t0, q->tb = M.t1, q->sa = sa[l], q->sb = sb[l];
        q->flags = (nb[l] > 0 ? fl : 0u) | (l < top ? 4u : 0u);
        if (l < top)
            q->up = M.off[l + 1], q->upwh = L.w[l + 1] | L.h[l + 1] << 16;
        wf_hdiag(q->ma, wa[l]);
        wf_hdiag(q->mb, wb[l]);
    }
    pl->mtop = top;
    pl->ran |= 16u;
}
/* ---- Halation Wrap (LENSFX 7) ---- */
/* its blur's sigma in output px at a W x H output (film.rs: cells = clamp(max(W, H) x 10 / (64 x GAUGE_Q8[classic]), 1, 8),
 * whole numbers, 8 mm as 16 mm; v = 2 ((2 cells + 1)^2 - 1) / 12 x 64 + 63 / 12 + 64 / 6) */
static inline float wf_wrap_sigma(uint32_t W, uint32_t H, int gauge)
{
    static const uint32_t q8[4] = {128u, 128u, 256u, 474u};
    const uint32_t m = W > H ? W : H, c0 = m * 10u / (64u * q8[gauge < 1 ? 1 : gauge > 3 ? 3 : gauge]);
    const uint32_t c = c0 < 1u ? 1u : c0 > 8u ? 8u : c0, d = 2u * c + 1u;
    return sqrtf(2.0f * (float)(d * d - 1u) / 12.0f * 64.0f + 63.0f / 12.0f + 64.0f / 6.0f);
}
/* Wrap's passes, from pass *np on: the mask (mode 13) at level 0, halved into level 1 when sigma / 4 > 6, one Gaussian
 * there (mode 2 into temp A, mode 3 back, identity rows; edges held). None when sigma is over 6 texels at level 1 (an
 * output wider than 6 553 px) or the passes do not fit */
static inline void wf_hplan_wrap(wf_hplan *pl, uint32_t W, uint32_t H, int gauge, float k, uint32_t *np)
{
    const float sg = wf_wrap_sigma(W, H, gauge);
    const int l = sg / 4.0f > 6.0f ? 1 : 0;
    const float sl = sg / (float)(4u << l);
    pl->wsig = sg;
    if (sl > 6.0f || *np + 3u + (uint32_t)l > WF_HMAXPASS)
        return;
    const wf_hlayout &L = pl->L;
    uint32_t &n = *np;
    wf_hpass *q = &pl->p[n++];
    q->mode = 13, q->dw = L.w[0], q->dh = L.h[0], q->dst = L.off[0], q->sw = W, q->sh = H, q->k = k;
    if (l == 1)
    {
        q = &pl->p[n++];
        q->mode = 1, q->dw = L.w[1], q->dh = L.h[1], q->dst = L.off[1];
        q->sw = L.w[0], q->sh = L.h[0], q->src = L.off[0];
    }
    q = &pl->p[n++];
    q->mode = 2, q->dw = L.w[l], q->dh = L.h[l], q->src = L.off[l], q->sw = L.w[l], q->sh = L.h[l];
    q->ta = L.ta, q->tb = L.tb, q->sa = sl, q->flags = 8u | 32u;
    q = &pl->p[n++];
    q->mode = 3, q->dw = L.w[l], q->dh = L.h[l], q->dst = q->src = L.off[l], q->sw = L.w[l], q->sh = L.h[l];
    q->ta = L.ta, q->tb = L.tb, q->sa = sl, q->flags = 8u | 32u;
    wf_hdiag(q->ma, 1.0f);
    pl->wlv = l;
    pl->ran |= 64u;
}
/* the grain word's bits of a plan's Lab (fsr4_f4.inc s.lab): 12 the glow ran, 13 the halo; 16..23 the bloom's ease x
 * 1000 */
static inline uint32_t wf_hlab_word(const wf_hplan &pl)
{
    const float le = pl.lease * 1000.0f + 0.5f;
    return (pl.ran & 12u) ? (pl.ran & 12u) << 10 | (uint32_t)(le < 0.0f ? 0.0f : le > 255.0f ? 255.0f : le) << 16 : 0u;
}
/* ... and of its Wrap (s.wrap): 7 its passes ran, 15 the mask is in level 1, 16..23 its strength x 32 (s32: 32 = 1, the
 * PC's default; FILM3's Halation strength 0.25..3 gives 8..96, fsr4_f4.inc). Never with Lab's (Bloom Lab turns Wrap
 * off) */
static inline uint32_t wf_hwrap_word(const wf_hplan &pl, uint32_t s32 = 32u)
{
    return (pl.ran & 64u) ? 0x80u | (pl.wlv == 1 ? 0x8000u : 0u) | (s32 > 255u ? 255u : s32) << 16 : 0u;
}
/* softlens (THIET-KE-SOFTLENS-1218.md 2): lens softness - the mist's source (mode 9, White, capped) at level 1 and one
 * Gaussian there, edges held, in the mist's room (temp B): 3 passes; the composite reads it where the mist's sum lies.
 * Nothing when it does not fit (room or passes) */
static inline void wf_hplan_soft(wf_hplan *pl, uint32_t W, uint32_t H, float k, uint32_t *np)
{
    const wf_hlayout &L = pl->L;
    const wf_mlayout M = wf_mlayout_at(L);
    pl->ssig = 0.0f;
    if (M.end > L.words || *np + 3u > WF_HMAXPASS)
        return;
    const float sl = wf_soft_sl(W);
    uint32_t &n = *np;
    wf_hpass *q = &pl->p[n++];
    q->mode = 9, q->dw = L.w[1], q->dh = L.h[1], q->dst = M.off[1], q->sw = W, q->sh = H, q->k = k;
    q->knee = WF_MIST_CAP, q->flags = 0u;
    q = &pl->p[n++];
    q->mode = 2, q->dw = L.w[1], q->dh = L.h[1], q->src = M.off[1], q->sw = L.w[1], q->sh = L.h[1];
    q->ta = M.t0, q->tb = M.t1, q->sa = sl, q->flags = 8u | 32u;
    q = &pl->p[n++];
    q->mode = 3, q->dw = L.w[1], q->dh = L.h[1], q->dst = M.off[1], q->src = M.off[1], q->sw = L.w[1], q->sh = L.h[1];
    q->ta = M.t0, q->tb = M.t1, q->sa = sl, q->flags = 8u | 32u;
    wf_hdiag(q->ma, 1.0f);
    pl->ssig = sl;
    pl->ran |= 128u;
}
/* the passes for an output of W x H: false = nothing runs (no base, or no room in `words` uints). softlens: soft = the
 * block has lens softness - its Gaussian when the word has no mist (the PC's `else if`) */
static inline bool wf_hplan_make(uint32_t W, uint32_t H, uint32_t hword, int stock, int gauge, float k, uint32_t words,
                                 wf_hplan *pl, int fx3 = 0, uint32_t fe = 0, bool soft = false)
{
    memset(pl, 0, sizeof(*pl));
    for (int b = 0; b < 7; b++)
        pl->lv[b] = -2;
    if (isnan(k) || isinf(k) || !W || !H) /* k: byte 116's film_k, any sign (wf_k.h) */
        return false;
    pl->L = wf_hlayout_at(W, H);
    if (pl->L.words > words)
        return false;
    uint32_t n = 0;
    float m[7][9];
    pl->lnear = pl->lfar = -2;
    pl->wlv = -1;
    if (hword >> 20 & 1u) /* Wrap: no halation or bloom with it (wf_hword) */
        wf_hplan_wrap(pl, W, H, gauge, k, &n);
    else if ((hword & 3u) == 3u || (hword >> 11 & 1u))
    {
        /* 5e: Lab's stage (the real gauge: 8 mm its own; B&W = stock 3) */
        const bool bw = (stock & 3) == 3;
        if (hword >> 11 & 1u)
            wf_hplan_lab_bloom(pl, W, H, gauge, bw, k, &n);
        if ((hword & 3u) == 3u)
            wf_hplan_lab_halo(pl, W, H, gauge, bw, k, &n, wf_hstr_of(hword));
    }
    else if (wf_hbases((int)(hword & 3u), (int)(hword >> 2 & 3u), stock, m, wf_hstr_of(hword)))
        wf_hplan_hal(pl, W, H, m, gauge, k, &n);
    if ((hword >> 4 & 3u) != 0u)
        wf_hplan_streak(pl, W, H, hword, k, &n, fx3, fe, words);
    if (wf_mist_of(hword) != 0) /* FILM3: last, in temp B */
        wf_hplan_mist(pl, W, H, wf_mist_of(hword), k, &n);
    else if (soft) /* softlens: in the mist's place */
        wf_hplan_soft(pl, W, H, k, &n);
    pl->npass = n;
    return n > 0u;
}
/* ---- a CPU mirror of f4_hal.comp and the composite's read, for the host test ---- */
static inline uint16_t wf_hhalf(float f) /* round to nearest even, as packHalf2x16 on the test device */
{
    uint32_t x;
    memcpy(&x, &f, 4);
    const uint32_t s = x >> 16 & 0x8000u;
    int e = (int)(x >> 23 & 255u) - 127 + 15;
    uint32_t m = x & 0x7fffffu;
    if ((x >> 23 & 255u) == 255u)
        return (uint16_t)(s | 0x7c00u | (m ? 0x200u : 0u)); /* infinity, or a NaN */
    if (e >= 31)
        return (uint16_t)(s | 0x7c00u);
    if (e <= 0)
    {
        if (e < -10)
            return (uint16_t)s;
        m |= 0x800000u;
        const uint32_t sh = (uint32_t)(14 - e);
        uint32_t r = m >> sh;
        const uint32_t rem = m & ((1u << sh) - 1u), half = 1u << (sh - 1u);
        if (rem > half || (rem == half && (r & 1u)))
            r++;
        return (uint16_t)(s | r);
    }
    uint32_t r = (uint32_t)e << 10 | m >> 13;
    const uint32_t rem = m & 0x1fffu;
    if (rem > 0x1000u || (rem == 0x1000u && (r & 1u)))
        r++;
    return (uint16_t)(s | r);
}
static inline float wf_hfloat(uint16_t h)
{
    const uint32_t s = (uint32_t)(h >> 15) << 31, e = h >> 10 & 31u, m = h & 1023u;
    float v;
    if (e == 0)
        v = (float)m / 1024.0f / 16384.0f;
    else if (e == 31)
    {
        const uint32_t f = 0x7f800000u | m << 13;
        memcpy(&v, &f, 4);
    }
    else
    {
        const uint32_t f = (e + 112u) << 23 | m << 13;
        memcpy(&v, &f, 4);
    }
    return s ? -v : v;
}
static inline uint32_t wf_hpack_cpu(const float c[3])
{
    float v[3];
    for (int i = 0; i < 3; i++)
        v[i] = !(c[i] > 0.0f) ? 0.0f : c[i] > 65000.0f ? 65000.0f : c[i];
    uint32_t r = ((uint32_t)wf_hhalf(v[0]) + 8u) >> 4, g = ((uint32_t)wf_hhalf(v[1]) + 8u) >> 4,
             b = ((uint32_t)wf_hhalf(v[2]) + 16u) >> 5;
    r = r < 0x7bfu ? r : 0x7bfu, g = g < 0x7bfu ? g : 0x7bfu, b = b < 0x3dfu ? b : 0x3dfu;
    return r | g << 11 | b << 22;
}
static inline void wf_hunpack_cpu(uint32_t u, float c[3])
{
    c[0] = wf_hfloat((uint16_t)((u & 0x7ffu) << 4));
    c[1] = wf_hfloat((uint16_t)((u >> 11 & 0x7ffu) << 4));
    c[2] = wf_hfloat((uint16_t)((u >> 22) << 5));
}
/* bilinear read of a level (clamped at its edges) at texel position (x, y) - texel centres at integers */
static inline void wf_hat_cpu(const uint32_t *buf, uint32_t off, uint32_t w, uint32_t h, float x, float y, float c[3])
{
    const float fx = floorf(x), fy = floorf(y), ax = x - fx, ay = y - fy;
    const int x0 = (int)fx, y0 = (int)fy;
    c[0] = c[1] = c[2] = 0.0f;
    for (int j = 0; j < 4; j++)
    {
        int xx = x0 + (j & 1), yy = y0 + (j >> 1);
        xx = xx < 0 ? 0 : xx >= (int)w ? (int)w - 1 : xx;
        yy = yy < 0 ? 0 : yy >= (int)h ? (int)h - 1 : yy;
        const float wgt = ((j & 1) ? ax : 1.0f - ax) * ((j >> 1) ? ay : 1.0f - ay);
        float t[3];
        wf_hunpack_cpu(buf[off + (uint32_t)yy * w + (uint32_t)xx], t);
        c[0] += wgt * t[0], c[1] += wgt * t[1], c[2] += wgt * t[2];
    }
}
static inline void wf_hguard(float c[3])
{
    for (int i = 0; i < 3; i++)
        c[i] = c[i] != c[i] || c[i] < 0.0f ? 0.0f : c[i] > 65000.0f ? 65000.0f : c[i];
}
/* one pass on the CPU, as f4_hal.comp (rgba: the source picture, 4 floats a pixel, for the prefilter) */
static inline float wf_hluma(const float c[3])
{
    return 0.30f * c[0] + 0.59f * c[1] + 0.11f * c[2];
}
/* 5e: film-lab's luma (Rec. 601) */
static inline float wf_lab_w601(const float c[3])
{
    return 0.299f * c[0] + 0.587f * c[1] + 0.114f * c[2];
}
static inline float wf_hsmooth(float a, float b, float x)
{
    float t = (x - a) / (b - a);
    t = t < 0.0f ? 0.0f : t > 1.0f ? 1.0f : t;
    return t * t * (3.0f - 2.0f * t);
}
/* 5e: the bloom on a pixel's codes v (glow x amount already), its ease (film.rs lab_bloom) */
static inline void wf_lab_bloom_cpu(const float v[3], const float glow[3], float ease, float v1[3])
{
    float y = wf_lab_w601(v) / 255.0f;
    y = y < 0.0f ? 0.0f : y > 1.0f ? 1.0f : y;
    const float kl = 1.0f - ease * powf(y, 0.25f);
    for (int c = 0; c < 3; c++)
    {
        const float o = v[c] + 255.0f * kl * glow[c];
        v1[c] = o < 255.0f ? o : 255.0f;
    }
}
/* 5e: the halation layer of one sample of light L (x k, B&W done): the bloom in it when the glow is there, the stops
 * mask from lo to hi, (R + 0.35 G + 0.1 B) of the bloomed codes x the mask, ^ curve (film.rs lab_layer) */
static inline float wf_lab_layer_cpu(float L[3], const float glow[3], bool hasg, float ease, float lo, float hi, float cv)
{
    if (!hasg && wf_lab_w601(L) <= 0.999f)
        return 0.0f; /* under the mask's start (0.18 x 2^(633/256) = 0.99917): 0 either way */
    float v[3], v1[3];
    for (int c = 0; c < 3; c++)
    {
        const float t = wf_to_code(L[c]);
        v[c] = v1[c] = t < 254.75f ? t : 254.75f;
    }
    if (hasg)
    {
        wf_lab_bloom_cpu(v, glow, ease, v1);
        for (int c = 0; c < 3; c++)
            L[c] += wf_gdelta(v[c], v1[c] - v[c]);
    }
    const float y = wf_lab_w601(L);
    const float m = wf_hsmooth(lo, hi, log2f((y > 1e-6f ? y : 1e-6f) / 0.18f));
    float t = (v1[0] + 0.35f * v1[1] + 0.1f * v1[2]) / 255.0f * m;
    t = t < 0.0f ? 0.0f : t > 1.0f ? 1.0f : t;
    return t > 0.0f ? powf(t, cv) : 0.0f;
}
/* 5e: film-lab's glow composite on one channel's code (film.rs lab_glow): the halo as it is while it fills at most half
 * the headroom, past that towards white with the same value and slope */
static inline float wf_lab_glow_cpu(float v, float a)
{
    const float hd = 255.0f - v;
    if (2.0f * a <= hd)
        return v + a;
    if (hd <= 0.0f)
        return 255.0f;
    return 255.0f - 0.5f * hd * expf(1.0f - 2.0f * a / hd);
}
/* fx3: f4_hal.comp's fe_w - a texel t's weight for node j on an axis of n nodes */
static inline float wf_fe_w(int t, int j, int n)
{
    const float u = ((float)t + 0.5f) * 0.125f - 0.5f, j0 = floorf(u), f = u - j0;
    int ja = (int)j0, jb = (int)j0 + 1;
    ja = ja < 0 ? 0 : ja > n - 1 ? n - 1 : ja, jb = jb < 0 ? 0 : jb > n - 1 ? n - 1 : jb;
    return (ja == j ? 1.0f - f : 0.0f) + (jb == j ? f : 0.0f);
}
/* Wrap's highlight mask of a display code (film.rs wrap_a): 0 under code 238, 0.04 at 240, 1 at 255 */
static inline float wf_wrap_a_cpu(float l)
{
    const float a = -0.55f + 1.0f / (0.626f * atanf(6.5267f - 9.2033f * (0.58f + 0.37f * (l - 240.0f) / 15.0f)) + 1.147f);
    return a < 0.0f ? 0.0f : a > 1.0f ? 1.0f : a;
}
static inline float wf_wrap_mean_cpu(const float L[3])
{
    return (wf_to_code(L[0]) + wf_to_code(L[1]) + wf_to_code(L[2])) / 3.0f;
}
/* flareskip (f4_hal.comp mode 10): the copy at (cx, cy) source texels reads nothing but 0 - fx3's energy E (mode 11,
 * this frame's) is 0 at the four nodes its taps' texels add to. The taps read the texels floor(c - (2.1, 2.9)) ..
 * floor(c + (2.1, 2.9)), clamped (0.1 wider here); texel t adds to node clamp((t + 4 >> 3) - 1) with a weight > 0 */
static inline bool wf_hflare_empty(const wf_hpass &q, const uint32_t *buf, float cx, float cy)
{
    const int gw = (int)(q.upwh & 0xffffu), gh = (int)(q.upwh >> 16);
    const float e[4] = {cx - 2.2f, cy - 3.0f, cx + 2.2f, cy + 3.0f};
    int j[4];
    for (int a = 0; a < 4; a++)
    {
        const int mx = (int)((a & 1) ? q.dh : q.dw) - 1, gn = ((a & 1) ? gh : gw) - 1;
        const float f = floorf(e[a]);
        int t = f < 0.0f ? 0 : f > (float)mx ? mx : (int)f; /* NaN: 0 (a NaN copy has no tap in range, it adds 0) */
        t = t < 0 ? 0 : t;
        j[a] = ((t + 4) >> 3) - 1;
        j[a] = j[a] < 0 ? 0 : j[a] > gn ? gn : j[a];
    }
    uint32_t any = 0;
    for (int n = 0; n < 4; n++)
        any |= buf[q.up + 1u + WF_FE_STRIDE * ((uint32_t)j[(n & 2) ? 3 : 1] * (uint32_t)gw + (uint32_t)j[(n & 1) ? 2 : 0])];
    return any == 0u;
}
static inline void wf_hpass_cpu(const wf_hpass &q, const float *rgba, uint32_t *buf, float ie)
{
    /* ie: the exposure state's texel 0 (f4_hal.comp's binding 3); k as wf_k.glsl resolves it */
    const float kk = wf_k_cpu(q.k, ie, WF_PRE_EXPOSURE);
    if (q.mode == 14u) /* streakfuse: f4_hal.comp mode 14 - a row's levels in a scratch row, only level 0 written */
    {
        const uint32_t nl = q.upwh;
        if (q.dw > WF_SROWMAX || nl < 1u || nl > 6u)
            return;
        uint32_t s[2880];
        const uint32_t RA = 1936u, RB = 2416u;
        for (uint32_t y = 0; y < q.dh; y++)
        {
            for (uint32_t x = 0; x < q.dw; x++)
                s[x] = buf[q.src + y * q.dw + x];
            uint32_t pw = q.dw, po = 0;
            for (uint32_t i = 1; i < nl; i++)
            {
                const uint32_t w = (pw + 1u) / 2u, o = po + pw;
                for (uint32_t x = 0; x < w; x++)
                {
                    float a[3], b[3] = {0, 0, 0};
                    wf_hunpack_cpu(s[po + 2u * x], a);
                    if (2u * x + 1u < pw)
                        wf_hunpack_cpu(s[po + 2u * x + 1u], b);
                    const float d[3] = {0.5f * (a[0] + b[0]), 0.5f * (a[1] + b[1]), 0.5f * (a[2] + b[2])};
                    s[o + x] = wf_hpack_cpu(d);
                }
                pw = w, po = o;
            }
            for (int i = (int)nl - 1; i >= 0; i--)
            {
                uint32_t w = q.dw, o = 0;
                for (int j = 0; j < i; j++)
                    o += w, w = (w + 1u) / 2u;
                const uint32_t wu = (w + 1u) / 2u, rd = (i & 1) ? RA : RB, ru = ((i + 1) & 1) ? RA : RB;
                for (uint32_t x = 0; x < w; x++)
                {
                    float acc[3] = {0, 0, 0}, ws = 0.0f;
                    for (int t = -6; t <= 6; t++)
                    {
                        const float wt = q.mb[t < 0 ? -t : t];
                        ws += wt;
                        const int xx = (int)x + t;
                        if (xx >= 0 && xx < (int)w)
                        {
                            float v[3];
                            wf_hunpack_cpu(s[o + (uint32_t)xx], v);
                            for (int c = 0; c < 3; c++)
                                acc[c] += wt * v[c];
                        }
                    }
                    for (int c = 0; c < 3; c++)
                        acc[c] *= q.mi[i] / ws;
                    if (i + 1 < (int)nl) /* wf_hat_cpu at row y: its y weight 0 */
                    {
                        const float u = ((float)x + 0.5f) * (float)wu / (float)w - 0.5f, fu = floorf(u), au = u - fu;
                        int x0 = (int)fu, x1 = x0 + 1;
                        const int mx = (int)wu - 1;
                        x0 = x0 < 0 ? 0 : x0 > mx ? mx : x0, x1 = x1 < 0 ? 0 : x1 > mx ? mx : x1;
                        float c0[3], c1[3];
                        wf_hunpack_cpu(s[ru + (uint32_t)x0], c0), wf_hunpack_cpu(s[ru + (uint32_t)x1], c1);
                        for (int c = 0; c < 3; c++)
                            acc[c] += c0[c] * (1.0f - au) + c1[c] * au;
                    }
                    if (i == 0 && q.sb > 0.0f)
                    {
                        if (q.flags & 16u)
                        {
                            const float l = wf_hluma(acc);
                            acc[0] = l * q.ma[0], acc[1] = l * q.ma[1], acc[2] = l * q.ma[2];
                        }
                        acc[0] *= q.sb, acc[1] *= q.sb, acc[2] *= q.sb;
                    }
                    if (i == 0)
                        buf[q.dst + y * q.dw + x] = wf_hpack_cpu(acc);
                    else
                        s[rd + x] = wf_hpack_cpu(acc);
                }
            }
        }
        return;
    }
    if (q.mode == 6u) /* the streak's sum, in place: the row read whole first (as the shader's shared row) */
    {
        float row[WF_SROWMAX][3];
        if (q.dw > WF_SROWMAX)
            return;
        for (uint32_t y = 0; y < q.dh; y++)
        {
            for (uint32_t x = 0; x < q.dw; x++)
                wf_hunpack_cpu(buf[q.src + y * q.dw + x], row[x]);
            for (uint32_t x = 0; x < q.dw; x++)
            {
                float acc[3] = {0, 0, 0}, ws = 0.0f;
                for (int t = -6; t <= 6; t++)
                {
                    const float w = q.mb[t < 0 ? -t : t]; /* flareskip: exp(-0.125 t^2), the plan's */
                    ws += w;
                    const int xx = (int)x + t;
                    if (xx >= 0 && xx < (int)q.dw)
                        for (int c = 0; c < 3; c++)
                            acc[c] += w * row[xx][c];
                }
                for (int c = 0; c < 3; c++)
                    acc[c] *= q.sa / ws;
                if (q.flags & 4u)
                {
                    float u[3];
                    const uint32_t uw = q.upwh & 0xffffu, uh = q.upwh >> 16;
                    wf_hat_cpu(buf, q.up, uw, uh, ((float)x + 0.5f) * (float)uw / (float)q.dw - 0.5f, (float)y, u);
                    acc[0] += u[0], acc[1] += u[1], acc[2] += u[2];
                }
                if (q.sb > 0.0f)
                {
                    if (q.flags & 16u)
                    {
                        const float l = wf_hluma(acc);
                        acc[0] = l * q.ma[0], acc[1] = l * q.ma[1], acc[2] = l * q.ma[2];
                    }
                    acc[0] *= q.sb, acc[1] *= q.sb, acc[2] *= q.sb;
                }
                buf[q.dst + y * q.dw + x] = wf_hpack_cpu(acc);
            }
        }
        return;
    }
    for (uint32_t y = 0; y < q.dh; y++)
        for (uint32_t x = 0; x < q.dw; x++)
        {
            const uint32_t i = y * q.dw + x;
            if (q.mode == 9u) /* FILM3: the mist's source, its 8 x 8 pixels (clamped) */
            {
                float d[3] = {0, 0, 0};
                for (int j = 0; j < 64; j++)
                {
                    uint32_t px = x * 8u + (uint32_t)(j & 7), py = y * 8u + (uint32_t)(j >> 3);
                    px = px < q.sw ? px : q.sw - 1u, py = py < q.sh ? py : q.sh - 1u;
                    float L[3] = {rgba[(py * q.sw + px) * 4], rgba[(py * q.sw + px) * 4 + 1], rgba[(py * q.sw + px) * 4 + 2]};
                    wf_hguard(L);
                    for (int c = 0; c < 3; c++)
                        L[c] *= kk;
                    const float w = (q.flags & 128u) ? wf_mist_w(L) : 1.0f;
                    for (int c = 0; c < 3; c++)
                        d[c] += (L[c] < WF_MIST_CAP ? L[c] : WF_MIST_CAP) * w;
                }
                for (int c = 0; c < 3; c++)
                    d[c] *= 1.0f / 64.0f;
                buf[q.dst + i] = wf_hpack_cpu(d);
                continue;
            }
            if (q.mode == 0u)
            {
                float d[3] = {0, 0, 0};
                for (int j = 0; j < 16; j++)
                {
                    uint32_t px = x * 4u + (uint32_t)(j & 3), py = y * 4u + (uint32_t)(j >> 2);
                    px = px < q.sw ? px : q.sw - 1u, py = py < q.sh ? py : q.sh - 1u;
                    float L[3] = {rgba[(py * q.sw + px) * 4], rgba[(py * q.sw + px) * 4 + 1], rgba[(py * q.sw + px) * 4 + 2]};
                    wf_hguard(L);
                    for (int c = 0; c < 3; c++)
                    {
                        const float v = L[c] * kk - q.knee;
                        d[c] += v < 0.0f ? 0.0f : v > WF_HCAP ? WF_HCAP : v;
                    }
                }
                for (int c = 0; c < 3; c++)
                    d[c] *= 1.0f / 16.0f;
                buf[q.dst + i] = wf_hpack_cpu(d);
            }
            else if (q.mode == 4u) /* the streak's source: 4 x 4 pixels, outside 0 (film_dof.full.hlsl streak_src) */
            {
                float d[3] = {0, 0, 0};
                for (int j = 0; j < 16; j++)
                {
                    const uint32_t px = x * 4u + (uint32_t)(j & 3), py = y * 4u + (uint32_t)(j >> 2);
                    if (px >= q.sw || py >= q.sh)
                        continue;
                    float L[3] = {rgba[(py * q.sw + px) * 4], rgba[(py * q.sw + px) * 4 + 1], rgba[(py * q.sw + px) * 4 + 2]};
                    wf_hguard(L);
                    for (int c = 0; c < 3; c++)
                        L[c] *= kk;
                    const float lu = wf_hluma(L), f = (lu - q.knee > 0.0f ? lu - q.knee : 0.0f) / (lu > 1e-4f ? lu : 1e-4f);
                    float o[3] = {L[0] * f, L[1] * f, L[2] * f};
                    const float lo = wf_hluma(o), c64 = 64.0f / (lo > 1e-4f ? lo : 1e-4f), cap = c64 < 1.0f ? c64 : 1.0f;
                    for (int c = 0; c < 3; c++)
                        d[c] += o[c] * cap;
                }
                for (int c = 0; c < 3; c++)
                    d[c] *= 1.0f / 16.0f;
                buf[q.dst + i] = wf_hpack_cpu(d);
            }
            else if (q.mode == 7u) /* 5e: Lab's bloom drive - 4 x 4 pixels, each its display codes / 255 over the knee */
            {
                float d[3] = {0, 0, 0};
                for (int j = 0; j < 16; j++)
                {
                    uint32_t px = x * 4u + (uint32_t)(j & 3), py = y * 4u + (uint32_t)(j >> 2);
                    px = px < q.sw ? px : q.sw - 1u, py = py < q.sh ? py : q.sh - 1u;
                    float L[3] = {rgba[(py * q.sw + px) * 4], rgba[(py * q.sw + px) * 4 + 1], rgba[(py * q.sw + px) * 4 + 2]};
                    wf_hguard(L);
                    for (int c = 0; c < 3; c++)
                        L[c] *= kk;
                    if (q.flags & 64u)
                        L[0] = L[1] = L[2] = wf_hluma(L);
                    if (wf_lab_w601(L) >= q.knee)
                        for (int c = 0; c < 3; c++)
                            d[c] += wf_to_code(L[c]) / 255.0f;
                }
                for (int c = 0; c < 3; c++)
                    d[c] *= 1.0f / 16.0f;
                buf[q.dst + i] = wf_hpack_cpu(d);
            }
            else if (q.mode == 8u) /* 5e: Lab's halation layer - 4 samples of 2 x 2 pixels each */
            {
                float glow[3] = {0, 0, 0};
                if (q.flags & 4u)
                {
                    const uint32_t uw = q.upwh & 0xffffu, uh = q.upwh >> 16;
                    wf_hat_cpu(buf, q.up, uw, uh, ((float)x + 0.5f) * (float)uw / (float)q.dw - 0.5f,
                               ((float)y + 0.5f) * (float)uh / (float)q.dh - 0.5f, glow);
                }
                const bool hasg = glow[0] > 0.0f || glow[1] > 0.0f || glow[2] > 0.0f;
                float acc = 0.0f;
                for (int j = 0; j < 4; j++)
                {
                    float L[3] = {0, 0, 0};
                    for (int t = 0; t < 4; t++)
                    {
                        uint32_t px = x * 4u + 2u * (uint32_t)(j & 1) + (uint32_t)(t & 1),
                                 py = y * 4u + 2u * (uint32_t)(j >> 1) + (uint32_t)(t >> 1);
                        px = px < q.sw ? px : q.sw - 1u, py = py < q.sh ? py : q.sh - 1u;
                        float c[3] = {rgba[(py * q.sw + px) * 4], rgba[(py * q.sw + px) * 4 + 1],
                                      rgba[(py * q.sw + px) * 4 + 2]};
                        wf_hguard(c);
                        L[0] += 0.25f * c[0], L[1] += 0.25f * c[1], L[2] += 0.25f * c[2];
                    }
                    for (int c = 0; c < 3; c++)
                        L[c] *= kk;
                    if (q.flags & 64u)
                        L[0] = L[1] = L[2] = wf_hluma(L);
                    acc += wf_lab_layer_cpu(L, glow, hasg, q.sb, q.ma[0], q.ma[1], q.ma[2]);
                }
                const float d[3] = {acc * 0.25f, 0.0f, 0.0f};
                buf[q.dst + i] = wf_hpack_cpu(d);
            }
            else if (q.mode == 11u) /* fx3: a node's energy and its temporal mean */
            {
                float e = 0.0f;
                for (int yy = (int)y * 8 - 4 < 0 ? 0 : (int)y * 8 - 4; yy < (int)y * 8 + 12 && yy < (int)q.sh; yy++)
                {
                    const float wy = wf_fe_w(yy, (int)y, (int)q.dh);
                    if (wy <= 0.0f)
                        continue;
                    for (int xx = (int)x * 8 - 4 < 0 ? 0 : (int)x * 8 - 4; xx < (int)x * 8 + 12 && xx < (int)q.sw; xx++)
                    {
                        const uint32_t u = buf[q.src + (uint32_t)yy * q.sw + (uint32_t)xx];
                        const float wx = wf_fe_w(xx, (int)x, (int)q.dw);
                        if (u != 0u && wx > 0.0f)
                        {
                            float c[3];
                            wf_hunpack_cpu(u, c);
                            e += wx * wy * wf_hluma(c);
                        }
                    }
                }
                if (isnan(e) || isinf(e) || e < 0.0f)
                    e = 0.0f;
                const uint32_t o = q.dst + WF_FE_STRIDE * i;
                float b;
                memcpy(&b, &buf[o], 4);
                if (!(b >= 0.0f) || isinf(b))
                    b = e;
                const float m = fabsf(e - b) / (e + b + q.sb);
                const float a = q.sa + (1.0f - q.sa) * wf_hsmooth(q.ma[0], q.ma[1], m);
                b += a * (e - b);
                memcpy(&buf[o], &b, 4), memcpy(&buf[o + 1u], &e, 4), memcpy(&buf[o + 2u], &a, 4);
            }
            else if (q.mode == 12u) /* fx3: a source texel x its nodes' gains */
            {
                const uint32_t u = buf[q.dst + i];
                if (u == 0u)
                    continue;
                const float ux = ((float)x + 0.5f) * 0.125f - 0.5f, uy = ((float)y + 0.5f) * 0.125f - 0.5f;
                const float jx = floorf(ux), jy = floorf(uy), fx = ux - jx, fy = uy - jy;
                const int nx = (int)q.sw - 1, ny = (int)q.sh - 1;
                const int ax = (int)jx < 0 ? 0 : (int)jx > nx ? nx : (int)jx, bx = (int)jx + 1 < 0 ? 0 : (int)jx + 1 > nx ? nx : (int)jx + 1;
                const int ay = (int)jy < 0 ? 0 : (int)jy > ny ? ny : (int)jy, by = (int)jy + 1 < 0 ? 0 : (int)jy + 1 > ny ? ny : (int)jy + 1;
                float g = 0.0f;
                for (int n = 0; n < 4; n++)
                {
                    const int jxn = (n & 1) ? bx : ax, jyn = (n & 2) ? by : ay;
                    const float w = ((n & 1) ? fx : 1.0f - fx) * ((n & 2) ? fy : 1.0f - fy);
                    const uint32_t o = q.up + WF_FE_STRIDE * ((uint32_t)jyn * q.sw + (uint32_t)jxn);
                    float bb, ee;
                    memcpy(&bb, &buf[o], 4), memcpy(&ee, &buf[o + 1u], 4);
                    float r = (bb + q.sb) / (ee + q.sb);
                    r = isnan(r) ? 1.0f : r < q.ma[2] ? q.ma[2] : r > q.ma[3] ? q.ma[3] : r;
                    g += w * r;
                }
                if (g > 0.0f && !isinf(g))
                {
                    float c[3];
                    wf_hunpack_cpu(u, c);
                    c[0] *= g, c[1] *= g, c[2] *= g;
                    buf[q.dst + i] = wf_hpack_cpu(c);
                }
            }
            else if (q.mode == 13u) /* Wrap's mask: 4 x 4 pixels, each wrap_a of its mean display code */
            {
                float d = 0.0f;
                for (int j = 0; j < 16; j++)
                {
                    uint32_t px = x * 4u + (uint32_t)(j & 3), py = y * 4u + (uint32_t)(j >> 2);
                    px = px < q.sw ? px : q.sw - 1u, py = py < q.sh ? py : q.sh - 1u;
                    float L[3] = {rgba[(py * q.sw + px) * 4], rgba[(py * q.sw + px) * 4 + 1], rgba[(py * q.sw + px) * 4 + 2]};
                    wf_hguard(L);
                    for (int c = 0; c < 3; c++)
                        L[c] *= kk;
                    d += wf_wrap_a_cpu(wf_wrap_mean_cpu(L));
                }
                const float o[3] = {d * (1.0f / 16.0f), 0.0f, 0.0f};
                buf[q.dst + i] = wf_hpack_cpu(o);
            }
            else if (q.mode == 10u) /* the flare's copies (f4_hal.comp mode 10): the texel + four mirrored copies */
            {
                float acc[3];
                wf_hunpack_cpu(buf[q.src + i], acc);
                const float sx = (float)q.dw, sy = (float)q.dh, u = ((float)x + 0.5f) / sx - 0.5f,
                            v = ((float)y + 0.5f) / sy - 0.5f;
                const float *const F[4] = {q.ma, q.ma + 4, q.ma + 8, q.mb};
                for (int g = 0; g < 4; g++)
                {
                    const float ax = u / F[g][0] + 0.5f, ay = v / F[g][1] + 0.5f;
                    if (fabsf(ax - 0.5f) > 0.52f || fabsf(ay - 0.5f) > 0.52f)
                        continue;
                    if (q.upwh != 0u && wf_hflare_empty(q, buf, ax * sx, ay * sy))
                        continue; /* flareskip: every texel the taps would read is 0 */
                    float s[3] = {0, 0, 0};
                    for (int t = 0; t < 21; t++)
                    {
                        const int tj = t / 3 - 3, ti = t % 3 - 1;
                        const float qx = ax * sx + 1.6f * (float)ti, qy = ay * sy + 0.8f * (float)tj;
                        if (qx >= 0.0f && qy >= 0.0f && qx <= sx && qy <= sy)
                        {
                            const float w = q.mb[4 + (tj < 0 ? -tj : tj)] * (ti == 0 ? 1.0f : 0.7f); /* exp(-0.195 tj^2) */
                            float c[3];
                            wf_hat_cpu(buf, q.src, q.dw, q.dh, qx - 0.5f, qy - 0.5f, c);
                            s[0] += w * c[0], s[1] += w * c[1], s[2] += w * c[2];
                        }
                    }
                    acc[0] += s[0] * F[g][2], acc[1] += s[1] * F[g][2], acc[2] += s[2] * F[g][2];
                }
                buf[q.dst + i] = wf_hpack_cpu(acc);
            }
            else if (q.mode == 5u) /* the streak's halving: 2 texels across, the one past the edge 0 (streak_down) */
            {
                float a[3], b[3] = {0, 0, 0};
                wf_hunpack_cpu(buf[q.src + y * q.sw + x * 2u], a);
                if (x * 2u + 1u < q.sw)
                    wf_hunpack_cpu(buf[q.src + y * q.sw + x * 2u + 1u], b);
                const float d[3] = {0.5f * (a[0] + b[0]), 0.5f * (a[1] + b[1]), 0.5f * (a[2] + b[2])};
                buf[q.dst + i] = wf_hpack_cpu(d);
            }
            else if (q.mode == 1u)
            {
                float d[3] = {0, 0, 0};
                for (int j = 0; j < 4; j++)
                {
                    uint32_t px = x * 2u + (uint32_t)(j & 1), py = y * 2u + (uint32_t)(j >> 1);
                    px = px < q.sw ? px : q.sw - 1u, py = py < q.sh ? py : q.sh - 1u;
                    float t[3];
                    wf_hunpack_cpu(buf[q.src + py * q.sw + px], t);
                    d[0] += t[0], d[1] += t[1], d[2] += t[2];
                }
                for (int c = 0; c < 3; c++)
                    d[c] *= 0.25f;
                buf[q.dst + i] = wf_hpack_cpu(d);
            }
            else
            {
                /* 2: across from the level into the temporaries; 3: down from them, weighted, + the rest */
                const bool across = q.mode == 2u;
                float a[3] = {0, 0, 0}, b[3] = {0, 0, 0};
                for (int s = 0; s < 2; s++)
                {
                    if (s == 0 ? !(q.flags & 8u) : !(q.flags & 1u))
                        continue;
                    const float sg = s == 0 ? q.sa : q.sb;
                    int r = (int)ceilf(3.0f * sg);
                    r = r < 1 ? 1 : r > WF_HMAXR ? WF_HMAXR : r;
                    float ws = 0.0f, *acc = s == 0 ? a : b;
                    for (int t = -r; t <= r; t++)
                    {
                        const float w = expf(-0.5f * (float)(t * t) / (sg * sg));
                        ws += w;
                        int xx = (int)x + (across ? t : 0), yy = (int)y + (across ? 0 : t);
                        if (q.flags & 32u) /* 5e: Lab's blurs hold the picture's edge */
                        {
                            xx = xx < 0 ? 0 : xx >= (int)q.dw ? (int)q.dw - 1 : xx;
                            yy = yy < 0 ? 0 : yy >= (int)q.dh ? (int)q.dh - 1 : yy;
                        }
                        if (xx < 0 || yy < 0 || xx >= (int)q.dw || yy >= (int)q.dh)
                            continue; /* outside: 0, still in the weights (film.rs: the bases' zero) */
                        float v[3];
                        wf_hunpack_cpu(buf[(across ? q.src : (s == 0 ? q.ta : q.tb)) + (uint32_t)yy * q.dw + (uint32_t)xx], v);
                        acc[0] += w * v[0], acc[1] += w * v[1], acc[2] += w * v[2];
                    }
                    acc[0] /= ws, acc[1] /= ws, acc[2] /= ws;
                }
                if (across)
                {
                    if (q.flags & 8u)
                        buf[q.ta + i] = wf_hpack_cpu(a);
                    if (q.flags & 1u)
                        buf[q.tb + i] = wf_hpack_cpu(b);
                    continue;
                }
                float o[3] = {0, 0, 0};
                for (int c = 0; c < 3; c++)
                    o[c] = q.ma[c * 4] * a[0] + q.ma[c * 4 + 1] * a[1] + q.ma[c * 4 + 2] * a[2] + q.mb[c * 4] * b[0] +
                           q.mb[c * 4 + 1] * b[1] + q.mb[c * 4 + 2] * b[2];
                if (q.flags & 2u)
                {
                    float d[3];
                    wf_hunpack_cpu(buf[q.src + i], d);
                    for (int c = 0; c < 3; c++)
                        o[c] += q.mi[c * 4] * d[0] + q.mi[c * 4 + 1] * d[1] + q.mi[c * 4 + 2] * d[2];
                }
                if (q.flags & 4u)
                {
                    const uint32_t uw = q.upwh & 0xffffu, uh = q.upwh >> 16;
                    float u[3];
                    wf_hat_cpu(buf, q.up, uw, uh, ((float)x + 0.5f) * (float)uw / (float)q.dw - 0.5f,
                               ((float)y + 0.5f) * (float)uh / (float)q.dh - 0.5f, u);
                    o[0] += u[0], o[1] += u[1], o[2] += u[2];
                }
                buf[q.dst + i] = wf_hpack_cpu(o);
            }
        }
}
/* the composite's streak for output pixel (x, y): its level 0 (temp A) bilinear, in display light (f4_rcas.comp) */
static inline void wf_hstreak_cpu(const uint32_t *buf, uint32_t W, uint32_t H, uint32_t x, uint32_t y, float c[3])
{
    const wf_hlayout L = wf_hlayout_at(W, H);
    wf_hat_cpu(buf, L.ta, L.w[0], L.h[0], ((float)x + 0.5f) * (float)L.w[0] / (float)W - 0.5f,
               ((float)y + 0.5f) * (float)L.h[0] / (float)H - 0.5f, c);
}
/* 5e: the composite's Lab for output pixel (x, y) on display light Ld (after the film colour): the bloom from level 1
 * (bit 12 of the grain word), the halo from level 0 (bit 13), on codes, back as a change of light (wf_hal.glsl wf_lab) */
static inline void wf_hlab_cpu(const uint32_t *buf, uint32_t W, uint32_t H, uint32_t x, uint32_t y, uint32_t word,
                               const float Ld[3], float out[3])
{
    const wf_hlayout L = wf_hlayout_at(W, H);
    float v[3], v1[3], v2[3];
    for (int c = 0; c < 3; c++)
    {
        const float t = wf_to_code(Ld[c]);
        v[c] = v1[c] = t < 254.75f ? t : 254.75f;
    }
    if (word >> 12 & 1u)
    {
        float g[3];
        wf_hat_cpu(buf, L.off[1], L.w[1], L.h[1], ((float)x + 0.5f) * (float)L.w[1] / (float)W - 0.5f,
                   ((float)y + 0.5f) * (float)L.h[1] / (float)H - 0.5f, g);
        wf_lab_bloom_cpu(v, g, (float)(word >> 16 & 255u) * 0.001f, v1);
    }
    for (int c = 0; c < 3; c++)
        v2[c] = v1[c];
    if (word >> 13 & 1u)
    {
        float a[3];
        wf_hat_cpu(buf, L.off[0], L.w[0], L.h[0], ((float)x + 0.5f) * (float)L.w[0] / (float)W - 0.5f,
                   ((float)y + 0.5f) * (float)L.h[0] / (float)H - 0.5f, a);
        for (int c = 0; c < 3; c++)
            v2[c] = wf_lab_glow_cpu(v1[c], 255.0f * a[c]);
    }
    for (int c = 0; c < 3; c++)
        out[c] = Ld[c] + wf_gdelta(v[c], v2[c] - v[c]);
}
/* FILM3: the composite's mist for output pixel (x, y) on the film's light L (x k): the sum in temp B's level 1, x K;
 * Black weighs K by the pixel's own light (wf_hal.glsl wf_mist; the grain word: bits 24..30 K x 100, 31 Black) */
static inline void wf_hmist_cpu(const uint32_t *buf, uint32_t W, uint32_t H, uint32_t x, uint32_t y, uint32_t word,
                                const float L[3], float out[3])
{
    const wf_hlayout Lh = wf_hlayout_at(W, H);
    const float K = (float)(word >> 24 & 127u) * 0.01f;
    float G[3];
    wf_hat_cpu(buf, Lh.tb, Lh.w[1], Lh.h[1], ((float)x + 0.5f) * (float)Lh.w[1] / (float)W - 0.5f,
               ((float)y + 0.5f) * (float)Lh.h[1] / (float)H - 0.5f, G);
    const float Kw = (word >> 31) ? K * wf_mist_w(L) : K;
    for (int c = 0; c < 3; c++)
        out[c] = L[c] * (1.0f - Kw) + K * G[c];
}
/* softlens: the composite's lens softness for output pixel (x, y) on the picture o (display light, before the film):
 * o mixed toward the Gaussian in temp B's level 1 / k by s (f4_rcas.comp; wx_fx.h wx_soft_mix) */
static inline void wf_hsoft_cpu(const uint32_t *buf, uint32_t W, uint32_t H, uint32_t x, uint32_t y, float s, float k,
                                const float o[3], float out[3])
{
    const wf_hlayout Lh = wf_hlayout_at(W, H);
    float G[3];
    wf_hat_cpu(buf, Lh.tb, Lh.w[1], Lh.h[1], ((float)x + 0.5f) * (float)Lh.w[1] / (float)W - 0.5f,
               ((float)y + 0.5f) * (float)Lh.h[1] / (float)H - 0.5f, G);
    for (int c = 0; c < 3; c++)
        out[c] = o[c] + (G[c] / k - o[c]) * s;
}
/* Wrap's composite for output pixel (x, y) on display light Ld (after the film colour and Lab; L0 the pixel's own light
 * before the halation): the blurred mask (level 0, or level 1 with the word's bit 15) past the pixel's own, x the
 * colour (0.40, 0.50, 0.45) x the shadow gate of each code x 255 x the strength (bits 16..23 / 32), added in codes
 * (wf_hal.glsl wf_wrap; film.rs composite HALMODE 3) */
static inline void wf_hwrap_cpu(const uint32_t *buf, uint32_t W, uint32_t H, uint32_t x, uint32_t y, uint32_t word,
                                const float Ld[3], const float L0[3], float out[3])
{
    const wf_hlayout L = wf_hlayout_at(W, H);
    const int l = (word & 0x8000u) ? 1 : 0;
    float m[3];
    wf_hat_cpu(buf, L.off[l], L.w[l], L.h[l], ((float)x + 0.5f) * (float)L.w[l] / (float)W - 0.5f,
               ((float)y + 0.5f) * (float)L.h[l] / (float)H - 0.5f, m);
    const float own = wf_wrap_a_cpu(wf_wrap_mean_cpu(L0)), dm = m[0] - own > 0.0f ? m[0] - own : 0.0f;
    static const float col[3] = {0.40f, 0.50f, 0.45f};
    for (int c = 0; c < 3; c++)
    {
        const float v = wf_to_code(Ld[c]), vv = v < 254.75f ? v : 254.75f;
        float g = 0.491f - 0.507f * atanf(-5.5f * (v / 255.0f - 0.3f));
        g = 1.0f - (g < 0.0f ? 0.0f : g > 1.0f ? 1.0f : g);
        const float d = wf_gdelta(vv, dm * col[c] * g * (255.0f / 32.0f) * (float)(word >> 16 & 255u));
        out[c] = Ld[c] + (d > 0.0f ? d : 0.0f);
    }
}
/* the composite's read for output pixel (x, y): the halo in display light, its luma capped (f4_rcas.comp) */
static inline void wf_hhalo_cpu(const uint32_t *buf, uint32_t W, uint32_t H, uint32_t x, uint32_t y, float c[3])
{
    const uint32_t qw = (W + 3u) / 4u, qh = (H + 3u) / 4u;
    wf_hat_cpu(buf, 0u, qw, qh, ((float)x + 0.5f) * (float)qw / (float)W - 0.5f,
               ((float)y + 0.5f) * (float)qh / (float)H - 0.5f, c);
    const float l = 0.30f * c[0] + 0.59f * c[1] + 0.11f * c[2];
    if (l > WF_HHALCAP)
        for (int i = 0; i < 3; i++)
            c[i] *= WF_HHALCAP / l;
}
