/* vt_look.h - ViceTuner's timecycle looks, ported for the LOOK & WORLD page (ps5-fsr4-lite THIET-KE-VICETUNER-PORT.md
 * 3.3, 3.4). Plain C, no console code: menu_lk.h builds the look tick's table with it, tests/lookfx_test.cpp checks it
 * against a snapshot of ViceTuner's own output.
 *
 * Ported from ViceTuner v2.3.0 (github.com/HSgod/ViceTuner, commit 3bc7287), src/vt/vt_timecycle.h and
 * src/vt/vt_timecycle.c - Copyright (C) HSgod and the ViceTuner contributors, GPL-3.0 (this file is GPL-3.0 too):
 * the timecycle variable indices, the 16 looks with their names and values, the slider defaults and limits, and the
 * table builder. Changed: the table is our struct lk_table (look_rows.h: the same 8-byte entries, no frame counter or
 * enabled word - the module keeps those), fabsf without libm, the names prefixed vt_ / VT_ as theirs. Every number,
 * every entry and their order are theirs, so a look here is the look there. */
#pragma once
#include <stdint.h>
#include <string.h>
#if __has_include("../one/look_rows.h")
#include "../one/look_rows.h"
#else
#include "look_rows.h"
#endif

/* the timecycle variable indices (theirs: from the game's JOAAT table at 0x9e48870) */
enum vt_tc_idx
{
    TC_LIGHT_DIR_COL_R = 0,
    TC_LIGHT_DIR_COL_G = 1,
    TC_LIGHT_DIR_COL_B = 2,
    TC_LIGHT_DIR_MULT = 3,
    TC_DIR_SHADOW_DIST_MULT = 177,
    TC_LIGHT_INTENSITY_MULT = 240,
    TC_SKY_STARS_ITEN = 472,
    TC_POSTFX_BLOOM = 648,
    TC_POSTFX_DESATURATION = 654,
    TC_POSTFX_NOISE = 655,
    TC_POSTFX_CORRECT_COL_R = 679,
    TC_POSTFX_CORRECT_COL_G = 680,
    TC_POSTFX_CORRECT_COL_B = 681,
    TC_POSTFX_SHIFT_COL_R = 683,
    TC_POSTFX_SHIFT_COL_G = 684,
    TC_POSTFX_SHIFT_COL_B = 685,
    TC_POSTFX_VIGNETTE = 741,
    TC_POSTFX_EXPOSURE = 794,
    TC_POSTFX_EXPOSURE_MIN = 796,
    TC_POSTFX_EXPOSURE_MAX = 797,
    TC_LENS_DIST_COEFF = 820,
    TC_CHROM_ABERRATION = 822,
    TC_CHROM_ABERRATION2 = 823,
    TC_FILMIC_OVERRIDE_DARK = 836,
    TC_FILMIC_EXPOSURE_DARK = 837,
    TC_FILMIC_A = 838,
    TC_FILMIC_B = 839,
    TC_FILMIC_W = 844,
    TC_REFLECTION_TWEAK_EMISSIVE = 1313,
    TC_FAR_CLIP = 1329,
    TC_LOD_MULT = 1331,
    TC_LOD_MULT_HD = 1332,
    TC_LOD_MULT_ORPHANHD = 1333,
    TC_LOD_MULT_LOD = 1334,
    TC_LOD_MULT_SLOD1 = 1335,
    TC_LOD_MULT_SLOD2 = 1336,
    TC_LOD_MULT_SLOD3 = 1337,
    TC_LOD_MULT_SLOD4 = 1338
};

enum vt_preset_id
{
    VT_PRESET_STOCK = 0,
    VT_PRESET_VICE_NEON = 1,
    VT_PRESET_CRISP = 2,
    VT_PRESET_FILMIC = 3,
    VT_PRESET_CLEAR_NIGHT = 4,
    VT_PRESET_MIAMI_SUN = 5,
    VT_PRESET_OLED_BLACK = 6,
    VT_PRESET_NATURAL = 7,
    VT_PRESET_GRITTY = 8,
    VT_PRESET_NOIR_BW = 9,
    VT_PRESET_CYBERPUNK = 10,
    VT_PRESET_VHS_80S = 11,
    VT_PRESET_TROPICAL = 12,
    VT_PRESET_TEAL_ORANGE = 13,
    VT_PRESET_SEPIA = 14,
    VT_PRESET_MATRIX = 15,
    VT_PRESET_COUNT = 16
};

