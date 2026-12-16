/* menu_lk.h - the LOOK & WORLD page (ps5-fsr4-lite THIET-KE-VICETUNER-PORT.md 3.2-3.4), reached from Tuning's last row
 * "Look & world". No console code: menu_draw.h includes it (md_page_items), tests/menu_test.cpp and
 * tests/lookfx_test.cpp check every state of it. The page is MD_LK (menu_draw.h); menu_lk.inc has its pad, its values
 * and the worker's half, lookfx.inc the look tick.
 *
 * Rows: Look (ViceTuner's 16 looks), Saturation, Exposure, Warmth, Bloom, Film grain and Lens effects - entries of the
 * look tick's table (vt_look.h), live once the tick is in (State READY); a look sets the six rows under it as it
 * says, then each can be moved on its own; Quality lock and LOD lock - two game patches (patches/make_xml.py), each a switch
 * /data/ps5-fg-patch-qualitylock / -lodlock, applied at the next launch; State - what the look tick is doing.
 * The look rows are kept in /data/ps5-fg-look.txt, one line (lk_format); /data/ps5-fg-look (the payload puts the
 * tick in at the next launch) is there while they are not at the game's own.
 * Credits: HSgod (ViceTuner v2.3.0, GPL-3.0) for the tables, the looks and the tick (vt_look.h, ../one/look_rows.h);
 * the research behind the two locks by OverkillLabs3. */
#pragma once
#include "vt_look.h"
#include <stdio.h>
#include <stdlib.h>

enum
{
    LK_R_LOOK,
    LK_R_SAT,
    LK_R_EXP,
    LK_R_WARM,
    LK_R_BLOOM,
    LK_R_GRAIN,
    LK_R_LENS,
    LK_R_QLOCK,
    LK_R_LLOCK,
    LK_R_STATE,
    LK_NROWS
};

/* the page's values: what the pad changes (menu_lk.inc), what /data/ps5-fg-look.txt and the switches hold */
struct lk_vals
{
    int profile;          /* 0..15: vt_look.h VT_PRESET_* (0 the game's own) */
    int sat, exp, warm;   /* saturation in %, exposure in hundredths, warmth in % (-100 cool .. +100 warm) */
    int bloom;            /* bloom in % */
    int grain, lens;      /* 1 ON (the game's own), 0 OFF */
    int qlock, llock;     /* 0 OFF, 1 ON: the next launch (switches, not in look.txt) */
};
static inline lk_vals lk_defaults(void)
{
    lk_vals v = {};
    v.sat = 100, v.bloom = 100, v.grain = 1, v.lens = 1;
    return v;
}
/* the look rows all at the game's own: an empty table, no look tick at the next launch */
static inline bool lk_is_stock(const lk_vals &v)
{
    return v.profile == 0 && v.sat == 100 && v.exp == 0 && v.warm == 0 && v.bloom == 100 && v.grain && v.lens;
}
static inline int lk_clampi(int x, int lo, int hi)
{
    return x < lo ? lo : x > hi ? hi : x;
}
static inline void lk_clamp(lk_vals &v)
{
    v.profile = lk_clampi(v.profile, 0, VT_PRESET_COUNT - 1);
    v.sat = lk_clampi(v.sat, 0, 180);
    v.exp = lk_clampi(v.exp, -150, 150);
    v.warm = lk_clampi(v.warm, -100, 100);
    v.bloom = lk_clampi(v.bloom, 0, 250);
    v.grain = v.grain ? 1 : 0, v.lens = v.lens ? 1 : 0;
    v.qlock = v.qlock ? 1 : 0, v.llock = v.llock ? 1 : 0;
}

/* ---- /data/ps5-fg-look.txt: "profile=0 sat=100 exp=0 warm=0 bloom=100 grain=1 lens=1" ---- */
#define LK_TXT_FILE "/data/ps5-fg-look.txt"
#define LK_SW "look" /* /data/ps5-fg-look */
static inline int lk_format(char *buf, size_t cap, const lk_vals &v)
{
    const int n = snprintf(buf, cap, "profile=%d sat=%d exp=%d warm=%d bloom=%d grain=%d lens=%d\n", v.profile, v.sat,
                           v.exp, v.warm, v.bloom, v.grain, v.lens);
    return n > 0 && (size_t)n < cap ? n : -1;
}
/* the fields found go into v (clamped), the others stay; the number of fields found */
static inline int lk_parse(const char *s, lk_vals &v)
{
    static const char *const K[7] = {"profile=", "sat=", "exp=", "warm=", "bloom=", "grain=", "lens="};
    int *const F[7] = {&v.profile, &v.sat, &v.exp, &v.warm, &v.bloom, &v.grain, &v.lens};
    int found = 0;
    for (int k = 0; k < 7 && s; k++)
    {
        const char *p = s;
        while ((p = strstr(p, K[k])) != nullptr)
        {
            if (p == s || p[-1] == ' ' || p[-1] == '\t' || p[-1] == '\n' || p[-1] == '\r')
                break;
            p++;
        }
        if (!p)
            continue;
        p += strlen(K[k]);
        char *end = nullptr;
        const long x = strtol(p, &end, 10);
        if (end == p)
            continue;
        *F[k] = (int)(x < -100000 ? -100000 : x > 100000 ? 100000 : x);
        found++;
    }
    lk_clamp(v);
    return found;
}

