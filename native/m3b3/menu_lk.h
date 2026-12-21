/* menu_lk.h - the ORIGINAL GAME SETTINGS page (was LOOK & WORLD; ps5-fsr4-lite THIET-KE-VICETUNER-PORT.md 3.2-3.4,
 * DESIGN-GAMEBLOOM-1219), reached from Tuning's last row "Original game". No console code: menu_draw.h includes it
 * (md_page_items), tests/menu_test.cpp and tests/lookfx_test.cpp check every state of it. The page is MD_LK
 * (menu_draw.h); menu_lk.inc has its pad, its values and the worker's half, lookfx.inc the look tick.
 *
 * Rows: Look (not in an FSR4 build: WINDYLIGHTING has it there) - OFF or one of ViceTuner's 15 looks, each with its own
 * values (the look tick's table, vt_look.h), live once the tick is in; then the player's own six (DESIGN-GAMEBLOOM D2:
 * Saturation, Exposure, Warmth, Timecycle bloom, Film grain, Lens effects), on top of the Look's values or of the
 * game's with the Look OFF, live once the tick is in; Quality lock and LOD lock - two game patches
 * (patches/make_xml.py), each a switch /data/viceFx/ps5-fg-patch-qualitylock / -lodlock, applied at the next launch. The Look
 * and the six are kept in /data/viceFx/ps5-fg-look.txt (lk_format); /data/viceFx/ps5-fg-look (the payload puts the tick in at the
 * next launch) is there while a look is ON or a row is off the game's own.
 * Credits: HSgod (ViceTuner v2.3.0, GPL-3.0) for the tables, the looks and the tick (vt_look.h, ../one/look_rows.h);
 * the research behind the two locks by OverkillLabs3. */
#pragma once
#include "vt_look.h"
#include <stdio.h>
#include <stdlib.h>

enum
{
    LK_R_LOOK,
    LK_R_QLOCK,
    LK_R_LLOCK,
    LK_R_SAT, /* ORIGINAL GAME SETTINGS' six rows (DESIGN-GAMEBLOOM-1219 D1, D2): lk_vals' g* fields */
    LK_R_EXP,
    LK_R_WARM,
    LK_R_GBLOOM,
    LK_R_GRAIN,
    LK_R_LENS,
    LK_NROWS
};

/* the page's values: what the pad changes (menu_lk.inc), what /data/viceFx/ps5-fg-look.txt and the switches hold */
struct lk_vals
{
    int profile;        /* 0 OFF (the game's own), 1..15: vt_look.h VT_PRESET_* ON */
    int kept;           /* 1..15: the look Cross and Left / Right come back to from OFF */
    int sat, exp, warm; /* always the look's own (lk_pick): saturation %, exposure in hundredths, warmth % */
    int bloom;          /* bloom in % */
    int grain, lens;    /* 1 the game's own, 0 OFF - as the look says */
    int qlock, llock;   /* 0 OFF, 1 ON: the next launch (switches, not in look.txt) */
    /* ORIGINAL GAME SETTINGS (DESIGN-GAMEBLOOM-1219 D2): the player's own adjustment of the game's picture, on top of
     * the Look's values above (or of the game's with the Look OFF); lk_pick never touches them */
    int gsat;          /* saturation %, 100 the game's own, 0..180 on the 5 grid (C7): multiplies the Look's */
    int gexp;          /* exposure in hundredths, 0 the game's own, -150..150 on the 10 grid: added to the Look's */
    int gwarm;         /* warmth %, 0 the game's own, -100..100 on the 10 grid: added to the Look's */
    int gbloom;        /* Timecycle bloom %, one of LK_GBLOOM_PCT (100 the game's own, 0 OFF): multiplies the Look's */
    int ggrain, glens; /* 1 the game's own, 0 OFF: OFF if either this or the Look says OFF */
    int gcon, gneon, gblack, ghdrw, gshadow, glod, gfar, gvig; /* VPVT 5: eight more, LK_MORE below (gvig in %) */
    int gstars, gsun; /* FABLE-VPVT-PCALIGN-1219 4: Stars, Sun light (LK_MORE) */
};
/* VPVT 5 (notes-2 FABLE-VPVT-DESIGN-1219.md 5): eight more of the player's values, the Settings tab's ViceTuner page -
 * the six's rule: the neutral value is the game's own, exactly; on top of the Look's (multiplied; Black level added,
 * ViceTuner makes it an offset; the vignette none if either says none); lk_pick never touches them. In %, on a grid
 * (lo..hi by step) or a list of steps. The draw distance's tops stay low until measured (section 6) */
#define LK_GSHADOW_MAX 120
#define LK_GLOD_MAX 120
#define LK_GFAR_MAX 130
#define LK_NOF(a) ((int)(sizeof(a) / sizeof((a)[0])))
/* the PC's steps (FABLE-VPVT-PCALIGN-1219 1.1): Highlights; the draw distance's three at or below our tops, the top
 * itself last (the PC's steps above it are not offered until measured) */