/* their names, as their menu shows them */
static const char *const VT_PRESET_NAMES[VT_PRESET_COUNT] = {
    "Stock",          "Vice City Neon", "Crisp & Clear", "Filmic Cinema",   "Clear Night",   "Miami Sunset",
    "OLED True Black", "Natural Daylight", "Gritty Liberty", "Neo-Noir B&W", "Cyberpunk 2084", "80s VHS Retro",
    "Tropical HDR",   "Teal & Orange",  "Vintage Sepia", "Emerald Cinema"};

/* the live sliders (neutral values = no override on top of the look) */
struct vt_sliders
{
    float saturation;    /* 0.00 .. 1.80 (1.00 = neutral, desaturation MUL) */
    float contrast;      /* 0.50 .. 1.80 (1.00 = neutral, filmic curve A/B MUL) */
    float exposure;      /* -1.50 .. +1.50 (0.00 = neutral, ADD) */
    float bloom;         /* 0.00 .. 2.50 (1.00 = neutral, MUL) */
    float neon_boost;    /* 0.50 .. 3.00 (1.00 = neutral, reflection emissive MUL) */
    float black_level;   /* 0.50 .. 1.50 (1.00 = neutral, black floor ADD) */
    float hdr_white;     /* 0.50 .. 2.00 (1.00 = neutral, filmic white point MUL) */
    float color_temp;    /* -1.00 .. +1.00 (0.00 = neutral, cool <-> warm R/B MUL) */
    float shadow_dist;   /* 0.40 .. 1.50 (1.00 = neutral, dir shadow dist MUL) */
    float lod_mult;      /* 0.40 .. 1.50 (1.00 = neutral, LOD multipliers MUL) */
    float far_clip_mult; /* 0.50 .. 1.50 (1.00 = neutral, far_clip MUL) */
    uint32_t no_vignette;  /* 0/1 */
    uint32_t no_grain;     /* 0/1 */
    uint32_t no_ca;        /* 0/1 (chromatic aberration) */
    uint32_t no_lens_dist; /* 0/1 (lens distortion) */
};

static inline float vt_clampf(float v, float lo, float hi)
{
    return v < lo ? lo : v > hi ? hi : v;
}
static inline float vt_fabsf(float v)
{
    return v < 0.0f ? -v : v;
}

static inline void vt_sliders_defaults(struct vt_sliders *sl)
{
    memset(sl, 0, sizeof(*sl));
    sl->saturation = 1.00f;
    sl->contrast = 1.00f;
    sl->exposure = 0.00f;
    sl->bloom = 1.00f;
    sl->neon_boost = 1.00f;
    sl->black_level = 1.00f;
    sl->hdr_white = 1.00f;
    sl->color_temp = 0.00f;
    sl->shadow_dist = 1.00f;
    sl->lod_mult = 1.00f;
    sl->far_clip_mult = 1.00f;
}