/* ---- the table the look tick applies (vt_look.h, ViceTuner's builder) ---- */
static inline void lk_sliders(const lk_vals &v, vt_sliders &sl)
{
    vt_sliders_from_preset(&sl, (uint32_t)v.profile); /* the look's own values, the rows' over them */
    sl.saturation = (float)v.sat / 100.0f;
    sl.exposure = (float)v.exp / 100.0f;
    sl.color_temp = (float)v.warm / 100.0f;
    sl.bloom = (float)v.bloom / 100.0f;
    sl.no_grain = v.grain ? 0u : 1u;
    sl.no_ca = v.lens ? 0u : 1u;        /* Lens effects OFF: the colour fringes (822, 823) ... */
    sl.no_lens_dist = v.lens ? 0u : 1u; /* ... and the lens distortion (820) */
    vt_sliders_clamp(&sl);
}
/* a look picked: the rows as ViceTuner's look sets its sliders (its values in %, hundredths) */
static inline int lk_round100(float x)
{
    return (int)(x * 100.0f + (x >= 0.0f ? 0.5f : -0.5f));
}
static inline void lk_pick(lk_vals &v, int profile)
{
    vt_sliders sl;
    v.profile = lk_clampi(profile, 0, VT_PRESET_COUNT - 1);
    vt_sliders_from_preset(&sl, (uint32_t)v.profile);
    v.sat = lk_round100(sl.saturation), v.exp = lk_round100(sl.exposure), v.warm = lk_round100(sl.color_temp);
    v.bloom = lk_round100(sl.bloom), v.grain = sl.no_grain ? 0 : 1, v.lens = sl.no_ca ? 0 : 1;
    lk_clamp(v);
}
/* Left / Right on a number row: to the next multiple of step that way (a look's 108 % goes to 110 or 100), clamped */
static inline int lk_snap(int x, int d, int step, int lo, int hi)
{
    const int r = ((x % step) + step) % step; /* x's distance above the multiple at or below it */
    const int q = d > 0 ? x - r + step : r ? x - r : x - step;
    return lk_clampi(q, lo, hi);
}
static inline uint32_t lk_build_table(const lk_vals &v, lk_table &t)
{
    vt_sliders sl;
    lk_sliders(v, sl);
    vt_build(&t, (uint32_t)v.profile, &sl, 1.0f); /* no automatic LOD scale (ViceTuner's auto_lod is not taken) */
    return t.count;
}

/* ---- the State row ---- */
enum
{
    LK_ST_READY,  /* the tick is in and runs: every look row applies at once */
    LK_ST_NEXT,   /* no tick at this launch, the rows are not at the game's own: the next launch */
    LK_ST_BYTES,  /* the payload found other bytes at the site (or could not write): nothing changed */
    LK_ST_NOTICK, /* the tick is in but has not run for 5 s */
    LK_ST_STOCK,  /* no tick, the rows at the game's own */
    LK_ST_COUNT
};
static const char *const LK_STATE_NAMES[LK_ST_COUNT] = {"READY", "NEXT LAUNCH", "OFF", "OFF", "STOCK"};
static const char *const LK_STATE_HELP[LK_ST_COUNT] = {
    "READY: the look code runs in the game's colour stage.\nEvery row above it applies at once.",
    "NEXT LAUNCH: restart the game to put the look code in.\nThe rows are kept in /data/ps5-fg-look.txt.",
    "OFF: the game's code differs here; nothing changed.\nSee ps5-fg-loader.txt (its look: lines).",
    "OFF: no tick for 5 s; the page's rows are not applied.\nA load or a cutscene? It comes back by itself.",
    "STOCK: everything on this page is at the game's own.\nNo look code goes in at the next launch.",
};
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

#define LK_H_LOOK "ViceTuner's 16 looks, applied in the game's own\ncolour stage. Live. Picking one resets the sliders."
#define LK_H_SAT "Left / Right: 10 % less / more colour, at once.\n100 % is the game's own. 0 % is black and white."
#define LK_H_EXP "Left / Right: darker / brighter, at once.\n0.0 is the game's own exposure."
#define LK_H_WARM "Left / Right: cooler / warmer picture, at once.\n0 is the game's own white balance."
#define LK_H_BLOOM "Left / Right: less / more glow around lights.\n100 % is the game's own. Live."
#define LK_H_GRAIN "OFF: no film grain. Generated frames stay cleaner.\nON: the game's own grain. Live."
#define LK_H_LENS "OFF: no colour fringes and no lens distortion at\nthe screen's edges. ON: the game's own. Live."
#define LK_H_QLOCK "ON: the game no longer cuts shadow quality in\naction. Costs GPU time. Applies at the next launch."
#define LK_H_LLOCK "ON: no draw-distance cuts while moving fast. The\ngame may slow for 1-2 s when driving. Next launch."

