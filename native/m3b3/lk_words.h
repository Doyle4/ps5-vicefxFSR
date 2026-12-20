/* lk_words.h - the ViceTuner page's value words (notes-2 FABLE-VPVT-DESIGN-1219.md 1.2, 5; FABLE-VPVT-PCALIGN-1219.md
 * 1, 2): the game's Settings tab shows the player's sixteen look values (menu_lk.h lk_vals: the ORIGINAL GAME SETTINGS
 * six, VPVT's eight, Stars and Sun light) as lists, in the PC's sections and words. Each is a grid - the value of index
 * i is first + i * step up to last (a list: its steps) - and its words are made once by lkw_build ("75 %", "+0.5 EV",
 * "-20", "Off", and "The game's" for the neutral value), with the Look row's: Off, then ViceTuner's 15 looks by name.
 * Exposure and Desaturation are mirrors of the page's finer rows on the PC's steps.
 * Pure: no console code and none of the menu's headers (lkw_field is a template for that). stab.h includes it (the
 * page's lists, a field's grid: lkw_of), stab.inc binds the grids to g_lk; tests/stab_test.cpp checks every index <->
 * value and word, tests/lookfx_test.cpp the grids against menu_lk.h's own ranges, steps and keys. The console build has
 * it flat in /tmp (setup.sh). */
#pragma once
#include <stdio.h>
#include "vt_look.h" /* VT_PRESET_COUNT, VT_PRESET_NAMES: the Look row's words */

/* the sixteen, in the page's order (FABLE-VPVT-PCALIGN-1219 1.1, 1.2; stab.h lkw_of maps a field to its grid) */
enum
{
    LKW_EXP,
    LKW_HDRW,
    LKW_SAT,
    LKW_VIG,
    LKW_GBLOOM,
    LKW_STARS,
    LKW_SUN,
    LKW_SHADOW,
    LKW_FAR,
    LKW_LOD,
    LKW_CON,
    LKW_WARM,
    LKW_BLACK,
    LKW_NEON,
    LKW_GRAIN,
    LKW_LENS,
    LKW_N
};
/* a word's form; the neutral value of a number grid is "The game's" (the PC's word) */
enum
{
    LKW_F_PCT,    /* "110 %" */
    LKW_F_EV,     /* hundredths as "+0.5 EV", "-1 EV" (Exposure, the PC's form: no ".0") */
    LKW_F_SIGNED, /* "+20", "-20" (Warmth) */
    LKW_F_GAME    /* 1 "The game's", 0 "Off" */
};
struct lkw_grid
{
    const char *key;  /* its look.txt key (menu_lk.h; lookfx_test checks lkw_field against it) */
    int first, last;  /* the values of the first and the last index (a GAME row: 1 then 0) */
    int step;         /* between two indexes (0: steps) */
    int neutral;      /* the game's own (the design's bold value) */
    int fmt;          /* LKW_F_* */
    const int *steps; /* a list's values by index, rising (the PC's steps), else nullptr */
    int nsteps;
};
/* Timecycle bloom's steps: menu_lk.h LK_GBLOOM_PCT's, all nine (tests/lookfx_test.cpp: equal) */
static constexpr int LKW_GBLOOM_PCT[] = {0, 10, 25, 50, 75, 100, 125, 150, 200};
/* the PC's steps of Highlights, Vignette, Stars, Sun light and the distance's three: menu_lk.h LK_MORE's lists
 * (lookfx_test: equal) */
static constexpr int LKW_HDRW_PCT[] = {50, 75, 100, 150, 200};
static constexpr int LKW_VIG_PCT[] = {0, 25, 50, 75, 100, 125, 150};
static constexpr int LKW_STARS_PCT[] = {0, 50, 100, 200, 400, 800};
static constexpr int LKW_SUN_PCT[] = {50, 75, 100, 125, 150};
static constexpr int LKW_SHADOW_PCT[] = {50, 75, 100, 120};
static constexpr int LKW_FAR_PCT[] = {75, 100, 130};
static constexpr int LKW_LOD_PCT[] = {50, 75, 100, 120};
/* Desaturation, the PC's steps on gamebloom's Saturation (FABLE-VPVT-PCALIGN-1219 2): a mirror; its 75 / 125 are on
 * the page's 5 grid (C7, menu_lk.h LK_GSAT_STEP) */
