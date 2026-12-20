/* cg_pick.h - the car gloss "Car preset" row's pure part (notes-2 cargloss/FABLE-CARPRESET-DESIGN.md; the PC's
 * car_gloss_preset): which setting is in effect, what a press may reach, and the rows file v2. No system calls, no
 * globals: cargloss.h (the worker) and wf_menu.h (the menu, the tab) both include it; tests/cargloss_test.cpp tests it.
 * The presets' numbers here are cargloss.h's CG_PRESETS in thousandths (a static_assert there keeps them the same). */
#pragma once

/* ---- the Car preset row (FABLE-CARPRESET-DESIGN; the PC's car_gloss_preset): what is in effect, derived from mode,
 * base (0 = the menu's numbers, 1 = the ini's for the mode), the five rows and the params file; never stored ---- */
enum
{
    CG_PICK_OFF,
    CG_PICK_GLOSSY,
    CG_PICK_VERY,
    CG_PICK_MIRROR,
    CG_PICK_INI,
    CG_PICK_CUSTOM,
    CG_PICK_PARAMS,
    CG_NPICKS
};
/* a preset's number k (0..4: amount, to, floor, metal, low) in thousandths */
inline constexpr int CG_PRESET_X1000[4][5] = {
    {0, 0, 0, 0, 0}, {850, 940, 100, 250, 300}, {1000, 970, 160, 450, 220}, {1000, 990, 250, 700, 150}};
static inline int cg_preset_x1000(int mode, int k)
{
    return CG_PRESET_X1000[mode < 0 ? 0 : mode > 3 ? 3 : mode][k < 0 ? 0 : k > 4 ? 4 : k];
}
/* a row set to something other than the mode's preset (by value: a row set back to the preset's number is not) */
static inline bool cg_rows_edited(int mode, const int rows[5])
{
    if (mode < 1 || mode > 3)
        return false;
    for (int k = 0; k < 5; k++)
        if (rows[k] >= 0 && rows[k] != cg_preset_x1000(mode, k))
            return true;
    return false;
}
/* ini_has: bit m (1..3) = the ini gives a key for mode m. Mode 0 -> Off; then Params file > INI > Custom > preset */
static inline int cg_pick_of(int mode, unsigned ini_has, bool base_ini, const int rows[5], bool params)
{
    if (mode < 1 || mode > 3)
        return CG_PICK_OFF;
    if (params)
        return CG_PICK_PARAMS;
    if (base_ini && ((ini_has >> mode) & 1u))
        return CG_PICK_INI;
    if (cg_rows_edited(mode, rows))
        return CG_PICK_CUSTOM;
    return mode;
}
static inline bool cg_pick_can(int pick, int mode, unsigned ini_has, const int rows[5])
{
    if (pick >= CG_PICK_OFF && pick <= CG_PICK_MIRROR)
        return true;
    if (pick == CG_PICK_INI)
        return (ini_has & 0xeu) != 0;
    if (pick == CG_PICK_CUSTOM)
        return cg_rows_edited(mode, rows);
    return false;
}
/* Left / Right (d -1 / +1): the next pick that can, held at the ends; cross: the next that can, round. Params: stays */
static inline int cg_pick_step(int cur, int d, bool cross, int mode, unsigned ini_has, const int rows[5])
{
    if (cur < 0 || cur >= CG_PICK_PARAMS)
        return cur;
    if (cross)
        d = 1;
    for (int i = 1; i < CG_PICK_PARAMS; i++)
    {
        int p = cur + d * i;
        if (cross)
            p %= CG_PICK_PARAMS;
        else if (p < 0 || p >= CG_PICK_PARAMS)
            return cur;
        if (cg_pick_can(p, mode, ini_has, rows))
            return p;
    }
    return cur;
}
/* the mode INI asks: this one if the ini has it, else the lowest it has, else 0 */
static inline int cg_pick_ini_mode(int mode, unsigned ini_has)
{
    if (mode >= 1 && mode <= 3 && ((ini_has >> mode) & 1u))
        return mode;
    for (int m = 1; m <= 3; m++)
        if ((ini_has >> m) & 1u)
            return m;
    return 0;
}
/* the rows file v2: "a s f m r mode base" (seven integers) or the old five. Returns 7, 5 or 0. rows as cg_parse_rows;
 * mode 0..3 or -1 (not saved, out of reach); base 0 / 1 (v2: 0 only for 0); an old file: base 0 when a row is set,
 * else 1; 0 (anything else): rows -1, mode -1, base 1 */
static inline int cg_parse_rows7(const char *s, int rows[5], int *mode, int *base)
{
    long v[7];
    int n = 0;
    *mode = -1;
    *base = 1;
    while (*s)
    {
        while (*s == ' ' || *s == '\t' || *s == '\n' || *s == '\r')
            s++;
        if (!*s)
            break;
        const bool neg = *s == '-';
        if (neg)
            s++;
        if (*s < '0' || *s > '9' || n == 7)
        {
            n = -1;
            break;
        }
        long x = 0;
        int d = 0;
        for (; *s >= '0' && *s <= '9'; s++, d++)
            if (d < 7)
                x = x * 10 + (*s - '0');
        if (*s && *s != ' ' && *s != '\t' && *s != '\n' && *s != '\r')
        {
            n = -1;
            break;
        }
        v[n++] = neg ? -x : x;
    }
    if (n != 5 && n != 7)
        n = 0;
    bool any = false;
    for (int k = 0; k < 5; k++)
    {
        rows[k] = n == 0 || v[k] < 0 ? -1 : v[k] > 1000 ? 1000 : (int)v[k];
        any |= rows[k] >= 0;
    }
    if (n == 7)
    {
        *mode = v[5] >= 0 && v[5] <= 3 ? (int)v[5] : -1;
        *base = v[6] == 0 ? 0 : 1;
    }
    else if (n == 5)
        *base = any ? 0 : 1;
    return n;
}