static constexpr int LK_GHDRW_PCT[] = {50, 75, 100, 150, 200};
static constexpr int LK_GSHADOW_PCT[] = {50, 75, 100, 120};
static constexpr int LK_GLOD_PCT[] = {50, 75, 100, 120};
static constexpr int LK_GFAR_PCT[] = {75, 100, 130};
/* Vignette as a scale (FABLE-VPVT-PCALIGN-1219 3; was 1 the game's / 0 OFF, and gvig=0 still means none) */
static constexpr int LK_GVIG_PCT[] = {0, 25, 50, 75, 100, 125, 150};
/* Stars (472) and Sun light (3), the PC's rows and steps (FABLE-VPVT-PCALIGN-1219 4): lk_more_extra's MULs */
static constexpr int LK_GSTARS_PCT[] = {0, 50, 100, 200, 400, 800};
static constexpr int LK_GSUN_PCT[] = {50, 75, 100, 125, 150};
#define LK_GSTARS_TOP 8.0f /* the PC's top: with a Look's own 472 (Clear Night's 3.0) the product is held here */
static_assert(LK_GSHADOW_PCT[LK_NOF(LK_GSHADOW_PCT) - 1] == LK_GSHADOW_MAX &&
                  LK_GLOD_PCT[LK_NOF(LK_GLOD_PCT) - 1] == LK_GLOD_MAX && LK_GFAR_PCT[LK_NOF(LK_GFAR_PCT) - 1] == LK_GFAR_MAX,
              "the draw distance's lists end at their tops");
struct lk_more_row
{
    const char *key; /* its look.txt key (after the six's, in this order) */
    int lk_vals::*f;
    int lo, hi, step, neutral; /* a list: lo, hi its ends, step 0 */
    const int *steps; /* a list's values, rising (FABLE-VPVT-PCALIGN-1219 1.4), else nullptr: lo..hi by step */
    int nsteps;
};
static const lk_more_row LK_MORE[] = {
    {"gcon", &lk_vals::gcon, 50, 180, 10, 100, nullptr, 0},
    {"gneon", &lk_vals::gneon, 50, 300, 25, 100, nullptr, 0},
    {"gblack", &lk_vals::gblack, 50, 150, 5, 100, nullptr, 0},
    {"ghdrw", &lk_vals::ghdrw, 50, 200, 0, 100, LK_GHDRW_PCT, LK_NOF(LK_GHDRW_PCT)},
    {"gshadow", &lk_vals::gshadow, 50, LK_GSHADOW_MAX, 0, 100, LK_GSHADOW_PCT, LK_NOF(LK_GSHADOW_PCT)},
    {"glod", &lk_vals::glod, 50, LK_GLOD_MAX, 0, 100, LK_GLOD_PCT, LK_NOF(LK_GLOD_PCT)},
    {"gfar", &lk_vals::gfar, 75, LK_GFAR_MAX, 0, 100, LK_GFAR_PCT, LK_NOF(LK_GFAR_PCT)},
    {"gvig", &lk_vals::gvig, 0, 150, 0, 100, LK_GVIG_PCT, LK_NOF(LK_GVIG_PCT)},
    {"gstars", &lk_vals::gstars, 0, 800, 0, 100, LK_GSTARS_PCT, LK_NOF(LK_GSTARS_PCT)},
    {"gsun", &lk_vals::gsun, 50, 150, 0, 100, LK_GSUN_PCT, LK_NOF(LK_GSUN_PCT)},
};
#define LK_NMORE ((int)(sizeof(LK_MORE) / sizeof(LK_MORE[0])))
static inline lk_vals lk_defaults(void)
{
    lk_vals v = {};
    v.kept = 1, v.sat = 100, v.bloom = 100, v.grain = 1, v.lens = 1;
    v.gsat = 100, v.gexp = 0, v.gwarm = 0, v.gbloom = 100, v.ggrain = 1, v.glens = 1;
    for (const lk_more_row &m : LK_MORE) /* VPVT 5 */
        v.*m.f = m.neutral;
    return v;
}
/* LK_MORE's rows at the game's own */
static inline bool lk_more_neutral(const lk_vals &v)
{
    for (const lk_more_row &m : LK_MORE)
        if (v.*m.f != m.neutral)
            return false;
    return true;
}
/* each into lo..hi, then to the nearest step (a grid: a half up; a list: a tie the lower) */
static inline void lk_more_clamp(lk_vals &v)
{
    for (const lk_more_row &m : LK_MORE)
    {
        int x = v.*m.f;
        x = x < m.lo ? m.lo : x > m.hi ? m.hi : x;
        if (m.steps)
        {
            int best = m.steps[0];
            for (int i = 1; i < m.nsteps; i++)
            {
                const int a = x - m.steps[i], b = x - best;
                if ((a < 0 ? -a : a) < (b < 0 ? -b : b))
                    best = m.steps[i];
            }
            v.*m.f = best;
            continue;
        }
        x = (x + m.step / 2) / m.step * m.step;
        v.*m.f = x < m.lo ? m.lo : x > m.hi ? m.hi : x;
    }
}
/* the eight into the sliders, after the look's own (vt_sliders_from_preset), before vt_sliders_clamp: at neutral
 * x * 1.0f, x + 0.0f and a || 100 == 0, exact - the look's table bit for bit. Vignette 0 %: ViceTuner's switch (741
 * SET 0, the bytes of the old gvig=0); its other values lk_more_extra */
