/* wf_k.h - WindyFilm's k, the film's light per unit of the game's picture (c k = 0.18 is middle grey): the CPU side of
 * wf_k.glsl (f4_rcas.comp and f4_hal.comp include that; the host tests run both).
 *
 * Fable's review 12-16 (FABLE-WINDYFILM-K-REVIEW-1216.md, section 3a-c): step 3b's fixed k = 0.30 (b30c1c8) was the
 * colour regression. The first look (f446716) metered every frame to middle grey: k = the chain's exposure x 0.18 /
 * 0.075, the exposure kernel (f4_exp.comp) driving the frame's geometric mean to 0.075 - in the all23 day frames that
 * k is 0.02 - 0.08, so 0.30 put the picture about 3 stops up the film's curve (mids on the film's white: orange skin,
 * olive leaves). At night the chain's exposure pulls k to 30 - 67 and lit skin past the table's top: so auto k again,
 * with a night cap. UBO byte 116 (film_k) carries the mode by its sign, no layout change:
 *   film_k > 0  fixed at film_k (step 3b's way)
 *   film_k == 0 auto, uncapped (f446716 exactly)
 *   film_k < 0  auto, at most -film_k (the default: -WF_K_MAX)
 * Day k (0.02 - 0.31 in every log) sits 3 stops and more under the cap: the day picture is f446716's bit for bit. */
#pragma once
#include <math.h>
#include <stdint.h>

#define WF_K_MAX 2.4f   /* the default night cap: an estimate (one night capture to confirm), tunable without a build */
#define WF_KMAX_DEF 240 /* /data/viceFx/ps5-fg-film-kmax's default, hundredths */
#define WF_KMAX_LIM 1000 /* the file's range, -10.00 .. +10.00 */
#define WF_PRE_EXPOSURE 1.0f /* the block UBO's preExposure (byte 84): fsr4_f4.inc writes {1, 1}; f4_hal.comp has no
                              * block UBO and uses wf_k.glsl's WF_PRE_EXPOSURE, the same 1.0 */
/* wf_k.glsl's wf_k, line for line: ie the exposure state's texel 0 (f4_exp.comp), pre the block's preExposure */
static inline float wf_k_cpu(float film_k, float ie, float pre)
{
    if (film_k > 0.0f)
        return film_k / pre; /* fix 1: as wf_k.glsl */
    const float ka = ie > 0.0f && !isinf(ie) ? ie / pre * (float)(0.18 / 0.075) : 0.0f;
    return film_k < 0.0f ? fminf(ka, -film_k) : ka;
}
/* /data/viceFx/ps5-fg-film-kmax (hundredths; absent: WF_KMAX_DEF) -> byte 116: v > 0 auto capped at v / 100, 0 auto uncapped
 * (the first look as it was), v < 0 fixed at -v / 100 (step 3b's way: -30 = 0.30) */
static inline int wf_kmax_clamp(int v)
{
    return v < -WF_KMAX_LIM ? -WF_KMAX_LIM : v > WF_KMAX_LIM ? WF_KMAX_LIM : v;
}
static inline float wf_kbyte(int v)
{
    v = wf_kmax_clamp(v);
    return v > 0 ? -((float)v / 100.0f) : v < 0 ? (float)(-v) / 100.0f : 0.0f;
}

/* PROMPT-5 steps 5-6 (12-17): A's buffer {A, 1/A, B, 1/B} was not found on the PS5 (the search ran at noon and at night
 * with no film: candidates 0), so k follows the game's own exposure r (the texel at inputs+0x30, g_f4_gx.last[0]) by a
 * curve measured on the console with no film (wf_kmeter.py: k = 0.18 / c, c the picture shown at 18 % of white):
 *     log2 k = WF_KR_A + WF_KR_B log2 r
 * through 10 shots - the .3 balcony (the PC's own place, save "Nay Arnold!") at 06:28, 12:00, 18:28 and 22:28, the Key
 * Lento porch in shade at 12:05 and 18:22 - every shot within 0.26 stop (r 0.00019 .. 1.09, k 0.029 .. 6.3). The PC's
 * A x r x 0.6 at its three hours lies on it within 0.4 stop (noon 0.044 -> 0.044, 18:20 0.99 -> 0.75, 22:00 4.4-5.1 ->
 * 5.9). A day k sits about where the first look's auto k was (0.03 - 0.06); the night k is 2.5x over the old 2.4 cap. */
#define WF_KR_A 2.4883f
#define WF_KR_B 0.5914f
#define WF_KR_RMIN 1e-6f /* r outside the game's range (a bad read): clamped, so k stays inside the table's reach */
#define WF_KR_RMAX 64.0f
static inline float wf_k_curve(float r)
{
    if (!(r > 0.0f) || isinf(r))
        return 0.0f; /* no r: the caller keeps the old k */
    const float rc = r < WF_KR_RMIN ? WF_KR_RMIN : r > WF_KR_RMAX ? WF_KR_RMAX : r;
    return exp2f(WF_KR_A + WF_KR_B * log2f(rc));
}
