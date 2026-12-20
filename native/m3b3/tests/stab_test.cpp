// Host test of the settings tab's pure part (native/m3b3/stab.h; ps5-fsr4-lite THIET-KE-SETTINGS-TAB-PS5.md 8.1): the
// labels (fixed ones once, a dynamic list's block only when the list changed, at most STAB_GENS), the pages for each
// environment (films or none, a lighting table or none, the lens cap), the attributes and the getter, value <-> index,
// the sync rule both ways and its races, the tab object's fields, the pool guard. It includes none of the menu's files.
//   bash native/m3b3/tests/run_stab_test.sh
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#include "../stab.h"
#include "../wf_words.h" /* PCTAB P2: the rows' value names in the PC's words, as stab.inc hands them (a pure header) */
#include "../stab_card.h" /* #37 L3: the lens picture card over the tab (with wlp.h: no menu file) */
#include "../../one/gfxtext.h"
#include "../../one/stab_rows.h" /* the module's TU has both: no name may clash */
#include "../../one/vipatch_rows.h" /* VPVT 3: the slots and families the VI-Patch page binds (the module's TU has it) */

static int g_fails = 0, g_checks = 0;
#define CHECK(c, ...)                                                                                                  \
    do                                                                                                                 \
    {                                                                                                                  \
        g_checks++;                                                                                                    \
        if (!(c))                                                                                                      \
        {                                                                                                              \
            g_fails++;                                                                                                 \
            std::printf("FAIL %s:%d: ", __FILE__, __LINE__);                                                           \
            std::printf(__VA_ARGS__);                                                                                  \
            std::printf("\n");                                                                                         \
        }                                                                                                              \
    } while (0)

// the names stab.inc hands the tab: wf_words.h's PC words (PCTAB P2); the rows not moved there yet, copies of the
// menu's pill names (the test must not include the menu's files)
static const char *const *const HAL = WFW_HAL;
#define N(a) (int)(sizeof(a) / sizeof(a[0]))

static char g_film_text[100][48];
static const char *g_film_s[100];
static void films(stab_env &e, int n, int salt)
{
    for (int i = 0; i < n; i++)
    {
        std::snprintf(g_film_text[i], sizeof(g_film_text[i]), "%d FILM %d", i + 1 + salt, i);
        g_film_s[i] = g_film_text[i];
    }
    e.nfilm = n;
    e.names[STAB_F_FILM] = {g_film_s, n};
}
static char g_lens_text[162][48];
static const char *g_lens_s[162];
static stab_env env_of(int nfilm, bool light, uint32_t caps)
{
    stab_env e{};
    e.caps = caps, e.light = light;
    e.names[STAB_F_HAL] = {HAL, WF_NW(WFW_HAL)}; /* as stab.inc's stab_build_now */
    e.names[STAB_F_GRAIN] = {WFW_GRAIN, WF_NW(WFW_GRAIN)};
    e.names[STAB_F_STREAK] = {WFW_STREAK, WF_NW(WFW_STREAK)};
    e.names[STAB_F_STR] = {WFW_STR, WF_NW(WFW_STR)};
    e.names[STAB_F_CON] = {WFW_CON, WF_NW(WFW_CON)};
    e.names[STAB_F_HDR] = {WFW_HDR, WF_NW(WFW_HDR)};
    e.names[STAB_F_EI] = {WFW_EI, WF_NW(WFW_EI)};
    e.names[STAB_F_BLOOM] = {WFW_BLOOM, WF_NW(WFW_BLOOM)};
    e.names[STAB_F_GAUGE] = {WFW_GAUGE, WF_NW(WFW_GAUGE)};
    e.names[STAB_F_SSTR] = {WFW_SSTR, WF_NW(WFW_SSTR)};
    e.names[STAB_F_SCOL] = {WFW_SCOL, WF_NW(WFW_SCOL)};
    e.names[STAB_F_INPUT] = {WFW_INPUT, WF_NW(WFW_INPUT)};
    e.names[STAB_F_HALSTR] = {WFW_HSTR, WF_NW(WFW_HSTR)};
    e.names[STAB_F_MIST] = {WFW_MIST, WF_NW(WFW_MIST)};
    e.names[STAB_F_GRAINHL] = {WFW_GRAINHL, WF_NW(WFW_GRAINHL)};
    e.names[STAB_F_DOF] = {WFW_DOF, WF_NW(WFW_DOF)};
    e.names[STAB_F_DSCALE] = {WFW_SCALE, WF_NW(WFW_SCALE)};
    e.names[STAB_F_DSTOP] = {WFW_STOP, WF_NW(WFW_STOP)};
    e.names[STAB_F_DFOCUS] = {WFW_FOCUS, WF_NW(WFW_FOCUS)};
    e.names[STAB_F_DBOOST] = {WFW_BOOST, WF_NW(WFW_BOOST)};
    e.names[STAB_F_DBOOSTAT] = {WFW_BOOSTAT, WF_NW(WFW_BOOSTAT)};
    e.names[STAB_F_DQUAL] = {WFW_DQUAL, WF_NW(WFW_DQUAL)};
    e.dof_ok = true;
    e.names[STAB_F_ANA] = {WFW_ANA, WF_NW(WFW_ANA)};
    e.names[STAB_F_AMT] = {WFW_AMT, WF_NW(WFW_AMT)};
    e.names[STAB_F_FOV] = {WFW_FOV, WF_NW(WFW_FOV)};
    e.names[STAB_F_CA] = {WFW_CA, WF_NW(WFW_CA)};
    e.names[STAB_F_VIG] = {WFW_VIG, WF_NW(WFW_VIG)};
    e.names[STAB_F_NATVIG] = {WFW_NATVIG, WF_NW(WFW_NATVIG)};
    e.names[STAB_F_RADIAL] = {WFW_RADIAL, WF_NW(WFW_RADIAL)};
    e.names[STAB_F_DISTORT] = {WFW_DISTORT, WF_NW(WFW_DISTORT)};
    e.names[STAB_F_SOFT] = {WFW_SOFT, WF_NW(WFW_SOFT)}; /* softlens */
    e.names[STAB_F_LVIEW] = {WFW_LVIEW, WF_NW(WFW_LVIEW)};
    e.names[STAB_F_CGPRESET] = {WFW_CGPRESET, WF_NW(WFW_CGPRESET)}; /* Car preset (FABLE-CARPRESET) */
    e.names[STAB_F_CGMODE] = {WFW_CGPRESET, 4}; /* car gloss (O7 / O9) */
    e.names[STAB_F_CGAMT] = {WFW_CGAMT, WF_NW(WFW_CGAMT)};
    e.names[STAB_F_CGSMOOTH] = {WFW_CGSMOOTH, WF_NW(WFW_CGSMOOTH)};
    e.names[STAB_F_CGFRES] = {WFW_CGFRES, WF_NW(WFW_CGFRES)};
    e.names[STAB_F_CGMETAL] = {WFW_CGMETAL, WF_NW(WFW_CGMETAL)};
    e.names[STAB_F_CGREACH] = {WFW_CGREACH, WF_NW(WFW_CGREACH)};
    static const wfw_ev_list evl;
    e.names[STAB_F_EV] = {evl.s, WFW_NEV};
    for (int i = 0; i < 112; i++)
    {
        std::snprintf(g_lens_text[i], sizeof(g_lens_text[i]), "LENS %d", i + 1);
        g_lens_s[i] = g_lens_text[i];
    }
    e.names[STAB_F_LENS] = {g_lens_s, 17};
    e.names[STAB_F_LENSALL] = {g_lens_s, 112};
    stab_vp_names(e); /* VPVT 3: as stab_build_now */
    stab_vt_names(e); /* VPVT 5 */
    films(e, nfilm, 0);
    return e;
}
static const void *const g_vt[16] = {};
static stab_pages *fresh(void)
{
    stab_pages *p = new stab_pages();
    std::memset((void *)p, 0, sizeof(*p));
    return p;
}
static int def_of(int field)
{
    for (int i = 0; i < STAB_NDEFS; i++)
        if (STAB_DEFS[i].field == field)
            return i;
    return -1;
}

static void test_labels(void)
{
    stab_pages &P = *fresh();
    stab_env e = env_of(72, true, 0);
    CHECK(stab_build(P, e, g_vt), "first build");
    // fixed labels: unique, below the first film block
    const uint32_t film_first = P.dyn[STAB_F_FILM].first;
    for (int i = 0; i < STAB_NDEFS; i++)
    {
        CHECK(P.row[i].name_lab >= 0 && (uint32_t)P.row[i].name_lab < film_first, "row %d name label %d", i, P.row[i].name_lab);
        CHECK(!std::strcmp(P.L.s[P.row[i].name_lab], STAB_DEFS[i].name), "row %d name text", i);
        CHECK(!std::strcmp(P.L.s[P.row[i].about_lab], STAB_DEFS[i].about), "row %d about text", i);
        for (int k = 0; k < i; k++)
            CHECK(P.row[k].name_lab != P.row[i].name_lab, "names %d / %d share a label", k, i);
    }
    // a list's labels are consecutive and read its names
    const stab_row &g = P.row[def_of(STAB_F_GRAIN)];
    CHECK(g.count == 8, "grain: 8 values (%u)", g.count);
    for (uint32_t k = 0; k < g.count; k++)
        CHECK(!std::strcmp(P.L.s[g.first + k], WFW_GRAIN[k]), "grain value %u text", k);
    const stab_row &hr = P.row[def_of(STAB_F_HAL)];
    CHECK(hr.count == 5, "halation: 5 values (%u)", hr.count);
    for (uint32_t k = 0; k < hr.count; k++)
        CHECK(!std::strcmp(P.L.s[hr.first + k], HAL[k]), "halation value %u text", k);
    const stab_row &f = P.row[def_of(STAB_F_FILM)];
    CHECK(f.count == 72 && !std::strcmp(P.L.s[f.first], "1 FILM 0") && !std::strcmp(P.L.s[f.first + 71], "72 FILM 71"),
          "films: 72, in order");
    const uint32_t n1 = P.L.n;
    // the same films again: no new label
    CHECK(stab_build(P, e, g_vt) && P.L.n == n1 && P.dyn[STAB_F_FILM].gens == 1, "same films: no new block (%u -> %u)", n1, P.L.n);
    // other films: the next block, the old strings kept
    const char *old0 = P.L.s[f.first];
    const uint32_t old_first = f.first;
    films(e, 60, 100);
    CHECK(stab_build(P, e, g_vt) && P.dyn[STAB_F_FILM].gens == 2 && P.row[def_of(STAB_F_FILM)].first == old_first + STAB_FILM_SPAN &&
              P.row[def_of(STAB_F_FILM)].count == 60,
          "other films: the next block (gens %d first %u)", P.dyn[STAB_F_FILM].gens, P.row[def_of(STAB_F_FILM)].first);
    CHECK(P.L.s[old_first] == old0 && !std::strcmp(P.L.s[old_first], "1 FILM 0"), "the old block's strings kept");
    CHECK(P.L.n == n1 + STAB_FILM_SPAN, "labels only grow (%u)", P.L.n);
    films(e, 61, 200);
    (void)stab_build(P, e, g_vt);
    CHECK(STAB_GENS == 3 && P.dyn[STAB_F_FILM].gens == STAB_GENS && !P.dyn[STAB_F_FILM].stale, "three blocks (VPVT 4)");
    const uint32_t first3 = P.row[def_of(STAB_F_FILM)].first, n3 = P.L.n;
    films(e, 62, 300);
    (void)stab_build(P, e, g_vt);
    CHECK(P.dyn[STAB_F_FILM].gens == STAB_GENS && P.dyn[STAB_F_FILM].stale && P.row[def_of(STAB_F_FILM)].first == first3 &&
              P.row[def_of(STAB_F_FILM)].count == 61 && P.L.n == n3,
          "a fourth list: refused, the third kept (stale)");
    // our label range holds none of gfxtab's
    for (size_t i = 0; i < GX_NTEXT; i++)
        CHECK(GX_TEXT[i].hash < STAB_LABELS - 0x100u || GX_TEXT[i].hash >= STAB_LABELS + STAB_LAB_MAX,
              "gfxtab label %#x in our range", GX_TEXT[i].hash);
    CHECK(GX_TAB_TITLE < STAB_PAGE || GX_TAB_TITLE >= STAB_LABELS + STAB_LAB_MAX, "gfxtab's tab title");
    delete &P;
}

/* FILM3 (THIET-KE-FILM3-1217.md 4.2, 4.5): the three film rows on page 1, each with its cap and films */
static void test_film3_rows(void)
{
    const uint32_t all = STAB_CAP_INPUT | STAB_CAP_HALSTR | STAB_CAP_MIST;
    {
        stab_pages &P = *fresh();
        stab_env e = env_of(72, true, all);
        (void)stab_build(P, e, g_vt);
        CHECK(P.nrows[0] == 6 && P.nrows[1] == 11, "FILM3 caps: 6 + 11 rows (%d %d)", P.nrows[0], P.nrows[1]);
        CHECK(P.row[def_of(STAB_F_INPUT)].listed && P.row[def_of(STAB_F_INPUT)].count == 2 &&
                  P.row[def_of(STAB_F_HALSTR)].listed && P.row[def_of(STAB_F_HALSTR)].count == 7 &&
                  P.row[def_of(STAB_F_MIST)].listed && P.row[def_of(STAB_F_MIST)].count == 9,
              "FILM3 rows: 2, 7, 9 values");
        CHECK(def_of(STAB_F_INPUT) == def_of(STAB_F_EI) + 1 && def_of(STAB_F_HALSTR) == def_of(STAB_F_INPUT) + 1 &&
                  def_of(STAB_F_MIST) == def_of(STAB_F_BLOOM) + 1,
              "FILM3 rows: input and strength after Film exposure, mist after Film bloom");
        for (int f : {STAB_F_INPUT, STAB_F_HALSTR, STAB_F_MIST}) /* PCTAB P12: "Film" is Film colour and Film effects */
            CHECK(STAB_DEFS[def_of(f)].page == 1 &&
                      STAB_DEFS[def_of(f)].section == (f == STAB_F_INPUT ? STAB_SEC_COLOUR : STAB_SEC_EFFECTS),
                  "field %d: page 1, Film colour / Film effects", f);
        delete &P;
    }
    for (uint32_t c : {STAB_CAP_INPUT, STAB_CAP_HALSTR, STAB_CAP_MIST}) /* one cap: its row alone */
    {
        stab_pages &P = *fresh();
        stab_env e = env_of(72, true, c);
        (void)stab_build(P, e, g_vt);
        CHECK(P.nrows[1] == 9 && P.row[def_of(STAB_F_INPUT)].listed == (c == STAB_CAP_INPUT) &&
                  P.row[def_of(STAB_F_HALSTR)].listed == (c == STAB_CAP_HALSTR) &&
                  P.row[def_of(STAB_F_MIST)].listed == (c == STAB_CAP_MIST),
              "cap %#x: its row alone (%d)", c, P.nrows[1]);
        delete &P;
    }
    {
        stab_pages &P = *fresh();
        stab_env e = env_of(0, true, all | STAB_CAP_LENS);
        (void)stab_build(P, e, g_vt);
        CHECK(!P.row[def_of(STAB_F_INPUT)].listed && !P.row[def_of(STAB_F_HALSTR)].listed &&
                  !P.row[def_of(STAB_F_MIST)].listed && P.row[def_of(STAB_F_LENS)].listed,
              "no films: no FILM3 rows; the lens rows stay (cap, no films)");
        delete &P;
    }
    /* grainhl (12-18): Even grain in highlights, after Mist filter, with its cap and films (any grain: only Even reads it) */
    {
        stab_pages &P = *fresh();
        stab_env e = env_of(72, true, STAB_CAP_GRAINHL);
        (void)stab_build(P, e, g_vt);
        const int d = def_of(STAB_F_GRAINHL);
        CHECK(P.nrows[1] == 9 && P.row[d].listed && P.row[d].count == 5 && d == def_of(STAB_F_MIST) + 1 &&
                  STAB_DEFS[d].page == 1 && STAB_DEFS[d].section == STAB_SEC_EFFECTS && STAB_DEFS[d].cap == STAB_CAP_GRAINHL &&
                  !std::strcmp(STAB_DEFS[d].name, "Even grain in highlights") && stab_needs_film(STAB_F_GRAINHL),
              "Even grain in highlights: its cap alone, 5 values, after Mist filter, page 1 Film effects (%d)", P.nrows[1]);
        delete &P;
        stab_pages &Q = *fresh();
        stab_env f = env_of(0, true, STAB_CAP_GRAINHL);
        (void)stab_build(Q, f, g_vt);
        CHECK(!Q.row[def_of(STAB_F_GRAINHL)].listed, "Even grain in highlights: no films, no row");
        delete &Q;
        stab_pages &R = *fresh();
        stab_env h = env_of(72, true, STAB_CAP_MIST);
        (void)stab_build(R, h, g_vt);
        CHECK(!R.row[def_of(STAB_F_GRAINHL)].listed, "Even grain in highlights: not without its cap");
        delete &R;
    }
    CHECK(stab_needs_film(STAB_F_STREAK) && stab_needs_film(STAB_F_MIST) && !stab_needs_film(STAB_F_LENS) &&
              !stab_needs_film(STAB_F_LIGHT) && !stab_needs_film(STAB_F_AMT),
          "stab_needs_film by field");
}
/* FILM3 8 (THIET-KE-FILM3-1217.md 4.2, 4.5): the Depth of field section - two rows on page 0, five on page 1 (dofhalf:
 * DOF quality last), with
 * its cap and the kernels made, films or not */
static void test_dof_rows(void)
{
    {
        stab_pages &P = *fresh();
        stab_env e = env_of(72, true, STAB_CAP_DOF);
        (void)stab_build(P, e, g_vt);
        CHECK(P.nrows[0] == 8 && P.nrows[1] == 13 && P.nsec[0] == 5 && P.nsec[1] == 4,
              "DOF cap: 8 + 13 rows, 5 + 4 sections (%d %d, %d %d)", P.nrows[0], P.nrows[1], P.nsec[0], P.nsec[1]);
        static const int F0[] = {STAB_F_DOF, STAB_F_DSCALE}, F1[] = {STAB_F_DSTOP, STAB_F_DFOCUS, STAB_F_DBOOST,
                                                                     STAB_F_DBOOSTAT, STAB_F_DQUAL};
        static const unsigned C0[] = {3, 8}, C1[] = {10, 11, 6, 5, 3}; /* #21 D3: Depth of field's three */
        for (int i = 0; i < 2; i++)
            CHECK(P.row[def_of(F0[i])].listed && P.row[def_of(F0[i])].count == C0[i] && STAB_DEFS[def_of(F0[i])].page == 0 &&
                      STAB_DEFS[def_of(F0[i])].section == STAB_SEC_DOF,
                  "page 0 DOF row %d", i);
        for (int i = 0; i < 5; i++)
            CHECK(P.row[def_of(F1[i])].listed && P.row[def_of(F1[i])].count == C1[i] && STAB_DEFS[def_of(F1[i])].page == 1 &&
                      STAB_DEFS[def_of(F1[i])].section == STAB_SEC_DOF,
                  "page 1 DOF row %d", i);
        CHECK(def_of(STAB_F_DOF) == def_of(STAB_F_STREAK) + 1 && def_of(STAB_F_LIGHT) == 0 &&
                  def_of(STAB_F_DSTOP) == def_of(STAB_F_LENSALL) + 1,
              "DOF rows: after the lens rows (Lighting first since P12); page 1 after All lenses");
        delete &P;
    }
    {
        stab_pages &P = *fresh();
        stab_env e = env_of(72, true, STAB_CAP_DOF);
        e.dof_ok = false;
        (void)stab_build(P, e, g_vt);
        CHECK(P.nrows[0] == 6 && P.nrows[1] == 8 && !P.row[def_of(STAB_F_DOF)].listed, "DOF not made: no rows");
        delete &P;
    }
    {
        stab_pages &P = *fresh();
        stab_env e = env_of(0, true, STAB_CAP_DOF);
        (void)stab_build(P, e, g_vt);
        CHECK(P.nrows[0] == 3 && P.nrows[1] == 5 && P.row[def_of(STAB_F_DOF)].listed, /* dofhalf: + DOF quality */
              "no films: DOF rows and Lighting (%d %d)", P.nrows[0], P.nrows[1]);
        delete &P;
    }
    {
        stab_pages &P = *fresh();
        stab_env e = env_of(72, true, 0);
        (void)stab_build(P, e, g_vt);
        CHECK(!P.row[def_of(STAB_F_DOF)].listed && !P.row[def_of(STAB_F_DBOOSTAT)].listed, "no cap: no DOF rows");
        delete &P;
    }
    CHECK(!stab_needs_film(STAB_F_DOF) && !stab_needs_film(STAB_F_DBOOSTAT) && stab_needs_film(STAB_F_MIST),
          "DOF rows need no films");
}
/* the lens lists (PC-PARITY-1217.md "TAB lens glue"): OFF + 160 lenses + one more fits a lens span, one more does not;
 * PCTAB P10: the Lens row is the PC's one list, none + every lens (161) */
