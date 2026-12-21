/* wl_view.h - #17 "The lens's own view" (THIET-KE-LENSVIEW-1218.md 3, 4, 6; the PC's glass.rs lens_tan, film.rs
 * 803-831): the view of the measured lens's focal length as one percent of the game's tangent, for the view code's
 * live word (patches/make_xml.py: tan(fov / 2) x word / 100). Pure: no console code, no lens data, no name. Host test:
 * tests/run_wl_view_test.sh.
 *
 * lens_tan = min(36 x anamorphic, 24 x 16/9) x crop x 9/16 / 2 / focal_mm  (tan of half the vertical angle of a 16:9
 * picture cut from the lens's sensor); pct = round(100 x lens_tan / tan(32.79 deg / 2)), 5 .. 300. In play the PC
 * multiplies the title's own tangent by lens_tan / tan(32.79 / 2): the same factor, here to one percent. */
#pragma once
#include <math.h>
#include <stddef.h>
#include <stdint.h>

#define WLV_FILE "/data/viceFx/ps5-fg-lens-view" /* 0 OFF, 1 CINEMATICS ONLY, 2 WHOLE GAME: the row's index */
#define WLV_N 3
#define WLV_PLAY_TAN 0.2942212f /* tan(32.79 deg / 2): wx_fx.h WX_FOV_DEG, the PC's PLAY_VIEW */
#define WLV_PCT_MIN 5
#define WLV_PCT_MAX 300
#define WLV_SENSOR_W 36.0f     /* mm: the sensor's width */
#define WLV_SENSOR_MAXW 42.6667f /* mm: 24 x 16/9, the widest an anamorphic squeeze makes it */
#define WLV_TAN_MAX 0x3fffffu  /* wlv_pack: the tangent x 1e6 in 22 bits (up to 4.19) */

/* a plain number, digits[.digits], and its value */
static inline bool wlv_num(const char *t, size_t n, float *v)
{
    size_t i = 0;
    float w = 0.0f, f = 0.0f, s = 1.0f;
    int wd = 0, fd = 0;
    while (i < n && t[i] >= '0' && t[i] <= '9' && wd < 6)
        w = w * 10.0f + (float)(t[i++] - '0'), wd++;
    if (wd > 0 && i < n && t[i] == '.')
        for (i++; i < n && t[i] >= '0' && t[i] <= '9' && fd < 4; i++, fd++)
            s *= 0.1f, f += (float)(t[i] - '0') * s;
    if (i != n || wd == 0)
        return false;
    *v = w + f;
    return true;
}
/* the focal length in a lens's name (its .wld record's 40 bytes, to a NUL or cap): the LAST plain number whose next
 * word starts with f or T and a digit ("... 58 f2", "... 100 T3.7"); 0: none (no view of its own) */
static inline float wlv_focal_mm(const char *name, size_t cap)
{
    size_t n = 0;
    while (n < cap && name[n])
        n++;
    float focal = 0.0f, prev = 0.0f;
    bool prev_num = false;
    for (size_t i = 0; i < n;)
    {
        while (i < n && name[i] == ' ')
            i++;
        const size_t a = i;
        while (i < n && name[i] != ' ')
            i++;
        if (i == a)
            break;
        const char *w = name + a;
        const size_t len = i - a;
        if (prev_num && len >= 2 && (w[0] == 'f' || w[0] == 'T') && w[1] >= '0' && w[1] <= '9')
            focal = prev;
        prev_num = wlv_num(w, len, &prev);
    }
    return focal;
}
/* tan of half the lens's vertical angle: the focal length (mm), the record's crop (0.1 .. 1), the Anamorphic row x 100
 * (100 none, under 100 as 100); 0 when there is no focal length (<= 1 mm) */
static inline float wlv_tan(float focal_mm, float crop, int ana_x100)
{
    if (!(focal_mm > 1.0f))
        return 0.0f;
    const float c = !(crop >= 0.1f) ? 0.1f : crop > 1.0f ? 1.0f : crop;
    const float ana = ana_x100 > 100 ? (float)ana_x100 * 0.01f : 1.0f;
    const float w = WLV_SENSOR_W * ana < WLV_SENSOR_MAXW ? WLV_SENSOR_W * ana : WLV_SENSOR_MAXW;
    return w * c * 0.28125f / focal_mm; /* 9/16 / 2 */
}
/* the view word for a lens's tangent: 0 none, else 5 .. 300 (% of the game's tangent) */
static inline int wlv_pct(float lens_tan)
{
    if (!(lens_tan > 0.0f) || isinf(lens_tan))
        return 0;
    const float p = floorf(100.0f * lens_tan / WLV_PLAY_TAN + 0.5f);
    return p < (float)WLV_PCT_MIN ? WLV_PCT_MIN : p > (float)WLV_PCT_MAX ? WLV_PCT_MAX : (int)p;
}
/* the FSR4 block's published word: the lens (1 .. 1023) and its tangent x 1e6; 0 none */
static inline uint32_t wlv_pack(int lens, float lens_tan)
{
    if (lens <= 0 || lens > 1023 || !(lens_tan > 0.0f))
        return 0u;
    const float t = lens_tan * 1e6f;
    return (uint32_t)lens << 22 | (t >= (float)WLV_TAN_MAX ? WLV_TAN_MAX : (uint32_t)(t + 0.5f));
}
/* the percent when the pack is the lens that runs now, else 0 (not baked yet, or another lens's) */
static inline int wlv_unpack_pct(uint32_t packed, int lens_now)
{
    if (packed == 0u || lens_now <= 0 || (int)(packed >> 22) != lens_now)
        return 0;
    return wlv_pct((float)(packed & WLV_TAN_MAX) * 1e-6f);
}
/* does the lens's view apply: a view of its own, and WHOLE GAME, or CINEMATICS ONLY under a cinematic camera */
static inline bool wlv_applies(int row, bool cine, int lens_pct)
{
    return lens_pct > 0 && (row == 2 || (row == 1 && cine));
}
/* the view code's live word (third person): the lens's percent where it applies (the PC: it replaces the Third-person
 * view), else the Third-person view's percent */
static inline uint32_t wlv_word(int row, bool cine, int fov_pct, int lens_pct)
{
    return (uint32_t)(wlv_applies(row, cine, lens_pct) ? lens_pct : fov_pct);
}
/* the first-person word (live + 8): the lens's percent where it applies, else 0 (the game's first person as shipped) */
static inline uint32_t wlv_word_fp(int row, bool cine, int lens_pct)
{
    return (uint32_t)(wlv_applies(row, cine, lens_pct) ? lens_pct : 0);
}
/* the row needs the view code at launch */
static inline bool wlv_need_code(int row)
{
    return row == 1 || row == 2;
}
