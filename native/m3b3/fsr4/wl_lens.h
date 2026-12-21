/* wl_lens.h - Step A of the PS5 lens (the lighting handoff HANDOFF-PS5-LENS-DOF-TUTEST-1217.md, section 3): the measured
 * lens without blur in the block after the upscaler (FSR4's last pass, or after the game's TAA: FILM-TAA). What the
 * worker needs around wl_glass.h (the PC's glass.rs, ported and checked
 * there), no console code: the rows' files and their values, one lens taken out of windylens.wld, its table baked, the
 * last pass's word. Host-tested: tests/run_wl_lens_test.sh.
 *
 * PRIVATE: windylens.wld (and list.tsv) are read from /data/viceFx/ps5-fg-lens/ at run time. Never compiled in, committed or
 * released; no lens name or number of the file is in this code.
 *
 * The last pass needs rows 128-130 of a lens's table only (3 072 bytes, wl_glass.glsl WL_CURVES_ONLY). The worker keeps
 * two of them in one buffer (binding 7 of f4_rcas.comp), bakes the next into the half not in use and flips a bit, as
 * f4_film_poll does with the film's tables. Not to read 1.85 MB at every change, only the lens's own record and its map
 * are read (forward, never seeking): wl_mini_read makes a file of one lens whose bake is the whole file's bit for bit. */
#pragma once
#include "wl_glass.h"
#include <stddef.h>

#define WL_DIR "/data/viceFx/ps5-fg-lens"
#define WL_FILE WL_DIR "/windylens.wld"
/* trioplan (notes-2/trioplan FABLE-TRIOPLAN-DESIGN.md 3.1-3.2): the extra lenses' file, PRIVATE as windylens.wld (made
 * by a private tool, never in a repository): the same WLD1 format, its own curve length. Lens number n >= WL_X_BASE is
 * its record n - WL_X_BASE + 1 (up to WFL_MAX, 160); the owner's file keeps 1 .. WL_X_BASE - 1. Without the file a
 * number over 144 goes to windylens.wld as before (and is refused there). Two of its record's floats have a meaning in
 * this file only: +80 the map's kind (wl_map_pack, 0..3) and +84 the lens's own Bokeh boost (0..8); whatever the
 * owner's packer left there in windylens.wld keeps meaning nothing */
#define WL_XFILE WL_DIR "/extra.wld"
#define WL_X_BASE 145
#ifdef WFL_X_BASE
static_assert(WFL_X_BASE == WL_X_BASE && WL_X_BASE > 112 && WL_X_BASE <= WFL_MAX, "the menu's extra numbers are the worker's");
#endif
/* the record of lens number `lens` in its file (extra: in WL_XFILE) */
static inline uint32_t wl_x_rec(int lens, bool extra)
{
    return extra ? (uint32_t)(lens - WL_X_BASE + 1) : (uint32_t)lens;
}
#define WL_FLAG_ID "/data/viceFx/ps5-fg-lens-id"   /* the lens: its number in list.tsv, 1..n ON; <= 0 OFF (the menu keeps it negative) */
#define WL_FLAG_ANA "/data/viceFx/ps5-fg-lens-ana" /* the anamorphic over it, x 100: 100 (none), 133, 150, 180, 200 */
#define WL_FLAG_AMT "/data/viceFx/ps5-fg-lens-amt" /* how much of the lens, %: 25, 50, 75, 100, 150, 200 */
#define WL_ANA_DEF 100
#define WL_AMT_DEF 100
#define WL_AMT_MIN 25
#define WL_AMT_MAX 200
#define WL_HALF_WORDS (3u * WLG_SIDE * 2u)   /* rows 128-130: 384 texels of two words */
#define WL_HALF_BYTES (WL_HALF_WORDS * 4u) /* 3 072 */
#define WL_REC_MAX (88u + 24u * 1024u)     /* a lens's record with the longest curves wlg_open takes */
#define WL_MINI_MAX (16u + WL_REC_MAX + WLG_SIDE * WLG_SIDE)
#define WL_MAP_BYTES (WLG_SIDE * WLG_SIDE)
/* the last pass's word: UBO byte 100 bits 21 (a lens is on) and 22 (its half); f4_rcas.comp masks the grade with 0x1fffff */
#define WL_WORD_ON 0x200000u
#define WL_WORD_HALF 0x400000u
/* Step B, the depth of field's two RCAS passes (wd_dof.h wd_split_ubo): bit 23, the picture in the output is bent already
 * (the last pass: no warp, no lateral colour, no history read; the light and its tint still fall off); bit 24, no light
 * fall-off in this pass (the first pass) */
