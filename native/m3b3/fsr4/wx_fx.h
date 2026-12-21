/* wx_fx.h - LENSFX (THIET-KE-LENSFX-1217.md, Fable 12-17): the PC's lens vignette, natural vignetting, chromatic
 * aberration, barrel distortion and radial blur (film.rs composite) in f4_rcas.comp's last pass. The CPU part, no console
 * code: the rows' files and values, the eight floats the render thread puts at UBO bytes 192..223, and mirrors of the
 * shader's sums for the host test (tests/run_wx_fx_test.sh, tests/run_wl_lens_test.sh).
 *
 * UBO (std140, F4_UBO_BYTES 224): fxa at 192 - x barrel K, y chromatic aberration (the row x 0.01: a share of the radius
 * at the corners), z radial blur's length (the row x 0.08), w lens softness's share (softlens, THIET-KE-SOFTLENS-1218.md:
 * the row x 0.01, 0.08..0.18; the render thread zeroes it where the block has no softness passes); fxb at 208 - x lens
 * vignette, y natural vignetting, z tan of half the vertical field of view (0 with natural vignetting OFF), w 0. All
 * zero: the kernel as before. */
#pragma once
#include <math.h>
#include <stdint.h>
#include <string.h>

/* the rows' files, the value x 100; absent = 0 = OFF */
#define WX_FILE_CA "/data/viceFx/ps5-fg-lens-ca"           /* 0, 25, 50, 100, 200 */
#define WX_FILE_VIG "/data/viceFx/ps5-fg-lens-vig"         /* 0, 25, 30, 35, 45 */
#define WX_FILE_NATVIG "/data/viceFx/ps5-fg-lens-natvig"   /* 0, 50, 100 */
#define WX_FILE_RADIAL "/data/viceFx/ps5-fg-lens-radial"   /* 0, 10, 25, 50 */
#define WX_FILE_DISTORT "/data/viceFx/ps5-fg-lens-distort" /* 0, 3, 6, 10 */
#define WX_FILE_SOFT "/data/viceFx/ps5-fg-lens-soft"       /* softlens: 0, 8, 10, 12, 15, 18 */
/* hidden: tan of half the vertical field of view x 1000 (10 .. 50000); absent: the on-foot view at the FOV row */
#define WX_FILE_TANY "/data/viceFx/ps5-fg-lens-tany"
#define WX_FOV_DEG 32.79f /* the game's on-foot vertical field of view (film.rs: 755) */
#define WX_TANY_MIN 10
#define WX_TANY_MAX 50000
/* the rows' largest values x 100 (settings_tab_rows.rs) */
#define WX_CA_MAX 200
#define WX_VIG_MAX 45
#define WX_NATVIG_MAX 100
#define WX_RADIAL_MAX 50
#define WX_DISTORT_MAX 10
#define WX_SOFT_MAX 18

struct wx_rows
{
    int vig, natvig, ca, radial, distort; /* x 100 */
    int soft = 0;                         /* softlens: lens softness x 100 (last, 0 by default: wx_rows{v, n, a, r, d}) */
};
static inline int wx_clamp1(int v, int hi)
{
    return v < 0 ? 0 : v > hi ? hi : v;
}
static inline wx_rows wx_clamp(wx_rows r)
{
    return wx_rows{wx_clamp1(r.vig, WX_VIG_MAX), wx_clamp1(r.natvig, WX_NATVIG_MAX), wx_clamp1(r.ca, WX_CA_MAX),
                   wx_clamp1(r.radial, WX_RADIAL_MAX), wx_clamp1(r.distort, WX_DISTORT_MAX),
                   wx_clamp1(r.soft, WX_SOFT_MAX)};
}
static inline bool wx_rows_eq(const wx_rows &a, const wx_rows &b)
{
    return a.vig == b.vig && a.natvig == b.natvig && a.ca == b.ca && a.radial == b.radial && a.distort == b.distort &&
           a.soft == b.soft;
}
/* tan of half the vertical field of view (v1, section 3): the hidden file's (x 1000) when it holds 10 .. 50000; else the
 * on-foot 32.79 deg at the Field of view row's percent (100 for OFF, or while the view code is not in; outside 10 ..
 * 300: 100) */
static inline float wx_tany(int file_x1000, int fov_pct)
{
    if (file_x1000 >= WX_TANY_MIN && file_x1000 <= WX_TANY_MAX)
        return (float)file_x1000 * 0.001f;
    const int pct = fov_pct >= 10 && fov_pct <= 300 ? fov_pct : 100;
    return tanf(WX_FOV_DEG * (float)pct * 0.01f * (3.14159265f / 180.0f) * 0.5f);
}
/* the eight floats of UBO bytes 192..223 (rows clamped first). Natural vignetting OFF writes tan_y 0 too */
static inline void wx_ubo(const wx_rows &rows, float tany, float out[8])
{
    const wx_rows r = wx_clamp(rows);
    out[0] = (float)r.distort * 0.01f;
    out[1] = (float)r.ca * 0.0001f;
    out[2] = (float)r.radial * 0.0008f;
    out[3] = (float)r.soft * 0.01f;
    out[4] = (float)r.vig * 0.01f;
    out[5] = (float)r.natvig * 0.01f;
    out[6] = r.natvig > 0 ? tany : 0.0f;
    out[7] = 0.0f;
}
/* is anything on: the reads' geometry (barrel, aberration, radial blur), a vignette */
static inline bool wx_geo(const float f[8])
{
    return f[0] > 0.0f || f[1] > 0.0f || f[2] > 0.0f;
}
static inline bool wx_vigs(const float f[8])
{
    return f[4] > 0.0f || f[5] > 0.0f;
}
/* softlens: lens softness asked */
static inline bool wx_soft(const float f[8])
{
    return f[3] > 0.0f;
}

