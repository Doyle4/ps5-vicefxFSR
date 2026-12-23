/* stab.h - the settings tab's pure part (ps5-fsr4-lite THIET-KE-SETTINGS-TAB-PS5.md 2, 4.1, 4.4, 5, 6): the rows of our
 * tabs in the game's own Settings menu (two; four with VI-Patch and ViceTuner, notes-2 FABLE-VPVT-DESIGN-1219.md), their
 * labels, the pages built from what the ViceFX menu holds, value <-> index, a locked row, the attribute object's getter,
 * the sync rule between the game's words and the picks, the tab object's fields and the pool guard's arithmetic. No game
 * address is dereferenced here and nothing of the menu's files is used: the
 * module (stab.inc) feeds it the picks and the names tables, the host test (tests/stab_test.cpp) its own.
 *
 * The scheme is .3's (larp settings_tab.rs on the PC): a page is PAGE + p, a tab TAB + p, label i is LABELS + i; a list
 * row's word holds the label hash of its value (min = the first label, max = the last), a switch row's word a byte. */
#pragma once
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "lk_words.h" /* VPVT 5: the ViceTuner page's grids and words (pure; with vt_look.h) */

#define STAB_PAGE 0x57460010u
#define STAB_TAB 0x57460020u
#define STAB_SET 0x57460003u /* a set of names the game does not have: it asks the value's own text */
#define STAB_LABELS 0x57460100u
#define STAB_PANE 0xE4DF46D5u /* the list pane of Inputs .. Audio (gfxtab's) */
#define STAB_NPAGES 4 /* WindyLighting, WindyLighting advanced, VI-Patch, ViceTuner (FABLE-VPVT-DESIGN-1219 1) */
#define STAB_PG_VP 2  /* the VI-Patch page */
#define STAB_PG_VT 3  /* the ViceTuner page */
/* all39d: a page goes into at most two tabs. The game's row pool holds 80 places (console 12-20: its own Graphics page,
 * 19 rows in one section, took 77 of 80 = 4 a row), so one tab of ours takes at most STAB_TAB_ROWS rows: 13 x 4 + 7
 * sections + STAB_POOL_MARGIN 16 = 75 <= 80. Every page of ours (19-25 rows on PC parity) was refused whole before.
 * all39e (console 12-20, all39d's log): a row of OURS takes 1 place, not the game's 4 (pages of 10 / 9 / 13 / 12 rows
 * took 10 / 9 / 13 / 12), so a page is one tab again, as the PC's (owner 12-20: "sao windyfilm thanh 2 setting"): up to
 * 28 rows x 2 + 7 sections + 16 = 79 <= 80 at the guard's 2 a row; the second tab is used only by a page over 28 */
#define STAB_PARTS 2
#define STAB_NTABS (STAB_NPAGES * STAB_PARTS)
#define STAB_TAB_ROWS 28
#define STAB_LAB_MAX 2048u
#define STAB_GENS 3         /* a dynamic list is written anew at most this often a launch (VPVT 4: was 4; the lens lists
                             * are fixed while list.tsv is, the film list changes only with films.json) */
#define STAB_FILM_SPAN 100u /* labels a film list takes (WF_ID_MAX 99) */
#define STAB_LENS_SPAN 162u /* ... a lens list (WFL_MAX + OFF / none first; one to spare since PCTAB P10) */
#define STAB_NAME_LEN 48u
#define STAB_TEXT_POOL 65536u /* the dynamic lists' strings (VPVT 4: was 98304; the fixed labels are not in it) */
static_assert(STAB_GENS * (STAB_FILM_SPAN + 2u * STAB_LENS_SPAN) * STAB_NAME_LEN <= STAB_TEXT_POOL,
              "every block of the three dynamic lists, every name at its longest, fits the pool");
#ifndef STAB_LOCK_ONE
#define STAB_LOCK_ONE 1 /* a locked row: a one-value list, the value its reason (VPVT 2); 0 the fallback (K1) */
#endif
#define STAB_POOL_MARGIN 16u
#define STAB_PER_ROW_START 2u /* all39e: ours measured at 1 a row (above); the live per-row check stays */
#define STAB_CAP_LENS 0x01u /* WF_CAP_LENS */
#define STAB_CAP_DOF 0x02u /* WF_CAP_DOF (FILM3 8) */
#define STAB_CAP_INPUT 0x08u  /* WF_CAP_INPUT (FILM3, THIET-KE-FILM3-1217.md 4.2) */
#define STAB_CAP_HALSTR 0x10u /* WF_CAP_HALSTR */
#define STAB_CAP_MIST 0x20u   /* WF_CAP_MIST */
#define STAB_CAP_VIG 0x40u  /* WF_CAP_VIG: LENSFX's two vignettes */
#define STAB_CAP_GEO 0x80u  /* WF_CAP_GEO: LENSFX's aberration, radial blur, barrel */
#define STAB_CAP_SOFT 0x1000u /* WF_CAP_SOFT: softlens's Lens softness (all38b: 0x200 is the cars') */
#define STAB_CAP_EV 0x400u  /* WF_CAP_EV: O17's Exposure (EV) */
#define STAB_CAP_GRAINHL 0x800u /* WF_CAP_GRAINHL: Even grain in highlights (all38b: 0x200 is the cars') */
#define STAB_CAP_VIEW 0x8000u /* the main page's Field of view (not a WindyFilm cap: stab.inc sets it; with films or not) */
#define STAB_CAP_CARS 0x200u  /* WF_CAP_CARS: car gloss's rows (O7 / O9) */
/* VPVT: not WindyFilm caps (stab.inc sets them) */
#define STAB_CAP_VP 0x10000u      /* the VI-Patch page: always (its rows show why they are locked without a file) */
#define STAB_CAP_NOCLOTH 0x20000u /* ... its No clothing row: set by nothing until the owner says yes (Q1) */
#define STAB_CAP_VT 0x40000u      /* the ViceTuner page: always (its State row says whether the look's hook is in) */

/* ---- the rows ---- */
/* the sections, in the PC's order of first use (PCTAB P12, THIET-KE-PCTAB-1217.md 2.1): the game sorts them by number,
 * highest first, and a section's number is 100 - its enum, so this is their order on a page */
enum
{
    STAB_SEC_LIGHT,   /* the mod's lighting: first, as the PC (was last) */
    STAB_SEC_COLOUR,  /* the film's colour (was part of "Film") */
    STAB_SEC_EFFECTS, /* the film's effects (was part of "Film") */
    STAB_SEC_LENS,
    STAB_SEC_DOF,     /* FILM3 8 */
    STAB_SEC_EXTRA,   /* LENSFX (THIET-KE-LENSFX-1217.md 8.2): the PC's Extra effects */
    STAB_SEC_CARS,    /* car gloss (O7 / O9, notes-2 FABLE-CGROWS-DESIGN.md 1): the PC's Cars, after Extra effects */
    /* VPVT 1: the VI-Patch page's (the PC's six, then the PS5's own) and the ViceTuner page's, appended */
    STAB_SEC_CAMERA,
    STAB_SEC_GYRO,
    STAB_SEC_GORE,
    STAB_SEC_WORLD,
    STAB_SEC_PICTURE,
    STAB_SEC_CHAR,
    STAB_SEC_VPPS5,
    /* FABLE-VPVT-PCALIGN-1219 1: the ViceTuner page's - the PC's five, then the PS5's Look and its own rows */
    STAB_SEC_VTEXP,
    STAB_SEC_VTCOLOUR,
    STAB_SEC_VTBLOOM,
    STAB_SEC_VTSKY,
    STAB_SEC_VTDIST,
    STAB_SEC_LOOK,
    STAB_SEC_VTMORE,
    STAB_NSEC
};
static const char *const STAB_SEC_NAMES[STAB_NSEC] = {
    "Lighting", "Film colour", "Film effects", "Lens",           "Depth of field", "Extra effects", "Cars",
    "Camera",   "Gyro aim",    "Gore",         "World",          "Picture",        "Character",     "VI-Patch on PS5",
    "Exposure", "Colour",      "Bloom and lens", "Sky and light", "Distance",       "Look",          "More on PS5"};
static const char *const STAB_TAB_NAMES[STAB_NPAGES] = {"WindyLighting", "WindyLighting advanced", "VI-Patch", "ViceTuner"};
/* all39d: a page's second tab, when its rows do not fit one (STAB_TAB_ROWS) */
static const char *const STAB_TAB_NAMES2[STAB_NPAGES] = {"WindyLighting 2", "WindyLighting advanced 2", "VI-Patch 2",
                                                         "ViceTuner 2"};
/* the VI-Patch page's title when ours went in at the second site (VI-Patch's own Settings tab holds the first): two tabs
 * never carry one name */
#define STAB_TAB_VP_ALT "VI-Patch (ViceFX)"

/* ---- a locked row (VPVT 2): shown, not changeable - the ViceFX menu's greyed one-value row carried to the tab. Its
 * list control has min == max == the label of its lock word: the value is the reason, the name and the about stay
 * (STAB_LOCK_ONE 1). The fallback (STAB_LOCK_ONE 0, if the game's UI does not take a one-value list: K1): the row keeps
 * its values, every pick is refused and put back, and the about is the reason's own (STAB_LOCK_ABOUTS). A reading
 * (Code room's, State's) is a lock word too: those rows are always locked, their word what they read ---- */
enum
{
    STAB_LK_NONE,
    STAB_LK_NOFILE, /* the reasons */
    STAB_LK_NOTFILE,
    STAB_LK_NOTVP,
    STAB_LK_NOTPS5,
    STAB_LK_UNTESTED,
    STAB_LK_VERSION, /* ... also State's reading when the look's site was refused */
    STAB_LK_NOVAR,   /* FABLE-VPVT-PCALIGN-1219 6: a PC row whose game value has no known number on PS5 */
    STAB_LK_FITS,    /* the readings: Code room's */
    STAB_LK_NOROOM,
    STAB_LK_UNKNOWN,
    STAB_LK_LIVE, /* ... State's */
    STAB_LK_RESTART,
    STAB_LK_WAITING,
    STAB_LK_STOCK,
    STAB_LK_N
};
/* the lock words (a value: 24 characters at most). "Not in the VI-Patch file" and "Off: the game's values" are the
 * design's "Not in this VI-Patch file" and "Off: every row at the game's" cut to 24 */
static const char *const STAB_LOCK_NAMES[STAB_LK_N] = {"",
                                                       "No VI-Patch file",
                                                       "Not in the VI-Patch file",
                                                       "Not in VI-Patch for PS5",
                                                       "Not on PS5",
                                                       "Untested (see last row)",
                                                       "Not on this game version",
                                                       "Not on PS5 yet",
                                                       "Fits",
                                                       "No room",
                                                       "Not known",
                                                       "Live",
                                                       "Restart the game once",
                                                       "Waiting for the game",
                                                       "Off: the game's values"};