static inline void lk_more_sliders(const lk_vals &v, vt_sliders &sl)
{
    sl.contrast *= (float)v.gcon / 100.0f;
    sl.neon_boost *= (float)v.gneon / 100.0f;
    sl.black_level += (float)(v.gblack - 100) / 100.0f;
    sl.hdr_white *= (float)v.ghdrw / 100.0f;
    sl.shadow_dist *= (float)v.gshadow / 100.0f;
    sl.lod_mult *= (float)v.glod / 100.0f;
    sl.far_clip_mult *= (float)v.gfar / 100.0f;
    sl.no_vignette = sl.no_vignette || v.gvig == 0 ? 1u : 0u;
}
/* FABLE-VPVT-PCALIGN-1219 3, 4: what ViceTuner's sliders cannot say, pushed after vt_build's table (vt_look.h
 * unedited: vt_push is its helper). Vignette not 0 % or 100 %: 741 MUL on the game's value, unless the Look has none
 * already (a MUL of its SET 0 would be 0 again) - at most one 741 entry. Stars: 472 MUL, after a Look's own 472 MUL
 * (two entries on one var compound in table order, look_rows.h) with the product held to LK_GSTARS_TOP. Sun light: 3
 * MUL (no Look touches it). At neutral nothing is pushed */
static inline void lk_more_extra(const lk_vals &v, const vt_sliders &sl, lk_table &t)
{
    if (!sl.no_vignette && v.gvig != 100)
        vt_push(&t, TC_POSTFX_VIGNETTE, LK_MODE_MUL, (float)v.gvig / 100.0f);
    if (v.gstars != 100)
    {
        float look = 1.0f, f = (float)v.gstars / 100.0f;
        for (uint32_t i = 0; i < t.count; i++)
            if (t.e[i].idx == TC_SKY_STARS_ITEN && t.e[i].mode == LK_MODE_MUL)
                look *= t.e[i].val;
        if (look > 0.0f && f * look > LK_GSTARS_TOP)
            f = LK_GSTARS_TOP / look;
        vt_push(&t, TC_SKY_STARS_ITEN, LK_MODE_MUL, f);
    }
    if (v.gsun != 100)
        vt_push(&t, TC_LIGHT_DIR_MULT, LK_MODE_MUL, (float)v.gsun / 100.0f);
}
/* Timecycle bloom's steps (D2): the owner's 100 / 75 / 50 / 25 / 0, plus 10 and ViceTuner's "more" side */
static const int LK_GBLOOM_PCT[] = {0, 10, 25, 50, 75, 100, 125, 150, 200};
#define LK_NGBLOOM 9
#define LK_GBLOOM_DEF 5
/* Timecycle bloom OFF sends 2 % of the glow, not 0 (D5 risk 2: a shader may divide by it; a true 0 after a console
 * A/B) */
