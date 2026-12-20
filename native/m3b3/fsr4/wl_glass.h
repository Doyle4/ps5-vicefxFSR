/* wl_glass.h - the owner's measured lenses (WINDYLENS) for the PS5: windylens.wld -> one lens's table for wl_glass.glsl.
 * A port of the PC's glass.rs (pc-source/glass.rs); every table compared with the PC's own (test_wl_glass.cpp).
 * No console code, no run-time initialisation, no allocation: the caller reads the file (1 853 072 bytes, fits a
 * scratch block on the worker) and gives the room for the table (WLG_BYTES = 134 144).
 *
 * PRIVATE: windylens.wld is read from the console's /data at run time. Never compiled in, committed or released.
 *
 * The table: 128 x 131 texels of four halves, a texel = two words (packHalf2x16(rg), packHalf2x16(ba)), row after row:
 *   rows 0-127  r: the bokeh's map (1 = its mean light)
 *   row 128     r: the edge blur's radius in picture widths, g: the lateral colour over the radius
 *   row 129     rgb: the light left, with its tint
 *   row 130     texel 0: k1, k2, scale, 1 (a lens is on); texel 1: the map's box (middle x y, half sides x y);
 *               texel 2: the box's sides over the longer one, the gain over 1, the opening;
 *               texel 3: how much an anamorphic over the lens stretched the picture sideways, 1 none
 * Without the depth of field only rows 128-130 are needed (3 072 bytes: WLG_CURVES_AT on). */
#pragma once
#include <math.h>
#include <stdint.h>
#include <string.h>

#define WLG_SIDE 128
#define WLG_ROWS (WLG_SIDE + 3)
#define WLG_WORDS (WLG_SIDE * WLG_ROWS * 2)
#define WLG_BYTES (WLG_WORDS * 4)
#define WLG_CURVES_AT (WLG_SIDE * WLG_SIDE * 2) /* the first word of row 128 */
#define WLG_WIDE 3840.0f                        /* the file's pixels are of a picture this wide */
#define WLG_HALF_DIAGONAL 21.633f               /* mm: the distortion's r = 1 */