static void test_lens_span(void)
{
    for (int i = 0; i < 162; i++)
    {
        std::snprintf(g_lens_text[i], sizeof(g_lens_text[i]), i == 0 ? "OFF" : "%d LENS %d", i, i);
        g_lens_s[i] = g_lens_text[i];
    }
    for (int n : {162, 163})
    {
        stab_pages &P = *fresh();
        stab_env e = env_of(72, true, STAB_CAP_LENS);
        e.names[STAB_F_LENSALL] = {g_lens_s, n > 162 ? 162 : n};
        e.names[STAB_F_LENS] = {g_lens_s, 161};
        if (n == 163) /* a list past the span: not written, the build still fine for the rest */
        {
            static const char *big[163];
            for (int i = 0; i < 163; i++)
                big[i] = i < 162 ? g_lens_s[i] : "ONE MORE";
            e.names[STAB_F_LENSALL] = {big, 163};
        }
        (void)stab_build(P, e, g_vt);
        const stab_row &r = P.row[def_of(STAB_F_LENSALL)];
        if (n == 162)
            CHECK(r.listed && r.count == 162 && P.dyn[STAB_F_LENSALL].n == 162 && P.row[def_of(STAB_F_LENS)].count == 161 &&
                      P.row[def_of(STAB_F_LENS)].listed,
                  "lens span: OFF + 160 + one fits (%u); the Lens row none + 160 (%u)", r.count,
                  P.row[def_of(STAB_F_LENS)].count);
        else
            CHECK(P.dyn[STAB_F_LENSALL].gens == 0, "lens span: 163 names are not written");
        delete &P;
    }
}
/* the third-person view (PC-PARITY-1217.md): with STAB_CAP_VIEW on page 0 in Lens after Anamorphic, films or not */
static void test_view(void)
{
    {
        stab_pages &P = *fresh();
        stab_env e = env_of(72, true, STAB_CAP_VIEW);
        (void)stab_build(P, e, g_vt);
        const stab_row &r = P.row[def_of(STAB_F_FOV)];
        CHECK(r.listed && r.count == 8 && P.nrows[0] == 7 && P.nsec[0] == 4,
              "view: listed, 8 values, page 0 has 7 rows (%d)", P.nrows[0]);
        CHECK(def_of(STAB_F_LVIEW) == def_of(STAB_F_ANA) + 1 && def_of(STAB_F_FOV) == def_of(STAB_F_LVIEW) + 1 &&
                  STAB_DEFS[def_of(STAB_F_FOV)].page == 0 && STAB_DEFS[def_of(STAB_F_FOV)].section == STAB_SEC_LENS,
              "view: page 0, Lens, after Anamorphic and the lens's own view (the PC's order)");
        CHECK(!P.row[def_of(STAB_F_LVIEW)].listed, "the view alone: no lens's own view (it needs the lens's cap too)");
        delete &P;
    }
    {
        stab_pages &P = *fresh();
        stab_env e = env_of(0, true, STAB_CAP_VIEW);
        (void)stab_build(P, e, g_vt);
        CHECK(P.row[def_of(STAB_F_FOV)].listed && P.nrows[0] == 2, "view with no films: listed beside Lighting (%d)",
              P.nrows[0]);
        delete &P;
    }
}
/* lensview (#17, THIET-KE-LENSVIEW-1218.md 8.5): The lens's own view - page 0, Lens, between Anamorphic and the
 * Third-person view; listed with the lens's cap and the view's both, films or not; the PC's three values */
static void test_lview(void)
{
    const int i = def_of(STAB_F_LVIEW);
    CHECK(i >= 0 && STAB_DEFS[i].page == 0 && STAB_DEFS[i].section == STAB_SEC_LENS && STAB_DEFS[i].kind == STAB_LIST &&
              STAB_DEFS[i].cap == (STAB_CAP_LENS | STAB_CAP_VIEW) && !std::strcmp(STAB_DEFS[i].name, "The lens's own view"),
          "the lens's own view: page 0, Lens, a list, both caps");
    CHECK(std::strstr(STAB_DEFS[i].about, "Experimental.") && std::strstr(STAB_DEFS[i].about, "Aiming still zooms.") &&
              std::strstr(STAB_DEFS[i].about, "Cinematics only: the idle cinematic camera."),
          "the lens's own view: the PC's about, and which camera Cinematics only is");
    CHECK(!stab_needs_film(STAB_F_LVIEW) && STAB_F_LVIEW == STAB_F_GRAINHL - 1 && STAB_F_SOFT == STAB_F_LVIEW - 1,
          "films or not; after car gloss's six and softlens's, before grainhl");
    for (uint32_t c : {STAB_CAP_LENS, STAB_CAP_VIEW, STAB_CAP_LENS | STAB_CAP_VIEW})
        for (int nf : {72, 0})
        {
            stab_pages &P = *fresh();
            stab_env e = env_of(nf, true, c);
            (void)stab_build(P, e, g_vt);
            const stab_row &r = P.row[i];
            const bool want = c == (STAB_CAP_LENS | STAB_CAP_VIEW);
            CHECK(r.listed == want && (!want || r.count == 3), "caps %#x films %d: listed %d, %d values", c, nf, r.listed,
                  r.count);
            delete &P;
        }
}
static void test_pages(void)
{
    // films, a lighting table, no lens cap: page 0 = The mod's lighting, Film colour, Film stock, Halation, Grain, Streak;
    // page 1 = 8 (PCTAB P12: Lighting, Film colour, Film effects, Lens; Film colour, Film effects, Extra effects)
    {
        stab_pages &P = *fresh();
        stab_env e = env_of(72, true, 0);
        (void)stab_build(P, e, g_vt);
        CHECK(P.nrows[0] == 6 && P.nrows[1] == 8, "rows a page: %d %d", P.nrows[0], P.nrows[1]);
        CHECK(P.nsec[0] == 4 && P.nsec[1] == 3, "sections a page: %d %d", P.nsec[0], P.nsec[1]);
        CHECK(!P.row[def_of(STAB_F_LENS)].listed && !P.row[def_of(STAB_F_ANA)].listed &&
                  !P.row[def_of(STAB_F_LENSALL)].listed && !P.row[def_of(STAB_F_AMT)].listed,
              "no lens rows without the cap");
        delete &P;
    }
    // no lighting table
    {
        stab_pages &P = *fresh();
        stab_env e = env_of(72, false, 0);
        (void)stab_build(P, e, g_vt);
        CHECK(P.nrows[0] == 5 && P.nsec[0] == 3 && !P.row[def_of(STAB_F_LIGHT)].listed, "no table: no Lighting row");
        delete &P;
    }
    // no films: Lighting alone on page 0, page 1 empty (no tab)
    {
        stab_pages &P = *fresh();
        stab_env e = env_of(0, true, 0);
        (void)stab_build(P, e, g_vt);
        CHECK(P.nrows[0] == 1 && P.row[def_of(STAB_F_LIGHT)].listed && P.nrows[1] == 0, "no films: Lighting only (%d %d)",
              P.nrows[0], P.nrows[1]);
        // the films arrive later: the next build lists them
        films(e, 72, 0);
        (void)stab_build(P, e, g_vt);
        CHECK(P.nrows[0] == 6 && P.nrows[1] == 8, "films read later: listed at the next build");
        delete &P;
    }
    // no films, no table: nothing at all
    {
        stab_pages &P = *fresh();
        stab_env e = env_of(0, false, 0);
        (void)stab_build(P, e, g_vt);
        CHECK(P.nrows[0] == 0 && P.nrows[1] == 0, "nothing to show: no tabs");
        delete &P;
    }
    // the lens cap: the four lens rows
    {
        stab_pages &P = *fresh();
        stab_env e = env_of(72, true, STAB_CAP_LENS);
        (void)stab_build(P, e, g_vt);
        CHECK(P.nrows[0] == 8 && P.nrows[1] == 10 && P.row[def_of(STAB_F_LENS)].count == 17 &&
                  P.row[def_of(STAB_F_LENSALL)].count == 112 && P.row[def_of(STAB_F_ANA)].count == 5,
              "lens cap: 8 + 10 rows (%d %d)", P.nrows[0], P.nrows[1]);
        delete &P;
    }
    // the lens cap without the lens's names (the module before they are wired): no lens list rows, the switch-free rest
    {
        stab_pages &P = *fresh();
        stab_env e = env_of(72, true, STAB_CAP_LENS);
        e.names[STAB_F_LENS] = {}, e.names[STAB_F_LENSALL] = {}, e.names[STAB_F_ANA] = {}, e.names[STAB_F_AMT] = {};
        (void)stab_build(P, e, g_vt);
        CHECK(P.nrows[0] == 6 && P.nrows[1] == 8 && !P.row[def_of(STAB_F_LENS)].listed && !P.row[def_of(STAB_F_AMT)].listed,
              "cap without names: no lens rows (%d %d)", P.nrows[0], P.nrows[1]);
        delete &P;
    }
    // the attributes of a list and a switch row
    {
        stab_pages &P = *fresh();
        stab_env e = env_of(72, true, 0);
        (void)stab_build(P, e, g_vt);
        const stab_row &g = P.row[def_of(STAB_F_GRAIN)];
        CHECK(g.attr.vt == g_vt && g.attr.page[0] == STAB_PAGE && g.attr.title[0] == stab_hash((uint32_t)g.name_lab) &&
                  g.attr.about[0] == stab_hash((uint32_t)g.about_lab) &&
                  g.attr.section[0] == stab_hash((uint32_t)P.sec_lab[STAB_SEC_EFFECTS]) && g.attr.section[1] == 98 &&
                  g.attr.control[0] == 2 && g.attr.control[1] == STAB_SET && g.attr.min == stab_hash(g.first) &&
                  g.attr.max == stab_hash(g.first + 7) && g.attr.step == 1,
              "grain's attributes (eight values)");
        const stab_row &l = P.row[def_of(STAB_F_LIGHT)];
        CHECK(l.attr.control[0] == 0 && l.attr.max == 0 && l.attr.section[1] == 100 && l.attr.page[0] == STAB_PAGE,
              "Lighting: a switch, the first section (PCTAB P12)");
        const stab_row &s = P.row[def_of(STAB_F_SCOL)];
        CHECK(s.attr.page[0] == STAB_PAGE + STAB_PARTS && s.attr.section[1] == 95, "streak colour on page 1, section Extra effects");
        uint32_t d[4];
        stab_desc(P, STAB_PARTS, d); /* all39d: page 1's first tab */
        CHECK(d[0] == STAB_PAGE + STAB_PARTS && d[1] == STAB_TAB + STAB_PARTS && d[2] == stab_hash((uint32_t)P.tab_lab[STAB_PARTS]) && d[3] == STAB_PANE &&
                  !std::strcmp(P.L.s[P.tab_lab[STAB_PARTS]], "WindyLighting advanced"),
              "the second tab's descriptor");
        delete &P;
    }
}

/* LENSFX (THIET-KE-LENSFX-1217.md 8.2): "Extra effects" on page 1 after Lens, before Lighting; its five rows in the PC's
 * order, each by its cap, films or not */
/* softlens (THIET-KE-SOFTLENS-1218.md 6.2, 8 C3): Lens softness right after the aberration, by its cap, films or not */
static void test_soft(void)
{
    const int i = def_of(STAB_F_SOFT);
    CHECK(i >= 0 && STAB_DEFS[i].page == 1 && STAB_DEFS[i].section == STAB_SEC_EXTRA && STAB_DEFS[i].kind == STAB_LIST &&
              STAB_DEFS[i].cap == STAB_CAP_SOFT && STAB_CAP_SOFT == 0x1000u && def_of(STAB_F_CA) == i - 1 &&
              def_of(STAB_F_VIG) == i + 1 && !std::strcmp(STAB_DEFS[i].name, "Lens softness") &&
              !std::strcmp(STAB_DEFS[i].about, "A soft, diffused picture. Not with a mist filter.") &&
              !stab_needs_film(STAB_F_SOFT),
          "Lens softness: page 1, Extra effects, between the aberration and the vignette, its cap, films or not");
    for (int nf : {72, 0})
    {
        stab_pages &P = *fresh();
        stab_env e = env_of(nf, true, STAB_CAP_SOFT);
        CHECK(stab_build(P, e, g_vt), "softness alone: build");
        const stab_row &r = P.row[i];
        CHECK(r.listed && r.count == 6 && !std::strcmp(P.L.s[r.first], "Off") && !std::strcmp(P.L.s[r.first + 5], "0.18") &&
                  !P.row[def_of(STAB_F_CA)].listed && !P.row[def_of(STAB_F_VIG)].listed,
              "films %d, STAB_CAP_SOFT alone: the row, 6 values, no LENSFX row", nf);
        delete &P;
        stab_pages &Q = *fresh();
        stab_env f = env_of(nf, true, STAB_CAP_VIG | STAB_CAP_GEO);
        CHECK(stab_build(Q, f, g_vt) && !Q.row[i].listed, "films %d, without its cap: no row", nf);
        delete &Q;
    }
}
static void test_extra(void)
{
    static const int F[5] = {STAB_F_CA, STAB_F_VIG, STAB_F_NATVIG, STAB_F_RADIAL, STAB_F_DISTORT};
    static const char *const NAME[5] = {"Chromatic aberration", "Lens vignette", "Natural vignetting", "Radial blur",
                                        "Barrel distortion"};
    CHECK(STAB_SEC_LENS < STAB_SEC_EXTRA && STAB_SEC_DOF < STAB_SEC_EXTRA && STAB_SEC_EXTRA == STAB_SEC_CARS - 1 &&
              STAB_SEC_CARS == 6 && !std::strcmp(STAB_SEC_NAMES[STAB_SEC_EXTRA], "Extra effects") && STAB_CAP_VIG == 0x40u &&
              STAB_CAP_GEO == 0x80u,
          "Extra effects: after Depth of field, before Cars (PCTAB P12), the caps WF_CAP_VIG / WF_CAP_GEO");
    for (int k = 0; k < 5; k++)
    {
        const int i = def_of(F[k]);
        CHECK(i >= 0 && STAB_DEFS[i].page == 1 && STAB_DEFS[i].section == STAB_SEC_EXTRA && STAB_DEFS[i].kind == STAB_LIST &&
                  STAB_DEFS[i].cap == (k == 1 || k == 2 ? STAB_CAP_VIG : STAB_CAP_GEO) &&
                  !std::strcmp(STAB_DEFS[i].name, NAME[k]) && (k == 0 || def_of(F[k - 1]) < i),
              "row %s: page 1, Extra effects, its cap, the PC's order", NAME[k]);
    }
    // both caps, films and a table: page 1 = 8 + 5 rows, three sections; values and the section number
    {
        stab_pages &P = *fresh();
        stab_env e = env_of(72, true, STAB_CAP_VIG | STAB_CAP_GEO);
        CHECK(stab_build(P, e, g_vt), "extra: build");
        CHECK(P.nrows[0] == 6 && P.nrows[1] == 13 && P.nsec[1] == 3, "extra: rows a page %d %d, sections %d", P.nrows[0],
              P.nrows[1], P.nsec[1]);
        const stab_row &c = P.row[def_of(STAB_F_CA)];
        CHECK(c.listed && c.count == 5 && !std::strcmp(P.L.s[c.first + 4], "2") && c.attr.page[0] == STAB_PAGE + STAB_PARTS &&
                  c.attr.section[1] == 95 && c.attr.section[0] == stab_hash((uint32_t)P.sec_lab[STAB_SEC_EXTRA]),
              "aberration: 5 values, page 1, section 95");
        const stab_row &v = P.row[def_of(STAB_F_VIG)];
        CHECK(v.listed && v.count == 5 && !std::strcmp(P.L.s[v.first + 4], "0.45"), "lens vignette: 5 values");
        CHECK(P.row[def_of(STAB_F_NATVIG)].count == 3 && P.row[def_of(STAB_F_RADIAL)].count == 4 &&
                  P.row[def_of(STAB_F_DISTORT)].count == 4,
              "natural 3, radial 4, barrel 4 values");
        CHECK(P.row[def_of(STAB_F_LIGHT)].attr.section[1] == 100, "Lighting first: 100 (PCTAB P12)");
        for (int k = 0; k < 5; k++)
        {
            const int i = def_of(F[k]);
            for (int x = 0; x < (int)P.row[i].count; x++)
                CHECK(stab_decode(P.row[i], i, stab_encode(P.row[i], i, x)) == x, "row %s value %d round trip", NAME[k], x);
        }
        delete &P;
    }
    // one cap: its rows alone
    {
        stab_pages &P = *fresh();
        stab_env e = env_of(72, true, STAB_CAP_VIG);
        (void)stab_build(P, e, g_vt);
        CHECK(P.nrows[1] == 10 && P.row[def_of(STAB_F_VIG)].listed && P.row[def_of(STAB_F_NATVIG)].listed &&
                  !P.row[def_of(STAB_F_CA)].listed && !P.row[def_of(STAB_F_RADIAL)].listed,
              "STAB_CAP_VIG: the two vignettes (%d)", P.nrows[1]);
        delete &P;
    }
    {
        stab_pages &P = *fresh();
        stab_env e = env_of(72, true, STAB_CAP_GEO);
        (void)stab_build(P, e, g_vt);
        CHECK(P.nrows[1] == 11 && P.row[def_of(STAB_F_DISTORT)].listed && !P.row[def_of(STAB_F_VIG)].listed,
              "STAB_CAP_GEO: aberration, radial, barrel (%d)", P.nrows[1]);
        delete &P;
    }
    // no films: the five rows still (they work without a film), the film's rows not
    {
        stab_pages &P = *fresh();
        stab_env e = env_of(0, true, STAB_CAP_VIG | STAB_CAP_GEO);
        (void)stab_build(P, e, g_vt);
        CHECK(P.nrows[0] == 1 && P.nrows[1] == 5 && P.nsec[1] == 1 && !P.row[def_of(STAB_F_STR)].listed,
              "no films: Lighting on page 0, Extra effects alone on page 1 (%d %d)", P.nrows[0], P.nrows[1]);
        delete &P;
    }
    // with the lens cap too: page 1 = 10 + 5
    {
        stab_pages &P = *fresh();
        stab_env e = env_of(72, true, STAB_CAP_LENS | STAB_CAP_VIG | STAB_CAP_GEO);
        (void)stab_build(P, e, g_vt);
        CHECK(P.nrows[0] == 8 && P.nrows[1] == 15, "every cap: %d %d rows", P.nrows[0], P.nrows[1]);
        delete &P;
    }
}
/* PCTAB P13 (THIET-KE-PCTAB-1217.md 2.3): every row's about is there, within 200 signs, plain ASCII, a sentence; none
 * names a value as the ViceFX pills did before the PC's words (the tab shows "Off", "Auto", "As the lens" ...) */