#define LK_GBLOOM_OFF_MUL 0.02f
/* the step nearest pct (a tie: the lower one) */
static inline int lk_gbloom_idx(int pct)
{
    int best = 0;
    for (int i = 1; i < LK_NGBLOOM; i++)
    {
        const int a = pct - LK_GBLOOM_PCT[i], b = pct - LK_GBLOOM_PCT[best];
        if ((a < 0 ? -a : a) < (b < 0 ? -b : b))
            best = i;
    }
    return best;
}
/* Timecycle bloom's multiplier of the game's bloom (648) */
static inline float lk_gbloom_mul(int pct)
{
    return pct <= 0 ? LK_GBLOOM_OFF_MUL : (float)pct / 100.0f;
}
/* every ORIGINAL GAME SETTINGS row at the game's own */
static inline bool lk_rows_neutral(const lk_vals &v)
{
    return v.gsat == 100 && v.gexp == 0 && v.gwarm == 0 && v.gbloom == 100 && v.ggrain && v.glens && lk_more_neutral(v);
}
/* no look ON and every row at the game's own: an empty table, no look tick at the next launch */
static inline bool lk_is_stock(const lk_vals &v)
{
    return v.profile == 0 && lk_rows_neutral(v);
}
static inline int lk_clampi(int x, int lo, int hi)
{
    return x < lo ? lo : x > hi ? hi : x;
}
/* x into lo..hi, then to the nearest multiple of step (a half away from 0) */
static inline int lk_grid(int x, int lo, int hi, int step)
{
    x = lk_clampi(x, lo, hi);
    const int r = ((x < 0 ? -x : x) + step / 2) / step * step;
    return lk_clampi(x < 0 ? -r : r, lo, hi);
}
#define LK_GSAT_STEP 5 /* FABLE-VPVT-PCALIGN-1219 C7 (flicker's OK): Saturation on a 5 grid, the PC's 75 / 125 % */
static inline void lk_clamp(lk_vals &v)
{
    v.profile = lk_clampi(v.profile, 0, VT_PRESET_COUNT - 1);
    v.kept = v.kept >= 1 && v.kept < VT_PRESET_COUNT ? v.kept : 1;
    v.sat = lk_clampi(v.sat, 0, 180);
    v.exp = lk_clampi(v.exp, -150, 150);
    v.warm = lk_clampi(v.warm, -100, 100);
    v.bloom = lk_clampi(v.bloom, 0, 250);
    v.grain = v.grain ? 1 : 0, v.lens = v.lens ? 1 : 0;
    v.qlock = v.qlock ? 1 : 0, v.llock = v.llock ? 1 : 0;
    v.gsat = lk_grid(v.gsat, 0, 180, LK_GSAT_STEP);
    v.gexp = lk_grid(v.gexp, -150, 150, 10);
    v.gwarm = lk_grid(v.gwarm, -100, 100, 10);
    v.gbloom = LK_GBLOOM_PCT[lk_gbloom_idx(v.gbloom)];
    v.ggrain = v.ggrain ? 1 : 0, v.glens = v.glens ? 1 : 0;
    lk_more_clamp(v); /* VPVT 5 */
}

/* ---- the table the look tick applies (vt_look.h, ViceTuner's builder) ---- */
static inline void lk_sliders(const lk_vals &v, vt_sliders &sl)
{
    vt_sliders_from_preset(&sl, (uint32_t)v.profile); /* the look's own values, the rows' over them */
    /* the player's rows on top (D2): at neutral x * 1.0f and x + 0.0f, exact - the look's table bit for bit */
    sl.saturation = (float)v.sat / 100.0f * ((float)v.gsat / 100.0f);
    sl.exposure = (float)v.exp / 100.0f + (float)v.gexp / 100.0f;
    sl.color_temp = (float)v.warm / 100.0f + (float)v.gwarm / 100.0f;
    sl.bloom = (float)v.bloom / 100.0f * lk_gbloom_mul(v.gbloom);
    sl.no_grain = v.grain && v.ggrain ? 0u : 1u;
    sl.no_ca = v.lens && v.glens ? 0u : 1u;        /* Lens effects OFF: the colour fringes (822, 823) ... */
    sl.no_lens_dist = v.lens && v.glens ? 0u : 1u; /* ... and the lens distortion (820) */
    lk_more_sliders(v, sl);                        /* VPVT 5 */
    vt_sliders_clamp(&sl);
}
static inline int lk_round100(float x)
{
    return (int)(x * 100.0f + (x >= 0.0f ? 0.5f : -0.5f));
}
/* a look picked (0: OFF, the look kept): its own values, as ViceTuner's look sets its sliders */
static inline void lk_pick(lk_vals &v, int profile)
{
    vt_sliders sl;
    v.profile = lk_clampi(profile, 0, VT_PRESET_COUNT - 1);
    if (v.profile > 0)
        v.kept = v.profile;
    vt_sliders_from_preset(&sl, (uint32_t)v.profile);
    v.sat = lk_round100(sl.saturation), v.exp = lk_round100(sl.exposure), v.warm = lk_round100(sl.color_temp);
    v.bloom = lk_round100(sl.bloom), v.grain = sl.no_grain ? 0 : 1, v.lens = sl.no_ca ? 0 : 1;
    lk_clamp(v);
}
static inline uint32_t lk_build_table(const lk_vals &v, lk_table &t)
{
    vt_sliders sl;
    lk_sliders(v, sl);
    vt_build(&t, (uint32_t)v.profile, &sl, 1.0f); /* no automatic LOD scale (ViceTuner's auto_lod is not taken) */
    lk_more_extra(v, sl, t);                       /* FABLE-VPVT-PCALIGN-1219: after ViceTuner's table */
    return t.count;
}

/* ---- /data/viceFx/ps5-fg-look.txt: one line (WMENU3 4.1). "profile=N": N > 0 that look ON; N < 0 OFF with look -N kept; 0
 * OFF (look 1 kept). An older build reads a negative as 0 (STOCK). Then ORIGINAL GAME SETTINGS' rows (DESIGN-GAMEBLOOM
 * D3), each only when not at the game's own, in this order: " gsat= gexp= gwarm= gbloom= ggrain=0 glens=0" - a line
 * with every row neutral is today's "profile=N". The keys of an older line (sat= ... lens=) meant the look's own
 * sliders and are not read: a look always runs with its own values. VPVT 5: LK_MORE's keys after them, the same rule
 * (LK_MORE's order); the longest line, every key and profile=-15, fits LK_LINE_MAX ---- */