struct wlg_file
{
    const uint8_t *b;
    uint32_t lenses, maps, n; /* n: a curve's samples */
};
static inline uint32_t wlg_u(const uint8_t *p)
{
    uint32_t v;
    memcpy(&v, p, 4);
    return v; /* little endian, as the file */
}
static inline float wlg_f(const uint8_t *p)
{
    float v;
    memcpy(&v, p, 4);
    return v;
}
/* false: not the file this expects (nothing is used then) */
static inline bool wlg_open(wlg_file &f, const uint8_t *bytes, uint64_t size)
{
    f.b = nullptr, f.lenses = f.maps = f.n = 0;
    if (!bytes || size < 16 || memcmp(bytes, "WLD1", 4) != 0)
        return false;
    const uint32_t l = wlg_u(bytes + 4), m = wlg_u(bytes + 8), n = wlg_u(bytes + 12);
    if (l < 1 || l > 1000 || m < 1 || m > 1000 || n < 2 || n > 1024)
        return false;
    const uint64_t each = 40 + 48 + 24ull * n;
    if (size != 16 + l * each + (uint64_t)m * WLG_SIDE * WLG_SIDE)
        return false;
    for (uint32_t i = 0; i < l; i++)
        for (uint64_t k = 40; k < each; k += 4)
        {
            const float v = wlg_f(bytes + 16 + i * each + k);
            if (!(v > -1e30f && v < 1e30f))
                return false;
        }
    f.b = bytes, f.lenses = l, f.maps = m, f.n = n;
    return true;
}
static inline const uint8_t *wlg_lens(const wlg_file &f, uint32_t lens) /* lens: 1 on, as in list.tsv */
{
    return f.b && lens >= 1 && lens <= f.lenses ? f.b + 16 + (uint64_t)(lens - 1) * (88 + 24ull * f.n) : nullptr;
}
/* the name (UTF-8, at most 39 bytes), "" for none */
static inline void wlg_name(const wlg_file &f, uint32_t lens, char out[41])
{
    const uint8_t *p = wlg_lens(f, lens);
    memset(out, 0, 41);
    if (p)
        memcpy(out, p, 40);
}
static inline float wlg_clamp(float v, float lo, float hi)
{
    return v < lo ? lo : v > hi ? hi : v;
}
/* curve c: 0 the light, 1 the edge blur, 2 the lateral colour, 3-5 the tint r g b */
static inline float wlg_at(const wlg_file &f, const uint8_t *lens, int c, float x)
{
    const float p = wlg_clamp(x, 0.f, 1.f) * (float)(f.n - 1);
    uint32_t i = (uint32_t)p;
    if (i > f.n - 2)
        i = f.n - 2;
    const uint8_t *q = lens + 88 + 4ull * ((uint64_t)c * f.n + i);
    const float a = wlg_f(q), b = wlg_f(q + 4);
    return a + (b - a) * (p - (float)i);
}
/* the PC's film.rs half(): to the nearest, small values to 0 */
static inline uint32_t wlg_half(float v)
{
    uint32_t b;
    memcpy(&b, &v, 4);
    const uint32_t sign = b >> 16 & 0x8000u;
    const int32_t e = (int32_t)(b >> 23 & 255u) - 127 + 15;
    const uint32_t m = b & 0x7fffffu;
    if (e <= 0)
        return sign;
    if (e >= 31)
        return sign | 0x7bffu;
    const uint32_t h = ((uint32_t)e << 10 | m >> 13) + (m >> 12 & 1u);
    return sign | (h < 0x7bffu ? h : 0x7bffu);
}
static inline void wlg_put(uint32_t *t, int x, int y, float r, float g, float b, float a)
{
    uint32_t *p = t + 2 * (y * WLG_SIDE + x);
    p[0] = wlg_half(r) | wlg_half(g) << 16;
    p[1] = wlg_half(b) | wlg_half(a) << 16;
}
/* the table of one lens. amount: percent (25 .. 200). fstop: the depth of field's, 0 with the depth of field off (the
 * lens then is wide open). width, height: the picture's. squeeze: an anamorphic over the lens, 1 (none), 1.33, 1.5, 1.8, 2.
 * false: no such lens, t is not touched */