/* ---- O17, the live exposure (THIET-KE-EV-1218.md; the PC's "Exposure (EV)" row, settings.rs 528-552), film ON or
 * OFF: its file holds hundredths of a stop, -200 .. +200; absent = 0 = none. The block carries 2^EV as one float at
 * UBO byte 240 (F4_EV_AT), 0.0 meaning none, and f4_rcas.comp multiplies its last colour by it */
#define WX_FILE_EV "/data/viceFx/ps5-fg-ev"
#define WX_EV_MAX 200
static inline int wx_ev_clamp(int x100)
{
    return x100 < -WX_EV_MAX ? -WX_EV_MAX : x100 > WX_EV_MAX ? WX_EV_MAX : x100;
}
/* the float's bits for byte 240: 0 at 0 EV (the shader's none, as a zero-filled UBO), else 2^EV (+-1, +-2 EV exact) */
static inline uint32_t wx_ev_bits(int x100)
{
    const int x = wx_ev_clamp(x100);
    if (x == 0)
        return 0u;
    const float m = exp2f((float)x / 100.0f);
    uint32_t b;
    memcpy(&b, &m, sizeof b);
    return b;
}

/* ---- mirrors of f4_rcas.comp (the host tests) ---- */
/* the radius^2 from the middle: 0 there, 1 at the corners (film.rs rn2) */
static inline float wx_rn2(float u, float v, float asp)
{
    const float x = (u - 0.5f) * asp, y = v - 0.5f;
    return (x * x + y * y) / (0.25f * (asp * asp + 1.0f));
}
/* barrel distortion: where the picture comes from at (u, v), the corners kept */
static inline void wx_barrel(float u, float v, float asp, float K, float out[2])
{
    const float m = (1.0f + K * wx_rn2(u, v, asp)) / (1.0f + K);
    out[0] = 0.5f + (u - 0.5f) * m, out[1] = 0.5f + (v - 0.5f) * m;
}
/* the reads at a pixel (uv its place, uvd where its picture comes from, w x h the output): how many, and amt - the
 * radial blur's length negated (amt < 0) or the colour's spread (the lens's curve lens_amt when lensed, + the
 * aberration) */
static inline int wx_reads(float u, float v, float ud, float vd, float w, float h, const float f[8], bool lensed,
                           float lens_amt, float *amt)
{
    const float asp = w / h, rn = sqrtf(wx_rn2(u, v, asp));
    const float dx = (ud - 0.5f) * w, dy = (vd - 0.5f) * h, far = sqrtf(dx * dx + dy * dy);
    *amt = 0.0f;
    if (f[2] > 0.0f)
    {
        const float t = (rn - 0.25f) / 0.75f;
        *amt = -f[2] * (t < 0.0f ? 0.0f : t > 1.0f ? 1.0f : t);
        const int n = (int)ceilf(-*amt * far / 1.5f) + 1;
        return n < 1 ? 1 : n > 16 ? 16 : n;
    }
    if (lensed || f[1] > 0.0f)
    {
        *amt = (lensed ? lens_amt : 0.0f) + f[1] * rn;
        const int n = (int)ceilf(*amt * far * 1.4f) + 1;
        return n < 2 ? 1 : n < 5 ? 5 : n > 9 ? 9 : n;
    }
    return 1;
}
/* read k of n: its place and its weights (r, g, b). The radial blur: along the radius inwards, weights 1; the colour:
 * wl_glass.glsl wl_ca_at */
static inline void wx_read_at(float ud, float vd, float amt, int k, int n, float at[2], float wt[3])
{
    wt[0] = wt[1] = wt[2] = 1.0f;
    at[0] = ud, at[1] = vd;
    if (n <= 1)
        return;
    if (amt < 0.0f)
    {
        const float m = 1.0f + amt * ((float)k + 0.5f) / (float)n;
        at[0] = 0.5f + (ud - 0.5f) * m, at[1] = 0.5f + (vd - 0.5f) * m;
        return;
    }
    const float t = (float)k / (float)(n - 1) * 2.0f - 1.0f;
    const auto sat = [](float x) { return x < 0.0f ? 0.0f : x > 1.0f ? 1.0f : x; };
    wt[0] = sat(t * 0.5f + 0.5f) + 0.001f, wt[1] = 1.0f - fabsf(t) + 0.001f, wt[2] = sat(-t * 0.5f + 0.5f) + 0.001f;
    const float m = 1.0f + amt * t;
    at[0] = 0.5f + (ud - 0.5f) * m, at[1] = 0.5f + (vd - 0.5f) * m;
}
/* softlens: the picture o mixed toward the blurred light G (x k) by the share s (f4_rcas.comp: mix(o, G / k, s)) */
static inline void wx_soft_mix(const float o[3], const float G[3], float k, float s, float out[3])
{
    for (int c = 0; c < 3; c++)
        out[c] = o[c] + (G[c] / k - o[c]) * s;
}
/* the two vignettes' factor at (u, v) (f4_rcas.comp fx_vig): natural, cos^4 of the angle off the axis; the lens's,
 * 1 - amount x the radius^2 */
static inline float wx_vig(float u, float v, float asp, const float f[8])
{
    const float tx = (u * 2.0f - 1.0f) * f[6] * asp, ty = (v * 2.0f - 1.0f) * f[6];
    const float c2 = 1.0f / (1.0f + tx * tx + ty * ty);
    const float l = 1.0f - f[4] * wx_rn2(u, v, asp);
    return (1.0f + (c2 * c2 - 1.0f) * f[5]) * (l < 0.0f ? 0.0f : l > 1.0f ? 1.0f : l);
}
