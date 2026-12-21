/* wf_film.h - WindyFilm's film colour on PS5 (the lighting handoff's windyfilm pack, 2026-12-16), the CPU side: the
 * .f33 table's layout and checks, and wf_film_cpu, the CPU mirror of wf_film.glsl (the host test runs both).
 *
 * A table (bake_film.py): "WF33", u32 n (33), f32 EPS (2^-9), f32 CAP (1.8996491), then n^3 rgba16f nodes, x
 * (fastest) = R, y = G, z = B; a node holds sh(film(L) - over(L)) at L = ish(i / 32) on each axis, sh(L) =
 * (log2(min(L, 8) + EPS) + 9) / WF_R. The tables are the owner's: read at run time from /data/viceFx/ps5-fg-film/, never
 * in the payload, the repo or a release. This file holds no table and no film's data. */
#pragma once
#include <math.h>
#include <stdint.h>
#include <string.h>
#include "wf_k.h"

#define WF_N 33u
#define WF_NODES (WF_N * WF_N * WF_N) /* 35937 */
#define WF_HEAD 16u                   /* "WF33", n, EPS, CAP */
#define WF_BYTES (WF_HEAD + WF_NODES * 8u) /* 287512: a .f33 file */
static const float WF_EPS_F = 0.001953125f, WF_CAP_F = 1.8996491f, WF_R_F = 12.000352f;
/* FILM3 3 (THIET-KE-FILM3-1217.md 1): a Neutral-input table (.n33, the same layout; bake_neutral.py, private) has the top
 * light of the Neutral curve at code 254.75 as its CAP. PRIVATE number (from the PC's curve; owner 12-17: kept in the
 * private build, a public cut drops the row) */
static const float WF_CAP_N_F = 1.6872175f;
/* k: wf_k.h (Fable's review 12-16). Step 3b fixed k at 0.30 on a false premise (the game's picture near 2^-0.8 at
 * every hour; on all23's day frames its mean is 2^1.2 .. 2^2.9), about 3 stops up the film's curve by day: the colour
 * regression. Auto k is back, as f446716 had it, with a night cap; 0.30 stays reachable as a FIXED k
 * (/data/viceFx/ps5-fg-film-kmax -30). */
#define WF_K_GAME 0.30f /* step 3b's fixed k, for reference only */
/* the rows' files (menu.inc wf_load / wf_poll, FSR4's f4_film_poll before the menu is live): under WF_FILES_VER in
 * /data/viceFx/ps5-fg-film-ver they hold step 4c's defaults (contrast 50 %, HDR contrast 85 %) and the all23 owner's tries -
 * the menu starts them over once at the neutral rows (EI 0, 100 %, 100 %, effects OFF), keeping the film and its
 * strength, and writes the version (Fable 12-16, 3g). 3 (THIET-KE-LENSFX-1217.md 7.3): the Halation file in the PC's
 * numbers, LAB 3 -> 4 (wf_menu.h wf_files_start) */
#define WF_FILE_VER "/data/viceFx/ps5-fg-film-ver"
#define WF_FILES_VER 5 /* 4 (hotfix 1.0.1, owner 12-20): every film and lens effect starts OFF once, Windy Natural ON;
                        * 5 (hotfix Lossless 3.3, owner 12-21: "phải active windy natural 1.0 default"): Windy Natural
                        * ON once more, the film rows kept as they are */

/* binary16 -> float (all of it: subnormals, infinities, NaN) */
static inline float wf_half(uint16_t h)
{
    const uint32_t s = (uint32_t)(h & 0x8000u) << 16, e = (h >> 10) & 0x1fu, m = h & 0x3ffu;
    uint32_t x;
    if (e == 0u)
    {
        if (m == 0u)
            x = s;
        else
        {
            const float v = (float)m * 5.9604644775390625e-8f; /* 2^-24 */
            memcpy(&x, &v, 4);
            x |= s;
        }
    }
    else if (e == 31u)
        x = s | 0x7f800000u | (m << 13);
    else
        x = s | ((e + 112u) << 23) | (m << 13);
    float f;
    memcpy(&f, &x, 4);
    return f;
}