static void test_abouts(void)
{
    static const char *const OLD[] = {"OFF", "AUTO", "THE CHARACTER", "UDS FLARE", "OTHER", "AS LENS", "F1.4", "EVEN FINE",
                                      "WHITE 1:", "SRGB", "NEUTRAL"};
    size_t widest = 0;
    for (int i = 0; i < STAB_NDEFS; i++)
    {
        const char *a = STAB_DEFS[i].about;
        const size_t n = a ? std::strlen(a) : 0;
        const size_t max = STAB_DEFS[i].page < STAB_PG_VP ? 200 : 220; /* VPVT 1: the new pages' rows, 220 */
        widest = n > widest ? n : widest;
        CHECK(n >= 10 && n <= max && a[n - 1] == '.', "%s: about of %zu signs, a sentence", STAB_DEFS[i].name, n);
        for (size_t k = 0; k < n; k++)
            CHECK(a[k] >= 0x20 && a[k] < 0x7f, "%s: about sign %zu plain ASCII", STAB_DEFS[i].name, k);
        for (const char *o : OLD)
            CHECK(!std::strstr(a, o), "%s: about names \"%s\"", STAB_DEFS[i].name, o);
    }
    CHECK(std::strstr(STAB_DEFS[def_of(STAB_F_DSTOP)].about, "As the lens") &&
              std::strstr(STAB_DEFS[def_of(STAB_F_DSTOP)].about, "(no lens: f/1.4)") &&
              std::strstr(STAB_DEFS[def_of(STAB_F_DFOCUS)].about, "Auto: ") &&
              std::strstr(STAB_DEFS[def_of(STAB_F_FILM)].about, "Print: on cine print film; paper: on photo paper") &&
              std::strstr(STAB_DEFS[def_of(STAB_F_LENS)].about, "the favourites first") &&
              std::strstr(STAB_DEFS[def_of(STAB_F_LIGHT)].about, "Within half a second.") &&
              !std::strcmp(STAB_DEFS[def_of(STAB_F_DOF)].about, "Blurs what is in front of and behind the focus, as a real camera. "
                                                                "Cinematics only: in cutscenes and cinematic cameras, "
                                                                "everything sharp in play."),
          "the PC's abouts where they are true on the PS5 (widest %zu)", widest);
}
/* PCTAB P12 (THIET-KE-PCTAB-1217.md 2.1, 2.2, 2.5): six sections in the PC's order and names; every row on its page and
 * in its section in the PC's order (typed out here again from table 2.2); built with no cap, each cap alone and every
 * cap, films or not: a page's listed rows come in table order with section numbers that never go up (the game's sort
 * keeps that order), nsec counts the sections with a listed row, and the pool guard's sums take the larger pages */
static void test_pc_order(void)
{
    /* VPVT 1: the WindyLighting tabs' seven, then the VI-Patch tab's (the PC's six, the PS5's own) and ViceTuner's (the
     * PC's five, then Look and the PS5's own: FABLE-VPVT-PCALIGN-1219 1) */
    static const char *const SEC[21] = {"Lighting",       "Film colour",    "Film effects",  "Lens",
                                        "Depth of field", "Extra effects",  "Cars",          "Camera",
                                        "Gyro aim",       "Gore",           "World",         "Picture",
                                        "Character",      "VI-Patch on PS5", "Exposure",     "Colour",
                                        "Bloom and lens", "Sky and light",  "Distance",      "Look",
                                        "More on PS5"};
    CHECK(STAB_NSEC == 21 && STAB_SEC_CAMERA == 7 && STAB_SEC_VTEXP == 14 && STAB_SEC_VTMORE == 20,
          "twenty-one sections (%d)", STAB_NSEC);
    for (int s = 0; s < STAB_NSEC && s < 21; s++)
        CHECK(!std::strcmp(STAB_SEC_NAMES[s], SEC[s]), "section %d: \"%s\", the PC's \"%s\"", s, STAB_SEC_NAMES[s], SEC[s]);
    struct want
    {
        int page, sec;
        const char *name;
    };
    static const want W[] = {
        {0, STAB_SEC_LIGHT, "The mod's lighting"},
        {0, STAB_SEC_COLOUR, "Film colour"},
        {0, STAB_SEC_COLOUR, "Film stock or LUT"},
        {0, STAB_SEC_EFFECTS, "Halation"},
        {0, STAB_SEC_EFFECTS, "Film grain"},
        {0, STAB_SEC_LENS, "Lens"},
        {0, STAB_SEC_LENS, "Anamorphic"},
        {0, STAB_SEC_LENS, "The lens's own view"},
        {0, STAB_SEC_LENS, "Third-person view"},
        {0, STAB_SEC_LENS, "Anamorphic streak"},
        {0, STAB_SEC_DOF, "Depth of field"},
        {0, STAB_SEC_DOF, "Amount of blur"},
        {0, STAB_SEC_CARS, "Car preset"}, /* FABLE-CARPRESET: first in Cars, as the PC */
        {0, STAB_SEC_CARS, "Glossy cars"}, /* car gloss (O7 / O9): the PC's section Cars, on its Simple page */
        {0, STAB_SEC_CARS, "Gloss amount"},
        {0, STAB_SEC_CARS, "Reflection sharpness"},
        {0, STAB_SEC_CARS, "Reflection strength (Fresnel)"},
        {0, STAB_SEC_CARS, "Metallic"},
        {0, STAB_SEC_CARS, "Reach"},
        {1, STAB_SEC_COLOUR, "Film colour strength"},
        {1, STAB_SEC_COLOUR, "Film contrast"},
        {1, STAB_SEC_COLOUR, "HDR contrast"},
        {1, STAB_SEC_COLOUR, "Film exposure"},
        {1, STAB_SEC_COLOUR, "Film colour input"},
        {1, STAB_SEC_EFFECTS, "Halation strength"},
        {1, STAB_SEC_EFFECTS, "Film bloom"},
        {1, STAB_SEC_EFFECTS, "Mist filter"},
        {1, STAB_SEC_EFFECTS, "Even grain in highlights"},
        {1, STAB_SEC_EFFECTS, "Film gauge"},
        {1, STAB_SEC_LENS, "Lens amount"},
        {1, STAB_SEC_LENS, "All lenses"},
        {1, STAB_SEC_DOF, "Aperture"},
        {1, STAB_SEC_DOF, "Focus"},
        {1, STAB_SEC_DOF, "Bokeh boost"},
        {1, STAB_SEC_DOF, "Boost threshold"},
        {1, STAB_SEC_DOF, "DOF quality"}, /* dofhalf: PS5 only (the PC has no row); the ViceFX menu's ADVANCED · LENS */
        {1, STAB_SEC_EXTRA, "Streak strength"},
        {1, STAB_SEC_EXTRA, "Streak colour"},
        {1, STAB_SEC_EXTRA, "Chromatic aberration"},
        {1, STAB_SEC_EXTRA, "Lens softness"},
        {1, STAB_SEC_EXTRA, "Lens vignette"},
        {1, STAB_SEC_EXTRA, "Natural vignetting"},
        {1, STAB_SEC_EXTRA, "Radial blur"},
        {1, STAB_SEC_EXTRA, "Barrel distortion"},
        {1, STAB_SEC_EXTRA, "Exposure (EV)"}, /* O17: last */
    };
    int wl = 0; /* the WindyLighting tabs' rows: the table's first (VPVT's pages come after) */
    while (wl < STAB_NDEFS && STAB_DEFS[wl].page < STAB_PG_VP)
        wl++;
    for (int i = wl; i < STAB_NDEFS; i++)
        CHECK(STAB_DEFS[i].page >= STAB_PG_VP, "row %d \"%s\": a WindyLighting row after VPVT's", i, STAB_DEFS[i].name);
    CHECK(N(W) == wl, "%d WindyLighting rows, the PC's table %d", wl, N(W));
    for (int i = 0; i < wl && i < N(W); i++)
        CHECK(STAB_DEFS[i].page == W[i].page && STAB_DEFS[i].section == W[i].sec && !std::strcmp(STAB_DEFS[i].name, W[i].name),
              "row %d: \"%s\" page %d section %d, want \"%s\" %d %d", i, STAB_DEFS[i].name, STAB_DEFS[i].page,
              STAB_DEFS[i].section, W[i].name, W[i].page, W[i].sec);
    const uint32_t ALL = STAB_CAP_LENS | STAB_CAP_DOF | STAB_CAP_INPUT | STAB_CAP_HALSTR | STAB_CAP_MIST | STAB_CAP_VIG |
                         STAB_CAP_GEO | STAB_CAP_GRAINHL | STAB_CAP_VIEW | STAB_CAP_CARS | STAB_CAP_EV | STAB_CAP_SOFT;
    for (uint32_t c : {0u, STAB_CAP_LENS, STAB_CAP_DOF, STAB_CAP_INPUT, STAB_CAP_HALSTR, STAB_CAP_MIST, STAB_CAP_VIG,
                       STAB_CAP_GEO, STAB_CAP_GRAINHL, STAB_CAP_VIEW, STAB_CAP_CARS, STAB_CAP_EV, STAB_CAP_SOFT, ALL,
                       STAB_CAP_VP, ALL | STAB_CAP_VP | STAB_CAP_NOCLOTH, STAB_CAP_VT,
                       ALL | STAB_CAP_VP | STAB_CAP_NOCLOTH | STAB_CAP_VT})
        for (int nf : {72, 0})
            for (bool light : {true, false})
            {
                stab_pages &P = *fresh();
                stab_env e = env_of(nf, light, c);
                (void)stab_build(P, e, g_vt);
                for (int p = 0; p < STAB_NPAGES; p++)
                {
                    uint32_t last = 101u;
                    int rows = 0, secs = 0;
                    bool seen[STAB_NSEC] = {};
                    for (int i = 0; i < STAB_NDEFS; i++)
                    {
                        if (STAB_DEFS[i].page != p || !P.row[i].listed)
                            continue;
                        const uint32_t s = P.row[i].attr.section[1];
                        CHECK(s <= last && s == 100u - STAB_DEFS[i].section, "caps %#x films %d page %d row %s: section %u after %u",
                              c, nf, p, STAB_DEFS[i].name, s, last);
                        last = s, rows++;
                        if (!seen[STAB_DEFS[i].section])
                            seen[STAB_DEFS[i].section] = true, secs++;
                    }
                    CHECK(P.nrows[p] == rows && P.nsec[p] == secs, "caps %#x films %d page %d: %d rows %d sections (%d %d)", c,
                          nf, p, P.nrows[p], P.nsec[p], rows, secs);
                }
                if (c == ALL && nf > 0 && light)
                {
                    /* O17 + grainhl (all38b) + softlens: page 1 has Exposure (EV), Even grain in highlights and Lens
                     * softness too, dofhalf DOF quality - 26 rows (the console's pool, 80 places at 2 a row as measured
                     * 12-18: 26 x 2 + 5 + 16 = 73); lensview #17: page 0 has The lens's own view - 18 rows */
                    CHECK(P.nrows[0] == 19 && P.nsec[0] == 6 && P.nrows[1] == 26 && P.nsec[1] == 5,
                          "every cap: 19 rows in 6 sections (car gloss with Car preset, lensview), 26 in 5 (%d %d, %d %d)", P.nrows[0], P.nsec[0], P.nrows[1],
                          P.nsec[1]);
                    /* all39e: back to 2 a row (all39d's console log: ours take 1 a row) */
                    CHECK(stab_page_need(P.nrows[1], P.nsec[1], STAB_PER_ROW_START) == 26u * 2u + 5u + 16u &&
                              stab_page_fits(80u, 0u, P.nrows[1], P.nsec[1], STAB_PER_ROW_START) &&
                              !stab_page_fits(72u, 0u, P.nrows[1], P.nsec[1], STAB_PER_ROW_START) &&
                              stab_page_fits(73u, 0u, P.nrows[1], P.nsec[1], STAB_PER_ROW_START) &&
                              !stab_page_fits(80u, 0u, P.nrows[1], P.nsec[1], 4u),
                          "the pool guard: 26 rows in 5 sections need 73 places at 2 a row (the console's 80), 125 at 4");
                }
                delete &P;
            }
}
/* PCTAB P2 (THIET-KE-PCTAB-1217.md 1.2, 1.4): each tab row's names are the PC's, letter for letter and in order - typed
 * here again from the PC's rows file (settings_tab_rows.rs, English), not taken from wf_words.h */
struct pc_golden
{
    int field;
    const char *w[16]; /* nullptr ends (O17: Exposure (EV) has 13) */
};
static const pc_golden PC_GOLDEN[] = {
    {STAB_F_STR, {"30 %", "50 %", "70 %", "85 %", "100 %"}},
    {STAB_F_CON, {"0 %", "25 %", "50 %", "75 %", "100 %"}},
    {STAB_F_HDR, {"70 %", "80 %", "85 %", "90 %", "100 %"}},
    {STAB_F_EI, {"-1 EV", "-2/3 EV", "-1/3 EV", "0", "+1/3 EV", "+2/3 EV", "+1 EV", "+4/3 EV", "+5/3 EV", "+2 EV"}},
    {STAB_F_INPUT, {"sRGB", "Neutral"}},
    {STAB_F_HAL, {"Off", "Wide", "Tight", "Wrap", "Lab"}}, /* the PC's five (P8: Wrap, LENSFX 7.3) */
    {STAB_F_HALSTR, {"0.25", "0.5", "0.75", "1", "1.5", "2", "3"}},
    {STAB_F_BLOOM, {"Off", "Low", "Normal", "Strong", "Lab"}},
    {STAB_F_GRAINHL, {"Kept", "25 %", "50 %", "75 %", "100 %"}},
    {STAB_F_MIST, {"Off", "White 1/8", "White 1/4", "White 1/2", "White 1", "Black 1/8", "Black 1/4", "Black 1/2", "Black 1"}},
    {STAB_F_GRAIN, {"Off", "Fine", "Normal", "Strong", "Even, fine", "Even, normal", "Even, strong", "Lab"}},
    {STAB_F_STREAK, {"Off", "Short", "Normal", "Long", "Lens flare, UDS style"}},
    {STAB_F_GAUGE, {"8 mm", "16 mm", "35 mm", "65 mm"}},
    {STAB_F_ANA, {"Off", "1.33x", "1.5x", "1.8x", "2x"}},
    {STAB_F_FOV, {"70 %", "80 %", "90 %", "100 %", "110 %", "120 %", "130 %", "140 %"}},
    {STAB_F_AMT, {"25 %", "50 %", "75 %", "100 %", "150 %", "200 %"}},
    {STAB_F_DOF, {"Off", "Cinematics only", "Whole game"}}, /* #21 D3: the index the file's 0 / 1 / 2 */
    {STAB_F_DSTOP, {"As the lens", "f/0.95", "f/1.4", "f/2", "f/2.8", "f/4", "f/5.6", "f/8", "f/11", "f/16"}},
    {STAB_F_DFOCUS, {"Auto", "The character", "1 m", "1.5 m", "2 m", "3 m", "5 m", "8 m", "12 m", "20 m", "50 m"}},
    {STAB_F_DSCALE, {"0.5", "1", "1.5", "2", "2.5", "3", "4", "6"}},
    {STAB_F_DBOOST, {"Off", "1", "2", "3", "4", "6"}},
    {STAB_F_DBOOSTAT, {"0.1", "0.3", "0.5", "1", "2"}},
    {STAB_F_SSTR, {"0.25", "0.5", "1", "1.5", "2", "3"}},
    {STAB_F_SCOL, {"Blue", "The light's", "Amber"}},
    {STAB_F_CA, {"Off", "0.25", "0.5", "1", "2"}},
    {STAB_F_VIG, {"Off", "0.25", "0.30", "0.35", "0.45"}},
    {STAB_F_NATVIG, {"Off", "0.5", "1"}},
    {STAB_F_RADIAL, {"Off", "0.1", "0.25", "0.5"}},
    {STAB_F_DISTORT, {"Off", "0.03", "0.06", "0.1"}},
    {STAB_F_SOFT, {"Off", "0.08", "0.10", "0.12", "0.15", "0.18"}}, /* softlens: the PC's six */
    {STAB_F_CGPRESET, {"Off", "Glossy", "Very glossy", "Mirror", "INI", "Custom", "Params file"}}, /* car_gloss_preset */
    {STAB_F_CGMODE, {"Off", "Glossy", "Very glossy", "Mirror"}}, /* car gloss: settings_tab_rows.rs section Cars */
    {STAB_F_CGAMT, {"As the mode", "25 %", "50 %", "75 %", "100 %"}},
    {STAB_F_CGSMOOTH, {"As the mode", "0.85", "0.9", "0.94", "0.97", "0.99"}},
    {STAB_F_CGFRES, {"As the mode", "0.04", "0.08", "0.12", "0.16", "0.25", "0.35", "0.5"}},
    {STAB_F_CGMETAL, {"As the mode", "0", "0.2", "0.4", "0.6", "0.8", "1"}},
    {STAB_F_CGREACH, {"As the mode", "Glossy parts only", "Medium", "Wide", "Widest"}},
    {STAB_F_LVIEW, {"Off", "Cinematics only", "Whole game"}}, /* #17: lens_view's three */
    {STAB_F_EV, {"-2.0", "-1.5", "-1.0", "-0.75", "-0.5", "-0.25", "0.0", "+0.25", "+0.5", "+0.75", "+1.0", "+1.5", "+2.0"}},
};
static void test_pc_words(void)
{
    stab_pages &P = *fresh();
    stab_env e = env_of(72, true, STAB_CAP_LENS | STAB_CAP_DOF | STAB_CAP_INPUT | STAB_CAP_HALSTR | STAB_CAP_MIST |
                                      STAB_CAP_VIG | STAB_CAP_GEO | STAB_CAP_GRAINHL | STAB_CAP_VIEW | STAB_CAP_CARS | STAB_CAP_EV |
                                      STAB_CAP_SOFT);
    CHECK(stab_build(P, e, g_vt), "PC words: build");
    bool seen[STAB_NF] = {};
    for (const pc_golden &G : PC_GOLDEN)
    {
        int n = 0;
        while (n < 16 && G.w[n])
            n++;
        const int i = def_of(G.field);
        CHECK(i >= 0 && !seen[G.field], "field %d: one row, one golden list", G.field);
        if (i < 0)
            continue;
        seen[G.field] = true;
        const stab_row &r = P.row[i];
        CHECK(r.listed && (int)r.count == n && e.names[G.field].n == n, "%s: %u values listed, the PC has %d", STAB_DEFS[i].name,
              r.count, n);
        for (int k = 0; k < n && k < (int)r.count; k++)
            CHECK(!std::strcmp(P.L.s[r.first + (uint32_t)k], G.w[k]) && !std::strcmp(e.names[G.field].s[k], G.w[k]),
                  "%s value %d: \"%s\", the PC's \"%s\"", STAB_DEFS[i].name, k, P.L.s[r.first + (uint32_t)k], G.w[k]);
        for (int k = 0; k < n; k++) /* the game's own font draws any ASCII; the PC's words are ASCII */
            for (const char *q = G.w[k]; *q; q++)
                CHECK(*q >= 0x20 && *q < 0x7f, "%s value %d: plain ASCII", STAB_DEFS[i].name, k);
    }
    delete &P;
}
/* car gloss (O7 / O9, FABLE-CGROWS-DESIGN.md 1): six rows on page 0 in their own last section "Cars", only with
 * STAB_CAP_CARS, films or not; the mode's about names the chord and the game's own reflections */