/* the fallback's abouts of a locked row, by reason: the reason first */
static const char *const STAB_LOCK_ABOUTS[STAB_LK_FITS] = {
    "",
    "No VI-Patch file. Put VI-Patch's PPSA38500.xml in /data/viceFx/ps5-fg-patches/ and launch the game again.",
    "Not in the VI-Patch file. Your VI-Patch file has no such entry, or this mod has it built in.",
    "Not in VI-Patch for PS5. VI-Patch for PS5 has no value for it, so it cannot be set here.",
    "Not on PS5. No PS5 patch switches it alone yet.",
    "Untested (see last row). Not tried with frame generation yet: the last row, Untested entries, on Show unlocks it.",
    "Not on this game version. Its code differs on this version, so nothing is changed; the loader log says more.",
    "Not on PS5 yet. ViceTuner's public source has no number for this game value, so the mod cannot set it."};
static inline bool stab_lock_reason(int lk)
{
    return lk > STAB_LK_NONE && lk < STAB_LK_FITS;
}
enum
{
    STAB_LIST,   /* a fixed list of names */
    STAB_SWITCH, /* off / on */
    STAB_DYN     /* a list read at run time (the films, the lenses) */
};
/* what a row holds: an index in its names (STAB_F_ON, STAB_F_LIGHT: 0 / 1) */
enum
{
    STAB_F_ON,     /* the film runs */
    STAB_F_FILM,   /* which film (kept while off) */
    STAB_F_HAL,
    STAB_F_GRAIN,
    STAB_F_LENS,   /* the lens (WF_CAP_LENS), the PC's one list: 0 none, the looks, every other lens (PCTAB P10) */
    STAB_F_ANA,
    STAB_F_STREAK,
    STAB_F_LIGHT,  /* the mod's lighting (tclight) */
    STAB_F_STR,
    STAB_F_CON,
    STAB_F_HDR,
    STAB_F_EI,     /* the index in WF_EI_NAMES (EI - WF_EI_MIN) */
    STAB_F_BLOOM,
    STAB_F_GAUGE,
    STAB_F_LENSALL,
    STAB_F_AMT,
    STAB_F_SSTR,
    STAB_F_SCOL,
    STAB_F_INPUT,  /* FILM3: the film's colour input (WF_CAP_INPUT) */
    STAB_F_HALSTR, /* FILM3: the halation's strength (WF_CAP_HALSTR) */
    STAB_F_MIST,   /* FILM3: the mist filter (WF_CAP_MIST) */
    STAB_F_DOF,    /* FILM3 8, the depth of field (WF_CAP_DOF and its kernels): the file's 0 Off, 1 Cinematics only (#21
                    * D3), 2 Whole game */
    STAB_F_DSCALE,
    STAB_F_DSTOP,
    STAB_F_DFOCUS,
    STAB_F_DBOOST,
    STAB_F_DBOOSTAT,
    STAB_F_DQUAL,  /* dofhalf: DOF quality, the file's 0 Auto, 1 Quarter, 2 Half (PS5 only, no PC row) */
    STAB_F_FOV,    /* the third-person view, the ViceFX main page's Field of view: 70 .. 140 %, 100 the game's (OFF) */
    STAB_F_CA,     /* LENSFX (WF_CAP_GEO / WF_CAP_VIG): the index in wf_menu.h's WFX_*_X100 */
    STAB_F_VIG,
    STAB_F_NATVIG,
    STAB_F_RADIAL,
    STAB_F_DISTORT,
    STAB_F_CGPRESET, /* car gloss (FABLE-CARPRESET): Car preset, cg_pick.h CG_PICK_* (what is in effect; derived) */
    STAB_F_CGMODE,  /* car gloss (WF_CAP_CARS): the mode row's index is the mode 0..3 (an ask to the worker) */
    STAB_F_CGAMT,   /* ... the five: indexes in wf_menu.h's WFC_*_X1000, 0 "As the mode" */
    STAB_F_CGSMOOTH,
    STAB_F_CGFRES,
    STAB_F_CGMETAL,
    STAB_F_CGREACH,
    STAB_F_SOFT, /* softlens (THIET-KE-SOFTLENS-1218.md 6.2): the index in wf_menu.h's WFX_SOFT_X100 */
    STAB_F_LVIEW,  /* lensview (#17, WF_CAP_LENS and the view): The lens's own view, the file's 0 Off, 1 Cinematics only,
                    * 2 Whole game */
    STAB_F_GRAINHL, /* grainhl (12-18, WF_CAP_GRAINHL): Even grain in highlights 0 Kept .. 4 100 % - needs a film */
    STAB_F_EV,     /* O17 (WF_CAP_EV, THIET-KE-EV-1218.md): the index in wf_menu.h's WFX_EV_X100 */
    /* VPVT 1.1: the VI-Patch page (STAB_CAP_VP), its rows' order; bound by STAB_VP_BINDS */
    STAB_F_VFP,       /* First-person view (A) */
    STAB_F_VFPFOV,    /* First-person FOV (always locked) */
    STAB_F_VFREECAM,  /* Free camera (A) */
    STAB_F_VSHAKE,    /* No camera shake (A) */
    STAB_F_VGYRO,     /* Gyro aim (A) */
    STAB_F_VGYROX,    /* Sideways (always locked) */
    STAB_F_VGYROY,    /* Up and down (always locked) */
    STAB_F_VDISM,     /* Dismemberment chance (A, family dism) */
    STAB_F_VBLAST,    /* Explosions dismember (A) */
    STAB_F_VGORE,     /* Gore on dead bodies (A) */
    STAB_F_VCRIME,    /* No criminal profile (A) */
    STAB_F_VWEATHER,  /* Weather fix (B: IT_WSTORY) */
    STAB_F_VDARK,     /* Dark screen edges (B: patch-nodarkedges-off) */
    STAB_F_VVIG,      /* Vignette (always locked, F1) */
    STAB_F_VAIMVIG,   /* Aim and speed vignette (B: patch-novignette-off) */
    STAB_F_VBLUR,     /* Motion blur (B: IT_BLUR) */
    STAB_F_VFLARE,    /* No lens flare (B: patch-nolensflare-off is Off) */
    STAB_F_VNOBLOOM,  /* No bloom (A) */
    STAB_F_VGBLOOM,   /* Game bloom (always locked: FABLE-VPVT-PCALIGN-1219 5, the PC's composite scale) */
    STAB_F_VUW,       /* Ultrawide (A, family uw; PS5 only) */
    STAB_F_VNOCLOTH,  /* No clothing (A; STAB_CAP_NOCLOTH) */
    STAB_F_VCHAR,     /* Replace Lucia with (A, family char) */
    STAB_F_VUNCENS,   /* Uncensored (A; PS5 only) */
    STAB_F_VUNTESTED, /* Untested entries (vp-untested; PS5 only) */
    STAB_F_VROOM,     /* Code room (a reading; PS5 only) */
    /* VPVT 1.2, FABLE-VPVT-PCALIGN-1219 1: the ViceTuner page (STAB_CAP_VT), its rows' order - the PC's thirteen, State,
     * Look, the PS5's six; bound to menu_lk.inc's g_lk by stab.inc, a value row through its grid (lkw_of) */
    STAB_F_TEXP,    /* Exposure: g_lk.gexp (a mirror: the PC's half stops) */
    STAB_F_THDRW,   /* Highlights: ghdrw */
    STAB_F_TSAT,    /* Desaturation: gsat (a mirror) */
    STAB_F_TVIG,    /* Vignette: gvig */
    STAB_F_TGBLOOM, /* Timecycle bloom: gbloom */
    STAB_F_TFLARE,  /* Lens flares (always locked: STAB_LK_NOVAR, no values) */
    STAB_F_TSTARS,  /* Stars: gstars */
    STAB_F_TMOON,   /* Moon (always locked) */
    STAB_F_TSUN,    /* Sun light: gsun */
    STAB_F_TSKYAMB, /* Sky ambient (always locked) */
    STAB_F_TSHADOW, /* Shadow distance: gshadow */
    STAB_F_TFAR,    /* Far clip: gfar */
    STAB_F_TLOD,    /* Detail at distance: glod */
    STAB_F_TSTATE,  /* State (a reading: menu_lk.inc g_lk_ps.state) */
    STAB_F_TLOOK,   /* Look: g_lk.profile (0 Off; lk_pick) */
    STAB_F_TCON,    /* the PS5's: gcon, gwarm, gblack, gneon, ggrain, glens */
    STAB_F_TWARM,
    STAB_F_TBLACK,
    STAB_F_TNEON,
    STAB_F_TGRAIN,
    STAB_F_TLENS,
    STAB_NF
};
/* a ViceTuner page field's grid in lk_words.h; -1 none (State, Look, the three not on PS5, any other page's field) */
static constexpr int8_t STAB_VT_GRID[STAB_NF - STAB_F_TEXP] = {
    LKW_EXP, LKW_HDRW, LKW_SAT, LKW_VIG, LKW_GBLOOM, -1, LKW_STARS, -1, LKW_SUN, -1, LKW_SHADOW,
    LKW_FAR, LKW_LOD,  -1,      -1,      LKW_CON,    LKW_WARM, LKW_BLACK, LKW_NEON, LKW_GRAIN, LKW_LENS};
static constexpr int lkw_of(int field)
{
    return field >= STAB_F_TEXP && field < STAB_NF ? STAB_VT_GRID[field - STAB_F_TEXP] : -1;
}
/* every grid one field's, in the page's order */
static constexpr bool stab_vt_grids_ok(void)
{
    int next = 0;
    for (int f = STAB_F_TEXP; f < STAB_NF; f++)
        if (lkw_of(f) >= 0 && lkw_of(f) != next++)
            return false;
    return next == LKW_N;
}
static_assert(stab_vt_grids_ok(), "the ViceTuner page's value rows: lk_words.h's grids, each once, in their order");
struct stab_def
{
    uint8_t page, section, kind, field;
    uint32_t cap; /* the capability bit the row needs (0: none) */
    const char *name, *about;
};
/* the order of a section's rows on the page is this table's (the game sorts the sections, highest number first; the
 * table is in page, then section order) */