#define LK_TXT_FILE "/data/viceFx/ps5-fg-look.txt"
#define LK_SW "look" /* /data/viceFx/ps5-fg-look */
#define LK_LINE_MAX 192 /* menu_lk.inc's line[] and g_lk_saved[] (VPVT F4: was 96); the file read: 256 */
/* LK_MORE's keys after the six's, each only when not neutral; n: the line so far (returned grown, or as it was) */
static inline int lk_more_format(char *buf, size_t cap, int n, const lk_vals &v)
{
    for (const lk_more_row &m : LK_MORE)
        if (v.*m.f != m.neutral && n > 0 && (size_t)n < cap)
            n += snprintf(buf + n, cap - (size_t)n, " %s=%d", m.key, v.*m.f);
    return n;
}
static inline int lk_format(char *buf, size_t cap, const lk_vals &v)
{
    const lk_vals d = lk_defaults();
    const struct
    {
        const char *key;
        int x, neutral;
    } rows[] = {{"gsat", v.gsat, d.gsat},       {"gexp", v.gexp, d.gexp},       {"gwarm", v.gwarm, d.gwarm},
                {"gbloom", v.gbloom, d.gbloom}, {"ggrain", v.ggrain, d.ggrain}, {"glens", v.glens, d.glens}};
    int n = snprintf(buf, cap, "profile=%d", v.profile > 0 ? v.profile : v.kept > 1 ? -v.kept : 0);
    for (const auto &r : rows)
        if (r.x != r.neutral && n > 0 && (size_t)n < cap)
            n += snprintf(buf + n, cap - (size_t)n, " %s=%d", r.key, r.x);
    n = lk_more_format(buf, cap, n, v); /* VPVT 5 */
    if (n > 0 && (size_t)n < cap)
        n += snprintf(buf + n, cap - (size_t)n, "\n");
    return n > 0 && (size_t)n < cap ? n : -1;
}
/* key (e.g. "gbloom=") at a token's start in s (the line's start or after a blank) followed by a number: 1 and *x
 * (held to +-100000), else 0 ("xgbloom=" is not "gbloom=") */
static inline int lk_key(const char *s, const char *key, long *x)
{
    const char *p = s;
    while (p && (p = strstr(p, key)) != nullptr)
    {
        if (p == s || p[-1] == ' ' || p[-1] == '\t' || p[-1] == '\n' || p[-1] == '\r')
            break;
        p++;
    }
    if (!p)
        return 0;
    p += strlen(key);
    char *end = nullptr;
    const long r = strtol(p, &end, 10);
    if (end == p)
        return 0;
    *x = r < -100000 ? -100000 : r > 100000 ? 100000 : r;
    return 1;
}
/* LK_MORE's from the line (a key missing: the game's own; lk_clamp snaps them, from lk_pick) */
static inline void lk_more_parse(const char *s, lk_vals &v)
{
    for (const lk_more_row &m : LK_MORE)
    {
        char k[16];
        long g = 0;
        snprintf(k, sizeof(k), "%s=", m.key);
        v.*m.f = s && lk_key(s, k, &g) ? (int)g : m.neutral;
    }
}
/* the line -> v's look and rows (the locks stay): 1 when profile= was found, else 0 (v OFF, look 1 kept). Out of
 * -15..15: OFF. The rows are read whether profile= is there or not: a key missing is the game's own; a value out of
 * range is clamped, off its steps the nearest step (lk_clamp, from lk_pick) */
static inline int lk_parse(const char *s, lk_vals &v)
{
    long x = 0, g = 0;
    const int found = s ? lk_key(s, "profile=", &x) : 0;
    if (!found || x < -(VT_PRESET_COUNT - 1) || x > VT_PRESET_COUNT - 1)
        x = 0;
    v.kept = x > 0 ? (int)x : x < 0 ? (int)-x : 1;
    const lk_vals d = lk_defaults();
    v.gsat = s && lk_key(s, "gsat=", &g) ? (int)g : d.gsat;
    v.gexp = s && lk_key(s, "gexp=", &g) ? (int)g : d.gexp;
    v.gwarm = s && lk_key(s, "gwarm=", &g) ? (int)g : d.gwarm;
    v.gbloom = s && lk_key(s, "gbloom=", &g) ? (int)g : d.gbloom;
    v.ggrain = s && lk_key(s, "ggrain=", &g) ? (g ? 1 : 0) : d.ggrain;
    v.glens = s && lk_key(s, "glens=", &g) ? (g ? 1 : 0) : d.glens;
    lk_more_parse(s, v); /* VPVT 5 */
    lk_pick(v, x > 0 ? (int)x : 0);
    return found;
}