static void test_cars(void)
{
    static const int F[7] = {STAB_F_CGPRESET, STAB_F_CGMODE, STAB_F_CGAMT, STAB_F_CGSMOOTH, STAB_F_CGFRES, STAB_F_CGMETAL, STAB_F_CGREACH};
    CHECK(STAB_SEC_CARS == STAB_SEC_CAMERA - 1 && !std::strcmp(STAB_SEC_NAMES[STAB_SEC_CARS], "Cars") && STAB_CAP_CARS == 0x200u,
          "Cars: the WindyLighting tabs' last section (VPVT's come after), its cap WF_CAP_CARS");
    for (int k = 0; k < 7; k++)
    {
        const int i = def_of(F[k]);
        CHECK(i >= 0 && STAB_DEFS[i].page == 0 && STAB_DEFS[i].section == STAB_SEC_CARS && STAB_DEFS[i].cap == STAB_CAP_CARS &&
                  STAB_DEFS[i].kind == STAB_LIST && !stab_needs_film(F[k]) && (k == 0 || def_of(F[k - 1]) == i - 1),
              "car row %d: page 0, Cars, its cap, no film needed, in order", k);
    }
    const char *a = STAB_DEFS[def_of(STAB_F_CGMODE)].about;
    CHECK(std::strstr(a, "R3 + D-pad Up") && std::strstr(a, "the game's own") && std::strstr(a, "Kept across launches"),
          "Glossy cars: the chord, the game's reflections, kept across launches");
    const char *pa = STAB_DEFS[def_of(STAB_F_CGPRESET)].about;
    CHECK(std::strstr(pa, "INI") && std::strstr(pa, "Custom") && std::strstr(pa, "Params file") && std::strlen(pa) <= 200,
          "Car preset: its about names INI, Custom and Params file");
    for (bool films : {true, false})
    {
        stab_pages &P = *fresh();
        stab_env e = env_of(films ? 72 : 0, true, STAB_CAP_CARS);
        (void)stab_build(P, e, g_vt);
        int n = 0;
        for (int k = 0; k < 7; k++)
            n += P.row[def_of(F[k])].listed;
        const stab_row &m = P.row[def_of(STAB_F_CGMODE)], &r = P.row[def_of(STAB_F_CGREACH)];
        CHECK(n == 7 && P.row[def_of(STAB_F_CGPRESET)].count == 7 && m.count == 4 && r.count == 5 && m.attr.section[1] == 100u - STAB_SEC_CARS &&
                  !std::strcmp(P.L.s[r.first + 1], "Glossy parts only"),
              "STAB_CAP_CARS films %d: the seven listed, section %u", films, m.attr.section[1]);
        for (int k = 0; k < 7; k++)
        {
            const int i = def_of(F[k]);
            for (int x = 0; x < (int)P.row[i].count; x++)
                CHECK(stab_decode(P.row[i], i, stab_encode(P.row[i], i, x)) == x, "car row %d value %d round trip", k, x);
        }
        delete &P;
        stab_pages &Q = *fresh();
        stab_env f = env_of(films ? 72 : 0, true, 0);
        (void)stab_build(Q, f, g_vt);
        n = 0;
        for (int k = 0; k < 7; k++)
            n += Q.row[def_of(F[k])].listed;
        CHECK(n == 0, "no STAB_CAP_CARS: no car row (%d)", n);
        delete &Q;
    }
}
/* O17 (THIET-KE-EV-1218.md 6): Exposure (EV) the last row, in Extra effects on page 1, with STAB_CAP_EV alone, films or
 * not; its 13 labels with "0.0" in the middle; no row without the cap */
static void test_ev_row(void)
{
    const int i = def_of(STAB_F_EV);
    CHECK((i == STAB_NDEFS - 1 || STAB_DEFS[i + 1].page >= STAB_PG_VP) && STAB_DEFS[i].page == 1 &&
              STAB_DEFS[i].section == STAB_SEC_EXTRA && STAB_DEFS[i].cap == STAB_CAP_EV && STAB_CAP_EV == 0x400u &&
              !stab_needs_film(STAB_F_EV),
          "Exposure (EV): the WindyLighting tabs' last row, page 1, Extra effects, its cap, films or not");
    for (int nf : {72, 0})
    {
        stab_pages &P = *fresh();
        stab_env e = env_of(nf, true, STAB_CAP_EV);
        CHECK(stab_build(P, e, g_vt), "ev, films %d: build", nf);
        const stab_row &r = P.row[i];
        CHECK(r.listed && r.count == 13 && !std::strcmp(P.L.s[r.first], "-2.0") && !std::strcmp(P.L.s[r.first + 6], "0.0") &&
                  !std::strcmp(P.L.s[r.first + 12], "+2.0"),
              "ev, films %d: listed, 13 values (%u)", nf, r.count);
        delete &P;
        stab_pages &Q = *fresh();
        stab_env f = env_of(nf, true, STAB_CAP_VIG | STAB_CAP_GEO);
        (void)stab_build(Q, f, g_vt);
        CHECK(!Q.row[i].listed, "ev, films %d: no row without STAB_CAP_EV", nf);
        delete &Q;
    }
}
/* G1 (THIET-KE-FILMOFF-1218.md 5): the film's effects run with the film colour OFF too - no about says otherwise; their
 * rows still need films.json (the effects' rooms come with it) */
static void test_filmoff_abouts(void)
{
    for (int i = 0; i < STAB_NDEFS; i++)
        CHECK(!std::strstr(STAB_DEFS[i].about, "nly with a film"), "%s: about says only with a film", STAB_DEFS[i].name);
    for (int f : {STAB_F_HAL, STAB_F_GRAIN, STAB_F_STREAK, STAB_F_MIST})
        CHECK(stab_needs_film(f) && std::strstr(STAB_DEFS[def_of(f)].about, "With or without a film colour."),
              "%s: needs films.json, works with or without a film colour", STAB_DEFS[def_of(f)].name);
    /* Film bloom: the PC's words alone (G9, 99a1710), without the film-ON sentence */
    CHECK(stab_needs_film(STAB_F_BLOOM) && !std::strcmp(STAB_DEFS[def_of(STAB_F_BLOOM)].about,
                                                        "A soft glow in the light's own colour, on top of the game's own bloom."),
          "Film bloom: the PC's about");
}
static void test_getter(void)
{
    stab_pages &P = *fresh();
    stab_env e = env_of(72, true, 0);
    (void)stab_build(P, e, g_vt);
    const stab_ids k = {5, 10, 11, 4, 1, 13, 21, 22, 23};
    const stab_row &g = P.row[def_of(STAB_F_GRAIN)];
    CHECK(stab_attr_get(&g.attr, 5, k) == g.attr.page && stab_attr_get(&g.attr, 10, k) == g.attr.title &&
              stab_attr_get(&g.attr, 11, k) == g.attr.about && stab_attr_get(&g.attr, 4, k) == g.attr.section &&
              stab_attr_get(&g.attr, 1, k) == g.attr.control && stab_attr_get(&g.attr, 13, k) == g.attr.page &&
              stab_attr_get(&g.attr, 21, k) == &g.attr.min && stab_attr_get(&g.attr, 22, k) == &g.attr.max &&
              stab_attr_get(&g.attr, 23, k) == &g.attr.step,
          "every id its field");
    CHECK(stab_attr_get(&g.attr, 0, k) == nullptr && stab_attr_get(&g.attr, 99, k) == nullptr, "id 0 and unknown: null");
    const stab_row &l = P.row[def_of(STAB_F_LIGHT)];
    CHECK(stab_attr_get(&l.attr, 21, k) == nullptr && stab_attr_get(&l.attr, 23, k) == nullptr, "a switch has no range");
    const stab_ids z = {};
    CHECK(stab_attr_get(&g.attr, 0, z) == nullptr, "ids not set: nothing matches");
    delete &P;
}

static void test_values(void)
{
    stab_pages &P = *fresh();
    stab_env e = env_of(72, true, 0);
    (void)stab_build(P, e, g_vt);
    for (int i = 0; i < STAB_NDEFS; i++)
    {
        const stab_row &r = P.row[i];
        if (!r.listed)
            continue;
        const int n = stab_field_n(P, r, i);
        for (int k = 0; k < n; k++)
            CHECK(stab_decode(r, i, stab_encode(r, i, k)) == k, "row %d value %d round trip", i, k);
        if (STAB_DEFS[i].kind != STAB_SWITCH)
        {
            CHECK(stab_decode(r, i, stab_hash(r.first + r.count)) == -1, "row %d: past the last value", i);
            CHECK(stab_decode(r, i, stab_hash(r.first) - 1) == -1, "row %d: before the first", i);
            CHECK(stab_decode(r, i, 0) == -1 && stab_decode(r, i, 0xFFFFFFFFu) == -1, "row %d: junk", i);
        }
        else
            CHECK(stab_decode(r, i, 0x100u) == 0 && stab_decode(r, i, 0x101u) == 1, "row %d: a switch reads its byte", i);
    }
    delete &P;
}

static stab_vals vals0(void)
{
    stab_vals v{};
    v.v[STAB_F_ON] = 1, v.v[STAB_F_FILM] = 58, v.v[STAB_F_HAL] = 2, v.v[STAB_F_GRAIN] = 1, v.v[STAB_F_STREAK] = 0;
    v.v[STAB_F_LIGHT] = 1, v.v[STAB_F_STR] = 4, v.v[STAB_F_CON] = 2, v.v[STAB_F_HDR] = 2, v.v[STAB_F_EI] = 3;
    v.v[STAB_F_GAUGE] = 2, v.v[STAB_F_SSTR] = 2;
    return v;
}
static void test_sync(void)
{
    stab_pages &P = *fresh();
    stab_env e = env_of(72, true, 0);
    (void)stab_build(P, e, g_vt);
    stab_vals v = vals0();
    const stab_hold ok = {true};
    stab_sync_out o;
    // the first sync puts every word
    stab_sync_rows(P, v, ok, o);
    CHECK(o.taken == 0 && o.refreshed == 14, "first sync: 14 words put (%d)", o.refreshed);
    const int G = def_of(STAB_F_GRAIN), F = def_of(STAB_F_FILM), ON = def_of(STAB_F_ON), L = def_of(STAB_F_LIGHT),
              EIr = def_of(STAB_F_EI);
    CHECK(P.row[G].value == stab_encode(P.row[G], G, 1) && P.row[ON].value == 1 && P.row[F].value == stab_encode(P.row[F], F, 58),
          "the words hold the picks");
    stab_sync_rows(P, v, ok, o);
    CHECK(o.taken == 0 && o.refreshed == 0 && o.refused == 0, "nothing changed: nothing moves");
    // the game changes Grain
    P.row[G].value = stab_encode(P.row[G], G, 3);
    stab_sync_rows(P, v, ok, o);
    CHECK(o.taken == 1 && v.v[STAB_F_GRAIN] == 3 && o.refreshed == 0 && o.last_row == G && o.last_from == 1 && o.last_to == 3,
          "game pick: grain 1 -> 3");
    // the menu changes EI
    v.v[STAB_F_EI] = 5;
    stab_sync_rows(P, v, ok, o);
    CHECK(o.taken == 0 && o.refreshed == 1 && P.row[EIr].value == stab_encode(P.row[EIr], EIr, 5), "menu pick: one word refreshed");
    // the game picks the streak's fifth value, UDS FLARE (THIET-KE-FLARE-1217.md 3.3), and back
    {
        const int S = def_of(STAB_F_STREAK);
        CHECK(P.row[S].count == 5, "Anamorphic streak: five values (%u)", P.row[S].count);
        P.row[S].value = stab_encode(P.row[S], S, 4);
        stab_sync_rows(P, v, ok, o);
        CHECK(o.taken == 1 && v.v[STAB_F_STREAK] == 4 && o.last_row == S && o.last_to == 4, "game pick: streak UDS FLARE");
        P.row[S].value = stab_encode(P.row[S], S, 0);
        stab_sync_rows(P, v, ok, o);
        CHECK(o.taken == 1 && v.v[STAB_F_STREAK] == 0 && o.refreshed == 0, "game pick: streak back to OFF");
    }
    // both, on different rows
    v.v[STAB_F_HAL] = 0;
    P.row[G].value = stab_encode(P.row[G], G, 0);
    stab_sync_rows(P, v, ok, o);
    CHECK(o.taken == 1 && o.refreshed == 1 && v.v[STAB_F_GRAIN] == 0 && v.v[STAB_F_HAL] == 0, "both, different rows: both hold");
    // both, the same row: the game's wins
    v.v[STAB_F_GRAIN] = 2;
    P.row[G].value = stab_encode(P.row[G], G, 1);
    stab_sync_rows(P, v, ok, o);
    CHECK(v.v[STAB_F_GRAIN] == 1 && P.row[G].value == stab_encode(P.row[G], G, 1), "the same row: the game's pick wins");
    // a junk word is refused and put back
    P.row[G].value = 0x1234;
    stab_sync_rows(P, v, ok, o);
    CHECK(o.refused == 1 && v.v[STAB_F_GRAIN] == 1 && P.row[G].value == stab_encode(P.row[G], G, 1), "junk: refused, put back");
    // the Lighting row while the lighting cannot switch: refused, put back
    P.row[L].value = 0;
    const stab_hold no = {false};
    stab_sync_rows(P, v, no, o);
    CHECK(o.refused == 1 && o.light == -1 && P.row[L].value == 1 && v.v[STAB_F_LIGHT] == 1, "Lighting blocked: put back");
    P.row[L].value = 0;
    stab_sync_rows(P, v, ok, o);
    CHECK(o.light == 0 && v.v[STAB_F_LIGHT] == 0, "Lighting: the game's pick reported");
    // a switch's other bytes do not count
    P.row[ON].value = 0x0101u;
    stab_sync_rows(P, v, ok, o);
    CHECK(o.taken == 0 && v.v[STAB_F_ON] == 1, "a switch: only its low byte");
    // a film picked turns the film on
    v.v[STAB_F_ON] = 0;
    stab_sync_rows(P, v, ok, o);
    CHECK((P.row[ON].value & 0xFF) == 0, "film off: the switch word follows");
    P.row[F].value = stab_encode(P.row[F], F, 10);
    stab_sync_rows(P, v, ok, o);
    CHECK(v.v[STAB_F_FILM] == 10 && v.v[STAB_F_ON] == 1 && (P.row[ON].value & 0xFF) == 1, "a film picked: on, the switch shows it");
    // off keeps the pick
    P.row[ON].value = 0;
    stab_sync_rows(P, v, ok, o);
    CHECK(v.v[STAB_F_ON] == 0 && v.v[STAB_F_FILM] == 10 && P.row[F].value == stab_encode(P.row[F], F, 10), "off keeps the film");
    // a game write landing between the two steps is kept: simulate by a word the sync cannot have seen
    {
        stab_pages &Q = *fresh();
        (void)stab_build(Q, e, g_vt);
        stab_vals w = vals0();
        stab_sync_rows(Q, w, ok, o);
        // the menu moves grain; the game writes grain at the same time AFTER step 1 read it: CAS must fail
        w.v[STAB_F_GRAIN] = 2;
        const uint32_t before = Q.row[G].value;
        Q.row[G].applied = before;
        // emulate: step 1 sees 'before', then the game writes 3 before step 2's CAS
        uint32_t expect = before;
        Q.row[G].value = stab_encode(Q.row[G], G, 3);
        const bool cas = __atomic_compare_exchange_n(&Q.row[G].value, &expect, stab_encode(Q.row[G], G, 2), false,
                                                     __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE);
        CHECK(!cas && Q.row[G].value == stab_encode(Q.row[G], G, 3), "a late game write survives the compare-exchange");
        stab_sync_rows(Q, w, ok, o);
        CHECK(w.v[STAB_F_GRAIN] == 3, "... and the next sync takes it");
        delete &Q;
    }
    // a film index past a shorter list is not valid
    films(e, 10, 7);
    (void)stab_build(P, e, g_vt);
    CHECK(stab_decode(P.row[F], F, stab_hash(P.row[F].first + 20)) == -1, "past a shorter list: not valid");
    // put_all: every listed word from the picks
    v = vals0();
    v.v[STAB_F_FILM] = 3;
    CHECK(stab_put_all(P, v) == 14 && P.row[F].value == stab_encode(P.row[F], F, 3) && P.row[F].applied == P.row[F].value,
          "put_all");
    delete &P;
}

static void test_tab_fill(void)
{
    uint8_t o[0x40];
    std::memset(o, 0xAA, sizeof(o));
    const uint32_t d[4] = {STAB_PAGE, STAB_TAB, STAB_LABELS + 3, STAB_PANE};
    stab_tab_fill(o, 0x1122334455667788ull, 0x99AABBCCDDEEFF00ull, d, true);
    uint64_t q0, q10, q18;
    uint32_t w20, dd[4];
    std::memcpy(&q0, o, 8), std::memcpy(&q10, o + 0x10, 8), std::memcpy(&q18, o + 0x18, 8), std::memcpy(&w20, o + 0x20, 4);
    std::memcpy(dd, o + 0x28, 16);
    CHECK(q0 == 0x1122334455667788ull && q10 == 0x99AABBCCDDEEFF00ull && q18 == 0 && w20 == 0 && o[0x24] == 0 &&
              !std::memcmp(dd, d, 16) && o[0x38] == 1,
          "the tab object's fields");
    CHECK(o[0x08] == 0xAA && o[0x25] == 0xAA && o[0x39] == 0xAA, "the ctor's own bytes untouched");
    stab_tab_fill(o, 1, 2, d, false);
    CHECK(o[0x38] == 0, "not selected");
}