/* nullptr: a usable table; else why not. The header (16 bytes) and the nodes (WF_NODES x rgba16f) apart, for a loader
 * that reads the nodes straight where the GPU reads them. Every node must be finite and in the lookup's range (0 .. 1,
 * a little slack for the rounding), alpha 1 - so a damaged or foreign file is never sampled */
static inline const char *wf_f33_head_check(const uint8_t *b, int *input = nullptr)
{
    if (memcmp(b, "WF33", 4) != 0)
        return "no WF33 header";
    uint32_t nn;
    float eps, cap;
    memcpy(&nn, b + 4, 4);
    memcpy(&eps, b + 8, 4);
    memcpy(&cap, b + 12, 4);
    if (nn != WF_N)
        return "n is not 33";
    if (eps != WF_EPS_F)
        return "EPS is not 2^-9";
    const int in = fabsf(cap - WF_CAP_F) < 1e-5f ? 0 : fabsf(cap - WF_CAP_N_F) < 1e-5f ? 1 : -1;
    if (in < 0)
        return "CAP is neither the sRGB input's 1.8996491 nor the Neutral input's";
    if (input)
        *input = in;
    return nullptr;
}
static inline const char *wf_f33_nodes_check(const uint8_t *nodes)
{
    for (uint32_t i = 0; i < WF_NODES * 4u; i++)
    {
        uint16_t h;
        memcpy(&h, nodes + 2u * i, 2);
        const float v = wf_half(h);
        if ((i & 3u) == 3u ? v != 1.0f : !(v >= -0.001f && v <= 1.001f))
            return "a node outside 0..1 (or alpha not 1)";
    }
    return nullptr;
}
/* a whole .f33 file's bytes */
static inline const char *wf_f33_check(const uint8_t *b, uint64_t n)
{
    if (!b || n != WF_BYTES)
        return "not 287512 bytes";
    const char *why = wf_f33_head_check(b);
    return why ? why : wf_f33_nodes_check(b + WF_HEAD);
}

/* wf_film.glsl's wf_film on the CPU, step for step in float: t = the table's nodes (rgba16f, as in the file after
 * its 16-byte header) */