static const stab_def STAB_DEFS[] = {
    /* PCTAB P12 (THIET-KE-PCTAB-1217.md 2.2): the PC's rows in its order, page by page and section by section */
    {0, STAB_SEC_LIGHT, STAB_SWITCH, STAB_F_LIGHT, 0, "The mod's lighting",
     "On: the mod's lighting. Off: the game's own. Within half a second. If it does not switch, the ViceFX menu's "
     "Lighting row says why."},
    {0, STAB_SEC_COLOUR, STAB_SWITCH, STAB_F_ON, 0, "Film colour",
     "The film's own tone and colour over the picture, after the upscaler (FSR4 or the game's TAA). Off keeps the film "
     "picked below."},
    {0, STAB_SEC_COLOUR, STAB_DYN, STAB_F_FILM, 0, "Film stock or LUT",
     "Which film. Picking one turns Film colour on. The same list as the ViceFX menu's Film row. Print: on cine print "
     "film; paper: on photo paper; LUT: WindyFilm's Film LUT cans."},
    {0, STAB_SEC_EFFECTS, STAB_LIST, STAB_F_HAL, 0, "Halation",
     "Red glow around bright lights. Wrap hugs their edges and runs without the bloom. With or without a film colour."},
    {0, STAB_SEC_EFFECTS, STAB_LIST, STAB_F_GRAIN, 0, "Film grain",
     "Film grain. With or without a film colour. Turn the game's own film grain off."},
    {0, STAB_SEC_LENS, STAB_DYN, STAB_F_LENS, STAB_CAP_LENS, "Lens",
     "Real lenses as measured, the favourites first, then every other lens. The bokeh needs the depth of field. With "
     "or without a film."},
    {0, STAB_SEC_LENS, STAB_LIST, STAB_F_ANA, STAB_CAP_LENS, "Anamorphic", "An anamorphic in front of the lens."},
    {0, STAB_SEC_LENS, STAB_LIST, STAB_F_LVIEW, STAB_CAP_LENS | STAB_CAP_VIEW, "The lens's own view", /* #17: the PC's */
     "Experimental. The view of the lens's focal length: 58 mm for the Helios 44-2, closer than the game's. The "
     "anamorphic counts. Aiming still zooms. Cinematics only: the idle cinematic camera."},
    {0, STAB_SEC_LENS, STAB_LIST, STAB_F_FOV, STAB_CAP_VIEW, "Third-person view",
     "A wider or closer view in play; 100 % is the game's. Cutscenes and the first person stay. At once while the "
     "view code is in, else at the next launch (the ViceFX menu's Field of view)."},
    {0, STAB_SEC_LENS, STAB_LIST, STAB_F_STREAK, 0, "Anamorphic streak",
     "A flat streak through bright lights, as anamorphic glass. Lens flare, UDS style also shows each bright light again at four "
     "places across the middle of the picture. With or without a film colour."},
    {0, STAB_SEC_DOF, STAB_LIST, STAB_F_DOF, STAB_CAP_DOF, "Depth of field", /* #21 D3: the PC's about */
     "Blurs what is in front of and behind the focus, as a real camera. Cinematics only: in cutscenes and cinematic "
     "cameras, everything sharp in play."},
    {0, STAB_SEC_DOF, STAB_LIST, STAB_F_DSCALE, STAB_CAP_DOF, "Amount of blur",
     "1 is a full-frame camera; more is more than real."},
    /* car gloss (O7 / O9): the PC's section Cars on its Simple page, its words; the pad chord and "the game's own
     * reflections" are the PS5's */
    {0, STAB_SEC_CARS, STAB_LIST, STAB_F_CGPRESET, STAB_CAP_CARS, "Car preset",
     "Which car gloss is in use. Off or a preset sets the mode and its numbers. INI: ps5-cargloss.ini. Custom: the "
     "rows below, once changed. Params file: that file wins. Kept across launches."},
    {0, STAB_SEC_CARS, STAB_LIST, STAB_F_CGMODE, STAB_CAP_CARS, "Glossy cars",
     "Car paint, chrome and rims glossier, with sharper, stronger reflections (the game's own). Tyres and rubber "
     "stay. On the pad: R3 + D-pad Up. Kept across launches."},
    {0, STAB_SEC_CARS, STAB_LIST, STAB_F_CGAMT, STAB_CAP_CARS, "Gloss amount",
     "How much of the mode picked in Glossy cars. As the mode: all of it. The four rows below likewise put a number in "
     "place of the mode's, as ENB does."},
    {0, STAB_SEC_CARS, STAB_LIST, STAB_F_CGSMOOTH, STAB_CAP_CARS, "Reflection sharpness",
     "How smooth the paint is: the higher, the sharper the reflections; 0.99 is near a mirror."},
    {0, STAB_SEC_CARS, STAB_LIST, STAB_F_CGFRES, STAB_CAP_CARS, "Reflection strength (Fresnel)",
     "How strongly the coat reflects seen square on. Real paint is about 0.04; higher puts the sky and the street on "
     "the body more clearly."},
    {0, STAB_SEC_CARS, STAB_LIST, STAB_F_CGMETAL, STAB_CAP_CARS, "Metallic",
     "How much of the paint colour turns into coloured reflection, as metallic paint: higher gives deeper, darker "
     "paint that shines in the car's colour."},
    {0, STAB_SEC_CARS, STAB_LIST, STAB_F_CGREACH, STAB_CAP_CARS, "Reach",
     "How rough a surface can be and still take the gloss. At the widest, tyres and rubber may shine too."},
    {1, STAB_SEC_COLOUR, STAB_LIST, STAB_F_STR, 0, "Film colour strength", "How much of the film's colour goes in."},
    {1, STAB_SEC_COLOUR, STAB_LIST, STAB_F_CON, 0, "Film contrast",
     "The film's own contrast. Less keeps more of the game's HDR light."},
    {1, STAB_SEC_COLOUR, STAB_LIST, STAB_F_HDR, 0, "HDR contrast",
     "Contrast of the whole picture. Less opens the shadows and mids."},
    {1, STAB_SEC_COLOUR, STAB_LIST, STAB_F_EI, 0, "Film exposure", "Exposure in thirds of a stop, on top of the film's own."},
    {1, STAB_SEC_COLOUR, STAB_LIST, STAB_F_INPUT, STAB_CAP_INPUT, "Film colour input",
     "The curve the picture goes into the film colour with. sRGB: deeper shadows. Neutral: lighter shadows. Films 1 "
     "to 49 only."},
    {1, STAB_SEC_EFFECTS, STAB_LIST, STAB_F_HALSTR, STAB_CAP_HALSTR, "Halation strength",
     "A multiplier of the red glow; 1 is WindyFilm's. The bloom is not changed."},
    {1, STAB_SEC_EFFECTS, STAB_LIST, STAB_F_BLOOM, 0, "Film bloom",
     /* G9: the PC's words [settings_tab_rows.rs film_bloom]; G1: with the film OFF too, so no "Only with a film on." */
     "A soft glow in the light's own colour, on top of the game's own bloom."},
    {1, STAB_SEC_EFFECTS, STAB_LIST, STAB_F_MIST, STAB_CAP_MIST, "Mist filter",
     "A diffusion filter. White glows and lifts the shadows; Black glows round lights and keeps blacks deep. With or "
     "without a film colour."},
    {1, STAB_SEC_EFFECTS, STAB_LIST, STAB_F_GRAINHL, STAB_CAP_GRAINHL, "Even grain in highlights",
     "Fades the Even film grains out of bright areas, so lamps and skies stay clean. Kept: no change. 100 %: none at "
     "white. Only with an Even film grain."},
    {1, STAB_SEC_EFFECTS, STAB_LIST, STAB_F_GAUGE, 0, "Film gauge", "The film's width: 8 mm coarse, 65 mm the finest."},
    {1, STAB_SEC_LENS, STAB_LIST, STAB_F_AMT, STAB_CAP_LENS, "Lens amount", "How much of the lens."},
    {1, STAB_SEC_LENS, STAB_DYN, STAB_F_LENSALL, STAB_CAP_LENS, "All lenses", "Every measured lens, by its number."},
    {1, STAB_SEC_DOF, STAB_LIST, STAB_F_DSTOP, STAB_CAP_DOF, "Aperture",
     "The smaller the number, the more blur. As the lens: the picked lens's own (no lens: f/1.4)."},
    {1, STAB_SEC_DOF, STAB_LIST, STAB_F_DFOCUS, STAB_CAP_DOF, "Focus",
     "Auto: whatever is in the middle of the frame. The character: your own, wherever it stands. Or held at a "
     "distance."},
    {1, STAB_SEC_DOF, STAB_LIST, STAB_F_DBOOST, STAB_CAP_DOF, "Bokeh boost", "Lights in the blur get brighter."},
    {1, STAB_SEC_DOF, STAB_LIST, STAB_F_DBOOSTAT, STAB_CAP_DOF, "Boost threshold",
     "Only lights over this get brighter. Low at night."},
    {1, STAB_SEC_DOF, STAB_LIST, STAB_F_DQUAL, STAB_CAP_DOF, "DOF quality", /* dofhalf: the ViceFX menu's row */
     "How fine the blur is made. Half: finer edges, about 3 times the GPU time. Auto: Half on a PS5 Pro, else "
     "Quarter."},
    {1, STAB_SEC_EXTRA, STAB_LIST, STAB_F_SSTR, 0, "Streak strength", "How strong the streak is."},
    {1, STAB_SEC_EXTRA, STAB_LIST, STAB_F_SCOL, 0, "Streak colour", "Blue, the light's own colour, or amber."},
    {1, STAB_SEC_EXTRA, STAB_LIST, STAB_F_CA, STAB_CAP_GEO, "Chromatic aberration",
     "Colour fringes toward the corners. Not with Radial blur."},
    {1, STAB_SEC_EXTRA, STAB_LIST, STAB_F_SOFT, STAB_CAP_SOFT, "Lens softness",
     "A soft, diffused picture. Not with a mist filter."},
    {1, STAB_SEC_EXTRA, STAB_LIST, STAB_F_VIG, STAB_CAP_VIG, "Lens vignette", "Darker corners."},
    {1, STAB_SEC_EXTRA, STAB_LIST, STAB_F_NATVIG, STAB_CAP_VIG, "Natural vignetting", "The light fall-off of a wide view."},
    {1, STAB_SEC_EXTRA, STAB_LIST, STAB_F_RADIAL, STAB_CAP_GEO, "Radial blur",
     "A zoom blur toward the edges; the centre stays sharp."},
    {1, STAB_SEC_EXTRA, STAB_LIST, STAB_F_DISTORT, STAB_CAP_GEO, "Barrel distortion",
     "Straight lines bow outward toward the edges."},
    /* O17: the PC's Exposure (EV) (its Picture page); "the finished picture" left out of its words: here it is before
     * the game's tone curve */
    {1, STAB_SEC_EXTRA, STAB_LIST, STAB_F_EV, STAB_CAP_EV, "Exposure (EV)",
     "Live brightness offset in EV (-2.0 to +2.0 EV), film on or off. Works at once."},
    /* VPVT 1.1 (notes-2 FABLE-VPVT-DESIGN-1219.md): the VI-Patch page - the PC's labels and order, the PS5's own rows at
     * the ends of their sections; every row a list (a locked row needs a value label); A and B rows end with when */
    {2, STAB_SEC_CAMERA, STAB_LIST, STAB_F_VFP, STAB_CAP_VP, "First-person view",
     "Switches to the character's view on foot and while driving. In game: R3 + D-pad Right. From VI-Patch. Applies at "
     "the next launch."},
    {2, STAB_SEC_CAMERA, STAB_LIST, STAB_F_VFPFOV, STAB_CAP_VP, "First-person FOV",
     "The first-person field of view. VI-Patch for PS5 has no value for it, so it cannot be set here."},
    {2, STAB_SEC_CAMERA, STAB_LIST, STAB_F_VFREECAM, STAB_CAP_VP, "Free camera",
     "Then R3 + D-pad Left to fly and to come back. The sticks move and look. Far from the character there is less "
     "detail. Applies at the next launch."},
    {2, STAB_SEC_CAMERA, STAB_LIST, STAB_F_VSHAKE, STAB_CAP_VP, "No camera shake",
     "The camera stays still in gunfire, explosions and at speed. Applies at the next launch."},
    {2, STAB_SEC_GYRO, STAB_LIST, STAB_F_VGYRO, STAB_CAP_VP, "Gyro aim",
     "Turn the controller to aim, along with the right stick, while L2 is held. \"Always\" is not in VI-Patch for PS5. "
     "Applies at the next launch."},
    {2, STAB_SEC_GYRO, STAB_LIST, STAB_F_VGYROX, STAB_CAP_VP, "Sideways",
     "Gyro sensitivity, left and right. VI-Patch for PS5 has no gyro gain: the turn is its own."},
    {2, STAB_SEC_GYRO, STAB_LIST, STAB_F_VGYROY, STAB_CAP_VP, "Up and down",
     "Gyro sensitivity, up and down. VI-Patch for PS5 has no gyro gain: the tilt is its own."},
    {2, STAB_SEC_GORE, STAB_LIST, STAB_F_VDISM, STAB_CAP_VP, "Dismemberment chance",
     "How readily a shot takes a limb off. The game's: a few weapons at close range. Applies at the next launch."},
    {2, STAB_SEC_GORE, STAB_LIST, STAB_F_VBLAST, STAB_CAP_VP, "Explosions dismember",
     "A close explosion always does, not by chance. Applies at the next launch."},
    {2, STAB_SEC_GORE, STAB_LIST, STAB_F_VGORE, STAB_CAP_VP, "Gore on dead bodies",
     "The game stops this 10 seconds after a death. On: no limit. Applies at the next launch."},
    {2, STAB_SEC_WORLD, STAB_LIST, STAB_F_VCRIME, STAB_CAP_VP, "No criminal profile",
     "Crimes no longer lower your criminal profile. Applies at the next launch."},
    {2, STAB_SEC_WORLD, STAB_LIST, STAB_F_VWEATHER, STAB_CAP_VP, "Weather fix",
     "Fixes stuck weather so rain and sun follow the story. The ViceFX menu's Story Mode Weather Fix; Dynamic weather "
     "goes off with it. Applies at the next launch."},
    {2, STAB_SEC_PICTURE, STAB_LIST, STAB_F_VDARK, STAB_CAP_VP, "Dark screen edges",
     "Off: the top, bottom and sides are not darkened. Off is this mod's default: frame generation warps that shading. "
     "Applies at the next launch."},
    {2, STAB_SEC_PICTURE, STAB_LIST, STAB_F_VVIG, STAB_CAP_VP, "Vignette",
     "The darker corners of the picture: the same value as Vignette on the ViceTuner tab (the game's timecycle "
     "vignette). 0 %: none. At once."},
    {2, STAB_SEC_PICTURE, STAB_LIST, STAB_F_VAIMVIG, STAB_CAP_VP, "Aim and speed vignette",
     "On: the dark vignette when aiming or moving fast. Off is this mod's default: frame generation warps it. Applies "
     "at the next launch."},
    {2, STAB_SEC_PICTURE, STAB_LIST, STAB_F_VBLUR, STAB_CAP_VP, "Motion blur",
     "The game's motion blur. Off is this mod's default: blur smears generated frames. Applies at the next launch."},
    {2, STAB_SEC_PICTURE, STAB_LIST, STAB_F_VFLARE, STAB_CAP_VP, "No lens flare",
     "No lens flares from the sun and the lights. On is this mod's default; Off costs GPU time on a base PS5. Applies "
     "at the next launch."},
    {2, STAB_SEC_PICTURE, STAB_LIST, STAB_F_VNOBLOOM, STAB_CAP_VP, "No bloom",
     "No glow around the lights, the sun and the sky: all or nothing. Timecycle bloom on the ViceTuner tab sets how "
     "much instead. Applies at the next launch."},
    /* FABLE-VPVT-PCALIGN-1219 5: the PC's Game bloom scales the game's composite bloom; no PS5 mechanism does yet */
    {2, STAB_SEC_PICTURE, STAB_LIST, STAB_F_VGBLOOM, STAB_CAP_VP, "Game bloom",
     "The game's own glow around lamps and bright lights: on PS5 the same value as Timecycle bloom on the ViceTuner "
     "tab (the game's bloom by hour and weather). Does nothing while No bloom is on. At once."},
    {2, STAB_SEC_PICTURE, STAB_LIST, STAB_F_VUW, STAB_CAP_VP, "Ultrawide (PS5 only)",
     "For ultrawide monitors set to stretch 16:9. Third-person view goes to 100 % (the same game code). Applies at the "
     "next launch."},
    {2, STAB_SEC_CHAR, STAB_LIST, STAB_F_VNOCLOTH, STAB_CAP_VP | STAB_CAP_NOCLOTH, "No clothing",
     "Then hold D-pad Down and press R3 to take the clothes off, again to put them back on. Applies at the next "
     "launch."},
    {2, STAB_SEC_CHAR, STAB_LIST, STAB_F_VCHAR, STAB_CAP_VP, "Replace Lucia with",
     "From the next launch the story has Mandy or Vicky where it has Lucia (a model swap). Off also needs a launch."},
    {2, STAB_SEC_CHAR, STAB_LIST, STAB_F_VUNCENS, STAB_CAP_VP, "Uncensored (PS5 only)",
     "AU / NZ copies: the uncut game. Story mode only. Applies at the next launch."},
    {2, STAB_SEC_VPPS5, STAB_LIST, STAB_F_VUNTESTED, STAB_CAP_VP, "Untested entries",
     "Show unlocks the rows that say Untested: entries not yet tried with frame generation. If the game does not start "
     "with one, the mod takes its pick away."},
    {2, STAB_SEC_VPPS5, STAB_LIST, STAB_F_VROOM, STAB_CAP_VP, "Code room",
     "VI-Patch's code and frame generation share the game's spare code space. A pick that leaves no room is refused. "
     "The ViceFX menu's VI-Patch page says what to switch off."},
    /* VPVT 1.2, FABLE-VPVT-PCALIGN-1219 1: the ViceTuner page - the PC's five sections, labels and order (its help
     * first where it is true on PS5), then State and Look, then the PS5's own rows; every row a list. C rows say
     * nothing of when: State does */
    {3, STAB_SEC_VTEXP, STAB_LIST, STAB_F_TEXP, STAB_CAP_VT, "Exposure",
     "Brighter or darker, in stops, over the game's. PS5: up to 1.5 EV either way (ViceTuner's limit). The ViceFX "
     "menu's Exposure row is this value in finer steps."},
    {3, STAB_SEC_VTEXP, STAB_LIST, STAB_F_THDRW, STAB_CAP_VT, "Highlights",
     "Lower clips the highlights sooner; higher keeps them."},
    {3, STAB_SEC_VTCOLOUR, STAB_LIST, STAB_F_TSAT, STAB_CAP_VT, "Desaturation",
     "The game's colour: 0 % is grey, over the game's is more colour (as ViceTuner uses it). The ViceFX menu's "
     "Saturation row is this value in finer steps."},
    {3, STAB_SEC_VTCOLOUR, STAB_LIST, STAB_F_TVIG, STAB_CAP_VT, "Vignette",
     "Darkening at the corners. 0 %: none (ViceTuner's switch). The aim and speed vignette is the VI-Patch tab's row."},
    {3, STAB_SEC_VTBLOOM, STAB_LIST, STAB_F_TGBLOOM, STAB_CAP_VT, "Timecycle bloom",
     "The game's bloom by hour and weather. The ViceFX menu's Timecycle bloom row is this value. Does nothing while "
     "VI-Patch's No bloom is on."},
    {3, STAB_SEC_VTBLOOM, STAB_LIST, STAB_F_TFLARE, STAB_CAP_VT, "Lens flares",
     "Flares from the sun and the lights. Not on PS5 yet: ViceTuner's public source has no number for this game value. "
     "No lens flare on the VI-Patch tab switches them off."},
    {3, STAB_SEC_VTSKY, STAB_LIST, STAB_F_TSTARS, STAB_CAP_VT, "Stars", "How bright the stars are."},
    {3, STAB_SEC_VTSKY, STAB_LIST, STAB_F_TMOON, STAB_CAP_VT, "Moon",
     "How bright the moon is. Not on PS5 yet: ViceTuner's public source has no number for this game value."},
    {3, STAB_SEC_VTSKY, STAB_LIST, STAB_F_TSUN, STAB_CAP_VT, "Sun light",
     "Direct light. The exposure adapts, so it is mostly contrast."},
    {3, STAB_SEC_VTSKY, STAB_LIST, STAB_F_TSKYAMB, STAB_CAP_VT, "Sky ambient",
     "Fill light from the sky in the shade. Not on PS5 yet: ViceTuner's public source has no number for this game "
     "value."},
    {3, STAB_SEC_VTDIST, STAB_LIST, STAB_F_TSHADOW, STAB_CAP_VT, "Shadow distance",
     "Shadows farther out are softer and cost more. PS5: up to 120 % until measured on the console. Quality lock may "
     "hold its own value."},
    {3, STAB_SEC_VTDIST, STAB_LIST, STAB_F_TFAR, STAB_CAP_VT, "Far clip",
     "How far the world is drawn. PS5: up to 130 % until measured on the console."},
    {3, STAB_SEC_VTDIST, STAB_LIST, STAB_F_TLOD, STAB_CAP_VT, "Detail at distance",
     "Detail at a distance. Higher costs speed and memory. PS5: up to 120 % until measured on the console. LOD lock "
     "may hold its own value."},
    {3, STAB_SEC_LOOK, STAB_LIST, STAB_F_TSTATE, STAB_CAP_VT, "State",
     "Every row on this page is live once the mod's small hook is in. It goes in at launch when a look is on or a row "
     "is off the game's value: the first change needs one restart."},
    {3, STAB_SEC_LOOK, STAB_LIST, STAB_F_TLOOK, STAB_CAP_VT, "Look",
     "One of ViceTuner's 15 colour looks by HSgod, in the game's own colour stage. While a look is on it takes the "
     "place of the film colour and the mod's lighting; their picks are kept. The other rows add to it."},
    {3, STAB_SEC_VTMORE, STAB_LIST, STAB_F_TCON, STAB_CAP_VT, "Contrast", "The game's tone curve, flatter or steeper."},
    {3, STAB_SEC_VTMORE, STAB_LIST, STAB_F_TWARM, STAB_CAP_VT, "Warmth",
     "Cooler / warmer picture. The ViceFX menu's Warmth row is this value."},
    {3, STAB_SEC_VTMORE, STAB_LIST, STAB_F_TBLACK, STAB_CAP_VT, "Black level",
     "The night's black point. Under 100 %: deeper blacks, dark detail is lost. Over 100 %: lifted blacks, nights turn "
     "grey."},
    {3, STAB_SEC_VTMORE, STAB_LIST, STAB_F_TNEON, STAB_CAP_VT, "Neon boost",
     "How strongly signs and lamps show in reflections."},
    {3, STAB_SEC_VTMORE, STAB_LIST, STAB_F_TGRAIN, STAB_CAP_VT, "Film grain",
     "Off: none of the game's own grain. WindyLighting's film grain is apart."},
    {3, STAB_SEC_VTMORE, STAB_LIST, STAB_F_TLENS, STAB_CAP_VT, "Lens effects",
     "Off: no colour fringes or distortion at the edges."},
};
#define STAB_NDEFS ((int)(sizeof(STAB_DEFS) / sizeof(STAB_DEFS[0])))
static inline uint32_t stab_dyn_span(int field)
{
    return field == STAB_F_FILM ? STAB_FILM_SPAN : STAB_LENS_SPAN;
}