static inline void vt_sliders_from_preset(struct vt_sliders *sl, uint32_t preset_id)
{
    vt_sliders_defaults(sl);
    switch (preset_id)
    {
    case VT_PRESET_VICE_NEON:
        sl->saturation = 1.60f, sl->exposure = 0.20f, sl->bloom = 2.10f, sl->neon_boost = 2.60f;
        sl->no_vignette = 1u, sl->no_grain = 1u;
        break;
    case VT_PRESET_CRISP:
        sl->saturation = 1.08f, sl->exposure = 0.10f, sl->bloom = 0.25f, sl->hdr_white = 1.15f, sl->far_clip_mult = 1.30f;
        sl->no_vignette = 1u, sl->no_grain = 1u, sl->no_ca = 1u;
        break;
    case VT_PRESET_FILMIC:
        sl->saturation = 0.88f, sl->exposure = -0.15f, sl->bloom = 1.25f, sl->black_level = 0.76f, sl->hdr_white = 1.40f;
        sl->no_grain = 1u;
        break;
    case VT_PRESET_CLEAR_NIGHT:
        sl->saturation = 1.25f, sl->exposure = 0.55f, sl->bloom = 1.50f, sl->neon_boost = 2.80f;
        sl->no_vignette = 1u, sl->no_grain = 1u;
        break;
    case VT_PRESET_MIAMI_SUN:
        sl->saturation = 1.40f, sl->exposure = 0.15f, sl->bloom = 1.75f, sl->neon_boost = 1.50f, sl->hdr_white = 1.25f;
        sl->no_grain = 1u;
        break;
    case VT_PRESET_OLED_BLACK:
        sl->saturation = 1.22f, sl->exposure = -0.05f, sl->bloom = 1.05f, sl->black_level = 0.60f, sl->hdr_white = 1.55f;
        sl->no_vignette = 1u, sl->no_grain = 1u, sl->no_ca = 1u;
        break;
    case VT_PRESET_NATURAL:
        sl->saturation = 0.95f, sl->exposure = -0.05f, sl->bloom = 0.70f, sl->far_clip_mult = 1.20f;
        sl->no_vignette = 1u, sl->no_grain = 1u, sl->no_ca = 1u;
        break;
    case VT_PRESET_GRITTY:
        sl->saturation = 0.45f, sl->exposure = -0.30f, sl->bloom = 0.80f, sl->black_level = 0.88f;
        sl->no_ca = 1u;
        break;
    case VT_PRESET_NOIR_BW:
        sl->saturation = 0.00f, sl->exposure = -0.10f, sl->bloom = 1.45f, sl->black_level = 0.68f, sl->hdr_white = 1.50f;
        sl->no_ca = 1u;
        break;
    case VT_PRESET_CYBERPUNK:
        sl->saturation = 1.35f, sl->exposure = 0.05f, sl->bloom = 1.75f, sl->neon_boost = 3.00f, sl->black_level = 0.72f;
        sl->hdr_white = 1.30f;
        sl->no_vignette = 1u, sl->no_grain = 1u;
        break;
    case VT_PRESET_VHS_80S:
        sl->saturation = 1.15f, sl->exposure = 0.10f, sl->bloom = 1.85f, sl->black_level = 1.32f, sl->hdr_white = 0.85f;
        break;
    case VT_PRESET_TROPICAL:
        sl->saturation = 1.55f, sl->exposure = 0.25f, sl->bloom = 0.90f, sl->hdr_white = 1.60f, sl->far_clip_mult = 1.35f;
        sl->no_vignette = 1u, sl->no_grain = 1u, sl->no_ca = 1u;
        break;
    case VT_PRESET_TEAL_ORANGE:
        sl->saturation = 1.25f, sl->exposure = -0.05f, sl->bloom = 1.20f, sl->black_level = 0.80f, sl->hdr_white = 1.30f;
        sl->no_grain = 1u, sl->no_ca = 1u;
        break;
    case VT_PRESET_SEPIA:
        sl->saturation = 0.20f, sl->exposure = 0.05f, sl->bloom = 1.20f, sl->black_level = 1.15f;
        sl->no_ca = 1u;
        break;
    case VT_PRESET_MATRIX:
        sl->saturation = 0.65f, sl->exposure = -0.10f, sl->bloom = 1.25f, sl->black_level = 0.78f;
        sl->no_vignette = 1u, sl->no_ca = 1u;
        break;
    case VT_PRESET_STOCK:
    default:
        break;
    }
}