static constexpr int LKW_SAT_PCT[] = {0, 50, 75, 100, 125, 150};
/* the ranges and steps are menu_lk.h's (lk_clamp, LK_MORE; the distance's tops LK_G*_MAX) or, for a mirror (Exposure,
 * Desaturation), steps it keeps: lookfx_test checks every value is one lk_clamp keeps */
static constexpr lkw_grid LKW_GRIDS[LKW_N] = {
    {"gexp", -150, 150, 50, 0, LKW_F_EV, nullptr, 0}, /* a mirror: the PC's half stops of the page's tenths */
    {"ghdrw", 50, 200, 0, 100, LKW_F_PCT, LKW_HDRW_PCT, 5},
    {"gsat", 0, 150, 0, 100, LKW_F_PCT, LKW_SAT_PCT, 6},
    {"gvig", 0, 150, 0, 100, LKW_F_PCT, LKW_VIG_PCT, 7},
    {"gbloom", 0, 200, 0, 100, LKW_F_PCT, LKW_GBLOOM_PCT, 9},
    {"gstars", 0, 800, 0, 100, LKW_F_PCT, LKW_STARS_PCT, 6},
    {"gsun", 50, 150, 0, 100, LKW_F_PCT, LKW_SUN_PCT, 5},
    {"gshadow", 50, 120, 0, 100, LKW_F_PCT, LKW_SHADOW_PCT, 4},
    {"gfar", 75, 130, 0, 100, LKW_F_PCT, LKW_FAR_PCT, 3},
    {"glod", 50, 120, 0, 100, LKW_F_PCT, LKW_LOD_PCT, 4},
    {"gcon", 50, 180, 10, 100, LKW_F_PCT, nullptr, 0},
    {"gwarm", -100, 100, 10, 0, LKW_F_SIGNED, nullptr, 0},
    {"gblack", 50, 150, 5, 100, LKW_F_PCT, nullptr, 0},
    {"gneon", 50, 300, 25, 100, LKW_F_PCT, nullptr, 0},
    {"ggrain", 1, 0, -1, 1, LKW_F_GAME, nullptr, 0},
    {"glens", 1, 0, -1, 1, LKW_F_GAME, nullptr, 0},
};
/* a grid's values */
static constexpr int lkw_n(int k)
{
    return k < 0 || k >= LKW_N ? 0
           : LKW_GRIDS[k].steps ? LKW_GRIDS[k].nsteps
                                : (LKW_GRIDS[k].last - LKW_GRIDS[k].first) / LKW_GRIDS[k].step + 1;
}
/* its first word's place in g_lkw_s */
static constexpr int lkw_first(int k)
{
    int n = 0;
    for (int j = 0; j < k && j < LKW_N; j++)
        n += lkw_n(j);
    return n;
}
#define LKW_NWORDS 127
static_assert(lkw_first(LKW_N) == LKW_NWORDS, "the sixteen grids' words");
/* index -> value (held at the ends) */
static inline int lkw_value(int k, int i)
{
    const int n = lkw_n(k);
    if (n <= 0)
        return 0;
    i = i < 0 ? 0 : i >= n ? n - 1 : i;
    const lkw_grid &g = LKW_GRIDS[k];
    return g.steps ? g.steps[i] : g.first + i * g.step;
}
/* value -> index (FABLE-VPVT-PCALIGN-1219 2): the nearest (a tie: the lower index), but "The game's" only for the
 * neutral value exactly - a value off it whose nearest is the neutral word shows the next word on its own side. A
 * value on the grid is exact; the tab writes nothing back unless a pick moves the index (stab.inc) */