// all39d: a page into tabs that fit the game's row pool (80 places, 4 a row: console 12-20)
static void test_tabs(void)
{
    const uint32_t ALL = STAB_CAP_LENS | STAB_CAP_DOF | STAB_CAP_INPUT | STAB_CAP_HALSTR | STAB_CAP_MIST | STAB_CAP_VIG |
                         STAB_CAP_GEO | STAB_CAP_GRAINHL | STAB_CAP_VIEW | STAB_CAP_CARS | STAB_CAP_EV | STAB_CAP_SOFT |
                         STAB_CAP_VP | STAB_CAP_VT;
    const uint32_t CAPS[] = {0u, ALL};
    for (uint32_t caps : CAPS)
    {
        stab_pages &P = *fresh();
        stab_env e = env_of(72, true, caps);
        CHECK(stab_build(P, e, g_vt), "tabs: build (caps %#x)", caps);
        for (int p = 0; p < STAB_NPAGES; p++)
        {
            const int a = P.tab_rows[p * STAB_PARTS], b = P.tab_rows[p * STAB_PARTS + 1];
            CHECK(a + b == P.nrows[p], "page %d: its tabs hold its %d rows (%d + %d)", p, P.nrows[p], a, b);
            CHECK(P.nrows[p] > STAB_TAB_ROWS ? b > 0 && a >= b && a - b <= 1 : b == 0,
                  "page %d: one tab up to %d rows, else two halves (%d %d)", p, STAB_TAB_ROWS, a, b);
            for (int k = 0; k < STAB_PARTS; k++)
            {
                const int t = p * STAB_PARTS + k;
                CHECK(P.tab_rows[t] <= STAB_TAB_ROWS && P.tab_sec[t] <= P.nsec[p] + 1 &&
                          (P.tab_rows[t] == 0 || stab_page_fits(80, 0, P.tab_rows[t], P.tab_sec[t], STAB_PER_ROW_START)),
                      "tab %d: %d rows %d sections fit the pool of 80 at %u a row", t, P.tab_rows[t], P.tab_sec[t],
                      STAB_PER_ROW_START);
            }
        }
        int last_tab = -1, last_page = -1;
        for (int i = 0; i < STAB_NDEFS; i++)
        {
            const stab_row &r = P.row[i];
            if (!r.listed)
                continue;
            const int p = STAB_DEFS[i].page;
            CHECK(r.tab / STAB_PARTS == p && r.attr.page[0] == STAB_PAGE + r.tab,
                  "row %d \"%s\": on a tab of its page (%d)", i, STAB_DEFS[i].name, r.tab);
            CHECK(p != last_page || r.tab >= last_tab, "row %d: the page's rows keep their order across its tabs", i);
            last_tab = r.tab, last_page = p;
        }
        delete &P;
    }
    {
        stab_pages &P = *fresh();
        stab_env e = env_of(72, true, ALL);
        (void)stab_build(P, e, g_vt);
        int tabs = 0;
        for (int t = 0; t < STAB_NTABS; t++)
            tabs += P.tab_rows[t] > 0;
        CHECK(tabs == STAB_NPAGES && P.tab_rows[1] == 0 && P.tab_rows[0] == P.nrows[0] &&
                  !std::strcmp(P.L.s[P.tab_lab[1]], "WindyLighting 2"),
              "every cap: each page one tab, as the PC's (WindyLighting %d rows)", P.nrows[0]);
        std::printf("stab_test: every cap: %d tabs:", tabs);
        for (int t = 0; t < STAB_NTABS; t++)
            std::printf(" %d/%d", P.tab_rows[t], P.tab_sec[t]);
        std::printf("\n");
        delete &P;
    }
}

static void test_pool(void)
{
    CHECK(!stab_pool_sane(0, 80, 0) && !stab_pool_sane(1, 0, 0) && !stab_pool_sane(1, 80, 81) && stab_pool_sane(1, 80, 80),
          "bad reads");
    CHECK(stab_page_need(6, 3, 4) == 6 * 4 + 3 + STAB_POOL_MARGIN, "page need");
    CHECK(stab_page_fits(1024, 0, 8, 2, 4) && !stab_page_fits(80, 40, 8, 2, 4) && !stab_page_fits(80, 90, 1, 1, 1),
          "page fits");
    CHECK(stab_row_fits(100, 80, 4) && !stab_row_fits(100, 81, 4) && !stab_row_fits(10, 20, 1), "row fits");
    CHECK(stab_per_row(100, 100 + 3 + 6 * 3, 6, 3, 4) == 3, "per row: 3 measured, no + 1 (all39d) (%u)", stab_per_row(100, 121, 6, 3, 4));
    CHECK(stab_per_row(0, 77, 19, 1, 4) == 4, "per row: the game's Graphics page, 19 rows 1 section 77 places -> 4");
    CHECK(stab_per_row(100, 101, 6, 3, 4) == 2, "never below 2");
    CHECK(stab_per_row(100, 90, 6, 3, 4) == 4 && stab_per_row(0, 10, 0, 0, 4) == 4, "nonsense: keep the old figure");
}

// #37 L3 (THIET-KE-PCTAB-1217 4.6, 4.7): the lens picture card over the tab (stab_card.h) - about label -> row ->
// pictured; names, values and sections are no news; a collect hides until the next ask; the pool's hide rule
static void test_card(void)
{
    int pictured = 0;
    for (int f = 0; f < STAB_NF; f++)
        pictured += stab_card_kind(f) >= 0;
    CHECK(pictured == 10 && stab_card_kind(STAB_F_LENS) == WLP_K_LENS && stab_card_kind(STAB_F_LENSALL) == WLP_K_LENS &&
              stab_card_kind(STAB_F_AMT) == WLP_K_AMOUNT && stab_card_kind(STAB_F_ANA) == WLP_K_ANA &&
              stab_card_kind(STAB_F_STREAK) == WLP_K_STREAK && stab_card_kind(STAB_F_SSTR) == WLP_K_STREAK &&
              stab_card_kind(STAB_F_SCOL) == WLP_K_STREAK && stab_card_kind(STAB_F_DOF) == WLP_K_BLUR &&
              stab_card_kind(STAB_F_DSTOP) == WLP_K_APERTURE && stab_card_kind(STAB_F_DSCALE) == WLP_K_APERTURE &&
              stab_card_kind(STAB_F_FILM) < 0 && stab_card_kind(STAB_F_FOV) < 0 && stab_card_kind(STAB_F_DFOCUS) < 0 &&
              stab_card_kind(STAB_F_CA) < 0 && stab_card_kind(STAB_F_LIGHT) < 0 && stab_card_kind(-1) < 0 &&
              stab_card_kind(STAB_NF) < 0,
          "pictured fields: %d (the ViceFX menu's ten: lens x 2, amount, anamorphic, streak x 3, DOF, aperture x 2)",
          pictured);
    stab_pages &P = *fresh();
    CHECK(stab_card_about_row(P, 0) == -1, "no labels yet: no row");
    stab_env e = env_of(72, true, STAB_CAP_LENS | STAB_CAP_DOF);
    (void)stab_build(P, e, g_vt);
    CHECK(P.row[def_of(STAB_F_LENS)].listed && P.row[def_of(STAB_F_DOF)].listed && P.row[def_of(STAB_F_AMT)].listed &&
              P.row[def_of(STAB_F_HAL)].listed,
          "the rows of the walk listed");
    // every label of ours: a row's about -> that row, anything else -> none
    int abouts = 0, others = 0;
    for (uint32_t lab = 0; lab < P.L.n; lab++)
    {
        const int r = stab_card_about_row(P, lab);
        if (r >= 0)
        {
            abouts++;
            CHECK(P.row[r].about_lab == (int)lab, "label %u: row %d's about is %d", lab, r, P.row[r].about_lab);
        }
        else
            others++;
    }
    CHECK(abouts == STAB_NDEFS && others == (int)P.L.n - STAB_NDEFS && others > 100,
          "%d abouts (one a row), %d other labels: no news", abouts, others);
    for (int i = 0; i < STAB_NDEFS; i++)
        CHECK(stab_card_about_row(P, (uint32_t)P.row[i].about_lab) == i &&
                  stab_card_about_row(P, (uint32_t)P.row[i].name_lab) == -1,
              "row %d: its about -> it, its name -> none", i);
    CHECK(stab_card_about_row(P, STAB_CARD_NONE) == -1 && stab_card_about_row(P, P.L.n + 5u) == -1 &&
              stab_card_about_row(P, (uint32_t)P.sec_lab[0]) == -1 && stab_card_about_row(P, (uint32_t)P.tab_lab[1]) == -1,
          "none asked, past the labels, a section's or a tab's name: none");
    // the walk
    auto ab = [&](int field) { return (uint32_t)P.row[def_of(field)].about_lab; };
    stab_card_view v = {-1};
    const uint32_t T = 120; // the pool's count after our page's collect
    stab_card_look k = stab_card_step(v, P, ab(STAB_F_LENS), 0, true, 200);
    CHECK(k.row < 0 && k.kind < 0 && !k.forget, "a collect under way: none");
    k = stab_card_step(v, P, STAB_CARD_NONE, T, true, T);
    CHECK(k.row < 0 && !k.forget, "the page up, nothing asked yet: none");
    k = stab_card_step(v, P, ab(STAB_F_LENS), T, true, T);
    CHECK(k.row == def_of(STAB_F_LENS) && k.kind == WLP_K_LENS && !k.forget, "Lens's about asked: its card");
    k = stab_card_step(v, P, P.row[def_of(STAB_F_ANA)].first + 1u, T, true, T + 3);
    CHECK(k.row == def_of(STAB_F_LENS), "a value's text after it (and more places taken): no news, the card stays");
    k = stab_card_step(v, P, (uint32_t)P.row[def_of(STAB_F_HAL)].name_lab, T, true, T);
    CHECK(k.row == def_of(STAB_F_LENS), "a row's name: no news");
    k = stab_card_step(v, P, ab(STAB_F_DOF), T, true, T);
    CHECK(k.row == def_of(STAB_F_DOF) && k.kind == WLP_K_BLUR, "Depth of field: the blur card");
    k = stab_card_step(v, P, ab(STAB_F_HAL), T, true, T);
    CHECK(k.row < 0 && k.kind < 0 && !k.forget && v.row == def_of(STAB_F_HAL), "Halation (no card): none");
    k = stab_card_step(v, P, P.row[def_of(STAB_F_HAL)].first, T, true, T);
    CHECK(k.row < 0, "... and its value's text: still none");
    for (int i = 0; i < STAB_NDEFS; i++)
    {
        k = stab_card_step(v, P, (uint32_t)P.row[i].about_lab, T, true, T);
        const int want = stab_card_kind(STAB_DEFS[i].field);
        CHECK(k.kind == want && (k.row == i) == (want >= 0) && !k.forget, "row %d (field %d): card %d, want %d", i,
              STAB_DEFS[i].field, k.kind, want);
    }
    // the pool: fewer places than after our collect - the page went
    k = stab_card_step(v, P, ab(STAB_F_SCOL), T, true, T);
    CHECK(k.kind == WLP_K_STREAK, "Streak colour: the streak card");
    k = stab_card_step(v, P, ab(STAB_F_SCOL), T, true, T - 1u);
    CHECK(k.row < 0 && k.forget && v.row < 0, "one place fewer: none, and the word is to be forgotten");
    k = stab_card_step(v, P, STAB_CARD_NONE, T, true, T + 40u);
    CHECK(k.row < 0 && !k.forget, "forgotten: the pool full again (another menu's rows) brings no card back");
    k = stab_card_step(v, P, ab(STAB_F_SCOL), T, false, 0);
    CHECK(k.row < 0 && k.forget, "the pool not read sanely: none");
    // a collect (stab.inc sets the word back and the count to 0 until it ends), then the game's next ask
    k = stab_card_step(v, P, STAB_CARD_NONE, 0, true, 10);
    CHECK(k.row < 0 && !k.forget, "a collect under way: none");
    k = stab_card_step(v, P, STAB_CARD_NONE, 90, true, 90);
    CHECK(k.row < 0, "our page again, nothing asked: none (the PC's collect hides the card too)");
    k = stab_card_step(v, P, ab(STAB_F_AMT), 90, true, 90);
    CHECK(k.row == def_of(STAB_F_AMT) && k.kind == WLP_K_AMOUNT, "Lens amount asked: its card");
    k = stab_card_step(v, P, STAB_CARD_NONE, 90, true, 95);
    CHECK(k.row < 0 && !k.forget, "the word set back by the next collect: none");
    delete &P;
}

/* VPVT 1 / 4 (notes-2 FABLE-VPVT-DESIGN-1219.md): four pages, their titles, page 2's "(ViceFX)" title beside VI-Patch's
 * own tab; an empty page has no tab; three generations of the dynamic lists and the label / pool arithmetic */
static bool printable(const char *s, size_t max)
{
    const size_t n = std::strlen(s);
    for (size_t k = 0; k < n; k++)
        if (s[k] < 0x20 || s[k] >= 0x7f)
            return false;
    return n > 0 && n <= max;
}
static void test_vpvt_pages(void)
{
    CHECK(STAB_NPAGES == 4 && STAB_PG_VP == 2 && STAB_PG_VT == 3 && !std::strcmp(STAB_TAB_NAMES[2], "VI-Patch") &&
              !std::strcmp(STAB_TAB_NAMES[3], "ViceTuner") && !std::strcmp(STAB_TAB_VP_ALT, "VI-Patch (ViceFX)"),
          "four pages: VI-Patch, ViceTuner; the alternative title");
    for (int p = 0; p < STAB_NPAGES; p++)
        CHECK(printable(STAB_TAB_NAMES[p], 30), "tab %d: a title of 30 plain signs at most", p);
    for (int s = 0; s < STAB_NSEC; s++)
        CHECK(printable(STAB_SEC_NAMES[s], 30), "section %d: a name of 30 plain signs at most", s);
    const uint32_t ALL = STAB_CAP_LENS | STAB_CAP_DOF | STAB_CAP_INPUT | STAB_CAP_HALSTR | STAB_CAP_MIST | STAB_CAP_VIG |
                         STAB_CAP_GEO | STAB_CAP_GRAINHL | STAB_CAP_VIEW | STAB_CAP_CARS | STAB_CAP_EV | STAB_CAP_SOFT;
    {
        stab_pages &P = *fresh();
        stab_env e = env_of(72, true, ALL);
        CHECK(stab_build(P, e, g_vt), "four pages: build");
        uint32_t d[4];
        for (int p = 0; p < STAB_NPAGES; p++)
        {
            const int t = p * STAB_PARTS; /* all39d: the page's first tab */
            stab_desc(P, t, d);
            CHECK(d[0] == STAB_PAGE + (uint32_t)t && d[1] == STAB_TAB + (uint32_t)t && d[2] == stab_hash((uint32_t)P.tab_lab[t]) &&
                      !std::strcmp(P.L.s[P.tab_lab[t]], STAB_TAB_NAMES[p]) && !std::strcmp(P.L.s[P.tab_lab[t + 1]], STAB_TAB_NAMES2[p]),
                  "page %d: its descriptor and titles", p);
            stab_desc(P, t, d, true);
            CHECK(d[2] == stab_hash((uint32_t)(p == STAB_PG_VP ? P.tab_alt_lab : P.tab_lab[t])),
                  "page %d at the second site: %s", p, p == STAB_PG_VP ? "VI-Patch (ViceFX)" : "its own title");
        }
        CHECK(P.tab_alt_lab > 0 && !std::strcmp(P.L.s[P.tab_alt_lab], "VI-Patch (ViceFX)"), "the alternative title's label");
        CHECK(P.tab_alt_lab > (int)P.list_first[STAB_F_EV], "the new fixed labels after the lists (the old indexes kept)");
        delete &P;
    }
    /* no row of pages 2 / 3 without their caps: no tab (stab.inc stab_tabs_c skips a page with no rows) */
    for (uint32_t c : {0u, ALL})
        for (int nf : {72, 0})
        {
            stab_pages &P = *fresh();
            stab_env e = env_of(nf, true, c);
            (void)stab_build(P, e, g_vt);
            CHECK(P.nrows[STAB_PG_VP] == 0 && P.nrows[STAB_PG_VT] == 0 && P.nsec[STAB_PG_VP] == 0 && P.nsec[STAB_PG_VT] == 0,
                  "caps %#x films %d: pages 2 and 3 empty (%d %d)", c, nf, P.nrows[2], P.nrows[3]);
            delete &P;
        }
    /* the labels: every fixed one + STAB_GENS blocks of each dynamic list within STAB_LAB_MAX; the pool takes them all
     * at their longest */
    {
        stab_pages &P = *fresh();
        stab_env e = env_of(0, true, ALL & ~STAB_CAP_LENS); /* no dynamic list */
        CHECK(stab_build(P, e, g_vt), "fixed labels: build");
        const uint32_t fixed = P.L.n;
        CHECK(P.dyn[STAB_F_FILM].gens == 0 && P.dyn[STAB_F_LENS].gens == 0 && P.dyn[STAB_F_LENSALL].gens == 0,
              "no dynamic list written");
        CHECK(fixed + STAB_GENS * (STAB_FILM_SPAN + 2u * STAB_LENS_SPAN) <= STAB_LAB_MAX,
              "labels: %u fixed + %u x (%u + 2 x %u) = %u of %u", fixed, (unsigned)STAB_GENS, STAB_FILM_SPAN, STAB_LENS_SPAN,
              fixed + STAB_GENS * (STAB_FILM_SPAN + 2u * STAB_LENS_SPAN), STAB_LAB_MAX);
        std::printf("stab_test: labels %u fixed + %u x %u dynamic = %u of %u\n", fixed, (unsigned)STAB_GENS,
                    STAB_FILM_SPAN + 2u * STAB_LENS_SPAN, fixed + STAB_GENS * (STAB_FILM_SPAN + 2u * STAB_LENS_SPAN), STAB_LAB_MAX);
        CHECK(STAB_TEXT_POOL == 65536u && STAB_GENS * (STAB_FILM_SPAN + 2u * STAB_LENS_SPAN) * STAB_NAME_LEN <= STAB_TEXT_POOL,
              "the pool: %u bytes of %u", STAB_GENS * (STAB_FILM_SPAN + 2u * STAB_LENS_SPAN) * STAB_NAME_LEN, STAB_TEXT_POOL);
        /* then every dynamic list STAB_GENS times at its widest and its longest names: all written */
        static char txt[3][162][48];
        static const char *s[3][162];
        for (int gen = 0; gen < (int)STAB_GENS; gen++)
        {
            for (int l = 0; l < 3; l++)
                for (int k = 0; k < 162; k++)
                {
                    std::memset(txt[l][k], '.', sizeof(txt[l][k]) - 1); /* 47 signs: STAB_NAME_LEN - 1, the longest */
                    txt[l][k][sizeof(txt[l][k]) - 1] = 0;
                    std::memcpy(txt[l][k], &"0123456789"[gen], 1), std::memcpy(txt[l][k] + 1, &"012"[l], 1);
                    txt[l][k][2] = (char)('A' + k % 26), txt[l][k][3] = (char)('A' + k / 26);
                    s[l][k] = txt[l][k];
                }
            stab_env f = env_of(0, true, ALL);
            f.names[STAB_F_FILM] = {s[0], 99}, f.nfilm = 99;
            f.names[STAB_F_LENS] = {s[1], 162};
            f.names[STAB_F_LENSALL] = {s[2], 162};
            CHECK(stab_build(P, f, g_vt), "generation %d: build", gen);
            CHECK(P.dyn[STAB_F_FILM].gens == gen + 1 && P.dyn[STAB_F_LENS].gens == gen + 1 &&
                      P.dyn[STAB_F_LENSALL].gens == gen + 1 && !P.dyn[STAB_F_FILM].stale && !P.dyn[STAB_F_LENS].stale &&
                      !P.dyn[STAB_F_LENSALL].stale,
                  "generation %d: the three lists written", gen);
        }
        CHECK(P.L.n <= STAB_LAB_MAX && P.L.pool_n <= STAB_TEXT_POOL, "every generation in: %u labels, %u pool bytes", P.L.n,
              P.L.pool_n);
        delete &P;
    }
}
/* VPVT 2: a locked row - a one-value list, the value its reason (STAB_LOCK_ONE 1), or the fallback (stab_env.lock_keep,
 * STAB_LOCK_ONE 0): its values kept, every pick refused and put back, the reason's own about. The getter answers a
 * locked list's range; a locked row never gives a pick; unlocked, it works as before */
