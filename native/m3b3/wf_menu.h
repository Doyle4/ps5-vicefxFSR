/* wf_menu.h - the WINDYFILM page (WindyFilm step 4; the lighting handoff's windyfilm/WINDYFILM-PS5.md): its rows,
 * values and texts, the films of /data/viceFx/ps5-fg-film/films.json in the owner's three groups, the presses and the moves.
 * Square opens it from any page of the open menu (LOOK & WORLD, Tuning, the main page and Game patches are full);
 * Circle goes back where Square was pressed. Default OFF. The Film row: Cross OFF / ON - ON is the film picked before,
 * kept while OFF and across launches (owner 12-16: "off cái, bật on lại vào 59 luôn chứ"); Left / Right the films.
 * No console code: menu_draw.h includes it (md_page_items), tests/menu_test.cpp drives every state. menu.inc reads
 * films.json and the picks on the worker, applies the presses on the pad thread (memory only) and writes the picks to
 * /data/viceFx/ps5-fg-film-id | -str | -ei (number files; the id negative while OFF: the film kept) on the worker; the FSR4 block takes them live through g_wf_live_*
 * (fsr4/fsr4_f4.inc f4_film_poll: the table is read on the worker, then swapped in between two frames). */
#pragma once
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#if __has_include("wf_film.h")
#include "wf_film.h" /* the console build: flat in /tmp (setup.sh) */
#else
#include "fsr4/wf_film.h"
#endif
#if __has_include("wx_fx.h")
#include "wx_fx.h" /* LENSFX: the rows' files and values (the console build: flat in /tmp) */
#else
#include "fsr4/wx_fx.h"
#endif
#if __has_include("wl_view.h")
#include "wl_view.h" /* lensview #17: the lens's own view, its file and words (the console build: flat in /tmp) */
#else
#include "fsr4/wl_view.h"
#endif
#include "cg_pick.h"  /* car gloss's Car preset row: the shown pick, the rows file v2 (FABLE-CARPRESET) */
#include "wf_words.h" /* PCTAB P2: the rows' value names in the PC's words; the pills below are made from them */

#define MD_WF 20 /* after the VI-Patch pages (menu_draw.h MD_PAGES) */
#define MD_WL 21 /* ADVANCED · LENS (WINDYLENS before 12-17): the lens's rows, the third page */
#define MD_WA 22 /* ADVANCED · FILM (12-17): the film's finer rows, the second page */
#define MD_WX 23 /* ADVANCED · EXTRA (LENSFX, THIET-KE-LENSFX-1217.md 8.1): the PC's Extra effects, the fourth page */
#define MD_WC 24 /* ADVANCED · CARS (O7 / O9, notes-2 FABLE-CGROWS-DESIGN.md): car gloss, the fifth page */
/* The rows have ids (THIET-KE-WMENU2.md 5): an id never changes, its place on a page may. The film's rows keep
 * 0..WF_NROWS - 1; the streak's (step 5c, once WINDYLENS's own enum) and the lighting switch follow. A page lists its
 * rows by id (WF_PAGE_IDS) and the view maps a row's place to its id (wf_row_id) */
enum
{
    WF_R_FILM,
    WF_R_STR,
    WF_R_CON,
    WF_R_HDR,
    WF_R_EI,
    WF_R_GRAIN,  /* step 5a: the grain (the PC's film module): OFF / Fine / Normal / Strong; 5d: Even x 3, Lab */
    WF_R_GAUGE,  /* its gauge (the halation's too) */
    WF_R_HAL,    /* step 5b: the halation: OFF / Wide / Tight / Wrap / Lab (the PC's numbers) */
    WF_R_BLOOM,  /* step 5b: the bloom: OFF / Low / Normal / Strong */
    WF_NROWS,    /* the film's rows */
    WF_R_STREAK = WF_NROWS, /* step 5c: OFF / Short / Normal / Long; the flare: / UDS flare */
    WF_R_SSTR,              /* its strength */
    WF_R_SCOL,              /* its colour */
    WF_R_LIGHT,             /* WINDYLIGHTING's lighting switch (tclight.inc; menu.inc presses it) */
    WF_R_LENS,              /* lens Step A (THIET-KE-WMENU2.md 6): the short list's lenses, Cross OFF / ON */
    WF_R_LENSALL,           /* ... every lens of list.tsv */
    WF_R_ANA,               /* ... an anamorphic in front of it */
    WF_R_AMT,               /* ... how much of the lens */
    WF_R_LOOK,              /* WMENU3: ViceTuner's Look (menu_lk.inc; menu.inc presses it), FSR4 builds */
    WF_R_DOF,               /* Step B (THIET-KE-DOF-B-1217.md 8), with WF_CAP_DOF: Depth of field OFF / CINEMATICS (#21 D3) /
                             * WHOLE GAME */
    WF_R_DSCALE,            /* ... Amount of blur */
    WF_R_DSTOP,             /* ... Aperture */
    WF_R_DFOCUS,            /* ... Focus: AUTO, THE CHARACTER, a distance */
    WF_R_DBOOST,            /* ... Bokeh boost */
    WF_R_DBOOSTAT,          /* ... Boost threshold */
    WF_R_HALSTR,            /* FILM3 (THIET-KE-FILM3-1217.md 2), with WF_CAP_HALSTR: the halation's strength */
    WF_R_INPUT,             /* FILM3 (THIET-KE-FILM3-1217.md 1), with WF_CAP_INPUT: the film's colour input */
    WF_R_MIST,              /* FILM3 (THIET-KE-FILM3-1217.md 3), with WF_CAP_MIST: the mist filter */
    WF_R_XCA,               /* LENSFX (THIET-KE-LENSFX-1217.md 8.1), with WF_CAP_GEO: Chromatic aberration */
    WF_R_XVIG,              /* ... with WF_CAP_VIG: Lens vignette */
    WF_R_XNATVIG,           /* ... with WF_CAP_VIG: Natural vignetting */
    WF_R_XRADIAL,           /* ... with WF_CAP_GEO: Radial blur */
    WF_R_XDISTORT,          /* ... with WF_CAP_GEO: Barrel distortion */
    WF_R_CGPRESET,          /* car gloss (FABLE-CARPRESET, with WF_CAP_CARS): Car preset - what is in effect (cg_pick_of) */
    WF_R_CGMODE,            /* car gloss (O7, with WF_CAP_CARS): Glossy cars - the worker's mode, asked (wfc_mode_ask) */
    WF_R_CGAMT,             /* ... (O9) Gloss amount: "As the mode" or a number of one's own, as the PC's Knob::CarGloss* */
    WF_R_CGSMOOTH,          /* ... Reflection sharpness */
    WF_R_CGFRES,            /* ... Reflection strength (Fresnel) */
    WF_R_CGMETAL,           /* ... Metallic */
    WF_R_CGREACH,           /* ... Reach (where the gloss starts; the mode's span kept) */
    WF_R_XSOFT,             /* softlens (THIET-KE-SOFTLENS-1218.md 6.1), with WF_CAP_SOFT: Lens softness */
    WF_R_LVIEW,             /* lensview (#17, THIET-KE-LENSVIEW-1218.md 8.5), with WF_CAP_LENS: The lens's own view */
    WF_R_DQUAL,             /* dofhalf (FABLE-DOFHALF-DESIGN.md 4), with WF_CAP_DOF: DOF quality AUTO / QUARTER / HALF (PS5 only) */
    WF_R_GRAINHL,           /* grainhl (12-18), with WF_CAP_GRAINHL: Even grain in highlights */
    WF_R_EV,                /* O17 (THIET-KE-EV-1218.md), with WF_CAP_EV: Exposure (EV), the live exposure */
    WF_NIDS
};
/* Capability bits (THIET-KE-WMENU2.md 5.3): a row is built only once its effect is on the PS5. The step whose effect
 * lands sets its bit in WF_CAPS here, one line (wl_lens.h comes after this file: too late to define it there); the
 * host test walks the combinations through g_wf_caps. The lens's files are read and written only with WF_CAP_LENS */
#define WF_CAP_LENS 0x01u   /* Step A: Lens, Anamorphic (WINDYLIGHTING), All lenses, Lens amount (ADVANCED · LENS) */
#define WF_CAP_DOF 0x02u    /* Step B: depth of field */
#define WF_CAP_STUDIO 0x04u /* Step C: the photo studio */
#define WF_CAP_INPUT 0x08u  /* the film's colour input */
#define WF_CAP_HALSTR 0x10u /* the halation's strength */
#define WF_CAP_MIST 0x20u   /* the mist filter */
#define WF_CAP_VIG 0x40u    /* LENSFX: the two vignettes (ADVANCED · EXTRA) */
#define WF_CAP_GEO 0x80u    /* LENSFX: chromatic aberration, barrel distortion, radial blur (ADVANCED · EXTRA) */
#define WF_CAP_SOFT 0x1000u /* softlens: lens softness (ADVANCED · EXTRA); all38b: 0x200 is the cars' */
/* #37: the lens picture card beside the pictured rows (wlp_menu.h; THIET-KE-PCTAB-1217 4.2). Its pack is PRIVATE, so
 * the card is in a build only where setup.sh stages wlp_menu.h - never a public cut (TESTER=1), whose WF_CAPS leaves
 * the cap out and whose menu.inc compiles none of it */
#define WF_CAP_LENSPIC 0x100u
/* car gloss's page (cargloss.inc: route C, a private branch - CG_HAVE 1 where it is compiled, defined before this file) */
#define WF_CAP_CARS 0x200u
#ifndef CG_HAVE
#define CG_HAVE 0
#endif
#define WF_CAP_EV 0x400u /* O17: the live exposure, Exposure (EV) (ADVANCED · EXTRA) */
#define WF_CAP_GRAINHL 0x800u /* grainhl: Even grain in highlights (ADVANCED · FILM); all38b: 0x200 is the cars' */
#if __has_include("wlp_menu.h")
#define WF_HAVE_LENSPIC 1
#else
#define WF_HAVE_LENSPIC 0
#endif
#ifndef WF_CAPS
/* lens Step A passed on the console 12-17 (lensa2, 74e76b1); DOF Step B 12-17 (dofb9-11: no drop, THE CHARACTER and the
 * camera's near plane read live, with lens 43 too). LENSFX's rows 12-17: host-tested, not on the console yet */
#define WF_CAPS                                                                                                        \
    (WF_CAP_LENS | WF_CAP_DOF | WF_CAP_HALSTR | WF_CAP_INPUT | WF_CAP_MIST | WF_CAP_VIG | WF_CAP_GEO | WF_CAP_EV |     \
     WF_CAP_GRAINHL | WF_CAP_SOFT | (WF_HAVE_LENSPIC ? WF_CAP_LENSPIC : 0u) | (CG_HAVE ? WF_CAP_CARS : 0u))
#endif
static uint32_t g_wf_caps = WF_CAPS;
/* Step A's verdict on its own file (fsr4/fsr4_f4.inc f4_lens_poll): -1 not looked yet, 0 no lens can be used (the data
 * file missing or refused: the lens rows grey), 1 yes */
static volatile int g_wl_live_ok = -1;
/* lensview (#17, THIET-KE-LENSVIEW-1218.md 8.2): the lens in use's own view, wl_view.h wlv_pack (its lens and tangent),
 * 0 none - written by fsr4/fsr4_f4.inc f4_lens_poll, read by the menu's worker */
[[maybe_unused]] static volatile uint32_t g_wl_live_view = 0u;
/* FILM3 3's verdict (fsr4/fsr4_f4.inc f4_film_poll): -1 not looked yet, 0 the Neutral input was asked and this film has no
 * usable .n33 (the .f33 runs), 1 the Neutral table is in */
static volatile int g_wf_live_input_ok = -1;
/* Step B's verdicts (fsr4/fsr4_f4.inc sets them): the depth of field made this session (-1 not looked yet, 0 not made:
 * its rows grey, 1 made), and THE CHARACTER's source is for this game build (-1 not looked yet, 0 no: AUTO, 1 yes) */
static volatile int g_wd_live_ok = -1;
static volatile int g_wd_subj_ok = -1;
/* dofhalf (fsr4/fsr4_f4.inc sets it): 1 the last block's depth of field at Half, 0 Quarter, -1 Half asked but refused for
 * memory (the DOF quality row's help says so) */
static volatile int g_wd_half_now = 0;
/* WMENU3 (THIET-KE-WMENU3-LOOK.md 3.2): a Look holds the film - the published id is 0, the pick, its file and every other
 * row kept; the Film row greyed LOOK ON. Set under the pad lock (menu_lk.inc lk_hold_sync) */
static volatile int g_wf_hold = 0;
#define WF_FILM_HELD "LOOK ON"
/* WINDYLIGHTING's Look row as menu_lk.inc hands it over (lk_hold_sync): the item and its value */
static md_item g_wf_look_item = {};
static int g_wf_look_val = 0;
/* Strength (owner 12-16: "thêm cả option 30-50-70-85-100") and Contrast, the film's share of its own contrast (12-16:
 * "chỉnh contrast bớt chứ HDR sẵn đã contrast quá rồi ... cho game nó HDR hơn": 50 % by default; 0 % the film's colour
 * on the game's own HDR light) */
/* PCTAB P2: a row's pill names are its PC words (wf_words.h WFW_*) in capitals, WF_PILL_TABLE; the counts below are
 * checked against them */
#define WF_NSTR 5
static const int WF_STR_PCT[WF_NSTR] = {30, 50, 70, 85, 100};
WF_PILL_TABLE(WF_STR_NAMES, WFW_STR);
#define WF_STR_DEF 4
#define WF_NCON 5
static const int WF_CON_PCT[WF_NCON] = {0, 25, 50, 75, 100};
WF_PILL_TABLE(WF_CON_NAMES, WFW_CON);
#define WF_CON_DEF 2 /* 50 %: the PC's default (owner 12-17: the PC at 50 / 85 looks best, now that k is right) */
#define WF_CON_PCT_DEF 50
/* HDR contrast, the whole picture's (owner 12-16: "HDR contrast quá rồi muốn game HDR hơn giảm bớt contrast xuống ở
 * HDR ấy"): lutfix 12-20 a gain (Y / 0.18)^(h - 1), Y held in 0.02 .. 0.18 (it was Y^h about white); 100 % (off) by
 * default, as the PC's f0cfd878 */
#define WF_NHDR 5
static const int WF_HDR_PCT[WF_NHDR] = {70, 80, 85, 90, 100};
WF_PILL_TABLE(WF_HDR_NAMES, WFW_HDR);
#define WF_HDR_DEF 4 /* 100 % (off): the PC's default since f0cfd878 (12-20; 85 from 12-17 to then) */
#define WF_HDR_PCT_DEF 100
/* the index of the value nearest pct */
static inline int wf_nearest(const int *v, int n, int pct)
{
    int best = 0;
    for (int i = 1; i < n; i++)
        if ((pct > v[i] ? pct - v[i] : v[i] - pct) < (pct > v[best] ? pct - v[best] : v[best] - pct))
            best = i;
    return best;
}
/* step 5a, the grain (owner 12-16: "tự làm tiếp windyfilm grain ... giống hệt .3"): the PC's rows. OFF by default until
 * its GPU time is measured on the console (PROMPT-27: a step over 0.5 ms stays OFF) */
#define WF_NGRAIN 8 /* step 5d (owner 12-17): + the PC's Even Fine / Normal / Strong and Lab, its Knob::Grain 4..7 */
WF_PILL_TABLE(WF_GRAIN_NAMES, WFW_GRAIN); /* PCTAB P3: the PC's comma, "EVEN, FINE" (was "EVEN FINE") */
#define WF_NGSTOCK 4 /* the film's stock (wf_film.h wf_film_stock; no row since 12-16): for the logs */
static const char *const WF_GSTOCK_NAMES[WF_NGSTOCK] = {"NEG 400", "800T", "SLIDE 50", "B&W 400"};
#define WF_NGAUGE 4
WF_PILL_TABLE(WF_GAUGE_NAMES, WFW_GAUGE); /* 8 MM .. 65 MM */
#define WF_GAUGE_DEF 2
/* step 5b, halation and bloom (the PC's HALMODE 1, fsr4/wf_hal.h): OFF by default until measured on the console */
/* the row's pick is its value in the PC's numbers (THIET-KE-LENSFX-1217.md 7.3): its file, the live value and wf_hword's
 * first argument. 5e: LAB, film-lab's; WRAP: the PC's Halation 3 */
#define WF_NHAL 5
WF_PILL_TABLE(WF_HAL_NAMES, WFW_HAL); /* OFF WIDE TIGHT WRAP LAB */
#define WF_NBLOOM 5
WF_PILL_TABLE(WF_BLOOM_NAMES, WFW_BLOOM); /* OFF LOW NORMAL STRONG LAB */
/* FILM3 (THIET-KE-FILM3-1217.md 2): the halation's strength, the PC's row (film.rs Knob::HalationStrength): the file holds
 * it x 100 (fsr4/wf_hal.h WF_HSTR_PCT is the effect's table, the same) */
#define WFX_HSTR_FILE "/data/viceFx/ps5-fg-film-halstr" /* 25 .. 300, default 100 */
#define WFX_NHSTR 7
static const int WFX_HSTR_PCT[WFX_NHSTR] = {25, 50, 75, 100, 150, 200, 300};
WF_PILL_TABLE(WFX_HSTR_NAMES, WFW_HSTR);
#define WFX_HSTR_DEF 3
/* FILM3 (THIET-KE-FILM3-1217.md 1): the film's colour input, the PC's row (film.rs Knob::Input): 0 sRGB, 1 Neutral (the
 * film's .n33 table, films 1 .. 49 only; fsr4/fsr4_f4.inc f4_film_poll loads it) */
#define WFX_INPUT_FILE "/data/viceFx/ps5-fg-film-input" /* 0 / 1, default 0 */
#define WFX_NINPUT 2
WF_PILL_TABLE(WFX_INPUT_NAMES, WFW_INPUT); /* SRGB, NEUTRAL (the PC's sRGB, Neutral) */
/* FILM3 (THIET-KE-FILM3-1217.md 3): the mist filter, the PC's row (film.rs Knob::Mist): 0 OFF, 1..4 White 1/8 .. 1,
 * 5..8 Black 1/8 .. 1 (fsr4/wf_hal.h WF_NMIST, WF_MIST_K; fsr4/fsr4_f4.inc f4_film_poll) */