/* ---- the look's state (the Look row's help; the log) ---- */
enum
{
    LK_ST_READY,  /* the tick is in and runs: the look applies at once */
    LK_ST_NEXT,   /* no tick at this launch, a look picked: the next launch */
    LK_ST_BYTES,  /* the payload found other bytes at the site (or could not write): nothing changed */
    LK_ST_NOTICK, /* the tick is in but has not run for 5 s */
    LK_ST_STOCK,  /* no tick, no look */
    LK_ST_COUNT
};
static const char *const LK_STATE_NAMES[LK_ST_COUNT] = {"READY", "NEXT LAUNCH", "OFF", "OFF", "STOCK"};
/* the state from what the worker knows */
static inline int lk_state(bool tick_in, bool ticking, bool refused, bool stock)
{
    if (tick_in)
        return ticking ? LK_ST_READY : LK_ST_NOTICK;
    if (refused)
        return LK_ST_BYTES;
    return stock ? LK_ST_STOCK : LK_ST_NEXT;
}

/* what the page shows besides the values (the worker fills it) */
struct lk_page_state
{
    int state; /* LK_ST_* */
};

/* the Look row's help by state (two lines, 54 characters and 848 px each at most) */
#define LK_H_LOOK_OFF "A colour look instead of the film and Windy Natural:\none at a time. Cross: ON. Left / Right: 15 looks."
#define LK_H_LOOK_LIVE "ON, live: ViceTuner's look by HSgod, in the game's\ncolour stage. Film and Lighting are off. Cross: OFF."
#define LK_H_LOOK_NEXT "ON at the next launch: restart the game to put the\nlook in. Film and Lighting are off now. Cross: OFF."
#define LK_H_LOOK_WAIT "ON, waiting: no frame from the game's colour stage\nfor 5 s: a load or a cutscene? Back by itself."
#define LK_H_LOOK_REFUSED "Not on this game version: its code differs, nothing\nchanged; Film and Lighting work. See the loader log."
#define LK_H_QLOCK "ON: the game no longer cuts shadow quality in\naction. Costs GPU time. Applies at the next launch."
#define LK_H_LLOCK "ON: no draw-distance cuts while moving fast. The\ngame may slow for 1-2 s when driving. Next launch."

/* WMENU3 3.1: a Look holds the film and Windy Natural (both OFF, their picks kept) while one is picked - unless the
 * payload refused the site, where it can never run */
static inline bool lk_holds(const lk_vals &v, bool refused)
{
    return v.profile > 0 && !refused;
}

/* ORIGINAL GAME SETTINGS' six rows: the help's first line (the row's own), then a second by the state (D4) - string
 * literals, no run-time buffer. LK_ST_BYTES: the rows are greyed UNAVAILABLE */
#define LK_H_BY_STATE(first)                                                                                           \
    {                                                                                                                  \
        first "\nLive.", first "\nRestart the game once to put it in; then it is live.",                              \
            first "\nNot on this game version: its code differs.", first "\nWaiting: no game frame for 5 s. Back by itself.", \
            first "\nThe first change needs a restart; after that, live."                                             \
    }
static const char *const LK_H_SAT[LK_ST_COUNT] = LK_H_BY_STATE("Less / more colour. 100 %: the game's own. 0 %: grey.");
static const char *const LK_H_EXP[LK_ST_COUNT] = LK_H_BY_STATE("Darker / brighter picture. 0.0: the game's own.");
static const char *const LK_H_WARM[LK_ST_COUNT] = LK_H_BY_STATE("Cooler / warmer picture. 0: the game's own.");
static const char *const LK_H_GBLOOM[LK_ST_COUNT] = LK_H_BY_STATE("The game's bloom (timecycle). Lower: a smaller glow.");
static const char *const LK_H_GRAIN[LK_ST_COUNT] = LK_H_BY_STATE("OFF: none of the game's own grain. Ours is apart.");
static const char *const LK_H_LENS[LK_ST_COUNT] = LK_H_BY_STATE("OFF: no colour fringes or distortion at the edges.");
/* Timecycle bloom's pills, LK_GBLOOM_PCT's order */
static const char *const LK_GBLOOM_NAMES[LK_NGBLOOM] = {"OFF",   "10 %",  "25 %",  "50 %", "75 %",
                                                        "100 %", "125 %", "150 %", "200 %"};

/* the page's rows by id, per build (md_page_items gives g_lk_count of them; 10 at most). An FSR4 build has the Look
 * on WINDYLIGHTING (wf_menu.h WF_R_LOOK) */
#if G6_FSR4_F4
static const int LK_PAGE_IDS[] = {LK_R_SAT, LK_R_EXP, LK_R_WARM, LK_R_GBLOOM, LK_R_GRAIN, LK_R_LENS, LK_R_QLOCK, LK_R_LLOCK};
#else
static const int LK_PAGE_IDS[] = {LK_R_LOOK, LK_R_SAT,   LK_R_EXP,   LK_R_WARM, LK_R_GBLOOM,
                                  LK_R_GRAIN, LK_R_LENS, LK_R_QLOCK, LK_R_LLOCK};