static void test_locks(void)
{
    CHECK(STAB_LOCK_ONE == 1, "the default: a one-value list");
    for (int k = 1; k < STAB_LK_N; k++)
    {
        CHECK(printable(STAB_LOCK_NAMES[k], 24), "lock word %d \"%s\": 24 plain signs at most", k, STAB_LOCK_NAMES[k]);
        for (int j = 1; j < k; j++)
            CHECK(std::strcmp(STAB_LOCK_NAMES[j], STAB_LOCK_NAMES[k]) != 0, "lock words %d / %d differ", j, k);
    }
    for (int k = 1; k < STAB_LK_FITS; k++)
    {
        const char *a = STAB_LOCK_ABOUTS[k];
        const size_t n = std::strlen(STAB_LOCK_NAMES[k]);
        CHECK(stab_lock_reason(k) && printable(a, 220) && a[std::strlen(a) - 1] == '.' && !std::strncmp(a, STAB_LOCK_NAMES[k], n) &&
                  a[n] == '.',
              "lock %d: its about starts with the reason, a sentence of 220 at most", k);
    }
    CHECK(!stab_lock_reason(STAB_LK_NONE) && !stab_lock_reason(STAB_LK_FITS) && !stab_lock_reason(STAB_LK_STOCK),
          "the readings are not reasons");
    const stab_ids k = {5, 10, 11, 4, 1, 13, 21, 22, 23};
    const int H = def_of(STAB_F_HAL), G = def_of(STAB_F_GRAIN), L = def_of(STAB_F_LIGHT);
    const stab_hold ok = {true};
    stab_sync_out o;
    /* STAB_LOCK_ONE 1: Halation locked "Not on PS5" */
    {
        stab_pages &P = *fresh();
        stab_env e = env_of(72, true, 0);
        e.lock[H] = STAB_LK_NOTPS5;
        CHECK(stab_build(P, e, g_vt), "locked: build");
        const stab_row &r = P.row[H];
        const uint32_t w = stab_hash((uint32_t)P.lock_lab[STAB_LK_NOTPS5]);
        CHECK(r.listed && r.lock == STAB_LK_NOTPS5 && r.one && r.lock_w == w && !std::strcmp(P.L.s[P.lock_lab[STAB_LK_NOTPS5]], "Not on PS5"),
              "Halation locked: listed, one value, the lock word");
        CHECK(r.attr.control[0] == 2 && r.attr.control[1] == STAB_SET && r.attr.min == w && r.attr.max == w && r.attr.step == 1 &&
                  r.attr.about[0] == stab_hash((uint32_t)r.about_lab) && r.attr.title[0] == stab_hash((uint32_t)r.name_lab),
              "its attributes: a list, min == max == the lock word, its own name and about");
        CHECK(stab_attr_get(&r.attr, 21, k) == &r.attr.min && stab_attr_get(&r.attr, 22, k) == &r.attr.max &&
                  stab_attr_get(&r.attr, 23, k) == &r.attr.step,
              "the getter answers a locked list's range (min == max)");
        CHECK(stab_attr_get(&P.row[L].attr, 21, k) == nullptr, "a switch still has none");
        CHECK(stab_field_n(P, r, H) == 1 && stab_decode(r, H, w) == 0 && stab_decode(r, H, stab_hash(r.first)) == -1 &&
                  stab_decode(r, H, w + 1) == -1 && stab_encode(r, H, 3) == w && stab_encode(r, H, 0) == w,
              "one value: its word alone decodes, any pick encodes to it");
        CHECK(P.nrows[0] == 6, "a locked row counts on its page (%d)", P.nrows[0]);
        stab_vals v = vals0();
        stab_sync_rows(P, v, ok, o);
        CHECK(P.row[H].value == w && o.refreshed == 14, "first sync: the lock word (%d)", o.refreshed);
        P.row[H].value = stab_hash(P.row[H].first + 1);
        stab_sync_rows(P, v, ok, o);
        CHECK(o.taken == 0 && o.refused == 1 && v.v[STAB_F_HAL] == 2 && P.row[H].value == w && o.refreshed == 1,
              "a pick on a locked row: refused, the lock word put back");
        P.row[H].value = w + 7u;
        stab_sync_rows(P, v, ok, o);
        CHECK(o.refused == 1 && P.row[H].value == w, "junk too");
        /* unlocked: its values, its pick taken */
        uint8_t lk[STAB_NDEFS] = {};
        CHECK(stab_apply_locks(P, lk) == 1 && !P.row[H].one && P.row[H].lock == 0 &&
                  P.row[H].attr.min == stab_hash(P.row[H].first) && P.row[H].attr.max == stab_hash(P.row[H].first + 4),
              "unlocked: the five values again");
        CHECK(stab_apply_locks(P, lk) == 0, "the same locks again: nothing changes");
        stab_sync_rows(P, v, ok, o);
        CHECK(o.refreshed == 1 && o.refused == 0 && P.row[H].value == stab_encode(P.row[H], H, 2), "the pick's word put");
        P.row[H].value = stab_encode(P.row[H], H, 4);
        stab_sync_rows(P, v, ok, o);
        CHECK(o.taken == 1 && v.v[STAB_F_HAL] == 4, "a pick taken");
        /* locked again while the game's pick waits: refused */
        lk[H] = STAB_LK_UNTESTED;
        P.row[H].value = stab_encode(P.row[H], H, 1);
        CHECK(stab_apply_locks(P, lk) == 1 && P.row[H].one && P.row[H].lock_w == stab_hash((uint32_t)P.lock_lab[STAB_LK_UNTESTED]),
              "locked Untested");
        stab_sync_rows(P, v, ok, o);
        CHECK(o.taken == 0 && o.refused == 1 && v.v[STAB_F_HAL] == 4 && P.row[H].value == P.row[H].lock_w,
              "the waiting pick refused, the lock word shown");
        /* another reason: the word follows */
        lk[H] = STAB_LK_NOFILE;
        (void)stab_apply_locks(P, lk);
        stab_sync_rows(P, v, ok, o);
        CHECK(o.refused == 0 && o.refreshed == 1 && P.row[H].value == stab_hash((uint32_t)P.lock_lab[STAB_LK_NOFILE]),
              "another reason: its word");
        /* a switch locked: still a switch, a pick refused and put back */
        lk[L] = STAB_LK_NOTPS5;
        (void)stab_apply_locks(P, lk);
        CHECK(!P.row[L].one && P.row[L].attr.control[0] == 0 && P.row[L].lock == STAB_LK_NOTPS5, "a switch keeps its kind");
        P.row[L].value = 0;
        stab_sync_rows(P, v, ok, o);
        CHECK(o.refused == 1 && o.light == -1 && P.row[L].value == 1 && v.v[STAB_F_LIGHT] == 1, "a locked switch: put back");
        delete &P;
    }
    /* a list with no names: listed only locked as one value; it cannot be unlocked */
    {
        stab_pages &P = *fresh();
        stab_env e = env_of(72, true, 0);
        e.names[STAB_F_GRAIN] = {};
        e.lock[G] = STAB_LK_NOTVP;
        (void)stab_build(P, e, g_vt);
        CHECK(P.row[G].listed && P.row[G].count == 0 && P.row[G].one &&
                  P.row[G].attr.min == stab_hash((uint32_t)P.lock_lab[STAB_LK_NOTVP]),
              "no names, locked: listed as its lock word");
        uint8_t lk[STAB_NDEFS] = {};
        CHECK(stab_apply_locks(P, lk) == 0 && P.row[G].one, "no names: it keeps its lock");
        stab_vals v = vals0();
        stab_sync_rows(P, v, ok, o);
        CHECK(P.row[G].value == P.row[G].lock_w, "its word the lock word");
        delete &P;
        stab_pages &Q = *fresh();
        e.lock[G] = 0;
        (void)stab_build(Q, e, g_vt);
        CHECK(!Q.row[G].listed, "no names, not locked: not listed");
        delete &Q;
        stab_pages &R = *fresh();
        e.lock[G] = STAB_LK_NOTVP, e.lock_keep = true;
        (void)stab_build(R, e, g_vt);
        CHECK(!R.row[G].listed, "no names, the fallback: nothing to show, not listed");
        delete &R;
    }
    /* STAB_LOCK_ONE 0 (the fallback): the values kept, a pick refused and put back, the reason's about */
    {
        stab_pages &P = *fresh();
        stab_env e = env_of(72, true, 0);
        e.lock_keep = true;
        e.lock[H] = STAB_LK_NOTPS5;
        e.lock[G] = STAB_LK_FITS; /* a reading: its own about */
        (void)stab_build(P, e, g_vt);
        const stab_row &r = P.row[H];
        CHECK(r.listed && r.lock == STAB_LK_NOTPS5 && !r.one && r.attr.min == stab_hash(r.first) &&
                  r.attr.max == stab_hash(r.first + 4) && r.attr.about[0] == stab_hash((uint32_t)P.lock_about_lab[STAB_LK_NOTPS5]),
              "the fallback: five values, the lock's about");
        CHECK(!std::strncmp(P.L.s[P.lock_about_lab[STAB_LK_NOTPS5]], "Not on PS5. ", 12), "the about says the reason first");
        CHECK(P.row[G].attr.about[0] == stab_hash((uint32_t)P.row[G].about_lab) && !P.row[G].one, "a reading: its own about");
        CHECK(stab_field_n(P, r, H) == 5 && stab_decode(r, H, stab_hash(r.first + 3)) == 3, "its values decode");
        stab_vals v = vals0();
        stab_sync_rows(P, v, ok, o);
        CHECK(P.row[H].value == stab_encode(P.row[H], H, 2), "the true value shown");
        P.row[H].value = stab_encode(P.row[H], H, 0);
        stab_sync_rows(P, v, ok, o);
        CHECK(o.taken == 0 && o.refused == 1 && v.v[STAB_F_HAL] == 2 && P.row[H].value == stab_encode(P.row[H], H, 2),
              "a pick refused, the true value put back");
        uint8_t lk[STAB_NDEFS] = {};
        CHECK(stab_apply_locks(P, lk) == 2 && P.row[H].attr.about[0] == stab_hash((uint32_t)P.row[H].about_lab),
              "unlocked: its own about");
        P.row[H].value = stab_encode(P.row[H], H, 0);
        stab_sync_rows(P, v, ok, o);
        CHECK(o.taken == 1 && v.v[STAB_F_HAL] == 0, "unlocked: the pick taken");
        delete &P;
    }
    /* the second pass (stab_refresh_rows, no seen words): a pick a source refused shows its true value in the same sync;
     * a word the game wrote since is the next sync's */
    {
        stab_pages &P = *fresh();
        stab_env e = env_of(72, true, 0);
        (void)stab_build(P, e, g_vt);
        stab_vals v = vals0();
        stab_sync_rows(P, v, ok, o);
        P.row[G].value = stab_encode(P.row[G], G, 3);
        stab_sync_rows(P, v, ok, o);
        CHECK(o.taken == 1 && v.v[STAB_F_GRAIN] == 3 && P.row[G].value == stab_encode(P.row[G], G, 3), "grain 3 taken");
        v.v[STAB_F_GRAIN] = 1; /* the source said no */
        stab_refresh_rows(P, v, nullptr, o);
        CHECK(o.refreshed == 1 && P.row[G].value == stab_encode(P.row[G], G, 1) && P.row[G].applied == P.row[G].value,
              "the second pass: the true value back");
        v.v[STAB_F_GRAIN] = 2;
        P.row[G].value = stab_encode(P.row[G], G, 5); /* the game wrote since */
        stab_refresh_rows(P, v, nullptr, o);
        CHECK(P.row[G].value == stab_encode(P.row[G], G, 5), "a word the game wrote since: kept");
        stab_sync_rows(P, v, ok, o);
        CHECK(o.taken == 1 && v.v[STAB_F_GRAIN] == 5, "... the next sync takes it");
        delete &P;
    }
}

/* VPVT 1.1 / 3 (notes-2 FABLE-VPVT-DESIGN-1219.md): the VI-Patch page - the PC's labels, order and sections and the values
 * (typed out here again from the design's table 1.1), every slot in vipatch_rows.h's VP_ROWS and every family in
 * VP_FAMILIES, the locks by state, the always-locked rows, No clothing only with its cap, the limits, a sync */