static inline void wf_film_cpu(const uint16_t *t, const float c[3], float k, float ei, float s, float o[3],
                               float con = 1.0f, float hc = 1.0f, float cap = WF_CAP_F, bool can = false)
{
    if (!(k > 1e-8f) || isinf(k))
    {
        o[0] = c[0], o[1] = c[1], o[2] = c[2];
        return;
    }
    float L[3], f[3], Le[3];
    uint32_t i0[3];
    const float sc = exp2f(ei / 3.0f);
    for (int a = 0; a < 3; a++)
        L[a] = (c[a] > 0.0f ? c[a] : 0.0f) * k, Le[a] = L[a] * sc;
    /* lutfix (wf_film.glsl): a Film LUT can's shoulder on the brightest channel, the ratios kept */
    const float mx = Le[0] > Le[1] ? (Le[0] > Le[2] ? Le[0] : Le[2]) : (Le[1] > Le[2] ? Le[1] : Le[2]);
    const float sh = can && mx > 0.25f ? (0.25f + 0.55f * tanhf(fminf((mx - 0.25f) / 0.55f, 9.0f))) / mx : 1.0f;
    for (int a = 0; a < 3; a++)
    {
        const float x = Le[a] * sh;
        const float u = (log2f((x < 8.0f ? x : 8.0f) + WF_EPS_F) + 9.0f) / WF_R_F;
        const float g = (u < 0.0f ? 0.0f : u > 1.0f ? 1.0f : u) * 32.0f;
        i0[a] = (uint32_t)g < 31u ? (uint32_t)g : 31u;
        f[a] = g - (float)i0[a];
    }
    const uint32_t b = i0[0] + WF_N * (i0[1] + WF_N * i0[2]);
    float oo3[3];
    for (int a = 0; a < 3; a++)
    {
        float n[8];
        for (int j = 0; j < 8; j++)
            n[j] = wf_half(t[4u * (b + (j & 1) + WF_N * ((j >> 1) & 1) + WF_N * WF_N * (j >> 2)) + (uint32_t)a]);
        const float x00 = n[0] + (n[1] - n[0]) * f[0], x10 = n[2] + (n[3] - n[2]) * f[0];
        const float x01 = n[4] + (n[5] - n[4]) * f[0], x11 = n[6] + (n[7] - n[6]) * f[0];
        const float y0 = x00 + (x10 - x00) * f[1], y1 = x01 + (x11 - x01) * f[1];
        const float tt = y0 + (y1 - y0) * f[2];
        const float lin = exp2f(tt * WF_R_F - 9.0f) - WF_EPS_F;
        oo3[a] = lin > 0.0f ? lin : 0.0f;
    }
    if (can) /* lutfix: the table's no-light node off channel by channel, stretched to the top, the shoulder undone */
    {
        for (int a = 0; a < 3; a++)
        {
            float bk = exp2f(wf_half(t[(uint32_t)a]) * WF_R_F - 9.0f) - WF_EPS_F;
            bk = bk < 0.0f ? 0.0f : bk > 0.5f ? 0.5f : bk;
            const float d = oo3[a] - bk;
            oo3[a] = (d > 0.0f ? d : 0.0f) * (cap / (cap - bk)) / sh;
        }
    }
    else
    { /* light over the top, in the film's colour (wf_film.glsl): the brightest channel's excess scales all three */
        const float lm = L[0] > L[1] ? (L[0] > L[2] ? L[0] : L[2]) : (L[1] > L[2] ? L[1] : L[2]);
        const float over = lm - cap > 0.0f ? lm - cap : 0.0f;
        const float fm = oo3[0] > oo3[1] ? (oo3[0] > oo3[2] ? oo3[0] : oo3[2]) : (oo3[1] > oo3[2] ? oo3[1] : oo3[2]);
        const float m = 1.0f + over / (fm > 1e-3f ? fm : 1e-3f);
        oo3[0] *= m, oo3[1] *= m, oo3[2] *= m;
    }
    if (con != 1.0f) /* the film's share of its own contrast (wf_film.glsl): the rest is the game's light */
    {
        const float Yi = fmaxf(Le[0] * 0.2126f + Le[1] * 0.7152f + Le[2] * 0.0722f, 1e-6f),
                    Yo = oo3[0] * 0.2126f + oo3[1] * 0.7152f + oo3[2] * 0.0722f;
        if (Yo > 1e-6f) /* lutfix: black no longer skips the mix */
        {
            const float m = exp2f((1.0f - con) * log2f(Yi / Yo));
            oo3[0] *= m, oo3[1] *= m, oo3[2] *= m;
        }
    }
    float r[3];
    for (int a = 0; a < 3; a++)
        r[a] = L[a] + (oo3[a] - L[a]) * s;
    if (hc != 1.0f) /* the HDR contrast (wf_film.glsl, lutfix): a gain (Y / 0.18)^(hc - 1), Y held in 0.02 .. 0.18 */
    {
        const float Y = r[0] * 0.2126f + r[1] * 0.7152f + r[2] * 0.0722f;
        const float m = exp2f((hc - 1.0f) * log2f((Y < 0.02f ? 0.02f : Y > 0.18f ? 0.18f : Y) / 0.18f));
        r[0] *= m, r[1] *= m, r[2] *= m;
    }
    for (int a = 0; a < 3; a++)
        o[a] = r[a] / k;
}