#define WL_WORD_FLAT 0x00800000u
#define WL_WORD_NOLIGHT 0x01000000u
static_assert(((WL_WORD_ON | WL_WORD_HALF | WL_WORD_FLAT | WL_WORD_NOLIGHT) & 0x1fffffu) == 0u &&
                  ((WL_WORD_ON | WL_WORD_HALF | WL_WORD_FLAT | WL_WORD_NOLIGHT) & 0xe0000000u) == 0u &&
                  ((WL_WORD_ON | WL_WORD_HALF) & (WL_WORD_FLAT | WL_WORD_NOLIGHT)) == 0u,
              "the lens bits stay clear of the grade (0x1fffff) and of bits 29-31 (2e, 2c, the split)");
static_assert(WL_HALF_WORDS * 4u == 3072u && WLG_CURVES_AT + WL_HALF_WORDS == WLG_WORDS, "rows 128-130 are the table's end");

static inline uint32_t wl_word(bool on, int half)
{
    return on ? WL_WORD_ON | (half ? WL_WORD_HALF : 0u) : 0u;
}
static inline int wl_amt_clamp(int a)
{
    return a < WL_AMT_MIN ? WL_AMT_MIN : a > WL_AMT_MAX ? WL_AMT_MAX : a;
}
/* the anamorphic row's values; anything else goes to the nearest of them (under 1.165: none) */
static inline int wl_ana_clamp(int a)
{
    return a < 117 ? 100 : a < 142 ? 133 : a < 165 ? 150 : a < 190 ? 180 : 200;
}
/* a bake: the lens (1..), the amount %, the anamorphic x 100, the picture's width over its height in thousandths (all
 * wlg_bake takes of the size), G4 (lensstop-1218): the Aperture row (0 AS THE LENS, else the f-number x 100) - the
 * lens stops down with it as on the PC (glass.rs Key::new, film.rs fstop()) */
struct wl_key
{
    int lens, amt, ana;
    uint32_t asp;
    int stop;
};
static inline bool wl_key_eq(const wl_key &a, const wl_key &b)
{
    return a.lens == b.lens && a.amt == b.amt && a.ana == b.ana && a.asp == b.asp && a.stop == b.stop;
}
/* G4: the Aperture row for the bake - 0 (AS THE LENS) wide open; else its f-number, never under 0.7 (film.rs fstop()).
 * wlg_bake opens min(the lens's own / it, 1): a row wider than the lens is wide open. Not wd_stop(): for AS THE LENS
 * that is max(own, 0.7), which would stop a lens whose own stop is under 0.7 down */
static inline float wl_fstop(int stop)
{
    return stop <= 0 ? 0.f : fmaxf((float)stop * 0.01f, 0.7f);
}
static inline uint32_t wl_asp(uint32_t w, uint32_t h)
{
    if (w == 0u || h == 0u)
        return 1777u;
    const uint64_t a = 1000ull * w / h;
    return a < 100u ? 100u : a > 10000u ? 10000u : (uint32_t)a;
}

/* windylens.wld's header against its size: the same rules as wlg_open (without its look at every float, which the one-lens
 * file gets) */
struct wl_head
{
    uint32_t lenses, maps, n;
    uint64_t each; /* a record's bytes */
};
static inline const char *wl_head_check(const uint8_t h[16], uint64_t size, wl_head &o)
{
    o = wl_head{0, 0, 0, 0};
    if (memcmp(h, "WLD1", 4) != 0)
        return "not a lens file (no WLD1)";
    const uint32_t l = wlg_u(h + 4), m = wlg_u(h + 8), n = wlg_u(h + 12);
    if (l < 1 || l > 1000 || m < 1 || m > 1000 || n < 2 || n > 1024)
        return "its counts are out of range";
    const uint64_t each = 40 + 48 + 24ull * n;
    if (size != 16 + l * each + (uint64_t)m * WL_MAP_BYTES)
        return "its size is not what its header says";
    o = wl_head{l, m, n, each};
    return nullptr;
}
/* the map a record asks for, clamped as wlg_bake clamps it */
static inline uint32_t wl_rec_map(const wl_head &h, const uint8_t *rec)
{
    uint32_t mi = (uint32_t)fmaxf(wlg_f(rec + 76), 0.f);
    return mi > h.maps - 1 ? h.maps - 1 : mi;
}
/* trioplan: an extra.wld record's map kind (+80; wl_map_pack's WM_KIND_*), for WL_XFILE's records only. After the bake
 * (wlg_open took every float as finite) */