/* ---- what the module hands the builder ---- */
struct stab_names
{
    const char *const *s;
    int n;
};
struct stab_env
{
    uint32_t caps;              /* WF_CAP_* */
    bool light;                 /* a lighting table in this build: the Lighting row */
    int nfilm;                  /* films read (0: the film rows are not listed) */
    const char *nofile_about;   /* the about of a row with no VI-Patch file on another game build; null: 01.002.001's */
    bool dof_ok;                /* FILM3 8: the depth of field was made this session (g_wd_live_ok): its rows */
    stab_names names[STAB_NF];  /* a STAB_LIST field's names; a STAB_DYN field's current list */
    uint8_t lock[STAB_NDEFS];   /* VPVT 2: each row's lock word (STAB_LK_*), 0 none */
    bool lock_keep;             /* !STAB_LOCK_ONE: a locked row keeps its values (the fallback) */
};

/* ---- the VI-Patch page (VPVT 1.1, 3.1, 3.2): what each row sets. Strings only (no menu header): stab.inc's glue reads
 * it, tests/stab_test.cpp checks every slot against vipatch_rows.h's VP_ROWS and every family against VP_FAMILIES ---- */
enum
{
    STAB_VB_LOCK,     /* none: always locked, its lock word */
    STAB_VB_ENTRY,    /* A: the entry vp-<slot>: Off / On */
    STAB_VB_FAMILY,   /* A: a family (slot: its id): 0 none, value k its member mem[k - 1] */
    STAB_VB_WSTORY,   /* B: g_ival[IT_WSTORY], as a press of the ViceFX row */
    STAB_VB_BLUR,     /* B: g_ival[IT_BLUR]: On = BLUR_ON (patch-noblur-off) */
    STAB_VB_DARK,     /* B: menu.inc g_gpx.dark: On = patch-nodarkedges-off */
    STAB_VB_AIMVIG,   /* B: g_gpx.aimvig: On = patch-novignette-off (F1: the aim and speed vignette) */
    STAB_VB_FLARE,    /* B: g_gpx.flare_off: Off = patch-nolensflare-off */
    STAB_VB_UNTESTED, /* the ViceFX page's Untested entries (vp-untested): Hide / Show */
    STAB_VB_MIRROR,   /* all39e (owner 12-20, PC parity): the ViceTuner row whose field is in `lock`, the same value */
    STAB_VB_ROOM      /* the code room: always locked, its reading (STAB_LK_FITS ..) */
};
#define STAB_VB_MEM 3
struct stab_vp_bind
{
    int field, how;
    const char *slot;             /* ENTRY: its slot; FAMILY: the family's id */
    const char *mem[STAB_VB_MEM]; /* FAMILY: value k's member slot, k = 1 .. */
    int lock;                     /* LOCK: its lock word */
    const char *const *names;     /* the values, by the stored index (a LOCK row: none) */
    int n;
};
/* index 0 = Off for every Off / On row (the PC writes some "On / Off": one word <-> index map for all) */
static const char *const STAB_VW_OFFON[2] = {"Off", "On"};
static const char *const STAB_VW_GYRO[2] = {"Off", "While L2 is held"}; /* "Always" is not in VI-Patch for PS5 */
static const char *const STAB_VW_DISM[4] = {"The game's", "25 %", "50 %", "100 %"};
static const char *const STAB_VW_UW[3] = {"Off", "21:9", "32:9"};
static const char *const STAB_VW_CHAR[3] = {"Off", "Mandy", "Vicky"};
static const char *const STAB_VW_UNTESTED[2] = {"Hide", "Show"};
/* by field, from STAB_F_VFP on */
static const stab_vp_bind STAB_VP_BINDS[] = {
    {STAB_F_VFP, STAB_VB_ENTRY, "firstperson", {}, 0, STAB_VW_OFFON, 2},
    /* an always-locked row has its lock word as its one name, so it is listed in the fallback too (owner 12-20: every
     * row the PC has, shown) */
    {STAB_F_VFPFOV, STAB_VB_LOCK, nullptr, {}, STAB_LK_NOTVP, &STAB_LOCK_NAMES[STAB_LK_NOTVP], 1},
    {STAB_F_VFREECAM, STAB_VB_ENTRY, "freecam", {}, 0, STAB_VW_OFFON, 2},
    {STAB_F_VSHAKE, STAB_VB_ENTRY, "nocamerashake", {}, 0, STAB_VW_OFFON, 2},
    {STAB_F_VGYRO, STAB_VB_ENTRY, "gyroaim", {}, 0, STAB_VW_GYRO, 2},
    {STAB_F_VGYROX, STAB_VB_LOCK, nullptr, {}, STAB_LK_NOTVP, &STAB_LOCK_NAMES[STAB_LK_NOTVP], 1},
    {STAB_F_VGYROY, STAB_VB_LOCK, nullptr, {}, STAB_LK_NOTVP, &STAB_LOCK_NAMES[STAB_LK_NOTVP], 1},
    {STAB_F_VDISM, STAB_VB_FAMILY, "dism", {"dism-25", "dism-50", "dism-100"}, 0, STAB_VW_DISM, 4},
    {STAB_F_VBLAST, STAB_VB_ENTRY, "blastdism", {}, 0, STAB_VW_OFFON, 2},
    {STAB_F_VGORE, STAB_VB_ENTRY, "goredeadbodies", {}, 0, STAB_VW_OFFON, 2},
    {STAB_F_VCRIME, STAB_VB_ENTRY, "nocriminalprofile", {}, 0, STAB_VW_OFFON, 2},
    {STAB_F_VWEATHER, STAB_VB_WSTORY, nullptr, {}, 0, STAB_VW_OFFON, 2},
    {STAB_F_VDARK, STAB_VB_DARK, nullptr, {}, 0, STAB_VW_OFFON, 2},
    {STAB_F_VVIG, STAB_VB_MIRROR, nullptr, {}, STAB_F_TVIG, nullptr, 0}, /* all39e: ViceTuner's Vignette (gvig) */
    {STAB_F_VAIMVIG, STAB_VB_AIMVIG, nullptr, {}, 0, STAB_VW_OFFON, 2},
    {STAB_F_VBLUR, STAB_VB_BLUR, nullptr, {}, 0, STAB_VW_OFFON, 2},
    {STAB_F_VFLARE, STAB_VB_FLARE, nullptr, {}, 0, STAB_VW_OFFON, 2},
    {STAB_F_VNOBLOOM, STAB_VB_ENTRY, "nobloom", {}, 0, STAB_VW_OFFON, 2},
    {STAB_F_VGBLOOM, STAB_VB_MIRROR, nullptr, {}, STAB_F_TGBLOOM, nullptr, 0}, /* all39e: Timecycle bloom (gbloom) */
    {STAB_F_VUW, STAB_VB_FAMILY, "uw", {"uw-219", "uw-329"}, 0, STAB_VW_UW, 3},
    {STAB_F_VNOCLOTH, STAB_VB_ENTRY, "noclothing", {}, 0, STAB_VW_OFFON, 2},
    {STAB_F_VCHAR, STAB_VB_FAMILY, "char", {"char-mandy", "char-vicky"}, 0, STAB_VW_CHAR, 3},
    {STAB_F_VUNCENS, STAB_VB_ENTRY, "uncensored", {}, 0, STAB_VW_OFFON, 2},
    {STAB_F_VUNTESTED, STAB_VB_UNTESTED, nullptr, {}, 0, STAB_VW_UNTESTED, 2},
    /* the fallback (STAB_LOCK_ONE 0) shows the reading as a value: the three words, the lock words' own */
    {STAB_F_VROOM, STAB_VB_ROOM, nullptr, {}, 0, &STAB_LOCK_NAMES[STAB_LK_FITS], 3},
};
#define STAB_NVPB ((int)(sizeof(STAB_VP_BINDS) / sizeof(STAB_VP_BINDS[0])))
static_assert(STAB_NVPB == STAB_F_VROOM - STAB_F_VFP + 1, "one binding a VI-Patch page field");
static inline const stab_vp_bind *stab_vp_bind_of(int field)
{
    const int k = field - STAB_F_VFP;
    return k >= 0 && k < STAB_NVPB && STAB_VP_BINDS[k].field == field ? &STAB_VP_BINDS[k] : nullptr;
}
/* the VI-Patch page's value names into env (stab.inc's stab_build_now, the host test) */
static inline void stab_vp_names(stab_env &e)
{
    for (int k = 0; k < STAB_NVPB; k++)
        e.names[STAB_VP_BINDS[k].field] = {STAB_VP_BINDS[k].names, STAB_VP_BINDS[k].n};
}
/* what the page's locks need, as the sources stand (stab.inc, under mpad_lock) */
struct stab_vp_state
{
    bool found;           /* g_vp.found: the list names VI-Patch's file */
    int room;             /* md_vp_room with the picks now: -1 fits, >= 0 no room, -2 not known */
    bool refused;         /* a pick was refused for room (R9) since the last one taken (g_vp.refused) */
    int owned[STAB_NVPB]; /* an A row: its entries the menu owns (a family: its members in the file) */
    int reach[STAB_NVPB]; /* ... of them a pick can reach (not greyed untested; a picked one always) */
};
/* an A row's lock, the first that holds (3.1): no file; no entry the menu owns (missing, blocked, built in); none a pick
 * can reach (untested, while Untested entries is Hide) */