static inline bool wlg_bake(const wlg_file &f, uint32_t lens, uint32_t amount, float fstop, uint32_t width,
                            uint32_t height, uint32_t t[WLG_WORDS], float squeeze = 1.f)
{
    const uint8_t *l = wlg_lens(f, lens);
    if (!l || amount == 0 || width == 0 || height == 0)
        return false;
    const float own = wlg_f(l + 40) > 0.5f ? wlg_f(l + 40) : 0.5f, crop = wlg_clamp(wlg_f(l + 44), 0.1f, 1.f);
    const float k1 = wlg_f(l + 48), k2 = wlg_f(l + 52);
    const float blur = fmaxf(wlg_f(l + 56), 0.f), fringe = fmaxf(wlg_f(l + 60), 0.f);
    const float vig = wlg_clamp(wlg_f(l + 68), 0.f, 1.f), cast = wlg_clamp(wlg_f(l + 72), 0.f, 1.f);
    uint32_t mi = (uint32_t)fmaxf(wlg_f(l + 76), 0.f);
    if (mi > f.maps - 1)
        mi = f.maps - 1;
    const uint8_t *map = f.b + 16 + (uint64_t)f.lenses * (88 + 24ull * f.n) + (uint64_t)mi * WLG_SIDE * WLG_SIDE;
    /* the opening and the shape, kept in thousandths as the PC does */
    const float op = fstop > 0.f ? fminf(own / fmaxf(fstop, 0.1f), 1.f) : 1.f;
    const float open = roundf(op * 1000.f) * 1e-3f;
    uint32_t asp = (uint32_t)(1000ull * width / height);
    const float aspect = (float)(asp > 100 ? asp : 100) * 1e-3f, much = (float)amount * 0.01f;

    /* the map: its box, the level that is 1, the gain of what is over it */
    int top = 1;
    for (int i = 0; i < WLG_SIDE * WLG_SIDE; i++)
        top = map[i] > top ? map[i] : top;
    int lo[2] = {WLG_SIDE, WLG_SIDE}, hi[2] = {0, 0};
    float sum = 0.f, count = 0.f;
    for (int i = 0; i < WLG_SIDE * WLG_SIDE; i++)
        if ((float)map[i] > 0.05f * (float)top)
        {
            const int c[2] = {i % WLG_SIDE, i / WLG_SIDE};
            for (int k = 0; k < 2; k++)
            {
                lo[k] = c[k] < lo[k] ? c[k] : lo[k];
                hi[k] = c[k] + 1 > hi[k] ? c[k] + 1 : hi[k];
            }
            sum += (float)map[i];
            count += 1.f;
        }
    float bx[4] = {64.f, 64.f, 64.f, 64.f}, one = 1.f, gain = 1.f;
    if (count > 0.f)
    {
        one = sum / count;
        float held = 0.f, all = 0.f;
        for (int i = 0; i < WLG_SIDE * WLG_SIDE; i++)
        {
            const float m = (float)map[i] / one;
            held += fminf(m, 1.f);
            all += m;
        }
        gain = held / fmaxf(all, 1e-6f);
        bx[0] = 0.5f * (float)(lo[0] + hi[0]), bx[1] = 0.5f * (float)(lo[1] + hi[1]);
        bx[2] = 0.5f * (float)(hi[0] - lo[0]), bx[3] = 0.5f * (float)(hi[1] - lo[1]);
    }
    memset(t, 0, WLG_BYTES);
    for (int i = 0; i < WLG_SIDE * WLG_SIDE; i++)
        t[2 * i] = wlg_half((float)map[i] / one);

    /* the curves */
    const float rc = 0.5f * sqrtf(1.f + 1.f / (aspect * aspect)); /* the corner's radius in picture widths */
    const float px = much / (WLG_WIDE * crop);
    const float centre = fmaxf(wlg_at(f, l, 0, 0.f), 0.01f);
    for (int i = 0; i < WLG_SIDE; i++)
    {
        const float h = (float)i / (float)(WLG_SIDE - 1), x = h * crop;
        wlg_put(t, i, 128, 0.5f * blur * px * open * wlg_at(f, l, 1, x),
                fminf(0.5f * fringe * px * wlg_at(f, l, 2, x) / (fmaxf(h, 1.f / 127.f) * rc), 0.05f), 0.f, 0.f);
        const float light = powf(wlg_clamp(wlg_at(f, l, 0, x) / centre, 0.f, 1.f), vig * much * open);
        float c[3];
        for (int k = 0; k < 3; k++)
            c[k] = light * powf(wlg_clamp(wlg_at(f, l, 3 + k, x), 0.1f, 2.f), cast * much);
        wlg_put(t, i, 129, c[0], c[1], c[2], 0.f);
    }

    /* the distortion: the corners are kept, the middle enlarged by at most 1.35 */
    float r2 = rc * 36.f / WLG_HALF_DIAGONAL * crop;
    r2 *= r2;
    float a = k1 * r2 * much, b = k2 * r2 * r2 * much, most = 1.f;
    for (int i = 0; i <= 64; i++)
    {
        const float r = ((float)i / 64.f) * ((float)i / 64.f);
        most = fmaxf(most, 1.f + a * r + b * r * r);
    }
    const float less = fminf(0.35f / fmaxf(most - 1.f, 1e-6f), 1.f);
    a *= less, b *= less, most = 1.f + (most - 1.f) * less;
    wlg_put(t, 0, 130, a, b, 1.f / most, 1.f);
    wlg_put(t, 1, 130, bx[0], bx[1], bx[2], bx[3]);
    const float lng = fmaxf(bx[2], bx[3]);
    wlg_put(t, 2, 130, bx[2] / lng, bx[3] / lng, gain, open);
    wlg_put(t, 3, 130, roundf(fmaxf(squeeze, 1.f) * 1000.f) * 1e-3f, 0.f, 0.f, 0.f);
    return true;
}