/* ---- the film word: what f4_rcas.comp reads at UBO byte 112 (render thread: built from atomics only) ----
 * bits 0..6 the strength in % (0 = the film is off: the dispatch never calls wf_film), bit 7 which half of the table
 * buffer (0: nodes 0.., 1: nodes WF_NODES..), bits 8..11 the EI + 3 in thirds of a stop (wf_film's ei: the menu's LUT
 * EI -3 .. +6 plus the film's own from films.json, -3 .. +12 in all), bits 12..18 100 - the contrast % (0: as graded),
 * bits 19..25 100 - the HDR contrast % (0: the game's), bit 26 the table in use is a Neutral-input one (.n33, its top
 * light WF_CAP_N_F; FILM3 3), bit 27 the table is a Film LUT can (lutfix 12-20: the shoulder and the black of\n * wf_film.glsl), bit 31 the test split (the left half only, as Color's) */
#define WF_EI_MIN (-3)
#define WF_EI_MAX 6       /* the menu's LUT EI row */
#define WF_EI_WORD_MAX 12 /* the word's: 4 bits from -3 */
#define WF_CON_MIN 0
#define WF_HDR_MIN 50
static inline uint32_t wf_word(int strength, int half, int ei, bool split, int contrast = 100, int hdr = 100,
                               int input = 0, bool can = false)
{
    if (strength <= 0)
        return 0u;
    const uint32_t s = strength > 100 ? 100u : (uint32_t)strength;
    const int e = ei < WF_EI_MIN ? WF_EI_MIN : ei > WF_EI_WORD_MAX ? WF_EI_WORD_MAX : ei;
    const int c = contrast < WF_CON_MIN ? WF_CON_MIN : contrast > 100 ? 100 : contrast;
    const int h = hdr < WF_HDR_MIN ? WF_HDR_MIN : hdr > 100 ? 100 : hdr;
    return s | (half ? 0x80u : 0u) | (uint32_t)(e - WF_EI_MIN) << 8 | (uint32_t)(100 - c) << 12 |
           (uint32_t)(100 - h) << 19 | (input ? 0x4000000u : 0u) | (can ? 0x8000000u : 0u) | (split ? 0x80000000u : 0u);
}
/* the shader's reading of it (f4_rcas.comp spells the same; the host test checks both ways) */
static inline void wf_word_read(uint32_t w, float *s, uint32_t *base, float *ei, bool *split)
{
    *s = (float)(w & 127u) * 0.01f;
    *base = (w >> 7 & 1u) * WF_NODES;
    *ei = (float)((int)(w >> 8 & 15u) + WF_EI_MIN);
    *split = (w & 0x80000000u) != 0u;
}
/* the contrast factor f4_rcas.comp reads from the word (1: as graded) */
static inline float wf_word_con(uint32_t w)
{
    return 1.0f - (float)(w >> 12 & 127u) * 0.01f;
}
/* the HDR contrast f4_rcas.comp reads from the word (1: the game's) */
static inline float wf_word_hdr(uint32_t w)
{
    return 1.0f - (float)(w >> 19 & 127u) * 0.01f;
}
/* lutfix: the table in use is a Film LUT can (bit 27; f4_rcas.comp spells the same) */
static inline bool wf_word_can(uint32_t w)
{
    return (w >> 27 & 1u) != 0u;
}
/* the top light f4_rcas.comp reads from the word: the Neutral input's with bit 26 (FILM3 3) */
static inline float wf_word_cap(uint32_t w)
{
    return (w >> 26 & 1u) != 0u ? WF_CAP_N_F : WF_CAP_F;
}
/* G1 (THIET-KE-FILMOFF-1218.md 1-2): the film's effects (halation, bloom, mist, streak, grain, Lab) run with the film
 * colour OFF too, as on the PC (film.rs plan: stock 0, colour, when ColourOn is 0). The grain's and the halation's stock
 * and black and white: the loaded film's while a film is ON, else Neg 400 in colour; k (UBO byte 116) is made for a
 * block with a film or with one of its effects (gw5: the grain word's effect bits) */