static inline int stab_vp_lock(bool found, int owned, int reach)
{
    return !found ? STAB_LK_NOFILE : owned <= 0 ? STAB_LK_NOTFILE : reach <= 0 ? STAB_LK_UNTESTED : STAB_LK_NONE;
}
/* Code room's reading: a refused pick or picks with no room, not known (no #pieces), fits */
static inline int stab_vp_room_lock(int room, bool refused)
{
    return refused || room >= 0 ? STAB_LK_NOROOM : room == -2 ? STAB_LK_UNKNOWN : STAB_LK_FITS;
}
/* the page's locks into lock[] (its rows only; B rows and Untested entries never locked) */
static inline void stab_vp_locks(const stab_vp_state &s, uint8_t lock[])
{
    for (int i = 0; i < STAB_NDEFS; i++)
    {
        const stab_vp_bind *b = stab_vp_bind_of(STAB_DEFS[i].field);
        if (!b)
            continue;
        const int k = (int)(b - STAB_VP_BINDS);
        const int lk = b->how == STAB_VB_LOCK                                  ? b->lock
                       : b->how == STAB_VB_ROOM                                ? stab_vp_room_lock(s.room, s.refused)
                       : b->how == STAB_VB_ENTRY || b->how == STAB_VB_FAMILY ? stab_vp_lock(s.found, s.owned[k], s.reach[k])
                                                                               : (int)STAB_LK_NONE;
        lock[i] = (uint8_t)lk;
    }
}