#define WFX_MIST_FILE "/data/viceFx/ps5-fg-film-mist" /* 0 .. 8, default 0 */
#define WFX_GHL_FILE "/data/viceFx/ps5-fg-film-grainhl" /* film_grain_highlights: 0 Kept .. 4 100 % (wf_grain.h WF_NGHL), default 0 */
#define WFX_NGHL 5 /* = wf_grain.h WF_NGHL (fsr4_f4.inc checks) */
WF_PILL_TABLE(WFX_GHL_NAMES, WFW_GRAINHL);
#define WFX_NMIST 9
WF_PILL_TABLE(WFX_MIST_NAMES, WFW_MIST); /* PCTAB P4: the PC's "WHITE 1/8" (was "WHITE 1:8"; the pill face has '/' since P1) */
/* step 5c, the anamorphic streak (film.rs Streak, StreakStrength, StreakColour; fsr4/wf_hal.h), OFF by default until
 * measured on the console; the flare (THIET-KE-FLARE-1217.md 3): the PC's fifth value "Lens flare, UDS style", file 4 */
#define WL_NSTREAK 5
#define WL_STREAK_FLARE 4
/* PCTAB P7: the tab says the PC's "Lens flare, UDS style"; the pill keeps "UDS FLARE" (the design's way out): "LENS FLARE,
 * UDS STYLE" is 450 px, within WF_PILL_MAX, but the row's label becomes "Anamorphic streak" (P15), 464 px in the regular
 * face, and md_render keeps a label that long whole only beside a pill of at most ~206 px (UDS FLARE 204; menu_test
 * wf_check_page's label check) */
WF_PILL_TABLE_BUT(WL_STREAK_NAMES, WFW_STREAK, WL_STREAK_FLARE, "UDS FLARE");
#define WL_NSSTR 6
WF_PILL_TABLE(WL_SSTR_NAMES, WFW_SSTR); /* wf_hal.h WF_SSTR_PCT */
#define WL_SSTR_DEF 2
#define WL_NSCOL 3
WF_PILL_TABLE(WL_SCOL_NAMES, WFW_SCOL); /* PCTAB P6: the PC's "THE LIGHT'S" (was "OWN"; ASCII ', the PC's own sign) */
/* lens Step A's rows (the PC's lens_anamorphic, lens_glass_amount): the files hold the PC's value x 100 / in % */
#define WFL_NANA 5
static const int WFL_ANA_X100[WFL_NANA] = {100, 133, 150, 180, 200};
WF_PILL_TABLE(WFL_ANA_NAMES, WFW_ANA); /* OFF 1.33X 1.5X 1.8X 2X */
#define WFL_NAMT 6
static const int WFL_AMT_PCT[WFL_NAMT] = {25, 50, 75, 100, 150, 200};
WF_PILL_TABLE(WFL_AMT_NAMES, WFW_AMT);
#define WFL_AMT_DEF 3 /* 100 %: as measured */
/* Step B, the depth of field's rows (THIET-KE-DOF-B-1217.md 8; the PC's lens_dof, lens_scale, lens_stop, lens_focus,
 * lens_boost, lens_boost_at): the files hold the PC's value x 100, the Focus row centimetres (0 AUTO, -1 THE CHARACTER).
 * The FSR4 block reads the same files (fsr4_f4.inc f4_dof_poll) until the menu publishes */
#define WFD_DOF_FILE "/data/viceFx/ps5-fg-lens-dof"         /* 0 OFF, 1 CINEMATICS ONLY, 2 WHOLE GAME: the row's index */
#define WFD_SCALE_FILE "/data/viceFx/ps5-fg-lens-scale"     /* 50 .. 600 */
#define WFD_STOP_FILE "/data/viceFx/ps5-fg-lens-stop"       /* 0 as the lens, 95 .. 1600 */
#define WFD_FOCUS_FILE "/data/viceFx/ps5-fg-lens-focus"     /* 0 AUTO, -1 THE CHARACTER, centimetres 100 .. 5000 */
#define WFD_BOOST_FILE "/data/viceFx/ps5-fg-lens-boost"     /* 0, 100 .. 600 */
#define WFD_BOOSTAT_FILE "/data/viceFx/ps5-fg-lens-boostat" /* 10 .. 200 */
#define WFD_NDOF 3     /* #21 D3 (THIET-KE-PCTAB-1217.md 3.4): the PC's three, the index the file's value */
#define WFD_DOF_CINE 1 /* the file's value for Cinematics only (fsr4/wd_cine.h's test, fsr4_f4.inc) */
#define WFD_DOF_ON 2   /* the file's value for WHOLE GAME */
/* the pill of Cinematics only is CINEMATICS (the way out of P7): "CINEMATICS ONLY" is 337 px, over the pill's 329, and
 * md_render keeps "Depth of field" whole only beside a pill of at most ~326 px (menu_test wf_check_page) */
WF_PILL_TABLE_BUT(WFD_DOF_NAMES, WFW_DOF, WFD_DOF_CINE, "CINEMATICS"); /* OFF, CINEMATICS, WHOLE GAME */
/* lensview (#17): The lens's own view, its file's value the index (wl_view.h WLV_FILE); CINEMATICS as the depth of field's */
WF_PILL_TABLE_BUT(WLV_NAMES, WFW_LVIEW, 1, "CINEMATICS"); /* OFF, CINEMATICS, WHOLE GAME */
static_assert(WF_NW(WFW_LVIEW) == WLV_N, "The lens's own view: the PC's three");
#define WFD_NSCALE 8
static const int WFD_SCALE_X100[WFD_NSCALE] = {50, 100, 150, 200, 250, 300, 400, 600};
WF_PILL_TABLE(WFD_SCALE_NAMES, WFW_SCALE);
#define WFD_SCALE_DEF 1
#define WFD_NSTOP 10
static const int WFD_STOP_X100[WFD_NSTOP] = {0, 95, 140, 200, 280, 400, 560, 800, 1100, 1600};
WF_PILL_TABLE(WFD_STOP_NAMES, WFW_STOP); /* PCTAB P5: the PC's "F/0.95" (was "F0.95"; the pill face has '/' since P1) */
#define WFD_STOP_DEF 0 /* AS THE LENS: the PC's default (settings_tab_rows.rs lens_dof_fstop's first; PC-PARITY-1217) */
#define WFD_NFOCUS 11
static const int WFD_FOCUS_CM[WFD_NFOCUS] = {0, -1, 100, 150, 200, 300, 500, 800, 1200, 2000, 5000};
WF_PILL_TABLE(WFD_FOCUS_NAMES, WFW_FOCUS); /* AUTO, THE CHARACTER, 1 M .. 50 M */
#define WFD_FOCUS_CHAR 1 /* THE CHARACTER's index */
#define WFD_NBOOST 6
static const int WFD_BOOST_X100[WFD_NBOOST] = {0, 100, 200, 300, 400, 600};
WF_PILL_TABLE(WFD_BOOST_NAMES, WFW_BOOST);
#define WFD_NBOOSTAT 5
static const int WFD_BOOSTAT_X100[WFD_NBOOSTAT] = {10, 30, 50, 100, 200};
WF_PILL_TABLE(WFD_BOOSTAT_NAMES, WFW_BOOSTAT);
#define WFD_BOOSTAT_DEF 1
/* dofhalf: DOF quality, the file's value the index (0 AUTO: HALF on a PS5 Pro, else QUARTER; 1 QUARTER, the default; 2
 * HALF). Absent: QUARTER */
#define WFD_QUAL_FILE "/data/viceFx/ps5-fg-lens-dofq"
#define WFD_NQUAL 3
#define WFD_QUAL_DEF 1
WF_PILL_TABLE(WFD_QUAL_NAMES, WFW_DQUAL);
/* LENSFX's rows (THIET-KE-LENSFX-1217.md 2-6; the PC's settings_tab_rows.rs Extra effects): the files hold the value x 100
 * (wx_fx.h WX_FILE_*; absent = OFF), all OFF by default (owner: OFF until the console measures) */
#define WFX_NCA 5
static const int WFX_CA_X100[WFX_NCA] = {0, 25, 50, 100, 200};
WF_PILL_TABLE(WFX_CA_NAMES, WFW_CA);
#define WFX_NVIG 5
static const int WFX_VIG_X100[WFX_NVIG] = {0, 25, 30, 35, 45};
WF_PILL_TABLE(WFX_VIG_NAMES, WFW_VIG);
#define WFX_NNATVIG 3
static const int WFX_NATVIG_X100[WFX_NNATVIG] = {0, 50, 100};
WF_PILL_TABLE(WFX_NATVIG_NAMES, WFW_NATVIG);
#define WFX_NRADIAL 4
static const int WFX_RADIAL_X100[WFX_NRADIAL] = {0, 10, 25, 50};
WF_PILL_TABLE(WFX_RADIAL_NAMES, WFW_RADIAL);
#define WFX_NDISTORT 4
static const int WFX_DISTORT_X100[WFX_NDISTORT] = {0, 3, 6, 10};
WF_PILL_TABLE(WFX_DISTORT_NAMES, WFW_DISTORT);
#define WFX_NSOFT 6 /* softlens: Lens softness (wx_fx.h WX_FILE_SOFT) */
static const int WFX_SOFT_X100[WFX_NSOFT] = {0, 8, 10, 12, 15, 18};
WF_PILL_TABLE(WFX_SOFT_NAMES, WFW_SOFT);
/* car gloss's rows (O7 / O9, FABLE-CGROWS-DESIGN.md 2): the PC's lists. The mode row's index is the mode 0..3; the five
 * hold thousandths (cargloss.h cg_rows_apply), index 0 "As the mode" = -1 */
#define WFC_NMODE 4   /* Glossy cars: Car preset's first four pills */
#define WFC_NPRESET 7 /* Car preset: cg_pick.h CG_PICK_*; the seventh (Params file) shown only */
WF_PILL_TABLE(WFC_PRESET_NAMES, WFW_CGPRESET);
#define WFC_NAMT 5
static const int WFC_AMT_X1000[WFC_NAMT] = {-1, 250, 500, 750, 1000};
WF_PILL_TABLE(WFC_AMT_NAMES, WFW_CGAMT);
#define WFC_NSMOOTH 6
static const int WFC_SMOOTH_X1000[WFC_NSMOOTH] = {-1, 850, 900, 940, 970, 990};
WF_PILL_TABLE(WFC_SMOOTH_NAMES, WFW_CGSMOOTH);
#define WFC_NFRES 8
static const int WFC_FRES_X1000[WFC_NFRES] = {-1, 40, 80, 120, 160, 250, 350, 500};
WF_PILL_TABLE(WFC_FRES_NAMES, WFW_CGFRES);
#define WFC_NMETAL 7
static const int WFC_METAL_X1000[WFC_NMETAL] = {-1, 0, 200, 400, 600, 800, 1000};
WF_PILL_TABLE(WFC_METAL_NAMES, WFW_CGMETAL);
#define WFC_NREACH 5
static const int WFC_REACH_X1000[WFC_NREACH] = {-1, 400, 300, 200, 100};
WF_PILL_TABLE_BUT(WFC_REACH_NAMES, WFW_CGREACH, 1, "GLOSSY ONLY"); /* "GLOSSY PARTS ONLY" is wider than the pill */
/* the five rows' file (menu.inc wf_load / wf_poll): five integers on one line (cargloss.h cg_parse_rows). The mode is
 * not kept: Off at every launch (FABLE-CGROWS-DESIGN.md D1; [GENERAL] Mode= in ps5-cargloss.ini keeps one) */
#ifndef VFX_ROOT
#define VFX_ROOT "/data/viceFx" /* the owner's ViceFX folder (cargloss.inc, notes-2 DATADIR-DESIGN-1218: the same value) */
#endif
#define WFC_ROWS_FILE VFX_ROOT "/ps5-cargloss-rows"
/* the worker's flags beside its mode (cargloss.inc CG_VF_*, the same bits: menu.inc checks) */
#define WFC_VF_KILL 0x10u
#define WFC_VF_PARAMS 0x20u
#define WFC_VF_NOSTATE 0x40u
#define WFC_VF_INI1 0x100u /* ps5-cargloss.ini gives keys for mode 1 (0x200: 2, 0x400: 3): Car preset's INI */
#define WFC_VF_INIS (WFC_VF_INI1 | 0x200u | 0x400u)
/* O17 (THIET-KE-EV-1218.md; the PC's "Exposure (EV)", settings.rs 528-552): the file (wx_fx.h WX_FILE_EV) holds
 * hundredths of a stop, absent = 0 = "0.0", the game's own. The words have no letters: the PC's are the pills as they are */
#define WFX_NEV 13
static constexpr int WFX_EV_X100[WFX_NEV] = {-200, -150, -100, -75, -50, -25, 0, 25, 50, 75, 100, 150, 200};
#define WFX_EV_DEF 6
#define WFD_PILL_NONE "UNAVAILABLE" /* every row's one pill when the depth of field was not made (the design's "NOT THIS
                                   * SESSION" is 347 px, over the pill's 329; the Look says UNAVAILABLE so too) */
/* the lens list (THIET-KE-WMENU2.md 6.1; all private, copied by the owner: never in the payload or a repo). The menu
 * reads names only, never the 1.85 MB data file */
#define WFL_LIST_FILE "/data/viceFx/ps5-fg-lens/list.tsv"   /* number TAB name TAB long name */
#define WFL_SHORT_FILE "/data/viceFx/ps5-fg-lens/short.tsv" /* look TAB how the lens's name starts (the PC's SHORT) */
#define WFL_ID_FILE "/data/viceFx/ps5-fg-lens-id"           /* 1..n ON; negative: OFF with that lens kept; 0 none */
#define WFL_ANA_FILE "/data/viceFx/ps5-fg-lens-ana"         /* 100 (none), 133, 150, 180, 200 */
#define WFL_AMT_FILE "/data/viceFx/ps5-fg-lens-amt"         /* 25 .. 200 */
#define WFL_MAX 160      /* lenses, numbered 1..WFL_MAX */
#define WFL_NAME 41      /* a name: 40 characters (wl_glass.h wlg_name's size) */
#define WFL_SHORT_MAX 24 /* the short list's looks (the PC has 17) */
#define WFL_LOOK 40
struct wfl_ent
{
    int num;
    char name[WFL_NAME];
};
struct wfl_short
{
    int at; /* the lens: its place in the list */
    char look[WFL_LOOK];
};
/* lens looks (PCTAB, the owner's addition after P15): what a lens pick sets on ADVANCED · EXTRA, the PC's LOOKS table
 * (its aberration and lens vignette; softlens: and its softness, short.tsv's 5th column). The table is private: only in
 * short.tsv's optional columns (wfl_looks_parse), never in the code */
#define WFL_LOOKS_MAX 24
struct wfl_look
{
    char start[WFL_NAME]; /* how a lens's name starts (cut to WFL_NAME - 1, as wfl_short_parse compares) */
    int ca, vig;          /* x 100, as short.tsv gives them (0.25 -> 25) */
    int soft;             /* softlens: the 5th column x 100 (0.12 -> 12); -1 none (a 4-column line, or not a number) */
};
/* list.tsv: one lens a line, LF or CRLF (a UTF-8 BOM first is passed over). The number (1..WFL_MAX, not seen before)
 * and the name (cut to WFL_NAME - 1 characters) are kept, in the file's order; any other line is skipped. Returns the
 * lenses kept, at most cap */
static inline int wfl_list_parse(const char *t, size_t len, wfl_ent *out, int cap)
{
    int n = 0;
    size_t i = len >= 3 && (unsigned char)t[0] == 0xef && (unsigned char)t[1] == 0xbb && (unsigned char)t[2] == 0xbf ? 3 : 0;
    while (i < len && n < cap)
    {
        size_t e = i;
        while (e < len && t[e] != '\n')
            e++;
        size_t end = e > i && t[e - 1] == '\r' ? e - 1 : e;
        size_t q = i;
        int num = 0;
        while (q < end && t[q] >= '0' && t[q] <= '9' && num <= WFL_MAX)
            num = num * 10 + (t[q++] - '0');
        if (q > i && q < end && t[q] == '\t' && num >= 1 && num <= WFL_MAX)
        {
            const size_t a = q + 1;
            size_t b = a;
            while (b < end && t[b] != '\t')
                b++;
            bool seen = false;
            for (int k = 0; k < n; k++)
                seen = seen || out[k].num == num;
            if (b > a && !seen)
            {
                const size_t m = b - a < (size_t)WFL_NAME - 1 ? b - a : (size_t)WFL_NAME - 1;
                out[n].num = num;
                memcpy(out[n].name, t + a, m);
                out[n].name[m] = 0;
                n++;
            }
        }
        i = e + 1;
    }
    return n;
}
/* short.tsv: "look TAB how the lens's name starts" a line; the look goes to the FIRST lens of the list whose name starts
 * so (the PC's rule). A line with no match, an empty field or a lens already in the short list is dropped */
static inline int wfl_short_parse(const char *t, size_t len, const wfl_ent *l, int nl, wfl_short *out, int cap)
{
    int n = 0;
    size_t i = len >= 3 && (unsigned char)t[0] == 0xef && (unsigned char)t[1] == 0xbb && (unsigned char)t[2] == 0xbf ? 3 : 0;
    while (i < len && n < cap)
    {
        size_t e = i;
        while (e < len && t[e] != '\n')
            e++;
        const size_t end = e > i && t[e - 1] == '\r' ? e - 1 : e;
        size_t tab = i;
        while (tab < end && t[tab] != '\t')
            tab++;
        size_t b = tab + 1;
        while (b < end && t[b] != '\t')
            b++;
        const size_t sl = tab < end ? b - (tab + 1) : 0, cmp = sl < (size_t)WFL_NAME - 1 ? sl : (size_t)WFL_NAME - 1;
        int at = -1;
        for (int k = 0; k < nl && at < 0 && tab > i && sl > 0; k++)
            if (strlen(l[k].name) >= cmp && memcmp(l[k].name, t + tab + 1, cmp) == 0)
                at = k;
        for (int k = 0; k < n && at >= 0; k++)
            if (out[k].at == at)
                at = -1;
        if (at >= 0)
        {
            const size_t m = tab - i < (size_t)WFL_LOOK - 1 ? tab - i : (size_t)WFL_LOOK - 1;
            out[n].at = at;
            memcpy(out[n].look, t + i, m);
            out[n].look[m] = 0;
            n++;
        }
        i = e + 1;
    }
    return n;
}
/* a plain decimal ("2", "0.25", ".5", "1.0") as x 100, the third decimal rounding, later ones dropped; -1 for anything
 * else (empty, a sign, a space, a comma, a word, more than four whole digits) */