static inline uint32_t wl_x_kind(const uint8_t *rec)
{
    return (uint32_t)wlg_clamp(wlg_f(rec + 80), 0.f, 3.f);
}
/* trioplan 3: an extra.wld record's own Bokeh boost (+84, the PC's lens boost; 0..8), for WL_XFILE's records only */
static inline float wl_x_boost(const uint8_t *rec)
{
    return wlg_clamp(wlg_f(rec + 84), 0.f, 8.f);
}
/* the one refusal of wl_mini_read that is about the lens asked for and not about the file: the menu keeps its lens rows
 * open after it (wf_menu.h g_wl_live_ok stays 1), as after a lens whose own values are refused (wl_bake_curves) */
#define WL_WHY_NO_LENS "no lens of that number in the file"
static inline bool wl_why_whole_file(const char *why)
{
    return why && strcmp(why, WL_WHY_NO_LENS) != 0;
}
/* one lens of the file, read forward by rd(void *dst, size_t n) -> bool (dst null: skip n bytes), into out
 * (WL_MINI_MAX): a file of that lens alone and its map, whose lens 1 bakes as `lens` of the whole file. null: done,
 * *bytes its size; else why not (out is then not a file) - every reason but WL_WHY_NO_LENS refuses the whole file */
template <class R>
static inline const char *wl_mini_read(R &&rd, uint64_t size, uint32_t lens, uint8_t *out, uint64_t *bytes)
{
    *bytes = 0;
    uint8_t h[16];
    wl_head hd;
    if (size < 16 || !rd(h, 16))
        return "shorter than its header";
    if (const char *bad = wl_head_check(h, size, hd))
        return bad;
    if (lens < 1 || lens > hd.lenses)
        return WL_WHY_NO_LENS;
    if (hd.each > WL_REC_MAX)
        return "a record too long";
    uint8_t *const rec = out + 16;
    if (!rd(nullptr, (size_t)((lens - 1u) * hd.each)) || !rd(rec, (size_t)hd.each))
        return "the lens's record could not be read";
    const uint32_t mi = wl_rec_map(hd, rec);
    if (!rd(nullptr, (size_t)((hd.lenses - lens) * hd.each + (uint64_t)mi * WL_MAP_BYTES)) ||
        !rd(rec + hd.each, WL_MAP_BYTES))
        return "the lens's map could not be read";
    const uint32_t one = 1u;
    memcpy(out, "WLD1", 4);
    memcpy(out + 4, &one, 4);
    memcpy(out + 8, &one, 4);
    memcpy(out + 12, &hd.n, 4);
    *bytes = 16 + hd.each + WL_MAP_BYTES;
    return nullptr;
}
/* rows 128-130 of the lens of a one-lens file (or of lens `lens` of a whole file) at key k; tmp: WLG_WORDS words */
static inline const char *wl_bake_curves(const uint8_t *file, uint64_t bytes, uint32_t lens, const wl_key &k,
                                         uint32_t *tmp, uint32_t out[WL_HALF_WORDS])
{
    wlg_file f;
    if (!wlg_open(f, file, bytes))
        return "refused by wlg_open (a value not finite, or not the file)";
    if (!wlg_bake(f, lens, (uint32_t)wl_amt_clamp(k.amt), wl_fstop(k.stop), k.asp, 1000u, tmp,
                  (float)wl_ana_clamp(k.ana) * 0.01f))
        return "no such lens";
    memcpy(out, tmp + WLG_CURVES_AT, WL_HALF_BYTES);
    return nullptr;
}