/* ---- the ViceTuner page (VPVT 1.2, 3.3; FABLE-VPVT-PCALIGN-1219 1): lk_words.h's sixteen, State, Look and the PC's
 * three not on PS5, bound to menu_lk.inc's g_lk by stab.inc. State is a reading (always locked: its word); the three
 * are always locked; the look's site refused (LK_ST_BYTES) locks every row ---- */
/* menu_lk.h's LK_ST_* in its order (stab.inc static_asserts it; tests/lookfx_test.cpp checks it with lk_state) */
enum
{
    STAB_VT_ST_READY,
    STAB_VT_ST_NEXT,
    STAB_VT_ST_BYTES,
    STAB_VT_ST_NOTICK,
    STAB_VT_ST_STOCK,
    STAB_VT_NST
};
static const uint8_t STAB_VT_STATE_WORDS[STAB_VT_NST] = {STAB_LK_LIVE, STAB_LK_RESTART, STAB_LK_VERSION, STAB_LK_WAITING,
                                                         STAB_LK_STOCK};
/* State's word. No tick at this launch (NEXT / STOCK): which one as the rows are now, so a pick shows it at once
 * (lk_poll's lk_state says the same half a second later) */
static inline int stab_vt_state_word(int st, bool stock)
{
    if (st == STAB_VT_ST_NEXT || st == STAB_VT_ST_STOCK)
        st = stock ? STAB_VT_ST_STOCK : STAB_VT_ST_NEXT;
    return st >= 0 && st < STAB_VT_NST ? (int)STAB_VT_STATE_WORDS[st] : (int)STAB_LK_STOCK;
}
/* the fallback shows State's reading as a value (its four words; not on this version: Off, the about says why) */
#define STAB_VT_NSTATE (STAB_LK_STOCK - STAB_LK_LIVE + 1)
static inline int stab_vt_state_idx(int word)
{
    return word >= STAB_LK_LIVE && word <= STAB_LK_STOCK ? word - STAB_LK_LIVE : STAB_LK_STOCK - STAB_LK_LIVE;
}
/* the page's value words into env (stab.inc's stab_build_now, the host test); the three not on PS5 have none */
static inline void stab_vt_names(stab_env &e)
{
    lkw_build();
    e.names[STAB_F_TSTATE] = {&STAB_LOCK_NAMES[STAB_LK_LIVE], STAB_VT_NSTATE};
    e.names[STAB_F_TLOOK] = {g_lkw_look, VT_PRESET_COUNT};
    for (int f = STAB_F_TEXP; f < STAB_NF; f++)
        if (lkw_of(f) >= 0)
            e.names[f] = {&g_lkw_s[lkw_first(lkw_of(f))], lkw_n(lkw_of(f))};
    for (int k = 0; k < STAB_NVPB; k++) /* all39e: the VI-Patch page's mirrors take their ViceTuner row's words */
        if (STAB_VP_BINDS[k].how == STAB_VB_MIRROR)
            e.names[STAB_VP_BINDS[k].field] = e.names[STAB_VP_BINDS[k].lock];
}
/* all39e: the STAB_DEFS row of a field (-1: none) */
static inline int stab_row_of_field(int field)
{
    for (int i = 0; i < STAB_NDEFS; i++)
        if (STAB_DEFS[i].field == field)
            return i;
    return -1;
}
/* a row of the page with no grid but State and Look: the PC's three with no number on PS5 (FABLE-VPVT-PCALIGN-1219 6) */
static constexpr bool stab_vt_novar(int field)
{
    return field >= STAB_F_TEXP && field < STAB_NF && lkw_of(field) < 0 && field != STAB_F_TSTATE &&
           field != STAB_F_TLOOK;
}
/* the page's locks into lock[] (its rows only): State its word; every other row "Not on this game version" with it;
 * else the three "Not on PS5 yet" and the rest open */
static inline void stab_vt_locks(int word, uint8_t lock[])
{
    for (int i = 0; i < STAB_NDEFS; i++)
        if (STAB_DEFS[i].page == STAB_PG_VT)
            lock[i] = (uint8_t)(STAB_DEFS[i].field == STAB_F_TSTATE   ? word
                                : word == STAB_LK_VERSION           ? (int)STAB_LK_VERSION
                                : stab_vt_novar(STAB_DEFS[i].field) ? (int)STAB_LK_NOVAR
                                                                    : (int)STAB_LK_NONE);
    for (int k = 0; k < STAB_NVPB; k++) /* all39e: a VI-Patch mirror is locked as its ViceTuner row is */
        if (STAB_VP_BINDS[k].how == STAB_VB_MIRROR)
        {
            const int i = stab_row_of_field(STAB_VP_BINDS[k].field), t = stab_row_of_field(STAB_VP_BINDS[k].lock);
            if (i >= 0 && t >= 0)
                lock[i] = lock[t];
        }
}

/* ---- the attribute object the game asks (its table's slot 1 is the getter) ---- */
struct stab_attr
{
    const void *const *vt;
    uint32_t page[2], title[2], about[2], section[2], control[2];
    uint32_t min, max, step;
};
/* the game's attribute ids, read from its data at each call (globals set at its init; 0: not set, never matches) */
struct stab_ids
{
    uint32_t page, title, about, section, control, no_default, min, max, step;
};
static inline const uint32_t *stab_attr_get(const stab_attr *a, uint32_t id, const stab_ids &k)
{
    if (id == 0)
        return nullptr;
    if (id == k.page)
        return a->page;
    if (id == k.title)
        return a->title;
    if (id == k.about)
        return a->about;
    if (id == k.section)
        return a->section;
    if (id == k.control)
        return a->control;
    if (id == k.no_default) /* its data is not read: that it is there says the row has no default */
        return a->page;
    /* a range: a list's always (VPVT 2: a locked row's min == max), else only a real one (a switch answers none) */
    const bool range = a->control[0] == 2 || a->max > a->min;
    if (range && id == k.min)
        return &a->min;
    if (range && id == k.max)
        return &a->max;
    if (range && id == k.step)
        return &a->step;
    return nullptr;
}

/* ---- the labels: append-only; label i's string never changes once given ---- */
struct stab_labels
{
    const char *s[STAB_LAB_MAX];
    uint32_t n;
    char pool[STAB_TEXT_POOL];
    uint32_t pool_n;
};
static inline int stab_label(stab_labels &L, const char *s)
{
    if (L.n >= STAB_LAB_MAX)
        return -1;
    L.s[L.n] = s;
    return (int)L.n++;
}
static inline uint32_t stab_hash(uint32_t lab)
{
    return STAB_LABELS + lab;
}

/* ---- a row and the pages ---- */
struct stab_row
{
    stab_attr attr;          /* its address is the game's for good (a member's data[0]) */
    volatile uint32_t value; /* the game reads and writes it through the member */
    uint32_t applied;        /* the value we last put there or took from there */
    uint32_t first, count;   /* its value labels (lists) */
    int name_lab, about_lab;
    bool listed;
    uint8_t tab;             /* all39d: the tab it is shown on (page * STAB_PARTS + part) */
    uint8_t lock;            /* VPVT 2: its lock word (STAB_LK_*), 0 none: it gives no pick */
    bool one;                /* ... shown as a one-value list, the lock word (STAB_LOCK_ONE) */
    uint32_t lock_w;         /* ... that value's word (its label's hash) */
    uint64_t *member;        /* the module's copy of the template, made once (stab.inc) */
};
struct stab_dyn
{
    uint64_t sig;   /* the list last written */
    int gens;       /* blocks written this launch */
    uint32_t first; /* the current block's first label */
    int n;          /* its names */
    bool stale;     /* the list changed after the last block: kept as it was */
};
struct stab_pages
{
    stab_labels L;
    bool fixed;                         /* the fixed labels are in */
    int tab_lab[STAB_NTABS], sec_lab[STAB_NSEC]; /* all39d: by tab (page * STAB_PARTS + part) */
    int tab_alt_lab;                    /* STAB_TAB_VP_ALT */
    int lock_lab[STAB_LK_N], lock_about_lab[STAB_LK_N]; /* VPVT 2: the lock words; the fallback's abouts (reasons) */
    bool lock_keep;                     /* the last build's stab_env.lock_keep */
    uint32_t list_first[STAB_NF];       /* a STAB_LIST field's first value label */
    int list_n[STAB_NF];
    stab_dyn dyn[STAB_NF];
    stab_row row[STAB_NDEFS];           /* by the table's index, never moved */
    int nrows[STAB_NPAGES], nsec[STAB_NPAGES];
    int tab_rows[STAB_NTABS], tab_sec[STAB_NTABS]; /* all39d: what each tab holds (the pool guard's sums are a tab's) */
    int builds;
};
static inline uint64_t stab_list_sig(const stab_names &l)
{
    uint64_t h = 1469598103934665603ull ^ (uint64_t)(uint32_t)l.n;
    for (int i = 0; i < l.n; i++)
    {
        for (const char *p = l.s[i] ? l.s[i] : ""; *p; p++)
            h = (h ^ (uint8_t)*p) * 1099511628211ull;
        h = (h ^ 0xFFu) * 1099511628211ull;
    }
    return h;
}
/* a dynamic list's block of labels: a new one only when the list differs; false when it could not be written */
static inline bool stab_dyn_write(stab_pages &P, int field, const stab_names &l)
{
    stab_dyn &d = P.dyn[field];
    const uint64_t sig = stab_list_sig(l);
    if (d.gens > 0 && sig == d.sig)
        return true;
    const uint32_t span = stab_dyn_span(field);
    if (l.n <= 0 || (uint32_t)l.n > span)
    {
        d.stale = d.gens > 0;
        return false;
    }
    size_t need = 0;
    for (int i = 0; i < l.n; i++)
        need += strnlen(l.s[i] ? l.s[i] : "", STAB_NAME_LEN - 1) + 1;
    if (d.gens >= STAB_GENS || P.L.n + span > STAB_LAB_MAX || P.L.pool_n + need > STAB_TEXT_POOL)
    {
        d.stale = true;
        return false;
    }
    const uint32_t first = P.L.n;
    for (int i = 0; i < l.n; i++)
    {
        const size_t k = strnlen(l.s[i] ? l.s[i] : "", STAB_NAME_LEN - 1);
        char *t = P.L.pool + P.L.pool_n;
        memcpy(t, l.s[i] ? l.s[i] : "", k);
        t[k] = 0;
        P.L.pool_n += (uint32_t)k + 1;
        P.L.s[first + (uint32_t)i] = t;
    }
    for (uint32_t i = (uint32_t)l.n; i < span; i++)
        P.L.s[first + i] = "";
    P.L.n = first + span;
    d.sig = sig, d.gens++, d.first = first, d.n = l.n, d.stale = false;
    return true;
}
/* a row that works only with films, as the ViceFX menu's (FILM3: by field, now that film rows have caps too): all but
 * the lens's and the lighting's */