static inline int wfl_x100(const char *t, size_t n)
{
    size_t i = 0;
    int w = 0, f = 0, wd = 0, fd = 0;
    while (i < n && t[i] >= '0' && t[i] <= '9' && wd < 4)
        w = w * 10 + (t[i++] - '0'), wd++;
    if (i < n && t[i] == '.')
        for (i++; i < n && t[i] >= '0' && t[i] <= '9'; i++, fd++)
            f = fd < 3 ? f * 10 + (t[i] - '0') : f;
    if (i != n || wd + fd == 0)
        return -1;
    for (int k = fd; k < 3; k++)
        f *= 10;
    return w * 100 + (f + 5) / 10;
}
/* short.tsv's looks: "look TAB how the lens's name starts TAB aberration TAB lens vignette" a line (more columns are
 * passed over). A line without both values, with a value wfl_x100 does not take, or with no start has no look; so an
 * old two-column file has none. Every line counts, matched to a lens or not (wfl_look_of matches at the pick). Returns
 * the looks kept, in the file's order, at most cap */
static inline int wfl_looks_parse(const char *t, size_t len, wfl_look *out, int cap)
{
    int n = 0;
    size_t i = len >= 3 && (unsigned char)t[0] == 0xef && (unsigned char)t[1] == 0xbb && (unsigned char)t[2] == 0xbf ? 3 : 0;
    while (i < len && n < cap)
    {
        size_t e = i;
        while (e < len && t[e] != '\n')
            e++;
        const size_t end = e > i && t[e - 1] == '\r' ? e - 1 : e;
        size_t a[5] = {}, b[5] = {}, p = i;
        int k = 0;
        for (bool more = true; k < 5 && more; k++, p++)
        {
            a[k] = p;
            while (p < end && t[p] != '\t')
                p++;
            b[k] = p, more = p < end;
        }
        const int ca = k >= 4 ? wfl_x100(t + a[2], b[2] - a[2]) : -1, vig = k >= 4 ? wfl_x100(t + a[3], b[3] - a[3]) : -1;
        const int soft = k == 5 ? wfl_x100(t + a[4], b[4] - a[4]) : -1; /* softlens: old builds stop at 4 fields */
        if (ca >= 0 && vig >= 0 && b[1] > a[1])
        {
            const size_t m = b[1] - a[1] < (size_t)WFL_NAME - 1 ? b[1] - a[1] : (size_t)WFL_NAME - 1;
            memcpy(out[n].start, t + a[1], m);
            out[n].start[m] = 0;
            out[n].ca = ca, out[n].vig = vig, out[n].soft = soft < 0 ? -1 : soft;
            n++;
        }
        i = e + 1;
    }
    return n;
}
/* trioplan (notes-2/trioplan FABLE-TRIOPLAN-DESIGN.md 3.3): the extra lenses (the private tool's modelled ones; their
 * data extra.wld, read by the worker: wl_lens.h WL_XFILE) - two more lists in the same grammar, appended to the owner's
 * and only to them: numbers WFL_X_BASE .. WFL_MAX, never one of his */
#define WFL_XLIST_FILE "/data/viceFx/ps5-fg-lens/xlist.tsv"   /* as list.tsv */
#define WFL_XSHORT_FILE "/data/viceFx/ps5-fg-lens/xshort.tsv" /* as short.tsv; two columns: the pick sets no look */
#define WFL_X_BASE 145
static_assert(WFL_X_BASE > 112 && WFL_X_BASE <= WFL_MAX, "the owner's file has 112 lenses; 145 .. 160 the extra ones");
/* xlist.tsv into the list's tail: kept only a number >= base not in the list yet (the tail past the result zeroed, as
 * the parse had never run). Returns the list's new count */
static inline int wfl_list_more(const char *t, size_t len, wfl_ent *l, int nl, int cap, int base)
{
    if (nl < 0 || nl >= cap)
        return nl;
    const int got = wfl_list_parse(t, len, l + nl, cap - nl);
    int n = nl;
    for (int i = nl; i < nl + got; i++)
    {
        bool keep = l[i].num >= base;
        for (int k = 0; k < n && keep; k++)
            keep = l[k].num != l[i].num;
        if (keep)
            l[n++] = l[i];
    }
    if (nl + got > n)
        memset(l + n, 0, sizeof(*l) * (size_t)(nl + got - n));
    return n;
}
/* xshort.tsv into the short list's tail (wfl_short_parse over the whole list, the owner's first): kept only a look whose
 * lens is an extra one (number >= base) and not in the short list yet - no line can take or double one of the owner's */
static inline int wfl_short_more(const char *t, size_t len, const wfl_ent *l, int nl, wfl_short *s, int ns, int cap,
                                 int base)
{
    if (ns < 0 || ns >= cap)
        return ns;
    const int got = wfl_short_parse(t, len, l, nl, s + ns, cap - ns);
    int n = ns;
    for (int i = ns; i < ns + got; i++)
    {
        bool keep = s[i].at >= 0 && s[i].at < nl && l[s[i].at].num >= base;
        for (int k = 0; k < n && keep; k++)
            keep = s[k].at != s[i].at;
        if (keep)
            s[n++] = s[i];
    }
    if (ns + got > n)
        memset(s + n, 0, sizeof(*s) * (size_t)(ns + got - n));
    return n;
}
/* xshort.tsv's looks (four or five columns; the tool writes two: none) after the owner's: kept only a look no lens of
 * the owner's starts with (wfl_look_of matches by the name's start, so it could not reach one of his) */
static inline int wfl_looks_more(const char *t, size_t len, wfl_look *lk, int nlk, int cap, const wfl_ent *l, int nl,
                                 int base)
{
    if (nlk < 0 || nlk >= cap)
        return nlk;
    const int got = wfl_looks_parse(t, len, lk + nlk, cap - nlk);
    int n = nlk;
    for (int i = nlk; i < nlk + got; i++)
    {
        const size_t m = strlen(lk[i].start);
        bool keep = m > 0;
        for (int k = 0; k < nl && keep; k++)
            keep = l[k].num >= base || strlen(l[k].name) < m || memcmp(l[k].name, lk[i].start, m) != 0;
        if (keep)
            lk[n++] = lk[i];
    }
    if (nlk + got > n)
        memset(lk + n, 0, sizeof(*lk) * (size_t)(nlk + got - n));
    return n;
}
#define WF_NEI (WF_EI_MAX - WF_EI_MIN + 1)
/* shown as the PC's Film exposure (settings_tab_rows.rs film_colour_ei): thirds of a stop as EV, the same steps */
WF_PILL_TABLE(WF_EI_NAMES, WFW_EI);
/* PCTAB P2: each pill table has its row's count of values (the files' indexes do not move) */
static_assert(WF_NW(WFW_STR) == WF_NSTR && WF_NW(WFW_CON) == WF_NCON && WF_NW(WFW_HDR) == WF_NHDR &&
                  WF_NW(WFW_EI) == WF_NEI && WF_NW(WFW_INPUT) == WFX_NINPUT && WF_NW(WFW_HAL) == WF_NHAL &&
                  WF_NW(WFW_GRAIN) == WF_NGRAIN && WF_NW(WFW_MIST) == WFX_NMIST && WF_NW(WFW_GRAINHL) == WFX_NGHL && WF_NW(WFW_STOP) == WFD_NSTOP &&
                  WF_NW(WFW_SCOL) == WL_NSCOL && WF_NW(WFW_STREAK) == WL_NSTREAK &&
                  WF_NW(WFW_HSTR) == WFX_NHSTR && WF_NW(WFW_BLOOM) == WF_NBLOOM && WF_NW(WFW_GAUGE) == WF_NGAUGE &&
                  WF_NW(WFW_ANA) == WFL_NANA && WF_NW(WFW_AMT) == WFL_NAMT && WF_NW(WFW_DOF) == WFD_NDOF &&
                  WF_NW(WFW_FOCUS) == WFD_NFOCUS && WF_NW(WFW_SCALE) == WFD_NSCALE && WF_NW(WFW_BOOST) == WFD_NBOOST &&
                  WF_NW(WFW_BOOSTAT) == WFD_NBOOSTAT && WF_NW(WFW_SSTR) == WL_NSSTR && WF_NW(WFW_CA) == WFX_NCA &&
                  WF_NW(WFW_VIG) == WFX_NVIG && WF_NW(WFW_NATVIG) == WFX_NNATVIG && WF_NW(WFW_RADIAL) == WFX_NRADIAL &&
                  WF_NW(WFW_DISTORT) == WFX_NDISTORT && WF_NW(WFW_SOFT) == WFX_NSOFT && WF_NW(WFW_DQUAL) == WFD_NQUAL && WFW_NEV == WFX_NEV &&
                  WFX_EV_X100[WFX_EV_DEF] == 0 &&
                  WFX_EV_X100[0] == -WX_EV_MAX && WFX_EV_X100[WFX_NEV - 1] == WX_EV_MAX &&
                  WF_NW(WFW_CGPRESET) == WFC_NPRESET && WFC_NPRESET == CG_NPICKS && WF_NW(WFW_CGAMT) == WFC_NAMT &&
                  WF_NW(WFW_CGSMOOTH) == WFC_NSMOOTH && WF_NW(WFW_CGFRES) == WFC_NFRES &&
                  WF_NW(WFW_CGMETAL) == WFC_NMETAL && WF_NW(WFW_CGREACH) == WFC_NREACH,
              "wf_words.h: a row's words, one a value");
/* the owner's groups, by id: colour 1-38, black and white 39-49, Film LUT 50-72 (and on) */
enum
{
    WF_G_OFF,
    WF_G_COLOR,
    WF_G_BW,
    WF_G_LUT,
    WF_NG
};
static const char *const WF_G_NAMES[WF_NG] = {"OFF", "COLOR", "BLACK AND WHITE", "FILM LUT"};
static inline int wf_group(int id)
{
    return id <= 0 ? WF_G_OFF : id <= 38 ? WF_G_COLOR : id <= 49 ? WF_G_BW : WF_G_LUT;
}

/* the rows as their files hold them (menu.inc wf_load; FSR4's f4_film_poll before the menu is live), raw */
struct wf_files
{
    int ver, id, str, ei, con, hdr, grain, gauge, hal, bloom, streak, sstr, scol;
};
/* Fable 12-16 (3g): files older than WF_FILES_VER (wf_film.h) hold step 4c's defaults (contrast 50 %, HDR contrast
 * 85 %) and the all23 owner's tries: they start over once at the default rows - LUT EI 0 (the films' own +1 stop
 * stays), contrast and HDR contrast at their defaults (12-17: the PC's 50 % / 85 %; 100 % / 100 % before), grain /
 * halation / bloom / streak OFF - keeping the film and its strength.
 * Version 2 (THIET-KE-LENSFX-1217.md 7.3): the Halation file takes the PC's numbers - its 3 (LAB) becomes 4, WRAP is 3;
 * the rest is kept.
 * Files at WF_FILES_VER are taken as they are. The menu writes the rows back, then the version */
static inline wf_files wf_files_start(const wf_files &f)
{
    if (f.ver >= WF_FILES_VER)
        return f;
    wf_files n = f;
    n.ver = WF_FILES_VER;
    if (f.ver < 2)
        n.ei = 0, n.con = WF_CON_PCT_DEF, n.hdr = WF_HDR_PCT_DEF, n.gauge = WF_GAUGE_DEF, n.sstr = WL_SSTR_DEF, n.scol = 0;
    /* version 4 (hotfix 1.0.1, owner 12-20: "tắt hết mấy hiệu ứng film lúc đầu ... windy natural lighting thôi cho
     * nhẹ"): the film OFF with its pick kept (a negative id), grain / halation / bloom / streak OFF; menu.inc wf_load
     * turns the lens, mist, DOF and the lens effects OFF too, tclight.inc's tc_load the lighting to Windy Natural.
     * Version 5 (owner 12-21): only the lighting (tc_load) - a version 4 file keeps its film rows */
    if (f.ver < 4)
    {
        n.id = f.id > 0 ? -f.id : f.id;
        n.grain = 0, n.hal = 0, n.bloom = 0, n.streak = 0;
    }
    return n;
}

/* the page's state: written on the pad thread (presses) and the worker (films.json, the files), under the menu's lock */
struct wf_page
{
    int n;                 /* films read from films.json (0: none on this console - the page is greyed) */
    wf_entry e[WF_ID_MAX]; /* in films.json's order */
    int pick;              /* index in e of the film picked, kept while OFF; -1: no films */
    bool on;               /* the film runs (Cross) */
    int str;               /* index in WF_STR_PCT */
    int con;               /* index in WF_CON_PCT */
    int hdr;               /* index in WF_HDR_PCT */
    int ei;                /* WF_EI_MIN .. WF_EI_MAX */
    int back_page, back_row;
    char pill[WF_NAME_MAX + 4];
    char help[160];
    int grain = 0, gauge = WF_GAUGE_DEF;             /* step 5a: indexes in WF_GRAIN_NAMES / WF_GAUGE_NAMES (the stock
                                                      * is the film's: wf_film.h wf_film_stock) */
    int hal = 0, bloom = 0;                          /* step 5b: indexes in WF_HAL_NAMES / WF_BLOOM_NAMES */
    int streak = 0, sstr = WL_SSTR_DEF, scol = 0;    /* step 5c (WINDYLENS): WL_STREAK_NAMES / WL_SSTR_NAMES / WL_SCOL_NAMES */
    /* lens Step A (THIET-KE-WMENU2.md 6; its rows only with WF_CAP_LENS): list.tsv's lenses and short.tsv's looks (menu.inc
     * wf_load), the lens kept by its NUMBER (kept while OFF, and with no list: the file is written back as it was) */
    int nl = 0;
    wfl_ent l[WFL_MAX] = {};
    int ns = 0;
    wfl_short s[WFL_SHORT_MAX] = {};
    int nlk = 0; /* short.tsv's looks (wfl_looks_parse): what a lens pick sets */
    wfl_look lk[WFL_LOOKS_MAX] = {};
    int lnum = 0;     /* the lens kept, 0 none */
    bool lon = false; /* it runs (PCTAB P10: the Lens row holds every lens, so no "The one below" is kept) */
    int ana = 0, amt = WFL_AMT_DEF; /* indexes in WFL_ANA_X100 / WFL_AMT_PCT */
    char lpill[WFL_NAME + 8] = "", apill[WFL_NAME + 8] = ""; /* the Lens and All lenses pills */
    char lhelp[400] = "", ahelp[400] = ""; /* two lines of wfl_line (each cut to the help's width) */
    /* Step B (THIET-KE-DOF-B-1217.md 8; its rows only with WF_CAP_DOF): the Depth of field file's value, its row's index
     * (0 OFF, 1 CINEMATICS ONLY, 2 WHOLE GAME; #21 D3), and the other rows' indexes in WFD_*_NAMES */
    int dfile = 0, dscale = WFD_SCALE_DEF, dstop = WFD_STOP_DEF, dfocus = 0, dboost = 0, dboostat = WFD_BOOSTAT_DEF;
    int dqual = WFD_QUAL_DEF; /* dofhalf: DOF quality's index (the file's value) */
    /* lensview (#17, with WF_CAP_LENS): The lens's own view, WLV_FILE's value (0 OFF, 1 CINEMATICS ONLY, 2 WHOLE GAME) */
    int lview = 0;
    /* FILM3 (THIET-KE-FILM3-1217.md; each row only with its cap): the halation's strength, index in WFX_HSTR_PCT */
    int hstr = WFX_HSTR_DEF;
    int input = 0; /* the colour input: 0 sRGB, 1 Neutral */
    int mist = 0;  /* the mist filter 0 .. 8 */
    int grainhl = 0; /* Even grain in highlights 0 Kept .. 4 100 % (with WF_CAP_GRAINHL) */
    /* LENSFX (THIET-KE-LENSFX-1217.md 8.1; its rows only with WF_CAP_VIG / WF_CAP_GEO): indexes in WFX_*_X100 */
    int xca = 0, xvig = 0, xnatvig = 0, xradial = 0, xdistort = 0;
    int xsoft = 0; /* softlens: Lens softness (with WF_CAP_SOFT), index in WFX_SOFT_X100 */
    /* car gloss (O7 / O9; its rows only with WF_CAP_CARS): the mode the row shows (the worker's, cg_row_poll), the ask
     * word ((count << 2) | mode: wfc_mode_ask only), the five rows' indexes in WFC_*_X1000, the worker's WFC_VF_* flags */
    int cgmode = 0;
    uint32_t cgask = 0;
    int cgamt = 0, cgsmooth = 0, cgfres = 0, cgmetal = 0, cgreach = 0;
    int cgflags = 0;
    int cgbase = 1; /* Car preset: 1 the ini's numbers for the mode win (when it has them), 0 the menu's (the five) */
    int xev = WFX_EV_DEF; /* O17 (with WF_CAP_EV): the live exposure, index in WFX_EV_X100 */
};
/* grainhl: the Film grain row at Even (Even, fine .. Even, strong: wf_grain.h levels 4..6) - the only grains the
 * Even-in-highlights row acts on */