/* a half of the table back to floats (for the log and the tests) */
static inline float wl_half_f(uint32_t h)
{
    const uint32_t s = (h & 0x8000u) << 16, e = h >> 10 & 31u, m = h & 1023u;
    uint32_t b;
    if (e == 0u)
        b = s; /* wlg_half writes no subnormals */
    else if (e == 31u)
        b = s | 0x7f800000u | m << 13;
    else
        b = s | (e + 112u) << 23 | m << 13;
    float v;
    memcpy(&v, &b, 4);
    return v;
}
/* texel x of row y (128..130) of the curves, channel c (0 r .. 3 a) */
static inline float wl_cv(const uint32_t c3[WL_HALF_WORDS], int x, int y, int c)
{
    const uint32_t w = c3[2 * ((y - 128) * WLG_SIDE + x) + (c >> 1)];
    return wl_half_f(c & 1 ? w >> 16 : w & 0xffffu);
}
/* trioplan 4 (notes-2/trioplan FABLE-TRIOPLAN-DESIGN.md 3.5): do a lens's baked curves change no pixel in the last
 * pass - row 128 (the edge blur, the lateral colour) 0, row 129 (the light and its tint) 1, row 130 texel 0 (the
 * distortion a, b and 1 / most) (0, 0, 1) and texel 3 (the anamorphic's squeeze) 1. From the baked half itself: no flag
 * in the file, never true for a lens that bends or shades (every measured lens) */
static inline bool wl_curves_flat(const uint32_t c3[WL_HALF_WORDS])
{
    for (int x = 0; x < (int)WLG_SIDE; x++)
        if (wl_cv(c3, x, 128, 0) != 0.f || wl_cv(c3, x, 128, 1) != 0.f || wl_cv(c3, x, 129, 0) != 1.f ||
            wl_cv(c3, x, 129, 1) != 1.f || wl_cv(c3, x, 129, 2) != 1.f)
            return false;
    return wl_cv(c3, 0, 130, 0) == 0.f && wl_cv(c3, 0, 130, 1) == 0.f && wl_cv(c3, 0, 130, 2) == 1.f &&
           wl_cv(c3, 3, 130, 0) == 1.f;
}
/* dofmap (FABLE-DOFMAP-DESIGN.md 2.2): the lens's bokeh map for the depth of field's gather (f4_dofg.comp binding 7). A
 * half: WM_HEAD header words, then 128 x 128 words, word y * 128 + x the bytes of texels (x, y), (x + 1, y), (x, y + 1),
 * (x + 1, y + 1) from its low byte up (one bilinear footprint a read; row and column 127 are 0, read through 126).
 * Header (floats but the lens): the box (middle x y, half sides x y, texels), e x y ((sides - 1) x the opening: the
 * kernel's scale is 1 + e min(l, 1)), 1 / one, the reach (radii beyond which the map is 0), the gain, the lens */
#define WM_HEAD 16u
#define WM_HALF_WORDS (WM_HEAD + WLG_SIDE * WLG_SIDE) /* 16 400 */
#define WM_HALF_BYTES (WM_HALF_WORDS * 4u)            /* 65 600 */
#define WM_BYTES (2u * WM_HALF_BYTES)                 /* 131 200: two halves, as the curves */
#define WM_W_BOX 0u
#define WM_W_E 4u
#define WM_W_IONE 6u
#define WM_W_REACH 7u
#define WM_W_GAIN 8u
#define WM_W_LENS 9u
/* trioplan (notes-2/trioplan FABLE-TRIOPLAN-DESIGN.md 3.2, 5.4): word 10, 1 when the map is the same along every radius
 * of a square box (a modelled round map: the gather may skip the turn); 0 for every measured lens */
#define WM_W_ROUND 10u
/* wl_map_pack's kind (a record of the extra lenses' file only; 0 for the owner's): bit 0 a light map - `one` is 1, so
 * the cover is 1 wherever the map is not 0 and the bytes are the light, the gain making their mean 1 (the PC preset's
 * own rule: a profile under the disc, mean 1); bit 1 round (WM_W_ROUND) */