static inline int wf_fx_stock(uint32_t film_word, int stock)
{
    return film_word != 0u ? stock & 3 : 0;
}
static inline bool wf_fx_mono(uint32_t film_word, bool mono)
{
    return film_word != 0u && mono;
}
static inline bool wf_fx_kon(uint32_t film_word, uint32_t gw5)
{
    return film_word != 0u || gw5 != 0u;
}

/* ---- hdrsdr: the HDR-only trim (wf_film.glsl WF_HDRMATCH; Fable's FABLE-HDRSDR-DESIGN-1217.md, D2-lite) ----
 * The trim word (the files', the log's, F4v's hm=): bits 0..7 the gain, (b - 128) / 32 stops (-4 .. +3.97); bits 8..15
 * gam = 0.5 + b / 256 (128: 1); bits 16..23 s = b / 128 (128: 1); bit 31 on. 0 = no trim: what every SDR frame gets.
 * f4_rcas.comp gets it as four floats at UBO bytes 224..239, its own (fsr4_f4.inc F4_HM_AT; wf_hm_vec below).
 * wf_hm_word: from the menu's / files' units (the gain in hundredths of a stop, gam and s in %); the neutral trim
 * (0, 100, 100) is 0 too, so "on at neutral" costs nothing and changes nothing. */
#define WF_HM_G_MIN (-400)
#define WF_HM_G_MAX 396
static inline uint32_t wf_hm_word(int g_cstops, int gam_pct, int sat_pct)
{
    const auto cl = [](long v, long lo, long hi) { return v < lo ? lo : v > hi ? hi : v; };
    const long g = cl(128 + (g_cstops >= 0 ? (g_cstops * 32 + 50) / 100 : -((-g_cstops * 32 + 50) / 100)), 0, 255);
    const long gm = cl(((long)gam_pct * 256 + 50) / 100 - 128, 0, 255);
    const long s = cl(((long)sat_pct * 128 + 50) / 100, 0, 255);
    if (g == 128 && gm == 128 && s == 128)
        return 0u;
    return (uint32_t)g | (uint32_t)gm << 8 | (uint32_t)s << 16 | 0x80000000u;
}
/* the word's fields: the gain g (a factor), gam, s */
static inline void wf_hm_read(uint32_t w, float *g, float *gam, float *s)
{
    *g = exp2f((float)((int)(w & 255u) - 128) / 32.0f);
    *gam = 0.5f + (float)(w >> 8 & 255u) / 256.0f;
    *s = (float)(w >> 16 & 255u) / 128.0f;
}
/* the four floats f4_rcas.comp reads at UBO byte 224 (wf_film.glsl WF_HDRMATCH's m): x = log2 g - (gam - 1) log2 0.18
 * (the gain and the gamma's pivot in one exponent), y = gam - 1, z = s - 1, w = 1; word 0 -> all 0 (no trim) */