static inline bool wf_grain_even_on(const wf_page &g)
{
    return g.grain >= 4 && g.grain <= 6;
}
/* the halation's strength as its file holds it (x 100): out of 25 .. 300 the default, else the nearest (as the block) */
static inline void wfx_set_hstr(wf_page &g, int pct)
{
    g.hstr = pct < WFX_HSTR_PCT[0] || pct > WFX_HSTR_PCT[WFX_NHSTR - 1] ? WFX_HSTR_DEF
                                                                         : wf_nearest(WFX_HSTR_PCT, WFX_NHSTR, pct);
}
static inline int wfx_hstr_pct(const wf_page &g)
{
    return WFX_HSTR_PCT[g.hstr >= 0 && g.hstr < WFX_NHSTR ? g.hstr : WFX_HSTR_DEF];
}
/* the streak's picks as the files hold them, each kept in range */
static inline void wf_set_streak(wf_page &g, int streak, int sstr, int scol)
{
    g.streak = streak < 0 ? 0 : streak >= WL_NSTREAK ? WL_NSTREAK - 1 : streak;
    g.sstr = sstr < 0 ? 0 : sstr >= WL_NSSTR ? WL_NSSTR - 1 : sstr;
    g.scol = scol < 0 ? 0 : scol >= WL_NSCOL ? WL_NSCOL - 1 : scol;
}
/* the halation and bloom picks as the files hold them, each kept in range */
static inline void wf_set_hal(wf_page &g, int hal, int bloom)
{
    g.hal = hal < 0 ? 0 : hal >= WF_NHAL ? WF_NHAL - 1 : hal;
    g.bloom = bloom < 0 ? 0 : bloom >= WF_NBLOOM ? WF_NBLOOM - 1 : bloom;
}
/* the grain picks as the files hold them (level 0..7, gauge 0..3), each kept in range */
static inline void wf_set_grain(wf_page &g, int level, int gauge)
{
    g.grain = level < 0 ? 0 : level >= WF_NGRAIN ? WF_NGRAIN - 1 : level;
    g.gauge = gauge < 0 ? 0 : gauge >= WF_NGAUGE ? WF_NGAUGE - 1 : gauge;
}
/* the film picked (kept while OFF), 0 with no films */
static inline int wf_pick_id(const wf_page &g)
{
    return g.pick >= 0 && g.pick < g.n ? g.e[g.pick].id : 0;
}
/* the film that runs: 0 OFF */
static inline int wf_id(const wf_page &g)
{
    return g.on ? wf_pick_id(g) : 0;
}
/* what /data/viceFx/ps5-fg-film-id keeps: the film, negative while OFF (FSR4's file read takes <= 0 as OFF) */
static inline int wf_file_id(const wf_page &g)
{
    return g.on ? wf_pick_id(g) : -wf_pick_id(g);
}
/* the film ON goes to before any was picked: 59 (the owner's, PROMPT-27.txt) when in the list, else the first */
#define WF_ID_FIRST 59
/* owner 12-17: "để cái cinenatural là film 1 nhé" - the film ON goes to first (WF_ID_FIRST) leads the list and is shown as
 * film 1; every other film keeps films.json's order behind it. The id stays (the files, /data/viceFx/ps5-fg-film-id, the FSR4
 * block's table and the PC's numbering all go by it): only the place changes, and the number shown is the place */
static inline void wf_lead_first(wf_entry *e, int n)
{
    for (int i = 1; i < n; i++)
        if (e[i].id == WF_ID_FIRST)
        {
            const wf_entry w = e[i];
            memmove(e + 1, e, (size_t)i * sizeof(wf_entry));
            e[0] = w;
            return;
        }
}
/* the number a film is shown with: its place in the list, from 1 */
static inline int wf_film_num(const wf_page &g, int i)
{
    (void)g;
    return i + 1;
}
static inline int wf_default_pick(const wf_page &g)
{
    for (int i = 0; i < g.n; i++)
        if (g.e[i].id == WF_ID_FIRST)
            return i;
    return g.n > 0 ? 0 : -1;
}
/* the picks as the files hold them: id (> 0 ON, < 0 OFF with that film kept, 0 OFF), strength %, EI, contrast %,
 * HDR contrast % */
static inline void wf_set(wf_page &g, int id, int pct, int ei, int con_pct = WF_CON_PCT_DEF,
                          int hdr_pct = WF_HDR_PCT_DEF)
{
    const int want = id < 0 ? -id : id;
    g.pick = -1;
    for (int i = 0; i < g.n && want > 0; i++)
        if (g.e[i].id == want)
            g.pick = i;
    g.on = id > 0 && g.pick >= 0;
    if (g.pick < 0)
        g.pick = wf_default_pick(g);
    g.str = wf_nearest(WF_STR_PCT, WF_NSTR, pct);
    g.con = wf_nearest(WF_CON_PCT, WF_NCON, con_pct);
    g.hdr = wf_nearest(WF_HDR_PCT, WF_NHDR, hdr_pct);
    g.ei = ei < WF_EI_MIN ? WF_EI_MIN : ei > WF_EI_MAX ? WF_EI_MAX : ei;
}
/* the Film row's pill: "1 CINE NATURAL" (the place, wf_film_num) - capitals, and only what the pill's font draws
 * (anything else a space) */