#define WM_KIND_LIGHT 1u
#define WM_KIND_ROUND 2u
static_assert(WM_HALF_WORDS == 16400u && WM_BYTES == 131200u, "the map's table: 2 x 65 600 bytes");
#ifdef WD_WM_HALF_WORDS
static_assert(WD_WM_HEAD == WM_HEAD && WD_WM_HALF_WORDS == WM_HALF_WORDS, "wd_dof.h's map sizes are wl_lens.h's");
#endif
/* the half for `lens` from its map's bytes and its baked curves (rows 128-130: box, sides, gain and the opening are the
 * table's own half floats; `one` is recomputed from the bytes as wlg_bake does). Every word of out is written. false:
 * no map (no texel over 5 % of the top, a half side under 0.5, a header value not finite) - the half is then 0 but
 * its lens word, and the gather keeps round bokeh. kind (WM_KIND_*): 0 every word as before; WM_KIND_LIGHT `one` = 1
 * (1 / one 1.0, the gain = the texels not 0 over the bytes' sum, both from the bytes: the measured rule would leave a
 * soap bubble's centre under its cover and the rim dimmer than the centre, FABLE-TRIOPLAN-DESIGN.md 2.2); WM_KIND_ROUND
 * word 10 = 1. Box and reach are kind 0's */
static inline bool wl_map_pack(const uint8_t map[WL_MAP_BYTES], const uint32_t c3[WL_HALF_WORDS], uint32_t lens,
                               uint32_t out[WM_HALF_WORDS], uint32_t kind = 0u)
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
    /* the reach: the farthest texel that is not 0, + 1 texel each way for the bilinear footprint; the field's scale
     * only shrinks the bokeh, so the bound holds everywhere */
    float reach = 0.f;
    for (int y = 0; y < S; y++)
        for (int x = 0; x < S; x++)
            if (map[y * S + x])
            {
                const float u = (fabsf((float)x + 0.5f - h[0]) + 1.f) / h[2], v = (fabsf((float)y + 0.5f - h[1]) + 1.f) / h[3];
                reach = fmaxf(reach, sqrtf(u * u + v * v));
            }
    h[7] = reach;
    if (kind & WM_KIND_LIGHT)
    {
        float nz = 0.f, all = 0.f; /* exact: at most 16 384 and 4 177 920, under 2^24 */
        for (int i = 0; i < S * S; i++)
            nz += map[i] ? 1.f : 0.f, all += (float)map[i];
        if (!(all > 0.f))
            return false;
        h[6] = 1.f, h[8] = nz / all;
    }
    for (int c = 0; c < 9; c++)
        if (!(h[c] > -1e30f && h[c] < 1e30f))
            return false;
    for (int c = 0; c < 9; c++)
        memcpy(&out[c], &h[c], 4);
    out[WM_W_ROUND] = (kind & WM_KIND_ROUND) ? 1u : 0u;
    for (int y = 0; y < S - 1; y++)
        for (int x = 0; x < S - 1; x++)
        {
            const uint8_t *p = map + y * S + x;
            out[WM_HEAD + (uint32_t)(y * S + x)] =
                (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[S] << 16 | (uint32_t)p[S + 1] << 24;
        }
    return true;
}
/* what a lens does at the picture's corner, at a width of `width` pixels: the light left (mean of r g b), how far the
 * distortion moves the corner, the lateral colour's spread red to blue (both in pixels) */
struct wl_figs
{
    float light, shift_px, fringe_px, scale;
};
static inline wl_figs wl_figures(const uint32_t c3[WL_HALF_WORDS], uint32_t asp, uint32_t width)
{
    wl_figs o;
    const float aspect = (float)asp * 1e-3f;
    o.light = (wl_cv(c3, WLG_SIDE - 1, 129, 0) + wl_cv(c3, WLG_SIDE - 1, 129, 1) + wl_cv(c3, WLG_SIDE - 1, 129, 2)) / 3.f;
    /* the corner (uv 1, 1): field place length 1, so r2 = 1 (wl_warp) */
    const float a = wl_cv(c3, 0, 130, 0), b = wl_cv(c3, 0, 130, 1), z = wl_cv(c3, 0, 130, 2);
    const float half_diag = 0.5f * (float)width * sqrtf(1.f + 1.f / (aspect * aspect));
    o.scale = z;
    o.shift_px = fabsf(1.f - (1.f + a + b) * z) * half_diag;
    /* wl_ca_at spreads the reads over (1 +- amt) times the warped place's distance from the middle */
    o.fringe_px = 2.f * wl_cv(c3, WLG_SIDE - 1, 128, 1) * (1.f + a + b) * z * half_diag;
    return o;
}