#endif
static md_item g_lk_items[LK_NROWS];
static int g_lk_rowid[LK_NROWS];
static int g_lk_count = 0;

/* the 15 looks' names in capitals (the pill's face), from ViceTuner's names; 0 is OFF */
static char g_lk_look_caps[VT_PRESET_COUNT][24];
static const char *lk_look_caps(int p)
{
    if (p <= 0 || p >= VT_PRESET_COUNT)
        return "OFF";
    char *o = g_lk_look_caps[p];
    if (!o[0])
    {
        const char *n = VT_PRESET_NAMES[p];
        size_t i = 0;
        for (; n[i] && i + 1 < sizeof(g_lk_look_caps[p]); i++)
            o[i] = n[i] >= 'a' && n[i] <= 'z' ? (char)(n[i] - 32) : n[i];
        o[i] = 0;
    }
    return o;
}
/* the Look row in a state: OFF + the 15 looks; refused: UNAVAILABLE, greyed (WMENU3 2.2, 2.3) */
static inline md_item lk_look_item(const lk_vals &v, int st)
{
    if (st == LK_ST_BYTES)
    {
        md_item it = md_item{"★", "Look", 1, {"UNAVAILABLE"}, LK_H_LOOK_REFUSED};
        it.greyed = true;
        return it;
    }
    md_item it = md_item{"★", "Look", VT_PRESET_COUNT, {},
                         v.profile <= 0            ? LK_H_LOOK_OFF
                         : st == LK_ST_READY       ? LK_H_LOOK_LIVE
                         : st == LK_ST_NOTICK      ? LK_H_LOOK_WAIT
                                                   : LK_H_LOOK_NEXT};
    for (int p = 0; p < VT_PRESET_COUNT && p < MD_MAX_VALS; p++)
        it.vals[p] = lk_look_caps(p);
    return it;
}

/* Left / Right on a number row: to the next multiple of step that way (a stray 108 goes to 110 or 100), clamped */
static inline int lk_snap(int x, int d, int step, int lo, int hi)
{
    const int r = ((x % step) + step) % step; /* x's distance above the multiple at or below it */
    const int q = d > 0 ? x - r + step : r ? x - r : x - step;
    return lk_clampi(q, lo, hi);
}
/* a number row's text (Saturation, Exposure, Warmth): four buffers a row in turn, so the menu thread never reads one
 * being written (md_build_lk_page turns them) */
static char g_lk_num[3][4][16];
static unsigned g_lk_num_k = 0;
static const char *lk_num_text(int row3, int kind, int x)
{
    char *o = g_lk_num[row3][g_lk_num_k & 3u];
    const int a = x < 0 ? -x : x;
    if (kind == 0) /* percent */
        snprintf(o, 16, "%d %%", x);
    else if (kind == 1) /* hundredths: one decimal on the 0.1 grid, two off it */
    {
        if (x == 0)
            snprintf(o, 16, "0.0");
        else if (a % 10 == 0)
            snprintf(o, 16, "%c%d.%d", x < 0 ? '-' : '+', a / 100, a % 100 / 10);
        else
            snprintf(o, 16, "%c%d.%02d", x < 0 ? '-' : '+', a / 100, a % 100);
    }
    else if (x) /* signed whole */
        snprintf(o, 16, "%+d", x);
    else
        snprintf(o, 16, "0");
    return o;
}
/* one of the page's rows by id in a state (D4): ORIGINAL GAME SETTINGS' six greyed UNAVAILABLE where the payload
 * refused the site, as the Look row; the locks never (a game patch, not the tick) */
static inline md_item lk_row_item(const lk_vals &v, int id, int st)
{
    const char *const *h = id == LK_R_SAT      ? LK_H_SAT
                           : id == LK_R_EXP    ? LK_H_EXP
                           : id == LK_R_WARM   ? LK_H_WARM
                           : id == LK_R_GBLOOM ? LK_H_GBLOOM
                           : id == LK_R_GRAIN  ? LK_H_GRAIN
                                               : LK_H_LENS;
    md_item it = {};
    switch (id)
    {
    case LK_R_LOOK:
        return lk_look_item(v, st);
    case LK_R_QLOCK:
        return md_item{"◈", "Quality lock", 2, {"OFF", "ON"}, LK_H_QLOCK};
    case LK_R_LLOCK:
        return md_item{"◈", "LOD lock", 2, {"OFF", "ON"}, LK_H_LLOCK};
    case LK_R_SAT:
        it = md_item{"▦", "Saturation", 1, {lk_num_text(0, 0, v.gsat)}, h[st]};
        break;
    case LK_R_EXP:
        it = md_item{"☀", "Exposure", 1, {lk_num_text(1, 1, v.gexp)}, h[st]};
        break;
    case LK_R_WARM:
        it = md_item{"≈", "Warmth", 1, {lk_num_text(2, 2, v.gwarm)}, h[st]};
        break;
    case LK_R_GBLOOM:
        it = md_item{"✦", "Timecycle bloom", LK_NGBLOOM, {}, h[st]};
        for (int i = 0; i < LK_NGBLOOM && i < MD_MAX_VALS; i++)
            it.vals[i] = LK_GBLOOM_NAMES[i];
        break;
    case LK_R_GRAIN:
        it = md_item{"≋", "Film grain", 2, {"GAME", "OFF"}, h[st]};
        break;
    default:
        it = md_item{"◉", "Lens effects", 2, {"GAME", "OFF"}, h[st]};
        break;
    }
    if (st == LK_ST_BYTES)
    {
        const md_item g = {it.icon, it.label, 1, {"UNAVAILABLE"}, h[st]};
        it = g;
        it.greyed = true;
    }
    return it;
}