static inline void vt_sliders_clamp(struct vt_sliders *sl)
{
    sl->saturation = vt_clampf(sl->saturation, 0.00f, 1.80f);
    sl->contrast = vt_clampf(sl->contrast, 0.50f, 1.80f);
    sl->exposure = vt_clampf(sl->exposure, -1.50f, 1.50f);
    sl->bloom = vt_clampf(sl->bloom, 0.00f, 2.50f);
    sl->neon_boost = vt_clampf(sl->neon_boost, 0.50f, 3.00f);
    sl->black_level = vt_clampf(sl->black_level, 0.50f, 1.50f);
    sl->hdr_white = vt_clampf(sl->hdr_white, 0.50f, 2.00f);
    sl->color_temp = vt_clampf(sl->color_temp, -1.00f, 1.00f);
    sl->shadow_dist = vt_clampf(sl->shadow_dist, 0.40f, 1.50f);
    sl->lod_mult = vt_clampf(sl->lod_mult, 0.40f, 1.50f);
    sl->far_clip_mult = vt_clampf(sl->far_clip_mult, 0.50f, 1.50f);
    sl->no_vignette = sl->no_vignette ? 1u : 0u;
    sl->no_grain = sl->no_grain ? 1u : 0u;
    sl->no_ca = sl->no_ca ? 1u : 0u;
    sl->no_lens_dist = sl->no_lens_dist ? 1u : 0u;
}

static inline void vt_push(struct lk_table *t, uint16_t idx, uint16_t mode, float val)
{
    if (t->count >= LK_MAX_ENTRIES)
        return;
    t->e[t->count].idx = idx;
    t->e[t->count].mode = mode;
    t->e[t->count].val = val;
    t->count++;
}