static inline void wf_hm_vec(uint32_t w, float m[4])
{
    m[0] = m[1] = m[2] = m[3] = 0.0f;
    if (!(w & 0x80000000u))
        return;
    float g, gam, s;
    wf_hm_read(w, &g, &gam, &s);
    m[1] = gam - 1.0f;
    m[0] = (float)((int)(w & 255u) - 128) / 32.0f - m[1] * log2f(0.18f);
    m[2] = s - 1.0f;
    m[3] = 1.0f;
}
/* the CPU mirror of WF_HDRMATCH, step for step (the host test: GPU = this) */
static inline void wf_hdrmatch_cpu(const float c[3], float k, uint32_t w, float o[3])
{
    o[0] = c[0], o[1] = c[1], o[2] = c[2];
    float m[4];
    wf_hm_vec(w, m);
    if (m[3] == 0.0f || !(fabsf(k) < 3.0e38f)) /* the shader's guard holds k in it too: an infinite k keeps c */
        return;
    float h[3], r[3];
    for (int a = 0; a < 3; a++)
        h[a] = (c[a] > 0.0f ? c[a] : 0.0f) * k;
    float Y = h[0] * 0.2126f + h[1] * 0.7152f + h[2] * 0.0722f;
    Y = Y < 1e-6f ? 1e-6f : Y > 1e30f ? 1e30f : Y; /* a NaN stays a NaN and keeps c below */
    const float f = exp2f(m[0] + m[1] * log2f(Y));
    for (int a = 0; a < 3; a++)
        h[a] *= f;
    const float Y1 = h[0] * 0.2126f + h[1] * 0.7152f + h[2] * 0.0722f;
    for (int a = 0; a < 3; a++)
    {
        const float v = h[a] + m[2] * (h[a] - Y1);
        r[a] = (v > 0.0f ? v : 0.0f) / k;
        if (!(fabsf(r[a]) < 3.0e38f))
            return; /* a NaN or an infinity (k 0 or infinite, a bad c): c as it is */
    }
    o[0] = r[0], o[1] = r[1], o[2] = r[2];
}
/* ---- the film list: /data/viceFx/ps5-fg-film/films.json (bake_film.py's manifest, copied beside the tables) ----
 * Only what the menu and the loader need: id, name, file. A small reader for that file's shape (objects of
 * "key": value, no escapes): an entry it cannot read whole is left out; a file name must be a plain NN-NAME.f33 in the
 * same folder (letters, digits, '_', '-', one '.f33'), never a path. Returns the entries read (ids 1..WF_ID_MAX, each
 * once, in the file's order). */
#define WF_ID_MAX 99
#define WF_ID_FILMS 49 /* ids 1..49 are films (the .T17 ones); 50.. the Film LUT cans: a Neutral input only for films (FILM3 3,
                        * the PC's film.rs: a can's input is 0) */
#define WF_NAME_MAX 28
#define WF_FILE_MAX 24
struct wf_entry
{
    int id;
    char name[WF_NAME_MAX]; /* cut to fit, printable ASCII */
    char file[WF_FILE_MAX];
    bool mono; /* "kind": "bw" */
    int ei;    /* "ei": the film's own exposure in thirds of a stop, on top of the menu's LUT EI (owner 12-16: 59 +6,
                * "default tầm 2 stop nữa chứ tối quá"); 0 when absent, -6 .. +9 */
};
/* the grain's and the halation's stock for a film (owner 12-16, the Stock row gone: "bỏ cái stock đi", "cần mình
 * film thôi"): 0 Neg 400, 1 800T, 2 Slide 50, 3 B&W 400 (wf_grain.h WF_GSTOCKS' order). From the entry alone, films.json
 * as it is: black and white by its kind; tungsten (a word NNNT such as 800T / 500T, or "tungsten") 800T; reversal
 * (a word Ekta.. but not Ektar.., ..chrome, Velvia, Provia, Astia, Sensia, E100.., "slide") Slide 50, the first such
 * word deciding; any other film, or none, Neg 400 */