static int vb_of(int field)
{
    const stab_vp_bind *b = stab_vp_bind_of(field);
    return b ? (int)(b - STAB_VP_BINDS) : -1;
}
static const char *shown(const stab_pages &P, int i) /* a locked row's value text */
{
    const stab_row &r = P.row[i];
    return r.one && r.lock_w >= STAB_LABELS && r.lock_w - STAB_LABELS < P.L.n ? P.L.s[r.lock_w - STAB_LABELS] : "";
}
static void test_vp_page(void)
{
    struct want
    {
        int sec;
        const char *name;
        const char *v[5];
        int lock; /* always locked: its word; -1 a reading (Code room) */
    };
    static const want W[] = {
        {STAB_SEC_CAMERA, "First-person view", {"Off", "On"}, 0},
        {STAB_SEC_CAMERA, "First-person FOV", {"Not in VI-Patch for PS5"}, STAB_LK_NOTVP},
        {STAB_SEC_CAMERA, "Free camera", {"Off", "On"}, 0},
        {STAB_SEC_CAMERA, "No camera shake", {"Off", "On"}, 0},
        {STAB_SEC_GYRO, "Gyro aim", {"Off", "While L2 is held"}, 0},
        {STAB_SEC_GYRO, "Sideways", {"Not in VI-Patch for PS5"}, STAB_LK_NOTVP},
        {STAB_SEC_GYRO, "Up and down", {"Not in VI-Patch for PS5"}, STAB_LK_NOTVP},
        {STAB_SEC_GORE, "Dismemberment chance", {"The game's", "25 %", "50 %", "100 %"}, 0},
        {STAB_SEC_GORE, "Explosions dismember", {"Off", "On"}, 0},
        {STAB_SEC_GORE, "Gore on dead bodies", {"Off", "On"}, 0},
        {STAB_SEC_WORLD, "No criminal profile", {"Off", "On"}, 0},
        {STAB_SEC_WORLD, "Weather fix", {"Off", "On"}, 0},
        {STAB_SEC_PICTURE, "Dark screen edges", {"Off", "On"}, 0},
        {STAB_SEC_PICTURE, "Vignette", {}, 0}, /* all39e: ViceTuner's Vignette, mirrored */
        {STAB_SEC_PICTURE, "Aim and speed vignette", {"Off", "On"}, 0},
        {STAB_SEC_PICTURE, "Motion blur", {"Off", "On"}, 0},
        {STAB_SEC_PICTURE, "No lens flare", {"Off", "On"}, 0},
        {STAB_SEC_PICTURE, "No bloom", {"Off", "On"}, 0},
        {STAB_SEC_PICTURE, "Game bloom", {}, 0}, /* the PC's order; all39e: Timecycle bloom, mirrored */
        {STAB_SEC_PICTURE, "Ultrawide (PS5 only)", {"Off", "21:9", "32:9"}, 0},
        {STAB_SEC_CHAR, "No clothing", {"Off", "On"}, 0},
        {STAB_SEC_CHAR, "Replace Lucia with", {"Off", "Mandy", "Vicky"}, 0},
        {STAB_SEC_CHAR, "Uncensored (PS5 only)", {"Off", "On"}, 0},
        {STAB_SEC_VPPS5, "Untested entries", {"Hide", "Show"}, 0},
        {STAB_SEC_VPPS5, "Code room", {"Fits", "No room", "Not known"}, -1},
    };
    int first = -1, nvp = 0;
    for (int i = 0; i < STAB_NDEFS; i++)
        if (STAB_DEFS[i].page == STAB_PG_VP)
            first = first < 0 ? i : first, nvp++;
    CHECK(first >= 0 && nvp == N(W) && STAB_NVPB == N(W), "the VI-Patch page: %d rows, the design's %d (bindings %d)", nvp, N(W),
          STAB_NVPB);
    for (int k = 0; k < N(W) && first >= 0 && first + k < STAB_NDEFS; k++)
    {
        const stab_def &d = STAB_DEFS[first + k];
        const stab_vp_bind *b = stab_vp_bind_of(d.field);
        CHECK(d.page == STAB_PG_VP && d.section == W[k].sec && !std::strcmp(d.name, W[k].name) && d.kind == STAB_LIST && b &&
                  (d.cap & STAB_CAP_VP) && !stab_needs_film(d.field) && stab_card_kind(d.field) < 0,
              "row %d \"%s\": want \"%s\" in section %d, a list, its binding, STAB_CAP_VP, films or not", k, d.name, W[k].name,
              W[k].sec);
        CHECK(printable(d.name, 30) && printable(d.about, 220) && d.about[std::strlen(d.about) - 1] == '.',
              "%s: name of 30, about of 220 plain signs at most", d.name);
        CHECK((d.cap & STAB_CAP_NOCLOTH) == (!std::strcmp(d.name, "No clothing") ? STAB_CAP_NOCLOTH : 0u),
              "%s: STAB_CAP_NOCLOTH on No clothing alone", d.name);
        if (!b)
            continue;
        int nv = 0;
        while (nv < 5 && W[k].v[nv])
            nv++;
        CHECK(b->n == nv && (nv > 0) == (b->names != nullptr), "%s: %d values (%d)", d.name, nv, b->n);
        for (int j = 0; j < nv && j < b->n; j++)
        {
            CHECK(!std::strcmp(b->names[j], W[k].v[j]) && printable(b->names[j], 24), "%s value %d \"%s\", want \"%s\"", d.name,
                  j, b->names[j], W[k].v[j]);
            for (int i = 0; i < j; i++)
                CHECK(std::strcmp(b->names[i], b->names[j]) != 0, "%s: values %d / %d differ", d.name, i, j);
        }
        CHECK((b->how == STAB_VB_LOCK) == (W[k].lock > 0) && (b->how != STAB_VB_LOCK || b->lock == W[k].lock) &&
                  (b->how == STAB_VB_ROOM) == (W[k].lock < 0),
              "%s: locked always as the design (%d)", d.name, W[k].lock);
        const bool ab = b->how == STAB_VB_ENTRY || b->how == STAB_VB_FAMILY ||
                        (b->how >= STAB_VB_WSTORY && b->how <= STAB_VB_FLARE);
        CHECK(!ab || std::strstr(d.about, "next launch"), "%s: an A or B row says when (the next launch)", d.name);
    }
    /* every slot in VP_ROWS, a plain entry the menu can own; every family in VP_FAMILIES with its members in table order */
    for (int k = 0; k < STAB_NVPB; k++)
    {
        const stab_vp_bind &b = STAB_VP_BINDS[k];
        CHECK(b.field == STAB_F_VFP + k && vb_of(b.field) == k, "binding %d: field %d", k, b.field);
        if (b.how == STAB_VB_ENTRY)
        {
            int r = 0;
            while (r < VP_NROWS && std::strcmp(VP_ROWS[r].slot, b.slot ? b.slot : ""))
                r++;
            CHECK(r < VP_NROWS && VP_ROWS[r].family == VP_FAM_NONE && !VP_ROWS[r].builtin && !(VP_ROWS[r].flags & VP_F_X) &&
                      VP_ROWS[r].group >= VP_G_CAMERA && VP_ROWS[r].group <= VP_G_LAST && !b.mem[0],
                  "binding %d: slot \"%s\" a VP_ROWS entry in a group", k, b.slot ? b.slot : "(none)");
            /* the design's U column: the untested rule applies to these five */
            const bool u = !std::strcmp(b.slot, "firstperson") || !std::strcmp(b.slot, "freecam") ||
                           !std::strcmp(b.slot, "gyroaim") || !std::strcmp(b.slot, "nocriminalprofile") ||
                           !std::strcmp(b.slot, "nobloom");
            CHECK(r < VP_NROWS && ((VP_ROWS[r].flags & VP_F_U) != 0) == u, "%s: untested %d as the design", b.slot, u);
        }
        else if (b.how == STAB_VB_FAMILY)
        {
            int f = 0;
            while (f < VP_FAM_N && std::strcmp(VP_FAMILIES[f].id, b.slot ? b.slot : ""))
                f++;
            CHECK(f < VP_FAM_N && (VP_FAMILIES[f].flags & VP_F_U), "binding %d: family \"%s\" in VP_FAMILIES (untested)", k,
                  b.slot ? b.slot : "(none)");
            int m = 0;
            for (int r = 0; r < VP_NROWS; r++)
                if (f < VP_FAM_N && VP_ROWS[r].family == f)
                {
                    CHECK(m < STAB_VB_MEM && b.mem[m] && !std::strcmp(b.mem[m], VP_ROWS[r].slot),
                          "family %s member %d: \"%s\", VP_ROWS's \"%s\"", b.slot, m, m < STAB_VB_MEM && b.mem[m] ? b.mem[m] : "-",
                          VP_ROWS[r].slot);
                    m++;
                }
            CHECK(m == b.n - 1 && (m >= STAB_VB_MEM || !b.mem[m]), "family %s: %d members, %d values", b.slot, m, b.n);
        }
        else
            CHECK(!b.slot && !b.mem[0], "binding %d: no slot", k);
    }
    const int FP = def_of(STAB_F_VFP), FC = def_of(STAB_F_VFREECAM), FOV2 = def_of(STAB_F_VFPFOV), VIG = def_of(STAB_F_VVIG),
              RM = def_of(STAB_F_VROOM), UT = def_of(STAB_F_VUNTESTED), WS = def_of(STAB_F_VWEATHER),
              DM = def_of(STAB_F_VDISM), NC = def_of(STAB_F_VNOCLOTH), GB = def_of(STAB_F_VGBLOOM),
              NB = def_of(STAB_F_VNOBLOOM);
    /* FABLE-VPVT-PCALIGN-1219 5: Game bloom right after No bloom, locked whatever the file says; its about names the
     * PS5's control so the row does not read as "the glow cannot be lowered" */
    {
        const stab_def &g = STAB_DEFS[GB];
        /* all39e (owner 12-20, every row the PC has working): Game bloom and Vignette mirror the ViceTuner rows */
        CHECK(GB == NB + 1 && g.section == STAB_SEC_PICTURE && STAB_VP_BINDS[vb_of(STAB_F_VGBLOOM)].how == STAB_VB_MIRROR &&
                  STAB_VP_BINDS[vb_of(STAB_F_VGBLOOM)].lock == STAB_F_TGBLOOM &&
                  STAB_VP_BINDS[vb_of(STAB_F_VVIG)].how == STAB_VB_MIRROR && STAB_VP_BINDS[vb_of(STAB_F_VVIG)].lock == STAB_F_TVIG &&
                  std::strstr(g.about, "same value as Timecycle bloom on the ViceTuner") &&
                  std::strstr(STAB_DEFS[NB].about, "Timecycle bloom on the ViceTuner tab") &&
                  !std::strstr(STAB_DEFS[NB].about, "Game bloom") && std::strstr(STAB_DEFS[VIG].about, "same value as Vignette on the ViceTuner tab"),
              "Game bloom after No bloom; Game bloom and Vignette the ViceTuner rows' values");
        stab_env en = env_of(72, true, STAB_CAP_VP | STAB_CAP_VT);
        CHECK(en.names[STAB_F_VVIG].s == en.names[STAB_F_TVIG].s && en.names[STAB_F_VVIG].n == en.names[STAB_F_TVIG].n &&
                  en.names[STAB_F_VGBLOOM].s == en.names[STAB_F_TGBLOOM].s && en.names[STAB_F_VGBLOOM].n > 1,
              "the mirrors: their ViceTuner rows' words");
        uint8_t vl[STAB_NDEFS] = {};
        stab_vt_locks(STAB_LK_VERSION, vl);
        CHECK(vl[VIG] == STAB_LK_VERSION && vl[GB] == STAB_LK_VERSION, "the mirrors: locked as their ViceTuner rows");
        stab_vp_state s{};
        s.found = true, s.room = -1;
        for (int k = 0; k < STAB_NVPB; k++)
            s.owned[k] = s.reach[k] = 1;
        uint8_t lk[STAB_NDEFS] = {};
        stab_vp_locks(s, lk);
        CHECK(lk[GB] == 0 && lk[NB] == 0, "Game bloom open with every entry owned and reachable");
    }
    /* no VI-Patch file: listed (24, 25 with No clothing's cap), every A row "No VI-Patch file", B rows open */
    for (int nf : {72, 0})
        for (bool cloth : {false, true})
        {
            stab_pages &P = *fresh();
            stab_env e = env_of(nf, true, STAB_CAP_VP | (cloth ? STAB_CAP_NOCLOTH : 0u));
            stab_vp_state s{};
            s.room = -2;
            stab_vp_locks(s, e.lock);
            CHECK(stab_build(P, e, g_vt), "VI-Patch page: build");
            CHECK(P.nrows[STAB_PG_VP] == (cloth ? 25 : 24) && P.nsec[STAB_PG_VP] == 7 && P.nrows[STAB_PG_VT] == 0 &&
                      P.row[NC].listed == cloth,
                  "films %d, No clothing's cap %d: %d rows in %d sections", nf, cloth, P.nrows[STAB_PG_VP], P.nsec[STAB_PG_VP]);
            for (int i = first; i >= 0 && i < first + N(W) && i < STAB_NDEFS; i++)
            {
                const stab_vp_bind *b = stab_vp_bind_of(STAB_DEFS[i].field);
                const int want = !b                                                    ? -1
                                 : b->how == STAB_VB_LOCK                              ? b->lock
                                 : b->how == STAB_VB_ROOM                              ? (int)STAB_LK_UNKNOWN
                                 : b->how == STAB_VB_ENTRY || b->how == STAB_VB_FAMILY ? (int)STAB_LK_NOFILE
                                                                                       : 0;
                CHECK(P.row[i].lock == want && P.row[i].one == (want > 0) &&
                          (!P.row[i].one || !std::strcmp(shown(P, i), STAB_LOCK_NAMES[want])),
                      "no file: %s locked %d (want %d) \"%s\"", STAB_DEFS[i].name, P.row[i].lock, want, shown(P, i));
            }
            CHECK(!std::strcmp(shown(P, FOV2), "Not in VI-Patch for PS5") && !P.row[VIG].one && !P.row[GB].one &&
                      !std::strcmp(shown(P, RM), "Not known") &&
                      !P.row[WS].one && !P.row[UT].one,
                  "the always-locked rows, the reading; Weather fix and Untested entries open");
            delete &P;
        }
    /* the locks by state: missing, untested, a picked untested (reachable), a family with one member reachable */
    {
        stab_vp_state s{};
        s.found = true, s.room = -1;
        for (int k = 0; k < STAB_NVPB; k++)
            s.owned[k] = s.reach[k] = 1;
        s.owned[vb_of(STAB_F_VFP)] = s.reach[vb_of(STAB_F_VFP)] = 0;     /* not in the file */
        s.reach[vb_of(STAB_F_VFREECAM)] = 0;                             /* untested, Hide */
        s.owned[vb_of(STAB_F_VDISM)] = 3, s.reach[vb_of(STAB_F_VDISM)] = 1; /* one member picked or tested */
        s.owned[vb_of(STAB_F_VUW)] = 2, s.reach[vb_of(STAB_F_VUW)] = 0;    /* both untested */
        uint8_t lk[STAB_NDEFS] = {};
        stab_vp_locks(s, lk);
        CHECK(lk[FP] == STAB_LK_NOTFILE && lk[FC] == STAB_LK_UNTESTED && lk[def_of(STAB_F_VGYRO)] == 0 && lk[DM] == 0 &&
                  lk[def_of(STAB_F_VUW)] == STAB_LK_UNTESTED && lk[RM] == STAB_LK_FITS && lk[FOV2] == STAB_LK_NOTVP &&
                  lk[VIG] == 0 && lk[WS] == 0 && lk[UT] == 0 && lk[def_of(STAB_F_HAL)] == 0,
              "locks: missing, untested, open, a family with one reachable, both untested; Code room Fits");
        CHECK(stab_vp_lock(false, 1, 1) == STAB_LK_NOFILE && stab_vp_lock(true, 0, 0) == STAB_LK_NOTFILE &&
                  stab_vp_lock(true, 1, 0) == STAB_LK_UNTESTED && stab_vp_lock(true, 1, 1) == STAB_LK_NONE,
              "an A row's lock: the first that holds");
        CHECK(stab_vp_room_lock(-1, false) == STAB_LK_FITS && stab_vp_room_lock(0, false) == STAB_LK_NOROOM &&
                  stab_vp_room_lock(-1, true) == STAB_LK_NOROOM && stab_vp_room_lock(-2, false) == STAB_LK_UNKNOWN,
              "Code room: fits, no room, a refused pick, not known");
    }
    /* a sync: an open row's pick taken, a locked row's refused; then Show unlocks it and a refused pick reads No room */
    {
        stab_pages &P = *fresh();
        stab_env e = env_of(0, true, STAB_CAP_VP);
        stab_vp_state s{};
        s.found = true, s.room = -1;
        for (int k = 0; k < STAB_NVPB; k++)
            s.owned[k] = s.reach[k] = 1;
        s.reach[vb_of(STAB_F_VFREECAM)] = 0;
        stab_vp_locks(s, e.lock);
        (void)stab_build(P, e, g_vt);
        const stab_hold ok = {true};
        stab_sync_out o;
        stab_vals v{};
        v.v[STAB_F_VFLARE] = 1, v.v[STAB_F_VDISM] = 2;
        stab_sync_rows(P, v, ok, o);
        CHECK(!std::strcmp(shown(P, RM), "Fits") && !std::strcmp(shown(P, FC), "Untested (see last row)") &&
                  P.row[DM].value == stab_hash(P.row[DM].first + 2) && !std::strcmp(P.L.s[P.row[DM].first + 2], "50 %"),
              "the words: Fits, Untested, 50 %%");
        P.row[FP].value = stab_encode(P.row[FP], FP, 1);
        P.row[FC].value = stab_hash(P.row[FC].first + 1);
        stab_sync_rows(P, v, ok, o);
        CHECK(o.taken == 1 && o.refused == 1 && v.v[STAB_F_VFP] == 1 && v.v[STAB_F_VFREECAM] == 0 &&
                  P.row[FC].value == P.row[FC].lock_w,
              "First-person view taken, Free camera (Untested) refused and put back");
        s.reach[vb_of(STAB_F_VFREECAM)] = 1, s.refused = true;
        uint8_t lk[STAB_NDEFS] = {};
        stab_vp_locks(s, lk);
        CHECK(stab_apply_locks(P, lk) == 2 && !P.row[FC].one && !std::strcmp(shown(P, RM), "No room"),
              "Show: Free camera open; a pick refused for room: Code room No room");
        stab_refresh_rows(P, v, nullptr, o);
        CHECK(P.row[FC].value == stab_encode(P.row[FC], FC, 0) && P.row[RM].value == P.row[RM].lock_w,
              "the second pass: Free camera Off, Code room's new word");
        delete &P;
    }
    /* the fallback (STAB_LOCK_ONE 0): a row with no values is not listed, Code room shows its reading as a value, an A row
     * keeps Off / On and says why in its about */
    {
        stab_pages &P = *fresh();
        stab_env e = env_of(72, true, STAB_CAP_VP);
        e.lock_keep = true;
        stab_vp_state s{};
        s.room = -1;
        stab_vp_locks(s, e.lock);
        (void)stab_build(P, e, g_vt);
        /* all39e: the always-locked rows listed with their lock word as their one value, the mirrors with theirs */
        CHECK(P.nrows[STAB_PG_VP] == 24 && P.row[FOV2].listed && P.row[FOV2].count == 1 && P.row[VIG].listed &&
                  P.row[GB].listed &&
                  P.row[RM].listed && !P.row[RM].one &&
                  P.row[RM].count == 3 && !std::strcmp(P.L.s[P.row[RM].first + 1], "No room"),
              "the fallback: 24 rows, Code room's three values (%d)", P.nrows[STAB_PG_VP]);
        CHECK(P.row[FP].lock == STAB_LK_NOFILE && P.row[FP].count == 2 &&
                  P.row[FP].attr.about[0] == stab_hash((uint32_t)P.lock_about_lab[STAB_LK_NOFILE]),
              "the fallback: an A row keeps Off / On, the about says No VI-Patch file");
        delete &P;
    }
}

/* VPVT 1.2 / 5 (notes-2 FABLE-VPVT-DESIGN-1219.md), FABLE-VPVT-PCALIGN-1219 1, 2, 6: the ViceTuner page - its rows,
 * sections and values (typed out here again from the PC's page, PC-VIPATCH-VICETUNER-ROWS-1219, and the design's table
 * 1.1 / 1.2), every grid's index <-> value for every index, words unique in a list, "The game's" the neutral's word and
 * only at it exactly; State's word by the look's state; the three not on PS5 always locked; every row "Not on this game
 * version" with it; a sync; the fallback (tests/lookfx_test.cpp checks the grids against menu_lk.h, the mirror rule
 * against lk_vals and State's order against LK_ST_*) */