static void md_build_lk_page(const lk_vals &v, const lk_page_state &s)
{
    const int st = s.state >= 0 && s.state < LK_ST_COUNT ? s.state : LK_ST_STOCK;
    int n = 0;
    g_lk_num_k++;
    for (int id : LK_PAGE_IDS)
    {
        g_lk_items[n] = lk_row_item(v, id, st);
        g_lk_rowid[n++] = id;
    }
    g_lk_count = n;
}

/* Circle on the page (DESIGN-GAMEBLOOM-1219 commit 3): the page and *row it was opened from - Tuning's Original game
 * or Upscaling's; Tuning's when that row is not on its page now */
static inline int lk_back_to(int from_page, int from_id, int *row)
{
    *row = md_row_of(from_page, from_id);
    if (*row >= 0)
        return from_page;
    *row = md_row_of(1, IT_LOOKWORLD);
    return 1;
}

/* a row's value index for md_view.vals, by id (a number row: its one pill) */
static inline int lk_row_val(const lk_vals &v, int id)
{
    switch (id)
    {
    case LK_R_LOOK:
        return v.profile >= 0 && v.profile < VT_PRESET_COUNT ? v.profile : 0;
    case LK_R_QLOCK:
        return v.qlock ? 1 : 0;
    case LK_R_LLOCK:
        return v.llock ? 1 : 0;
    case LK_R_GBLOOM:
        return lk_gbloom_idx(v.gbloom);
    case LK_R_GRAIN:
        return v.ggrain ? 0 : 1;
    case LK_R_LENS:
        return v.glens ? 0 : 1;
    default:
        return 0;
    }
}

/* a press on a row by id (d: -1 left, +1 right, 0 none; cross): true when a value changed. Look: Cross OFF / ON (the
 * look kept); Left / Right the next of the 15, round, and ON - from OFF from the look kept (the Film row's hands).
 * Saturation, Exposure, Warmth, Timecycle bloom: Left / Right one step, held at the ends; Cross nothing (V4's number
 * rows). Film grain, Lens effects and the locks: any press the other value */
static inline bool lk_step(lk_vals &v, int id, int d, bool cross)
{
    if (!d && !cross)
        return false;
    switch (id)
    {
    case LK_R_LOOK:
    {
        const int m = VT_PRESET_COUNT - 1;
        if (!d)
            lk_pick(v, v.profile > 0 ? 0 : v.kept);
        else
        {
            const int from = v.profile > 0 ? v.profile : v.kept;
            lk_pick(v, (from - 1 + (d < 0 ? m - 1 : 1)) % m + 1);
        }
        return true;
    }
    case LK_R_SAT:
    case LK_R_EXP:
    case LK_R_WARM:
    {
        if (!d)
            return false;
        int *const x = id == LK_R_SAT ? &v.gsat : id == LK_R_EXP ? &v.gexp : &v.gwarm;
        const int lo = id == LK_R_SAT ? 0 : id == LK_R_EXP ? -150 : -100;
        const int hi = id == LK_R_SAT ? 180 : id == LK_R_EXP ? 150 : 100;
        const int n = lk_snap(*x, d, id == LK_R_SAT ? LK_GSAT_STEP : 10, lo, hi);
        if (n == *x)
            return false;
        *x = n;
        return true;
    }
    case LK_R_GBLOOM:
    {
        if (!d)
            return false;
        const int i = lk_clampi(lk_gbloom_idx(v.gbloom) + (d > 0 ? 1 : -1), 0, LK_NGBLOOM - 1);
        if (LK_GBLOOM_PCT[i] == v.gbloom)
            return false;
        v.gbloom = LK_GBLOOM_PCT[i];
        return true;
    }
    case LK_R_GRAIN:
        v.ggrain = !v.ggrain;
        return true;
    case LK_R_LENS:
        v.glens = !v.glens;
        return true;
    case LK_R_QLOCK:
        v.qlock = !v.qlock;
        return true;
    case LK_R_LLOCK:
        v.llock = !v.llock;
        return true;
    default:
        return false;
    }
}