/* their vt_build_shm: the look's own grading, then the sliders that are not neutral, in their order */
static inline void vt_build(struct lk_table *t, uint32_t preset_id, const struct vt_sliders *sl, float auto_lod_mult)
{
    memset(t, 0, sizeof(*t));
    if (preset_id == VT_PRESET_VICE_NEON)
    {
        vt_push(t, TC_POSTFX_CORRECT_COL_R, LK_MODE_MUL, 1.18f);
        vt_push(t, TC_POSTFX_CORRECT_COL_G, LK_MODE_MUL, 0.90f);
        vt_push(t, TC_POSTFX_CORRECT_COL_B, LK_MODE_MUL, 1.22f);
        vt_push(t, TC_POSTFX_SHIFT_COL_R, LK_MODE_ADD, 0.03f);
        vt_push(t, TC_POSTFX_SHIFT_COL_B, LK_MODE_ADD, 0.05f);
    }
    else if (preset_id == VT_PRESET_FILMIC)
    {
        vt_push(t, TC_FILMIC_A, LK_MODE_SET, 0.32f);
        vt_push(t, TC_FILMIC_B, LK_MODE_SET, 0.35f);
        vt_push(t, TC_FILMIC_W, LK_MODE_SET, 5.00f);
    }
    else if (preset_id == VT_PRESET_CLEAR_NIGHT)
    {
        vt_push(t, TC_SKY_STARS_ITEN, LK_MODE_MUL, 3.00f);
        vt_push(t, TC_POSTFX_CORRECT_COL_R, LK_MODE_MUL, 0.94f);
        vt_push(t, TC_POSTFX_CORRECT_COL_G, LK_MODE_MUL, 0.98f);
        vt_push(t, TC_POSTFX_CORRECT_COL_B, LK_MODE_MUL, 1.10f);
    }
    else if (preset_id == VT_PRESET_MIAMI_SUN)
    {
        vt_push(t, TC_POSTFX_CORRECT_COL_R, LK_MODE_MUL, 1.24f);
        vt_push(t, TC_POSTFX_CORRECT_COL_G, LK_MODE_MUL, 1.04f);
        vt_push(t, TC_POSTFX_CORRECT_COL_B, LK_MODE_MUL, 0.78f);
        vt_push(t, TC_POSTFX_SHIFT_COL_R, LK_MODE_ADD, 0.05f);
    }
    else if (preset_id == VT_PRESET_NATURAL)
    {
        vt_push(t, TC_POSTFX_CORRECT_COL_R, LK_MODE_MUL, 0.96f);
        vt_push(t, TC_POSTFX_CORRECT_COL_G, LK_MODE_MUL, 1.00f);
        vt_push(t, TC_POSTFX_CORRECT_COL_B, LK_MODE_MUL, 1.05f);
    }
    else if (preset_id == VT_PRESET_GRITTY)
    {
        vt_push(t, TC_POSTFX_CORRECT_COL_R, LK_MODE_MUL, 0.90f);
        vt_push(t, TC_POSTFX_CORRECT_COL_G, LK_MODE_MUL, 0.95f);
        vt_push(t, TC_POSTFX_CORRECT_COL_B, LK_MODE_MUL, 1.04f);
        vt_push(t, TC_FILMIC_A, LK_MODE_SET, 0.28f);
        vt_push(t, TC_FILMIC_W, LK_MODE_SET, 3.80f);
    }
    else if (preset_id == VT_PRESET_CYBERPUNK)
    {
        vt_push(t, TC_POSTFX_CORRECT_COL_R, LK_MODE_MUL, 0.80f);
        vt_push(t, TC_POSTFX_CORRECT_COL_G, LK_MODE_MUL, 1.06f);
        vt_push(t, TC_POSTFX_CORRECT_COL_B, LK_MODE_MUL, 1.26f);
        vt_push(t, TC_POSTFX_SHIFT_COL_B, LK_MODE_ADD, 0.05f);
    }
    else if (preset_id == VT_PRESET_VHS_80S)
    {
        vt_push(t, TC_POSTFX_CORRECT_COL_R, LK_MODE_MUL, 1.12f);
        vt_push(t, TC_POSTFX_CORRECT_COL_G, LK_MODE_MUL, 0.94f);
        vt_push(t, TC_POSTFX_CORRECT_COL_B, LK_MODE_MUL, 1.08f);
    }
    else if (preset_id == VT_PRESET_TROPICAL)
    {
        vt_push(t, TC_POSTFX_CORRECT_COL_R, LK_MODE_MUL, 1.04f);
        vt_push(t, TC_POSTFX_CORRECT_COL_G, LK_MODE_MUL, 1.08f);
        vt_push(t, TC_POSTFX_CORRECT_COL_B, LK_MODE_MUL, 1.12f);
    }
    else if (preset_id == VT_PRESET_TEAL_ORANGE)
    {
        vt_push(t, TC_POSTFX_CORRECT_COL_R, LK_MODE_MUL, 1.15f);
        vt_push(t, TC_POSTFX_CORRECT_COL_G, LK_MODE_MUL, 0.96f);
        vt_push(t, TC_POSTFX_CORRECT_COL_B, LK_MODE_MUL, 0.88f);
        vt_push(t, TC_POSTFX_SHIFT_COL_R, LK_MODE_ADD, -0.02f);
        vt_push(t, TC_POSTFX_SHIFT_COL_B, LK_MODE_ADD, 0.05f);
        vt_push(t, TC_FILMIC_A, LK_MODE_SET, 0.30f);
        vt_push(t, TC_FILMIC_W, LK_MODE_SET, 4.80f);
    }
    else if (preset_id == VT_PRESET_SEPIA)
    {
        vt_push(t, TC_POSTFX_CORRECT_COL_R, LK_MODE_MUL, 1.25f);
        vt_push(t, TC_POSTFX_CORRECT_COL_G, LK_MODE_MUL, 1.06f);
        vt_push(t, TC_POSTFX_CORRECT_COL_B, LK_MODE_MUL, 0.72f);
    }
    else if (preset_id == VT_PRESET_MATRIX)
    {
        vt_push(t, TC_POSTFX_CORRECT_COL_R, LK_MODE_MUL, 0.78f);
        vt_push(t, TC_POSTFX_CORRECT_COL_G, LK_MODE_MUL, 1.20f);
        vt_push(t, TC_POSTFX_CORRECT_COL_B, LK_MODE_MUL, 0.86f);
        vt_push(t, TC_FILMIC_A, LK_MODE_SET, 0.28f);
    }

    /* the live sliders: only the ones that are not neutral */
    if (vt_fabsf(sl->saturation - 1.0f) > 0.01f)
        vt_push(t, TC_POSTFX_DESATURATION, LK_MODE_MUL, sl->saturation);
    if (vt_fabsf(sl->contrast - 1.0f) > 0.01f)
    {
        vt_push(t, TC_FILMIC_A, LK_MODE_MUL, sl->contrast);
        vt_push(t, TC_FILMIC_B, LK_MODE_MUL, sl->contrast);
    }
    if (vt_fabsf(sl->exposure) > 0.01f)
    {
        vt_push(t, TC_POSTFX_EXPOSURE, LK_MODE_ADD, sl->exposure);
        vt_push(t, TC_POSTFX_EXPOSURE_MIN, LK_MODE_ADD, sl->exposure);
        vt_push(t, TC_POSTFX_EXPOSURE_MAX, LK_MODE_ADD, sl->exposure);
    }
    if (vt_fabsf(sl->bloom - 1.0f) > 0.01f)
        vt_push(t, TC_POSTFX_BLOOM, LK_MODE_MUL, sl->bloom);
    if (vt_fabsf(sl->neon_boost - 1.0f) > 0.01f)
        vt_push(t, TC_REFLECTION_TWEAK_EMISSIVE, LK_MODE_MUL, sl->neon_boost);
    if (vt_fabsf(sl->black_level - 1.0f) > 0.01f)
    {
        const float bl_off = (sl->black_level - 1.0f) * 0.18f;
        vt_push(t, TC_POSTFX_SHIFT_COL_R, LK_MODE_ADD, bl_off);
        vt_push(t, TC_POSTFX_SHIFT_COL_G, LK_MODE_ADD, bl_off);
        vt_push(t, TC_POSTFX_SHIFT_COL_B, LK_MODE_ADD, bl_off);
    }
    if (vt_fabsf(sl->hdr_white - 1.0f) > 0.01f)
        vt_push(t, TC_FILMIC_W, LK_MODE_MUL, sl->hdr_white);
    if (vt_fabsf(sl->color_temp) > 0.01f)
    {
        vt_push(t, TC_POSTFX_CORRECT_COL_R, LK_MODE_MUL, 1.0f + sl->color_temp * 0.20f);
        vt_push(t, TC_POSTFX_CORRECT_COL_B, LK_MODE_MUL, 1.0f - sl->color_temp * 0.20f);
    }
    if (vt_fabsf(sl->shadow_dist - 1.0f) > 0.01f)
        vt_push(t, TC_DIR_SHADOW_DIST_MULT, LK_MODE_MUL, sl->shadow_dist);
    const float eff_lod = vt_clampf(sl->lod_mult * auto_lod_mult, 0.35f, 1.50f);
    if (vt_fabsf(eff_lod - 1.0f) > 0.01f)
    {
        vt_push(t, TC_LOD_MULT, LK_MODE_MUL, eff_lod);
        vt_push(t, TC_LOD_MULT_HD, LK_MODE_MUL, eff_lod);
        vt_push(t, TC_LOD_MULT_ORPHANHD, LK_MODE_MUL, eff_lod);
        vt_push(t, TC_LOD_MULT_LOD, LK_MODE_MUL, eff_lod);
        vt_push(t, TC_LOD_MULT_SLOD1, LK_MODE_MUL, eff_lod);
        vt_push(t, TC_LOD_MULT_SLOD2, LK_MODE_MUL, eff_lod);
        vt_push(t, TC_LOD_MULT_SLOD3, LK_MODE_MUL, eff_lod);
        vt_push(t, TC_LOD_MULT_SLOD4, LK_MODE_MUL, eff_lod);
    }
    if (vt_fabsf(sl->far_clip_mult - 1.0f) > 0.01f)
        vt_push(t, TC_FAR_CLIP, LK_MODE_MUL, sl->far_clip_mult);
    if (sl->no_vignette)
        vt_push(t, TC_POSTFX_VIGNETTE, LK_MODE_SET, 0.0f);
    if (sl->no_grain)
        vt_push(t, TC_POSTFX_NOISE, LK_MODE_SET, 0.0f);
    if (sl->no_ca)
    {
        vt_push(t, TC_CHROM_ABERRATION, LK_MODE_SET, 0.0f);
        vt_push(t, TC_CHROM_ABERRATION2, LK_MODE_SET, 0.0f);
    }
    if (sl->no_lens_dist)
        vt_push(t, TC_LENS_DIST_COEFF, LK_MODE_SET, 0.0f);
}