static inline void wf_pill_text(const wf_page &g, char *out, size_t cap)
{
    if (!g.on || g.pick < 0 || g.pick >= g.n)
    {
        snprintf(out, cap, "%s", g.n ? "OFF" : "NO TABLES");
        return;
    }
    const wf_entry &e = g.e[g.pick];
    int o = snprintf(out, cap, "%d ", wf_film_num(g, g.pick));
    for (const char *p = e.name; *p && o > 0 && (size_t)o + 1 < cap; p++)
    {
        char c = *p;
        if (c >= 'a' && c <= 'z')
            c = (char)(c - 'a' + 'A');
        const bool ok = (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == ' ' || c == '-' || c == '.' ||
                        c == '+' || c == '&' || c == '%' || c == ':';
        out[o++] = ok ? c : ' ';
    }
    if (o > 0 && (size_t)o < cap)
        out[o] = 0;
}
/* Left / Right on the Film row: the films in films.json's order, round; from OFF, from the film kept - and ON */
static inline void wf_step_film(wf_page &g, int d)
{
    if (g.n <= 0)
        return;
    g.pick = g.pick < 0 || g.pick >= g.n ? wf_default_pick(g) : (g.pick + (d < 0 ? g.n - 1 : 1)) % g.n;
    g.on = true;
}
/* ---- the lens (lens Step A's rows) ---- */
/* the place in the list of lens number num, -1 not there */
static inline int wfl_index(const wf_page &g, int num)
{
    for (int i = 0; i < g.nl && num > 0; i++)
        if (g.l[i].num == num)
            return i;
    return -1;
}
/* the place in the short list of lens number num, -1 not there */
static inline int wfl_short_of(const wf_page &g, int num)
{
    const int at = wfl_index(g, num);
    for (int k = 0; k < g.ns && at >= 0; k++)
        if (g.s[k].at == at)
            return k;
    return -1;
}
/* the lens rows can be used: a list, and Step A has not refused its data file (it greys them with the same help) */
static inline bool wfl_ready(const wf_page &g)
{
    return g.nl > 0 && g_wl_live_ok != 0;
}
/* the lens that runs (what FSR4 takes): 0 OFF */
static inline int wfl_live(const wf_page &g)
{
    return g.lon && wfl_index(g, g.lnum) >= 0 ? g.lnum : 0;
}
/* what /data/viceFx/ps5-fg-lens-id keeps: the lens, negative while OFF */
static inline int wfl_file_id(const wf_page &g)
{
    return g.lon ? g.lnum : -g.lnum;
}
/* the Lens row's entries (PCTAB P10, THIET-KE-PCTAB-1217.md 1.3; the PC's one list): the short list's looks, then every
 * other lens of the list, in its order, by its name; with no short list every lens. Its count is the list's */
static inline bool wfl_in_short(const wf_page &g, int at)
{
    for (int k = 0; k < g.ns; k++)
        if (g.s[k].at == at)
            return true;
    return false;
}
static inline int wfl_simple_n(const wf_page &g)
{
    return g.nl;
}
/* entry i's place in the list (-1 out of range) */
static inline int wfl_simple_at(const wf_page &g, int i)
{
    if (i < 0 || i >= g.nl)
        return -1;
    if (i < g.ns)
        return g.s[i].at;
    for (int j = 0, k = i - g.ns; j < g.nl; j++)
        if (!wfl_in_short(g, j) && k-- == 0)
            return j;
    return -1;
}
/* entry i's lens number (0 out of range) */
static inline int wfl_simple_num(const wf_page &g, int i)
{
    const int at = wfl_simple_at(g, i);
    return at >= 0 ? g.l[at].num : 0;
}
/* the entry of lens number num (-1 not in the list) */
static inline int wfl_simple_of(const wf_page &g, int num)
{
    const int at = wfl_index(g, num);
    if (at < 0)
        return -1;
    const int k = wfl_short_of(g, num);
    if (k >= 0)
        return k;
    int p = g.ns;
    for (int j = 0; j < at; j++)
        p += wfl_in_short(g, j) ? 0 : 1;
    return p;
}
/* a lens's look by its name: the first of short.tsv's looks whose start it begins with; -1 none */
static inline int wfl_look_of(const wf_page &g, const char *name)
{
    const size_t nn = strlen(name);
    for (int k = 0; k < g.nlk && k < WFL_LOOKS_MAX; k++)
    {
        const size_t m = strlen(g.lk[k].start);
        if (m > 0 && nn >= m && memcmp(name, g.lk[k].start, m) == 0)
            return k;
    }
    return -1;
}
/* after a lens pick (the ViceFX rows, the tab's): when the lens that runs changed (live0: wfl_live before) to one with
 * a look, Chromatic aberration (WF_CAP_GEO), Lens vignette (WF_CAP_VIG) and - softlens, when the look has a 5th column -
 * Lens softness (WF_CAP_SOFT) go to the look's, each the nearest of its
 * row's values; a look's 0 (nearest OFF) turns its row OFF, as the PC's store::pick of 0.0. No look and the lens going
 * OFF: the three rows OFF (hotfix 1.0.1). Natural vignetting is not touched. True when a row changed */
static inline bool wfl_looks_apply(wf_page &g, int live0)
{
    const int live = wfl_live(g), at = live > 0 && live != live0 ? wfl_index(g, live) : -1;
    if (live <= 0 && live0 > 0) /* hotfix 1.0.1 (owner 12-21): the lens going OFF takes its look's rows OFF too */
    {
        const int c0 = g.xca, v0 = g.xvig, s0 = g.xsoft;
        g.xca = 0, g.xvig = 0, g.xsoft = 0;
        return g.xca != c0 || g.xvig != v0 || g.xsoft != s0;
    }
    const int k = at >= 0 ? wfl_look_of(g, g.l[at].name) : -1;
    if (k < 0)
        return false;
    const int ca = wf_nearest(WFX_CA_X100, WFX_NCA, g.lk[k].ca), vig = wf_nearest(WFX_VIG_X100, WFX_NVIG, g.lk[k].vig);
    const int c0 = g.xca, v0 = g.xvig, s0 = g.xsoft;
    if ((g_wf_caps & WF_CAP_GEO) != 0u)
        g.xca = ca;
    if ((g_wf_caps & WF_CAP_VIG) != 0u)
        g.xvig = vig;
    if ((g_wf_caps & WF_CAP_SOFT) != 0u && g.lk[k].soft >= 0)
        g.xsoft = wf_nearest(WFX_SOFT_X100, WFX_NSOFT, g.lk[k].soft);
    return g.xca != c0 || g.xvig != v0 || g.xsoft != s0;
}
/* #21 D4 (THIET-KE-PCTAB-1217.md 3.1 / 3.4, Q5: the owner's yes): after a lens pick (the ViceFX rows, the tab's), the
 * PC's rule (settings_tab.rs fitted): a lens picked where none ran (live0: wfl_live before, 0) with the depth of field
 * OFF sets it to CINEMATICS ONLY (file 1). Only where its row is there to pick: the cap, and its objects not refused
 * this session (g_wd_live_ok != 0: -1 not looked yet counts, as the rows and the tab's list). The lens going OFF, a lens
 * changed to another, a depth of field already on: nothing. True when it changed */
static inline bool wfl_dof_apply(wf_page &g, int live0)
{
    if (live0 != 0 || wfl_live(g) <= 0 || g.dfile != 0 || (g_wf_caps & WF_CAP_DOF) == 0u || g_wd_live_ok == 0)
        return false;
    g.dfile = WFD_DOF_CINE;
    return true;
}
/* the picks as the files hold them: id (> 0 ON, < 0 OFF with that lens kept), anamorphic x 100, amount %. A lens not in
 * the list is OFF (its number kept); with no list the file's sign is kept, so it is written back as it was */
static inline void wfl_set(wf_page &g, int id, int ana_x100, int amt_pct)
{
    const int num = id < 0 ? -id : id;
    g.lnum = num <= WFL_MAX ? num : 0;
    g.lon = id > 0 && g.lnum > 0 && (g.nl <= 0 || wfl_index(g, g.lnum) >= 0);
    g.ana = wf_nearest(WFL_ANA_X100, WFL_NANA, ana_x100);
    g.amt = wf_nearest(WFL_AMT_PCT, WFL_NAMT, amt_pct);
}
/* Left / Right on a lens row: its entries, round; from OFF from the lens kept - and ON (as the Film row) */
static inline void wfl_step(wf_page &g, bool all, int d)
{
    const int n = all ? g.nl : wfl_simple_n(g);
    if (n <= 0)
        return;
    int p = all ? wfl_index(g, g.lnum) : wfl_simple_of(g, g.lnum);
    p = p < 0 ? (d < 0 ? n - 1 : 0) : (p + (d < 0 ? n - 1 : 1)) % n;
    g.lnum = all ? g.l[p].num : wfl_simple_num(g, p);
    g.lon = true;
}
/* a press on a lens row: true when a pick changed. Nothing without a usable list; the film's tables are not needed
 * (handoff 3.2.6: a lens works without a film) */
static inline bool wfl_press(wf_page &g, int row, int d, bool cross)
{
    if (!wfl_ready(g) || (d == 0 && !cross))
        return false;
    const int f0 = wfl_file_id(g), a0 = g.ana, m0 = g.amt, live0 = wfl_live(g);
    if (row == WF_R_LENS || row == WF_R_LENSALL)
    {
        const bool all = row == WF_R_LENSALL;
        if (!cross)
            wfl_step(g, all, d);
        else if (g.lon)
            g.lon = false; /* OFF: the lens kept */
        else
        {
            if (wfl_index(g, g.lnum) < 0) /* none kept: the row's first */
                g.lnum = all ? g.l[0].num : wfl_simple_num(g, 0);
            g.lon = true;
        }
    }
    else if (row == WF_R_ANA || row == WF_R_AMT) /* Left / Right: one value, held at the ends; Cross: the next, round */
    {
        int &v = row == WF_R_ANA ? g.ana : g.amt;
        const int m = row == WF_R_ANA ? WFL_NANA : WFL_NAMT;
        v = cross ? (v + 1) % m : v + d < 0 ? 0 : v + d >= m ? m - 1 : v + d;
    }
    const bool look = wfl_looks_apply(g, live0); /* lens looks: the picked lens's aberration and vignette */
    const bool dof = wfl_dof_apply(g, live0);    /* #21 D4: a lens where none ran: CINEMATICS ONLY */
    return look || dof || wfl_file_id(g) != f0 || g.ana != a0 || g.amt != m0;
}
/* ---- the depth of field (Step B's rows) ---- */
static inline bool wfd_row(int id)
{
    return (id >= WF_R_DOF && id <= WF_R_DBOOSTAT) || id == WF_R_DQUAL;
}
/* a value as the effect takes it (fsr4_f4.inc f4_dof_poll: out of its range, the default): its index, the nearest of
 * the row's values (from 0 a list's first index, past it from first) */
static inline int wfd_nearest(const int *v, int n, int first, int x, int lo, int hi, int def)
{
    if (x < lo || x > hi)
        return def;
    return first + wf_nearest(v + first, n - first, x);
}
/* the picks as the files hold them (x 100; Focus centimetres, 0 AUTO, -1 THE CHARACTER) */
static inline void wfd_set(wf_page &g, int dof, int scale, int stop, int focus, int boost, int boostat)
{
    g.dfile = dof >= 0 && dof < WFD_NDOF ? dof : 0;
    g.dscale = wfd_nearest(WFD_SCALE_X100, WFD_NSCALE, 0, scale, 50, 600, WFD_SCALE_DEF);
    g.dstop = stop == 0 ? 0 : wfd_nearest(WFD_STOP_X100, WFD_NSTOP, 1, stop, 70, 1600, WFD_STOP_DEF);
    g.dfocus = focus == -1 ? WFD_FOCUS_CHAR : wfd_nearest(WFD_FOCUS_CM, WFD_NFOCUS, 2, focus, 100, 5000, 0);
    g.dboost = boost == 0 ? 0 : wfd_nearest(WFD_BOOST_X100, WFD_NBOOST, 1, boost, 100, 600, 0);
    g.dboostat = wfd_nearest(WFD_BOOSTAT_X100, WFD_NBOOSTAT, 0, boostat, 10, 200, WFD_BOOSTAT_DEF);
}
/* dofhalf: DOF quality as its file holds it (out of 0 .. 2: QUARTER) */
static inline void wfd_set_qual(wf_page &g, int q)
{
    g.dqual = q >= 0 && q < WFD_NQUAL ? q : WFD_QUAL_DEF;
}
/* the depth of field is on: CINEMATICS ONLY or WHOLE GAME (#21 D3: the other rows open, the lens card blurs, for 1 as
 * for 2 - the PC's Dof knob is on for both) */
static inline bool wfd_on(const wf_page &g)
{
    return g.dfile != 0;
}
/* a row greyed (and no press): the depth of field not made this session, all six; it OFF, the other five; Bokeh boost
 * OFF, Boost threshold */
static inline bool wfd_greyed(const wf_page &g, int row)
{
    return g_wd_live_ok == 0 || (row != WF_R_DOF && !wfd_on(g)) || (row == WF_R_DBOOSTAT && g.dboost == 0);
}
/* a press on a depth of field row: Left / Right one value, held at the ends; Cross the next, round (Depth of field: OFF,
 * CINEMATICS, WHOLE GAME - its index is the file's value) */
static inline bool wfd_press(wf_page &g, int row, int d, bool cross)
{
    if ((d == 0 && !cross) || wfd_greyed(g, row))
        return false;
    int &v = row == WF_R_DOF      ? g.dfile
             : row == WF_R_DSCALE ? g.dscale
             : row == WF_R_DSTOP  ? g.dstop
             : row == WF_R_DFOCUS ? g.dfocus
             : row == WF_R_DBOOST ? g.dboost
             : row == WF_R_DQUAL  ? g.dqual
                                  : g.dboostat;
    const int m = row == WF_R_DOF      ? WFD_NDOF
                  : row == WF_R_DSCALE ? WFD_NSCALE
                  : row == WF_R_DSTOP  ? WFD_NSTOP
                  : row == WF_R_DFOCUS ? WFD_NFOCUS
                  : row == WF_R_DBOOST ? WFD_NBOOST
                  : row == WF_R_DQUAL  ? WFD_NQUAL
                                       : WFD_NBOOSTAT;
    const int v0 = v;
    v = cross ? (v + 1) % m : v + d < 0 ? 0 : v + d >= m ? m - 1 : v + d;
    return v != v0;
}
/* ---- lensview (#17): The lens's own view ---- */
/* a press: Left / Right one value, held at the ends; Cross the next, round (the depth of field's rule). Never greyed */
static inline bool wlv_press(wf_page &g, int d, bool cross)
{
    if (d == 0 && !cross)
        return false;
    const int v0 = g.lview >= 0 && g.lview < WLV_N ? g.lview : 0;
    g.lview = cross ? (v0 + 1) % WLV_N : v0 + d < 0 ? 0 : v0 + d >= WLV_N ? WLV_N - 1 : v0 + d;
    return g.lview != v0;
}
/* ---- LENSFX's rows (ADVANCED · EXTRA) ---- */
static inline bool wfx_row(int id) /* O17's Exposure (EV) with them: the same page, presses and rules */
{
    /* car gloss's six sit between (wfc_row); softlens's Lens softness after them */
    return (id >= WF_R_XCA && id <= WF_R_XDISTORT) || id == WF_R_XSOFT || id == WF_R_EV;
}
static_assert(WF_R_XSOFT == WF_R_CGREACH + 1 && WF_R_XSOFT + 1 == WF_R_LVIEW && WF_R_LVIEW + 1 == WF_R_DQUAL &&
                  WF_R_DQUAL + 1 == WF_R_GRAINHL,
              "softlens's row after car gloss's six, then lensview's, dofhalf's DOF quality, before grainhl and O17's");
static inline uint32_t wfx_cap(int id) /* the two vignettes WF_CAP_VIG, softness WF_CAP_SOFT, the exposure WF_CAP_EV, the
                                        * rest WF_CAP_GEO */
{
    return id == WF_R_XVIG || id == WF_R_XNATVIG ? WF_CAP_VIG
           : id == WF_R_XSOFT                    ? WF_CAP_SOFT
           : id == WF_R_EV                       ? WF_CAP_EV
                                                 : WF_CAP_GEO;
}
/* a row's index and its values (n, x 100) */
static inline int &wfx_idx(wf_page &g, int row, const int **x100, int *n)
{
    switch (row)
    {
    case WF_R_XCA: *x100 = WFX_CA_X100, *n = WFX_NCA; return g.xca;
    case WF_R_XVIG: *x100 = WFX_VIG_X100, *n = WFX_NVIG; return g.xvig;
    case WF_R_XNATVIG: *x100 = WFX_NATVIG_X100, *n = WFX_NNATVIG; return g.xnatvig;
    case WF_R_XRADIAL: *x100 = WFX_RADIAL_X100, *n = WFX_NRADIAL; return g.xradial;
    case WF_R_XSOFT: *x100 = WFX_SOFT_X100, *n = WFX_NSOFT; return g.xsoft;
    case WF_R_EV: *x100 = WFX_EV_X100, *n = WFX_NEV; return g.xev;
    default: *x100 = WFX_DISTORT_X100, *n = WFX_NDISTORT; return g.xdistort;
    }
}
/* O17: the exposure as its file holds it (hundredths of a stop): the nearest of the 13, past +-2 EV the end */
static inline void wfx_set_ev(wf_page &g, int x100)
{
    g.xev = wf_nearest(WFX_EV_X100, WFX_NEV, wx_ev_clamp(x100));
}
static inline int wfx_ev_x100(const wf_page &g)
{
    return WFX_EV_X100[g.xev >= 0 && g.xev < WFX_NEV ? g.xev : WFX_EV_DEF];
}
/* the picks as the files hold them (x 100): the nearest value (past the largest the largest, as wx_clamp); below 0 OFF */
static inline void wfx_set(wf_page &g, int ca, int vig, int natvig, int radial, int distort, int soft = 0)
{
    const int in[6] = {ca, vig, natvig, radial, distort, soft};
    /* LENSFX's five in a run, then softlens's (after car gloss's six: not WF_R_XCA + 5) */
    static const int rows[6] = {WF_R_XCA, WF_R_XCA + 1, WF_R_XCA + 2, WF_R_XCA + 3, WF_R_XDISTORT, WF_R_XSOFT};
    static_assert(WF_R_XCA + 4 == WF_R_XDISTORT, "LENSFX's five rows in a run");
    for (int k = 0; k < 6; k++)
    {
        const int *x = nullptr;
        int n = 0;
        int &v = wfx_idx(g, rows[k], &x, &n);
        v = in[k] < 0 ? 0 : wf_nearest(x, n, in[k]);
    }
}
/* a row's file value (x 100) */
static inline int wfx_x100(const wf_page &g, int row)
{
    const int *x = nullptr;
    int n = 0;
    const int v = wfx_idx(const_cast<wf_page &>(g), row, &x, &n);
    return x[v >= 0 && v < n ? v : 0];
}
/* a press: Left / Right one value, held at the ends; Cross the next, round (as Anamorphic). Never greyed: they work with
 * any block after the upscaler (FSR4's last pass or the film after the game's TAA), a film or a lens not needed */
static inline bool wfx_press(wf_page &g, int row, int d, bool cross)
{
    if (d == 0 && !cross)
        return false;
    const int *x = nullptr;
    int m = 0;
    int &v = wfx_idx(g, row, &x, &m);
    const int v0 = v;
    v = cross ? (v + 1) % m : v + d < 0 ? 0 : v + d >= m ? m - 1 : v + d;
    return v != v0;
}
/* ---- car gloss's rows (ADVANCED · CARS; O7 / O9, FABLE-CGROWS-DESIGN.md 2, 3) ---- */
static inline bool wfc_row(int id)
{
    return id >= WF_R_CGPRESET && id <= WF_R_CGREACH;
}
/* one of the five's index and its values (n, thousandths) */
static inline int &wfc_idx(wf_page &g, int row, const int **x1000, int *n)
{
    switch (row)
    {
    case WF_R_CGAMT: *x1000 = WFC_AMT_X1000, *n = WFC_NAMT; return g.cgamt;
    case WF_R_CGSMOOTH: *x1000 = WFC_SMOOTH_X1000, *n = WFC_NSMOOTH; return g.cgsmooth;
    case WF_R_CGFRES: *x1000 = WFC_FRES_X1000, *n = WFC_NFRES; return g.cgfres;
    case WF_R_CGMETAL: *x1000 = WFC_METAL_X1000, *n = WFC_NMETAL; return g.cgmetal;
    default: *x1000 = WFC_REACH_X1000, *n = WFC_NREACH; return g.cgreach;
    }
}
/* the five as the rows file holds them (thousandths): below 0 "As the mode", else the nearest value */
static inline void wfc_set(wf_page &g, const int v[5])
{
    for (int k = 0; k < 5; k++)
    {
        const int *x = nullptr;
        int n = 0;
        int &i = wfc_idx(g, WF_R_CGAMT + k, &x, &n);
        i = v[k] < 0 ? 0 : 1 + wf_nearest(x + 1, n - 1, v[k]);
    }
}
/* a row's value in thousandths, -1 "As the mode" */
static inline int wfc_x1000(const wf_page &g, int row)
{
    const int *x = nullptr;
    int n = 0;
    const int v = wfc_idx(const_cast<wf_page &>(g), row, &x, &n);
    return x[v >= 0 && v < n ? v : 0];
}
/* a press on one of the five: Left / Right one value, held at the ends; Cross the next, round (as wfx_press) */
static inline bool wfc_press(wf_page &g, int row, int d, bool cross)
{
    if ((d == 0 && !cross) || row == WF_R_CGMODE || row == WF_R_CGPRESET || !wfc_row(row))
        return false;
    const int *x = nullptr;
    int m = 0;
    int &v = wfc_idx(g, row, &x, &m);
    const int v0 = v;
    v = cross ? (v + 1) % m : v + d < 0 ? 0 : v + d >= m ? m - 1 : v + d;
    if (v != v0)
        g.cgbase = 0; /* Car preset: the menu's numbers now (INI -> Custom at once) */
    return v != v0;
}
/* the mode row asks the worker (cargloss.inc: an edge, as the chord): the row shows the mode asked at once, the count
 * makes each ask a new word even for the same mode */
static inline void wfc_mode_ask(wf_page &g, int mode)
{
    g.cgmode = mode & 3;
    g.cgask = ((((g.cgask >> 2) + 1u) << 2) & ~3u) | (uint32_t)(mode & 3);
}
/* a press on the mode row (menu.inc, not wf_press: nothing to write): Left / Right one mode, held at the ends; Cross the
 * next, round. Never while greyed (the kill switch, no state) */
static inline bool wfc_mode_press(wf_page &g, int d, bool cross)
{
    if ((d == 0 && !cross) || (g.cgflags & (int)(WFC_VF_KILL | WFC_VF_NOSTATE)) != 0)
        return false;
    const int v0 = g.cgmode;
    const int v = cross ? (v0 + 1) % WFC_NMODE : v0 + d < 0 ? 0 : v0 + d >= WFC_NMODE ? WFC_NMODE - 1 : v0 + d;
    if (v == v0)
        return false;
    wfc_mode_ask(g, v);
    return true;
}
/* ---- Car preset (FABLE-CARPRESET-DESIGN.md 2, 5): derived from the mode, base, the five and the worker's flags ---- */
static inline unsigned wfc_ini_has(const wf_page &g) /* bit m: the ini gives keys for mode m (cg_pick.h) */
{
    return ((unsigned)g.cgflags >> 7) & 0xeu;
}
static inline void wfc_rows(const wf_page &g, int r[5])
{
    for (int k = 0; k < 5; k++)
        r[k] = wfc_x1000(g, WF_R_CGAMT + k);
}
static inline int wfc_pick(const wf_page &g)
{
    int r[5];
    wfc_rows(g, r);
    return cg_pick_of(g.cgmode, wfc_ini_has(g), g.cgbase != 0, r, (g.cgflags & (int)WFC_VF_PARAMS) != 0);
}
/* a pick applied (the menu's press, the tab): Off asks mode 0, rows kept; a preset asks its mode, the five back to
 * its own numbers, base menu; INI base ini (and the ini's mode); Custom base menu, rows kept. False: nothing done */
static inline bool wfc_pick_set(wf_page &g, int pick)
{
    int r[5];
    wfc_rows(g, r);
    const unsigned ih = wfc_ini_has(g);
    if ((g.cgflags & (int)(WFC_VF_KILL | WFC_VF_NOSTATE)) != 0 || wfc_pick(g) == CG_PICK_PARAMS ||
        !cg_pick_can(pick, g.cgmode, ih, r) || pick == wfc_pick(g))
        return false;
    int mode = g.cgmode;
    if (pick <= CG_PICK_MIRROR)
    {
        mode = pick;
        if (pick != CG_PICK_OFF)
        {
            g.cgamt = g.cgsmooth = g.cgfres = g.cgmetal = g.cgreach = 0;
            g.cgbase = 0;
        }
    }
    else if (pick == CG_PICK_INI)
        g.cgbase = 1, mode = cg_pick_ini_mode(g.cgmode, ih);
    else
        g.cgbase = 0;
    if (mode != g.cgmode)
        wfc_mode_ask(g, mode);
    return true;
}
/* the five's "As the mode" pill while a preset or Custom is in effect (D5): the preset's own number in the lists' style
 * ("85 %", "0.94", "0.1"); nullptr while Off, INI or Params file (the static AS THE MODE) */
static char g_wfc_own[5][8];
static inline const char *wfc_own_pill(const wf_page &g, int row)
{
    const int pick = wfc_pick(g), k = row - WF_R_CGAMT;
    if (k < 0 || k > 4 || pick == CG_PICK_OFF || pick == CG_PICK_INI || pick == CG_PICK_PARAMS)
        return nullptr;
    const int v = cg_preset_x1000(g.cgmode, k); /* 0 .. 1000 */
    char *o = g_wfc_own[k], *const o0 = o;
    if (k == 0) /* "85 %" */
    {
        const int p = (v + 5) / 10;
        if (p >= 100)
            *o++ = '1';
        if (p >= 10)
            *o++ = (char)('0' + (p / 10) % 10);
        *o++ = (char)('0' + p % 10), *o++ = ' ', *o++ = '%';
    }
    else if (v >= 1000)
        *o++ = '1';
    else /* "0.94", "0.1", "0.25" */
    {
        const char d[3] = {(char)('0' + v / 100), (char)('0' + (v / 10) % 10), (char)('0' + v % 10)};
        int w = 3;
        while (w > 1 && d[w - 1] == '0')
            w--;
        *o++ = '0', *o++ = '.';
        for (int x = 0; x < w; x++)
            *o++ = d[x];
    }
    *o = 0;
    return o0;
}
/* a press on Car preset (menu.inc): Left / Right / Cross through what can be picked (cg_pick_step) */
static inline bool wfc_pick_press(wf_page &g, int d, bool cross)
{
    if (d == 0 && !cross)
        return false;
    int r[5];
    wfc_rows(g, r);
    const int cur = wfc_pick(g);
    return wfc_pick_set(g, cg_pick_step(cur, d, cross, g.cgmode, wfc_ini_has(g), r));
}
/* the files' values of the picks (what wf_publish gives the block and menu.inc writes) */
static inline int wfd_scale_x100(const wf_page &g)
{
    return WFD_SCALE_X100[g.dscale >= 0 && g.dscale < WFD_NSCALE ? g.dscale : WFD_SCALE_DEF];
}
static inline int wfd_stop_x100(const wf_page &g)
{
    return WFD_STOP_X100[g.dstop >= 0 && g.dstop < WFD_NSTOP ? g.dstop : WFD_STOP_DEF];
}
static inline int wfd_focus_cm(const wf_page &g)
{
    return WFD_FOCUS_CM[g.dfocus >= 0 && g.dfocus < WFD_NFOCUS ? g.dfocus : 0];
}
static inline int wfd_boost_x100(const wf_page &g)
{
    return WFD_BOOST_X100[g.dboost >= 0 && g.dboost < WFD_NBOOST ? g.dboost : 0];
}
static inline int wfd_boostat_x100(const wf_page &g)
{
    return WFD_BOOSTAT_X100[g.dboostat >= 0 && g.dboostat < WFD_NBOOSTAT ? g.dboostat : WFD_BOOSTAT_DEF];
}
/* a press on a row, by its id (d: -1 Left, +1 Right, 0 none; cross: Cross): true when a pick changed. The lighting
 * switch is menu.inc's (tclight.inc), not a pick: nothing here */
static inline bool wf_press(wf_page &g, int row, int d, bool cross)
{
    if (row == WF_R_LENS || row == WF_R_LENSALL || row == WF_R_ANA || row == WF_R_AMT)
        return (g_wf_caps & WF_CAP_LENS) != 0u && wfl_press(g, row, d, cross);
    if (wfd_row(row)) /* the depth of field: by its own state, not the films' */
        return (g_wf_caps & WF_CAP_DOF) != 0u && wfd_press(g, row, d, cross);
    if (row == WF_R_LVIEW) /* lensview: with the lens's cap, not the films' nor the lens file's */
        return (g_wf_caps & WF_CAP_LENS) != 0u && wlv_press(g, d, cross);
    if ((row == WF_R_HALSTR && (g_wf_caps & WF_CAP_HALSTR) == 0u) ||
        (row == WF_R_INPUT && (g_wf_caps & WF_CAP_INPUT) == 0u) ||
        (row == WF_R_MIST && (g_wf_caps & WF_CAP_MIST) == 0u) ||
        (row == WF_R_GRAINHL && ((g_wf_caps & WF_CAP_GRAINHL) == 0u || !wf_grain_even_on(g)))) /* FILM3: each row only
                                                                                                  * with its cap; grainhl:
                                                                                                  * greyed off Even */
        return false;
    if (wfx_row(row)) /* LENSFX: by its cap alone, not the films' */
        return (g_wf_caps & wfx_cap(row)) != 0u && wfx_press(g, row, d, cross);
    if (wfc_row(row)) /* car gloss's five (the mode row is menu.inc's: an ask, nothing written) */
        return (g_wf_caps & WF_CAP_CARS) != 0u && wfc_press(g, row, d, cross);
    if (g.n <= 0 || (d == 0 && !cross) || (row == WF_R_FILM && g_wf_hold)) /* a Look holds the film: no press */
        return false;
    if (row == WF_R_STREAK || row == WF_R_SSTR || row == WF_R_SCOL) /* the streak's: Left / Right one value, held at
                                                                       * the ends; Cross the next, round */
    {
        int &v = row == WF_R_STREAK ? g.streak : row == WF_R_SSTR ? g.sstr : g.scol;
        const int m = row == WF_R_STREAK ? WL_NSTREAK : row == WF_R_SSTR ? WL_NSSTR : WL_NSCOL;
        const int v0 = v;
        v = cross ? (v + 1) % m : v + d < 0 ? 0 : v + d >= m ? m - 1 : v + d;
        return v != v0;
    }
    const int id0 = wf_file_id(g), s0 = g.str, c0 = g.con, h0 = g.hdr, e0 = g.ei, g0 = g.grain, u0 = g.gauge,
              a0 = g.hal, b0 = g.bloom, x0 = g.hstr, i0 = g.input, m0 = g.mist, q0 = g.grainhl;
    if (row == WF_R_FILM)
    {
        if (cross)
            g.on = !g.on && g.pick >= 0; /* OFF / ON: back to the film kept */
        else
            wf_step_film(g, d);
    }
    else if (row == WF_R_STR || row == WF_R_CON || row == WF_R_HDR || row == WF_R_GRAIN || row == WF_R_GAUGE ||
             row == WF_R_HAL || row == WF_R_BLOOM || row == WF_R_HALSTR ||
             row == WF_R_INPUT || row == WF_R_MIST || row == WF_R_GRAINHL) /* Left / Right: one value, at the ends no
                                                                             * more; Cross: the next, round */
    {
        int &v = row == WF_R_STR      ? g.str
                 : row == WF_R_CON    ? g.con
                 : row == WF_R_HDR    ? g.hdr
                 : row == WF_R_GRAIN  ? g.grain
                 : row == WF_R_GAUGE  ? g.gauge
                 : row == WF_R_HAL    ? g.hal
                 : row == WF_R_BLOOM  ? g.bloom
                 : row == WF_R_HALSTR ? g.hstr
                 : row == WF_R_INPUT  ? g.input
                 : row == WF_R_MIST   ? g.mist
                                      : g.grainhl;
        const int m = row == WF_R_STR      ? WF_NSTR
                      : row == WF_R_CON    ? WF_NCON
                      : row == WF_R_HDR    ? WF_NHDR
                      : row == WF_R_GRAIN  ? WF_NGRAIN
                      : row == WF_R_GAUGE  ? WF_NGAUGE
                      : row == WF_R_HAL    ? WF_NHAL
                      : row == WF_R_BLOOM  ? WF_NBLOOM
                      : row == WF_R_HALSTR ? WFX_NHSTR
                      : row == WF_R_INPUT  ? WFX_NINPUT
                      : row == WF_R_MIST   ? WFX_NMIST
                                           : WFX_NGHL;
        v = cross ? (v + 1) % m : v + d < 0 ? 0 : v + d >= m ? m - 1 : v + d;
    }
    else if (row == WF_R_EI)
    {
        if (cross)
            g.ei = g.ei >= WF_EI_MAX ? WF_EI_MIN : g.ei + 1;
        else
            g.ei = g.ei + d < WF_EI_MIN ? WF_EI_MIN : g.ei + d > WF_EI_MAX ? WF_EI_MAX : g.ei + d;
    }
    return wf_file_id(g) != id0 || g.str != s0 || g.con != c0 || g.hdr != h0 || g.ei != e0 || g.grain != g0 ||
           g.gauge != u0 || g.hal != a0 || g.bloom != b0 || g.hstr != x0 || g.input != i0 ||
           g.mist != m0 || g.grainhl != q0;
}
/* The pages and their rows, by id, in order (THIET-KE-WMENU2.md 2): the PC's two WindyFilm pages (owner 12-17: "làm
 * luôn cái menu windyfilm đang làm ở .3"), its Simple page as WINDYLIGHTING and its Advanced page as two, the film's
 * and the lens's (ten rows a page at most). -1 ends a list. A row whose effect is not on the PS5 yet is not listed;
 * it comes with its step. A page whose rows are all absent is skipped by Square. The lighting switch shows only in a
 * build with its table, and stays last (owner 12-17) */
enum
{
    WF_PG_WF,
    WF_PG_WA,
    WF_PG_WL,
    WF_PG_WX, /* LENSFX: ADVANCED · EXTRA */
    WF_PG_WC, /* car gloss: ADVANCED · CARS */
    WF_NPG
};
static const int WF_PAGE_IDS[WF_NPG][MD_MAX_ITEMS + 1] = {
    {WF_R_FILM, WF_R_HAL, WF_R_GRAIN, WF_R_LENS, WF_R_ANA, WF_R_STREAK, WF_R_DOF, WF_R_DSCALE, WF_R_LOOK, WF_R_LIGHT,
     -1},                                                                 /* WINDYLIGHTING (Step B: Depth of field, Amount) */
    {WF_R_STR, WF_R_CON, WF_R_HDR, WF_R_EI, WF_R_INPUT, WF_R_HALSTR, WF_R_BLOOM, WF_R_MIST, WF_R_GRAINHL, WF_R_GAUGE, -1}, /* ADVANCED
                                   * · FILM (FILM3: the colour input, the halation's strength, the mist filter) */
    {WF_R_LVIEW, WF_R_LENSALL, WF_R_AMT, WF_R_DSTOP, WF_R_DFOCUS, WF_R_DBOOST, WF_R_DBOOSTAT, WF_R_DQUAL, -1}, /* ADVANCED
                                   * · LENS (lensview #17: The lens's own view first, WINDYLIGHTING being full;
                                   * dofhalf: DOF quality last) */
    {WF_R_SSTR, WF_R_SCOL, WF_R_XCA, WF_R_XSOFT, WF_R_XVIG, WF_R_XNATVIG, WF_R_XRADIAL, WF_R_XDISTORT, WF_R_EV, -1}, /*
                                   * ADVANCED · EXTRA: the PC's Extra effects in its order - PCTAB P14: the streak's
                                   * strength and colour first; softlens: Lens softness between the aberration and the
                                   * vignette; O17: Exposure (EV) last (the PC has it on its Picture page) */
    {WF_R_CGPRESET, WF_R_CGMODE, WF_R_CGAMT, WF_R_CGSMOOTH, WF_R_CGFRES, WF_R_CGMETAL, WF_R_CGREACH, -1}, /* ADVANCED · CARS: the PC's
                                   * section Cars in its order */
};
/* a held Left / Right repeats on the row (THIET-KE-WMENU2.md 6.3): the two lens lists only - 112 lenses go round, any
 * one at most 56 steps away (4 s at 70 ms). The other rows keep one step a press (a held Left on a toggle would flicker) */
static inline bool wf_row_repeats(int id)
{
    return id == WF_R_LENS || id == WF_R_LENSALL;
}
/* the capability bit a row needs (0: none) */
static inline uint32_t wf_row_cap(int id)
{
    return id == WF_R_LENS || id == WF_R_LENSALL || id == WF_R_ANA || id == WF_R_AMT || id == WF_R_LVIEW ? WF_CAP_LENS
           : wfd_row(id)                                                         ? WF_CAP_DOF
           : id == WF_R_HALSTR                                                   ? WF_CAP_HALSTR
           : id == WF_R_INPUT                                                    ? WF_CAP_INPUT
           : id == WF_R_MIST                                                     ? WF_CAP_MIST
           : id == WF_R_GRAINHL                                                  ? WF_CAP_GRAINHL
           : wfx_row(id)                                                         ? wfx_cap(id)
           : wfc_row(id)                                                         ? WF_CAP_CARS
                                                                                 : 0u;
}
static inline int wf_pg_of(int page)
{
    return page == MD_WF   ? WF_PG_WF
           : page == MD_WA ? WF_PG_WA
           : page == MD_WL ? WF_PG_WL
           : page == MD_WX ? WF_PG_WX
           : page == MD_WC ? WF_PG_WC
                           : -1;
}
static const int WF_PG_PAGE[WF_NPG] = {MD_WF, MD_WA, MD_WL, MD_WX, MD_WC};
/* a page's built rows: their items and ids (md_build_wf_page) */
struct wf_pg_rows
{
    md_item it[MD_MAX_ITEMS];
    int id[MD_MAX_ITEMS];
    int n;
};
static wf_pg_rows g_wf_pg[WF_NPG];
static bool g_wf_built = false;
/* the id of the row at place row of a WindyFilm page, -1 none */
static inline int wf_row_id(int page, int row)
{
    const int k = wf_pg_of(page);
    return k >= 0 && row >= 0 && row < g_wf_pg[k].n ? g_wf_pg[k].id[row] : -1;
}
/* the place of the row with that id on a page, -1 not there */
static inline int wf_row_of(int page, int id)
{
    const int k = wf_pg_of(page);
    for (int i = 0; k >= 0 && i < g_wf_pg[k].n; i++)
        if (g_wf_pg[k].id[i] == id)
            return i;
    return -1;
}
/* the next page Square goes to from page k: round, past pages with no rows (built) or no list (not built yet) */
static inline int wf_pg_next(int k)
{
    for (int j = 1; j <= WF_NPG; j++)
    {
        const int nk = (k + j) % WF_NPG;
        if (WF_PG_PAGE[nk] >= 0 && WF_PAGE_IDS[nk][0] >= 0 && (!g_wf_built || g_wf_pg[nk].n > 0))
            return nk;
    }
    return k;
}
/* Square / Circle: 1 a move to (*to_page, *to_row), 0 none. Square opens WINDYLIGHTING from any other page (where it
 * was pressed is kept), on a WindyFilm page the next one, round; Circle on any of them goes back there */
static inline int wf_nav(wf_page &g, int page, int row, bool square, bool circle, int *to_page, int *to_row)
{
    const int k = wf_pg_of(page);
    if (square && k >= 0)
    {
        *to_page = WF_PG_PAGE[wf_pg_next(k)], *to_row = 0;
        return 1;
    }
    if (square)
    {
        g.back_page = page, g.back_row = row;
        *to_page = MD_WF, *to_row = 0;
        return 1;
    }
    if (circle && k >= 0)
    {
        *to_page = g.back_page >= 0 && wf_pg_of(g.back_page) < 0 ? g.back_page : 0;
        *to_row = g.back_row > 0 ? g.back_row : 0;
        return 1;
    }
    return 0;
}
/* Circle between WINDYFILM and the Trainer went round for ever (owner 12-17: "bấm tròn mãi mà ko thoát được"): Square
 * on a Trainer page keeps that page as WINDYFILM's back, Triangle on WINDYFILM / WINDYLENS keeps it as the Trainer's
 * back, and then each Circle led to the other. A Circle move from one group into the other drops the back of the group
 * it enters to the main page when that back points into the group it left, so Circle always reaches the main page and
 * closes the menu. menu.inc calls it after every Circle move of tr_nav or wf_nav. */
static inline bool wf_page_is_wf(int p)
{
    return wf_pg_of(p) >= 0;
}
static inline bool wf_page_is_tr(int p)
{
    return p == MD_TR || MD_TR_IS_SUB(p);
}
static inline void wf_tr_unloop(wf_page &g, tr_back &b, int from, int to)
{
    if (wf_page_is_tr(from) && wf_page_is_wf(to) && wf_page_is_tr(g.back_page))
        g.back_page = 0, g.back_row = 0;
    if (wf_page_is_wf(from) && wf_page_is_tr(to) && wf_page_is_wf(b.page))
        b.page = 0, b.row = 0;
}
/* the view's value of a row, by its id (md_view.vals; the lighting switch's is menu.inc's: tc_row_val). The depth of
 * field's rows not made this session have one pill (WFD_PILL_NONE) */
static inline int wf_row_val(const wf_page &g, int row)
{
    if (wfd_row(row) && g_wd_live_ok == 0)
        return 0;
    return row == WF_R_STR      ? g.str
           : row == WF_R_CON    ? g.con
           : row == WF_R_HDR    ? g.hdr
           : row == WF_R_EI     ? g.ei - WF_EI_MIN
           : row == WF_R_GRAIN  ? g.grain
           : row == WF_R_GAUGE  ? g.gauge
           : row == WF_R_HAL    ? g.hal
           : row == WF_R_BLOOM  ? g.bloom
           : row == WF_R_STREAK ? g.streak
           : row == WF_R_SSTR   ? g.sstr
           : row == WF_R_SCOL   ? g.scol
           : row == WF_R_ANA    ? g.ana
           : row == WF_R_AMT    ? g.amt
           : row == WF_R_LOOK   ? g_wf_look_val
           : row == WF_R_DOF    ? g.dfile /* #21 D3: the file's value is the index */
           : row == WF_R_DSCALE ? g.dscale
           : row == WF_R_DSTOP  ? g.dstop
           : row == WF_R_DFOCUS ? g.dfocus
           : row == WF_R_DBOOST ? g.dboost
           : row == WF_R_DBOOSTAT ? g.dboostat
           : row == WF_R_DQUAL ? g.dqual
           : row == WF_R_HALSTR ? g.hstr
           : row == WF_R_INPUT ? g.input
           : row == WF_R_MIST ? g.mist
           : row == WF_R_GRAINHL ? g.grainhl
           : row == WF_R_XCA      ? g.xca
           : row == WF_R_XVIG     ? g.xvig
           : row == WF_R_XNATVIG  ? g.xnatvig
           : row == WF_R_XRADIAL  ? g.xradial
           : row == WF_R_XDISTORT ? g.xdistort
           : row == WF_R_XSOFT    ? g.xsoft
           : row == WF_R_LVIEW    ? (g.lview >= 0 && g.lview < WLV_N ? g.lview : 0)
           : row == WF_R_CGPRESET ? wfc_pick(g)
           : row == WF_R_CGMODE   ? g.cgmode
           : row == WF_R_CGAMT    ? g.cgamt
           : row == WF_R_CGSMOOTH ? g.cgsmooth
           : row == WF_R_CGFRES   ? g.cgfres
           : row == WF_R_CGMETAL  ? g.cgmetal
           : row == WF_R_CGREACH  ? g.cgreach
           : row == WF_R_EV       ? g.xev
                                : 0; /* Film, Lens, All lenses: one pill */
}
static inline int wf_count_in(const wf_page &g, int grp, int *index_of_pick)
{
    int k = 0;
    for (int i = 0; i < g.n; i++)
        if (wf_group(g.e[i].id) == grp)
        {
            if (i == g.pick && index_of_pick)
                *index_of_pick = k;
            k++;
        }
    return k;
}

/* what the FSR4 block takes (fsr4/fsr4_f4.inc f4_film_poll): seq 0 until the menu has its picks (then the block
 * reads the files itself); id 0 OFF, strength %, EI. Written by wf_publish only */
static volatile int g_wf_live_seq = 0, g_wf_live_id = 0, g_wf_live_str = 100, g_wf_live_ei = 0,
                    g_wf_live_con = WF_CON_PCT_DEF, g_wf_live_hdr = WF_HDR_PCT_DEF, g_wf_live_grain = 0,
                    g_wf_live_gauge = WF_GAUGE_DEF, g_wf_live_hal = 0, g_wf_live_bloom = 0,
                    g_wf_live_streak = 0, g_wf_live_sstr = WL_SSTR_DEF, g_wf_live_scol = 0;
/* lens Step A (fsr4_f4.inc f4_lens_poll, with WF_CAP_LENS): the lens's number in list.tsv, 0 OFF; the anamorphic x 100
 * and the amount % (the worker also reads them from their files) */
static volatile int g_wf_live_lens = 0, g_wf_live_ana = 100, g_wf_live_amt = 100;
/* lensview (#17, THIET-KE-LENSVIEW-1218.md 8.2): The lens's own view's row, 0 .. 2 (0 without WF_CAP_LENS) - the render
 * thread's cinematic test and the menu's worker */
static volatile int g_wf_live_lview = 0;
/* ... and the cinematic test's state (fsr4/wd_cine.h) as the render thread has it, 0 / 1: the menu's worker (fov_live) */
static volatile int g_wf_cine_now = 0;
/* Step B (fsr4_f4.inc f4_dof_poll, with WF_CAP_DOF): the six rows as their files hold them */
static volatile int g_wf_live_dof = 0, g_wf_live_dscale = 100, g_wf_live_dstop = 0, g_wf_live_dfocus = 0,
                    g_wf_live_dboost = 0, g_wf_live_dboostat = 30;
static volatile int g_wf_live_dqual = WFD_QUAL_DEF; /* dofhalf: DOF quality, the file's value */
/* FILM3 (fsr4_f4.inc f4_film_poll, each with its cap): the halation's strength x 100 */
static volatile int g_wf_live_halstr = 100;
/* ... and the colour input 0 / 1 (with WF_CAP_INPUT) */
static volatile int g_wf_live_input = 0;
/* ... and the mist filter 0 .. 8 (with WF_CAP_MIST) */
static volatile int g_wf_live_mist = 0;
/* ... and Even grain in highlights 0 .. 4 (with WF_CAP_GRAINHL) */
static volatile int g_wf_live_grainhl = 0;
/* LENSFX (fsr4_f4.inc f4_fx_poll, with WF_CAP_VIG / WF_CAP_GEO): the five rows x 100; the Field of view row's percent
 * while the view code is in, else 100 (menu.inc wfx_fov_publish: natural vignetting's tan_y, wx_fx.h wx_tany) */
static volatile int g_wf_live_xca = 0, g_wf_live_xvig = 0, g_wf_live_xnatvig = 0, g_wf_live_xradial = 0,
                    g_wf_live_xdistort = 0, g_wf_live_fovpct = 100;
static volatile int g_wf_live_xsoft = 0; /* softlens: Lens softness x 100 (with WF_CAP_SOFT) */
/* car gloss (notes-2 FABLE-CGROWS-DESIGN.md 3, 4): the five rows in thousandths (-1 = as the mode) and the Glossy cars
 * row's ask word ((count << 2) | mode, an edge); cargloss.inc takes them each poll through menu.inc's wf_cg_take */
static volatile int g_wf_live_cg[5] = {-1, -1, -1, -1, -1};
static volatile uint32_t g_wf_live_cgask = 0;
static volatile int g_wf_live_cgbase = 1;        /* Car preset: 1 the ini's numbers for the mode (when it has them) */
static volatile uint32_t g_wf_live_cgboot = 0;   /* the saved mode's ask at launch (menu.inc wf_load; 0 none) */
/* O17 (fsr4_f4.inc f4_ev_poll, with WF_CAP_EV): the live exposure, hundredths of a stop */
static volatile int g_wf_live_ev = 0;
static inline int wf_str_pct(const wf_page &g)
{
    return WF_STR_PCT[g.str >= 0 && g.str < WF_NSTR ? g.str : WF_STR_DEF];
}
static inline int wf_con_pct(const wf_page &g)
{
    return WF_CON_PCT[g.con >= 0 && g.con < WF_NCON ? g.con : WF_CON_DEF];
}
static inline int wf_hdr_pct(const wf_page &g)
{
    return WF_HDR_PCT[g.hdr >= 0 && g.hdr < WF_NHDR ? g.hdr : WF_HDR_DEF];
}
static inline void wf_publish(const wf_page &g)
{
    __atomic_store_n(&g_wf_live_id, g_wf_hold ? 0 : wf_id(g), __ATOMIC_RELEASE); /* a Look holds it: OFF, pick kept */
    __atomic_store_n(&g_wf_live_str, wf_str_pct(g), __ATOMIC_RELEASE);
    __atomic_store_n(&g_wf_live_con, wf_con_pct(g), __ATOMIC_RELEASE);
    __atomic_store_n(&g_wf_live_hdr, wf_hdr_pct(g), __ATOMIC_RELEASE);
    __atomic_store_n(&g_wf_live_ei, g.ei, __ATOMIC_RELEASE);
    __atomic_store_n(&g_wf_live_grain, g.grain, __ATOMIC_RELEASE);
    __atomic_store_n(&g_wf_live_gauge, g.gauge, __ATOMIC_RELEASE);
    __atomic_store_n(&g_wf_live_hal, g.hal, __ATOMIC_RELEASE); /* the PC's numbers */
    __atomic_store_n(&g_wf_live_bloom, g.bloom, __ATOMIC_RELEASE);
    __atomic_store_n(&g_wf_live_streak, g.streak, __ATOMIC_RELEASE);
    __atomic_store_n(&g_wf_live_sstr, g.sstr, __ATOMIC_RELEASE);
    __atomic_store_n(&g_wf_live_scol, g.scol, __ATOMIC_RELEASE);
    __atomic_store_n(&g_wf_live_halstr, wfx_hstr_pct(g), __ATOMIC_RELEASE); /* the block takes it with WF_CAP_HALSTR */
    __atomic_store_n(&g_wf_live_input, g.input == 1 ? 1 : 0, __ATOMIC_RELEASE); /* ... this with WF_CAP_INPUT */
    __atomic_store_n(&g_wf_live_mist, g.mist > 0 && g.mist < WFX_NMIST ? g.mist : 0, __ATOMIC_RELEASE); /* WF_CAP_MIST */
    __atomic_store_n(&g_wf_live_grainhl, g.grainhl > 0 && g.grainhl < WFX_NGHL ? g.grainhl : 0, __ATOMIC_RELEASE);
    const bool lens = (g_wf_caps & WF_CAP_LENS) != 0u;
    __atomic_store_n(&g_wf_live_lens, lens ? wfl_live(g) : 0, __ATOMIC_RELEASE);
    __atomic_store_n(&g_wf_live_ana, WFL_ANA_X100[g.ana >= 0 && g.ana < WFL_NANA ? g.ana : 0], __ATOMIC_RELEASE);
    __atomic_store_n(&g_wf_live_amt, WFL_AMT_PCT[g.amt >= 0 && g.amt < WFL_NAMT ? g.amt : WFL_AMT_DEF], __ATOMIC_RELEASE);
    __atomic_store_n(&g_wf_live_lview, lens && g.lview > 0 && g.lview < WLV_N ? g.lview : 0, __ATOMIC_RELEASE);
    const bool dof = (g_wf_caps & WF_CAP_DOF) != 0u; /* without the cap the block keeps reading the files */
    __atomic_store_n(&g_wf_live_dof, dof ? g.dfile : 0, __ATOMIC_RELEASE);
    __atomic_store_n(&g_wf_live_dscale, wfd_scale_x100(g), __ATOMIC_RELEASE);
    __atomic_store_n(&g_wf_live_dstop, wfd_stop_x100(g), __ATOMIC_RELEASE);
    __atomic_store_n(&g_wf_live_dfocus, wfd_focus_cm(g), __ATOMIC_RELEASE);
    __atomic_store_n(&g_wf_live_dboost, wfd_boost_x100(g), __ATOMIC_RELEASE);
    __atomic_store_n(&g_wf_live_dboostat, wfd_boostat_x100(g), __ATOMIC_RELEASE);
    __atomic_store_n(&g_wf_live_dqual, g.dqual >= 0 && g.dqual < WFD_NQUAL ? g.dqual : WFD_QUAL_DEF, __ATOMIC_RELEASE);
    /* LENSFX: a row without its cap publishes 0 (the block reads its file then) */
    const bool vig = (g_wf_caps & WF_CAP_VIG) != 0u, geo = (g_wf_caps & WF_CAP_GEO) != 0u;
    __atomic_store_n(&g_wf_live_xca, geo ? wfx_x100(g, WF_R_XCA) : 0, __ATOMIC_RELEASE);
    __atomic_store_n(&g_wf_live_xvig, vig ? wfx_x100(g, WF_R_XVIG) : 0, __ATOMIC_RELEASE);
    __atomic_store_n(&g_wf_live_xnatvig, vig ? wfx_x100(g, WF_R_XNATVIG) : 0, __ATOMIC_RELEASE);
    __atomic_store_n(&g_wf_live_xradial, geo ? wfx_x100(g, WF_R_XRADIAL) : 0, __ATOMIC_RELEASE);
    __atomic_store_n(&g_wf_live_xdistort, geo ? wfx_x100(g, WF_R_XDISTORT) : 0, __ATOMIC_RELEASE);
    __atomic_store_n(&g_wf_live_xsoft, (g_wf_caps & WF_CAP_SOFT) ? wfx_x100(g, WF_R_XSOFT) : 0, __ATOMIC_RELEASE);
    /* car gloss (cargloss.inc wf_cg_take): the five, -1 without the cap; the ask word as it is (a publish for another
     * row is no new ask) */
    const bool cars = (g_wf_caps & WF_CAP_CARS) != 0u;
    for (int k = 0; k < 5; k++)
        __atomic_store_n(&g_wf_live_cg[k], cars ? wfc_x1000(g, WF_R_CGAMT + k) : -1, __ATOMIC_RELEASE);
    __atomic_store_n(&g_wf_live_cgbase, cars ? g.cgbase : 1, __ATOMIC_RELEASE);
    __atomic_store_n(&g_wf_live_cgask, g.cgask, __ATOMIC_RELEASE);
    __atomic_store_n(&g_wf_live_ev, (g_wf_caps & WF_CAP_EV) != 0u ? wfx_ev_x100(g) : 0, __ATOMIC_RELEASE); /* O17 */
    __atomic_add_fetch(&g_wf_live_seq, 1, __ATOMIC_ACQ_REL);
}

/* the page's rows (md_page_items): built again after every change */
static const char *const WF_H_FILM_LOOK =
    "Off while a Look is on: one at a time. Your film is kept.\nSet Look to OFF (below) and it is back.";
static const char *const WF_H_NONE =
    "No film tables on this console: copy films.json and the .f33\nfiles into /data/viceFx/ps5-fg-film/, then open this page again.";
static const char *const WF_H_STR = "How much of the film\u2019s colour goes in, 30 to 100 %.\nAt once. Square: the lens rows.";
static const char *const WF_H_CON =
    "The film\u2019s own contrast: 100 % as graded. Less keeps more of\nthe game\u2019s HDR light; 0 %: the colour only. At once.";
static const char *const WF_H_HDR =
    "HDR contrast of the whole picture: 100 % is the game\u2019s.\nLess opens the shadows; grey and highlights stay. At once.";
static const char *const WF_H_EI =
    "Exposure in thirds of a stop, on top of the film\u2019s own: 0 is the\nfilm\u2019s. + gives more light. Applies at once.";
static const char *const WF_H_GRAIN =
    "Film grain, as on the PC; film ON or OFF. EVEN: alike at\nevery brightness, LAB: film-lab\u2019s. Adds to the game\u2019s.";
static const char *const WF_H_GAUGE =
    "The film\u2019s width: 8 and 16 mm coarse, 35 mm as on the PC,\n65 mm the finest. At once.";
static const char *const WF_H_HAL =
    "Red glow around bright lights; film ON or OFF. WRAP:\nhugs the lights' edges, no Bloom with it. LAB: film-lab\u2019s.";
static const char *const WF_H_HALSTR =
    "How strong the red glow is: 1 is WindyFilm\u2019s own. Only with\nHalation on; the bloom is not changed. At once.";
static const char *const WF_H_MIST =
    "A diffusion filter; film ON or OFF. WHITE glows and\nlifts the shadows; BLACK glows round lights, blacks stay deep.";
static const char *const WF_H_GRAINHL =
    "EVEN grain only: fades it out of the bright parts. KEPT: as\nbefore; 100 %: none at white, half at light grey. At once.";
static const char *const WF_H_GRAINHL_NA = "Only with Film grain at EVEN, FINE to EVEN, STRONG.\nThe pick is kept.";
static const char *const WF_H_INPUT =
    "The curve the picture goes into the film with. SRGB: deeper\nshadows. NEUTRAL: lighter shadows. Films 1 to 49 only.";
static const char *const WF_H_INPUT_NONE =
    "No Neutral table for this film on this console: SRGB is\nused. Copy the .n33 files into /data/viceFx/ps5-fg-film/.";
static const char *const WF_H_BLOOM =
    "A soft glow of the bright parts, white; film ON or OFF.\nLAB: film-lab\u2019s, in the lights\u2019 own colour. At once.";
static const char *const WL_H_STREAK =
    "A flat streak through bright lights, as anamorphic glass; film\nON or OFF. At once.";
static const char *const WL_H_FLARE =
    "UDS FLARE: the streak, and each bright light again at four\nplaces across the picture\u2019s middle. Film ON or OFF.";
static const char *const WL_H_SSTR = "How strong the streak is: 1 is WindyFilm\u2019s own, as on the PC.\nAt once. Square: back to WINDYLIGHTING.";
static const char *const WL_H_SCOL =
    "The streak\u2019s colour: Blue (coated anamorphic glass), The\nlight\u2019s (its own colour) or Amber. At once.";
static const char *const WF_G_HELP[WF_NG] = {"", "Colour", "Black and white", "Film LUT"};
/* WINDYLIGHTING (owner 12-17: "cái menu windyfilm sau thay bằng windylighting nhé, cho cái windy natural 1.0 timecycle
 * ấy vào"): the page's title, and its last row is the lighting switch (WF_R_LIGHT) - the same switch as Trainer >
 * WORLD's Lighting (tclight.inc: one want, both rows show it). Only in a build with the lighting table */
static int g_wf_light_rs = -1; /* tclight.inc's row state (TC_RS_*); -1: no table in this build, no row (menu.inc wf_light_poll) */
/* a press on WINDYLIGHTING's Lighting row (menu.inc: tc_row_press): Left, Right or Cross the other lighting, with a
 * table, never when greyed. In an F4 build the one row that changes it: WORLD's shows it only (menu_tr.h TR_LIGHT_RO) */
static inline bool wf_light_press(int rs, const md_item &it, int d, bool cross)
{
    return (d != 0 || cross) && rs >= 0 && !it.greyed;
}
/* the Film pill at most this wide (MF_PILL): with the knob (+106) and "FILM" beside it, within the row's 772 px
 * (menu_draw.h: lx L + 82 .. rx_end MD_W - L + 6). The owner's widest is 534 px ("25 KODAK ULTRAMAX PAPER") */
#define WF_PILL_MAX 540.f
/* a pill cut to WF_PILL_MAX, a dot for what is left out */
static inline void wf_pill_cut(char *p)
{
    for (size_t k = strlen(p); k > 4 && md_text_w(MF_PILL, p, 2.f) > WF_PILL_MAX; k--)
        p[k - 2] = '.', p[k - 1] = 0;
}
/* the lens rows' texts (THIET-KE-WMENU2.md 6.2). A name from list.tsv goes on a pill in the pill face's signs (capitals;
 * any other sign a space), in a help in plain ASCII (any other byte a space), cut to the help's width */
static const char *const WFL_H_NOFILE =
    "No lens file on this console: copy list.tsv and windylens.wld\ninto /data/viceFx/ps5-fg-lens/, then open this page again.";
static const char *const WFL_H_ANA =
    "An anamorphic in front of the lens: tall oval bokeh. The\ngame\u2019s field of view stays. At once.";
static const char *const WFL_H_AMT =
    "How much of the lens: 100 % is as measured. Less gives\nbrighter corners and sharper edges. At once.";
/* lensview (#17): The lens's own view, the PC's about in two lines; CINEMATICS says which camera */
static const char *const WLV_H =
    "Experimental. The view of the lens\u2019s focal length, 58 mm\n(Helios 44-2), closer than the game\u2019s. Aiming still zooms.";
static const char *const WLV_H_CINE =
    "Experimental. The view of the lens\u2019s focal length, in the\nidle cinematic camera only (the depth of field\u2019s test).";
/* Step B's rows (THIET-KE-DOF-B-1217.md 8); #21 D3: Depth of field's, the PC's about in two lines */
static const char *const WFD_H_DOF =
    "Blurs in front of and behind the focus, as a real camera.\nCINEMATICS: cutscenes and cinematic cameras, sharp in play.";
static const char *const WFD_H_SCALE = "How much blur around the focus: 1 as on the PC.\nMore: softer, as a bigger film. At once.";
static const char *const WFD_H_STOP =
    "The aperture: a smaller number blurs more, never wider than\nthe lens. AS THE LENS: its widest (no lens: F/1.4).";
static const char *const WFD_H_FOCUS =
    "AUTO: the person or thing in the middle. THE CHARACTER:\nalways yours, even off centre. Or hold a distance.";
static const char *const WFD_H_FOCUS_NOSRC =
    "The character was not found in this game version: AUTO.\nAUTO: the person or thing in the middle. Or a distance.";
static const char *const WFD_H_BOOST = "Brightens the lights in the blur into bokeh discs.\nOFF as on the PC. At once.";
static const char *const WFD_H_BOOSTAT =
    "Only what is brighter than this is boosted: 1 is white.\nLower: more of the lights. At once.";
static const char *const WFD_H_QUAL =
    "How fine the blur is made. HALF: finer edges and bokeh,\nmore GPU time. AUTO: HALF on a PS5 Pro, else QUARTER.";
static const char *const WFD_H_QUAL_NOMEM =
    "No memory for HALF now: QUARTER runs. It is tried again\nwhen the upscaler or the output changes.";
/* LENSFX's rows (THIET-KE-LENSFX-1217.md 2-6) */
static const char *const WFX_H_CA = "Colour fringes toward the corners. Sharpness does not run\nwhere the colours spread. Not with Radial blur.";
static const char *const WFX_H_VIG = "Darker corners, as a real lens. With the film ON or OFF.\nOn top of the game\u2019s own vignette. At once.";
static const char *const WFX_H_NATVIG =
    "The light fall-off of a wide view: the wider the view, the\ndarker the corners. Follows the Field of view row.";
static const char *const WFX_H_RADIAL =
    "A zoom blur toward the edges; the centre stays sharp.\nTakes Chromatic aberration\u2019s place. Costs GPU time.";
static const char *const WFX_H_DISTORT =
    "Straight lines bow outward toward the edges; the corners\nstay in place. The middle comes a little closer.";
static const char *const WFX_H_SOFT = /* softlens: the PC's about ("A soft, diffused picture. Not with a mist filter.") */
    "A soft, diffused picture, as old glass. Not with a mist\nfilter: the mist takes its place. Follows Depth of field.";
/* car gloss's rows (O7 / O9; the PC's abouts, cut to two lines) */
static const char *const WFC_H_MODE =
    "Paint, chrome and rims glossier (the game\u2019s reflections).\nR3 + D-pad Up too. Kept; ini Mode= sets it at launch.";
/* Car preset (FABLE-CARPRESET-DESIGN.md 5): arrays, no pointer stored (the module's last page) */
static constexpr char WFC_H_PRESET[] =
    "Which car gloss is in use now. A preset sets the mode and\nputs its numbers in the rows below. Kept across launches.";
static constexpr char WFC_H_PPARAMS[] =
    "/data/viceFx/ps5-fg-cargloss-params is there: its numbers win.\nRemove it to pick a preset. Glossy cars still turns it off.";
static constexpr char WFC_H_INI[] =
    "ps5-cargloss.ini gives this mode\u2019s numbers (Car preset INI).\nChange a row to use the menu\u2019s numbers instead (Custom).";
static const char *const WFC_H_AMT =
    "How much of the mode picked in Glossy cars. As the mode: all\nof it. The rows below likewise put a number in its place.";
static const char *const WFC_H_SMOOTH =
    "How smooth the paint is: the higher, the sharper the\nreflections; 0.99 is near a mirror. As the mode: its own.";
static const char *const WFC_H_FRES =
    "How strongly the coat reflects seen square on. Real paint is\nabout 0.04; higher puts the sky and street on the body.";
static const char *const WFC_H_METAL =
    "How much of the paint colour turns into coloured reflection,\nas metallic paint: higher is deeper, darker, shinier paint.";
static const char *const WFC_H_REACH =
    "How rough a surface can be and still take the gloss. At the\nwidest, tyres and rubber may shine too.";
static const char *const WFC_H_KILL = "/data/viceFx/ps5-fg-cargloss-off is there: Off.\nRemove it to use this row.";
static const char *const WFC_H_NOSTATE = "Car gloss could not start this session.\nSee ps5-cargloss.txt for why.";
static const char *const WFC_H_PARAMS = "/data/viceFx/ps5-fg-cargloss-params is there: its numbers win.\nThis value is kept for when it is gone.";
/* O17 (THIET-KE-EV-1218.md 6) */
static constexpr char WFX_H_EV[] = /* an array: no pointer stored (O17, the module's last page) */
    "Live brightness of the picture in EV, film ON or OFF.\nThe HUD stays. 0.0 is the game\u2019s own. Applies at once.";
static const char *const WFD_H_NONE = "The depth of field could not be made this session.\nSee the FSR4 log for why.";
static const char *const WFD_H_OFF = "Depth of field is OFF (WINDYLIGHTING).\nThis value is kept for when it is on.";
static const char *const WFD_H_NOBOOST = "Bokeh boost is OFF.\nThis value is kept for when it is on.";
/* the Lens row's pill with no lens: the PC's "None, round bokeh" in capitals (owner Q1 (b)); md_render greys it, as OFF */
WF_PILL_TABLE(WFL_NONE_NAMES, WFW_LENSNONE);
static inline void wfl_pill_of(const char *src, char *out, size_t cap, int num)
{
    int o = num > 0 ? snprintf(out, cap, "%d ", num) : 0;
    for (const char *q = src; *q && o >= 0 && (size_t)o + 1 < cap; q++)
    {
        char c = *q;
        if (c >= 'a' && c <= 'z')
            c = (char)(c - 'a' + 'A');
        const bool ok = (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == ' ' || c == '-' || c == '.' ||
                        c == '+' || c == '&' || c == '%' || c == ':';
        c = ok ? c : ' ';
        if (c != ' ' || (o > 0 && out[o - 1] != ' ')) /* "Natural, Alpha": one space, not two */
            out[o++] = c;
    }
    while (o > 0 && out[o - 1] == ' ')
        o--;
    if (o >= 0 && (size_t)o < cap)
        out[o] = 0;
    wf_pill_cut(out);
}
/* one help line: pre + the name (plain ASCII) + post, the name cut with a dot until the line fits */
static inline void wfl_line(char *out, size_t cap, const char *pre, const char *name, const char *post)
{
    char nm[WFL_NAME + WFL_LOOK];
    size_t k = 0;
    for (const char *q = name; *q && k + 1 < sizeof(nm); q++)
        nm[k++] = *q >= 0x20 && *q < 0x7f ? *q : ' ';
    nm[k] = 0;
    for (;;)
    {
        snprintf(out, cap, "%s%s%s", pre, nm, post);
        if (k < 2 || md_text_w(MF_HELP, out, 0.f) <= 840.f)
            break;
        nm[--k] = 0, nm[k - 1] = '.';
    }
}
static void wfl_build_texts(wf_page &g)
{
    char l1[192], l2[192], pre[48]; /* wfl_line: pre + a name + a post of pre's size */
    const int at = wfl_index(g, g.lnum);
    const bool on = g.lon && at >= 0;
    /* All lenses */
    if (!wfl_ready(g))
        snprintf(g.apill, sizeof(g.apill), "NO LENS FILE"), snprintf(g.ahelp, sizeof(g.ahelp), "%s", WFL_H_NOFILE);
    else if (on)
    {
        wfl_pill_of(g.l[at].name, g.apill, sizeof(g.apill), g.lnum);
        snprintf(pre, sizeof(pre), "%d of %d: ", at + 1, g.nl);
        wfl_line(l1, sizeof(l1), pre, g.l[at].name, ".");
        snprintf(g.ahelp, sizeof(g.ahelp), "%s\nA real lens as measured: corners, tint, bend. Cross: OFF.", l1);
    }
    else
    {
        snprintf(g.apill, sizeof(g.apill), "OFF");
        if (at >= 0)
        {
            snprintf(pre, sizeof(pre), "OFF. Cross: back to %d ", g.lnum);
            wfl_line(l1, sizeof(l1), pre, g.l[at].name, ".");
            snprintf(g.ahelp, sizeof(g.ahelp), "%s\nLeft / Right: every lens, from that one.", l1);
        }
        else
            snprintf(g.ahelp, sizeof(g.ahelp), "OFF. Cross: the list\u2019s first lens.\nLeft / Right: every measured lens, round.");
    }
    /* Lens (PCTAB P10): none, the short list's looks, then every other lens by its name - no number (the PC's one list) */
    const int k = wfl_short_of(g, g.lnum);
    const char *const shown = at < 0 ? "" : k >= 0 ? g.s[k].look : g.l[at].name; /* the entry's name */
    if (!wfl_ready(g))
        snprintf(g.lpill, sizeof(g.lpill), "NO LENS FILE"), snprintf(g.lhelp, sizeof(g.lhelp), "%s", WFL_H_NOFILE);
    else if (on)
    {
        snprintf(pre, sizeof(pre), "Lens %d: ", g.lnum);
        wfl_line(l2, sizeof(l2), pre, g.l[at].name, ". Cross: none.");
        wfl_pill_of(shown, g.lpill, sizeof(g.lpill), 0);
        snprintf(pre, sizeof(pre), ", %d of %d.", wfl_simple_of(g, g.lnum) + 1, wfl_simple_n(g));
        wfl_line(l1, sizeof(l1), "", shown, pre);
        snprintf(g.lhelp, sizeof(g.lhelp), "%s\n%s", l1, l2);
    }
    else
    {
        snprintf(g.lpill, sizeof(g.lpill), "%s", WFL_NONE_NAMES[0]);
        const char *const lr = g.ns > 0 ? "Left / Right: the looks, then every lens" : "Left / Right: every lens";
        if (at >= 0)
        {
            wfl_line(l1, sizeof(l1), "None, round bokeh. Cross: back to ", shown, ".");
            snprintf(g.lhelp, sizeof(g.lhelp), "%s\n%s, from that one.", l1, lr);
        }
        else
            snprintf(g.lhelp, sizeof(g.lhelp), "None, round bokeh. Cross: the list\u2019s first lens.\n%s, round.", lr);
    }
}
static void md_build_wf_page(wf_page &g)
{
    wf_pill_text(g, g.pill, sizeof(g.pill));
    wf_pill_cut(g.pill);
    if ((g_wf_caps & WF_CAP_LENS) != 0u)
        wfl_build_texts(g);
    const int id = wf_pick_id(g), grp = wf_group(id);
    if (g.n > 0 && !g.on)
    {
        char nm[WF_NAME_MAX], l1[96];
        snprintf(nm, sizeof(nm), "%s", g.e[g.pick].name);
        for (size_t k = strlen(nm);; nm[--k] = 0) /* a name too wide for the help's line: cut */
        {
            snprintf(l1, sizeof(l1), "OFF. Cross: back to %d %s.", wf_film_num(g, g.pick), nm);
            if (k < 2 || md_text_w(MF_HELP, l1, 0.f) <= 840.f)
                break;
        }
        snprintf(g.help, sizeof(g.help), "%s\nLeft / Right: the films one by one, from that one.", l1);
    }
    else if (g.n > 0)
    {
        int k = 0;
        const int m = wf_count_in(g, grp, &k);
        snprintf(g.help, sizeof(g.help),
                 "%s, %d of %d. Cross: OFF (and back to this film).\nAfter FSR4 or the game\u2019s TAA, before the tonemap.",
                 WF_G_HELP[grp], k + 1, m);
    }
    for (int k = 0; k < WF_NPG; k++) /* every page from its list of ids (WF_PAGE_IDS) */
    {
        wf_pg_rows &P = g_wf_pg[k];
        P.n = 0;
        for (int i = 0; i < MD_MAX_ITEMS && WF_PAGE_IDS[k][i] >= 0; i++)
        {
            const int rid = WF_PAGE_IDS[k][i];
            if ((rid == WF_R_LIGHT && g_wf_light_rs < 0) || (wf_row_cap(rid) & ~g_wf_caps) != 0u ||
                (rid == WF_R_LOOK && !G6_FSR4_F4))
                continue; /* no lighting table in this build; an effect not on the PS5 yet; the Look on LOOK & WORLD */
            md_item &it = P.it[P.n];
            const char *const *names = nullptr;
            switch (rid)
            {
            case WF_R_FILM:
                it = g_wf_hold && g.n > 0 ? md_item{"\u25c9", "Film", 1, {WF_FILM_HELD}, WF_H_FILM_LOOK}
                                          : md_item{"\u25c9", "Film", 1, {g.pill}, g.help};
                it.greyed = g_wf_hold && g.n > 0;
                break;
            /* PCTAB P15 (THIET-KE-PCTAB-1217.md 2.4, owner Q2 (a)): the PC's row names - Film colour strength, Film
             * exposure, Film grain, Film gauge, Film bloom, Anamorphic streak (each whole beside its widest pill,
             * selected or not: menu_test wf_check_page) */
            case WF_R_STR: it = md_item{"\u224b", "Film colour strength", WF_NSTR, {}, WF_H_STR}, names = WF_STR_NAMES; break;
            case WF_R_CON: it = md_item{"\u25c8", "Film contrast", WF_NCON, {}, WF_H_CON}, names = WF_CON_NAMES; break;
            case WF_R_HDR: it = md_item{"\u2726", "HDR contrast", WF_NHDR, {}, WF_H_HDR}, names = WF_HDR_NAMES; break;
            case WF_R_EI: it = md_item{"\u2600", "Film exposure", WF_NEI, {}, WF_H_EI}, names = WF_EI_NAMES; break;
            case WF_R_GRAIN: it = md_item{"\u25a6", "Film grain", WF_NGRAIN, {}, WF_H_GRAIN}, names = WF_GRAIN_NAMES; break;
            case WF_R_GAUGE: it = md_item{"\u25a3", "Film gauge", WF_NGAUGE, {}, WF_H_GAUGE}, names = WF_GAUGE_NAMES; break;
            case WF_R_HAL: it = md_item{"\u2605", "Halation", WF_NHAL, {}, WF_H_HAL}, names = WF_HAL_NAMES; break;
            case WF_R_BLOOM: it = md_item{"\u2248", "Film bloom", WF_NBLOOM, {}, WF_H_BLOOM}, names = WF_BLOOM_NAMES; break;
            case WF_R_HALSTR:
                it = md_item{"\u2605", "Halation strength", WFX_NHSTR, {}, WF_H_HALSTR}, names = WFX_HSTR_NAMES;
                break;
            case WF_R_INPUT: /* NEUTRAL with no .n33 for this film (f4_film_poll's verdict): not greyed, said */
                it = md_item{"\u25c8", "Film colour input", WFX_NINPUT, {},
                             g.input == 1 && g_wf_live_input_ok == 0 ? WF_H_INPUT_NONE : WF_H_INPUT},
                names = WFX_INPUT_NAMES;
                break;
            case WF_R_MIST:
                it = md_item{"\u25a6", "Mist filter", WFX_NMIST, {}, WF_H_MIST}, names = WFX_MIST_NAMES;
                break;
            case WF_R_GRAINHL: /* greyed while the grain is not Even (the pick kept); "Even grain in highlights" (the
                                * PC's, the tab's) is past the menu's 20 signs and its room beside the pill */
                it = md_item{"\u25a6", "Even grain in lights", WFX_NGHL, {}, wf_grain_even_on(g) ? WF_H_GRAINHL : WF_H_GRAINHL_NA},
                names = WFX_GHL_NAMES, it.greyed = !wf_grain_even_on(g);
                break;
            case WF_R_STREAK:
                it = md_item{"\u2248", "Anamorphic streak", WL_NSTREAK, {}, g.streak == WL_STREAK_FLARE ? WL_H_FLARE : WL_H_STREAK},
                names = WL_STREAK_NAMES;
                break;
            case WF_R_SSTR: it = md_item{"\u224b", "Streak strength", WL_NSSTR, {}, WL_H_SSTR}, names = WL_SSTR_NAMES; break;
            case WF_R_SCOL: it = md_item{"\u25c8", "Streak colour", WL_NSCOL, {}, WL_H_SCOL}, names = WL_SCOL_NAMES; break;
            case WF_R_LIGHT: /* as WORLD's (menu_tr.h md_build_tr_page), its help by tclight.inc's state */
            {
                const int rs = g_wf_light_rs;
                it = md_item{"\u2600", "Lighting", 2, {"GAME", TR_LIGHT_NAME, TR_LIGHT_HELD},
                             rs == TC_RS_WAIT      ? TR_H_LIGHT_WAIT
                             : rs == TC_RS_BLOCKED ? TR_H_LIGHT_BLOCKED
                             : rs == TC_RS_OFF     ? TR_H_LIGHT_OFF
                             : rs == TC_RS_HELD    ? TR_H_LIGHT_LOOK
                                                   : TR_H_LIGHT};
                it.greyed = rs == TC_RS_BLOCKED || rs == TC_RS_OFF || rs == TC_RS_HELD;
                break;
            }
            case WF_R_LENS: it = md_item{"\u25f7", "Lens", 1, {g.lpill}, g.lhelp}; break;
            case WF_R_LENSALL: it = md_item{"\u2630", "All lenses", 1, {g.apill}, g.ahelp}; break;
            case WF_R_ANA: it = md_item{"\u25a4", "Anamorphic", WFL_NANA, {}, WFL_H_ANA}, names = WFL_ANA_NAMES; break;
            case WF_R_AMT: it = md_item{"\u224b", "Lens amount", WFL_NAMT, {}, WFL_H_AMT}, names = WFL_AMT_NAMES; break;
            case WF_R_LOOK: it = g_wf_look_item.label ? g_wf_look_item : lk_look_item(lk_defaults(), LK_ST_STOCK); break;
            case WF_R_DOF: it = md_item{"\u2726", "Depth of field", WFD_NDOF, {}, WFD_H_DOF}, names = WFD_DOF_NAMES; break;
            case WF_R_LVIEW: /* lensview (#17): never greyed (the lens file or a film not needed to pick it).
                              * "The lens's own view" (487 px) does not fit beside WHOLE GAME: the PC-PARITY name */
                it = md_item{"\u25c9", "Lens\u2019s own view", WLV_N, {}, g.lview == 1 ? WLV_H_CINE : WLV_H},
                names = WLV_NAMES;
                break;
            case WF_R_DSCALE:
                it = md_item{"\u224b", "Amount of blur", WFD_NSCALE, {}, WFD_H_SCALE}, names = WFD_SCALE_NAMES;
                break;
            case WF_R_DSTOP: it = md_item{"\u25c8", "Aperture", WFD_NSTOP, {}, WFD_H_STOP}, names = WFD_STOP_NAMES; break;
            case WF_R_DFOCUS: /* THE CHARACTER with no source for this game build: not greyed, AUTO said */
                it = md_item{"\u25c9", "Focus", WFD_NFOCUS, {},
                             g.dfocus == WFD_FOCUS_CHAR && g_wd_subj_ok == 0 ? WFD_H_FOCUS_NOSRC : WFD_H_FOCUS},
                names = WFD_FOCUS_NAMES;
                break;
            case WF_R_DBOOST: it = md_item{"\u2605", "Bokeh boost", WFD_NBOOST, {}, WFD_H_BOOST}, names = WFD_BOOST_NAMES; break;
            case WF_R_DBOOSTAT:
                it = md_item{"\u2600", "Boost threshold", WFD_NBOOSTAT, {}, WFD_H_BOOSTAT}, names = WFD_BOOSTAT_NAMES;
                break;
            case WF_R_DQUAL: /* dofhalf: the no-memory help while Half was asked and refused */
                it = md_item{"\u25a3", "DOF quality", WFD_NQUAL, {}, g_wd_half_now < 0 ? WFD_H_QUAL_NOMEM : WFD_H_QUAL},
                names = WFD_QUAL_NAMES;
                break;
            case WF_R_XCA: /* LENSFX (THIET-KE-LENSFX-1217.md 4, 2, 3, 6, 5) */
                it = md_item{"\u25c8", "Chromatic aberration", WFX_NCA, {}, WFX_H_CA}, names = WFX_CA_NAMES;
                break;
            case WF_R_XSOFT: /* softlens (THIET-KE-SOFTLENS-1218.md 6.1) */
                it = md_item{"\u2248", "Lens softness", WFX_NSOFT, {}, WFX_H_SOFT}, names = WFX_SOFT_NAMES;
                break;
            case WF_R_XVIG: it = md_item{"\u25c9", "Lens vignette", WFX_NVIG, {}, WFX_H_VIG}, names = WFX_VIG_NAMES; break;
            case WF_R_XNATVIG:
                it = md_item{"\u2726", "Natural vignetting", WFX_NNATVIG, {}, WFX_H_NATVIG}, names = WFX_NATVIG_NAMES;
                break;
            case WF_R_XRADIAL:
                it = md_item{"\u224b", "Radial blur", WFX_NRADIAL, {}, WFX_H_RADIAL}, names = WFX_RADIAL_NAMES;
                break;
            case WF_R_XDISTORT:
                it = md_item{"\u25a3", "Barrel distortion", WFX_NDISTORT, {}, WFX_H_DISTORT}, names = WFX_DISTORT_NAMES;
                break;
            case WF_R_CGPRESET: /* car gloss: what is in effect (cg_pick_of); Params file only shown, greyed */
                it = md_item{"\u2605", "Car preset", wfc_pick(g) == CG_PICK_PARAMS ? WFC_NPRESET : WFC_NPRESET - 1, {},
                             WFC_H_PRESET},
                names = WFC_PRESET_NAMES;
                if (g.cgflags & (int)(WFC_VF_KILL | WFC_VF_NOSTATE))
                    it.greyed = true, it.help = (g.cgflags & (int)WFC_VF_KILL) ? WFC_H_KILL : WFC_H_NOSTATE;
                else if (wfc_pick(g) == CG_PICK_PARAMS)
                    it.greyed = true, it.help = WFC_H_PPARAMS;
                break;
            case WF_R_CGMODE: /* car gloss (O7 / O9): the worker's mode; greyed by its flags (cg_row_poll) */
                it = md_item{"\u2726", "Glossy cars", WFC_NMODE, {}, WFC_H_MODE}, names = WFC_PRESET_NAMES;
                if (g.cgflags & (int)(WFC_VF_KILL | WFC_VF_NOSTATE))
                    it.greyed = true, it.help = (g.cgflags & (int)WFC_VF_KILL) ? WFC_H_KILL : WFC_H_NOSTATE;
                break;
            case WF_R_CGAMT: it = md_item{"\u224b", "Gloss amount", WFC_NAMT, {}, WFC_H_AMT}, names = WFC_AMT_NAMES; break;
            case WF_R_CGSMOOTH:
                it = md_item{"\u25c9", "Sharpness", WFC_NSMOOTH, {}, WFC_H_SMOOTH}, names = WFC_SMOOTH_NAMES;
                break;
            case WF_R_CGFRES: it = md_item{"\u2600", "Fresnel", WFC_NFRES, {}, WFC_H_FRES}, names = WFC_FRES_NAMES; break;
            case WF_R_CGMETAL: it = md_item{"\u25c8", "Metallic", WFC_NMETAL, {}, WFC_H_METAL}, names = WFC_METAL_NAMES; break;
            case WF_R_CGREACH: it = md_item{"\u25a6", "Reach", WFC_NREACH, {}, WFC_H_REACH}, names = WFC_REACH_NAMES; break;
            case WF_R_EV: /* O17: the PC's Exposure (EV), 13 values (MD_MAX_VALS 16) */
                it = md_item{"\u2600", "Exposure (EV)", WFX_NEV, {}, WFX_H_EV}, names = nullptr;
                for (int j = 0; j < WFX_NEV; j++) /* the blob's words: no static pointer table */
                    it.vals[j] = wfw_ev(j);
                break;
            default: it = md_item{}; break;
            }
            if (wfd_row(rid) && g_wd_live_ok == 0) /* not made this session: one pill */
                it.nvals = 1, names = nullptr, it.vals[0] = WFD_PILL_NONE;
            for (int j = 0; names && j < MD_MAX_VALS; j++)
                it.vals[j] = j < it.nvals ? names[j] : nullptr;
            if (rid == WF_R_LVIEW)
            {
                /* lensview: never greyed */
            }
            else if (wf_row_cap(rid) == WF_CAP_LENS) /* the lens's rows: by the lens file alone, not the films' */
            {
                if (!wfl_ready(g))
                    it.greyed = true, it.help = WFL_H_NOFILE;
            }
            else if (wfd_row(rid)) /* the depth of field's: by its own state (a lens or a film not needed) */
            {
                if (wfd_greyed(g, rid))
                    it.greyed = true, it.help = g_wd_live_ok == 0 ? WFD_H_NONE : !wfd_on(g) ? WFD_H_OFF : WFD_H_NOBOOST;
            }
            else if (wfc_row(rid)) /* car gloss's: by the worker's flags alone (a film not needed) */
            {
                if (rid >= WF_R_CGAMT && (g.cgflags & (int)WFC_VF_PARAMS))
                    it.greyed = true, it.help = WFC_H_PARAMS;
                else if (rid >= WF_R_CGAMT && wfc_pick(g) == CG_PICK_INI)
                    it.greyed = true, it.help = WFC_H_INI;
                if (rid >= WF_R_CGAMT && wf_row_val(g, rid) == 0 && wfc_own_pill(g, rid)) /* the preset's own number */
                    it.vals[0] = wfc_own_pill(g, rid);
            }
            else if (rid != WF_R_LIGHT && rid != WF_R_LOOK && !wfx_row(rid) && g.n <= 0) /* no film tables: the film's
                                                                                            * rows greyed (LENSFX's never) */
                it.greyed = true, it.help = WF_H_NONE;
            P.id[P.n++] = rid;
        }
    }
    g_wf_built = true;
}