static inline bool stab_needs_film(int field)
{
    return field < STAB_F_VFP && /* VPVT: the VI-Patch and ViceTuner pages' rows, films or not */
           field != STAB_F_LENS && field != STAB_F_LENSALL && field != STAB_F_ANA && field != STAB_F_AMT &&
           field != STAB_F_LIGHT && field != STAB_F_FOV && !(field >= STAB_F_DOF && field <= STAB_F_DQUAL) &&
           !(field >= STAB_F_CA && field <= STAB_F_DISTORT) && /* LENSFX: films or not */
           !(field >= STAB_F_CGPRESET && field <= STAB_F_CGREACH) && /* car gloss: films or not */
           field != STAB_F_SOFT && /* softlens: films or not */
           field != STAB_F_LVIEW && /* lensview #17: films or not */
           field != STAB_F_EV; /* O17: films or not */
}
/* a locked row shown as its one value (VPVT 2): a list's, not the fallback's */
static inline bool stab_lock_one(const stab_def &d, int lock, bool keep)
{
    return lock > STAB_LK_NONE && lock < STAB_LK_N && !keep && d.kind != STAB_SWITCH;
}
static inline bool stab_row_wanted(const stab_def &d, const stab_env &e, int lock = 0)
{
    if (d.cap && (e.caps & d.cap) != d.cap)
        return false;
    /* a list with no names (the lens's before they are wired); a locked one shows its lock word instead (VPVT 4) */
    if (d.kind != STAB_SWITCH && e.names[d.field].n <= 0 && !stab_lock_one(d, lock, e.lock_keep))
        return false;
    if (d.field == STAB_F_LIGHT)
        return e.light;
    if (d.field >= STAB_F_DOF && d.field <= STAB_F_DQUAL && !e.dof_ok) /* FILM3 8: not made this session */
        return false;
    /* the film's rows (and the streak's) need films.json (G1: the effects' rooms come with it), not a film ON */
    if (stab_needs_film(d.field) && e.nfilm <= 0)
        return false;
    return true;
}
/* a row's lock (VPVT 2) into it and its attributes: a list locked shows one value, the lock word (min == max == its
 * label); the fallback (P.lock_keep) keeps the values and, for a reason, says it in the about; a switch keeps both (a
 * pick is still refused) */
static inline void stab_row_lock(stab_pages &P, int i, int lock)
{
    const stab_def &d = STAB_DEFS[i];
    stab_row &r = P.row[i];
    stab_attr &a = r.attr;
    r.lock = (uint8_t)(lock > STAB_LK_NONE && lock < STAB_LK_N ? lock : STAB_LK_NONE);
    r.one = stab_lock_one(d, r.lock, P.lock_keep) && P.lock_lab[r.lock] >= 0;
    r.lock_w = r.one ? stab_hash((uint32_t)P.lock_lab[r.lock]) : 0u;
    const int about = P.lock_keep && stab_lock_reason(r.lock) && P.lock_about_lab[r.lock] >= 0 ? P.lock_about_lab[r.lock]
                                                                                              : r.about_lab;
    a.about[0] = stab_hash((uint32_t)about), a.about[1] = 0;
    if (d.kind == STAB_SWITCH)
        a.control[0] = 0, a.control[1] = 0, a.min = 0, a.max = 0, a.step = 1;
    else if (r.one)
        a.control[0] = 2, a.control[1] = STAB_SET, a.min = r.lock_w, a.max = r.lock_w, a.step = 1;
    else
    {
        a.control[0] = 2, a.control[1] = STAB_SET;
        a.min = stab_hash(r.first), a.max = stab_hash(r.first + (r.count ? r.count - 1 : 0)), a.step = 1;
    }
}
/* (re)build the pages from env: the fixed labels once, a dynamic list's block when it changed, every row's attributes.
 * The rows' values are not touched (stab_sync puts them). Returns false when a label could not be given (the pages
 * stay as they were built last). vt = the attribute objects' table. */
static inline bool stab_build(stab_pages &P, const stab_env &e, const void *const *vt)
{
    if (!P.fixed)
    {
        for (int p = 0; p < STAB_NPAGES; p++)
            P.tab_lab[p * STAB_PARTS] = stab_label(P.L, STAB_TAB_NAMES[p]),
            P.tab_lab[p * STAB_PARTS + 1] = stab_label(P.L, STAB_TAB_NAMES2[p]);
        for (int s = 0; s < STAB_NSEC; s++)
            P.sec_lab[s] = stab_label(P.L, STAB_SEC_NAMES[s]);
        for (int i = 0; i < STAB_NDEFS; i++)
        {
            P.row[i].name_lab = stab_label(P.L, STAB_DEFS[i].name);
            P.row[i].about_lab = stab_label(P.L, STAB_DEFS[i].about);
        }
        for (int i = 0; i < STAB_NDEFS; i++)
        {
            const int f = STAB_DEFS[i].field;
            if (STAB_DEFS[i].kind != STAB_LIST || P.list_n[f] > 0)
                continue;
            P.list_first[f] = P.L.n;
            for (int k = 0; k < e.names[f].n; k++)
                if (stab_label(P.L, e.names[f].s[k]) < 0)
                    return false;
            P.list_n[f] = e.names[f].n;
        }
        /* VPVT: after the lists, so every label before them keeps its index */
        P.tab_alt_lab = stab_label(P.L, STAB_TAB_VP_ALT);
        P.lock_lab[0] = P.lock_about_lab[0] = -1;
        for (int k = 1; k < STAB_LK_N; k++)
            P.lock_lab[k] = stab_label(P.L, STAB_LOCK_NAMES[k]);
        for (int k = 1; k < STAB_LK_N; k++)
            P.lock_about_lab[k] = stab_lock_reason(k) ? stab_label(P.L, k == STAB_LK_NOFILE && e.nofile_about ? e.nofile_about : STAB_LOCK_ABOUTS[k]) : -1;
        if (P.L.n >= STAB_LAB_MAX)
            return false;
        P.fixed = true;
    }
    P.lock_keep = e.lock_keep;
    for (int p = 0; p < STAB_NPAGES; p++)
        P.nrows[p] = 0, P.nsec[p] = 0;
    bool sec_used[STAB_NPAGES][STAB_NSEC] = {};
    for (int i = 0; i < STAB_NDEFS; i++)
    {
        const stab_def &d = STAB_DEFS[i];
        stab_row &r = P.row[i];
        bool ok = stab_row_wanted(d, e, e.lock[i]);
        if (ok && d.kind == STAB_DYN)
        {
            (void)stab_dyn_write(P, d.field, e.names[d.field]);
            ok = P.dyn[d.field].gens > 0;
            r.first = P.dyn[d.field].first, r.count = (uint32_t)P.dyn[d.field].n;
        }
        else if (d.kind == STAB_LIST)
        {
            r.first = P.list_first[d.field], r.count = (uint32_t)P.list_n[d.field];
            ok = ok && (r.count > 0 || stab_lock_one(d, e.lock[i], e.lock_keep));
        }
        else
            r.first = 0, r.count = 2;
        r.listed = ok && r.name_lab >= 0 && r.about_lab >= 0;
        stab_attr &a = r.attr;
        a.vt = vt;
        a.page[0] = STAB_PAGE + (uint32_t)(d.page * STAB_PARTS), a.page[1] = 0; /* all39d: its tab's, set below */
        a.title[0] = stab_hash((uint32_t)r.name_lab), a.title[1] = 0;
        a.section[0] = stab_hash((uint32_t)P.sec_lab[d.section]), a.section[1] = 100u - d.section;
        stab_row_lock(P, i, e.lock[i]); /* the about, the control and the range */
        r.tab = (uint8_t)(d.page * STAB_PARTS);
        if (r.listed)
        {
            P.nrows[d.page]++;
            if (!sec_used[d.page][d.section])
                sec_used[d.page][d.section] = true, P.nsec[d.page]++;
        }
    }
    /* all39d: the tabs. A page that fits one tab is one; else its listed rows in table order, the first half (rounded up)
     * on its first tab and the rest on its second; a section cut in two is shown on both, so each counts it */
    for (int t = 0; t < STAB_NTABS; t++)
        P.tab_rows[t] = 0, P.tab_sec[t] = 0;
    bool tab_sec_used[STAB_NTABS][STAB_NSEC] = {};
    int seen[STAB_NPAGES] = {};
    for (int i = 0; i < STAB_NDEFS; i++)
    {
        const stab_def &d = STAB_DEFS[i];
        stab_row &r = P.row[i];
        if (!r.listed)
            continue;
        const int n = P.nrows[d.page], first = n > STAB_TAB_ROWS ? (n + 1) / 2 : n;
        const int t = d.page * STAB_PARTS + (seen[d.page]++ < first ? 0 : 1);
        r.tab = (uint8_t)t;
        r.attr.page[0] = STAB_PAGE + (uint32_t)t;
        P.tab_rows[t]++;
        if (!tab_sec_used[t][d.section])
            tab_sec_used[t][d.section] = true, P.tab_sec[t]++;
    }
    P.builds++;
    return true;
}
/* the locks now (VPVT 2, stab.inc's stab_relock while a page of ours is collected): into the listed rows and their
 * attributes, nothing else (no label, no list, no row listed or dropped). A row listed only for its lock (no names)
 * keeps it. Returns the rows whose lock changed */