static inline int lkw_index(int k, int v)
{
    const int n = lkw_n(k);
    int best = 0, bd = 0;
    for (int i = 0; i < n; i++)
    {
        const int d = lkw_value(k, i) - v, a = d < 0 ? -d : d;
        if (i == 0 || a < bd)
            best = i, bd = a;
    }
    if (n > 1 && v != LKW_GRIDS[k].neutral && lkw_value(k, best) == LKW_GRIDS[k].neutral)
    {
        const int up = (v > LKW_GRIDS[k].neutral) == (lkw_value(k, n - 1) > lkw_value(k, 0)) ? 1 : -1;
        best = best + up >= 0 && best + up < n ? best + up : best; /* none on that side: the nearest */
    }
    return best;
}
/* the look's value a grid shows (menu_lk.h lk_vals; any struct with these fields, const or not) */
template <class V> static inline auto lkw_field(V &v, int k) -> decltype(&v.gsat)
{
    switch (k)
    {
    case LKW_EXP: return &v.gexp;
    case LKW_HDRW: return &v.ghdrw;
    case LKW_SAT: return &v.gsat;
    case LKW_VIG: return &v.gvig;
    case LKW_GBLOOM: return &v.gbloom;
    case LKW_STARS: return &v.gstars;
    case LKW_SUN: return &v.gsun;
    case LKW_SHADOW: return &v.gshadow;
    case LKW_FAR: return &v.gfar;
    case LKW_LOD: return &v.glod;
    case LKW_CON: return &v.gcon;
    case LKW_WARM: return &v.gwarm;
    case LKW_BLACK: return &v.gblack;
    case LKW_NEON: return &v.gneon;
    case LKW_GRAIN: return &v.ggrain;
    case LKW_LENS: return &v.glens;
    default: return nullptr;
    }
}
/* a value's word: a number grid's neutral "The game's" */
static inline void lkw_word(char *o, size_t cap, int fmt, int neutral, int v)
{
    const int a = v <= -99999 || v >= 99999 ? 99999 : v < 0 ? -v : v; /* a grid's are far inside: a bound for the words */
    const char *sign = v > 0 ? "+" : v < 0 ? "-" : "";
    if (fmt == LKW_F_GAME || v == neutral)
        snprintf(o, cap, "%s", fmt != LKW_F_GAME || v ? "The game's" : "Off");
    else if (fmt == LKW_F_EV && a % 100)
        snprintf(o, cap, "%s%d.%d EV", sign, a / 100, a % 100 / 10);
    else if (fmt == LKW_F_EV)
        snprintf(o, cap, "%s%d EV", sign, a / 100);
    else if (fmt == LKW_F_SIGNED)
        snprintf(o, cap, "%s%d", sign, a);
    else
        snprintf(o, cap, "%d %%", v);
}
/* the words, made once (the tab's first build: stab.h stab_vt_names) */
static char g_lkw_txt[LKW_NWORDS][12];
static const char *g_lkw_s[LKW_NWORDS];
static const char *g_lkw_look[VT_PRESET_COUNT]; /* the Look row's: Off, then the 15 looks */
static inline void lkw_build(void)
{
    if (g_lkw_s[0])
        return;
    for (int k = 0; k < LKW_N; k++)
        for (int i = 0, at = lkw_first(k); i < lkw_n(k); i++, at++)
        {
            lkw_word(g_lkw_txt[at], sizeof(g_lkw_txt[at]), LKW_GRIDS[k].fmt, LKW_GRIDS[k].neutral, lkw_value(k, i));
            g_lkw_s[at] = g_lkw_txt[at];
        }
    g_lkw_look[0] = "Off";
    for (int p = 1; p < VT_PRESET_COUNT; p++)
        g_lkw_look[p] = VT_PRESET_NAMES[p];
}