static inline int wf_film_stock(const wf_entry &e)
{
    if (e.mono)
        return 3;
    for (const char *p = e.name; *p;)
    {
        char w[WF_NAME_MAX];
        size_t n = 0;
        while (*p && !((*p >= 'A' && *p <= 'Z') || (*p >= 'a' && *p <= 'z') || (*p >= '0' && *p <= '9')))
            p++;
        for (; (*p >= 'A' && *p <= 'Z') || (*p >= 'a' && *p <= 'z') || (*p >= '0' && *p <= '9'); p++)
            if (n + 1 < sizeof(w))
                w[n++] = *p >= 'a' && *p <= 'z' ? (char)(*p - 32) : *p;
        w[n] = 0;
        if (n == 0)
            break;
        bool digits = n >= 3 && w[n - 1] == 'T';
        for (size_t k = 0; digits && k + 1 < n; k++)
            digits = w[k] >= '0' && w[k] <= '9';
        if (digits || !strcmp(w, "TUNGSTEN"))
            return 1;
        if ((!strncmp(w, "EKTA", 4) && strncmp(w, "EKTAR", 5) != 0) || (n >= 6 && !strcmp(w + n - 6, "CHROME")) ||
            !strcmp(w, "VELVIA") || !strcmp(w, "PROVIA") || !strcmp(w, "ASTIA") || !strcmp(w, "SENSIA") ||
            !strncmp(w, "E100", 4) || !strcmp(w, "SLIDE"))
            return 2;
    }
    return 0;
}
/* the value of "key" inside [p, end): a number (*num) or a string (out, n) */
static inline bool wf_json_val(const char *p, const char *end, const char *key, long *num, char *out, size_t n)
{
    const size_t kl = strlen(key);
    for (const char *q = p; q + kl + 2 <= end; q++)
    {
        if (*q != '"' || memcmp(q + 1, key, kl) != 0 || q[kl + 1] != '"')
            continue;
        const char *v = q + kl + 2;
        while (v < end && (*v == ' ' || *v == '\t' || *v == '\r' || *v == '\n'))
            v++;
        if (v >= end || *v != ':')
            return false;
        v++;
        while (v < end && (*v == ' ' || *v == '\t' || *v == '\r' || *v == '\n'))
            v++;
        if (v >= end)
            return false;
        if (num)
        {
            long x = 0;
            int d = 0;
            const bool neg = *v == '-';
            v += neg ? 1 : 0;
            while (v < end && *v >= '0' && *v <= '9' && d < 9)
                x = x * 10 + (*v++ - '0'), d++;
            *num = neg ? -x : x;
            return d > 0 && (v >= end || *v < '0' || *v > '9');
        }
        if (*v != '"')
            return false;
        v++;
        size_t o = 0;
        while (v < end && *v != '"')
        {
            if (*v == '\\' || (unsigned char)*v < 0x20)
                return false;
            if (o + 1 < n)
                out[o++] = (unsigned char)*v < 0x7f ? *v : '?';
            v++;
        }
        out[o] = 0;
        return v < end;
    }
    return false;
}
static inline bool wf_file_ok(const char *f)
{
    const size_t n = strlen(f);
    if (n < 5 || n + 1 > WF_FILE_MAX || strcmp(f + n - 4, ".f33") != 0)
        return false;
    for (size_t i = 0; i + 4 < n; i++)
        if (!((f[i] >= '0' && f[i] <= '9') || (f[i] >= 'A' && f[i] <= 'Z') || (f[i] >= 'a' && f[i] <= 'z') ||
              f[i] == '_' || f[i] == '-'))
            return false;
    return true;
}
static inline int wf_list_parse(const char *js, size_t n, wf_entry *out, int max)
{
    int got = 0;
    bool seen[WF_ID_MAX + 1] = {};
    const char *p = js, *const e = js + n;
    while (p < e && got < max)
    {
        const char *a = (const char *)memchr(p, '{', (size_t)(e - p));
        if (!a)
            break;
        const char *b = (const char *)memchr(a, '}', (size_t)(e - a));
        if (!b)
            break;
        wf_entry w = {};
        long id = 0;
        char kind[8] = "";
        if (wf_json_val(a, b, "id", &id, nullptr, 0) && id >= 1 && id <= WF_ID_MAX && !seen[id] &&
            wf_json_val(a, b, "name", nullptr, w.name, sizeof(w.name)) &&
            wf_json_val(a, b, "file", nullptr, w.file, sizeof(w.file)) && wf_file_ok(w.file))
        {
            (void)wf_json_val(a, b, "kind", nullptr, kind, sizeof(kind));
            long ei = 0;
            if (wf_json_val(a, b, "ei", &ei, nullptr, 0))
                w.ei = ei < -6 ? -6 : ei > 9 ? 9 : (int)ei;
            w.id = (int)id;
            w.mono = strcmp(kind, "bw") == 0;
            seen[id] = true;
            out[got++] = w;
        }
        p = b + 1;
    }
    return got;
}