static inline int stab_apply_locks(stab_pages &P, const uint8_t lock[STAB_NDEFS])
{
    int n = 0;
    for (int i = 0; i < STAB_NDEFS; i++)
    {
        stab_row &r = P.row[i];
        const int lk = lock[i] < STAB_LK_N ? (int)lock[i] : (int)STAB_LK_NONE;
        if (!r.listed || lk == r.lock)
            continue;
        if (STAB_DEFS[i].kind != STAB_SWITCH && r.count == 0 && !stab_lock_one(STAB_DEFS[i], lk, P.lock_keep))
            continue; /* nothing to show unlocked */
        stab_row_lock(P, i, lk);
        n++;
    }
    return n;
}
/* the tab's descriptor: page, tab, title, pane. alt: ours went in at the second site (stab_shared.tab_site 1), VI-Patch's
 * own tab beside it - the VI-Patch page is "VI-Patch (ViceFX)" */
static inline void stab_desc(const stab_pages &P, int p, uint32_t out[4], bool alt = false)
{
    /* all39d: p is a tab (page * STAB_PARTS + part); the alt title is the VI-Patch page's first tab's */
    const int t = alt && p == STAB_PG_VP * STAB_PARTS && P.tab_alt_lab >= 0 ? P.tab_alt_lab : P.tab_lab[p];
    out[0] = STAB_PAGE + (uint32_t)p, out[1] = STAB_TAB + (uint32_t)p, out[2] = stab_hash((uint32_t)t), out[3] = STAB_PANE;
}

/* ---- the picks (a plain copy of the menu's; stab.inc maps it to and from g_wf) ---- */
struct stab_vals
{
    int v[STAB_NF];
};
/* the ViceTuner page's value rows from a look's values (menu_lk.h lk_vals; any struct with its fields): each its grid's
 * index, the nearest word (lk_words.h lkw_index: "The game's" only at the game's own exactly) */
template <class V> static inline void stab_vt_from(const V &g, stab_vals &v)
{
    for (int f = STAB_F_TEXP; f < STAB_NF; f++)
        if (lkw_of(f) >= 0)
            v.v[f] = lkw_index(lkw_of(f), *lkw_field(g, lkw_of(f)));
}
/* ... and back (FABLE-VPVT-PCALIGN-1219 2): only a row whose index a pick moved from old writes its step's value, so
 * a value off the tab's grid (a finer step on the ViceFX page) stays as it is while the tab only shows it. True when
 * one was written */
template <class V> static inline bool stab_vt_to(const stab_vals &v, const stab_vals &old, V &g)
{
    bool any = false;
    for (int f = STAB_F_TEXP; f < STAB_NF; f++)
        if (lkw_of(f) >= 0 && v.v[f] != old.v[f])
            *lkw_field(g, lkw_of(f)) = lkw_value(lkw_of(f), v.v[f]), any = true;
    return any;
}
/* how many values a row's field has now */
static inline int stab_field_n(const stab_pages &P, const stab_row &r, int i)
{
    (void)P;
    return STAB_DEFS[i].kind == STAB_SWITCH ? 2 : r.one ? 1 : (int)r.count;
}
/* a word -> an index; -1 not valid. A row shown as its lock word takes that word only (VPVT 2) */
static inline int stab_decode(const stab_row &r, int i, uint32_t w)
{
    if (STAB_DEFS[i].kind == STAB_SWITCH)
        return (w & 0xFFu) ? 1 : 0;
    if (r.one)
        return w == r.lock_w ? 0 : -1;
    const uint32_t k = w - STAB_LABELS - r.first;
    return w >= STAB_LABELS + r.first && k < r.count ? (int)k : -1;
}
static inline uint32_t stab_encode(const stab_row &r, int i, int idx)
{
    if (STAB_DEFS[i].kind == STAB_SWITCH)
        return idx ? 1u : 0u;
    if (r.one) /* whatever the pick: the lock word */
        return r.lock_w;
    if (r.count == 0)
        return 0;
    const uint32_t k = idx < 0 ? 0u : (uint32_t)idx >= r.count ? r.count - 1 : (uint32_t)idx;
    return STAB_LABELS + r.first + k;
}
/* the word as compared: a switch's low byte only (the game writes one byte) */
static inline uint32_t stab_word(int i, uint32_t w)
{
    return STAB_DEFS[i].kind == STAB_SWITCH ? (w & 0xFFu) : w;
}

/* ---- the sync rule (THIET-KE 5.2): step 1 the game's words -> the picks, step 2 the picks -> the words ---- */
struct stab_sync_out
{
    int taken;     /* game picks applied */
    int refused;   /* game words that could not be taken (put back by step 2) */
    int refreshed; /* words put from the picks */
    int light;     /* the Lighting row's pick when the game changed it, else -1 */
    int last_row, last_from, last_to; /* the last game pick (for the log), -1 none */
};
/* refusing a pick: no films, a row that cannot switch */
struct stab_hold
{
    bool light_ok; /* the lighting can switch (not BLOCKED / OFF) */
};
/* 2. picks -> game: a word the game did not write since step 1 gets the pick; one it wrote is kept (the next sync takes
 * it). seen: the words step 1 read; nullptr: a second pass after the picks went to their sources (VPVT 3: a pick a
 * source refused shows its true value in the same sync) - each word read now, only one still as last put or taken */
static inline void stab_refresh_rows(stab_pages &P, const stab_vals &v, const uint32_t *seen, stab_sync_out &o)
{
    for (int i = 0; i < STAB_NDEFS; i++)
    {
        stab_row &r = P.row[i];
        if (!r.listed)
            continue;
        uint32_t expect = seen ? seen[i] : __atomic_load_n(&r.value, __ATOMIC_ACQUIRE);
        if (!seen && stab_word(i, expect) != stab_word(i, r.applied))
            continue; /* the game wrote it since: the next sync's */
        const uint32_t want = stab_encode(r, i, v.v[STAB_DEFS[i].field]);
        if (stab_word(i, want) == stab_word(i, expect))
        {
            if (stab_word(i, expect) == stab_word(i, r.applied))
                r.applied = expect;
            continue;
        }
        if (__atomic_compare_exchange_n(&r.value, &expect, want, false, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE))
            r.applied = want, o.refreshed++;
    }
}
static inline void stab_sync_rows(stab_pages &P, stab_vals &v, const stab_hold &h, stab_sync_out &o)
{
    o.taken = o.refused = o.refreshed = 0, o.light = -1, o.last_row = o.last_from = o.last_to = -1;
    uint32_t seen[STAB_NDEFS];
    /* 1. game -> picks */
    for (int i = 0; i < STAB_NDEFS; i++)
    {
        stab_row &r = P.row[i];
        seen[i] = __atomic_load_n(&r.value, __ATOMIC_ACQUIRE);
        if (!r.listed)
            continue;
        const uint32_t cur = stab_word(i, seen[i]);
        if (cur == stab_word(i, r.applied))
            continue;
        const int f = STAB_DEFS[i].field;
        const int idx = r.lock ? -1 : stab_decode(r, i, cur); /* VPVT 2: a locked row never gives a pick */
        if (idx < 0 || (f == STAB_F_LIGHT && !h.light_ok))
        {
            o.refused++; /* step 2 puts the true value back */
            continue;
        }
        const int from = v.v[f];
        if (f == STAB_F_LIGHT)
            o.light = idx;
        v.v[f] = idx;
        if (f == STAB_F_FILM) /* a film picked runs: as Left / Right on the ViceFX menu's Film row */
            v.v[STAB_F_ON] = 1;
        r.applied = seen[i];
        o.taken++, o.last_row = i, o.last_from = from, o.last_to = idx;
    }
    stab_refresh_rows(P, v, seen, o); /* 2. picks -> game (a locked row: its lock word, or the fallback's true value) */
}
/* the words of a page's rows put from the picks, without taking anything from the game (its page was just opened) */
static inline int stab_put_all(stab_pages &P, const stab_vals &v)
{
    int n = 0;
    for (int i = 0; i < STAB_NDEFS; i++)
        if (P.row[i].listed)
        {
            const uint32_t w = stab_encode(P.row[i], i, v.v[STAB_DEFS[i].field]);
            __atomic_store_n(&P.row[i].value, w, __ATOMIC_RELEASE);
            P.row[i].applied = w, n++;
        }
    return n;
}

/* ---- the tab object (the RE's block): after the game's ctor, these fields ---- */
static inline void stab_tab_fill(uint8_t *o, uint64_t vt, uint64_t vt10, const uint32_t desc[4], bool selected)
{
    memset(o + 0x18, 0, 8);
    memset(o + 0x20, 0, 4);
    o[0x24] = 0;
    memcpy(o + 0x00, &vt, 8);
    memcpy(o + 0x10, &vt10, 8);
    memcpy(o + 0x28, desc, 16);
    o[0x38] = selected ? 1 : 0;
}

/* ---- the pool guard (THIET-KE 6) ---- */
static inline bool stab_pool_sane(uint64_t pool, uint32_t cap, uint32_t taken)
{
    return pool != 0 && cap != 0 && taken <= cap;
}
static inline uint32_t stab_page_need(int rows, int sections, uint32_t per_row)
{
    return (uint32_t)rows * per_row + (uint32_t)sections + STAB_POOL_MARGIN;
}
static inline bool stab_page_fits(uint32_t cap, uint32_t taken, int rows, int sections, uint32_t per_row)
{
    return taken <= cap && cap - taken >= stab_page_need(rows, sections, per_row);
}
static inline bool stab_row_fits(uint32_t cap, uint32_t taken, uint32_t per_row)
{
    return taken <= cap && cap - taken >= per_row + STAB_POOL_MARGIN;
}
/* the places a row took, measured over one collect of ours: ceil((t1 - t0 - sections) / rows), at least 2. all39d: no
 * "+ 1" - the game's own page measures 4 exactly, the "+ 1" made it 5 after our first page and every tab of 13 rows
 * after it was refused; STAB_POOL_MARGIN and the per-row check on the live count stay the safety */
static inline uint32_t stab_per_row(uint32_t t0, uint32_t t1, int rows, int sections, uint32_t was)
{
    if (rows <= 0 || t1 < t0)
        return was;
    const uint32_t used = t1 - t0, s = (uint32_t)(sections > 0 ? sections : 0);
    const uint32_t k = used > s ? used - s : 0u;
    const uint32_t m = (k + (uint32_t)rows - 1u) / (uint32_t)rows;
    return m < 2u ? 2u : m;
}