static void test_vt_page(void)
{
    struct want
    {
        int sec, field;
        const char *name;
        int n;                              /* values (0: none, always locked "Not on PS5 yet") */
        const char *first, *neutral, *last; /* their words */
    };
    static const want W[] = {
        {STAB_SEC_VTEXP, STAB_F_TEXP, "Exposure", 7, "-1.5 EV", "The game's", "+1.5 EV"},
        {STAB_SEC_VTEXP, STAB_F_THDRW, "Highlights", 5, "50 %", "The game's", "200 %"},
        {STAB_SEC_VTCOLOUR, STAB_F_TSAT, "Desaturation", 6, "0 %", "The game's", "150 %"},
        {STAB_SEC_VTCOLOUR, STAB_F_TVIG, "Vignette", 7, "0 %", "The game's", "150 %"},
        {STAB_SEC_VTBLOOM, STAB_F_TGBLOOM, "Timecycle bloom", 9, "0 %", "The game's", "200 %"},
        {STAB_SEC_VTBLOOM, STAB_F_TFLARE, "Lens flares", 0, nullptr, nullptr, nullptr},
        {STAB_SEC_VTSKY, STAB_F_TSTARS, "Stars", 6, "0 %", "The game's", "800 %"},
        {STAB_SEC_VTSKY, STAB_F_TMOON, "Moon", 0, nullptr, nullptr, nullptr},
        {STAB_SEC_VTSKY, STAB_F_TSUN, "Sun light", 5, "50 %", "The game's", "150 %"},
        {STAB_SEC_VTSKY, STAB_F_TSKYAMB, "Sky ambient", 0, nullptr, nullptr, nullptr},
        {STAB_SEC_VTDIST, STAB_F_TSHADOW, "Shadow distance", 4, "50 %", "The game's", "120 %"},
        {STAB_SEC_VTDIST, STAB_F_TFAR, "Far clip", 3, "75 %", "The game's", "130 %"},
        {STAB_SEC_VTDIST, STAB_F_TLOD, "Detail at distance", 4, "50 %", "The game's", "120 %"},
        {STAB_SEC_LOOK, STAB_F_TSTATE, "State", 4, "Live", nullptr, "Off: the game's values"},
        {STAB_SEC_LOOK, STAB_F_TLOOK, "Look", 16, "Off", "Off", "Emerald Cinema"},
        {STAB_SEC_VTMORE, STAB_F_TCON, "Contrast", 14, "50 %", "The game's", "180 %"},
        {STAB_SEC_VTMORE, STAB_F_TWARM, "Warmth", 21, "-100", "The game's", "+100"},
        {STAB_SEC_VTMORE, STAB_F_TBLACK, "Black level", 21, "50 %", "The game's", "150 %"},
        {STAB_SEC_VTMORE, STAB_F_TNEON, "Neon boost", 11, "50 %", "The game's", "300 %"},
        {STAB_SEC_VTMORE, STAB_F_TGRAIN, "Film grain", 2, "The game's", "The game's", "Off"},
        {STAB_SEC_VTMORE, STAB_F_TLENS, "Lens effects", 2, "The game's", "The game's", "Off"},
    };
    /* the PC's words, every one (PC-VIPATCH-VICETUNER-ROWS-1219; Desaturation's 75 / 125 with C7's 5 grid) */
    static const struct
    {
        int field;
        const char *w[10];
    } PCW[] = {
        {STAB_F_TEXP, {"-1.5 EV", "-1 EV", "-0.5 EV", "The game's", "+0.5 EV", "+1 EV", "+1.5 EV"}},
        {STAB_F_THDRW, {"50 %", "75 %", "The game's", "150 %", "200 %"}},
        {STAB_F_TSAT, {"0 %", "50 %", "75 %", "The game's", "125 %", "150 %"}},
        {STAB_F_TVIG, {"0 %", "25 %", "50 %", "75 %", "The game's", "125 %", "150 %"}},
        {STAB_F_TGBLOOM, {"0 %", "10 %", "25 %", "50 %", "75 %", "The game's", "125 %", "150 %", "200 %"}},
        {STAB_F_TSTARS, {"0 %", "50 %", "The game's", "200 %", "400 %", "800 %"}},
        {STAB_F_TSUN, {"50 %", "75 %", "The game's", "125 %", "150 %"}},
        {STAB_F_TSHADOW, {"50 %", "75 %", "The game's", "120 %"}},
        {STAB_F_TFAR, {"75 %", "The game's", "130 %"}},
        {STAB_F_TLOD, {"50 %", "75 %", "The game's", "120 %"}},
    };
    stab_env e = env_of(72, true, STAB_CAP_VT);
    int first = -1, nvt = 0;
    for (int i = 0; i < STAB_NDEFS; i++)
        if (STAB_DEFS[i].page == STAB_PG_VT)
            first = first < 0 ? i : first, nvt++;
    CHECK(first >= 0 && nvt == N(W) && nvt == 21 && first + nvt == STAB_NDEFS, "the ViceTuner page: %d rows, the design's %d, last",
          nvt, N(W));
    for (int k = 0; k < N(W) && first >= 0 && first + k < STAB_NDEFS; k++)
    {
        const stab_def &d = STAB_DEFS[first + k];
        const stab_names &l = e.names[d.field];
        CHECK(d.page == STAB_PG_VT && d.section == W[k].sec && d.field == W[k].field && !std::strcmp(d.name, W[k].name) &&
                  d.kind == STAB_LIST && d.cap == STAB_CAP_VT && !stab_needs_film(d.field) && stab_card_kind(d.field) < 0,
              "row %d \"%s\": want \"%s\" in section %d, a list, STAB_CAP_VT, films or not", k, d.name, W[k].name, W[k].sec);
        CHECK(printable(d.name, 30) && printable(d.about, 220) && d.about[std::strlen(d.about) - 1] == '.' &&
                  !std::strstr(d.about, "next launch"),
              "%s: name of 30, about of 220 plain signs at most; a C row says nothing of when", d.name);
        CHECK(stab_vt_novar(d.field) == (W[k].n == 0) && (W[k].n > 0 || (!l.s && l.n == 0 && lkw_of(d.field) < 0 &&
                                                                          std::strstr(d.about, "Not on PS5 yet: "))),
              "%s: %s", d.name, W[k].n ? "values" : "no values, no grid, the about says Not on PS5 yet");
        if (W[k].n == 0)
            continue;
        CHECK(l.n == W[k].n && l.s && !std::strcmp(l.s[0], W[k].first) && !std::strcmp(l.s[l.n - 1], W[k].last),
              "%s: %d values \"%s\" .. \"%s\" (want %d \"%s\" .. \"%s\")", d.name, l.n, l.n > 0 ? l.s[0] : "",
              l.n > 0 ? l.s[l.n - 1] : "", W[k].n, W[k].first, W[k].last);
        for (int j = 0; j < l.n; j++)
        {
            CHECK(printable(l.s[j], 24) && std::strlen(l.s[j]) < sizeof(g_lkw_txt[0]) + (d.field == STAB_F_TSTATE ||
                                                                                          d.field == STAB_F_TLOOK ? 13u : 0u),
                  "%s value %d \"%s\": 24 plain signs at most (a made word: 11)", d.name, j, l.s[j]);
            for (int i = 0; i < j; i++)
                CHECK(std::strcmp(l.s[i], l.s[j]) != 0, "%s: values %d / %d differ", d.name, i, j);
        }
        const int g = lkw_of(d.field);
        if (g < 0)
            continue;
        /* the grid: every index <-> its value, the neutral index the design's bold word, "The game's" there only */
        CHECK(lkw_n(g) == l.n && l.s == &g_lkw_s[lkw_first(g)], "%s: the grid's %d words", d.name, lkw_n(g));
        for (int i = 0; i < lkw_n(g); i++)
            CHECK(lkw_index(g, lkw_value(g, i)) == i && (!std::strcmp(l.s[i], "The game's") ==
                                                         (lkw_value(g, i) == LKW_GRIDS[g].neutral)),
                  "%s: index %d -> %d -> %d \"%s\"", d.name, i, lkw_value(g, i), lkw_index(g, lkw_value(g, i)), l.s[i]);
        const int ni = lkw_index(g, LKW_GRIDS[g].neutral);
        CHECK(lkw_value(g, ni) == LKW_GRIDS[g].neutral && !std::strcmp(l.s[ni], W[k].neutral), "%s: neutral %d at %d \"%s\"",
              d.name, LKW_GRIDS[g].neutral, ni, l.s[ni]);
        CHECK(lkw_value(g, -1) == lkw_value(g, 0) && lkw_value(g, l.n) == lkw_value(g, l.n - 1) &&
                  lkw_index(g, -100000) == (LKW_GRIDS[g].step < 0 ? l.n - 1 : 0) &&
                  lkw_index(g, 100000) == (LKW_GRIDS[g].step < 0 ? 0 : l.n - 1),
              "%s: held at the ends", d.name);
    }
    for (const auto &pw : PCW)
    {
        const stab_names &l = e.names[pw.field];
        int n = 0;
        while (n < 10 && pw.w[n])
            n++;
        bool same = l.n == n && l.s;
        for (int j = 0; same && j < n; j++)
            same = !std::strcmp(l.s[j], pw.w[j]);
        CHECK(same, "%s: the PC's words", STAB_DEFS[def_of(pw.field)].name);
    }
    CHECK(LKW_NWORDS == 127 && lkw_n(-1) == 0 && lkw_n(LKW_N) == 0, "127 made words");
    for (int f = 0; f < STAB_NF; f++)
        CHECK((lkw_of(f) >= 0) == (f >= STAB_F_TEXP && !stab_vt_novar(f) && f != STAB_F_TSTATE && f != STAB_F_TLOOK),
              "field %d: a grid only for a ViceTuner value row", f);
    CHECK(lkw_of(STAB_F_TEXP) == LKW_EXP && lkw_of(STAB_F_TSAT) == LKW_SAT && lkw_of(STAB_F_TSTARS) == LKW_STARS &&
              lkw_of(STAB_F_TLOD) == LKW_LOD && lkw_of(STAB_F_TLENS) == LKW_LENS && lkw_of(STAB_F_VROOM) == -1 &&
              lkw_of(STAB_NF) == -1 && stab_vt_novar(STAB_F_TFLARE) && stab_vt_novar(STAB_F_TMOON) &&
              stab_vt_novar(STAB_F_TSKYAMB),
          "lkw_of: a field's grid; the three not on PS5");
    /* the PC's steps (FABLE-VPVT-PCALIGN-1219 1.1): off a step the nearest (a tie the lower) */
    CHECK(lkw_index(LKW_HDRW, 125) == 3 && lkw_index(LKW_HDRW, 130) == 3 && lkw_index(LKW_HDRW, 76) == 1 &&
              lkw_index(LKW_SHADOW, 115) == 3 && lkw_index(LKW_SHADOW, 110) == 3 && lkw_index(LKW_FAR, 60) == 0 &&
              lkw_value(LKW_HDRW, 3) == 150 && lkw_value(LKW_LOD, 1) == 75 && lkw_value(LKW_FAR, 2) == 130,
          "the PC's steps: 125 -> 150 %%, 130 -> 150 %%, 76 -> 75 %%, 115 -> 120 %%, 110 -> 120 %%, 60 -> 75 %%");
    for (int p = 1; p < VT_PRESET_COUNT; p++)
        CHECK(e.names[STAB_F_TLOOK].s[p] == VT_PRESET_NAMES[p], "Look %d: ViceTuner's \"%s\"", p, VT_PRESET_NAMES[p]);
    /* words in between */
    const stab_names &wm = e.names[STAB_F_TWARM], &bk = e.names[STAB_F_TBLACK], &gb = e.names[STAB_F_TGBLOOM],
                     &co = e.names[STAB_F_TCON];
    CHECK(!std::strcmp(wm.s[8], "-20") && !std::strcmp(wm.s[12], "+20") && !std::strcmp(bk.s[9], "95 %") &&
              !std::strcmp(gb.s[1], "10 %") && !std::strcmp(co.s[4], "90 %"),
          "the words between: -20, +20, 95 %%, Timecycle bloom 10 %%, Contrast 90 %%");
    /* the mirror rule (FABLE-VPVT-PCALIGN-1219 2): the nearest word, "The game's" only at the neutral exactly - off it,
     * the next word on its own side; a tie the lower */
    CHECK(lkw_index(LKW_EXP, 0) == 3 && lkw_index(LKW_EXP, 20) == 4 && lkw_index(LKW_EXP, 30) == 4 &&
              lkw_index(LKW_EXP, 25) == 4 && lkw_index(LKW_EXP, -10) == 2 && lkw_index(LKW_EXP, -120) == 1 &&
              lkw_index(LKW_EXP, -130) == 0 && lkw_index(LKW_EXP, 80) == 5,
          "Exposure: 0 The game's, 0.2 / 0.3 / 0.25 +0.5 EV, -0.1 -0.5 EV, -1.2 -1 EV, -1.3 -1.5 EV, 0.8 +1 EV");
    CHECK(lkw_index(LKW_SAT, 100) == 3 && lkw_index(LKW_SAT, 90) == 2 && lkw_index(LKW_SAT, 110) == 4 &&
              lkw_index(LKW_SAT, 180) == 5 && lkw_index(LKW_SAT, 170) == 5 && lkw_index(LKW_SAT, 10) == 0 &&
              lkw_index(LKW_SAT, 30) == 1,
          "Desaturation: 90 -> 75 %%, 110 -> 125 %%, 180 / 170 -> 150 %%, 10 -> 0 %%, 30 -> 50 %%");
    CHECK(lkw_index(LKW_GBLOOM, 60) == 3 && lkw_index(LKW_GBLOOM, 62) == 3 && lkw_index(LKW_GBLOOM, 63) == 4 &&
              lkw_index(LKW_GBLOOM, 110) == 6 && lkw_index(LKW_GBLOOM, 90) == 4 && lkw_index(LKW_CON, 105) == 6 &&
              lkw_index(LKW_WARM, -5) == 9 && lkw_index(LKW_WARM, 5) == 11 && lkw_index(LKW_STARS, 150) == 3 &&
              lkw_index(LKW_SUN, 100) == 2 && lkw_index(LKW_GRAIN, 0) == 1 && lkw_index(LKW_GRAIN, 1) == 0 &&
              lkw_value(LKW_VIG, 1) == 25 && lkw_index(LKW_VIG, 1) == 0 && lkw_value(LKW_LENS, 0) == 1,
          "off a grid: the nearest, never The game's off the neutral; The game's / Off: index 0 / 1 for 1 / 0");
    /* State's word by the look's state; no tick at this launch follows the rows as they are now */
    CHECK(stab_vt_state_word(STAB_VT_ST_READY, true) == STAB_LK_LIVE && stab_vt_state_word(STAB_VT_ST_READY, false) == STAB_LK_LIVE &&
              stab_vt_state_word(STAB_VT_ST_NOTICK, true) == STAB_LK_WAITING &&
              stab_vt_state_word(STAB_VT_ST_BYTES, true) == STAB_LK_VERSION &&
              stab_vt_state_word(STAB_VT_ST_BYTES, false) == STAB_LK_VERSION &&
              stab_vt_state_word(STAB_VT_ST_STOCK, true) == STAB_LK_STOCK &&
              stab_vt_state_word(STAB_VT_ST_STOCK, false) == STAB_LK_RESTART &&
              stab_vt_state_word(STAB_VT_ST_NEXT, false) == STAB_LK_RESTART &&
              stab_vt_state_word(STAB_VT_ST_NEXT, true) == STAB_LK_STOCK && stab_vt_state_word(-1, false) == STAB_LK_STOCK &&
              stab_vt_state_word(STAB_VT_NST, false) == STAB_LK_STOCK,
          "State: Live, Waiting, Not on this game version; Off / Restart as the rows are now");
    CHECK(stab_vt_state_idx(STAB_LK_LIVE) == 0 && stab_vt_state_idx(STAB_LK_RESTART) == 1 &&
              stab_vt_state_idx(STAB_LK_WAITING) == 2 && stab_vt_state_idx(STAB_LK_STOCK) == 3 &&
              stab_vt_state_idx(STAB_LK_VERSION) == 3 && STAB_VT_NSTATE == 4,
          "State as a value (the fallback): its four words; not on this version Off");
    const int ST = def_of(STAB_F_TSTATE), LK = def_of(STAB_F_TLOOK), SAT = def_of(STAB_F_TSAT), FAR = def_of(STAB_F_TFAR),
              GR = def_of(STAB_F_TGRAIN), MOON = def_of(STAB_F_TMOON);
    CHECK(std::strlen(STAB_LOCK_NAMES[STAB_LK_NOVAR]) <= 24 && !std::strcmp(STAB_LOCK_NAMES[STAB_LK_NOVAR], "Not on PS5 yet") &&
              stab_lock_reason(STAB_LK_NOVAR),
          "the lock word Not on PS5 yet, a reason");
    /* built: 21 rows in 7 sections, films or not; State its word, the three Not on PS5 yet, the rest open; at
     * LK_ST_BYTES every row "Not on this game version" */
    for (int nf : {72, 0})
        for (int st = 0; st < STAB_VT_NST; st++)
        {
            stab_pages &P = *fresh();
            stab_env f = env_of(nf, true, STAB_CAP_VT);
            const int word = stab_vt_state_word(st, true);
            stab_vt_locks(word, f.lock);
            CHECK(stab_build(P, f, g_vt), "ViceTuner page: build");
            CHECK(P.nrows[STAB_PG_VT] == 21 && P.nsec[STAB_PG_VT] == 7 && P.nrows[STAB_PG_VP] == 0,
                  "films %d state %d: 21 rows in 7 sections (%d %d)", nf, st, P.nrows[STAB_PG_VT], P.nsec[STAB_PG_VT]);
            CHECK(P.row[ST].one && P.row[ST].lock == word && !std::strcmp(shown(P, ST), STAB_LOCK_NAMES[word]),
                  "state %d: State \"%s\"", st, shown(P, ST));
            for (int i = first; i >= 0 && i < STAB_NDEFS; i++)
            {
                if (i == ST)
                    continue;
                const bool nv = stab_vt_novar(STAB_DEFS[i].field), bytes = st == STAB_VT_ST_BYTES;
                CHECK(P.row[i].listed && P.row[i].one == (bytes || nv) &&
                          (!P.row[i].one ||
                           !std::strcmp(shown(P, i), bytes ? "Not on this game version" : "Not on PS5 yet")),
                      "state %d: %s %s", st, STAB_DEFS[i].name, P.row[i].one ? shown(P, i) : "open");
            }
            delete &P;
        }
    /* a sync: a value row's pick taken, State's refused; the look's site refused: every pick refused, then open again */
    {
        stab_pages &P = *fresh();
        stab_env f = env_of(0, true, STAB_CAP_VT);
        stab_vt_locks(STAB_LK_STOCK, f.lock);
        (void)stab_build(P, f, g_vt);
        const stab_hold ok = {true};
        stab_sync_out o;
        stab_vals v{};
        v.v[STAB_F_TSAT] = lkw_index(LKW_SAT, 100), v.v[STAB_F_TFAR] = lkw_index(LKW_FAR, 100);
        v.v[STAB_F_TGRAIN] = lkw_index(LKW_GRAIN, 1);
        stab_sync_rows(P, v, ok, o);
        CHECK(!std::strcmp(shown(P, ST), "Off: the game's values") &&
                  !std::strcmp(P.L.s[P.row[SAT].value - STAB_LABELS], "The game's") &&
                  !std::strcmp(P.L.s[P.row[GR].value - STAB_LABELS], "The game's") &&
                  !std::strcmp(P.L.s[P.row[LK].value - STAB_LABELS], "Off") && !std::strcmp(shown(P, MOON), "Not on PS5 yet"),
              "the words: Off, The game's, The game's, Off; Moon Not on PS5 yet");
        P.row[SAT].value = stab_hash(P.row[SAT].first + (uint32_t)lkw_index(LKW_SAT, 125));
        P.row[FAR].value = stab_hash(P.row[FAR].first + (uint32_t)lkw_index(LKW_FAR, 130));
        P.row[ST].value = stab_hash(P.row[ST].first);
        P.row[MOON].value = stab_hash(P.row[SAT].first);
        stab_sync_rows(P, v, ok, o);
        CHECK(o.taken == 2 && o.refused == 2 && lkw_value(LKW_SAT, v.v[STAB_F_TSAT]) == 125 &&
                  lkw_value(LKW_FAR, v.v[STAB_F_TFAR]) == 130 && P.row[ST].value == P.row[ST].lock_w &&
                  P.row[MOON].value == P.row[MOON].lock_w,
              "Desaturation 125 %% and Far clip 130 %% taken, State's and Moon's words refused and put back");
        uint8_t lk[STAB_NDEFS] = {};
        stab_vt_locks(STAB_LK_RESTART, lk);
        CHECK(stab_apply_locks(P, lk) == 1 && !std::strcmp(shown(P, ST), "Restart the game once"), "State: Restart the game once");
        stab_refresh_rows(P, v, nullptr, o);
        CHECK(P.row[ST].value == P.row[ST].lock_w, "the second pass: State's new word");
        stab_vt_locks(STAB_LK_VERSION, lk);
        CHECK(stab_apply_locks(P, lk) == 21 && !std::strcmp(shown(P, MOON), "Not on this game version"),
              "not on this game version: the 21 rows locked, Moon too");
        P.row[SAT].value = stab_hash(P.row[SAT].first + 3u);
        stab_sync_rows(P, v, ok, o);
        CHECK(o.taken == 0 && o.refused == 1 && lkw_value(LKW_SAT, v.v[STAB_F_TSAT]) == 125 &&
                  P.row[SAT].value == P.row[SAT].lock_w,
              "... a pick refused, the lock word back");
        stab_vt_locks(STAB_LK_LIVE, lk);
        CHECK(stab_apply_locks(P, lk) == 21 && !P.row[SAT].one && !std::strcmp(shown(P, ST), "Live") &&
                  !std::strcmp(shown(P, MOON), "Not on PS5 yet"),
              "the hook in: open, Live; Moon Not on PS5 yet again");
        stab_refresh_rows(P, v, nullptr, o);
        CHECK(!std::strcmp(P.L.s[P.row[SAT].value - STAB_LABELS], "125 %"), "... Desaturation's word again");
        delete &P;
    }
    /* the fallback (STAB_LOCK_ONE 0): State shows its reading as a value; not on this version every row keeps its values
     * and its about says why; the three with no values are not listed (as the PC with a value the title lacks) */
    for (int word : {(int)STAB_LK_VERSION, (int)STAB_LK_LIVE})
    {
        stab_pages &P = *fresh();
        stab_env f = env_of(72, true, STAB_CAP_VT);
        f.lock_keep = true;
        stab_vt_locks(word, f.lock);
        (void)stab_build(P, f, g_vt);
        CHECK(P.nrows[STAB_PG_VT] == 18 && P.nsec[STAB_PG_VT] == 7 && !P.row[MOON].listed &&
                  !P.row[def_of(STAB_F_TFLARE)].listed && !P.row[def_of(STAB_F_TSKYAMB)].listed && !P.row[ST].one &&
                  P.row[ST].count == 4 && !std::strcmp(P.L.s[P.row[ST].first + 1], "Restart the game once"),
              "the fallback (%d): 18 rows in 7 sections, the three not listed, State's four values", word);
        CHECK(P.row[SAT].lock == (word == STAB_LK_VERSION ? STAB_LK_VERSION : STAB_LK_NONE) && P.row[SAT].count == 6 &&
                  (word != STAB_LK_VERSION ||
                   P.row[SAT].attr.about[0] == stab_hash((uint32_t)P.lock_about_lab[STAB_LK_VERSION])),
              "the fallback: a row keeps its values, the about says Not on this game version");
        delete &P;
    }
}

int main(void)
{
    test_labels();
    test_vpvt_pages();
    test_locks();
    test_vp_page();
    test_vt_page();
    test_pages();
    test_view();
    test_lview();
    test_lens_span();
    test_film3_rows();
    test_dof_rows();
    test_soft();
    test_extra();
    test_cars();
    test_pc_words();
    test_ev_row();
    test_pc_order();
    test_abouts();
    test_filmoff_abouts();
    test_getter();
    test_values();
    test_sync();
    test_tab_fill();
    test_pool();
    test_tabs();
    test_card();
    std::printf("stab_test: %d checks, %d failed\n", g_checks, g_fails);
    return g_fails ? 1 : 0;
}