static md_item g_lk_items[LK_NROWS];
static const int g_lk_count = LK_NROWS;

/* the 16 looks' names in capitals (the pill's face), from ViceTuner's names */
static char g_lk_look_caps[VT_PRESET_COUNT][24];
static const char *lk_look_caps(int p)
{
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
/* a number row's text: four buffers a row in turn, so the menu thread never reads one being written */
static char g_lk_num[4][4][16];
static unsigned g_lk_num_k = 0;
static const char *lk_num_text(int row4, int kind, int x)
{
    char *o = g_lk_num[row4][g_lk_num_k & 3u];
    const int a = x < 0 ? -x : x;
    if (kind == 0) /* percent */
        snprintf(o, 16, "%d %%", x);
    else if (kind == 1) /* hundredths: one decimal on the 0.1 grid, two off it (a look's -0.15) */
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

static void md_build_lk_page(const lk_vals &v, const lk_page_state &s)
{
    md_item *it = g_lk_items;
    g_lk_num_k++;
    it[LK_R_LOOK] = md_item{"★", "Look", VT_PRESET_COUNT, {}, LK_H_LOOK};
    for (int p = 0; p < VT_PRESET_COUNT && p < MD_MAX_VALS; p++)
        it[LK_R_LOOK].vals[p] = lk_look_caps(p);
    it[LK_R_SAT] = md_item{"▦", "Saturation", 1, {lk_num_text(0, 0, v.sat)}, LK_H_SAT};
    it[LK_R_EXP] = md_item{"☀", "Exposure", 1, {lk_num_text(1, 1, v.exp)}, LK_H_EXP};
    it[LK_R_WARM] = md_item{"≈", "Warmth", 1, {lk_num_text(2, 2, v.warm)}, LK_H_WARM};
    it[LK_R_BLOOM] = md_item{"✦", "Bloom", 1, {lk_num_text(3, 0, v.bloom)}, LK_H_BLOOM};
    it[LK_R_GRAIN] = md_item{"≋", "Film grain", 2, {"ON", "OFF"}, LK_H_GRAIN};
    it[LK_R_LENS] = md_item{"◉", "Lens effects", 2, {"ON", "OFF"}, LK_H_LENS};
    it[LK_R_QLOCK] = md_item{"◈", "Quality lock", 2, {"OFF", "ON"}, LK_H_QLOCK};
    it[LK_R_LLOCK] = md_item{"◈", "LOD lock", 2, {"OFF", "ON"}, LK_H_LLOCK};
    const int st = s.state >= 0 && s.state < LK_ST_COUNT ? s.state : LK_ST_STOCK;
    it[LK_R_STATE] = md_item{"⚙", "State", 1, {LK_STATE_NAMES[st]}, LK_STATE_HELP[st]};
    it[LK_R_STATE].greyed = true; /* shown only */
}

/* a row's value index for md_view.vals */
static inline int lk_row_val(const lk_vals &v, int row)
{
    switch (row)
    {
    case LK_R_LOOK:
        return v.profile >= 0 && v.profile < VT_PRESET_COUNT ? v.profile : 0;
    case LK_R_GRAIN:
        return v.grain ? 0 : 1;
    case LK_R_LENS:
        return v.lens ? 0 : 1;
    case LK_R_QLOCK:
        return v.qlock ? 1 : 0;
    case LK_R_LLOCK:
        return v.llock ? 1 : 0;
    default:
        return 0;
    }
}

/* a press on a row (d: -1 left, +1 right, 0 none; cross): true when a value changed */
static inline bool lk_step(lk_vals &v, int row, int d, bool cross)
{
    if (!d && !cross)
        return false;
    switch (row)
    {
    case LK_R_LOOK: /* Left / Right through the 16, round; Cross: the next */
        lk_pick(v, (v.profile + (d ? d : 1) + VT_PRESET_COUNT) % VT_PRESET_COUNT);
        return true;
    case LK_R_SAT:
    case LK_R_EXP:
    case LK_R_WARM:
    case LK_R_BLOOM:
    {
        if (!d)
            return false;
        int *const x = row == LK_R_SAT ? &v.sat : row == LK_R_EXP ? &v.exp : row == LK_R_WARM ? &v.warm : &v.bloom;
        const int lo = row == LK_R_SAT ? 0 : row == LK_R_EXP ? -150 : row == LK_R_WARM ? -100 : 0;
        const int hi = row == LK_R_SAT ? 180 : row == LK_R_EXP ? 150 : row == LK_R_WARM ? 100 : 250;
        const int n = lk_snap(*x, d, 10, lo, hi);
        if (n == *x)
            return false;
        *x = n;
        return true;
    }
    case LK_R_GRAIN:
        v.grain = !v.grain;
        return true;
    case LK_R_LENS:
        v.lens = !v.lens;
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
