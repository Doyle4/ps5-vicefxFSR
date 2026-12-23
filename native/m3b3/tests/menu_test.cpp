/* Host test of the in-game menu's Game graphics pages (native/m3b3/menu_draw.h md_build_gg_pages, F4z2 part B;
 * ps5-fsr4-lite THIET-KE-F4Z2-SERIES-S.md v2 B5 and section 6, critique 2 M1, M5, M6, n8-n12). Built like
 * menu_preview.cpp (the console's own drawing code on a PC), under ASan + UBSan:
 *   - MD_PAGES 14 (F4z3: pages 10 / 11, the full list; 12 / 13 the VI-Patch page), every page at most 10 rows; page 5's rows, the four pages' members in seriess_rows.h's order, the
 *     water reflection pair on none; the Upscaling page's Game graphics row right after the Graphics menu row;
 *   - Circle's way back (md_gg_back) and the page rows (md_gg_action);
 *   - each page state (OFF, Game graphics OFF, Pro, over 32 KiB, not installed at this launch, ON from the next launch,
 *     no pass, normal) and each row state (the launch row against the next launch's, kept, changed back; Lighter
 *     shadows; small_cull; outside the range; the lowest; a child row; the Graphics tab; the sun shadow);
 *   - no choice above the game's own value on any row (Rt*, BvhQuality included), the sun shadow GAME-less: PRESET /
 *     MEDIUM, MEDIUM only when the game's is LOW, HIGH or ULTRA;
 *   - every help: exactly two lines, each within 848 px of MF_HELP, at the widest values; labels within 520 px of
 *     MF_ROW (capitals); the page titles within the header;
 *   - md_render of every page with every row selected (no crash, no out-of-bounds);
 *   - F5f: the Fan row on Tuning in every state, its switches, the clamp and the rewrite loop's plan (fan_switch.h).
 *   - F6f: the Multiplier row held at X2 while the Generator row is not FSR3.
 *   - the Menu button row (menu_key.h): its page and place in every generator / HDR mix, values, label, help.
 *   - MD_VICE (the FSR4 build's Vice City look): the header's texts clear of the sun and the stars at their widest; the
 *     sun, a stripe, a palm where they belong; nothing of the scene below the horizon or by the right border.
 *   - the VI-Patch page (pages 18 / 19, md_vp_*; THIET-KE-VIPATCH-MENU.md): the hub and group rows, the families'
 *     selector writing one switch, the old xml-<id> pick moved to its slot, R2 both ways, R7, R9's refusal and the room
 *     as the payload's (section 3's 120 / 80 / 32), the frame-rate / resolution entries nowhere, the built-in list's
 *     screens, Circle's way back, every label within 20 characters and every help line within 848 px, md_render;
 *     VI-Patch step 2: the list's eighth number (the first stage) and #codemem, the room by mode (OFF and TRIAL
 *     120 / 80 / 32, PROVEN all), the Code room help in TRIAL.
 *   bash native/m3b3/tests/run_menu_test.sh */
#include <stdio.h>
#include <string>
#include <stdlib.h>
#include <vector>

#include "../menu_draw.h"
#include "../wlp_menu.h" /* #37 L2: the lens picture card (test_lenspic) */

static int g_fail = 0;
static long g_checks = 0;
/* F4z3: the own choices and the piece's bits are 128 (ss_bits) */
static ss_bits B1(int bit)
{
    ss_bits b = {};
    ss_bit_set(&b, (unsigned)bit);
    return b;
}
static ss_bits B2(int a, int c)
{
    ss_bits b = B1(a);
    ss_bit_set(&b, (unsigned)c);
    return b;
}
static ss_bits ALL_V2(void) /* every bit of the 45 rows */
{
    ss_bits b = {};
    for (int i = 0; i < SS_NROWS; i++)
        ss_bit_set(&b, (unsigned)i);
    return b;
}
static ss_bits ALL128(void)
{
    ss_bits b;
    b.w[0] = b.w[1] = ~0ull;
    return b;
}
#define CHECK(c, ...)                                                                                                  \
    do                                                                                                                 \
    {                                                                                                                  \
        g_checks++;                                                                                                    \
        if (!(c))                                                                                                      \
        {                                                                                                              \
            if (g_fail < 60)                                                                                           \
            {                                                                                                          \
                printf("FAIL (line %d): ", __LINE__);                                                                  \
                printf(__VA_ARGS__);                                                                                   \
                printf("\n");                                                                                          \
            }                                                                                                          \
            g_fail++;                                                                                                  \
        }                                                                                                              \
    } while (0)

static const float HELP_W = (float)(MD_W - 2 * MD_L); /* 848 */
static float g_help_max = 0.f;
static char g_help_max_s[248] = "";

static int bit_of(const char *name)
{
    for (int i = 0; i < SS3_NROWS; i++)
        if (strcmp(k_ss_rows[i].name, name) == 0)
            return k_ss_rows[i].bit;
    return -1;
}
static const ss_row *row_of(int bit)
{
    return ss_row_by_bit((unsigned)bit);
}
/* the row of a member on its page, -1: not there */
static int row_at(int page, int bit)
{
    for (int i = 0; i < g_md_rcount[page]; i++)
        if (g_md_rowid[page][i] == MD_GG_ID_BIT + bit)
            return i;
    return -1;
}
static int page_of(int bit)
{
    const ss_row *r = row_of(bit);
    return r && r->page ? MD_GG + r->page : -1;
}
static const md_item &item_of(int bit)
{
    static md_item none = {};
    const int p = page_of(bit), i = p >= 0 ? row_at(p, bit) : -1;
    return i >= 0 ? g_md_rows[p][i] : none;
}
static const md_gg_row &ggr_of(int bit)
{
    static md_gg_row none = {};
    const int p = page_of(bit), i = p >= 0 ? row_at(p, bit) : -1;
    return i >= 0 ? g_md_ggr[p - MD_GG][i] : none;
}
static int val_of(int bit)
{
    const int p = page_of(bit), i = p >= 0 ? row_at(p, bit) : -1;
    return i >= 0 ? g_md_gg_val[p][i] : -9;
}
/* the help's second line (or "" with one line) */
static const char *line2(const char *h)
{
    const char *nl = h ? strchr(h, '\n') : nullptr;
    return nl ? nl + 1 : "";
}
static bool line1_has(const char *h, const char *s)
{
    const char *nl = strchr(h, '\n');
    const char *at = strstr(h, s);
    return at && (!nl || at < nl);
}
/* a help: exactly two lines, each within 848 px */
static void check_help(const char *h, const char *where)
{
    CHECK(h && *h, "%s: no help", where);
    if (!h)
        return;
    int nl = 0;
    for (const char *p = h; *p; p++)
        nl += *p == '\n';
    CHECK(nl == 1, "%s: %d line breaks in \"%s\"", where, nl, h);
    char line[240];
    for (const char *p = h; *p;)
    {
        const char *e = strchr(p, '\n');
        const size_t n = e ? (size_t)(e - p) : strlen(p);
        snprintf(line, sizeof(line), "%.*s", (int)n, p);
        const float w = md_text_w(MF_HELP, line, 0.f);
        CHECK(w <= HELP_W, "%s: %.1f px > 848: \"%s\"", where, w, line);
        if (w > g_help_max)
            g_help_max = w, snprintf(g_help_max_s, sizeof(g_help_max_s), "%s", line);
        p += n + (e ? 1 : 0);
    }
}

/* the normal pages, so md_row_of(4, IT_GAMEGFX) has its page (with /data/viceFx/ps5-fg-menu-gamegfx: DESIGN-GAMEBLOOM-1219
 * commit 3 puts Original game there without it, test_origgame) */
static void build_main(void)
{
    md_state s = {};
    s.gamegfx_row = true;
    s.render_top = 0;
    s.npresets = 1;
    s.preset_names[0] = "AUTO";
    s.preset_names[1] = "CUSTOM";
    md_build_pages(s);
}
/* a base PS5 with Game graphics on, the piece in and passed, the game's values as base_val, now = game, every row of
 * this launch's table a note (no preset, no own choices at this launch) */
static uint32_t base_val(const ss_row *r)
{
    switch (r->type)
    {
    case SS_T_QUALITY:
        return 2; /* HIGH */
    case SS_T_BOOL:
        return 1;
    default:
        return r->nchoices ? r->choice_val[r->nchoices - 1] : 0; /* the highest choice */
    }
}
static md_gg normal(void)
{
    md_gg g;
    memset(&g, 0, sizeof(g));
    g.on = true, g.preset = 0, g.on_start = true, g.any_start = true;
    g.live.allow = true, g.live.installed = true, g.live.tab_ok = true, g.live.runs = 1;
    for (int i = 0; i < SS_NROWS; i++)
    {
        const ss_row *r = &k_ss_rows[i];
        g.live.game[r->bit] = g.live.now[r->bit] = base_val(r);
        ss_bit_set(&g.live.game_known, r->bit), ss_bit_set(&g.live.now_known, r->bit);
        g.live.tab_kind[r->bit] = (uint8_t)(SS_OP_NOTE * 2 + (r->kind & 1u));
    }
    g.live.game[bit_of("WaterQuality")] = 4; /* the parent at the Series S value: no "not proven" */
    return g;
}
/* this launch's table as the plan of g (as if g were what the launch started with) */
static void launch_as(md_gg &g)
{
    for (int i = 0; i < SS_NROWS; i++)
    {
        const ss_row *r = &k_ss_rows[i];
        uint32_t v = 0;
        const uint8_t k = md_gg_plan(g, r, &v);
        g.live.tab_kind[r->bit] = k ? k : (uint8_t)(SS_OP_NOTE * 2 + (r->kind & 1u));
        g.live.tab_val[r->bit] = k ? v : 0;
    }
}
static void build(const md_gg &g)
{
    build_main();
    md_build_gg_pages(g);
}

static void test_structure(void)
{
    /* M1 (THIET-KE-TRAINER2.md 5): the page numbers of 3.1 - LOOK & WORLD and TRAINER keep theirs, its four pages after;
     * all4: the VI-Patch page after them (18 / 19) */
    CHECK(MD_PAGES == 25 && MD_WF == 20 && MD_WL == 21 && MD_WA == 22 && MD_WX == 23 && MD_WC == 24 && MD_VP == 18 && MD_VPG == 19 && MD_LK == 12 && MD_TR == 13 && MD_TRP == 14 && MD_TRW == 15 && MD_TRV == 16 && MD_TRO == 17 &&
              MD_LK >= MD_GG + MD_GG_NPAGES,
          "MD_PAGES %d, LOOK & WORLD %d, the Trainer %d, its pages %d..%d, VI-Patch %d / %d", MD_PAGES, MD_LK, MD_TR, MD_TRP,
          MD_TRO, MD_VP, MD_VPG);
    for (int p = 0; p < MD_PAGES; p++)
        CHECK(MD_TR_IS_SUB(p) == (p >= 14 && p <= 17), "MD_TR_IS_SUB(%d)", p);
    md_gg g = normal();
    build(g);
    for (int p = 0; p < MD_PAGES; p++)
        CHECK(g_md_rcount[p] <= MD_MAX_ITEMS, "page %d has %d rows", p, g_md_rcount[p]);
    CHECK(g_md_rcount[MD_GG] == 7, "page 5: %d rows", g_md_rcount[MD_GG]);
    static const int WANT[4] = {10, 9, 7, 10}; /* seriess-rt: RT BVH on Lighting */
    for (int k = 0; k < 4; k++)
        CHECK(g_md_rcount[MD_GG + 1 + k] == WANT[k], "page %d: %d rows, want %d", MD_GG + 1 + k, g_md_rcount[MD_GG + 1 + k],
              WANT[k]);
    CHECK(g_md_rowid[MD_GG][0] == MD_GG_ID_ON && g_md_rowid[MD_GG][1] == MD_GG_ID_PRESET &&
              g_md_rowid[MD_GG][2] == MD_GG_ID_SUB && g_md_rowid[MD_GG][5] == MD_GG_ID_SUB + 3 &&
              g_md_rowid[MD_GG][6] == MD_GG_ID_RESET,
          "page 5's rows");
    CHECK(strcmp(g_md_rows[MD_GG][1].label, "Graphics preset") == 0, "n9: Graphics preset, not Preset");
    CHECK(g_md_rows[MD_GG][1].nvals == 4 && strcmp(g_md_rows[MD_GG][1].vals[0], "GAME") == 0 &&
              strcmp(g_md_rows[MD_GG][1].vals[1], "SERIES X") == 0 && strcmp(g_md_rows[MD_GG][1].vals[2], "SERIES S") == 0 &&
              strcmp(g_md_rows[MD_GG][1].vals[3], "SERIES S LOW") == 0,
          "the preset's values (F4z3: GAME / SERIES X / SERIES S / SERIES S LOW)");
    CHECK(g_md_rcount[MD_GG + 5] == 0 && g_md_rcount[MD_GG + 6] == 0, "full list off: pages 10 / 11 empty");
    /* the members, in the table's order, every one of its page and none else */
    for (int k = 0; k < 4; k++)
    {
        int last = -1, i = 0;
        for (int b = 0; b < SS_NROWS; b++)
            if (row_of(b)->page == k + 1)
            {
                const int at = row_at(MD_GG + 1 + k, b);
                CHECK(at == i && at > last, "%s on page %d at row %d", row_of(b)->name, MD_GG + 1 + k, at);
                last = at, i++;
            }
    }
    CHECK(page_of(bit_of("WaterReflectionResX")) < 0 && page_of(bit_of("WaterReflectionResY")) < 0,
          "L10: the water reflection pair on no page");
    CHECK(page_of(bit_of("BvhQuality")) == MD_GG + 2 && page_of(bit_of("VolumetricsQuality")) < 0,
          "seriess-rt: RT BVH on Lighting; the volumetrics note row on no page");
    /* the Upscaling page: Game graphics right after the Graphics menu row */
    /* all39d: the Graphics menu row hidden (MD_GFXTAB_ROW 0): Game graphics comes after Keep after restart */
    const int gt0 = md_row_of(4, IT_GFXTAB), gg = md_row_of(4, IT_GAMEGFX);
    const int gt = MD_GFXTAB_ROW ? gt0 : md_row_of(4, IT_ULKEEP);
    CHECK(gt >= 0 && gg == gt + 1 && (MD_GFXTAB_ROW || gt0 < 0), "Upscaling: Graphics menu at %d, Game graphics at %d", gt0, gg);
    CHECK(g_md_rcount[4] + (G6_FSR4_F4 ? 0 : 3) <= MD_MAX_ITEMS, "Upscaling with the F4 rows: %d + 3",
          g_md_rcount[4]);
    check_help(MD_IT[IT_GAMEGFX].help, "IT_GAMEGFX");
    /* F5e: Game TAA under FSR4 is on the page again in FSR4 builds (right after Game graphics), the render-switch
     * test row is not */
    CHECK(md_row_of(4, IT_F4TAA) == (G6_FSR4_F4 ? gg + 1 : -1) && md_row_of(4, IT_F4R_KIT) < 0,
          "Upscaling: Game TAA under FSR4 at %d, the render-switch test at %d", md_row_of(4, IT_F4TAA),
          md_row_of(4, IT_F4R_KIT));
    check_help(MD_IT[IT_F4TAA].help, "IT_F4TAA");
    /* F5g: the Multiplier row - FSR4 builds' main page, right under Frame gen; four values; the page within its rows */
    CHECK(md_row_of(0, IT_FGMULT) == (G6_FSR4_F4 ? md_row_of(0, IT_F4FG) + 1 : -1), "main: Multiplier at %d",
          md_row_of(0, IT_FGMULT));
    CHECK(g_md_rcount[0] <= MD_MAX_ITEMS, "main has %d rows", g_md_rcount[0]);
    /* WMENU3 L1 (owner 12-17): no Color & contrast; Tuning, Upscaling, Game patches one up */
    {
#if G6_FSR4_F4
        static const int WANT_MAIN[] = {IT_PRESET, IT_MODE, IT_F4FG, IT_FGMULT, IT_GEN, IT_RCAS, IT_TUNING, IT_UPSCALE, IT_PATCHES, IT_LANG};
#else
        static const int WANT_MAIN[] = {IT_PRESET, IT_MODE, IT_GEN, IT_RCAS, IT_TUNING, IT_UPSCALE, IT_PATCHES, IT_LANG};
#endif
        const int nw = (int)(sizeof(WANT_MAIN) / sizeof(WANT_MAIN[0]));
        CHECK(g_md_rcount[0] == nw, "main: %d rows, want %d", g_md_rcount[0], nw);
        for (int i = 0; i < nw; i++)
            CHECK(md_row_of(0, WANT_MAIN[i]) == i, "main: item %d at %d, want %d", WANT_MAIN[i], md_row_of(0, WANT_MAIN[i]), i);
        for (int p = 0; p < MD_PAGES; p++)
            CHECK(md_row_of(p, IT_COLOR) < 0, "page %d: no Color & contrast row", p);
    }
    CHECK(MD_IT[IT_FGMULT].nvals == 4 && strcmp(MD_IT[IT_FGMULT].vals[0], "DYNAMIC (BETA)") == 0 &&
              strcmp(MD_IT[IT_FGMULT].vals[3], "X4") == 0,
          "Multiplier: DYNAMIC / X2 / X3 / X4");
    check_help(MD_IT[IT_FGMULT].help, "IT_FGMULT");
    /* the titles in the header (the sparkle at MD_W - MD_INSET - 150) */
    for (int k = 0; k < MD_GG_NPAGES; k++)
    {
        const float w = md_text_w(MF_SUB, MD_GG_TITLES[k], 7.f);
        CHECK(MD_L + 2 + w <= MD_W - MD_INSET - 150 - 20, "title %s %.1f px", MD_GG_TITLES[k], w);
    }
}

static void test_labels(void)
{
    md_gg g = normal();
    build(g);
    for (int p = MD_GG; p < MD_GG + MD_GG_NPAGES; p++)
        for (int i = 0; i < g_md_rcount[p]; i++)
        {
            char caps[128];
            const char *l = md_caps(g_md_rows[p][i].label, caps, sizeof(caps));
            const float w = md_text_w(MF_ROW, l, 0.f);
            CHECK(w <= 520.f, "n8: label \"%s\" (page %d) is %.1f px > 520", l, p, w);
        }
}

static void test_back_and_actions(void)
{
    md_gg g = normal();
    build(g);
    int row = -9;
    CHECK(md_gg_back(MD_GG, &row) == 4 && row == md_row_of(4, IT_GAMEGFX), "Circle on 5 -> Upscaling's row (%d)", row);
    for (int k = 0; k < 4; k++)
    {
        row = -9;
        CHECK(md_gg_back(MD_GG + 1 + k, &row) == MD_GG && row == 2 + k, "Circle on %d -> page 5 row %d (%d)",
              MD_GG + 1 + k, 2 + k, row);
        int to = -1;
        CHECK(md_gg_action(g, MD_GG, 2 + k, false, &to) == 3 && to == MD_GG + 1 + k, "page row %d opens %d", k, to);
    }
    for (int p = 0; p < MD_GG; p++)
        CHECK(md_gg_back(p, &row) < 0, "page %d is not a Game graphics page", p);
    /* Reset own choices: greyed with none, clears the 40 manual keys' */
    CHECK(g_md_rows[MD_GG][6].greyed, "Reset greyed with no own choice");
    int to = -1;
    CHECK(md_gg_action(g, MD_GG, 6, true, &to) == 0, "Reset greyed does nothing");
    const int d = bit_of("DecalQuality"), p2 = bit_of("pOMQuality");
    g.pick_set = B2(d, p2), g.pick[d] = 0, g.pick[p2] = 1;
    build(g);
    CHECK(!g_md_rows[MD_GG][6].greyed && strstr(g_md_rows[MD_GG][6].help, "Takes the 2 own choices"), "Reset: %s",
          g_md_rows[MD_GG][6].help);
    CHECK(md_gg_action(g, MD_GG, 6, false, &to) == 0, "Reset needs Cross");
    CHECK(md_gg_action(g, MD_GG, 6, true, &to) == 2 && !ss_bit_any(&g.pick_set), "Reset clears");
    check_help(g_md_rows[MD_GG][6].help, "Reset");
}

static void test_page_states(void)
{
    /* -off: everything greyed */
    md_gg g = normal();
    g.live.off = true;
    build(g);
    for (int p = MD_GG; p < MD_GG + MD_GG_NPAGES; p++)
        for (int i = 0; i < g_md_rcount[p]; i++)
            if (g_md_rows[p][i].nvals)
                CHECK(g_md_rows[p][i].greyed, "-off: page %d row %d greyed", p, i);
    CHECK(strstr(item_of(bit_of("LodScale")).help, "OFF (/data/viceFx/ps5-fg-patch-seriess-off)") != nullptr, "-off help");
    CHECK(md_gg_pick(g, MD_GG, 0, 1) == 0 && md_gg_pick(g, MD_GG, 1, 1) == 0, "-off: nothing changes");

    /* Game graphics OFF: members greyed, the preset not (n10) */
    g = normal();
    g.on = false;
    build(g);
    CHECK(g_md_gg_val[MD_GG][0] == 0 && !g_md_rows[MD_GG][0].greyed, "the Game graphics row OFF, changeable");
    CHECK(!g_md_rows[MD_GG][1].greyed, "n10: the preset row is not greyed with Game graphics OFF");
    CHECK(item_of(bit_of("LodScale")).greyed && strstr(item_of(bit_of("LodScale")).help, "Turn Game graphics ON"),
          "Game graphics OFF: members greyed");
    CHECK(md_gg_pick(g, MD_GG, 0, 1) == 1 && g.on, "Game graphics -> ON");

    /* a Pro without -pro: Game / Now shown, greyed; the preset greyed */
    g = normal();
    g.live.allow = false;
    build(g);
    const md_item &lod = item_of(bit_of("LodScale"));
    CHECK(lod.greyed && line1_has(lod.help, "Game: 4. Now: 4.") &&
              strcmp(line2(lod.help), "A Pro keeps the game’s values (patch-seriess-pro).") == 0,
          "Pro: %s", lod.help);
    CHECK(g_md_rows[MD_GG][1].greyed && strstr(g_md_rows[MD_GG][1].help, "seriess-pro"), "Pro: the preset greyed");

    /* over 32 KiB */
    g = normal();
    g.file_big = true;
    build(g);
    CHECK(item_of(bit_of("LodScale")).greyed && strstr(item_of(bit_of("LodScale")).help, "Over 32 KiB"), "big: %s",
          item_of(bit_of("LodScale")).help);
    CHECK(strstr(g_md_rows[MD_GG][0].help, "over\n32 KiB") && g_md_rows[MD_GG][6].greyed, "big: page 5 says it");

    /* M6.3: not in at this launch although a switch was on as it started / turned on in this session */
    g = normal();
    g.live.installed = false, g.live.runs = 0, g.live.game_known = ss_bits{}, g.live.now_known = ss_bits{}, g.live.tab_ok = false;
    build(g);
    const md_item &sk = item_of(bit_of("LodScale"));
    CHECK(!sk.greyed && strcmp(line2(sk.help), "Not installed at this launch: see ps5-fg-loader.txt") == 0 &&
              line1_has(sk.help, "Game: not known yet."),
          "skipped: %s", sk.help);
    CHECK(sk.nvals == 1 + row_of(bit_of("LodScale"))->nchoices, "M1: the game's value not known: every choice (%d)",
          sk.nvals);
    g.any_start = false, g.on_start = false;
    build(g);
    CHECK(strcmp(line2(item_of(bit_of("LodScale")).help), "ON from the next launch.") == 0, "next launch: %s",
          item_of(bit_of("LodScale")).help);
    CHECK(strstr(g_md_rows[MD_GG][0].help, "ON from the next launch"), "page 5: %s", g_md_rows[MD_GG][0].help);

    /* in, no pass */
    g = normal();
    g.live.runs = 0, g.live.game_known = ss_bits{};
    build(g);
    CHECK(strstr(item_of(bit_of("LodScale")).help, "did not pass the hook") && !item_of(bit_of("LodScale")).greyed,
          "no pass: %s", item_of(bit_of("LodScale")).help);
}

static void test_row_states(void)
{
    const int lod = bit_of("LodScale"), decal = bit_of("DecalQuality"), sun = bit_of("DirectionalShadowQuality");
    /* (1) this launch's row differs from the next launch's: an own choice made now */
    md_gg g = normal();
    launch_as(g);
    ss_bit_set(&g.pick_set, decal), g.pick[decal] = 0;
    build(g);
    CHECK(strcmp(line2(item_of(decal).help), "Applies at the next launch.") == 0, "(1) %s", item_of(decal).help);
    CHECK(val_of(decal) >= 1 && strcmp(item_of(decal).vals[val_of(decal)], "LOW") == 0, "the pick shown: %d",
          val_of(decal));
    /* (1) also the preset changed */
    g = normal();
    launch_as(g);
    g.preset = 1;
    build(g);
    CHECK(strcmp(line2(item_of(bit_of("LocalShadowQuality")).help), "Applies at the next launch.") == 0,
          "(1) preset: %s", item_of(bit_of("LocalShadowQuality")).help);

    /* (2) the same row, not written: a choice above the game's own (pasted) */
    g = normal();
    g.live.game[decal] = g.live.now[decal] = 1; /* MEDIUM */
    ss_bit_set(&g.pick_set, decal), g.pick[decal] = 3; /* ULTRA, from another file */
    launch_as(g);
    build(g);
    const md_item &kd = item_of(decal);
    CHECK(strcmp(line2(kd.help), "Kept: the game’s own value is already lower.") == 0, "(2) %s", kd.help);
    CHECK(val_of(decal) == kd.nvals && strcmp(kd.vals[kd.nvals], "ULTRA") == 0, "(2) ULTRA shown only (%d of %d)",
          val_of(decal), kd.nvals);

    /* (3) the same row, written, still in effect: what a change does */
    g = normal();
    ss_bit_set(&g.pick_set, decal), g.pick[decal] = 0;
    launch_as(g);
    ss_bit_set(&g.live.mask, decal), g.live.now[decal] = 0;
    build(g);
    CHECK(strcmp(line2(item_of(decal).help), "Applies at the next launch.") == 0 &&
              line1_has(item_of(decal).help, "Game: HIGH. Now: LOW."),
          "(3) %s", item_of(decal).help);
    /* (4) ... and put back by the game */
    g.live.now[decal] = 2;
    build(g);
    CHECK(strcmp(line2(item_of(decal).help), "The game changed it back; again at the next launch.") == 0, "(4) %s",
          item_of(decal).help);
    /* the sun shadow's set: in effect only at exactly MEDIUM */
    g = normal();
    ss_bit_set(&g.pick_set, sun), g.pick[sun] = 1;
    launch_as(g);
    ss_bit_set(&g.live.mask, sun), g.live.now[sun] = 1;
    build(g);
    CHECK(strcmp(line2(item_of(sun).help), "MEDIUM is the cheapest (1280); LOW is 1536.") == 0, "sun set: %s",
          item_of(sun).help);
    g.live.now[sun] = 0;
    build(g);
    CHECK(strcmp(line2(item_of(sun).help), "The game changed it back; again at the next launch.") == 0,
          "sun put back: %s", item_of(sun).help);

    /* Lighter shadows: the two rows held */
    g = normal();
    g.lightgfx = true;
    build(g);
    const md_item &hs = item_of(sun), &hv = item_of(bit_of("VolumetricsLightingQuality"));
    CHECK(hs.greyed && line1_has(hs.help, "Held at MEDIUM by Lighter shadows.") &&
              strcmp(line2(hs.help), "/data/viceFx/ps5-fg-patch-lightgfx-off lets this row work.") == 0,
          "L11 sun: %s", hs.help);
    CHECK(hv.greyed && line1_has(hv.help, "Held at LOW by Lighter shadows."), "L11 volumetrics: %s", hv.help);
    int held = 0;
    for (int p = MD_GG + 1; p < MD_GG + MD_GG_NPAGES; p++)
        for (int i = 0; i < g_md_rcount[p]; i++)
            held += strstr(g_md_rows[p][i].help, "Lighter shadows") != nullptr;
    CHECK(held == 2, "exactly two rows held (%d)", held);

    /* small_cull: not offered yet */
    const md_item &sc = item_of(bit_of("SmallCullThreshold"));
    CHECK(sc.greyed && strcmp(line2(sc.help), "Not offered yet: not measured on a PS5.") == 0 && sc.nvals == 1,
          "N12: %s", sc.help);

    /* outside the range (n10) */
    g = normal();
    g.live.game[decal] = 4, g.live.game[lod] = 0xbf800000u; /* quality 4; -1.0 */
    build(g);
    CHECK(item_of(decal).greyed && strcmp(line2(item_of(decal).help), "The game’s value 4 is outside 0..3: left alone.") == 0,
          "n10: %s", item_of(decal).help);
    CHECK(item_of(lod).greyed && strstr(item_of(lod).help, "outside its range"), "n10 float: %s", item_of(lod).help);
    CHECK(item_of(decal).nvals == 1, "outside: no choice");

    /* the lowest already */
    g = normal();
    g.live.game[decal] = 0;
    build(g);
    CHECK(item_of(decal).greyed && strcmp(line2(item_of(decal).help), "The game’s own value is already the lowest.") == 0,
          "lowest: %s", item_of(decal).help);

    /* M5: a child of WaterQuality while it is not 4 */
    g = normal();
    const int wl = bit_of("WaterLightingQuality");
    build(g);
    CHECK(strcmp(line2(item_of(wl).help), "Applies at the next launch.") == 0, "parent 4: %s", item_of(wl).help);
    g.live.game[bit_of("WaterQuality")] = 2;
    build(g);
    CHECK(strcmp(line2(item_of(wl).help), "Applies at the next launch. Not proven on this console.") == 0,
          "parent 2: %s", item_of(wl).help);
    CHECK(strcmp(line2(item_of(bit_of("VolumetricsLightingQuality")).help), "Applies at the next launch.") == 0,
          "M5: volumetric lighting has no parent: %s", item_of(bit_of("VolumetricsLightingQuality")).help);

    /* L16: the Graphics Settings tab */
    g = normal();
    g.gfxtab = true;
    build(g);
    CHECK(strcmp(line2(item_of(decal).help), "Next launch here; at once in the game’s Graphics tab.") == 0, "tab: %s",
          item_of(decal).help);
    CHECK(strcmp(line2(item_of(bit_of("SsroSampleCount")).help), "Applies at the next launch.") == 0,
          "not in the tab: %s", item_of(bit_of("SsroSampleCount")).help);
}

/* no choice above the game's own value, at every game value a row can have */
static void test_lower_only(void)
{
    const int sun = bit_of("DirectionalShadowQuality");
    for (int i = 0; i < SS_NROWS; i++)
    {
        const ss_row *r = &k_ss_rows[i];
        if (!r->page || r->page > MD_GG_NSUB_V2) /* the full list's pages: test_full */
            continue;
        uint32_t games[SS_MAX_CHOICES + 4];
        int ng = 0;
        for (int c = 0; c < r->nchoices; c++)
            games[ng++] = r->choice_val[c];
        if (r->type == SS_T_QUALITY)
            for (uint32_t q = 0; q <= 3; q++)
                games[ng++] = q;
        for (int k = 0; k < ng; k++)
        {
            md_gg g = normal();
            g.live.game[r->bit] = g.live.now[r->bit] = games[k];
            build(g);
            const md_gg_row &gr = ggr_of(r->bit);
            const md_item &it = item_of(r->bit);
            CHECK(gr.bit == r->bit, "%s: on its page", r->name);
            for (int j = 1; j < gr.nopt; j++)
            {
                if (r->bit == sun)
                    CHECK(gr.opt[j] == 1u && games[k] != 1u && strcmp(it.vals[j], "MEDIUM") == 0,
                          "C1: the sun shadow at game %u offers %s", games[k], it.vals[j]);
                else
                    CHECK(gr.opt[j] <= games[k], "%s: game %#x offers %s (%#x)", r->name, games[k], it.vals[j],
                          gr.opt[j]);
            }
            CHECK(strcmp(it.vals[0], "PRESET") == 0, "%s: PRESET first", r->name);
            if (r->bit != sun && r->manual)
                CHECK(gr.nopt >= 2 && strcmp(it.vals[1], "GAME") == 0 && gr.opt[1] == games[k],
                      "n9: %s: GAME = the game's value %#x", r->name, games[k]);
            if (r->bit == sun)
                CHECK(gr.nopt == (games[k] == 1u ? 1 : 2), "C1: the sun shadow at %u: %d choices", games[k], gr.nopt);
            check_help(it.help, r->name);
        }
    }
}

/* the pad on a member row: PRESET -> GAME -> lower ones -> PRESET; PRESET clears the own line */
static void test_pick(void)
{
    const int decal = bit_of("DecalQuality");
    md_gg g = normal(); /* HIGH: PRESET, GAME, LOW, MEDIUM */
    build(g);
    const int p = page_of(decal), r = row_at(p, decal);
    CHECK(item_of(decal).nvals == 4, "HIGH: 4 choices (%d)", item_of(decal).nvals);
    CHECK(md_gg_pick(g, p, r, 1) == 2 && ss_bit_get(&g.pick_set, decal) && g.pick[decal] == 2, "-> GAME (an own line)");
    build(g);
    CHECK(val_of(decal) == 1, "GAME shown");
    CHECK(md_gg_pick(g, p, r, 1) == 2 && g.pick[decal] == 0, "-> LOW");
    build(g);
    CHECK(md_gg_pick(g, p, r, 1) == 2 && g.pick[decal] == 1, "-> MEDIUM");
    build(g);
    CHECK(md_gg_pick(g, p, r, 1) == 2 && !ss_bit_get(&g.pick_set, decal), "-> PRESET (no own line)");
    build(g);
    CHECK(md_gg_pick(g, p, r, -1) == 2 && g.pick[decal] == 1, "left from PRESET: the last");
    /* from a value shown only: an end */
    g.pick[decal] = 3;
    build(g);
    CHECK(val_of(decal) == item_of(decal).nvals, "ULTRA shown only");
    CHECK(md_gg_pick(g, p, r, 1) == 2 && !ss_bit_get(&g.pick_set, decal), "right from shown-only: PRESET");
    /* greyed: nothing */
    g.live.game[decal] = 0;
    build(g);
    CHECK(md_gg_pick(g, p, r, 1) == 0, "the lowest: nothing to pick");
    /* the preset row cycles */
    g = normal();
    build(g);
    CHECK(md_gg_pick(g, MD_GG, 1, 1) == 1 && g.preset == 1, "-> SERIES X");
    build(g);
    CHECK(md_gg_pick(g, MD_GG, 1, 1) == 1 && g.preset == 2, "-> SERIES S");
    build(g);
    CHECK(md_gg_pick(g, MD_GG, 1, 1) == 1 && g.preset == 3, "-> SERIES S LOW");
    build(g);
    CHECK(md_gg_pick(g, MD_GG, 1, 1) == 1 && g.preset == 0, "-> GAME");
}

/* every help of every state at the widest values: two lines, each within 848 px */
static void test_widths(void)
{
    static const uint32_t ODD[] = {0u, 1u, 2u, 3u, 4u, 0xffffffffu, 0x7fc00000u, 0xbf800000u, 0x7f7fffffu, 0x3fc00000u,
                                   12345678u};
    for (int st = 0; st < 9; st++)
        for (unsigned o = 0; o < sizeof(ODD) / sizeof(ODD[0]); o++)
        {
            md_gg g = normal();
            g.lightgfx = o & 1u, g.gfxtab = (o >> 1) & 1u;
            for (int b = 0; b < SS_NROWS; b++)
                g.live.game[b] = ODD[o], g.live.now[b] = ODD[(o + 5) % (sizeof(ODD) / sizeof(ODD[0]))];
            switch (st)
            {
            case 0: g.live.off = true; break;
            case 1: g.on = false; break;
            case 2: g.live.allow = false; break;
            case 3: g.file_big = true; break;
            case 4: g.live.installed = false; break;
            case 5: g.live.installed = false, g.any_start = false; break;
            case 6: g.live.runs = 0; break;
            case 7: g.live.game_known = ss_bits{}; break; /* M1: in, but not known */
            default: g.live.now_known = ss_bits{}; g.pick_set = ALL_V2(); break;
            }
            for (int b = 0; b < SS_NROWS; b++)
                g.pick[b] = row_of(b)->nchoices ? row_of(b)->choice_val[0] : 0;
            launch_as(g);
            g.live.mask = o & 4u ? ALL128() : ss_bits{};
            build(g);
            char where[64];
            for (int p = MD_GG; p < MD_GG + MD_GG_NPAGES; p++)
                for (int i = 0; i < g_md_rcount[p]; i++)
                {
                    snprintf(where, sizeof(where), "state %d odd %u page %d row %d", st, o, p, i);
                    check_help(g_md_rows[p][i].help, where);
                    const md_item &it = g_md_rows[p][i];
                    CHECK(it.nvals < MD_MAX_VALS && g_md_gg_val[p][i] >= 0 && g_md_gg_val[p][i] <= it.nvals,
                          "%s: value %d of %d", where, g_md_gg_val[p][i], it.nvals);
                }
        }
    /* page 5's rows with every count */
    md_gg g = normal();
    g.pick_set = ALL_V2();
    for (int b = 0; b < SS_NROWS; b++)
        g.pick[b] = row_of(b)->nchoices ? row_of(b)->choice_val[0] : 0;
    g.live.mask = ALL128();
    for (int pr = 0; pr < MD_GG_NPRESETS; pr++)
    {
        g.preset = pr;
        build(g);
        for (int i = 0; i < g_md_rcount[MD_GG]; i++)
            check_help(g_md_rows[MD_GG][i].help, "page 5, all chosen");
    }
}


/* ---- F4z3 (THIET-KE-F4Z3 7): the full list's pages, the dir-up row, SERIES X, Reset by tier ---- */
static md_gg full_normal(bool untested)
{
    md_gg g = normal();
    g.full = true, g.untested = untested, g.up_ok = true;
    g.live.ver = 3;
    for (int i = SS_NROWS; i < SS3_NROWS; i++)
    {
        const ss_row *r = &k_ss_rows[i];
        g.live.game[r->bit] = g.live.now[r->bit] = base_val(r);
        ss_bit_set(&g.live.game_known, r->bit), ss_bit_set(&g.live.now_known, r->bit);
        g.live.tab_kind[r->bit] = (uint8_t)(SS_OP_NOTE * 2 + (r->kind & 1u));
    }
    return g;
}
static void test_full(void)
{
    for (int u = 0; u < 2; u++)
    {
        md_gg g = full_normal(u != 0);
        build(g);
        CHECK(g_md_rcount[MD_GG] == 9, "full: page 5 has 9 rows (%d)", g_md_rcount[MD_GG]);
        CHECK(g_md_rowid[MD_GG][6] == MD_GG_ID_SUB + 4 && g_md_rowid[MD_GG][7] == MD_GG_ID_SUB + 5 &&
                  g_md_rowid[MD_GG][8] == MD_GG_ID_RESET && MD_GG_ID_RESET == 1008,
              "full: Textures, Post and more, then Reset (1008)");
        CHECK(strcmp(g_md_rows[MD_GG][6].label, "Textures") == 0 && strcmp(g_md_rows[MD_GG][7].label, "Post and more") == 0,
              "full: the two rows' labels");
        CHECK(g_md_rcount[MD_GG + 5] == (u ? 9 : 6) && g_md_rcount[MD_GG + 6] == (u ? 6 : 4),
              "full%s: pages 10 / 11 have %d / %d rows", u ? " + untested" : "", g_md_rcount[MD_GG + 5],
              g_md_rcount[MD_GG + 6]);
        CHECK(page_of(bit_of("MaxTexUpgradesPerFrame")) == MD_GG + 5 && page_of(bit_of("MotionBlurLimit")) == MD_GG + 6 &&
                  page_of(bit_of("ShadowAlphaTintedShadows")) == MD_GG + 6,
              "the full list's rows on their pages");
        CHECK((row_at(MD_GG + 5, bit_of("TextureQuality")) >= 0) == (u != 0), "TEXTURE QUALITY (tier B) only untested");
        for (int p = MD_GG; p < MD_GG + MD_GG_NPAGES; p++)
            for (int i = 0; i < g_md_rcount[p]; i++)
            {
                char where[64], caps[128];
                snprintf(where, sizeof(where), "full%s page %d row %d", u ? "+untested" : "", p, i);
                check_help(g_md_rows[p][i].help, where);
                const char *l = md_caps(g_md_rows[p][i].label, caps, sizeof(caps));
                CHECK(md_text_w(MF_ROW, l, 0.f) <= 520.f, "%s: label \"%s\" over 520 px", where, l);
            }
        int row = -9, to = -1;
        CHECK(md_gg_back(MD_GG + 5, &row) == MD_GG && row == 6 && md_gg_back(MD_GG + 6, &row) == MD_GG && row == 7,
              "Circle on 10 / 11 -> their rows");
        CHECK(md_gg_action(g, MD_GG, 6, true, &to) == 3 && to == MD_GG + 5, "Cross on Textures opens 10, not Reset (%d)", to);
        CHECK(md_gg_action(g, MD_GG, 7, false, &to) == 3 && to == MD_GG + 6, "Post and more opens 11");
    }
    /* the dir-up row: LENS FLARE RES offers the values above the game's */
    md_gg g = full_normal(false);
    const int lens = bit_of("LensFlaresScreenResDivExponent");
    g.live.game[lens] = g.live.now[lens] = 1;
    build(g);
    {
        const md_gg_row &gr = ggr_of(lens);
        bool above = gr.nopt == 5; /* PRESET, GAME, 2, 3, 4 */
        for (int j = 2; j < gr.nopt; j++)
            above = above && gr.opt[j] > 1u;
        CHECK(above, "dir up: lens flare at 1 offers 2, 3, 4 (%d choices)", gr.nopt);
        CHECK(strcmp(line2(item_of(lens).help), "A higher number is a smaller lens flare buffer.") == 0, "lens: %s",
              item_of(lens).help);
    }
    g.live.game[lens] = g.live.now[lens] = 4;
    build(g);
    CHECK(item_of(lens).greyed && strcmp(line2(item_of(lens).help), "The game’s own value is already the cheapest.") == 0,
          "dir up at 4: the cheapest: %s", item_of(lens).help);
    /* pick a tier A row: bit 89 is set, bit 25 is not (no folding) */
    g = full_normal(false);
    const int hd = bit_of("VehicleHDCount");
    g.live.game[hd] = g.live.now[hd] = 8;
    build(g);
    {
        const int p = page_of(hd), r = row_at(p, hd);
        CHECK(md_gg_pick(g, p, r, 1) == 2 && md_gg_pick(g, p, r, 1) == 2 && ss_bit_get(&g.pick_set, (unsigned)hd) &&
                  !ss_bit_get(&g.pick_set, (unsigned)(hd & 63)),
              "a tier A pick sets bit %d only", hd);
        /* Reset with the full list off keeps it (its page is not shown); with it on, it goes */
        md_gg off = g;
        off.full = false;
        build(off);
        int to = -1;
        ss_bit_set(&off.pick_set, (unsigned)bit_of("DecalQuality"));
        build(off);
        CHECK(md_gg_action(off, MD_GG, 6, true, &to) == 2 && ss_bit_get(&off.pick_set, (unsigned)hd) &&
                  !ss_bit_get(&off.pick_set, (unsigned)bit_of("DecalQuality")),
              "Reset, full list off: the tier A choice stays");
        build(g);
        CHECK(md_gg_action(g, MD_GG, 8, true, &to) == 2 && !ss_bit_any(&g.pick_set), "Reset, full list on: cleared");
    }
    /* SERIES X: the plan sets GrassLod 1.0 with the fuse's leave, notes it without */
    g = full_normal(false);
    g.preset = 1;
    uint32_t v = 0;
    const ss_row *grass = row_of(bit_of("GrassLod"));
    CHECK(md_gg_plan(g, grass, &v) == SS_OP_SET * 2 && v == 0x3f800000u, "SERIES X with leave: GrassLod set 1.0");
    g.up_ok = false;
    CHECK((md_gg_plan(g, grass, &v) >> 1) <= SS_OP_NOTE, "SERIES X without leave: GrassLod only noted");
    build(g);
    CHECK(strstr(g_md_rows[MD_GG][1].help, "raised rows are off") != nullptr, "the preset's help says the fuse: %s",
          g_md_rows[MD_GG][1].help);
    check_help(g_md_rows[MD_GG][1].help, "SERIES X without leave");
    /* the 45-row piece runs: the full list's rows greyed until the next launch */
    g = full_normal(false);
    g.live.ver = 2;
    build(g);
    CHECK(g_md_rows[MD_GG][6].greyed && item_of(bit_of("MaxTexUpgradesPerFrame")).greyed &&
              strcmp(line2(item_of(bit_of("MaxTexUpgradesPerFrame")).help), "The full list starts at the next launch.") == 0,
          "v2 piece: greyed: %s", item_of(bit_of("MaxTexUpgradesPerFrame")).help);
    /* Motion blur off (its patch): the blur rows greyed */
    g = full_normal(false);
    g.noblur = true;
    build(g);
    CHECK(item_of(bit_of("MotionBlurLimit")).greyed && item_of(bit_of("MotionBlurScale")).greyed, "noblur: blur rows greyed");
}

/* md_render of every page, every row selected */
static uint16_t g_cv[(size_t)MD_W * MD_H * 4u];
static void test_render(void)
{
    md_gg g = normal();
    g.pick_set = B2(bit_of("DecalQuality"), bit_of("LodScale"));
    g.pick[bit_of("DecalQuality")] = 3, g.pick[bit_of("LodScale")] = 0x3e800000u;
    build(g);
    for (int p = MD_GG; p < MD_GG + MD_GG_NPAGES; p++)
        for (int s = 0; s < g_md_rcount[p]; s++)
        {
            md_view v = {};
            v.page = p, v.sel = s, v.real_fps = 40, v.gen_fps = 0;
            for (int i = 0; i < g_md_rcount[p]; i++)
                v.vals[i] = g_md_gg_val[p][i];
            md_render(g_cv, v);
        }
    CHECK(true, "rendered");
}

#if MD_VICE
/* the Vice City look (menu_draw.h MD_VICE, ps5-fsr4-lite THIET-KE-VICEUI.md 10.2): the sun, the palms and the stars
 * stay in the header's free right part, above the horizon and inside the panel's border; the header's texts stay clear
 * of them. Runs before test_trainer: the Trainer page not built yet is a page with no rows. */
static const uint16_t *texel(int x, int y)
{
    return g_cv + ((size_t)y * MD_W + (size_t)x) * 4u;
}
static bool same_texel(int xa, int ya, int xb, int yb)
{
    return memcmp(texel(xa, ya), texel(xb, yb), 8) == 0;
}
static void test_vice(void)
{
    /* the texts, at their widest (md_render's geometry): the title left of the first star (x 520); every subtitle left
     * of the sun on its rows (x >= 747); the chips, three-digit rates and HDR, left of the sun on theirs (x >= 720) */
    const float title = MD_L + md_text_w(MF_TITLE, "VICEFX", 3.f);
    CHECK(title < 520.f, "the title ends at x %.1f, the first star is at x 520", title);
    const char *subs[8 + MD_GG_NPAGES] = {"TRAINER", "ORIGINAL GAME SETTINGS", "UPSCALING", "YOUR XML PATCHES", "GAME PATCHES",
                                          "TUNING", "GITHUB.COM/WINDYSTRIFE", ("PS5-MVFG  ·  " MD_VERSION)};
    for (int k = 0; k < MD_GG_NPAGES; k++)
        subs[8 + k] = MD_GG_TITLES[k];
    for (const char *s : subs)
    {
        const float end = MD_L + 2 + md_text_w(MF_SUB, s, 7.f);
        CHECK(end < 747.f, "subtitle %s ends at x %.1f: on the sun", s, end);
    }
    const float chips = MD_L + 26 + md_text_w(MF_STAT, "888 REAL", 2.f) + 44.f + 26 + md_text_w(MF_STAT, "888 GEN", 2.f) +
                        56.f + md_text_w(MF_STAT, "HDR 10-BIT", 2.f);
    CHECK(chips < 720.f, "the widest chips end at x %.1f: on the sun", chips);

    /* the main page, a row under the horizon selected (its glow stays off the scene): the sun above its first stripe */
    build_main();
    md_view v = {};
    v.page = 0, v.sel = 2, v.real_fps = 120, v.gen_fps = 240, v.hdr = true;
    md_render(g_cv, v);
    const uint16_t *sun = texel(832, 200);
    CHECK(sun[3] == 65535 && sun[0] > sun[1] && sun[1] > sun[2], "the sun at (832, 200): opaque, yellow-orange (%u %u %u %u)",
          sun[0], sun[1], sun[2], sun[3]);

    /* a page with no rows (the Trainer page not built yet: no pill's glow reaches up into the header) */
    int n = -1;
    CHECK(md_page_items(MD_TR, &n) && n == 0, "the Trainer page not built yet: no rows (%d)", n);
    v.page = MD_TR, v.sel = 0;
    md_render(g_cv, v);
    const uint16_t *stripe = texel(832, 275), *palm = texel(931, 270);
    CHECK(stripe[3] < 65535, "the sun's lowest stripe at (832, 275): the sky shows through (alpha %u)", stripe[3]);
    CHECK(palm[0] == 13 * 257 && palm[1] == 5 * 257 && palm[2] == 24 * 257 && palm[3] == 65535,
          "the large palm's trunk at (931, 270): the palm's colour, opaque (%u %u %u %u)", palm[0], palm[1], palm[2],
          palm[3]);
    /* the sun's glow stops 4 px inside the border: x 986, the body's one-colour run there, is the same as its mirror
     * on the left side (x 37) on every row of the sun's box */
    int bad = 0, by = 0;
    for (int y = MD_INSET + 64; y < MD_HZ; y++)
        if (!same_texel(MD_W - MD_INSET - 4, y, MD_INSET + 3, y) && !bad++)
            by = y;
    CHECK(bad == 0, "%d rows: the scene reaches x 986 by the right border, the first y %d", bad, by);
    /* under the horizon's hairline down to the first row's place, every texel right of x 560 the same as at x 300:
     * nothing of the scene below the horizon */
    CHECK(same_texel(832, 290, 300, 290), "(832, 290), under the sun, differs from (300, 290)");
    int bx = 0;
    bad = 0;
    for (int y = MD_HZ + 3; y < MD_Y0; y++)
        for (int x = 560; x < MD_W - MD_INSET - 4; x++)
            if (!same_texel(x, y, 300, y) && !bad++)
                bx = x, by = y;
    CHECK(bad == 0, "%d texels under the horizon differ from x 300 on their row, the first (%d, %d)", bad, bx, by);
}
#endif

/* F5 (THIET-KE-F5-X3-FSR3.md S6): the Frame gen row's third value ON X3 and the Mode row's first slot - 40 LOCK 120HZ
 * (the lock, no generated frames) unless the x3 layout runs: then upstream's 40→120 and its help */
static const md_item *row_item(int id)
{
    for (int p = 0; p < MD_PAGES; p++)
    {
        const int r = md_row_of(p, id);
        if (r >= 0)
            return &g_md_rows[p][r];
    }
    return nullptr;
}
static void test_f5_frame_gen(void)
{
    CHECK(MD_IT[IT_F4FG].nvals == 4 && strcmp(MD_IT[IT_F4FG].vals[0], "OFF") == 0 &&
              strcmp(MD_IT[IT_F4FG].vals[1], "ON") == 0 && strcmp(MD_IT[IT_F4FG].vals[2], "ON X3") == 0 &&
              strcmp(MD_IT[IT_F4FG].vals[3], "ON X4") == 0,
          "Frame gen: OFF / ON / ON X3 / ON X4");
    check_help(MD_F5_X3_HELP[0], "Frame gen ON X3 (next launch)");
    check_help(MD_F5_X3_HELP[1], "Frame gen ON X3 (runs)");
    check_help(MD_F5_MODE_HELP, "Mode 40->120 on the x3 layout");
    md_state s = {};
    s.render_top = 0;
    s.npresets = 1;
    s.preset_names[0] = "AUTO";
    s.preset_names[1] = "CUSTOM";
    s.f4fg_now = true;
    s.v[IT_MODE] = MODE_40_120;
    s.v[IT_F4FG] = 2;
    md_build_pages(s); /* Frame gen runs, x2 */
    const md_item *m = row_item(IT_MODE);
    CHECK(m != nullptr, "the Mode row");
    if (!m)
        return;
    CHECK(strcmp(m->vals[MODE_40_120], "40 LOCK, NO FG") == 0 && m->help == MD_MODE_FG_HELP[MODE_40_120],
          "x2, MOTION: the first slot is the lock and says it has no generated frames (\"%s\")", m->vals[MODE_40_120]);
    /* x2 with FSR3 or LSFG: what the next launch does (owner 12-23: a lock at 40 that looked like 40→120 misled) */
    for (int next = 1; next <= 3; next++)
    {
        check_help(MD_F5_MODE_NEXT_HELP[next - 1], "Mode 40->120, x2 this session");
        s.mode40_next = next;
        s.v[IT_MODE] = MODE_40_120;
        md_build_pages(s);
        m = row_item(IT_MODE);
        CHECK(m && strcmp(m->vals[MODE_40_120], next == 1 ? "40→120: RESTART" : "40 LOCK, NO FG") == 0 &&
                  m->help == MD_F5_MODE_NEXT_HELP[next - 1],
              "x2, 40→120 at the next launch %d: name and help", next);
        CHECK(m && strcmp(m->vals[MODE_60_120], "UNLOCK FG 120HZ") == 0, "...the other slots keep their names (%d)", next);
        s.v[IT_MODE] = MODE_60_120;
        md_build_pages(s);
        m = row_item(IT_MODE);
        CHECK(m && m->help == MD_MODE_FG_HELP[MODE_60_120], "...another mode picked: that mode's help (%d)", next);
    }
    s.v[IT_MODE] = MODE_40_120;
    s.mode40_next = 0;
    check_help(MD_MODE_FG_HELP[MODE_40_120], "Mode 40 LOCK, NO FG");
    CHECK(strstr(MD_MODE_FG_HELP[MODE_40_120], MD_MODE_FG_NAMES[MODE_60_120]) && strstr(MD_F5_MODE_NEXT_HELP[1], MD_MODE_FG_NAMES[MODE_60_120]) &&
              strstr(MD_F5_MODE_NEXT_HELP[2], MD_MODE_FG_NAMES[MODE_60_120]) && strstr(MD_NOTE_NOFG[1], MD_MODE_FG_NAMES[MODE_60_120]),
          "no generated frames: each text names the Mode that has them");
    for (int k = 0; k < 16; k++)
    {
        const bool on = k & 1, two = k & 2, k4 = k & 4, shrt = k & 8;
        const int want = !on ? 0 : !two ? 0 : k4 ? 2 : shrt ? 3 : 1;
        CHECK(md_mode40_next(on, two, k4, shrt) == want, "md_mode40_next(%d)", k);
    }
    /* the banner: to wait only where generated frames will come */
    for (int mode = 0; mode <= MODE_OTHER; mode++)
        for (int x3 = -1; x3 <= 1; x3++)
        {
            CHECK(md_start_note(false, mode, x3) == 0, "Frame gen OFF: no banner (mode %d)", mode);
            const int want = mode == MODE_UNLOCKED || mode == MODE_OFF ? 0 : mode == MODE_40_120 && x3 == 0 ? 2 : 1;
            CHECK(md_start_note(true, mode, x3) == want, "the banner in mode %d, x3 %d", mode, x3);
        }
    if (const md_item *f = row_item(IT_F4FG)) /* an F4 build's row */
        CHECK(f->help == MD_F5_X3_HELP[0], "x2 this session, ON X3 picked: the next launch's help");
    s.f5_x3 = true;
    md_build_pages(s); /* the x3 layout runs */
    m = row_item(IT_MODE);
    CHECK(m && strcmp(m->vals[MODE_40_120], "40→120") == 0 && m->help == MD_F5_MODE_HELP,
          "x3: the first slot is 40→120 with its help");
    CHECK(m && strcmp(m->vals[MODE_60_120], MD_MODE_FG_NAMES[MODE_60_120]) == 0, "x3: the other slots keep their names");
    if (const md_item *f = row_item(IT_F4FG))
        CHECK(f->help == MD_F5_X3_HELP[1], "x3 runs: its help");
    /* Frame gen ON, and the Mode brought the x3 layout: the rows say how to leave it */
    check_help(MD_OUT_X3_MODE_HELP, "Output greyed, 40->120 runs x3");
    s.v[IT_F4FG] = 1;
    md_build_pages(s);
    if (const md_item *f = row_item(IT_F4FG))
        CHECK(f->help == MD_F5_X3_HELP[1], "x3 by the Mode: Frame gen ON says x3 runs");
    if (const md_item *o = row_item(IT_OUTPUT))
        CHECK(o->greyed && o->help == MD_OUT_X3_MODE_HELP, "x3 by the Mode: Output 1440P, 4K needs another Mode");
    s.v[IT_F4FG] = 2;
    s.v[IT_MODE] = MODE_60_120;
    md_build_pages(s);
    m = row_item(IT_MODE);
    CHECK(m && strcmp(m->vals[MODE_40_120], "40→120") == 0 && m->help == MD_MODE_FG_HELP[MODE_60_120],
          "x3, another mode picked: that mode's help");
    s.f4fg_now = false, s.f5_x3 = false;
    s.v[IT_MODE] = MODE_40_120;
    md_build_pages(s); /* no Frame gen this session */
    m = row_item(IT_MODE);
    CHECK(m && strcmp(m->vals[MODE_40_120], MD_IT[IT_MODE].vals[MODE_40_120]) == 0 && m->help == MD_MODE_HELP[MODE_40_120],
          "no Frame gen: the row as it was");
    build_main();
}

/* F5d (THIET-KE-F5D-X4.md S7): the Frame gen row's fourth value ON X4 - its name and width, its help in every state
 * (next launch, runs, did not fit, Output 4K; with x2 / x3 / x4 / no Frame gen running), the Mode row's slots on the
 * x4 layout, and the Output row greyed at 1440P with "4K: x2 only" while x3 or x4 runs (open with x2) */
static md_state f5d_state(bool fg_now, bool x3, bool x4, int f4fg, int mode)
{
    md_state s = {};
    s.render_top = 0;
    s.npresets = 1;
    s.preset_names[0] = "AUTO";
    s.preset_names[1] = "CUSTOM";
    s.v[IT_UPSCALER] = UPS_TAA;
    s.v[IT_OUTPUT] = OUT_1440;
    s.out_now = OUT_1440;
    s.f4fg_now = fg_now;
    s.f5_x3 = fg_now && (x3 || x4);
    s.f5_x4 = fg_now && x4;
    s.v[IT_F4FG] = f4fg;
    s.v[IT_MODE] = mode;
    return s;
}
static void test_f5d_x4(void)
{
    for (int i = 0; i < 4; i++)
    {
        char where[48];
        snprintf(where, sizeof(where), "Frame gen ON X4 [%d]", i);
        check_help(MD_F5_X4_HELP[i], where);
    }
    check_help(MD_F5_X4_UNLOCK_HELP, "Mode UNLOCK on the x4 layout");
    check_help(MD_OUT_X34_HELP, "Output greyed, x3 / x4 runs");
    /* the help names what the owner's rule says: x4 at 1440P only, 4K x2 only */
    CHECK(strstr(MD_OUT_X34_HELP, "1440P") && strstr(MD_OUT_X34_HELP, "x2 only"), "Output x3 / x4: 1440P, 4K x2 only");
    CHECK(strstr(MD_F5_X4_HELP[0], "1440P") && strstr(MD_F5_X4_HELP[1], "1440P"), "ON X4: Output 1440P");
    CHECK(strstr(MD_F5_X4_HELP[2], "memory") != nullptr, "ON X4 short: the reason (memory)");
    CHECK(strstr(MD_F5_X4_HELP[3], "4K") && strstr(MD_F5_X4_HELP[3], "x2 only"), "ON X4 at Output 4K: x2 only");
    /* the value's width: the pill sizes to it - no wider than ON X3's by more than a glyph, under the Mode row's longest */
    const float w3 = md_text_w(MF_PILL, "ON X3", 2.f), w4 = md_text_w(MF_PILL, "ON X4", 2.f);
    const float wm = md_text_w(MF_PILL, "UNLOCK FG 120HZ", 2.f);
    CHECK(w4 > 0.f && w4 <= w3 + 4.f && w4 < wm, "ON X4: %.1f px (ON X3 %.1f, UNLOCK FG 120HZ %.1f)", w4, w3, wm);
    for (int k = 0; k < 4; k++)
        CHECK(MD_IT[IT_F4FG].vals[k] && md_text_w(MF_PILL, MD_IT[IT_F4FG].vals[k], 2.f) < wm, "Frame gen value %d's width", k);

    /* the Frame gen row's help: [running: 0 none, 1 x2, 2 x3, 3 x4][the value] */
    const char *const WANT[4][4] = {
        {MD_F4FG_HELP[0][0], MD_F4FG_HELP[1][0], MD_F5_X3_HELP[0], MD_F5_X4_HELP[0]},
        {MD_F4FG_HELP[0][1], MD_F4FG_HELP[1][1], MD_F5_X3_HELP[0], MD_F5_X4_HELP[0]},
        {MD_F4FG_HELP[0][1], MD_F4FG_HELP[1][1], MD_F5_X3_HELP[1], MD_F5_X4_HELP[0]},
        {MD_F4FG_HELP[0][1], MD_F4FG_HELP[1][1], MD_F5_X3_HELP[0], MD_F5_X4_HELP[1]}};
    static const char *const RUN[4] = {"no Frame gen", "x2", "x3", "x4"};
    int rows_seen = 0;
    for (int r = 0; r < 4; r++)
        for (int v = 0; v < 4; v++)
        {
            md_state s = f5d_state(r >= 1, r == 2, r == 3, v, MODE_60_120);
            md_build_pages(s);
            if (const md_item *f = row_item(IT_F4FG))
            {
                rows_seen++;
                CHECK(f->help == WANT[r][v], "%s runs, value %s: help \"%s\"", RUN[r], MD_IT[IT_F4FG].vals[v], f->help);
                CHECK(!f->greyed && f->nvals == 4, "%s runs, value %d: the row can change", RUN[r], v);
                check_help(f->help, "Frame gen row");
            }
            /* ON X4 asked at this launch and short of memory (x3 or x2 runs, or none): the reason */
            s.f5_x4_short = r != 3;
            md_build_pages(s);
            if (const md_item *f = row_item(IT_F4FG))
                CHECK(f->help == (v == 3 && r != 3 ? MD_F5_X4_HELP[2] : WANT[r][v]), "%s runs, x4 short, value %d", RUN[r], v);
            /* Output 4K runs now (x2, or no Frame gen): ON X4 is x2 only there */
            s.f5_x4_short = false;
            if (r <= 1)
            {
                s.out_now = OUT_4K, s.v[IT_OUTPUT] = OUT_4K;
                md_build_pages(s);
                if (const md_item *f = row_item(IT_F4FG))
                    CHECK(f->help == (v == 3 ? MD_F5_X4_HELP[3] : WANT[r][v]), "%s at 4K, value %d", RUN[r], v);
                /* Frame gen stopped for Output 4K (F4n): that help first, whatever the value */
                s.f4fg_yield = v >= 1;
                md_build_pages(s);
                if (const md_item *f = row_item(IT_F4FG))
                    CHECK(f->help == (v >= 1 ? MD_F4FG_YIELD_HELP : WANT[r][v]), "%s, Frame gen gave way, value %d",
                          RUN[r], v);
            }
        }
#if G6_FSR4_F4
    CHECK(rows_seen == 16, "the Frame gen row in an FSR4 build (%d)", rows_seen);
#else
    CHECK(rows_seen == 0, "no Frame gen row outside FSR4 builds (%d)", rows_seen);
#endif

    /* the Mode row on the x4 layout: 40→120 (x3, fixed) in the first slot, UNLOCK picks x2 / x3 / x4 */
    {
        md_state s = f5d_state(true, false, true, 3, MODE_40_120);
        md_build_pages(s);
        const md_item *m = row_item(IT_MODE);
        CHECK(m && strcmp(m->vals[MODE_40_120], "40→120") == 0 && m->help == MD_F5_MODE_HELP, "x4: 40→120, x3 fixed");
        s.v[IT_MODE] = MODE_60_120;
        md_build_pages(s);
        m = row_item(IT_MODE);
        CHECK(m && m->help == MD_F5_X4_UNLOCK_HELP && strcmp(m->vals[MODE_60_120], MD_MODE_FG_NAMES[MODE_60_120]) == 0,
              "x4: UNLOCK - x2, x3 or x4");
        s = f5d_state(true, true, false, 2, MODE_60_120);
        md_build_pages(s);
        m = row_item(IT_MODE);
        CHECK(m && m->help == MD_MODE_FG_HELP[MODE_60_120], "x3: UNLOCK keeps F5c's help");
        for (int mode = 0; mode < 6; mode++)
            if (mode != MODE_40_120 && mode != MODE_60_120)
            {
                s = f5d_state(true, false, true, 3, mode);
                md_build_pages(s);
                m = row_item(IT_MODE);
                CHECK(m && m->help == MD_MODE_FG_HELP[mode], "x4: mode %d keeps its help", mode);
            }
    }

    /* the Output row: greyed at 1440P with "4K: x2 only" while x3 or x4 runs - whatever menu.inc's out_off says;
     * open with x2 or without Frame gen; PSSR keeps its own */
    for (int r = 0; r < 4; r++)
        for (int off = 0; off < 2; off++)
        {
            md_state s = f5d_state(r >= 1, r == 2, r == 3, r == 3 ? 3 : r == 2 ? 2 : 1, MODE_60_120);
            s.out_off = off;
            s.out_off_help = off ? MD_OUT_NOLIVE_HELP : nullptr;
            md_build_pages(s);
            const md_item *o = row_item(IT_OUTPUT);
            CHECK(o != nullptr, "the Output row");
            if (!o)
                continue;
            if (r >= 2)
                CHECK(o->greyed && o->help == MD_OUT_X34_HELP, "%s runs (out_off %d): Output greyed, 4K x2 only", RUN[r], off);
            else if (off)
                CHECK(o->greyed && o->help == MD_OUT_NOLIVE_HELP, "%s, no live output: as before", RUN[r]);
            else
                CHECK(!o->greyed && o->help == MD_OUT_HELP[OUT_1440][0], "%s: Output open at 1440P", RUN[r]);
        }
    {
        md_state s = f5d_state(true, false, true, 3, MODE_60_120);
        s.out_off = true, s.out_off_help = MD_OUT_PSSR_HELP, s.v[IT_UPSCALER] = UPS_PSSR;
        md_build_pages(s);
        const md_item *o = row_item(IT_OUTPUT);
        CHECK(o && o->greyed && o->help == MD_OUT_PSSR_HELP, "x4 with PSSR: PSSR's help");
    }

    /* every page drawn with ON X4 picked and each row selected, x4 running */
    {
        md_state s = f5d_state(true, false, true, 3, MODE_60_120);
        s.out_off = true;
        md_build_pages(s);
        for (int p = 0; p < MD_PAGES; p++)
            for (int sel = 0; sel < g_md_rcount[p]; sel++)
            {
                if (p == 3)
                    continue; /* the players' XML rows: built in menu.inc */
                md_view v = {};
                v.page = p, v.sel = sel, v.real_fps = 30, v.gen_fps = 90;
                for (int i = 0; i < g_md_rcount[p]; i++)
                    v.vals[i] = s.v[g_md_rowid[p][i]];
                md_render(g_cv, v);
            }
        CHECK(true, "rendered with ON X4");
    }
    build_main();
}

/* F5f: the Fan row (Tuning, before Save as preset, in every Tuning state), its switches (fan_switch.h: the lowest
 * threshold there wins, none = AUTO), the clamp, and the rewrite loop's plan (every 2 s while picked, 77 once back at
 * AUTO, nothing at all without a switch, a failure logged once) */
struct fan_fs
{
    const char *on[4];
};
static int fan_fs_on(const char *name, void *ctx)
{
    const fan_fs *f = (const fan_fs *)ctx;
    for (int i = 0; i < 4 && f->on[i]; i++)
        if (strcmp(f->on[i], name) == 0)
            return 1;
    return 0;
}
/* owner 12-16: the Overlay position row - on Tuning right before Anti-Lag where the page keeps room (an FSR4 build
 * always), else right under Overlay on Game patches (a build with LSFG while LSFG runs in HDR); one page, each page
 * within 10 rows, every value drawn (the shown-only CORNER too) */
static void test_ovlpos(void)
{
    for (int gen = 0; gen < 3; gen++)
        for (int hdr = 0; hdr < 2; hdr++)
        {
            md_state s = {};
            s.render_top = 0, s.npresets = 1, s.preset_names[0] = "AUTO", s.preset_names[1] = "CUSTOM";
            s.v[IT_GEN] = gen, s.hdr = hdr != 0;
            md_build_pages(s);
            const bool full = !G6_FSR4_F4 && gen == GEN_LSFG && hdr; /* the one state Tuning has no room */
            const int t = md_row_of(1, IT_OVLPOS), p = md_row_of(2, IT_OVLPOS);
            if (!full)
                CHECK(t >= 0 && md_row_of(1, IT_ANTILAG) == t + 1 && p < 0,
                      "gen %d hdr %d: Overlay position on Tuning at %d (Anti-Lag %d), Game patches %d", gen, hdr, t,
                      md_row_of(1, IT_ANTILAG), p);
            else
                CHECK(t < 0 && p >= 0 && md_row_of(2, IT_OVERLAY) == p - 1,
                      "LSFG in HDR: Overlay position on Game patches at %d (Overlay %d), Tuning %d", p,
                      md_row_of(2, IT_OVERLAY), t);
            int pages = 0;
            for (int pg = 0; pg < MD_PAGES; pg++)
            {
                pages += md_row_of(pg, IT_OVLPOS) >= 0;
                CHECK(g_md_rcount[pg] <= MD_MAX_ITEMS, "gen %d hdr %d: page %d has %d rows", gen, hdr, pg, g_md_rcount[pg]);
            }
            CHECK(pages == 1, "gen %d hdr %d: Overlay position on %d pages", gen, hdr, pages);
            const int page = t >= 0 ? 1 : 2, row = t >= 0 ? t : p;
            for (int sel = 0; row >= 0 && sel < g_md_rcount[page]; sel++)
                for (int val = 0; val <= OVLPOS_CORNER; val++)
                {
                    md_view v = {};
                    v.page = page, v.sel = sel, v.real_fps = 30, v.gen_fps = 90;
                    for (int i = 0; i < g_md_rcount[page]; i++)
                        v.vals[i] = g_md_rowid[page][i] == IT_OVLPOS ? val : s.v[g_md_rowid[page][i]];
                    md_render(g_cv, v);
                }
        }
    build_main();
    const md_item &it = MD_IT[IT_OVLPOS];
    check_help(it.help, "IT_OVLPOS");
    CHECK(it.nvals == 3 && strcmp(it.vals[OVLPOS_TOP], "TOP") == 0 && strcmp(it.vals[OVLPOS_BOTTOM], "BOTTOM") == 0 &&
              strcmp(it.vals[OVLPOS_AUTO], "AUTO") == 0 && it.vals[OVLPOS_CORNER] &&
              strcmp(it.vals[OVLPOS_CORNER], "CORNER") == 0,
          "Overlay position: TOP / BOTTOM / AUTO, CORNER shown only");
    CHECK(OVLPOS_TOP == 0, "TOP is the default (a zero value)");
    {
        char caps[64];
        CHECK(md_text_w(MF_ROW, md_caps(it.label, caps, sizeof(caps)), 0.f) <= 520.f, "Overlay position label width");
    }
}
static void test_fan(void)
{
    /* the row: on the Tuning page, right before Save as preset, every generator / HDR mix, page within 10 rows */
    for (int gen = 0; gen < 3; gen++)
        for (int hdr = 0; hdr < 2; hdr++)
        {
            md_state s = {};
            s.render_top = 0, s.npresets = 1, s.preset_names[0] = "AUTO", s.preset_names[1] = "CUSTOM";
            s.v[IT_GEN] = gen, s.hdr = hdr != 0;
            md_build_pages(s);
            const int f = md_row_of(1, IT_FAN), sv = md_row_of(1, IT_SAVE);
            CHECK(f >= 0 && sv == f + 1, "gen %d hdr %d: Fan at %d, Save as preset at %d", gen, hdr, f, sv);
            CHECK(g_md_rcount[1] <= MD_MAX_ITEMS, "gen %d hdr %d: Tuning has %d rows", gen, hdr, g_md_rcount[1]);
            for (int p = 0; p < MD_PAGES; p++)
                CHECK(p == 1 || md_row_of(p, IT_FAN) < 0, "Fan on page %d too", p);
            for (int sel = 0; sel < g_md_rcount[1]; sel++) /* drawn, every value of the row */
                for (int val = 0; val < FAN_NVALS; val++)
                {
                    md_view v = {};
                    v.page = 1, v.sel = sel, v.real_fps = 30, v.gen_fps = 90;
                    for (int i = 0; i < g_md_rcount[1]; i++)
                        v.vals[i] = g_md_rowid[1][i] == IT_FAN ? val : s.v[g_md_rowid[1][i]];
                    md_render(g_cv, v);
                }
        }
    build_main();
    check_help(MD_IT[IT_FAN].help, "IT_FAN");
    CHECK(MD_IT[IT_FAN].nvals == FAN_NVALS, "Fan: %d values", MD_IT[IT_FAN].nvals);
    for (int i = 0; i < FAN_NVALS; i++)
        CHECK(MD_IT[IT_FAN].vals[i] && strcmp(MD_IT[IT_FAN].vals[i], k_fan_names[i]) == 0, "Fan value %d", i);
    {
        char caps[64];
        CHECK(md_text_w(MF_ROW, md_caps(MD_IT[IT_FAN].label, caps, sizeof(caps)), 0.f) <= 520.f, "Fan label width");
    }
    /* values <-> thresholds and switches */
    CHECK(fan_celsius(0) == -1 && fan_celsius(-1) == -1 && fan_celsius(FAN_NVALS) == -1, "AUTO / out of range: none");
    static const int WANT_C[FAN_NVALS] = {-1, 70, 65, 60, 55, 50};
    char b[16];
    for (int i = 1; i < FAN_NVALS; i++)
    {
        CHECK(fan_celsius(i) == WANT_C[i], "value %d: %d C", i, fan_celsius(i));
        CHECK(fan_celsius(i) > FAN_CLAMP_MIN_C && fan_celsius(i) < FAN_AUTO_C, "value %d inside the clamp, below 77", i);
        char want[16];
        snprintf(want, sizeof(want), "fan-%d", WANT_C[i]);
        CHECK(strcmp(fan_switch(b, sizeof(b), i), want) == 0, "switch %d: %s", i, b);
        CHECK(i == 1 || fan_celsius(i) < fan_celsius(i - 1), "the louder value later (%d)", i);
    }
    CHECK(fan_switch(b, sizeof(b), 0)[0] == 0, "AUTO has no switch");
    CHECK(fan_clamp(-5) == 0 && fan_clamp(150) == 100 && fan_clamp(77) == 77 && fan_clamp(0) == 0 && fan_clamp(100) == 100,
          "OnionHEN's clamp 0..100");
    {
        fan_fs none = {{nullptr}}, one = {{"fan-60", nullptr}}, two = {{"fan-70", "fan-50", nullptr}},
               odd = {{"fan-62", "fan", "fan-77", nullptr}}, other = {{"antilag", "stats", nullptr}};
        CHECK(fan_from_switches(fan_fs_on, &none) == 0, "no switch: AUTO");
        CHECK(fan_from_switches(fan_fs_on, &one) == 3, "fan-60: 60 C");
        CHECK(fan_from_switches(fan_fs_on, &two) == 5, "fan-70 and fan-50: the lower (50 C) wins");
        CHECK(fan_from_switches(fan_fs_on, &odd) == 0, "switches the row does not offer: AUTO");
        CHECK(fan_from_switches(fan_fs_on, &other) == 0, "other switches: AUTO");
        for (int i = 0; i < FAN_NVALS; i++) /* what the menu writes reads back as the same value */
        {
            fan_fs w = {{nullptr}};
            char sw[16];
            if (i)
                w.on[0] = fan_switch(sw, sizeof(sw), i);
            CHECK(fan_from_switches(fan_fs_on, &w) == i, "round trip %d", i);
        }
    }
    /* the rewrite loop */
    {
        fan_hold h;
        fan_hold_init(&h);
        int c = 0, ev = 0, writes = 0;
        for (double t = 0.0; t < 20.0; t += 1.0) /* no switch, ever: nothing written (behaviour before F5f) */
            writes += fan_plan(&h, -1, t, &c, &ev);
        CHECK(writes == 0 && h.held == -1, "no switch: never a write (%d)", writes);
        fan_hold_init(&h);
        CHECK(fan_plan(&h, 60, 100.0, &c, &ev) == 1 && c == 60 && ev == FAN_EV_START, "picked: written at once, start");
        CHECK(fan_plan(&h, 60, 101.0, &c, &ev) == 0, "not again within 2 s");
        CHECK(fan_plan(&h, 60, 102.0, &c, &ev) == 1 && c == 60 && ev == FAN_EV_NONE, "rewritten after 2 s, quietly");
        CHECK(fan_result(&h, 0) == 1 && fan_result(&h, 0) == 0, "a failure said once");
        CHECK(fan_result(&h, 1) == 0 && fan_result(&h, 0) == 1, "again after a write that worked");
        CHECK(fan_plan(&h, 50, 104.0, &c, &ev) == 1 && c == 50 && ev == FAN_EV_CHANGE && h.fail_said == 0,
              "another threshold: change, failures said anew");
        CHECK(fan_plan(&h, -1, 105.0, &c, &ev) == 0, "AUTO within 2 s: waits for the step");
        CHECK(fan_plan(&h, -1, 106.0, &c, &ev) == 1 && c == FAN_AUTO_C && ev == FAN_EV_RESTORE && h.held == -1,
              "back to AUTO: 77 C once");
        writes = 0;
        for (double t = 108.0; t < 130.0; t += 1.0)
            writes += fan_plan(&h, -1, t, &c, &ev);
        CHECK(writes == 0, "then nothing (%d writes)", writes);
        CHECK(fan_plan(&h, 150, 130.0, &c, &ev) == 1 && c == 100, "a threshold past the range is clamped");
    }
}

/* F6f (owner 12-12): the Multiplier row reads X2, greyed, while the Generator row is not FSR3 (DYNAMIC / X3 / X4 are
 * FSR3's); on FSR3 it is open. The Generator row: three values, its help by what runs */
static void gen_rows(bool fg_now, int gen, int f4s_gen, md_item out[3], int f4t_gen = -1, int gen_run = MD_GEN_RUN_PICK,
                     int f4fg = -1, bool gen_lean = false)
{
    md_state s = {};
    s.render_top = 0;
    s.npresets = 1;
    s.preset_names[0] = "AUTO";
    s.preset_names[1] = "CUSTOM";
    s.f4fg_now = fg_now;
    s.f4s_gen = f4s_gen;
    s.f4t_gen = f4t_gen;
    s.gen_run = gen_run;   /* F4W S2 */
    s.gen_lean = gen_lean; /* F4W S3 */
    s.v[IT_GEN] = gen;
    s.v[IT_F4FG] = f4fg >= 0 ? f4fg : fg_now ? 1 : 0;
    s.v[IT_MODE] = MODE_60_120;
    md_build_pages(s);
    const int ids[3] = {IT_GEN, IT_FGMULT, IT_F4FG};
    for (int k = 0; k < 3; k++)
    {
        const md_item *r = row_item(ids[k]);
        out[k] = r ? *r : md_item{};
    }
}
/* issue 29: the Character guard row while an LSFG session has the Guard (md_state.f4t_guard): shown in SDR and HDR
 * whatever the Generator row picks for the next launch, once, on a Tuning page that still holds every row; without it
 * the page is what it was (a row on MOTION / LSFG in SDR, none on FSR3 or in HDR) */
static void test_f4t_guard_row(void)
{
#if G6_FSR4_F4
    int cases = 0;
    for (int gen = GEN_MOTION; gen <= GEN_FSR3; gen++)
        for (int hdr = 0; hdr < 2; hdr++)
            for (int on = 0; on < 2; on++)
            {
                md_state s = {};
                s.npresets = 1;
                s.preset_names[0] = "AUTO";
                s.v[IT_GEN] = gen;
                s.v[IT_MODE] = MODE_60_120;
                s.hdr = hdr != 0;
                s.f4t_guard = on != 0;
                md_build_pages(s);
                const bool want = on || (gen != GEN_FSR3 && !hdr);
                CHECK((md_row_of(1, IT_GUARD) >= 0) == want, "gen %d, hdr %d, guard %d: the row %s", gen, hdr, on,
                      want ? "shows" : "stays away");
                int seen = 0;
                for (int r = 0; r < g_md_rcount[1]; r++)
                    seen += g_md_rowid[1][r] == IT_GUARD;
                CHECK(seen == (want ? 1 : 0) && g_md_rcount[1] <= MD_MAX_ITEMS, "once, %d rows", g_md_rcount[1]);
                CHECK(md_row_of(1, IT_SAVE) >= 0 && md_row_of(1, IT_LOOKWORLD) == g_md_rcount[1] - 1 &&
                          md_row_of(1, IT_FAN) >= 0 && md_row_of(1, IT_ANTILAG) >= 0,
                      "gen %d, hdr %d, guard %d: Tuning keeps its other rows", gen, hdr, on);
                CHECK((md_row_of(1, IT_OVLPOS) >= 0) != (md_row_of(2, IT_OVLPOS) >= 0) &&
                          (md_row_of(1, IT_MENUKEY) >= 0) != (md_row_of(2, IT_MENUKEY) >= 0),
                      "gen %d, hdr %d, guard %d: Overlay position and the Menu button on one page", gen, hdr, on);
                cases++;
            }
    CHECK(cases == 12, "%d cases", cases);
    build_main();
#endif
}
/* issue 29: the Multiplier row on LSFG - open, with its own help, only where LSFG has x3 / x4 (md_state.f4t_mult: offered,
 * one generator a session) and LSFG is what runs (nothing running: what is picked); MOTION stays X2, its help naming LSFG
 * too; FSR3's row, and every row without f4t_mult, as before. And the layout the Multiplier asks for (md_f4fg_layout):
 * LSFG's as FSR3's */
static void test_f4t_mult_row(void)
{
#if G6_FSR4_F4
    check_help(MD_FGMULT_X2_LSFG_HELP, "Multiplier held at X2 (MOTION; LSFG has x3 / x4)");
    check_help(MD_FGMULT_LSFG_HELP, "Multiplier on LSFG");
    CHECK(strstr(MD_FGMULT_LSFG_HELP, "LSFG") && !strstr(MD_FGMULT_LSFG_HELP, "FSR3"), "LSFG's own help");
    for (const char *h : {MD_F5_X3_HELP[0], MD_F5_X4_HELP[0], MD_F5_MODE_HELP, MD_F5_X4_UNLOCK_HELP})
        CHECK(strstr(h, "FSR3") && strstr(h, "LSFG"), "x3 / x4 help names both generators: \"%s\"", h);
    for (const char *h : {MD_F5_X3_HELP[1], MD_F5_X4_HELP[1]})
        CHECK(!strstr(h, "FSR3") && !strstr(h, "LSFG"), "x3 / x4 runs: whichever generator: \"%s\"", h);
    int cases = 0, open_lsfg = 0;
    for (int mult = 0; mult < 2; mult++)
        for (int run = -1; run <= GEN_FSR3; run++)
            for (int pick = GEN_MOTION; pick <= GEN_FSR3; pick++)
                for (int v = 0; v < 4; v++)
                {
                    md_state s = {};
                    s.npresets = 1;
                    s.preset_names[0] = "AUTO";
                    s.preset_names[1] = "CUSTOM";
                    s.f4fg_now = run >= 0;
                    s.f4t_gen = mult ? (int)F4S_MS_LIVE : -1;
                    s.gen_run = run;
                    s.v[IT_GEN] = pick;
                    s.v[IT_F4FG] = 1;
                    s.v[IT_MODE] = MODE_60_120;
                    s.v[IT_FGMULT] = v;
                    md_state old = s;
                    s.f4t_mult = mult != 0;
                    md_build_pages(old);
                    const md_item *const o = row_item(IT_FGMULT);
                    const md_item was = o ? *o : md_item{};
                    md_build_pages(s);
                    const md_item *const m = row_item(IT_FGMULT);
                    CHECK(o && m, "the Multiplier row");
                    if (!o || !m)
                        continue;
                    cases++;
                    const int g = run >= 0 ? run : pick;
                    if (g == GEN_LSFG && mult)
                    {
                        open_lsfg++;
                        CHECK(was.greyed && was.help == MD_FGMULT_X2_HELP, "run %d, pick %d: X2 without it", run, pick);
                        CHECK(!m->greyed && m->nvals == 4 && m->help == MD_FGMULT_LSFG_HELP &&
                                  strcmp(m->vals[v], MD_IT[IT_FGMULT].vals[v]) == 0,
                              "run %d, pick %d, value %d: open on LSFG (\"%s\")", run, pick, v, m->vals[v]);
                    }
                    else if (g == GEN_MOTION && mult)
                        CHECK(m->greyed && m->help == MD_FGMULT_X2_LSFG_HELP && strcmp(m->vals[v], "X2") == 0,
                              "run %d, pick %d, value %d: MOTION X2, FSR3 or LSFG for more", run, pick, v);
                    else
                    {
                        bool same = m->greyed == was.greyed && m->help == was.help && m->nvals == was.nvals;
                        for (int j = 0; j < MD_MAX_VALS; j++)
                            same = same && m->vals[j] == was.vals[j];
                        CHECK(same, "mult %d, run %d, pick %d, value %d: the row as before", mult, run, pick, v);
                    }
                }
    CHECK(cases == 2 * 4 * 3 * 4 && open_lsfg == (3 + 1) * 4, "%d cases, %d open on LSFG", cases, open_lsfg);
    /* X4 / X3 raise the Frame gen row's layout, X2 takes it down but for Mode 40->120, DYNAMIC leaves it; OFF stays */
    for (int f = 0; f <= 3; f++)
        for (int m40 = 0; m40 < 2; m40++)
        {
            CHECK(md_f4fg_layout(f, true, 3, m40 != 0) == (f ? 3 : 0), "X4 from %d", f);
            CHECK(md_f4fg_layout(f, true, 2, m40 != 0) == (!f ? 0 : f < 2 ? 2 : f), "X3 from %d", f);
            CHECK(md_f4fg_layout(f, true, 1, m40 != 0) == (f && !m40 ? 1 : f), "X2 from %d, 40->120 %d", f, m40);
            CHECK(md_f4fg_layout(f, true, 0, m40 != 0) == f, "DYNAMIC from %d", f);
            for (int k = 0; k < 4; k++)
                CHECK(md_f4fg_layout(f, false, k, m40 != 0) == f, "MOTION, value %d: %d stays", k, f);
        }
#endif
    build_main();
}
static void test_f6f_mult(void)
{
#if G6_FSR4_F4
    check_help(MD_FGMULT_X2_HELP, "Multiplier held at X2 (not FSR3)");
#endif
    int cases = 0;
    const int gens[2] = {GEN_MOTION, GEN_FSR3};
    for (int fg = 0; fg < 2; fg++)
        for (int gi = 0; gi < 2; gi++)
        {
            const int gen = gens[gi];
            md_item r[3];
            gen_rows(fg != 0, gen, F4S_MS_WAIT, r);
#if G6_FSR4_F4
            cases++;
            const md_item &g = r[0], &m = r[1];
            CHECK(g.nvals == 3 && g.greyed == !fg, "fg %d, gen %d: Generator three values, greyed without Frame gen", fg, gen);
            CHECK(g.help == (!fg ? MD_GEN_F4_OFF_HELP : gen == GEN_FSR3 ? MD_GEN_F4_FSR3_HELP[F4S_MS_WAIT] : MD_GEN_F4_MOTION_HELP),
                  "fg %d, gen %d: Generator help", fg, gen);
            if (m.nvals > 0)
            {
                if (gen != GEN_FSR3)
                {
                    bool all = m.greyed && m.help == MD_FGMULT_X2_HELP;
                    for (int j = 0; j < m.nvals && j < MD_MAX_VALS; j++)
                        all = all && m.vals[j] && strcmp(m.vals[j], "X2") == 0;
                    CHECK(all, "fg %d: Multiplier X2, greyed, on MOTION", fg);
                }
                else
                    CHECK(!m.greyed && m.help != MD_FGMULT_X2_HELP, "fg %d: Multiplier open on FSR3", fg);
            }
#else
            (void)r;
            cases++;
#endif
        }
    CHECK(cases == 4, "%d cases", cases);
    build_main();
}

/* F6g (owner 12-12): the Frame gen row reads OFF / ON - every ON value (ON, ON X3, ON X4: the layout) shows what runs
 * now (ON X2 / X3 / X4, or ON with no generated frames now); a press turns it OFF, or ON at the layout it had */
static void test_f6g_frame_gen(void)
{
    static const char *const WANT[6] = {"ON", "ON", "ON X2", "ON X3", "ON X4", "ON: NEEDS 1080P"};
    const float wm = md_text_w(MF_PILL, "UNLOCK FG 120HZ", 2.f);
    for (int k = 0; k < 6; k++)
        CHECK(MD_F4FG_ON_NAMES[k] && strcmp(MD_F4FG_ON_NAMES[k], WANT[k]) == 0 &&
                  md_text_w(MF_PILL, MD_F4FG_ON_NAMES[k], 2.f) < wm,
              "Frame gen's live name %d: \"%s\"", k, MD_F4FG_ON_NAMES[k]);
    int rows_seen = 0;
    static const int MULT[4] = {0, 2, 3, 4};
    for (int mi = 0; mi < 4; mi++)
        for (int v = 0; v < 4; v++)
        {
            md_state s = f5d_state(MULT[mi] != 0, MULT[mi] == 3, MULT[mi] == 4, v, MODE_60_120);
            s.f4fg_mult = MULT[mi];
            md_build_pages(s);
            const md_item *f = row_item(IT_F4FG);
            if (!f)
                continue;
            rows_seen++;
            const char *want = v == 0 ? "OFF" : WANT[MULT[mi]];
            CHECK(f->nvals == 4 && f->vals[v] && strcmp(f->vals[v], want) == 0, "runs x%d, value %d: \"%s\" (want \"%s\")",
                  MULT[mi], v, f->vals[v] ? f->vals[v] : "(null)", want);
            CHECK(f->vals[0] && strcmp(f->vals[0], "OFF") == 0, "runs x%d, value %d: OFF stays OFF", MULT[mi], v);
            /* the help is the layout's, as before F6g (test_f5d_x4 tables it) */
            CHECK(f->help == (v == 3 ? MD_F5_X4_HELP[MULT[mi] == 4 ? 1 : 0]
                              : v == 2 ? MD_F5_X3_HELP[MULT[mi] == 3 ? 1 : 0]
                                       : MD_F4FG_HELP[v == 1 ? 1 : 0][MULT[mi] != 0 ? 1 : 0]),
                  "runs x%d, value %d: the layout's help", MULT[mi], v);
        }
#if G6_FSR4_F4
    CHECK(rows_seen == 16, "the Frame gen row in an FSR4 build (%d)", rows_seen);
#else
    CHECK(rows_seen == 0, "no Frame gen row outside FSR4 builds (%d)", rows_seen);
#endif
    /* fgsize (FW 10.01 report, 12-17): MOTION / FSR3 refuse a render above 1080P (menu.inc menu_f4fg_mult 5) - every ON
     * value reads ON: NEEDS 1080P and its help says what to change: [0] the Render row, [1] the Upscaler first (Render
     * greyed), [2] the Launch resolution (no Render row). OFF (picked for the next launch) keeps its own help */
    int size_seen = 0;
    for (int rs = 0; rs < 3; rs++)
        for (int v = 0; v < 4; v++)
        {
            md_state s = f5d_state(true, false, false, v, MODE_60_120);
            s.f4fg_mult = 5;
            s.render_top = rs == 2 ? -1 : 0;
            s.render_off = rs == 1;
            md_build_pages(s);
            const md_item *f = row_item(IT_F4FG);
            if (!f)
                continue;
            size_seen++;
            const char *want = v == 0 ? "OFF" : WANT[5];
            CHECK(f->vals[v] && strcmp(f->vals[v], want) == 0, "render above 1080P, Render state %d, value %d: \"%s\"", rs,
                  v, f->vals[v] ? f->vals[v] : "(null)");
            CHECK(f->help == (v == 0 ? MD_F4FG_HELP[0][1] : MD_F4FG_SIZE_HELP[rs]),
                  "render above 1080P, Render state %d, value %d: the help", rs, v);
        }
#if G6_FSR4_F4
    CHECK(size_seen == 12, "the Frame gen row at NEEDS 1080P (%d)", size_seen);
#else
    CHECK(size_seen == 0, "no Frame gen row outside FSR4 builds (%d)", size_seen);
#endif
    /* the press: OFF from every ON; ON at the layout it had, 1 when it had none (or a value out of range) */
    for (int cur = 1; cur <= 3; cur++)
        for (int last = -1; last <= 4; last++)
            CHECK(md_f4fg_press(cur, last) == 0, "press at %d (last %d): OFF", cur, last);
    static const int BACK[6] = {1, 1, 1, 2, 3, 1}; /* last = -1 .. 4 */
    for (int last = -1; last <= 4; last++)
        CHECK(md_f4fg_press(0, last) == BACK[last + 1], "press at OFF (last %d): %d", last, md_f4fg_press(0, last));
    /* OFF -> ON -> OFF -> ON keeps the layout, as menu.inc does it (g_f4fg_last_on takes the value a press leaves) */
    int val = 3, last_on = 1;
    for (int i = 0; i < 4; i++)
    {
        if (val >= 1)
            last_on = val;
        val = md_f4fg_press(val, last_on);
        CHECK(val == (i % 2 == 0 ? 0 : 3), "press %d: %d", i, val);
    }
    /* the layout from the Multiplier row (menu.inc menu_write_switches): [f4fg 0..3][mult 0 DYNAMIC .. 3 X4], FSR3,
     * Mode not 40->120 - X4 ON X4, X3 at least ON X3, X2 plain ON, DYNAMIC leaves it; OFF stays OFF */
    static const int WANT_L[4][4] = {{0, 0, 0, 0}, {1, 1, 2, 3}, {2, 1, 2, 3}, {3, 1, 3, 3}};
    for (int f = 0; f < 4; f++)
        for (int m = 0; m < 4; m++)
        {
            CHECK(md_f4fg_layout(f, true, m, false) == WANT_L[f][m], "layout: Frame gen %d, Multiplier %d -> %d (want %d)",
                  f, m, md_f4fg_layout(f, true, m, false), WANT_L[f][m]);
            /* MOTION: the row as it is */
            CHECK(md_f4fg_layout(f, false, m, false) == f, "layout, not FSR3: Frame gen %d, Multiplier %d kept", f, m);
            /* Mode 40->120 runs on the x3 layout: X2 does not take it down; X3 / X4 raise as without it */
            CHECK(md_f4fg_layout(f, true, m, true) == (m == 1 ? f : WANT_L[f][m]), "layout, Mode 40->120: %d, %d", f, m);
        }
    CHECK(md_f4fg_layout(4, true, 3, false) == 4 && md_f4fg_layout(-1, true, 3, false) == -1,
          "layout: a value outside 0..3 left alone");
    build_main();
}

/* a Pro's Upscaling page: PSSR shows Pro mode alone, the TAA mode adds the live Upscaler row (FSR4), a base PS5 has
 * only the Upscaler row */
static void test_pro_upscaler(void)
{
    md_state s = {};
    s.render_top = 0;
    s.npresets = 1;
    s.preset_names[0] = "AUTO";
    s.preset_names[1] = "CUSTOM";
    md_build_pages(s);
    CHECK(md_row_of(4, IT_UPSCALER) == 0 && md_row_of(4, IT_TAAMODE) < 0, "base PS5: the Upscaler row only");
    s.pro = true;
    s.v[IT_UPSCALER] = UPS_PSSR;
    md_build_pages(s);
    CHECK(md_row_of(4, IT_TAAMODE) == 0 && md_row_of(4, IT_UPSCALER) < 0, "Pro with PSSR: Pro mode only");
    s.pro_taa = true;
    s.v[IT_UPSCALER] = UPS_FSR4FULL;
    md_build_pages(s);
    CHECK(md_row_of(4, IT_TAAMODE) == 0 && md_row_of(4, IT_UPSCALER) == 1, "Pro in TAA mode: Pro mode, then Upscaler");
    CHECK(g_md_rcount[4] <= MD_MAX_ITEMS, "Pro in TAA mode: %d rows fit", g_md_rcount[4]);
    if (G6_FSR4_F4)
        CHECK(md_row_of(4, IT_F4TAA) >= 0, "Pro in TAA mode: Game TAA under FSR4 still shown");
    build_main();
}

/* ---- the VI-Patch page (menu_draw.h md_vp_*, ps5-fsr4-lite THIET-KE-VIPATCH-MENU.md 1, step 1). VI-Patch's file is not
 * in this repository: the payload's list (ps5-fg-vp-list.txt, user_patches.inc up_write_vp_list) is built here from
 * vipatch_rows.h's names, in v1.9.5's file order, with the cave ranges of native/one/tests/vp_room_test.c ---- */
struct vp_fix
{
    const char *slot, *state, *flags, *cave, *name, *detail;
};
#define VP_NC "8f69580:378,8f69800:893,8f6a000:501,8f6a39e:88,8f6ae00:109" /* No clothing, 1,969 bytes */
#define VP_MV "8f69700:233,8f6ac00:286,8f69b80:1127"                      /* Mandy / Vicky, 1,646 */
#define VP_GY "8f6a600:512,8f6a800:308,8f6bc00:458"                       /* Gyro aim, 1,278 */
static const char *const VP_FPS_WHY = "the mod sets resolution and frame rate";
static const vp_fix VP_V195[33] = {
    {"unlockfps", "na", "X", "-", "Unlock FPS", VP_FPS_WHY},
    {"fps60", "na", "X", "-", "60 FPS", VP_FPS_WHY},
    {"fps40", "na", "X", "-", "40 FPS", VP_FPS_WHY},
    {"res1080p", "na", "X", "-", "1080p", VP_FPS_WHY},
    {"res720p", "na", "X", "-", "720p", VP_FPS_WHY},
    {"nomotionblur", "na", "B:noblur", "-", "No Motion Blur", ""},
    {"nobloom", "off", "U", "8f6bf00:90", "No Bloom", ""},
    {"nocamerashake", "off", "-", "-", "No Camera Shake", ""},
    {"novignette", "na", "B:novignette", "-", "No Vignette", ""},
    {"nodarkedges", "na", "B:nodarkedges", "-", "No Dark Edges", ""},
    {"nodof", "na", "B:nodof", "-", "No depth of field", ""},
    {"nolensflare", "na", "B:nolensflare", "-", "No lens flare", ""},
    {"skipintro", "na", "B:skipintro", "-", "Skip intro logos", ""},
    {"closefix", "na", "B:closefix", "-", "Close game fix", ""},
    {"weatherfix", "na", "B:weather-story", "-", "Weather fix", ""},
    {"weatherclassic", "na", "B:weather", "-", "Weather fix Classic", ""},
    {"firstperson", "off", "U", "8f692e0:156", "First person", ""},
    {"noclothing", "off", "U", VP_NC, "No clothing", ""},
    {"char-mandy", "off", "U", VP_MV, "Mandy replaces Lucia", ""},
    {"char-vicky", "off", "U", VP_MV, "Vicky replaces Lucia", ""},
    {"ps5pro-pssr", "na", "B:ps5-preset", "-", "PS5 preset on PS5 Pro with PSSR", ""},
    {"ps5pro-taa", "na", "B:ps5-preset-taa", "-", "PS5 Preset on PS5 Pro with TAA", ""},
    {"uncensored", "off", "-", "-", "Uncensored", ""},
    {"uw-219", "off", "U", "8f6a220:76", "Ultrawide 21:9", ""},
    {"uw-329", "off", "U", "8f6a220:76", "Ultrawide 32:9", ""},
    {"freecam", "off", "U,S", "8f6b000:945", "Freecam", ""},
    {"gyroaim", "off", "U,S", VP_GY, "Gyro aim", ""},
    {"goredeadbodies", "off", "-", "-", "Gore dead bodies", ""},
    {"dism-25", "off", "U", "8f6ab60:59", "Dismemberment 25%", ""},
    {"dism-50", "off", "U", "8f6ab60:59", "Dismemberment 50%", ""},
    {"dism-100", "off", "U", "8f6ab60:59", "Dismemberment 100%", ""},
    {"nocriminalprofile", "off", "U", "8f6aba0:26", "No criminal profile", ""},
    {"blastdism", "off", "-", "-", "Explosion dismemberment", ""},
};
static char g_vp_text[16384];
/* the list's #pieces and #codemem lines: the payload's at mode OFF (VI-Patch step 2: eight numbers, the first stage 0) */
#define VP_HEAD_OFF "#pieces\t3877\t2068\t53\t303\t36\t181\t51\t0\n#codemem\toff\t-\n"
static const char *g_vp_head = VP_HEAD_OFF;
/* the list as the payload writes it; extra: more rows (already in the list's format), taken: #taken */
static void vp_list(const char *extra = "", const char *taken = "-", bool file = true)
{
    size_t o = (size_t)snprintf(g_vp_text, sizeof(g_vp_text), "# VI-Patch entries (test)\n");
    if (!file)
    {
        snprintf(g_vp_text + o, sizeof(g_vp_text) - o, "#file\t-\t0\t0\n%s#taken\t-\n", g_vp_head);
        return;
    }
    o += (size_t)snprintf(g_vp_text + o, sizeof(g_vp_text) - o,
                          "#file\tps5-fg-patches/VI-Patch.xml\t33\t33\n%s#taken\t%s\n", g_vp_head, taken);
    for (int i = 0; i < 33; i++)
    {
        const vp_fix &f = VP_V195[i];
        o += (size_t)snprintf(g_vp_text + o, sizeof(g_vp_text) - o, "%s\t%s\t%08x\t%s\t%s\t%s%s%s\n", f.slot, f.state,
                              0x5a000000u + (unsigned)i, f.flags, f.cave, f.name, f.detail[0] ? "\t" : "", f.detail);
    }
    snprintf(g_vp_text + o, sizeof(g_vp_text) - o, "%s", extra);
}
/* the switches as a test sees them */
struct vp_sw
{
    char on[64][40];
    int non;
    char log[128][48];
    int nlog;
};
static vp_sw g_vpsw;
static bool vp_sw_on(const char *name, void *)
{
    for (int i = 0; i < g_vpsw.non; i++)
        if (strcmp(g_vpsw.on[i], name) == 0)
            return true;
    return false;
}
static void vp_sw_write(const char *name, bool on, void *)
{
    if (g_vpsw.nlog < 128)
        snprintf(g_vpsw.log[g_vpsw.nlog++], sizeof(g_vpsw.log[0]), "%c%s", on ? '+' : '-', name);
    int at = -1;
    for (int i = 0; i < g_vpsw.non; i++)
        if (strcmp(g_vpsw.on[i], name) == 0)
            at = i;
    if (on && at < 0 && g_vpsw.non < 64)
        snprintf(g_vpsw.on[g_vpsw.non++], sizeof(g_vpsw.on[0]), "%s", name);
    else if (!on && at >= 0)
        memcpy(g_vpsw.on[at], g_vpsw.on[--g_vpsw.non], sizeof(g_vpsw.on[0]));
}
static bool vp_wrote(const char *w) /* "+vp-dism-50" / "-xml-5a00001c" */
{
    for (int i = 0; i < g_vpsw.nlog; i++)
        if (strcmp(g_vpsw.log[i], w) == 0)
            return true;
    return false;
}
static md_vp g_tvp;
/* g_tvp from the list, the switches in `on` (names, nullptr-ended); untested: SHOW */
static void vp_load(int model, bool untested, const char *const *on = nullptr, const char *extra = "",
                    const char *taken = "-", bool file = true)
{
    memset(&g_vpsw, 0, sizeof(g_vpsw));
    for (int i = 0; on && on[i]; i++)
        snprintf(g_vpsw.on[g_vpsw.non++], sizeof(g_vpsw.on[0]), "%s", on[i]);
    if (untested)
        snprintf(g_vpsw.on[g_vpsw.non++], sizeof(g_vpsw.on[0]), "vp-untested");
    vp_list(extra, taken, file);
    g_tvp.model = model, g_tvp.bmask = 0;
    md_vp_parse(g_tvp, g_vp_text);
    md_vp_read_picks(g_tvp, vp_sw_on, nullptr);
    g_tvp.view = MD_VPV_HUB;
    md_vp_build(g_tvp, MD_VP);
}
static int vp_ent(const char *slot)
{
    for (int i = 0; i < g_tvp.n; i++)
        if (strcmp(g_tvp.e[i].slot, slot) == 0)
            return i;
    return -1;
}
/* the row of the shown page whose label is l, -1 none */
static int vp_row(const char *l)
{
    for (int i = 0; i < g_md_xcount; i++)
        if (strcmp(g_md_xitems[i].label, l) == 0)
            return i;
    return -1;
}
/* the room md_render gives a row's label before it cuts it (unselected; the selected row's long-name rule keeps it
 * whole): an action row the width less its chevron, a value row the width less its widest value's pill */
static float label_room(const md_item &it)
{
    const float lx = MD_L + 82, rx_end = MD_W - MD_L + 6;
    if (!it.nvals)
        return rx_end - (it.info ? 0.f : 48.f) - lx;
    float pw = 150.f;
    for (int j = 0; j < it.nvals; j++)
        pw = md_max(pw, (float)(int)(md_text_w(MF_PILL, it.vals[j], 2.f) + 70.f));
    return rx_end - pw - 20.f - lx;
}
/* every character of s has a glyph in the font (md_text skips one it has not: "21:9" drew as "219") */
static bool all_glyphs(int font, const char *s)
{
    for (const char *p = s; *p;)
    {
        if (*p == '\n')
        {
            p++;
            continue;
        }
        if (!md_glyph(font, md_utf8(p)))
            return false;
    }
    return true;
}
/* the shown page: every label within 20 characters (ours) and its row's room, every help two lines within 848 px,
 * values within the row's, every character in its font */
static void vp_check_page(const char *where)
{
    CHECK(g_md_xcount >= 1 && g_md_xcount <= MD_MAX_ITEMS, "%s: %d rows", where, g_md_xcount);
    for (int i = 0; i < g_md_xcount; i++)
    {
        const md_item &it = g_md_xitems[i];
        char w[96], caps[128];
        snprintf(w, sizeof(w), "%s row %d (%s)", where, i, it.label);
        CHECK(strlen(it.label) <= VP_LABEL_MAX - 1, "%s: label over 20 characters", w);
        const float lw = md_text_w(MF_ROW, md_caps(it.label, caps, sizeof(caps)), 0.f);
        CHECK(lw <= label_room(it), "%s: label %.1f px over its room %.1f", w, lw, label_room(it));
        check_help(it.help, w);
        CHECK(all_glyphs(MF_ROW, caps) && all_glyphs(MF_ROWB, caps) && all_glyphs(MF_HELP, it.help) &&
                  all_glyphs(MF_ICON, it.icon),
              "%s: a character the menu's fonts do not have", w);
        CHECK(g_md_vprow[i].val >= 0 && (it.nvals == 0 || g_md_vprow[i].val < it.nvals), "%s: value %d of %d", w,
              g_md_vprow[i].val, it.nvals);
        for (int j = 0; j < it.nvals; j++)
            CHECK(it.vals[j] && it.vals[j][0] && all_glyphs(MF_PILL, it.vals[j]), "%s: value %d \"%s\" empty or not in the pill's font",
                  w, j, it.vals[j] ? it.vals[j] : "");
    }
}
/* go into the hub's row labelled l; the page MD_VPG it opens */
static bool vp_open(const char *l)
{
    g_tvp.view = MD_VPV_HUB;
    md_vp_build(g_tvp, MD_VP);
    const int r = vp_row(l);
    int fov = 0, tp = -1, ts = -1;
    return r >= 0 && md_vp_press(g_tvp, MD_VP, r, 1, &fov, &tp, &ts) == MD_VPP_VIEW && tp == MD_VPG && ts == 0;
}
static int vp_press(const char *l, int d, int *fov = nullptr)
{
    int f = fov ? *fov : 0, tp = -1, ts = -1;
    const int a = md_vp_press(g_tvp, MD_VPG, vp_row(l), d, &f, &tp, &ts);
    if (fov)
        *fov = f;
    return a;
}
static const char *vp_help(const char *l)
{
    const int r = vp_row(l);
    return r >= 0 ? g_md_xitems[r].help : "";
}
static const char *vp_val(const char *l)
{
    const int r = vp_row(l);
    return r >= 0 ? g_md_xitems[r].vals[g_md_vprow[r].val] : "";
}

static void test_vp_hub(void)
{
    CHECK(MD_VP == 18 && MD_VPG == 19 && MD_PAGES == 25,
          "the VI-Patch pages 18 / 19 of 25 (20: WINDYLIGHTING, 21: ADVANCED · LENS, 22: ADVANCED · FILM, 23: ADVANCED · "
          "EXTRA, 24: ADVANCED · CARS)");
    CHECK(strcmp(MD_IT[IT_XML].label, "VI-Patch & XML patches") == 0, "IT_XML's label");
    check_help(MD_IT[IT_XML].help, "IT_XML");
    {
        char caps[64];
        const float lw = md_text_w(MF_ROW, md_caps(MD_IT[IT_XML].label, caps, sizeof(caps)), 0.f);
        CHECK(lw <= label_room(MD_IT[IT_XML]), "IT_XML label %.1f px over %.1f", lw, label_room(MD_IT[IT_XML]));
    }
    /* no file: one row saying where to put it; page 3's VI-Patch row the same */
    vp_load(2, false, nullptr, "", "-", false);
    CHECK(!g_tvp.found && g_md_xcount == 1 && g_md_xitems[0].info && g_md_xitems[0].help == MD_VP_NOTFOUND_HELP,
          "no VI-Patch file: one information row");
    CHECK(md_vp_entry_help(g_tvp) == MD_VP_NOTFOUND_HELP, "page 3's VI-Patch row: not found");
    check_help(MD_VP_NOTFOUND_HELP, "not found");
    check_help(MD_VP_NOTFOUND_HELP_0103, "not found, on 01.003.001");
    g_gb = GB_0103; /* the text only: the file must be the one for the running version */
    CHECK(md_vp_entry_help(g_tvp) == MD_VP_NOTFOUND_HELP_0103, "not found on 01.003.001: that version's file");
    g_gb = GB_0102;
    vp_check_page("hub, no file");

    /* v1.9.5 on a Pro, untested HIDE: the four groups, Built in (11), Untested entries, Code room, the credit */
    vp_load(2, false);
    CHECK(g_tvp.found && g_tvp.n == 33 && g_tvp.pieces_ok, "the list: %d entries, room %d", g_tvp.n, g_tvp.pieces_ok);
    /* all39e: the PC's sections */
    static const char *const HUB[9] = {"Camera", "Gore", "World", "Picture", "Character",
                                       "Built in (11)", "Untested entries", "Code room", "VI-Patch by ZiZc3"};
    CHECK(g_md_xcount == 9, "hub: %d rows", g_md_xcount);
    for (int i = 0; i < 9 && i < g_md_xcount; i++)
        CHECK(strcmp(g_md_xitems[i].label, HUB[i]) == 0, "hub row %d: \"%s\", want \"%s\"", i, g_md_xitems[i].label, HUB[i]);
    vp_check_page("hub");
    CHECK(strcmp(vp_help("Camera"),
                 "First-person view, Free camera, No camera shake, Gyro aim.\n0 of 4 switched on.") == 0,
          "Camera's help: \"%s\"", vp_help("Camera"));
    CHECK(strcmp(line2(vp_help("Gore")), "0 of 3 switched on.") == 0, "Gore: three rows");
    CHECK(strcmp(vp_val("Untested entries"), "HIDE") == 0, "Untested entries HIDE");
    CHECK(strcmp(vp_val("Code room"), "FITS") == 0 && g_md_xitems[vp_row("Code room")].greyed, "Code room FITS, greyed");
    CHECK(strcmp(vp_help("Code room"),
                 "Your picks use 0.0 of 11.5 KB beside frame generation.\nNo change waits for the next launch.") == 0,
          "Code room's help: \"%s\"", vp_help("Code room"));
    CHECK(vp_row("New in this file (0)") < 0 && vp_row("New entries (0)") < 0, "no new entries: no row");
    /* the five frame-rate / resolution entries nowhere, not counted */
    {
        char h[256];
        snprintf(h, sizeof(h), "%s", md_vp_entry_help(g_tvp));
        CHECK(strcmp(h, "VI-Patch file found: 28 patches, 0 switched on.\nBy ZiZc3 and contributors - github.com/ZiZc3/VI-Patch") == 0,
              "page 3's VI-Patch row: \"%s\"", h);
        check_help(h, "page 3's VI-Patch row");
        static const char *const VP_HUBS[6] = {"Camera", "Gore", "World", "Picture", "Character", "Built in (11)"};
        for (int k = 0; k < 6; k++)
        {
            CHECK(vp_open(VP_HUBS[k]), "open %s", VP_HUBS[k]);
            for (int pass = 0; pass < 3; pass++) /* every screen of a list */
            {
                for (int i = 0; i < g_md_xcount; i++)
                    for (int x = 0; x < 5; x++)
                        CHECK(!strstr(g_md_xitems[i].label, VP_V195[x].name) && !strstr(g_md_xitems[i].label, "FPS"),
                              "%s: a frame-rate / resolution row \"%s\"", VP_HUBS[k], g_md_xitems[i].label);
                const int more = vp_row("More entries");
                if (more < 0)
                    break;
                int fov = 0, tp, ts;
                md_vp_press(g_tvp, MD_VPG, more, 1, &fov, &tp, &ts);
            }
        }
    }
    /* a base PS5: the Pro presets left out (R5) */
    vp_load(1, false);
    CHECK(vp_row("Built in (9)") >= 0, "base PS5: Built in (9)");
    /* SHOW, Characters: Play as LUCIA / MANDY / VICKY */
    vp_load(2, true);
    CHECK(strcmp(vp_val("Untested entries"), "SHOW") == 0, "Untested entries SHOW");
    CHECK(strcmp(vp_help("Character"), "No clothing, Mandy or Vicky, Uncensored.\n0 of 3 switched on.") == 0,
          "Characters' help: \"%s\"", vp_help("Character"));
}

static void test_vp_groups(void)
{
    struct want
    {
        const char *hub, *title;
        int n;
        const char *rows[5];
    };
    static const want W[5] = { /* all39e: the PC's sections, order and names (its Gyro aim under Camera) */
        {"Camera", "VI-PATCH · CAMERA", 4, {"First-person view", "Free camera", "No camera shake", "Gyro aim"}},
        {"Gore", "VI-PATCH · GORE", 3, {"Dismemberment", "Explosions dismember", "Gore on dead bodies"}},
        {"World", "VI-PATCH · WORLD", 1, {"No criminal profile"}},
        {"Picture", "VI-PATCH · PICTURE", 2, {"No bloom", "Ultrawide"}},
        {"Character", "VI-PATCH · CHARACTER", 3, {"No clothing", "Replace Lucia with", "Uncensored"}},
    };
    for (int show = 0; show < 2; show++)
    {
        vp_load(2, show == 1);
        for (int k = 0; k < 5; k++)
        {
            CHECK(vp_open(W[k].hub), "open %s", W[k].hub);
            CHECK(strcmp(g_md_vp_title[g_md_vp_tset & 1], W[k].title) == 0, "title \"%s\"", g_md_vp_title[g_md_vp_tset & 1]);
            CHECK(md_text_w(MF_SUB, W[k].title, 7.f) + MD_L + 2 <= MD_W - MD_INSET - 150 - 20 && all_glyphs(MF_SUB, W[k].title),
                  "title %s fits", W[k].title);
            CHECK(g_md_xcount == W[k].n, "%s: %d rows", W[k].hub, g_md_xcount);
            for (int i = 0; i < W[k].n && i < g_md_xcount; i++)
                CHECK(strcmp(g_md_xitems[i].label, W[k].rows[i]) == 0, "%s row %d \"%s\"", W[k].hub, i, g_md_xitems[i].label);
            char where[64];
            snprintf(where, sizeof(where), "%s (%s)", W[k].hub, show ? "SHOW" : "HIDE");
            vp_check_page(where);
            /* help line 1 from the table (1.3) */
            for (int i = 0; i < g_md_xcount; i++)
            {
                const md_vp_row &r = g_md_vprow[i];
                const char *h1 = r.kind == MD_VPR_FAM ? VP_FAMILIES[r.arg].help : g_tvp.e[r.arg].hit.help;
                CHECK(h1 && strncmp(g_md_xitems[i].help, h1, strlen(h1)) == 0, "%s: line 1 \"%s\"", g_md_xitems[i].label,
                      g_md_xitems[i].help);
            }
        }
        /* untested HIDE: First person greyed UNTESTED; No camera shake open */
        vp_open("Camera");
        const md_item &fp = g_md_xitems[vp_row("First-person view")], &cs = g_md_xitems[vp_row("No camera shake")];
        CHECK(show ? !fp.greyed && fp.nvals == 2 : fp.greyed && strcmp(fp.vals[0], "UNTESTED") == 0, "First person %s",
              show ? "pickable" : "UNTESTED");
        CHECK(!cs.greyed && cs.nvals == 2 && strcmp(cs.vals[0], "OFF") == 0 && strcmp(cs.vals[1], "ON") == 0,
              "No camera shake: OFF / ON");
        if (!show)
            CHECK(strcmp(line2(fp.help), MD_VP_L2_UNTESTED) == 0, "UNTESTED's line 2: \"%s\"", line2(fp.help));
    }
    /* the families' values (SHOW) */
    vp_load(2, true);
    vp_open("Character");
    {
        const md_item &it = g_md_xitems[vp_row("Replace Lucia with")];
        CHECK(it.nvals == 3 && strcmp(it.vals[0], "OFF") == 0 && strcmp(it.vals[1], "MANDY") == 0 &&
                  strcmp(it.vals[2], "VICKY") == 0,
              "Play as LUCIA / MANDY / VICKY");
    }
    vp_open("Gore");
    {
        const md_item &it = g_md_xitems[vp_row("Dismemberment")];
        CHECK(it.nvals == 4 && strcmp(it.vals[1], "25%") == 0 && strcmp(it.vals[3], "100%") == 0, "Dismemberment's values");
    }
    vp_open("Picture");
    {
        const md_item &it = g_md_xitems[vp_row("Ultrawide")];
        CHECK(it.nvals == 3 && strcmp(it.vals[0], "OFF") == 0 && strcmp(it.vals[1], "21:9") == 0 &&
                  strcmp(it.vals[2], "32:9") == 0,
              "Ultrawide OFF / 21:9 / 32:9");
    }
    /* a later file: Dismemberment 75% joins the family, an entry nobody knows goes to New in this file */
    vp_load(2, true, nullptr,
            "dism-75\toff\t5a0000f0\tU\t8f6ab60:59\tDismemberment 75%\n-\toff\t5a0000f1\t-\t-\tNight vision\n");
    CHECK(vp_row("New in this file (1)") >= 0, "New in this file (1)");
    vp_check_page("hub with a new entry");
    CHECK(g_md_xcount == 10, "hub with a new entry: %d rows", g_md_xcount);
    vp_open("Gore");
    {
        const md_item &it = g_md_xitems[vp_row("Dismemberment")];
        CHECK(it.nvals == 5 && strcmp(it.vals[3], "100%") == 0 && strcmp(it.vals[4], "75%") == 0,
              "a new family member joins after the table's (%d values)", it.nvals);
    }
    CHECK(vp_open("New in this file (1)") && g_md_xcount == 1 && strcmp(g_md_xitems[0].label, "Night vision") == 0 &&
              g_md_xitems[0].nvals == 2,
          "New in this file: Night vision OFF / ON");
    vp_check_page("New in this file");
    CHECK(vp_press("Night vision", 1) == MD_VPP_PICK, "pick Night vision");
    g_vpsw.nlog = 0;
    md_vp_switches(g_tvp, vp_sw_write, nullptr);
    CHECK(vp_wrote("+xml-5a0000f1") && g_vpsw.nlog == 1, "a new entry: its xml-<id> (%d writes)", g_vpsw.nlog);
}

static void test_vp_built_in(void)
{
    vp_load(2, false);
    CHECK(vp_open("Built in (11)"), "open Built in");
    CHECK(strcmp(g_md_vp_title[g_md_vp_tset & 1], "VI-PATCH · BUILT IN") == 0, "Built in's title");
    CHECK(g_md_xcount == 7 && strcmp(g_md_xitems[6].label, "More entries") == 0, "11 entries: 6 and More (%d rows)",
          g_md_xcount);
    vp_check_page("Built in, screen 1");
    const md_item &mb = g_md_xitems[0];
    CHECK(strcmp(mb.label, "No Motion Blur") == 0 && mb.greyed && mb.nvals == 1 && strcmp(mb.vals[0], "BUILT IN") == 0,
          "No Motion Blur BUILT IN");
    CHECK(strcmp(line2(mb.help), "Same patch as Game patches > Motion blur OFF.") == 0, "R1: \"%s\"", line2(mb.help));
    CHECK(strcmp(line2(vp_help("No Vignette")), "Already on in this mod.") == 0, "on by default: \"%s\"",
          line2(vp_help("No Vignette")));
    CHECK(strcmp(line2(vp_help("Skip intro logos")), "Same patch as Game patches > Skip intro logos.") == 0, "R1 skip intro: \"%s\"",
          vp_help("Skip intro logos"));
    int fov = 0, tp, ts;
    CHECK(md_vp_press(g_tvp, MD_VPG, 0, 1, &fov, &tp, &ts) == MD_VPP_NONE, "a BUILT IN row does not change");
    CHECK(md_vp_press(g_tvp, MD_VPG, 6, 1, &fov, &tp, &ts) == MD_VPP_DRAW && ts == g_md_xcount - 1, "More entries");
    CHECK(g_md_xcount == 6 && strcmp(g_md_xitems[5].label, "More entries") == 0, "screen 2: 5 and More (%d)", g_md_xcount);
    vp_check_page("Built in, screen 2");
    CHECK(strcmp(line2(vp_help("Weather fix")), "Same patch as Game patches > Story Mode Weather Fix.") == 0 &&
              strcmp(line2(vp_help("Weather fix Classic")), "Same patch as Game patches > Dynamic weather.") == 0,
          "R4: the weather rows");
    CHECK(strcmp(line2(vp_help("PS5 Pro preset PSSR")), "Built in: the mod sets it on a Pro (Upscaling > Pro mode).") == 0,
          "R5: \"%s\"", line2(vp_help("PS5 Pro preset PSSR")));
    md_vp_press(g_tvp, MD_VPG, g_md_xcount - 1, 1, &fov, &tp, &ts);
    CHECK(strcmp(g_md_xitems[0].label, "No Motion Blur") == 0, "More entries past the end: the first screen");
    /* Circle: 13 -> 12 at Built in's row, 12 -> 3 at its first row */
    int row = -1;
    CHECK(md_vp_back(g_tvp, MD_VPG, &row) == MD_VP && row == 5 && g_md_xcount == 9, "Circle on Built in -> hub row %d", row);
    vp_open("Gore");
    CHECK(md_vp_back(g_tvp, MD_VPG, &row) == MD_VP && row == 1, "Circle on Gore -> hub row %d", row);
    CHECK(md_vp_back(g_tvp, MD_VP, &row) == 3 && row == 0, "Circle on the hub -> page 3 row 0");
    CHECK(md_vp_back(g_tvp, 3, &row) == -1 && md_vp_back(g_tvp, MD_GG, &row) == -1, "not the VI-Patch page");
}

static void test_vp_picks(void)
{
    /* the line 2 states (1.5) */
    {
        static const char *const ON[] = {"vp-nocamerashake", "vp-uncensored", nullptr};
        vp_load(2, false, ON);
        CHECK(g_tvp.e[vp_ent("nocamerashake")].pick && g_tvp.e[vp_ent("uncensored")].pick, "picks read by slot");
        g_tvp.e[vp_ent("nocamerashake")].state = MD_VPS_APPLIED;
        g_tvp.e[vp_ent("uncensored")].state = MD_VPS_SKIPPED;
        snprintf(g_tvp.e[vp_ent("uncensored")].detail, sizeof(g_tvp.e[0].detail), "no room beside frame generation's code");
        g_tvp.e[vp_ent("blastdism")].flags |= MD_VPF_H;
        char l[200];
        md_vp_line2(g_tvp, vp_ent("nocamerashake"), true, l, sizeof(l));
        CHECK(strcmp(l, "Applied at this launch.") == 0, "applied + on: \"%s\"", l);
        md_vp_line2(g_tvp, vp_ent("nocamerashake"), false, l, sizeof(l));
        CHECK(strcmp(l, "Switched off: gone at the next launch.") == 0, "applied + off: \"%s\"", l);
        md_vp_line2(g_tvp, vp_ent("goredeadbodies"), true, l, sizeof(l));
        CHECK(strcmp(l, "Switched on: applies at the next launch.") == 0, "off + on: \"%s\"", l);
        md_vp_line2(g_tvp, vp_ent("uncensored"), true, l, sizeof(l));
        CHECK(strcmp(l, "Not applied at this launch: no room beside frame generation's code") == 0, "skipped + on: \"%s\"", l);
        md_vp_line2(g_tvp, vp_ent("blastdism"), false, l, sizeof(l));
        CHECK(strcmp(l, MD_VP_L2_HELD) == 0, "held: \"%s\"", l);
        g_tvp.e[vp_ent("nocamerashake")].flags |= MD_VPF_N;
        md_vp_line2(g_tvp, vp_ent("nocamerashake"), true, l, sizeof(l));
        CHECK(strcmp(l, "Applied at this launch: updated since you picked it.") == 0, "N: \"%s\"", l);
        g_tvp.e[vp_ent("goredeadbodies")].flags |= MD_VPF_X;
        snprintf(g_tvp.e[vp_ent("goredeadbodies")].detail, sizeof(g_tvp.e[0].detail), "its code uses memory frame generation uses");
        md_vp_line2(g_tvp, vp_ent("goredeadbodies"), false, l, sizeof(l));
        CHECK(strcmp(l, "Cannot be used: its code uses memory frame generation uses") == 0, "R10: \"%s\"", l);
        CHECK(!md_vp_owned(g_tvp.e[vp_ent("goredeadbodies")]) && !md_vp_in_group(g_tvp.e[vp_ent("goredeadbodies")]),
              "a blocked entry is not in its group");
        CHECK(vp_open("New in this file (1)"), "a blocked entry: under New in this file");
        CHECK(g_md_xitems[0].greyed && strcmp(g_md_xitems[0].vals[0], "BLOCKED") == 0, "BLOCKED");
        vp_check_page("BLOCKED");
        /* the group rows' helps in these states */
        vp_open("Character");
        vp_check_page("Characters, states");
        vp_open("Gore");
        vp_check_page("Gore, states");
    }
    /* R8: a selector writes one switch and clears its siblings; an old xml-<id> pick moves to the slot */
    {
        static const char *const ON[] = {"xml-5a00001c", nullptr}; /* dism-25's old Your XML patches switch */
        vp_load(2, true, ON);
        const int d25 = vp_ent("dism-25"), d50 = vp_ent("dism-50");
        CHECK(g_tvp.e[d25].pick && g_tvp.e[d25].xml && !g_tvp.e[d25].sw, "an old xml-<id> counts as a pick");
        vp_open("Gore");
        CHECK(strcmp(vp_val("Dismemberment"), "25%") == 0, "Dismemberment 25%%");
        CHECK(vp_press("Dismemberment", 1) == MD_VPP_PICK && strcmp(vp_val("Dismemberment"), "50%") == 0, "-> 50%%");
        md_vp_switches(g_tvp, vp_sw_write, nullptr);
        CHECK(vp_wrote("+vp-dism-50") && vp_wrote("-xml-5a00001c") && !vp_wrote("+vp-dism-25") && !vp_wrote("+vp-dism-100"),
              "one switch: vp-dism-50 on, the old xml-<id> gone (%d writes)", g_vpsw.nlog);
        CHECK(!g_tvp.e[d25].pick && g_tvp.e[d50].pick, "the siblings cleared");
        g_vpsw.nlog = 0;
        CHECK(vp_press("Dismemberment", 1) == MD_VPP_PICK && strcmp(vp_val("Dismemberment"), "100%") == 0, "-> 100%%");
        md_vp_switches(g_tvp, vp_sw_write, nullptr);
        CHECK(g_vpsw.nlog == 2 && vp_wrote("+vp-dism-100") && vp_wrote("-vp-dism-50"), "50 -> 100: two writes (%d)", g_vpsw.nlog);
        g_vpsw.nlog = 0;
        CHECK(vp_press("Dismemberment", 1) == MD_VPP_PICK && strcmp(vp_val("Dismemberment"), "THE GAME'S") == 0, "-> the game's");
        CHECK(vp_press("Dismemberment", -1) == MD_VPP_PICK && strcmp(vp_val("Dismemberment"), "100%") == 0, "OFF <- 100%%");
        md_vp_switches(g_tvp, vp_sw_write, nullptr);
        CHECK(g_vpsw.nlog == 0, "back where it was: nothing written (%d)", g_vpsw.nlog);
        /* the hub's Untested entries: its switch */
        md_vp_build(g_tvp, MD_VP);
        int fov = 0, tp, ts;
        CHECK(md_vp_press(g_tvp, MD_VP, vp_row("Untested entries"), 1, &fov, &tp, &ts) == MD_VPP_PICK && !g_tvp.untested,
              "Untested entries -> HIDE");
        md_vp_switches(g_tvp, vp_sw_write, nullptr);
        CHECK(vp_wrote("-vp-untested") && g_vpsw.nlog == 1, "vp-untested cleared");
        for (int i = 0; i < g_vpsw.nlog; i++)
            CHECK(!strstr(g_vpsw.log[i], "trying") && !strstr(g_vpsw.log[i], "ids"), "never the payload's: %s", g_vpsw.log[i]);
        /* HIDE with Dismemberment picked: the pick stays changeable, not applied */
        vp_open("Gore");
        CHECK(!g_md_xitems[vp_row("Dismemberment")].greyed && strcmp(vp_val("Dismemberment"), "100%") == 0,
              "a picked untested entry stays changeable");
        CHECK(strcmp(line2(vp_help("Dismemberment")), MD_VP_L2_U_PICKED) == 0, "its line 2: \"%s\"",
              line2(vp_help("Dismemberment")));
        vp_check_page("Gore, a picked untested entry under HIDE");
        CHECK(vp_press("Dismemberment", 1) == MD_VPP_PICK && strcmp(vp_val("Dismemberment"), "UNTESTED") == 0 &&
                  g_md_xitems[vp_row("Dismemberment")].greyed,
              "switched off under HIDE: UNTESTED");
        CHECK(md_vp_changes(g_tvp) == 2, "changes: the pick and Untested (%d)", md_vp_changes(g_tvp));
    }
}

static void test_vp_rules(void)
{
    char h[256];
    /* R2: Ultrawide against Field of view - the last pick wins, both ways */
    vp_load(2, true);
    g_tvp.bmask = MD_VPB_FOV;
    vp_open("Picture");
    int fov = 5;
    CHECK(vp_press("Ultrawide", 1, &fov) == MD_VPP_PICK && fov == MD_FOV_GAME && !(g_tvp.bmask & MD_VPB_FOV),
          "R2: 21:9 sets Field of view to 100 %% (fov %d)", fov);
    CHECK(strcmp(line2(vp_help("Ultrawide")), MD_VP_L2_FOV) == 0, "R2's line 2: \"%s\"", line2(vp_help("Ultrawide")));
    vp_check_page("R2");
    CHECK(md_vp_builtin_set(g_tvp, IT_FOV, MD_VPB_FOV) == 1 && !g_tvp.e[vp_ent("uw-219")].pick,
          "R2: Field of view 120 %% sets Ultrawide OFF");
    {
        md_state s = {};
        s.render_top = 0, s.npresets = 1, s.preset_names[0] = "AUTO", s.preset_names[1] = "CUSTOM";
        s.v[IT_FOV] = 5;
        s.vp_note_item = g_tvp.note_item, s.vp_note_help = g_tvp.note[g_tvp.note_set & 1];
        md_build_pages(s);
        const int r = md_row_of(2, IT_FOV);
        CHECK(r >= 0 && strcmp(line2(g_md_rows[2][r].help), "VI-Patch's Ultrawide goes OFF (the same game code).") == 0,
              "the Field of view row says so: \"%s\"", r >= 0 ? g_md_rows[2][r].help : "");
        if (r >= 0)
            check_help(g_md_rows[2][r].help, "Field of view's R2 note");
        build_main();
    }
    CHECK(md_vp_builtin_set(g_tvp, IT_FOV, 0) == 0 && g_tvp.note_item == -1, "Field of view 100 %%: no note");
    /* PCTAB P9: 100 % has no view code, as OFF had; every other pick has */
    CHECK(md_vp_bmask_of(0, MD_FOV_GAME, 0, false) == 0u && md_vp_bmask_of(0, 0, 0, false) == MD_VPB_FOV &&
              md_vp_bmask_of(0, 7, 0, false) == MD_VPB_FOV && md_vp_bmask_of(0, -1, 0, false) == 0u &&
              md_vp_bmask_of(0, 8, 0, false) == 0u,
          "Field of view's code: every pick but 100 %%");
    /* lensview (#17): The lens's own view not OFF brings the same code at launch (fov-100), at 100 % too */
    CHECK(md_vp_bmask_of(0, MD_FOV_GAME, 0, true) == MD_VPB_FOV && md_vp_bmask_of(0, 0, 0, true) == MD_VPB_FOV &&
              md_vp_bmask_of(1, MD_FOV_GAME, OVL_GAME, true) == (MD_VPB_WSTORY | MD_VPB_FOV | MD_VPB_FPS),
          "the lens's own view: the Field of view's code on");
    {
        int f = MD_FOV_GAME;
        vp_load(2, true);
        g_tvp.bmask = 0;
        vp_open("Picture");
        CHECK(vp_press("Ultrawide", 1, &f) == MD_VPP_PICK && f == MD_FOV_GAME && !g_tvp.fov_off,
              "R2: Ultrawide with Field of view at 100 %%: no change to it (fov %d)", f);
    }

    /* R9: No clothing with Story Mode Weather Fix on - refused, naming the built-in */
    vp_load(2, true);
    g_tvp.bmask = MD_VPB_WSTORY;
    vp_open("Character");
    CHECK(vp_press("No clothing", 1) == MD_VPP_DRAW && !g_tvp.e[vp_ent("noclothing")].pick, "R9: No clothing refused");
    CHECK(strcmp(vp_val("No clothing"), "OFF") == 0, "the pill stays");
    snprintf(h, sizeof(h), "%s", line2(vp_help("No clothing")));
    CHECK(strcmp(h, "No room: switch off Story Mode Weather Fix first.") == 0, "R9's line 2: \"%s\"", h);
    vp_check_page("R9 refused");
    /* R9 among picks: Freecam, then Gyro aim - the largest pick whose removal makes room */
    vp_load(2, true);
    vp_open("Camera");
    CHECK(vp_press("Free camera", 1) == MD_VPP_PICK, "Freecam fits alone");
    CHECK(vp_press("Gyro aim", 1) == MD_VPP_DRAW && !g_tvp.e[vp_ent("gyroaim")].pick, "Freecam + Gyro aim refused");
    CHECK(strcmp(line2(vp_help("Gyro aim")), "No room: switch off Free camera first.") == 0, "\"%s\"", line2(vp_help("Gyro aim")));
    /* a family refused names its member */
    vp_load(2, true);
    vp_open("Character");
    CHECK(vp_press("No clothing", 1) == MD_VPP_PICK && vp_press("Replace Lucia with", 1) == MD_VPP_DRAW, "No clothing + Mandy refused");
    CHECK(strcmp(line2(vp_help("Replace Lucia with")), "No room: switch off No clothing first.") == 0, "\"%s\"", line2(vp_help("Replace Lucia with")));
    CHECK(strcmp(vp_val("Replace Lucia with"), "OFF") == 0, "Replace Lucia with stays OFF");
    /* the hub's Code room with No clothing picked */
    md_vp_build(g_tvp, MD_VP);
    CHECK(strcmp(vp_help("Code room"),
                 "Your picks use 2.0 of 11.5 KB beside frame generation.\n1 change waits for the next launch.") == 0,
          "Code room: \"%s\"", vp_help("Code room"));
    /* Story Mode Weather Fix on with No clothing picked: caught on Game patches */
    CHECK(md_vp_builtin_set(g_tvp, IT_WSTORY, MD_VPB_WSTORY) == 1 && !g_tvp.e[vp_ent("noclothing")].pick, "Story fix: No clothing OFF");
    CHECK(strcmp(line2(g_tvp.note[g_tvp.note_set & 1]), "No room with VI-Patch's No clothing: it goes OFF.") == 0, "\"%s\"",
          g_tvp.note[g_tvp.note_set & 1]);
    check_help(g_tvp.note[g_tvp.note_set & 1], "Story fix's note");
    CHECK(g_tvp.note_item == IT_WSTORY, "the note on Story Mode Weather Fix's row");
    /* the room as the payload's check: section 3's table, as now (vp_room_test.c: 120 / 80 / 32) */
    {
        vp_load(2, true);
        static const char *const NINE[9] = {"noclothing", "char-mandy", "gyroaim", "freecam", "firstperson",
                                            "nobloom",    "uw-219",     "dism-25", "nocriminalprofile"};
        int at[9];
        for (int k = 0; k < 9; k++)
            at[k] = vp_ent(NINE[k]);
        int fit0 = 0, fitw = 0, fitall = 0;
        bool pick[MD_VP_MAX];
        for (int m = 0; m < 512; m++)
        {
            memset(pick, 0, sizeof(pick));
            for (int k = 0; k < 9; k++)
                pick[at[k]] = (m >> k) & 1;
            fit0 += md_vp_room(g_tvp, pick, 0) == -1;
            fitw += md_vp_room(g_tvp, pick, MD_VPB_WSTORY) == -1;
            if (!pick[at[6]]) /* Field of view on: no Ultrawide */
                fitall += md_vp_room(g_tvp, pick, MD_VPB_WSTORY | MD_VPB_FOV | MD_VPB_FPS) == -1;
        }
        CHECK(fit0 == 120 && fitw == 80 && fitall == 32, "room: %d / %d / %d of 512 / 512 / 256, want 120 / 80 / 32", fit0,
              fitw, fitall);
    }
    /* R7: a picked entry using the Series S words - the Game graphics page's first row */
    vp_load(2, true);
    vp_open("Camera");
    CHECK(md_vp_series_s(g_tvp) == nullptr, "R7: none picked");
    vp_press("Free camera", 1);
    CHECK(md_vp_series_s(g_tvp) && strcmp(md_vp_series_s(g_tvp), "Free camera") == 0, "R7: Freecam");
    CHECK(strcmp(line2(vp_help("Free camera")), MD_VP_L2_SS_NEXT) == 0, "R7's line 2: \"%s\"", line2(vp_help("Free camera")));
    g_tvp.e[vp_ent("freecam")].state = MD_VPS_APPLIED;
    md_vp_build(g_tvp, MD_VPG);
    CHECK(strcmp(line2(vp_help("Free camera")), MD_VP_L2_SS_ON) == 0, "R7 applied: \"%s\"", line2(vp_help("Free camera")));
    {
        md_gg g = normal();
        g.vp_s_label = md_vp_series_s(g_tvp);
        build(g);
        CHECK(strcmp(line2(g_md_rows[MD_GG][0].help), "Skipped while VI-Patch's Free camera is on.") == 0, "R7 on page 5: \"%s\"",
              g_md_rows[MD_GG][0].help);
        check_help(g_md_rows[MD_GG][0].help, "R7 on page 5");
        g.vp_s_label = "Gyro aim";
        build(g);
        check_help(g_md_rows[MD_GG][0].help, "R7 on page 5, Gyro aim");
    }
    /* no #pieces / #taken: the room is not known - no refusal, the hub says so */
    vp_list();
    {
        char *p = strstr(g_vp_text, "#pieces");
        if (p)
            p[1] = 'x'; /* "#xieces": not read */
    }
    md_vp_parse(g_tvp, g_vp_text);
    CHECK(!g_tvp.pieces_ok, "no #pieces: room not known");
    g_tvp.untested = true;
    md_vp_build(g_tvp, MD_VP);
    CHECK(strcmp(vp_val("Code room"), "UNKNOWN") == 0, "Code room UNKNOWN");
    vp_check_page("room not known");
}

/* VPVT 3.1 (notes-2 FABLE-VPVT-DESIGN-1219.md): a pick by entry or by family, as the game's Settings tab makes it
 * (md_vp_set_entry / md_vp_set_family, the press's own rules): owned and not greyed untested, R9, R2, the members
 * exclusive; nothing to do -> MD_VPP_NONE; the page is not built */
static void test_vp_set(void)
{
    int fov = 0;
    /* an entry: on, off, the same again, not owned, out of range */
    vp_load(2, true);
    const int fc = vp_ent("freecam"), gy = vp_ent("gyroaim"), cs = vp_ent("nocamerashake");
    CHECK(md_vp_set_entry(g_tvp, cs, true) == MD_VPP_PICK && g_tvp.e[cs].pick && g_tvp.refused == -1, "No camera shake on");
    CHECK(md_vp_set_entry(g_tvp, cs, true) == MD_VPP_NONE, "on again: nothing");
    CHECK(md_vp_set_entry(g_tvp, cs, false) == MD_VPP_PICK && !g_tvp.e[cs].pick, "off");
    CHECK(md_vp_set_entry(g_tvp, -1, true) == MD_VPP_NONE && md_vp_set_entry(g_tvp, g_tvp.n, true) == MD_VPP_NONE,
          "no such entry");
    {
        int b = -1;
        for (int i = 0; i < g_tvp.n && b < 0; i++)
            if (g_tvp.e[i].flags & MD_VPF_B)
                b = i;
        CHECK(b >= 0 && md_vp_set_entry(g_tvp, b, true) == MD_VPP_NONE && !g_tvp.e[b].pick, "a built-in entry: never picked");
    }
    /* R9: Freecam, then Gyro aim - refused, the reason named, the pick unchanged */
    CHECK(md_vp_set_entry(g_tvp, fc, true) == MD_VPP_PICK, "Freecam fits");
    CHECK(md_vp_set_entry(g_tvp, gy, true) == MD_VPP_DRAW && !g_tvp.e[gy].pick && g_tvp.refused == gy &&
              strcmp(g_tvp.refused_why, "No room: switch off Free camera first.") == 0,
          "R9: Gyro aim refused (\"%s\")", g_tvp.refused_why);
    /* untested HIDE: an untested entry not picked is greyed - no pick; a picked one can be switched off */
    vp_load(2, false);
    const int fp = vp_ent("firstperson");
    CHECK((g_tvp.e[fp].flags & MD_VPF_U) && md_vp_untested_grey(g_tvp, g_tvp.e[fp]), "First person: untested, greyed");
    CHECK(md_vp_set_entry(g_tvp, fp, true) == MD_VPP_NONE && !g_tvp.e[fp].pick, "a greyed untested entry: no pick");
    {
        static const char *const ON[] = {"vp-firstperson", nullptr};
        vp_load(2, false, ON);
        CHECK(g_tvp.e[fp].pick && md_vp_set_entry(g_tvp, fp, false) == MD_VPP_PICK && !g_tvp.e[fp].pick,
              "a picked untested entry under HIDE: switched off");
        CHECK(md_vp_set_entry(g_tvp, fp, true) == MD_VPP_NONE, "... and not back on");
    }
    /* a family: a member, another (the first cleared), none; not a member; a greyed member */
    vp_load(2, true);
    const int d25 = vp_ent("dism-25"), d50 = vp_ent("dism-50"), d100 = vp_ent("dism-100");
    CHECK(md_vp_set_family(g_tvp, VP_FAM_DISM, d50, &fov) == MD_VPP_PICK && g_tvp.e[d50].pick && !g_tvp.e[d25].pick,
          "Dismemberment 50 %%");
    CHECK(md_vp_set_family(g_tvp, VP_FAM_DISM, d50, &fov) == MD_VPP_NONE, "50 %% again: nothing");
    CHECK(md_vp_set_family(g_tvp, VP_FAM_DISM, d100, &fov) == MD_VPP_PICK && g_tvp.e[d100].pick && !g_tvp.e[d50].pick,
          "-> 100 %%: one member");
    CHECK(md_vp_set_family(g_tvp, VP_FAM_DISM, cs, &fov) == MD_VPP_NONE && g_tvp.e[d100].pick, "not a member: nothing");
    CHECK(md_vp_set_family(g_tvp, VP_FAM_DISM, -1, &fov) == MD_VPP_PICK && !g_tvp.e[d25].pick && !g_tvp.e[d50].pick &&
              !g_tvp.e[d100].pick,
          "none: every member off");
    CHECK(md_vp_set_family(g_tvp, VP_FAM_DISM, -1, &fov) == MD_VPP_NONE, "none again: nothing");
    CHECK(md_vp_set_family(g_tvp, -1, -1, &fov) == MD_VPP_NONE && md_vp_set_family(g_tvp, VP_FAM_N, d25, &fov) == MD_VPP_NONE,
          "no such family");
    {
        int s = 0;
        md_vp_switches(g_tvp, [](const char *, bool, void *c) { ++*(int *)c; }, &s);
        CHECK(s == 0, "a family back where it was: nothing to write (%d)", s);
    }
    vp_load(2, false);
    CHECK(md_vp_untested_grey(g_tvp, g_tvp.e[d25]) && md_vp_set_family(g_tvp, VP_FAM_DISM, d25, &fov) == MD_VPP_NONE &&
              !g_tvp.e[d25].pick,
          "HIDE: a greyed member cannot be picked");
    /* R2: Ultrawide over Field of view 120 %; none gives Field of view back */
    vp_load(2, true);
    g_tvp.bmask = MD_VPB_FOV;
    fov = 5;
    const int uw = vp_ent("uw-219");
    CHECK(md_vp_set_family(g_tvp, VP_FAM_UW, uw, &fov) == MD_VPP_PICK && fov == MD_FOV_GAME &&
              !(g_tvp.bmask & MD_VPB_FOV) && g_tvp.fov_off && g_tvp.e[uw].pick,
          "R2: 21:9 sets Field of view to 100 %% (fov %d)", fov);
    CHECK(md_vp_set_family(g_tvp, VP_FAM_UW, -1, &fov) == MD_VPP_PICK && !g_tvp.fov_off && !g_tvp.e[uw].pick,
          "R2: Ultrawide none: the note gone");
    /* R9 on a family: No clothing picked, then Mandy */
    vp_load(2, true);
    CHECK(md_vp_set_entry(g_tvp, vp_ent("noclothing"), true) == MD_VPP_PICK, "No clothing fits");
    CHECK(md_vp_set_family(g_tvp, VP_FAM_CHAR, vp_ent("char-mandy"), &fov) == MD_VPP_DRAW &&
              g_tvp.refused == MD_VP_MAX + VP_FAM_CHAR && !g_tvp.e[vp_ent("char-mandy")].pick &&
              strcmp(g_tvp.refused_why, "No room: switch off No clothing first.") == 0,
          "R9: Mandy refused (\"%s\")", g_tvp.refused_why);
    /* the press goes through them: the same picks as before (test_vp_picks / test_vp_rules), here one more of each */
    vp_load(2, true);
    vp_open("Gore");
    CHECK(vp_press("Dismemberment", 1) == MD_VPP_PICK && g_tvp.e[d25].pick && strcmp(vp_val("Dismemberment"), "25%") == 0,
          "the press: Dismemberment -> 25%% (built)");
    CHECK(vp_press("Explosions dismember", 1) == MD_VPP_PICK && g_tvp.e[vp_ent("blastdism")].pick &&
              strcmp(vp_val("Explosions dismember"), "ON") == 0,
          "the press: an entry ON (built)");
}

/* VI-Patch step 2 (THIET-KE-VIPATCH-STEP2.md 4.5): the list's eighth number (the first stage) and #codemem. The room
 * follows the pieces of the last launch's mode (vp_room.h): OFF and TRIAL 120 / 80 / 32 (the needed pieces), PROVEN
 * every combination (no launch hook, no module loader in the padding); an older list (seven numbers, no #codemem) is
 * step 1's. In TRIAL the Code room row's help says more room comes after one good launch. */
static void vp_room_counts(int *f0, int *fw, int *fall)
{
    static const char *const NINE[9] = {"noclothing", "char-mandy", "gyroaim", "freecam", "firstperson",
                                        "nobloom",    "uw-219",     "dism-25", "nocriminalprofile"};
    int at[9];
    for (int k = 0; k < 9; k++)
        at[k] = vp_ent(NINE[k]);
    *f0 = *fw = *fall = 0;
    bool pick[MD_VP_MAX];
    for (int m = 0; m < 512; m++)
    {
        memset(pick, 0, sizeof(pick));
        for (int k = 0; k < 9; k++)
            pick[at[k]] = (m >> k) & 1;
        *f0 += md_vp_room(g_tvp, pick, 0) == -1;
        *fw += md_vp_room(g_tvp, pick, MD_VPB_WSTORY) == -1;
        if (!pick[at[6]]) /* Field of view on: no Ultrawide */
            *fall += md_vp_room(g_tvp, pick, MD_VPB_WSTORY | MD_VPB_FOV | MD_VPB_FPS) == -1;
    }
}
static void test_vp_codemem(void)
{
    static const struct
    {
        const char *head, *what;
        bool ok;
        int mode, f0, fw, fall;
        const char *why;
    } L[] = {
        {VP_HEAD_OFF, "OFF", true, VP_CM_OFF, 120, 80, 32, ""},
        {"#pieces\t3877\t2068\t53\t303\t36\t181\t51\n", "an older list (step 1)", true, VP_CM_OFF, 120, 80, 32, ""},
        {"#pieces\t3877\t2068\t53\t303\t36\t181\t51\t768\n#codemem\ttrial\t-\n", "TRIAL", true, VP_CM_TRIAL, 120, 80, 32,
         ""},
        {"#pieces\t0\t0\t53\t303\t36\t181\t51\t768\n#codemem\tproven\t-\n", "PROVEN", true, VP_CM_PROVEN, 512, 512, 256,
         ""},
        {"#pieces\t3877\t2068\t53\t303\t36\t181\t51\t0\n#codemem\toff\tno room for the first stage (768 bytes) in the "
         "code padding at this launch\n",
         "OFF, lowered", true, VP_CM_OFF, 120, 80, 32,
         "no room for the first stage (768 bytes) in the code padding at this launch"},
        /* not a mode's pieces: the room is not known */
        {"#pieces\t0\t2068\t53\t303\t36\t181\t51\t768\n#codemem\tproven\t-\n", "a module loader without a launch hook",
         false, VP_CM_PROVEN, 0, 0, 0, ""},
        {"#pieces\t0\t0\t53\t303\t36\t181\t51\t0\n#codemem\tproven\t-\n", "PROVEN without a first stage", false,
         VP_CM_PROVEN, 0, 0, 0, ""},
        {"#pieces\t3877\t2068\t0\t303\t36\t181\t51\t768\n#codemem\ttrial\t-\n", "no counters", false, VP_CM_TRIAL, 0, 0, 0,
         ""},
        {"#pieces\t3877\t2068\t53\t303\t36\t181\n", "six numbers", false, VP_CM_OFF, 0, 0, 0, ""},
    };
    for (size_t i = 0; i < sizeof(L) / sizeof(L[0]); i++)
    {
        g_vp_head = L[i].head;
        vp_load(2, true);
        CHECK(g_tvp.pieces_ok == L[i].ok && g_tvp.codemem == L[i].mode && strcmp(g_tvp.codemem_why, L[i].why) == 0,
              "%s: pieces %d mode %d why \"%s\"", L[i].what, g_tvp.pieces_ok, g_tvp.codemem, g_tvp.codemem_why);
        vp_check_page(L[i].what);
        const char *h = vp_help("Code room");
        if (!L[i].ok)
        {
            CHECK(strcmp(vp_val("Code room"), "UNKNOWN") == 0, "%s: Code room %s", L[i].what, vp_val("Code room"));
            continue;
        }
        int f0, fw, fall;
        vp_room_counts(&f0, &fw, &fall);
        CHECK(f0 == L[i].f0 && fw == L[i].fw && fall == L[i].fall, "%s: room %d / %d / %d, want %d / %d / %d", L[i].what,
              f0, fw, fall, L[i].f0, L[i].fw, L[i].fall);
        CHECK(strcmp(vp_val("Code room"), "FITS") == 0, "%s: Code room %s", L[i].what, vp_val("Code room"));
        if (L[i].mode == VP_CM_TRIAL)
            CHECK(line1_has(h, "0.0 of 11.5 KB used. More room after one good launch."), "%s: \"%s\"", L[i].what, h);
        else
            CHECK(line1_has(h, "Your picks use 0.0 of 11.5 KB beside frame generation.") &&
                      !strstr(h, "More room"),
                  "%s: \"%s\"", L[i].what, h);
        check_help(h, L[i].what);
        /* No clothing with the Story fix: no room in OFF and TRIAL (the module loader, R9 names the culprit), room in
         * PROVEN */
        bool pick[MD_VP_MAX] = {};
        pick[vp_ent("noclothing")] = true;
        const int r = md_vp_room(g_tvp, pick, MD_VPB_WSTORY);
        CHECK(L[i].mode == VP_CM_PROVEN ? r == -1 : r == VP_P_LOADER, "%s: No clothing + Story fix: %d", L[i].what, r);
    }
    /* TRIAL, the widest line 1 (11.5 KB used) and a R9 line 2: two lines within 848 px */
    check_help("11.5 of 11.5 KB used. More room after one good launch.\nNo room: switch off Play as MANDY first.",
               "Code room in TRIAL, widest");
    CHECK(strlen("11.5 of 11.5 KB used. More room after one good launch.") <= 54, "TRIAL's line 1 within 54 characters");
    /* TRIAL with No clothing picked and the Story fix on: Code room NO ROOM, R9's culprit */
    g_vp_head = "#pieces\t3877\t2068\t53\t303\t36\t181\t51\t768\n#codemem\ttrial\t-\n";
    {
        static const char *const ON[] = {"vp-noclothing", nullptr};
        vp_load(2, true, ON);
        g_tvp.bmask = MD_VPB_WSTORY;
        md_vp_build(g_tvp, MD_VP);
        const char *h = vp_help("Code room");
        CHECK(strcmp(vp_val("Code room"), "NO ROOM") == 0 && line1_has(h, "More room after one good launch.") &&
                  strstr(line2(h), "No room: switch off"),
              "TRIAL, No clothing + Story fix: %s \"%s\"", vp_val("Code room"), h);
        check_help(h, "TRIAL, No clothing + Story fix");
    }
    g_vp_head = VP_HEAD_OFF;
}

/* pages MD_VP / MD_VPG drawn, every row selected */
static void test_vp_render(void)
{
    vp_load(2, true);
    static const char *const HUBS[7] = {"", "Camera", "Gore", "World", "Picture", "Character", "Built in (11)"};
    for (int k = 0; k < 7; k++)
    {
        int page = MD_VP;
        if (k)
            vp_open(HUBS[k]), page = MD_VPG;
        else
            g_tvp.view = MD_VPV_HUB, md_vp_build(g_tvp, MD_VP);
        for (int s = 0; s < g_md_xcount; s++)
        {
            md_view v = {};
            v.page = page, v.sel = s, v.real_fps = 40;
            for (int i = 0; i < g_md_xcount; i++)
                v.vals[i] = g_md_vprow[i].val;
            md_render(g_cv, v);
        }
    }
    CHECK(true, "VI-Patch pages rendered");
}

/* the Trainer's pages (menu_tr.h; THIET-KE-TRAINER.md M4, round 2: THIET-KE-TRAINER2.md 3 and 5 M1): TRAINER's nine
 * rows and WORLD's five in every state, labels within 20 characters, every help two lines within 848 px, what greys
 * which row, the moves between the pages, what a press on a round 1 row asks for, and md_render of every row of every
 * Trainer page selected in every state */
static void tr_check_rows(const md_item *items, int n, const char *page, const char *where0, int wide_row = -1,
                          float wide_max = 330.f)
{
    char where[128];
    for (int r = 0; r < n; r++)
    {
        const md_item &it = items[r];
        snprintf(where, sizeof(where), "%s %s row %d", page, where0, r);
        CHECK(it.label && strlen(it.label) <= 20, "%s: label \"%s\" over 20 characters", where, it.label ? it.label : "(none)");
        const char *ic = it.icon ? it.icon : "";
        CHECK(*ic && md_glyph(MF_ICON, md_utf8(ic)), "%s: icon not in the icon face", where);
        check_help(it.help, where);
        CHECK(it.nvals >= 0 && it.nvals <= MD_MAX_VALS, "%s: %d values", where, it.nvals);
        for (int v = 0; v < it.nvals; v++)
        {
            CHECK(it.vals[v] && md_text_w(MF_PILL, it.vals[v], 2.f) < (r == wide_row ? wide_max : 330.f),
                  "%s: value %d too wide (%.0f px)", where, v, (double)md_text_w(MF_PILL, it.vals[v] ? it.vals[v] : "", 2.f));
            CHECK(it.vals[v] && all_glyphs(MF_PILL, it.vals[v]), "%s: value %d \"%s\" has a sign with no pill glyph", where, v,
                  it.vals[v] ? it.vals[v] : "");
        }
    }
}
/* PCTAB P1 (THIET-KE-PCTAB-1217.md F3): the pill face draws the signs the PC's value names use */
static void test_pill_signs(void)
{
    for (const char *s : {"-2/3 EV", "+4/3 EV", "WHITE 1/8", "F/0.95", "LENS FLARE, UDS STYLE", "THE LIGHT'S", "THE LIGHT\u2019S"})
        CHECK(all_glyphs(MF_PILL, s), "pill face draws \"%s\"", s);
}
/* PCTAB P2 (THIET-KE-PCTAB-1217.md 1.1, 1.4): the WindyFilm rows' pills are made from the PC's words (wf_words.h) in
 * capitals - each table as typed out here, in order (P2: as the menu had them, byte for byte); every sign has a glyph
 * and every pill is within the row's 329 px */
static const wfw_ev_list g_evl; /* O17: the EV words as the menu makes them (no static table in the payload) */
struct pill_want
{
    const char *const *got;
    int n;
    const char *what;
    const char *w[16]; /* nullptr ends (O17: Exposure (EV) has 13; MD_MAX_VALS 16) */
};
#define PILLS(t, what, ...) {t, WF_NW(t), what, {__VA_ARGS__}}
static const pill_want PILL_WANT[] = {
    PILLS(WF_STR_NAMES, "Film colour strength", "30 %", "50 %", "70 %", "85 %", "100 %"),
    PILLS(WF_CON_NAMES, "Film contrast", "0 %", "25 %", "50 %", "75 %", "100 %"),
    PILLS(WF_HDR_NAMES, "HDR contrast", "70 %", "80 %", "85 %", "90 %", "100 %"),
    PILLS(WF_EI_NAMES, "Film exposure", "-1 EV", "-2/3 EV", "-1/3 EV", "0", "+1/3 EV", "+2/3 EV", "+1 EV", "+4/3 EV",
          "+5/3 EV", "+2 EV"),
    PILLS(WFX_INPUT_NAMES, "Film colour input", "SRGB", "NEUTRAL"),
    PILLS(WF_HAL_NAMES, "Halation", "OFF", "WIDE", "TIGHT", "WRAP", "LAB"), /* LENSFX 7.3: the PC's five */
    PILLS(WFX_HSTR_NAMES, "Halation strength", "0.25", "0.5", "0.75", "1", "1.5", "2", "3"),
    PILLS(WF_BLOOM_NAMES, "Film bloom", "OFF", "LOW", "NORMAL", "STRONG", "LAB"),
    PILLS(WF_GAUGE_NAMES, "Film gauge", "8 MM", "16 MM", "35 MM", "65 MM"),
    PILLS(WF_GRAIN_NAMES, "Film grain", "OFF", "FINE", "NORMAL", "STRONG", "EVEN, FINE", "EVEN, NORMAL", "EVEN, STRONG",
          "LAB"), /* P3: the PC's comma */
    PILLS(WFX_MIST_NAMES, "Mist filter", "OFF", "WHITE 1/8", "WHITE 1/4", "WHITE 1/2", "WHITE 1", "BLACK 1/8", "BLACK 1/4",
          "BLACK 1/2", "BLACK 1"), /* P4: the PC's '/' */
    PILLS(WFD_STOP_NAMES, "Aperture", "AS THE LENS", "F/0.95", "F/1.4", "F/2", "F/2.8", "F/4", "F/5.6", "F/8", "F/11",
          "F/16"), /* P5: the PC's "f/" */
    PILLS(WL_SCOL_NAMES, "Streak colour", "BLUE", "THE LIGHT'S", "AMBER"), /* P6: was OWN */
    PILLS(WL_STREAK_NAMES, "Anamorphic streak", "OFF", "SHORT", "NORMAL", "LONG", "UDS FLARE"), /* P7: the pill's own */
    PILLS(WFL_ANA_NAMES, "Anamorphic", "OFF", "1.33X", "1.5X", "1.8X", "2X"),
    PILLS(WFL_AMT_NAMES, "Lens amount", "25 %", "50 %", "75 %", "100 %", "150 %", "200 %"),
    PILLS(WFD_DOF_NAMES, "Depth of field", "OFF", "CINEMATICS", "WHOLE GAME"), /* #21 D3: the pill's own CINEMATICS */
    PILLS(WFD_FOCUS_NAMES, "Focus", "AUTO", "THE CHARACTER", "1 M", "1.5 M", "2 M", "3 M", "5 M", "8 M", "12 M", "20 M",
          "50 M"),
    PILLS(WFD_SCALE_NAMES, "Amount of blur", "0.5", "1", "1.5", "2", "2.5", "3", "4", "6"),
    PILLS(WFD_BOOST_NAMES, "Bokeh boost", "OFF", "1", "2", "3", "4", "6"),
    PILLS(WFD_BOOSTAT_NAMES, "Boost threshold", "0.1", "0.3", "0.5", "1", "2"),
    PILLS(WL_SSTR_NAMES, "Streak strength", "0.25", "0.5", "1", "1.5", "2", "3"),
    PILLS(WFX_CA_NAMES, "Chromatic aberration", "OFF", "0.25", "0.5", "1", "2"),
    PILLS(WFX_VIG_NAMES, "Lens vignette", "OFF", "0.25", "0.30", "0.35", "0.45"),
    PILLS(WFX_NATVIG_NAMES, "Natural vignetting", "OFF", "0.5", "1"),
    PILLS(WFX_RADIAL_NAMES, "Radial blur", "OFF", "0.1", "0.25", "0.5"),
    PILLS(WFX_DISTORT_NAMES, "Barrel distortion", "OFF", "0.03", "0.06", "0.1"),
    PILLS(g_evl.s, "Exposure (EV)", "-2.0", "-1.5", "-1.0", "-0.75", "-0.5", "-0.25", "0.0", "+0.25", "+0.5", "+0.75",
          "+1.0", "+1.5", "+2.0"), /* O17: the PC's settings.rs, as they are */
};
#undef PILLS
static void test_pctab_pills(void)
{
    for (const pill_want &P : PILL_WANT)
    {
        int n = 0;
        while (n < 16 && P.w[n])
            n++;
        CHECK(P.n == n, "%s: %d pills, want %d", P.what, P.n, n);
        for (int k = 0; k < n && k < P.n; k++)
        {
            CHECK(!strcmp(P.got[k], P.w[k]), "%s pill %d: \"%s\", want \"%s\"", P.what, k, P.got[k], P.w[k]);
            CHECK(all_glyphs(MF_PILL, P.got[k]) && md_text_w(MF_PILL, P.got[k], 2.f) <= 329.f,
                  "%s pill %d \"%s\": %.0f px, every sign drawn", P.what, k, P.got[k],
                  (double)md_text_w(MF_PILL, P.got[k], 2.f));
        }
    }
    /* the words they come from: the pill is their capitals, letter for letter */
    CHECK(!strcmp(WFW_FOCUS[1], "The character") && WFD_FOCUS_NAMES[1] != WFW_FOCUS[1] && !strcmp(WFW_INPUT[0], "sRGB") &&
              !strcmp(WFX_INPUT_NAMES[0], "SRGB"),
          "pills are their own capitals, the words stay the PC's");
    /* P7: the streak's fifth value - the tab the PC's words, the pill UDS FLARE (the PC's in capitals would fit 540 px but
     * not beside the row's label, wf_check_page) */
    CHECK(!strcmp(WFW_STREAK[WL_STREAK_FLARE], "Lens flare, UDS style") &&
              !strcmp(WL_STREAK_NAMES[WL_STREAK_FLARE], "UDS FLARE") &&
              md_text_w(MF_PILL, "LENS FLARE, UDS STYLE", 2.f) <= WF_PILL_MAX,
          "streak: tab \"%s\", pill \"%s\"", WFW_STREAK[WL_STREAK_FLARE], WL_STREAK_NAMES[WL_STREAK_FLARE]);
    /* #21 D3: Depth of field's second value - the tab the PC's "Cinematics only", the pill CINEMATICS: the PC's in
     * capitals is over the pill's 329 px, and "Depth of field" would not stay whole beside it (wf_check_page) */
    CHECK(!strcmp(WFW_DOF[WFD_DOF_CINE], "Cinematics only") && !strcmp(WFD_DOF_NAMES[WFD_DOF_CINE], "CINEMATICS") &&
              md_text_w(MF_PILL, "CINEMATICS ONLY", 2.f) > 329.f && md_text_w(MF_PILL, "CINEMATICS", 2.f) <= 329.f,
          "depth of field: tab \"%s\", pill \"%s\" (\"CINEMATICS ONLY\" %.0f px)", WFW_DOF[WFD_DOF_CINE],
          WFD_DOF_NAMES[WFD_DOF_CINE], (double)md_text_w(MF_PILL, "CINEMATICS ONLY", 2.f));
}
static void test_trainer(void)
{
    static const char *const SLOT[TR_NSLOTS] = {"1  EMPTY", "2  -12345 -23456", "3  EMPTY", "4  99999 99999"};
    md_item *const O = g_tr_sub_items[MD_TRO - MD_TRP]; /* WORLD */
    int md_tr_items = -1;
    CHECK(md_page_items(MD_TR, &md_tr_items) == g_tr_items && md_tr_items == 0,
          "the Trainer page before it is built: no rows (%d), nothing drawn from empty items", md_tr_items);
    for (int p = MD_TRP; p <= MD_TRO; p++)
    {
        int n = -1;
        CHECK(md_page_items(p, &n) == g_tr_sub_items[p - MD_TRP] && n == 0, "page %d before it is built: no rows", p);
    }
    {
        md_view v = {};
        v.page = MD_TR, v.sel = 0, v.real_fps = 40, v.gen_fps = 80;
        md_render(g_cv, v);
    }
    tr_page_state s0 = {};
    s0.state = TR_ST_NOTSTORY, s0.why = TR_WHY_NOT_STORY;
    md_build_tr_page(s0);
    CHECK(md_page_items(MD_TR, &md_tr_items) == g_tr_items && md_tr_items == TR_NROWS && TR_NROWS == 10,
          "the Trainer page: md_page_items gives its %d rows", md_tr_items);
    {
        static const char *const L[10] = {"Player", "Weapons",    "Vehicle",   "World", "To map waypoint",
                                          "Go to place", "Slot", "Go to slot", "Save here", "State"};
        for (int r = 0; r < TR_NROWS; r++)
            CHECK(g_tr_items[r].label && !strcmp(g_tr_items[r].label, L[r]), "TRAINER row %d is %s (3.2)", r, L[r]);
        static const char *const LO[5] = {"Hour", "Freeze time", "Weather", "Clear weather", "Season"};
        int n = -1;
        CHECK(md_page_items(MD_TRO, &n) == O && n == TR_O_NROWS && TR_O_NROWS == 8 && TR_O_SLOWMO == 5,
              "WORLD: its %d rows, round 1's five first", n);
        for (int r = 0; r < 5; r++)
            CHECK(O[r].label && !strcmp(O[r].label, LO[r]), "WORLD row %d is %s (3.6)", r, LO[r]);
        for (int p = MD_TRP; p <= MD_TRV; p++) /* PLAYER, WEAPONS, VEHICLE: their rows come with T5..T7 */
            CHECK(md_page_items(p, &n) == g_tr_sub_items[p - MD_TRP] && n == TR_SUB_NROWS[p - MD_TRP], "page %d: %d rows",
                  p, n);
    }
    CHECK(TR_NROWS <= MD_MAX_ITEMS && TR_O_NROWS <= MD_MAX_ITEMS && TR_NWEATHER <= MD_MAX_VALS &&
              TR_NSEASON <= MD_MAX_VALS,
          "the Trainer's pages fit a page");
    for (int st = 0; st < 4; st++)
        for (int why = 0; why < TR_WHY_COUNT; why++)
            for (int b = 0; b < 3; b++)
                for (int k = 0; k < TR_NSLOTS; k++)
                {
                    tr_page_state s = {};
                    s.state = st, s.why = why, s.slot = k, s.clock = st == TR_ST_NOTSTORY ? "--.--" : "23.59";
                    s.bound = b == 0 ? TR_ALL_BOUND : b == 1 ? 0u : (TR_ALL_BOUND & ~TR_BIT(TR_N_START_PLAYER_TELEPORT));
                    s.wp_none = k == 2;
                    s.season_ok = k != 1;
                    for (int j = 0; j < TR_NSLOTS; j++)
                        s.slot_used[j] = SLOT[j][3] != 'E', s.slot_txt[j] = SLOT[j];
                    md_build_tr_page(s);
                    char where[96];
                    snprintf(where, sizeof(where), "state %d why %d bound %d slot %d", st, why, b, k);
                    tr_check_rows(g_tr_items, TR_NROWS, "TRAINER", where);
                    tr_check_rows(O, TR_O_NROWS, "WORLD", where);
                    const bool story = st == TR_ST_READY || st == TR_ST_CLOCK, tick = st == TR_ST_READY;
                    /* TRAINER rows 0..3: never greyed, no pill with nothing on (3.2) */
                    for (int r = TR_R_PLAYER; r <= TR_R_WORLD; r++)
                        CHECK(!g_tr_items[r].greyed && g_tr_items[r].nvals == 0 && !g_tr_items[r].info,
                              "state %d: page row %d never greyed, a chevron when nothing is on", st, r);
                    /* the five moved rows: their own help when open, the reason one page up when greyed (3.8 rule 1) */
                    CHECK(O[TR_O_HOUR].greyed == !story && O[TR_O_FREEZE].greyed == !story,
                          "state %d: Hour / Freeze greyed only outside story mode", st);
                    CHECK(story ? !strcmp(O[TR_O_HOUR].help, TR_H_HOUR) && !strcmp(O[TR_O_FREEZE].help, TR_H_FREEZE)
                                : !strncmp(O[TR_O_HOUR].help, TR_NEEDS_STORY "\n", strlen(TR_NEEDS_STORY) + 1) &&
                                      !strncmp(O[TR_O_FREEZE].help, TR_NEEDS_STORY "\n", strlen(TR_NEEDS_STORY) + 1),
                          "state %d: Hour / Freeze help as in round 1", st);
                    CHECK(O[TR_O_HOUR].nvals == 1 && !strcmp(O[TR_O_HOUR].vals[0], s.clock) && O[TR_O_FREEZE].nvals == 2 &&
                              !strcmp(O[TR_O_FREEZE].vals[1], "ON") && O[TR_O_WEATHER].nvals == TR_NWEATHER &&
                              O[TR_O_CLEAR].nvals == 0,
                          "state %d: the moved rows' values as in round 1", st);
                    for (int r = 0; r < TR_NWEATHER; r++)
                        CHECK(O[TR_O_WEATHER].vals[r] == TR_WEATHER_NAMES[r], "Weather value %d", r);
                    CHECK(!g_tr_items[TR_R_SLOT].greyed && g_tr_items[TR_R_STATE].greyed, "Slot never greyed, State always");
                    CHECK(tick || (O[TR_O_WEATHER].greyed && O[TR_O_CLEAR].greyed && O[TR_O_SEASON].greyed &&
                                   g_tr_items[TR_R_WAYPOINT].greyed && g_tr_items[TR_R_GOTO].greyed &&
                                   g_tr_items[TR_R_SAVE].greyed && g_tr_items[TR_R_PLACE].greyed),
                          "state %d: the tick's rows greyed without it", st);
                    /* Go to place (T13): the 16 places, greyed as Go to slot (the tick, START_PLAYER_TELEPORT's natives) */
                    CHECK(g_tr_items[TR_R_PLACE].nvals == TR_NPLACE && TR_NPLACE <= MD_MAX_VALS &&
                              !strcmp(g_tr_items[TR_R_PLACE].vals[0], "AIRPORT") &&
                              !strcmp(g_tr_items[TR_R_PLACE].vals[TR_NPLACE - 1], "SEAPLANE BASE") &&
                              g_tr_items[TR_R_PLACE].greyed == (!tick || b != 0),
                          "state %d bound %d: Go to place's values, greyed without the tick or the teleport", st, b);
                    if (tick && b != 0)
                        CHECK(!strncmp(g_tr_items[TR_R_PLACE].help, TR_NEEDS_ID "\n", strlen(TR_NEEDS_ID) + 1),
                              "Go to place without the teleport's natives: says so");
                    if (!tick)
                    {
                        static const int TICK_O[3] = {TR_O_WEATHER, TR_O_CLEAR, TR_O_SEASON};
                        static const int TICK_R[4] = {TR_R_WAYPOINT, TR_R_PLACE, TR_R_GOTO, TR_R_SAVE};
                        for (int r : TICK_O)
                            CHECK(!strncmp(O[r].help, TR_NEEDS_TICK_SUB "\n", strlen(TR_NEEDS_TICK_SUB) + 1),
                                  "state %d: WORLD row %d says the State row is on TRAINER", st, r);
                        for (int r : TICK_R)
                            CHECK(!strncmp(g_tr_items[r].help, TR_NEEDS_TICK "\n", strlen(TR_NEEDS_TICK) + 1),
                                  "state %d: TRAINER row %d keeps round 1's reason", st, r);
                    }
                    if (tick && b == 0)
                    {
                        CHECK(!O[TR_O_WEATHER].greyed && !O[TR_O_CLEAR].greyed && !g_tr_items[TR_R_SAVE].greyed &&
                                  !strcmp(O[TR_O_WEATHER].help, TR_H_WEATHER) && !strcmp(O[TR_O_CLEAR].help, TR_H_CLEAR),
                              "READY, all found: Weather, Clear, Save here open, their own help");
                        CHECK(g_tr_items[TR_R_WAYPOINT].greyed == s.wp_none, "READY: To map waypoint greyed when none");
                        CHECK(!g_tr_items[TR_R_PLACE].greyed && !strcmp(g_tr_items[TR_R_PLACE].help, TR_H_PLACE),
                              "READY, all found: Go to place open, its own help");
                        CHECK(g_tr_items[TR_R_GOTO].greyed == !s.slot_used[k], "READY: Go to slot greyed on an empty slot");
                    }
                    /* Season (V6): greyed without the tick, or without the setter's bytes or the player's natives */
                    CHECK(O[TR_O_SEASON].greyed == (!tick || !s.season_ok || b == 1) && O[TR_O_SEASON].nvals == TR_NSEASON &&
                              !strcmp(O[TR_O_SEASON].vals[TR_SEASON_STORM], "STORM"),
                          "state %d bound %d season_ok %d: the Season row", st, b, (int)s.season_ok);
                    /* the game holds the weather (READY only): the State row and the Season row say so */
                    if (tick && why == TR_WHY_WX_GAME && s.season_ok && b != 1)
                        CHECK(strstr(g_tr_items[TR_R_STATE].help, "mission holds the weather") &&
                                  strstr(O[TR_O_SEASON].help, "mission holds the weather") && !O[TR_O_SEASON].greyed,
                              "READY, the game holds the weather: State and Season say so, Season not greyed");
                    if (why != TR_WHY_WX_GAME)
                        CHECK(!strstr(O[TR_O_SEASON].help, "mission holds"), "why %d: Season does not speak of a mission",
                              why);
                    if (tick && b == 2)
                        CHECK(g_tr_items[TR_R_GOTO].greyed && g_tr_items[TR_R_WAYPOINT].greyed && !O[TR_O_WEATHER].greyed,
                              "READY without START_PLAYER_TELEPORT: the teleports greyed, Weather not");
                    CHECK(strcmp(g_tr_items[TR_R_STATE].vals[0], TR_STATE_NAMES[st]) == 0, "State shows %s",
                          TR_STATE_NAMES[st]);
                    if (why == 0 && b != 1)
                    {
                        for (int sel = 0; sel < TR_NROWS; sel++)
                        {
                            md_view v = {};
                            v.page = MD_TR, v.sel = sel, v.real_fps = 40, v.gen_fps = 80;
                            v.vals[TR_R_SLOT] = k;
                            md_render(g_cv, v);
                        }
                        for (int sel = 0; sel < TR_O_NROWS; sel++)
                        {
                            md_view v = {};
                            v.page = MD_TRO, v.sel = sel, v.real_fps = 40, v.gen_fps = 80;
                            v.vals[TR_O_WEATHER] = TR_NWEATHER - 1 - k, v.vals[TR_O_FREEZE] = k & 1;
                            v.vals[TR_O_SEASON] = k + 1;
                            md_render(g_cv, v);
                        }
                        for (int p = MD_TRP; p <= MD_TRV; p++) /* the empty pages draw (their rows come later) */
                        {
                            md_view v = {};
                            v.page = p, v.sel = 0, v.real_fps = 40, v.gen_fps = 80;
                            md_render(g_cv, v);
                        }
                    }
                }
    /* the "N ON" pills (3.2): a page's holds not at their off value; WORLD also counts Freeze time */
    {
        tr_page_state s = {};
        s.state = TR_ST_READY, s.why = TR_WHY_READY, s.bound = TR_ALL_BOUND, s.clock = "12.00";
        md_build_tr_page(s);
        for (int r = TR_R_PLAYER; r <= TR_R_WORLD; r++)
            CHECK(g_tr_items[r].nvals == 0, "nothing on: row %d has no pill", r);
        s.freeze = true;
        md_build_tr_page(s);
        CHECK(g_tr_items[TR_R_WORLD].nvals == 1 && !strcmp(g_tr_items[TR_R_WORLD].vals[0], "1 ON") &&
                  g_tr_items[TR_R_PLAYER].nvals == 0,
              "Freeze time ON: WORLD 1 ON");
        for (int h = 0; h < TR_H_COUNT; h++)
            s.hold[h] = 1;
        md_build_tr_page(s);
        int want[TR_NSUB] = {0, 0, 0, 1};
        for (int h = 0; h < TR_H_COUNT; h++)
            want[TR_HOLD_SUB[h]]++;
        CHECK(want[0] == 8 && want[1] == 1 && want[2] == 3 && want[3] == 4, "the holds' pages: 8 / 1 / 3 / 3 + Freeze");
        for (int k = 0; k < TR_NSUB; k++)
        {
            char t[8];
            snprintf(t, sizeof(t), "%d ON", want[k]);
            CHECK(g_tr_items[TR_R_PLAYER + k].nvals == 1 && !strcmp(g_tr_items[TR_R_PLAYER + k].vals[0], t) &&
                      !g_tr_items[TR_R_PLAYER + k].greyed,
                  "all on: page row %d shows %s", k, t);
            md_view v = {};
            v.page = MD_TR, v.sel = TR_R_PLAYER + k, v.real_fps = 40, v.gen_fps = 80;
            md_render(g_cv, v);
        }
        for (int h = 0; h < TR_H_COUNT; h++)
            CHECK(TR_HOLD_SUB[h] >= 0 && TR_HOLD_SUB[h] < TR_NSUB, "hold %d has a page", h);
    }
    /* the moves (3.1) */
    {
        tr_back bk = {0, 0};
        int tp = -9, tr = -9;
        /* Triangle from a normal page, then Circle: back to it */
        for (int p = 0; p < MD_PAGES; p++)
        {
            if (p == MD_TR || MD_TR_IS_SUB(p))
                continue;
            tp = tr = -9;
            CHECK(tr_nav(bk, p, 3, true, false, false, &tp, &tr) == 1 && tp == MD_TR && tr == 0,
                  "Triangle on page %d opens TRAINER at row 0", p);
            CHECK(tr_nav(bk, MD_TR, 5, false, true, false, &tp, &tr) == 1 && tp == p && tr == 3,
                  "Circle on TRAINER: back to page %d row 3", p);
            CHECK(tr_nav(bk, p, 3, false, true, false, &tp, &tr) == 0 && tr_nav(bk, p, 3, false, false, true, &tp, &tr) == 0,
                  "Circle / Cross on page %d: not a Trainer move", p);
        }
        /* Cross on rows 0..3 opens the pages; Circle there returns to the opener row; Triangle there changes nothing */
        bk = tr_back{4, 2};
        for (int r = 0; r < TR_NROWS; r++)
        {
            tp = tr = -9;
            const int n = tr_nav(bk, MD_TR, r, false, false, true, &tp, &tr);
            if (r <= TR_R_WORLD)
            {
                CHECK(n == 1 && tp == MD_TRP + r && tr == 0, "Cross on TRAINER row %d opens page %d at row 0", r, MD_TRP + r);
                const tr_back before = bk;
                CHECK(tr_nav(bk, tp, 1, true, false, false, &tp, &tr) == -1 && bk.page == before.page &&
                          bk.row == before.row,
                      "Triangle on page %d: nothing, the back page kept", MD_TRP + r);
                CHECK(tr_nav(bk, MD_TRP + r, 1, false, true, false, &tp, &tr) == 1 && tp == MD_TR && tr == r,
                      "Circle on page %d: TRAINER at row %d", MD_TRP + r, r);
            }
            else
                CHECK(n == 0, "Cross on TRAINER row %d: the row's own press", r);
        }
        CHECK(tr_nav(bk, MD_TR, 0, false, true, false, &tp, &tr) == 1 && tp == 4 && tr == 2,
              "after the pages, Circle on TRAINER still goes back to page 4 row 2");
        CHECK(tr_nav(bk, MD_TR, 0, true, false, false, &tp, &tr) == 0, "Triangle on TRAINER: nothing");
        bk = tr_back{MD_TRO, 1}; /* a bad back page (cannot be stored, but kept safe): to the main page */
        CHECK(tr_nav(bk, MD_TR, 0, false, true, false, &tp, &tr) == 1 && tp == 0 && tr == 0, "a sub-page as back -> 0");
        bk = tr_back{99, 1};
        CHECK(tr_nav(bk, MD_TR, 0, false, true, false, &tp, &tr) == 1 && tp == 0 && tr == 0, "an unknown back -> 0");
    }
    /* what a press on a round 1 row asks for: as round 1's pad did (menu_tr.inc) */
    {
        tr_page_state s = {};
        s.state = TR_ST_READY, s.why = TR_WHY_READY, s.bound = TR_ALL_BOUND, s.clock = "12.00", s.season_ok = true;
        for (int j = 0; j < TR_NSLOTS; j++)
            s.slot_used[j] = true, s.slot_txt[j] = SLOT[j];
        for (int pass = 0; pass < 2; pass++) /* READY, then NOT STORY (everything greyed) */
        {
            if (pass)
                s.state = TR_ST_NOTSTORY, s.why = TR_WHY_NOT_STORY;
            md_build_tr_page(s);
            const bool g = pass == 1;
            auto P = [&](int page, int row, int cur, int d, bool cross) {
                const md_item &it = page == MD_TR ? g_tr_items[row] : O[row];
                return tr_pad_decide(page, row, it, cur, d, cross);
            };
            tr_press p = P(MD_TRO, TR_O_HOUR, 0, 1, false);
            CHECK(g ? p.kind == TR_PK_NONE : (p.kind == TR_PK_HOUR && p.value == 1), "pass %d: Hour Right", pass);
            p = P(MD_TRO, TR_O_HOUR, 0, 0, true);
            CHECK(p.kind == TR_PK_NONE, "Hour: Cross does nothing");
            p = P(MD_TRO, TR_O_FREEZE, 1, 0, true);
            CHECK(g ? p.kind == TR_PK_NONE : (p.kind == TR_PK_FREEZE && p.value == 0), "pass %d: Freeze toggles", pass);
            p = P(MD_TRO, TR_O_WEATHER, 0, -1, false);
            CHECK(p.kind == TR_PK_PICK && p.id == TR_PICK_WEATHER && p.value == TR_NWEATHER - 1, "Weather picks, wraps");
            p = P(MD_TRO, TR_O_WEATHER, 2, 0, true);
            CHECK(g ? p.kind == TR_PK_NONE : (p.kind == TR_PK_REQ && p.id == TR_REQ_WEATHER), "pass %d: Weather Cross", pass);
            p = P(MD_TRO, TR_O_CLEAR, 0, 0, true);
            CHECK(g ? p.kind == TR_PK_NONE : (p.kind == TR_PK_REQ && p.id == TR_REQ_CLEAR), "pass %d: Clear", pass);
            p = P(MD_TRO, TR_O_SEASON, TR_NSEASON - 1, 1, false);
            CHECK(p.kind == TR_PK_PICK && p.id == TR_PICK_SEASON && p.value == 0, "Season picks, wraps");
            p = P(MD_TRO, TR_O_SEASON, 1, 0, true);
            CHECK(g ? p.kind == TR_PK_NONE : (p.kind == TR_PK_REQ && p.id == TR_REQ_SEASON), "pass %d: Season Cross", pass);
            p = P(MD_TRO, TR_O_SEASON, TR_SEASON_GAME, 0, true);
            CHECK(p.kind == TR_PK_REQ && p.id == TR_REQ_SEASON, "Season GAME: Cross stops our tries, greyed or not");
            p = P(MD_TR, TR_R_WAYPOINT, 0, 0, true);
            CHECK(g ? p.kind == TR_PK_NONE : (p.kind == TR_PK_REQ && p.id == TR_REQ_WP), "pass %d: To map waypoint", pass);
            p = P(MD_TR, TR_R_PLACE, 0, -1, false);
            CHECK(p.kind == TR_PK_PICK && p.id == TR_PICK_PLACE && p.value == TR_NPLACE - 1, "Go to place picks, wraps");
            p = P(MD_TR, TR_R_PLACE, TR_NPLACE - 1, 1, false);
            CHECK(p.kind == TR_PK_PICK && p.id == TR_PICK_PLACE && p.value == 0, "Go to place picks, wraps forward");
            p = P(MD_TR, TR_R_PLACE, 3, 0, true);
            CHECK(g ? p.kind == TR_PK_NONE : (p.kind == TR_PK_REQ && p.id == TR_REQ_PLACE), "pass %d: Go to place", pass);
            p = P(MD_TR, TR_R_SLOT, 0, -1, false);
            CHECK(p.kind == TR_PK_PICK && p.id == TR_PICK_SLOT && p.value == TR_NSLOTS - 1, "Slot picks, wraps");
            p = P(MD_TR, TR_R_GOTO, 0, 0, true);
            CHECK(g ? p.kind == TR_PK_NONE : (p.kind == TR_PK_REQ && p.id == TR_REQ_GOTO), "pass %d: Go to slot", pass);
            p = P(MD_TR, TR_R_SAVE, 0, 0, true);
            CHECK(g ? p.kind == TR_PK_NONE : (p.kind == TR_PK_REQ && p.id == TR_REQ_SAVE), "pass %d: Save here", pass);
            p = P(MD_TR, TR_R_STATE, 0, 0, true);
            CHECK(p.kind == TR_PK_REQ && p.id == TR_REQ_SWITCH, "State: Cross turns the switch, always");
            for (int r = TR_R_PLAYER; r <= TR_R_WORLD; r++)
                for (int d = -1; d <= 1; d++)
                    CHECK(P(MD_TR, r, 0, d, d == 0).kind == TR_PK_NONE, "page row %d: tr_nav takes Cross, Left / Right nothing",
                          r);
        }
    }
    /* the weather names fit their pill */
    for (int i = 0; i < TR_NWEATHER; i++)
        CHECK(md_text_w(MF_PILL, TR_WEATHER_NAMES[i], 2.f) < 330.f, "weather %s fits its pill", TR_WEATHER_NAMES[i]);
    /* the switch help texts name the files the README names */
    CHECK(strstr(g_tr_items[TR_R_SAVE].help, "/data/viceFx/ps5-fg-tr-slots.txt") || g_tr_items[TR_R_SAVE].greyed,
          "Save here names the slots file");
}

/* M2 (THIET-KE-TRAINER2.md 5): round 2's rows on the Trainer's pages - labels, values and helps as in section 3, grey
 * flags and helps in 3.8's order for every state and bound mask (all, none, each native missing in turn), the pad's
 * presses (3.7), md_render of every row selected */
struct tr_want_row
{
    int page, row;
    const char *label, *help;
    int nvals;
    const char *v0, *vlast;
};
static const tr_want_row TR_WANT_ROWS[] = {
    {MD_TRP, TR_P_GOD, "God mode",
     "The player takes no damage. Written twice a second.\nScripted deaths and mission fails still happen.", 2, "OFF", "ON"},
    {MD_TRP, TR_P_NOWANTED, "Never wanted", "Wanted level held at 0. Switch OFF for missions\nthat need the police.", 2,
     "OFF", "ON"},
    {MD_TRP, TR_P_WANTED, "Wanted level", "Left / Right pick, Cross sets it once.\nSome missions and the intro ignore it.",
     6, "0", "5"},
    {MD_TRP, TR_P_HEAL, "Heal", "Cross: health back to full.\nThere is no armour value to set in this game.", 0, nullptr,
     nullptr},
    {MD_TRP, TR_P_STAMINA, "Infinite stamina", "Stamina refilled twice a second.\n", 2, "OFF", "ON"},
    {MD_TRP, TR_P_RUN, "Run speed", "On-foot movement rate. +15% is the most\nthe game accepts.", 4, "GAME", "+15%"},
    {MD_TRP, TR_P_INVIS, "Invisible", "Hides the player model. Police and peds\nstill react to you.", 2, "OFF", "ON"},
    {MD_TRP, TR_P_JUMP, "Super jump", "Experimental: pushes a jump upward.\nUse with God mode: falls still hurt.", 2, "OFF",
     "ON"},
    {MD_TRP, TR_P_NORAGDOLL, "No ragdoll", "Bumps and falls do not knock you down.\nWritten every frame. Blasts can still do it.",
     2, "OFF", "ON"},
    {MD_TRP, TR_P_IGNORED, "Ignored by",
     "POLICE: cops ignore you. ALL: everyone does.\nWritten twice a second. Missions may still react.", 3, "OFF", "ALL"},
    {MD_TRW, TR_W_AMMO, "Infinite ammo", "The clip stays full: no reload, no ammo used.\nWritten twice a second.", 2, "OFF",
     "ON"},
    {MD_TRW, TR_W_REFILL, "Refill ammo", "Cross: every ammo type to its maximum.\nAmmo counts are kept by your save.", 0,
     nullptr, nullptr},
    {MD_TRW, TR_W_WSET, "Weapon set", "Replaces what you carry. Kept by your save.\nLeft / Right pick a set, Cross gives it.",
     3, "DEFAULT", "FIST & KNIFE"},
    {MD_TRV, TR_V_SPAWN, "Spawn", "Left / Right pick, Cross spawns it beside you.\nUses the game's own vehicle cheat: copy your save.",
     16, "BANSHEE", "DODO"},
    {MD_TRV, TR_V_REPAIR, "Repair", "Cross: fixes the vehicle you are in.\n", 0, nullptr, nullptr},
    {MD_TRV, TR_V_VEHGOD, "Vehicle god mode", "The vehicle you ride takes no damage.\nUndone when you leave it.", 2, "OFF",
     "ON"},
    {MD_TRV, TR_V_FLIP, "Flip upright", "Cross: puts the vehicle you are in on its wheels.\n", 0, nullptr, nullptr},
    {MD_TRV, TR_V_TOPSPEED, "Top speed",
     "The top speed of the vehicle you ride.\nSet when you get in, back to GAME when you leave.", 4, "GAME", "+100%"},
    {MD_TRV, TR_V_SEATBELT, "Seatbelt",
     "Experimental: not thrown off a bike or out\nof a car in a crash. Written twice a second.", 2, "OFF", "ON"},
    {MD_TRV, TR_V_WASH, "Wash", "Cross: cleans the vehicle you are in.\n", 0, nullptr, nullptr},
    {MD_TRO, TR_O_SLOWMO, "Slow motion", "Game speed. Written every frame while not OFF.\nFrame rate stays the same; the world slows.",
     5, "OFF", "10%"},
    {MD_TRO, TR_O_TRAFFIC, "Traffic", "Vehicles the game puts on the road. Changes over\nabout 20 s. HIGH costs frame rate.", 4,
     "GAME", "HIGH"},
    {MD_TRO, TR_O_PEDS, "Pedestrians", "People the game puts on the street. Changes over\nabout 20 s. HIGH costs frame rate.",
     4, "GAME", "HIGH"},
};
/* WORLD's Lighting row (tclight.inc, the lighting handoff of 12-16 part B): only with the lighting table, never greyed by
 * the trainer's rules, its help by the store's state, greyed when nothing can be written, TRAINER's World pill counts it
 * at NH9IG, and md_render with it selected. Left / Right / Cross toggle it in a build without WINDYLIGHTING; in an F4
 * build it shows the switch only and its help sends to WINDYLIGHTING (Square) (owner 12-18, menu_tr.h TR_LIGHT_RO) */
static void test_tr_light(void)
{
    md_item *const O = g_tr_sub_items[MD_TRO - MD_TRP];
    tr_page_state s = {};
    s.state = TR_ST_READY, s.why = TR_WHY_READY, s.bound = TR_ALL_BOUND, s.season_ok = true, s.spawn_ok = true;
    s.clock = "12.00";
    md_build_tr_page(s);
    int n = -1;
    CHECK(md_page_items(MD_TRO, &n) == O && n == TR_O_NROWS, "no lighting table: WORLD keeps its %d rows (%d)",
          TR_O_NROWS, n);
    CHECK(TR_O_LIGHT == 8 && TR_O_LIGHT + 1 <= MD_MAX_ITEMS, "Lighting is WORLD's ninth row, within a page");
    tr_press p0 = tr_pad_decide(MD_TRO, TR_O_LIGHT, O[TR_O_LIGHT], 0, 1, true);
    CHECK(p0.kind == TR_PK_NONE, "no lighting table: a press on row 9 does nothing");
    CHECK(TR_LIGHT_RO == (G6_FSR4_F4 ? 1 : 0), "WORLD's Lighting shows the switch only in an F4 build (%d)", TR_LIGHT_RO);
    static const char *const HELP[TC_RS_COUNT] = {TR_H_LIGHT_TR, TR_H_LIGHT_TR, TR_H_LIGHT_WAIT_TR, TR_H_LIGHT_BLOCKED,
                                                  TR_H_LIGHT_OFF, TR_H_LIGHT_LOOK};
    CHECK(TR_LIGHT_RO || (!strcmp(TR_H_LIGHT_TR, TR_H_LIGHT) && !strcmp(TR_H_LIGHT_WAIT_TR, TR_H_LIGHT_WAIT)),
          "no WINDYLIGHTING: WORLD's Lighting helps as before");
    int ro_presses = 0; /* presses that did nothing on a row that is not greyed (F4: all of them) */
    char where[96];
    for (int st = 0; st < 4; st++)
        for (int rs = 0; rs < TC_RS_COUNT; rs++)
            for (int val = 0; val < 2; val++)
            {
                snprintf(where, sizeof(where), "state %d, lighting state %d, %s", st, rs, val ? "WINDY NATURAL" : "GAME");
                s.state = st, s.light_shown = 1, s.light_val = val, s.light_rs = rs;
                md_build_tr_page(s);
                CHECK(md_page_items(MD_TRO, &n) == O && n == TR_O_NROWS + 1, "%s: WORLD has %d rows", where, n);
                const md_item &it = O[TR_O_LIGHT];
                const bool grey = rs == TC_RS_BLOCKED || rs == TC_RS_OFF || rs == TC_RS_HELD;
                const int on = val && rs != TC_RS_HELD ? 1 : 0; /* WMENU3: held by a Look, not counted */
                CHECK(it.label && !strcmp(it.label, "Lighting") && it.nvals == 2 && !strcmp(it.vals[0], "GAME") &&
                          !strcmp(it.vals[1], "WINDY NATURAL 1.0") && it.vals[2] && !strcmp(it.vals[2], "LOOK ON"),
                      "%s: the row", where);
                CHECK(it.help == HELP[rs] && it.greyed == grey, "%s: help / greyed", where);
                CHECK(grey || !TR_LIGHT_RO || strstr(it.help, "WINDYLIGHTING (Square)"),
                      "%s: F4, its help sends to WINDYLIGHTING (Square)", where);
                tr_check_rows(O, n, "WORLD", where, TR_O_LIGHT, TR_LIGHT_PILL_MAX);
                CHECK(tr_page_on(s, 3) == on && g_tr_items[TR_R_WORLD].nvals == on,
                      "%s: TRAINER's World pill counts it", where);
                for (int d = -1; d <= 1; d++)
                    for (int c = 0; c < 2; c++)
                    {
                        const tr_press p = tr_pad_decide(MD_TRO, TR_O_LIGHT, it, val, d, c != 0);
                        const bool moves = (d || c) && !grey && !TR_LIGHT_RO;
                        CHECK(moves ? (p.kind == TR_PK_LIGHT && p.value == (val ? 0 : 1)) : p.kind == TR_PK_NONE,
                              "%s: d %d cross %d -> kind %d value %d", where, d, c, p.kind, p.value);
                        ro_presses += (d || c) && !grey && p.kind == TR_PK_NONE ? 1 : 0;
                    }
                md_view v = {};
                v.page = MD_TRO, v.sel = TR_O_LIGHT, v.real_fps = 40, v.gen_fps = 80;
                v.vals[TR_O_LIGHT] = rs == TC_RS_HELD ? 2 : val; /* tc_row_view: LOOK ON shown only */
                md_render(g_cv, v);
            }
    /* the wide pill leaves LIGHTING its room (as WINDYFILM's Film row, md_render's geometry) */
    CHECK(md_text_w(MF_ROW, "LIGHTING", 0.f) + TR_LIGHT_PILL_MAX + 82.f + 20.f <= (MD_W - MD_L + 6) - (MD_L + 82),
          "the Lighting pill leaves LIGHTING its room (%.0f + %.0f + 102 > %d)", (double)md_text_w(MF_ROW, "LIGHTING", 0.f),
          (double)TR_LIGHT_PILL_MAX, (MD_W - MD_L + 6) - (MD_L + 82));
    printf("Lighting: %s %.0f px of %.0f\n", TR_LIGHT_NAME, (double)md_text_w(MF_PILL, TR_LIGHT_NAME, 2.f),
           (double)TR_LIGHT_PILL_MAX);
    /* 4 states x 3 row states not greyed (TC_RS 0, 1, WAIT) x 2 values x 5 presses (Left, Right, Cross, Left / Right
     * with Cross) */
    CHECK(ro_presses == (TR_LIGHT_RO ? 4 * 3 * 2 * 5 : 0), "WORLD's Lighting: %d presses on it did nothing", ro_presses);
    printf("WORLD's Lighting: %s (%d presses did nothing)\n", TR_LIGHT_RO ? "shown only" : "switches", ro_presses);
    s.light_shown = 0;
    md_build_tr_page(s);
    CHECK(md_page_items(MD_TRO, &n) == O && n == TR_O_NROWS, "the row gone again: %d rows", n);
}
/* WindyFilm step 4: the WINDYFILM page (wf_menu.h) - its rows in every state, the presses, Square / Circle, the films'
 * pills and helps at their widest (WF_LUTS=<the pack's luts folder>: the owner's films.json too), md_render */
static void wf_fill(wf_page &g, int n, const char *name)
{
    g = wf_page{0, {}, -1, false, WF_STR_DEF, WF_CON_DEF, WF_HDR_DEF, 0, 0, 0, "", ""};
    for (int i = 0; i < n; i++)
    {
        g.e[i].id = i + 1;
        snprintf(g.e[i].name, sizeof(g.e[i].name), "%s", name);
        snprintf(g.e[i].file, sizeof(g.e[i].file), "%02d-X.f33", i + 1);
        g.e[i].mono = i + 1 >= 39 && i + 1 <= 49;
    }
    g.n = n;
    g.pick = wf_default_pick(g); /* as wf_set leaves it: OFF, the film ON goes to kept */
}
/* the WindyFilm pages' rows by id, in order, as THIET-KE-WMENU2.md 2 has them today (the lighting switch only with its
 * table) - kept apart from wf_menu.h's WF_PAGE_IDS, so a change there shows here. The PC's Simple page as WINDYLIGHTING
 * (Film first: the self-test plans press it; Lighting last), its Advanced page as ADVANCED · FILM and ADVANCED · LENS;
 * its Extra effects as ADVANCED · EXTRA (LENSFX, THIET-KE-LENSFX-1217.md 8.1) */
static const int WF_WANT[WF_NPG][MD_MAX_ITEMS + 1] = {
    {WF_R_FILM, WF_R_HAL, WF_R_GRAIN, WF_R_LENS, WF_R_ANA, WF_R_STREAK, WF_R_DOF, WF_R_DSCALE, WF_R_LOOK, WF_R_LIGHT, -1},
    {WF_R_STR, WF_R_CON, WF_R_HDR, WF_R_EI, WF_R_INPUT, WF_R_HALSTR, WF_R_BLOOM, WF_R_MIST, WF_R_GRAINHL, WF_R_GAUGE, -1},
    {WF_R_LVIEW, WF_R_LENSALL, WF_R_AMT, WF_R_DSTOP, WF_R_DFOCUS, WF_R_DBOOST, WF_R_DBOOSTAT, WF_R_DQUAL, -1}, /* lensview #17 first; dofhalf last */
    {WF_R_SSTR, WF_R_SCOL, WF_R_XCA, WF_R_XSOFT, WF_R_XVIG, WF_R_XNATVIG, WF_R_XRADIAL, WF_R_XDISTORT, WF_R_EV, -1}, /* PCTAB
                                   * P14 (THIET-KE-PCTAB 2.4): the streak's two rows on ADVANCED · EXTRA, first, as the
                                   * PC's Extra effects; softlens: Lens softness after the aberration, as the PC; O17:
                                   * Exposure (EV) last */
    {WF_R_CGPRESET, WF_R_CGMODE, WF_R_CGAMT, WF_R_CGSMOOTH, WF_R_CGFRES, WF_R_CGMETAL, WF_R_CGREACH, -1}, /* car gloss:
                                   * ADVANCED · CARS (Car preset first, FABLE-CARPRESET) */
};
/* a row of WF_WANT is on its page: the lighting switch with its table, the lens's rows with WF_CAP_LENS, the depth of
 * field's (Step B, THIET-KE-DOF-B-1217.md 8) with WF_CAP_DOF, LENSFX's vignettes with WF_CAP_VIG, its other three with
 * WF_CAP_GEO */
static bool wf_want_shown(int id)
{
    const bool lens = id == WF_R_LENS || id == WF_R_LENSALL || id == WF_R_ANA || id == WF_R_AMT || id == WF_R_LVIEW;
    const bool dof = id == WF_R_DOF || id == WF_R_DSCALE || id == WF_R_DSTOP || id == WF_R_DFOCUS || id == WF_R_DBOOST ||
                     id == WF_R_DBOOSTAT || id == WF_R_DQUAL;
    const bool vig = id == WF_R_XVIG || id == WF_R_XNATVIG;
    const bool geo = id == WF_R_XCA || id == WF_R_XRADIAL || id == WF_R_XDISTORT;
    return (id != WF_R_LIGHT || g_wf_light_rs >= 0) && (!lens || (g_wf_caps & WF_CAP_LENS) != 0u) &&
           (!dof || (g_wf_caps & WF_CAP_DOF) != 0u) && (!vig || (g_wf_caps & WF_CAP_VIG) != 0u) &&
           (!geo || (g_wf_caps & WF_CAP_GEO) != 0u) && (id != WF_R_HALSTR || (g_wf_caps & WF_CAP_HALSTR) != 0u) &&
           (id != WF_R_INPUT || (g_wf_caps & WF_CAP_INPUT) != 0u) &&
           (id != WF_R_MIST || (g_wf_caps & WF_CAP_MIST) != 0u) && (id != WF_R_EV || (g_wf_caps & WF_CAP_EV) != 0u) &&
           (id != WF_R_XSOFT || (g_wf_caps & WF_CAP_SOFT) != 0u) &&
           (id != WF_R_GRAINHL || (g_wf_caps & WF_CAP_GRAINHL) != 0u) &&
           (id != WF_R_LOOK || G6_FSR4_F4) && /* WMENU3: the Look on WINDYLIGHTING in an FSR4 build */
           (!wfc_row(id) || (g_wf_caps & WF_CAP_CARS) != 0u); /* car gloss: with its cap */
}
/* the item of a row by its id, on whichever WindyFilm page has it (nullptr: on none) */
static const md_item *wf_it(int id, int *page = nullptr)
{
    for (int k = 0; k < WF_NPG; k++)
        for (int i = 0; i < g_wf_pg[k].n; i++)
            if (g_wf_pg[k].id[i] == id)
            {
                if (page)
                    *page = WF_PG_PAGE[k];
                return &g_wf_pg[k].it[i];
            }
    return nullptr;
}
static void wf_check_page(wf_page &g, const char *where0)
{
    char where[160];
    md_build_wf_page(g);
    for (int k = 0; k < WF_NPG; k++)
    {
        const int page = WF_PG_PAGE[k];
        int n = -1, want = 0;
        for (int i = 0; WF_WANT[k][i] >= 0; i++)
            want += wf_want_shown(WF_WANT[k][i]);
        const md_item *it = page >= 0 ? md_page_items(page, &n) : nullptr;
        if (page < 0)
        {
            CHECK(g_wf_pg[k].n == 0 && want == 0, "%s: page %d is no page but has %d rows", where0, k, g_wf_pg[k].n);
            continue;
        }
        CHECK(it == g_wf_pg[k].it && n == want && n <= MD_MAX_ITEMS, "%s: page %d: %d rows, want %d", where0, page, n, want);
        for (int i = 0, w = 0; i < n; i++, w++)
        {
            while (WF_WANT[k][w] >= 0 && !wf_want_shown(WF_WANT[k][w]))
                w++;
            CHECK(wf_row_id(page, i) == WF_WANT[k][w] && wf_row_of(page, WF_WANT[k][w]) == i,
                  "%s: page %d place %d: id %d, want %d", where0, page, i, wf_row_id(page, i), WF_WANT[k][w]);
        }
        CHECK(wf_row_id(page, n) == -1 && wf_row_id(page, -1) == -1, "%s: page %d: no id past its rows", where0, page);
        for (int r = 0; r < n; r++) /* tr_check_rows' rules, but the Film pill may be WF_PILL_MAX wide (its label is short) */
        {
            const int rid = wf_row_id(page, r);
            snprintf(where, sizeof(where), "WindyFilm %s page %d row %d (id %d)", where0, page, r, rid);
            CHECK(it[r].label && strlen(it[r].label) <= 20, "%s: label", where);
            const char *ic = it[r].icon ? it[r].icon : "";
            CHECK(*ic && md_glyph(MF_ICON, md_utf8(ic)), "%s: icon not in the icon face", where);
            check_help(it[r].help, where);
            for (int v = 0; v < it[r].nvals; v++)
                CHECK(it[r].vals[v] && md_text_w(MF_PILL, it[r].vals[v], 2.f) <=
                                           (rid == WF_R_FILM || rid == WF_R_LENS || rid == WF_R_LENSALL || rid == WF_R_LOOK ? WF_PILL_MAX
                                            : rid == WF_R_LIGHT                                       ? TR_LIGHT_PILL_MAX
                                                                                                      : 329.f),
                      "%s: value %d \"%s\" %.0f px wide", where, v, it[r].vals[v] ? it[r].vals[v] : "",
                      (double)md_text_w(MF_PILL, it[r].vals[v] ? it[r].vals[v] : "", 2.f));
            if (rid != WF_R_FILM && rid != WF_R_LENS && rid != WF_R_LENSALL && rid != WF_R_LOOK && rid != WF_R_LIGHT)
            { /* PCTAB P7 / P15: a fixed row's label whole beside its widest pill, selected or not (md_render: a selected
               * label that does not fit goes to the regular face, its pill down to the value + 82) */
                char caps[128];
                float tw = 0.f;
                for (int v = 0; v < it[r].nvals; v++)
                    tw = md_max(tw, md_text_w(MF_PILL, it[r].vals[v] ? it[r].vals[v] : "", 2.f));
                const float need = md_text_w(MF_ROW, md_caps(it[r].label, caps, sizeof(caps)), 0.f);
                /* the selected room is not asked beside the one UNAVAILABLE pill of a depth of field not made: Boost
                 * threshold is 6 px over it there since DOF-B (md_fit cuts it; not PCTAB's, left as it was) */
                const bool none = it[r].nvals == 1 && !strcmp(it[r].vals[0], WFD_PILL_NONE);
                const float room =
                    none ? label_room(it[r])
                         : fminf(label_room(it[r]), (MD_W - MD_L + 6) - 20.f - (MD_L + 82) - (float)(int)(tw + 82.f));
                CHECK(need <= room, "%s: label \"%s\" %.1f px, room %.1f beside a %.0f px pill", where, it[r].label,
                      (double)need, (double)room, (double)tw);
            }
            for (int v = 0; v < it[r].nvals; v++) /* PCTAB P1: every sign drawn (md_text skips one with no glyph) */
                CHECK(it[r].vals[v] && all_glyphs(MF_PILL, it[r].vals[v]), "%s: value %d \"%s\" has a sign with no pill glyph",
                      where, v, it[r].vals[v] ? it[r].vals[v] : "");
            if (rid == WF_R_LVIEW) /* lensview #17: never greyed */
                CHECK(!it[r].greyed, "%s: the lens's own view greyed", where);
            else if (wf_row_cap(rid) == WF_CAP_LENS) /* the lens's rows: by the lens file alone */
                CHECK(it[r].greyed == !wfl_ready(g) && (!it[r].greyed || it[r].help == WFL_H_NOFILE),
                      "%s: greyed %d with %d lenses, Step A %d", where, it[r].greyed, g.nl, g_wl_live_ok);
            else if (wfd_row(rid)) /* Step B (and dofhalf's DOF quality): by its own state alone (design 8); #21 D3:
                                                               * CINEMATICS (file 1) opens the other five as 2 does */
            {
                const bool grey = g_wd_live_ok == 0 || (rid != WF_R_DOF && g.dfile == 0) ||
                                  (rid == WF_R_DBOOSTAT && g.dboost == 0);
                CHECK(it[r].greyed == grey &&
                          (g_wd_live_ok == 0 ? it[r].nvals == 1 && !strcmp(it[r].vals[0], WFD_PILL_NONE)
                                             : it[r].nvals > 1),
                      "%s: greyed %d (want %d), %d values, made %d, file %d, boost %d", where, it[r].greyed, grey,
                      it[r].nvals, g_wd_live_ok, g.dfile, g.dboost);
            }
            else if (wfx_row(rid)) /* LENSFX: never greyed (any chain with FSR4's last pass) */
                CHECK(!it[r].greyed && it[r].nvals > 1, "%s: LENSFX's row greyed %d, %d values", where, it[r].greyed,
                      it[r].nvals);
            else if (wfc_row(rid)) /* car gloss: by the worker's flags alone, never by the films */
            {
                const bool kill = (g.cgflags & (int)(WFC_VF_KILL | WFC_VF_NOSTATE)) != 0;
                const bool grey = rid == WF_R_CGPRESET ? kill || wfc_pick(g) == CG_PICK_PARAMS
                                  : rid == WF_R_CGMODE ? kill
                                                       : (g.cgflags & (int)WFC_VF_PARAMS) != 0 || wfc_pick(g) == CG_PICK_INI;
                CHECK(it[r].greyed == grey && it[r].nvals > 1, "%s: car row greyed %d (want %d), flags %#x", where,
                      it[r].greyed, grey, g.cgflags);
            }
            else if (rid == WF_R_LOOK) /* WMENU3: by its own state (lk_look_item), never by the films */
                CHECK(it[r].greyed == (it[r].nvals == 1), "%s: the Look greyed only when UNAVAILABLE", where);
            else if (rid == WF_R_GRAINHL) /* grainhl: with no films, or the grain not Even (its own help) */
                CHECK(it[r].greyed == (g.n <= 0 || !wf_grain_even_on(g)) &&
                          it[r].help == (g.n <= 0 ? WF_H_NONE : wf_grain_even_on(g) ? WF_H_GRAINHL : WF_H_GRAINHL_NA),
                      "%s: Even grain in highlights greyed %d with %d films, grain %d", where, it[r].greyed, g.n, g.grain);
            else if (rid != WF_R_LIGHT) /* WMENU3 L3: a Look's hold greys Film too */
                CHECK(it[r].greyed == (g.n <= 0 || (rid == WF_R_FILM && g_wf_hold)) && (g.n > 0 || it[r].help == WF_H_NONE),
                      "%s: greyed %d with %d films, hold %d", where, it[r].greyed, g.n, g_wf_hold);
            CHECK(strcmp(it[r].label, "Stock") != 0 && strcmp(it[r].label, "Grain stock") != 0, "%s: no Stock row", where);
        }
        for (int sel = 0; sel < n; sel++)
        {
            md_view v = {};
            v.page = page, v.sel = sel, v.real_fps = 40, v.gen_fps = 80;
            for (int r = 0; r < n; r++)
                v.vals[r] = wf_row_id(page, r) == WF_R_LIGHT ? 1 : wf_row_val(g, wf_row_id(page, r));
            for (int r = 0; r < n; r++)
            {
                const md_item &I = it[r];
                CHECK(I.nvals <= 1 || (v.vals[r] >= 0 && v.vals[r] < I.nvals), "WindyFilm %s page %d sel %d: row %d's value %d of %d",
                      where0, page, sel, r, v.vals[r], I.nvals);
            }
            md_render(g_cv, v);
        }
    }
    /* the row's geometry (menu_draw.h md_render): selected, a label the bold face has no room for is drawn in the
     * regular one and the pill narrows to its value + 82 - "FILM" then still whole beside the widest pill */
    CHECK(md_text_w(MF_ROW, "FILM", 0.f) + WF_PILL_MAX + 82.f + 20.f <= (MD_W - MD_L + 6) - (MD_L + 82),
          "the widest Film pill leaves FILM its room (%.0f + %.0f + 102 > %d)", (double)md_text_w(MF_ROW, "FILM", 0.f),
          (double)WF_PILL_MAX, (MD_W - MD_L + 6) - (MD_L + 82));
    const md_item *F = wf_it(WF_R_FILM), *S = wf_it(WF_R_STR), *C = wf_it(WF_R_CON), *H = wf_it(WF_R_HDR),
                  *E = wf_it(WF_R_EI), *G = wf_it(WF_R_GRAIN), *U = wf_it(WF_R_GAUGE), *A = wf_it(WF_R_HAL),
                  *B = wf_it(WF_R_BLOOM), *K = wf_it(WF_R_STREAK), *KS = wf_it(WF_R_SSTR), *KC = wf_it(WF_R_SCOL);
    int fp = -1;
    CHECK(F && S && C && H && E && G && U && A && B && K && KS && KC && wf_it(WF_R_FILM, &fp) && fp == MD_WF &&
              wf_row_id(MD_WF, 0) == WF_R_FILM,
          "%s: every row on a page, Film first on WINDYLIGHTING", where0);
    if (!(F && S && C && H && E && G && U && A && B && K && KS && KC))
        return;
    CHECK(WF_NROWS == 9 && !strcmp(G->label, "Film grain") && G->nvals == 8 && !strcmp(G->vals[0], "OFF") &&
              !strcmp(G->vals[3], "STRONG") && !strcmp(G->vals[4], "EVEN, FINE") && !strcmp(G->vals[6], "EVEN, STRONG") &&
              !strcmp(G->vals[7], "LAB") && !strcmp(U->label, "Film gauge") && U->nvals == 4 &&
              !strcmp(U->vals[WF_GAUGE_DEF], "35 MM"),
          "%s: the grain rows (step 5a, 5d: Even x 3 and Lab; no Stock row since 12-16: the film's)", where0);
    CHECK(!strcmp(A->label, "Halation") && A->nvals == 5 && !strcmp(A->vals[0], "OFF") && !strcmp(A->vals[2], "TIGHT") &&
              !strcmp(A->vals[3], "WRAP") && !strcmp(A->vals[4], "LAB") && !strcmp(B->label, "Film bloom") && B->nvals == 5 &&
              !strcmp(B->vals[0], "OFF") && !strcmp(B->vals[3], "STRONG") && !strcmp(B->vals[4], "LAB"),
          "%s: the halation and bloom rows (step 5b; 5e: LAB last; LENSFX 7.3: WRAP 3, the PC's order)", where0);
    CHECK(!strcmp(F->label, "Film") && F->nvals == 1 &&
              (g_wf_hold && g.n > 0 ? !strcmp(F->vals[0], WF_FILM_HELD) : F->vals[0] == g.pill) &&
              !strcmp(S->label, "Film colour strength") && /* PCTAB P15: the PC's row names */
              S->nvals == 5 && !strcmp(S->vals[0], "30 %") && !strcmp(S->vals[3], "85 %") && !strcmp(S->vals[4], "100 %") &&
              !strcmp(C->label, "Film contrast") && C->nvals == 5 && !strcmp(H->label, "HDR contrast") && H->nvals == 5 &&
              !strcmp(H->vals[WF_HDR_DEF], "100 %") && !strcmp(H->vals[0], "70 %") && !strcmp(C->vals[WF_CON_DEF], "50 %") &&
              !strcmp(C->vals[0], "0 %") && !strcmp(E->label, "Film exposure") && E->nvals == 10 && !strcmp(E->vals[3], "0") &&
              !strcmp(E->vals[0], "-1 EV") && !strcmp(E->vals[9], "+2 EV"),
          "%s: the rows", where0);
    CHECK(!strcmp(K->label, "Anamorphic streak") && K->nvals == 5 && !strcmp(K->vals[0], "OFF") && !strcmp(K->vals[3], "LONG") &&
              !strcmp(K->vals[4], "UDS FLARE") && !strcmp(K->help, g.n <= 0 ? WF_H_NONE : g.streak == WL_STREAK_FLARE ? WL_H_FLARE : WL_H_STREAK) &&
              !strcmp(KS->label, "Streak strength") && KS->nvals == 6 && !strcmp(KS->vals[WL_SSTR_DEF], "1") && !strcmp(KS->vals[0], "0.25") &&
              !strcmp(KS->vals[3], "1.5") && !strcmp(KS->vals[5], "3") &&
              !strcmp(KC->label, "Streak colour") && KC->nvals == 3 && !strcmp(KC->vals[0], "BLUE") &&
              !strcmp(KC->vals[2], "AMBER"),
          "%s: the streak rows", where0);
}
/* the streak's rows (step 5c): presses, picks, publishing */
static void test_windylens(void)
{
    static wf_page g;
    wf_fill(g, 0, "");
    wf_check_page(g, "streak, no films.json");
    for (int r = WF_R_STREAK; r <= WF_R_SCOL; r++)
        for (int d = -1; d <= 1; d++)
            CHECK(!wf_press(g, r, d, true) && !wf_press(g, r, d, false) && g.streak == 0 && g.sstr == WL_SSTR_DEF &&
                      g.scol == 0,
                  "no films.json: streak row %d d %d moves nothing", r, d);
    wf_fill(g, 72, "Cine Natural");
    CHECK(g.streak == 0 && g.sstr == WL_SSTR_DEF && g.scol == 0, "streak defaults: OFF, 100 %%, blue");
    wf_check_page(g, "streak, 72 films");
    for (int row = WF_R_STREAK; row <= WF_R_SCOL; row++)
    {
        int &v = row == WF_R_STREAK ? g.streak : row == WF_R_SSTR ? g.sstr : g.scol;
        const int m = row == WF_R_STREAK ? WL_NSTREAK : row == WF_R_SSTR ? WL_NSSTR : WL_NSCOL;
        v = 0;
        CHECK(!wf_press(g, row, -1, false) && v == 0, "streak row %d: Left at the first: nothing", row);
        for (int k = 1; k < m; k++)
            CHECK(wf_press(g, row, 1, false) && v == k && wf_row_val(g, row) == k, "streak row %d: Right to %d", row, k);
        CHECK(!wf_press(g, row, 1, false) && v == m - 1, "streak row %d: Right at the last: nothing", row);
        CHECK(wf_press(g, row, 0, true) && v == 0 && wf_press(g, row, 0, true) && v == 1, "streak row %d: Cross round", row);
        char where[64];
        snprintf(where, sizeof(where), "streak row %d pressed", row);
        wf_check_page(g, where);
    }
    CHECK(!wf_press(g, WF_R_LIGHT, 1, false) && !wf_press(g, -1, 1, false) && !wf_press(g, WF_NIDS, 1, false),
          "no pick for the lighting switch or an id past them");
    wf_set_streak(g, 1, 9, 0);
    CHECK(g.sstr == WL_NSSTR - 1, "wf_set_streak: a strength past 3 is 3 (%d)", g.sstr);
    wf_set_streak(g, 7, -3, 9);
    CHECK(g.streak == 4 && g.sstr == 0 && g.scol == 2, "wf_set_streak clamps (%d %d %d)", g.streak, g.sstr, g.scol);
    wf_set_streak(g, WL_STREAK_FLARE, 3, 1); /* the flare: published as 4, its help on the page */
    wf_publish(g);
    CHECK(g_wf_live_streak == 4 && g_wf_live_sstr == 3, "wf_publish: the flare as 4");
    wf_check_page(g, "streak UDS FLARE");
    wf_set_streak(g, 2, 4, 1);
    const int s0 = g_wf_live_seq;
    wf_publish(g);
    CHECK(g_wf_live_seq == s0 + 1 && g_wf_live_streak == 2 && g_wf_live_sstr == 4 && g_wf_live_scol == 1,
          "wf_publish: streak NORMAL, 2, own colour");
    wf_set_streak(g, 0, WL_SSTR_DEF, 0);
    wf_publish(g);
    CHECK(g_wf_live_streak == 0 && g_wf_live_sstr == WL_SSTR_DEF && g_wf_live_scol == 0, "wf_publish: back to the defaults");
}
/* lens Step A's rows (C3, THIET-KE-WMENU2.md 6), made-up lens names only: the lists' parsers, the rows behind
 * WF_CAP_LENS, the steps, OFF / ON, the extra entry, the greying, the files' values */
static const char *const WFL_T_LIST = "\xef\xbb\xbf"
                                      "1\tAlpha 50 Prime\tAlpha 50mm long name\r\n"
                                      "2\tBeta Wide 24\tlong\n"
                                      "\n"
                                      "x\tBroken\n"
                                      "3 Gamma no tab\n"
                                      "0\tZero\n"
                                      "161\tTooBig\n"
                                      "-4\tNegative\n"
                                      "2\tA second two\n"
                                      "5\t\tno name\n"
                                      "7\tCatseye f/0.95 \xc3\xa9t\xc3\xa9\n"
                                      "9\tWwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwww\n"
                                      "12\tAlpha 50 Second\n"
                                      "15\tDelta Tele 135";
static const char *const WFL_T_SHORT = "Natural, Alpha\tAlpha 50\n"
                                       "Wide\tBeta\r\n"
                                       "Nothing\tZeta\n"
                                       "Again\tAlpha 50 S\n"
                                       "Twice\tAlpha\n"
                                       "\tBeta\n"
                                       "NoTab\n"
                                       "Empty start\t\n";
static void wfl_fill(wf_page &g, const char *list, const char *shrt)
{
    g.nl = list ? wfl_list_parse(list, strlen(list), g.l, WFL_MAX) : 0;
    g.ns = shrt && g.nl > 0 ? wfl_short_parse(shrt, strlen(shrt), g.l, g.nl, g.s, WFL_SHORT_MAX) : 0;
}
/* trioplan (notes-2/trioplan FABLE-TRIOPLAN-DESIGN.md 3.3): the extra lenses' lists after the owner's (xlist.tsv,
 * xshort.tsv), made-up names only */
static void test_wf_lens_extra(void)
{
    static wf_page g;
    static wfl_ent l0[WFL_MAX];
    static wfl_short s0[WFL_SHORT_MAX];
    static wfl_look k0[WFL_LOOKS_MAX];
    const uint32_t caps0 = g_wf_caps;
    const int live0 = g_wl_live_ok;
    /* no xlist.tsv / xshort.tsv (nothing read, or an empty file): the lists byte for byte as before */
    wf_fill(g, 72, "Cine Natural");
    wfl_fill(g, WFL_T_LIST, WFL_T_SHORT);
    memcpy(l0, g.l, sizeof l0), memcpy(s0, g.s, sizeof s0), memcpy(k0, g.lk, sizeof k0);
    CHECK(wfl_list_more("", 0, g.l, g.nl, WFL_MAX, WFL_X_BASE) == 6 && !memcmp(l0, g.l, sizeof l0) &&
              wfl_short_more("", 0, g.l, g.nl, g.s, g.ns, WFL_SHORT_MAX, WFL_X_BASE) == 3 && !memcmp(s0, g.s, sizeof s0) &&
              wfl_looks_more("", 0, g.lk, g.nlk, WFL_LOOKS_MAX, g.l, g.nl, WFL_X_BASE) == 0 && !memcmp(k0, g.lk, sizeof k0),
          "extra: no files, the lists byte for byte");
    /* xlist.tsv: after the owner's; a number under 145, one seen before, past 160 dropped; the tail zero */
    static const char *const XL = "145\tTrioplan Test 100\tlong\n"
                                  "7\tLow Number\n"
                                  "146\tSecond Extra\r\n"
                                  "145\tA second 145\n"
                                  "161\tTooBig\n"
                                  "160\tLast Extra\n";
    const int nl0 = g.nl;
    g.nl = wfl_list_more(XL, strlen(XL), g.l, g.nl, WFL_MAX, WFL_X_BASE);
    bool tail0 = true;
    for (int i = g.nl; i < WFL_MAX; i++)
        tail0 = tail0 && g.l[i].num == 0 && g.l[i].name[0] == 0;
    CHECK(g.nl == 9 && !memcmp(l0, g.l, sizeof(wfl_ent) * (size_t)nl0) && g.l[6].num == 145 &&
              !strcmp(g.l[6].name, "Trioplan Test 100") && g.l[7].num == 146 && g.l[8].num == 160 && tail0,
          "xlist.tsv: %d lenses, the extras 145 146 160 after the owner's six", g.nl);
    /* xshort.tsv: the look appended; a line naming one of the owner's lenses, a second look of 145 dropped */
    static const char *const XS = "Soap bubble\tTrioplan Test\n"
                                  "Steal\tAlpha 50\n"
                                  "Again\tTrioplan\n"
                                  "Last\tLast Extra\n";
    g.ns = wfl_short_more(XS, strlen(XS), g.l, g.nl, g.s, g.ns, WFL_SHORT_MAX, WFL_X_BASE);
    CHECK(g.ns == 5 && !memcmp(s0, g.s, sizeof(wfl_short) * 3) && g.s[3].at == 6 && !strcmp(g.s[3].look, "Soap bubble") &&
              g.s[4].at == 8 && g.s[5].at == 0 && g.s[5].look[0] == 0,
          "xshort.tsv: %d looks, Soap bubble -> 145 and Last -> 160 after the owner's three", g.ns);
    /* its looks: two columns none; a four-column one kept unless one of the owner's names starts so */
    static const char *const XK = "Soap bubble\tTrioplan Test\t0.5\t0.3\n"
                                  "Steal\tAlpha\t1\t0.5\n";
    CHECK(wfl_looks_more(XS, strlen(XS), g.lk, 0, WFL_LOOKS_MAX, g.l, g.nl, WFL_X_BASE) == 0, "xshort.tsv, two columns: no look");
    CHECK(wfl_looks_more(XK, strlen(XK), g.lk, 0, WFL_LOOKS_MAX, g.l, g.nl, WFL_X_BASE) == 1 &&
              !strcmp(g.lk[0].start, "Trioplan Test") && g.lk[1].start[0] == 0,
          "xshort.tsv's looks: one that could reach an owner's lens dropped");
    /* a number of the owner's list at 145 keeps it: the extra 145 dropped */
    {
        static wfl_ent l[WFL_MAX];
        static const char *const OWN = "1\tOne\n145\tOwners Own\n";
        const int n = wfl_list_parse(OWN, strlen(OWN), l, WFL_MAX);
        CHECK(wfl_list_more(XL, strlen(XL), l, n, WFL_MAX, WFL_X_BASE) == 4 && !strcmp(l[1].name, "Owners Own") &&
                  l[2].num == 146 && l[3].num == 160,
              "an owner's 145 stays his");
    }
    /* the cap held: an owner's 1..144 and 16 extras fill 160; a smaller cap cuts the extras */
    {
        static char big[200 * 16];
        static wfl_ent l[WFL_MAX];
        int o = 0, x = 0;
        static char xl[32 * 16];
        for (int i = 1; i <= 144; i++)
            o += snprintf(big + o, sizeof(big) - (size_t)o, "%d\tLens %d\n", i, i);
        for (int i = 145; i <= 161; i++)
            x += snprintf(xl + x, sizeof(xl) - (size_t)x, "%d\tExtra %d\n", i, i);
        const int n = wfl_list_parse(big, (size_t)o, l, WFL_MAX);
        CHECK(n == 144 && wfl_list_more(xl, (size_t)x, l, n, WFL_MAX, WFL_X_BASE) == WFL_MAX && l[WFL_MAX - 1].num == WFL_MAX,
              "the cap: 144 + 16 = 160");
        CHECK(wfl_list_more(xl, (size_t)x, l, 140, 150, WFL_X_BASE) == 150 && l[149].num == 154, "the cap: 150");
        CHECK(wfl_list_more(xl, (size_t)x, l, WFL_MAX, WFL_MAX, WFL_X_BASE) == WFL_MAX, "a full list: nothing added");
    }
    /* a pick of 145 sets no look row (xshort.tsv's two columns); it runs */
    g_wf_caps = WF_CAP_LENS | WF_CAP_GEO | WF_CAP_VIG;
    g_wl_live_ok = 1;
    g.nlk = wfl_looks_more(XS, strlen(XS), g.lk, 0, WFL_LOOKS_MAX, g.l, g.nl, WFL_X_BASE);
    wfl_set(g, 0, 100, 100);
    g.xca = 3, g.xvig = 2;
    wfl_set(g, 145, 100, 100);
    CHECK(wfl_live(g) == 145 && !wfl_looks_apply(g, 0) && g.xca == 3 && g.xvig == 2, "a pick of 145: no look row moved");
    wf_check_page(g, "lens, the extra 145");
    g_wf_caps = caps0;
    g_wl_live_ok = live0;
}
/* biotar (notes-2/biotar FABLE-BIOTAR-DESIGN.md 6): a second extra lens, 146, after 145; its five-column look line sets
 * aberration, vignette and softness at its pick, 145's two-column line none; made-up names only */
static void test_wf_lens_bio(void)
{
    static wf_page g;
    const uint32_t caps0 = g_wf_caps;
    const int live0 = g_wl_live_ok;
    wf_fill(g, 72, "Cine Natural");
    wfl_fill(g, WFL_T_LIST, WFL_T_SHORT);
    const int nl0 = g.nl, ns0 = g.ns;
    static const char *const XL = "145\tRound Test 100 f2.8 (made up)\tlong\n"
                                  "146\tSwirl Test 75 f1.5 (made up)\tlong, two\n";
    static const char *const XS = "Bubble\tRound Test 100 f2.8\n"
                                  "Swirl, Test 75\tSwirl Test 75 f1.5\t1\t0.45\t0.15\n";
    g.nl = wfl_list_more(XL, strlen(XL), g.l, g.nl, WFL_MAX, WFL_X_BASE);
    CHECK(g.nl == nl0 + 2 && g.l[nl0].num == 145 && g.l[nl0 + 1].num == 146 &&
              !strcmp(g.l[nl0 + 1].name, "Swirl Test 75 f1.5 (made up)"),
          "xlist.tsv, two lines: 146 after 145 (%d lenses)", g.nl);
    g.ns = wfl_short_more(XS, strlen(XS), g.l, g.nl, g.s, g.ns, WFL_SHORT_MAX, WFL_X_BASE);
    CHECK(g.ns == ns0 + 2 && g.s[ns0].at == nl0 && g.s[ns0 + 1].at == nl0 + 1 && !strcmp(g.s[ns0 + 1].look, "Swirl, Test 75"),
          "xshort.tsv: the five-column line names 146 in the short list (%d)", g.ns);
    g.nlk = wfl_looks_more(XS, strlen(XS), g.lk, 0, WFL_LOOKS_MAX, g.l, g.nl, WFL_X_BASE);
    CHECK(g.nlk == 1 && !strcmp(g.lk[0].start, "Swirl Test 75 f1.5") && g.lk[0].ca == 100 && g.lk[0].vig == 45 &&
              g.lk[0].soft == 15,
          "xshort.tsv's looks: 146's five columns a look, 145's two none (%d)", g.nlk);
    /* the picks: 145 moves no row, 146 sets its look; OFF and back to 145 change nothing */
    g_wf_caps = WF_CAP_LENS | WF_CAP_GEO | WF_CAP_VIG | WF_CAP_SOFT;
    g_wl_live_ok = 1;
    wfl_set(g, 0, 100, 100);
    g.xca = 1, g.xvig = 1, g.xsoft = 1;
    wfl_set(g, 145, 100, 100);
    CHECK(wfl_live(g) == 145 && !wfl_looks_apply(g, 0) && g.xca == 1 && g.xvig == 1 && g.xsoft == 1, "a pick of 145: no look");
    wfl_set(g, 146, 100, 100);
    CHECK(wfl_live(g) == 146 && wfl_looks_apply(g, 145) && WFX_CA_X100[g.xca] == 100 && WFX_VIG_X100[g.xvig] == 45 &&
              WFX_SOFT_X100[g.xsoft] == 15,
          "a pick of 146: aberration 1, vignette 0.45, softness 0.15 (%d %d %d)", g.xca, g.xvig, g.xsoft);
    wf_check_page(g, "lens, the extra 146");
    wfl_set(g, 145, 100, 100);
    CHECK(!wfl_looks_apply(g, 146) && WFX_VIG_X100[g.xvig] == 45, "back to 145: the rows kept");
    /* a vignette of 0.40 is a tie of the row's 0.35 and 0.45: the nearest keeps the first, 0.35 (the tool writes 0.45) */
    CHECK(WFX_VIG_X100[wf_nearest(WFX_VIG_X100, WFX_NVIG, 40)] == 35, "0.40 to the row: 0.35");
    /* the tool's two-column line for 146 (--bio-no-look): no look, the pick moves nothing */
    static const char *const X2 = "Bubble\tRound Test 100 f2.8\nSwirl, Test 75\tSwirl Test 75 f1.5\n";
    g.nlk = wfl_looks_more(X2, strlen(X2), g.lk, 0, WFL_LOOKS_MAX, g.l, g.nl, WFL_X_BASE);
    wfl_set(g, 0, 100, 100);
    g.xca = 1, g.xvig = 1, g.xsoft = 1;
    wfl_set(g, 146, 100, 100);
    CHECK(g.nlk == 0 && wfl_live(g) == 146 && !wfl_looks_apply(g, 0) && g.xca == 1 && g.xvig == 1 && g.xsoft == 1,
          "a two-column line for 146: no look");
    g_wf_caps = caps0;
    g_wl_live_ok = live0;
}
static void test_wf_lens(void)
{
    static wf_page g;
    /* list.tsv */
    wfl_fill(g, WFL_T_LIST, WFL_T_SHORT);
    static const int NUMS[6] = {1, 2, 7, 9, 12, 15};
    CHECK(g.nl == 6, "list.tsv: %d lenses (BOM, CRLF, blank, broken, 0, 161, -4, a second 2, no name skipped)", g.nl);
    for (int i = 0; i < 6 && i < g.nl; i++)
        CHECK(g.l[i].num == NUMS[i], "list.tsv lens %d: number %d", i, g.l[i].num);
    CHECK(!strcmp(g.l[0].name, "Alpha 50 Prime") && !strcmp(g.l[1].name, "Beta Wide 24") &&
              strlen(g.l[3].name) == WFL_NAME - 1u && !strcmp(g.l[5].name, "Delta Tele 135"),
          "list.tsv names: the second column, cut to 40, the last line with no newline");
    {
        static char big[200 * 16];
        int o = 0;
        for (int i = 1; i <= 200; i++)
            o += snprintf(big + o, sizeof(big) - (size_t)o, "%d\tLens %d\n", i, i);
        static wfl_ent b[WFL_MAX];
        CHECK(wfl_list_parse(big, (size_t)o, b, WFL_MAX) == WFL_MAX && b[WFL_MAX - 1].num == WFL_MAX,
              "list.tsv of 200 lines: the first 160");
        CHECK(wfl_list_parse(big, (size_t)o, b, 10) == 10, "list.tsv: no more than cap");
        CHECK(wfl_list_parse("", 0, b, WFL_MAX) == 0 && wfl_list_parse("\xef\xbb\xbf", 3, b, WFL_MAX) == 0,
              "list.tsv empty: none");
    }
    /* short.tsv */
    CHECK(g.ns == 3 && g.s[0].at == 0 && !strcmp(g.s[0].look, "Natural, Alpha") && g.s[1].at == 1 && g.s[2].at == 4 &&
              !strcmp(g.s[2].look, "Again"),
          "short.tsv: %d looks, the first lens whose name starts so; no match, a lens twice, empty fields dropped", g.ns);
    /* the rows are not there without WF_CAP_LENS, and nothing is published */
    wf_fill(g, 72, "Cine Natural");
    wfl_fill(g, WFL_T_LIST, WFL_T_SHORT);
    g_wf_caps = 0;
    wfl_set(g, 7, 150, 50);
    wf_check_page(g, "lens, caps 0");
    CHECK(wf_row_of(MD_WF, WF_R_LENS) < 0 && wf_row_of(MD_WF, WF_R_ANA) < 0 && wf_row_of(MD_WL, WF_R_LENSALL) < 0 &&
              wf_row_of(MD_WL, WF_R_AMT) < 0 && g_wf_pg[WF_PG_WL].n == 0 && wf_row_of(MD_WX, WF_R_SSTR) == 0 &&
              wf_row_of(MD_WX, WF_R_SCOL) == 1,
          "caps 0: no lens row, ADVANCED LENS empty, the streak's rows on ADVANCED EXTRA (P14)");
    CHECK(!wf_press(g, WF_R_LENS, 1, false) && !wf_press(g, WF_R_ANA, 1, false) && g.lnum == 7,
          "caps 0: a lens press does nothing");
    wf_publish(g);
    CHECK(g_wf_live_lens == 0, "caps 0: no lens published (%d)", g_wf_live_lens);
    /* with the lens: the places (THIET-KE-WMENU2.md 10) */
    g_wf_caps = WF_CAP_LENS;
    g_wl_live_ok = -1;
    wfl_set(g, 0, 100, 100);
    wf_check_page(g, "lens, no lens picked");
    CHECK(wf_row_of(MD_WF, WF_R_LENS) == 3 && wf_row_of(MD_WF, WF_R_ANA) == 4 && wf_row_of(MD_WF, WF_R_STREAK) == 5 &&
              wf_row_of(MD_WL, WF_R_LVIEW) == 0 && wf_row_of(MD_WL, WF_R_LENSALL) == 1 && wf_row_of(MD_WL, WF_R_AMT) == 2 &&
              wf_row_of(MD_WX, WF_R_SSTR) == 0,
          "WF_CAP_LENS: Lens 3, Anamorphic 4 on WINDYLIGHTING; the lens's own view 0, All lenses 1, Lens amount 2 on "
          "ADVANCED LENS");
    CHECK(!strcmp(g.lpill, "NONE, ROUND BOKEH") && !strcmp(g.apill, "OFF") && g.ana == 0 && g.amt == WFL_AMT_DEF &&
              md_pill_off(g.lpill) && md_pill_off(g.apill) && !md_pill_off("NATURAL ALPHA") &&
              strstr(g.lhelp, "None, round bokeh. Cross: the list"),
          "no lens: NONE, ROUND BOKEH (grey as OFF; P10), All lenses OFF, anamorphic OFF, 100 %%: \"%s\"", g.lhelp);
    /* Lens: the short list, round; from none its first, ON */
    CHECK(wf_press(g, WF_R_LENS, 1, false) && g.lon && g.lnum == 1 && wfl_live(g) == 1, "Lens Right from none: %d", g.lnum);
    wf_check_page(g, "lens 1");
    CHECK(!strcmp(g.lpill, "NATURAL ALPHA") && !strcmp(g.apill, "1 ALPHA 50 PRIME"), "lens 1: \"%s\" / \"%s\"", g.lpill, g.apill);
    /* PCTAB P10: the PC's one list - the looks (1, 2, 12), then every other lens in the list's order (7, 9, 15) */
    {
        static const int ORDER[6] = {1, 2, 12, 7, 9, 15};
        CHECK(wfl_simple_n(g) == 6, "Lens row: %d entries", wfl_simple_n(g));
        for (int i = 0; i < 6; i++)
            CHECK(wfl_simple_num(g, i) == ORDER[i] && wfl_simple_of(g, ORDER[i]) == i, "Lens entry %d: lens %d (%d)", i,
                  ORDER[i], wfl_simple_num(g, i));
        CHECK(wfl_simple_num(g, 6) == 0 && wfl_simple_num(g, -1) == 0 && wfl_simple_of(g, 99) == -1 &&
                  wfl_simple_of(g, 0) == -1 && wfl_simple_at(g, 6) == -1,
              "Lens entries: none past the ends");
        for (int i = 1; i < 6; i++)
            CHECK(wf_press(g, WF_R_LENS, 1, false) && g.lnum == ORDER[i], "Lens Right: %d (%d)", ORDER[i], g.lnum);
        wf_check_page(g, "lens 15 on the Lens row");
        CHECK(!strcmp(g.lpill, "DELTA TELE 135") && strstr(g.lhelp, "Delta Tele 135, 6 of 6.") &&
                  strstr(g.lhelp, "Lens 15: Delta Tele 135. Cross: none."),
              "a lens that is no look: its name, no number: \"%s\" / \"%s\"", g.lpill, g.lhelp);
        CHECK(wf_press(g, WF_R_LENS, 1, false) && g.lnum == 1 && wf_press(g, WF_R_LENS, -1, false) && g.lnum == 15 &&
                  wf_press(g, WF_R_LENS, -1, false) && g.lnum == 9 && wf_press(g, WF_R_LENS, -1, false) && g.lnum == 7 &&
                  wf_press(g, WF_R_LENS, -1, false) && g.lnum == 12,
              "Lens: round to 1, Left to 15, 9, 7, 12 (%d)", g.lnum);
        wf_check_page(g, "lens 12, a look");
        CHECK(!strcmp(g.lpill, "AGAIN") && strstr(g.lhelp, "Again, 3 of 6."), "a look: its look: \"%s\"", g.lpill);
    }
    /* Cross OFF / ON keeps the lens; the file's sign */
    CHECK(wf_press(g, WF_R_LENS, 0, true) && !g.lon && g.lnum == 12 && wfl_file_id(g) == -12 && wfl_live(g) == 0,
          "Cross: OFF, 12 kept");
    wf_check_page(g, "lens 12 OFF");
    CHECK(!strcmp(g.lpill, "NONE, ROUND BOKEH") && strstr(g.lhelp, "None, round bokeh. Cross: back to Again.") &&
              strstr(g.ahelp, "back to 12"),
          "none: \"%s\"", g.lhelp);
    CHECK(wf_press(g, WF_R_LENSALL, 0, true) && g.lon && g.lnum == 12 && wfl_file_id(g) == 12, "Cross on All lenses: ON 12");
    /* All lenses: every lens, round, "<number> NAME"; the Lens row shows the same lens by its name alone (P10) */
    CHECK(wf_press(g, WF_R_LENSALL, 1, false) && g.lnum == 15 && wfl_simple_n(g) == 6,
          "All lenses Right: 15 (%d), the Lens row still %d entries", g.lnum, wfl_simple_n(g));
    wf_check_page(g, "lens 15 from All lenses");
    CHECK(!strcmp(g.lpill, "DELTA TELE 135") && !strcmp(g.apill, "15 DELTA TELE 135"), "Lens \"%s\", All lenses \"%s\"",
          g.lpill, g.apill);
    CHECK(wf_press(g, WF_R_LENS, 1, false) && g.lnum == 1, "Lens Right from the last: the first (%d)", g.lnum);
    CHECK(wf_press(g, WF_R_LENS, -1, false) && g.lnum == 15 && wf_press(g, WF_R_LENS, -1, false) && g.lnum == 9 &&
              wf_press(g, WF_R_LENS, -1, false) && g.lnum == 7 && wf_press(g, WF_R_LENS, -1, false) && g.lnum == 12,
          "Lens Left: 15, 9, 7, then the last look, 12 (%d)", g.lnum);
    CHECK(wf_press(g, WF_R_LENSALL, 1, false) && g.lnum == 15 && wf_press(g, WF_R_LENSALL, 1, false) && g.lnum == 1 &&
              wf_press(g, WF_R_LENSALL, -1, false) && g.lnum == 15,
          "All lenses round: 15 -> 1 -> 15");
    for (int k = 0; k < 6; k++)
        wf_press(g, WF_R_LENSALL, 1, false);
    CHECK(g.lnum == 15, "All lenses: six Rights back to 15");
    for (int k = 0; k < 6; k++) /* every lens's pills and helps */
    {
        wf_press(g, WF_R_LENSALL, 1, false);
        char w[48];
        snprintf(w, sizeof(w), "lens %d", g.lnum);
        wf_check_page(g, w);
        CHECK(md_text_w(MF_PILL, g.lpill, 2.f) <= WF_PILL_MAX && md_text_w(MF_PILL, g.apill, 2.f) <= WF_PILL_MAX,
              "%s: pills within %g px", w, (double)WF_PILL_MAX);
        for (const char *q = g.apill; *q; q++)
            CHECK(strchr("ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 -.+&%:", *q), "%s: '%c' in the pill", w, *q);
    }
    /* Anamorphic, Lens amount */
    g.ana = 0;
    CHECK(!wf_press(g, WF_R_ANA, -1, false) && wf_press(g, WF_R_ANA, 1, false) && g.ana == 1 &&
              wf_press(g, WF_R_ANA, 0, true) && g.ana == 2,
          "Anamorphic: Left at OFF nothing, Right 1.33X, Cross 1.5X");
    for (int k = 0; k < 9; k++)
        wf_press(g, WF_R_AMT, 1, false);
    CHECK(g.amt == WFL_NAMT - 1 && !wf_press(g, WF_R_AMT, 1, false) && wf_press(g, WF_R_AMT, 0, true) && g.amt == 0,
          "Lens amount: held at 200 %%, Cross round to 25 %%");
    /* the files' values */
    wfl_set(g, -7, 140, 160);
    CHECK(g.lnum == 7 && !g.lon && g.ana == 1 && g.amt == 4, "files -7 / 140 / 160: OFF 7 kept, 1.33X, 150 %%");
    wfl_set(g, 99, 100, 100);
    CHECK(g.lnum == 99 && !g.lon && wfl_file_id(g) == -99 && wfl_live(g) == 0, "a lens not in the list: OFF, kept");
    wfl_set(g, 9, 200, 25);
    wf_check_page(g, "lens 9, the longest name");
    wf_publish(g);
    CHECK(g_wf_live_lens == 9 && g_wf_live_ana == 200 && g_wf_live_amt == 25, "wf_publish: lens 9, x2, 25 %%");
    /* Step A refuses its file: the lens rows grey, the film's do not */
    g_wl_live_ok = 0;
    wf_check_page(g, "lens, Step A said no");
    CHECK(!wf_press(g, WF_R_LENS, 1, false) && !wf_press(g, WF_R_AMT, 1, false) && g.lnum == 9 &&
              !strcmp(g.lpill, "NO LENS FILE") && !wf_it(WF_R_FILM)->greyed,
          "Step A said no: lens rows greyed, nothing moves, Film not greyed");
    g_wl_live_ok = 1;
    /* no list.tsv */
    wfl_fill(g, nullptr, nullptr);
    wfl_set(g, 9, 100, 100);
    wf_check_page(g, "lens, no list.tsv");
    CHECK(g.lon && wfl_live(g) == 0 && wfl_file_id(g) == 9 && !wf_press(g, WF_R_LENSALL, 1, false) &&
              wf_it(WF_R_LENS)->greyed && wf_it(WF_R_ANA)->greyed,
          "no list.tsv: greyed, the file's 9 kept as it was, nothing runs");
    /* no short.tsv: the Lens row walks every lens */
    wfl_fill(g, WFL_T_LIST, nullptr);
    wfl_set(g, 0, 100, 100);
    CHECK(wfl_simple_n(g) == 6 && wf_press(g, WF_R_LENS, -1, false) && g.lnum == 15, "no short.tsv: Left from none: the last");
    wf_check_page(g, "lens, no short.tsv");
    CHECK(wfl_simple_num(g, 0) == 1 && wfl_simple_num(g, 2) == 7 && wfl_simple_of(g, 15) == 5 &&
              !strcmp(g.lpill, "DELTA TELE 135") && strstr(g.lhelp, "Delta Tele 135, 6 of 6."),
          "no short.tsv: every lens in the list's order, by its name: \"%s\"", g.lpill);
    /* the lens works with no films.json */
    wf_fill(g, 0, "");
    wfl_fill(g, WFL_T_LIST, WFL_T_SHORT);
    wfl_set(g, 0, 100, 100);
    CHECK(wf_press(g, WF_R_LENS, 1, false) && g.lnum == 1 && !wf_press(g, WF_R_STR, 1, false), "no films: the lens still moves");
    wf_check_page(g, "lens, no films");
    CHECK(!wf_it(WF_R_LENS)->greyed && wf_it(WF_R_FILM)->greyed, "no films: Film greyed, Lens not");
    /* C4: held Left / Right repeats on the two lens lists only; round, any lens of 112 is at most 56 steps away */
    for (int id = 0; id < WF_NIDS; id++)
        CHECK(wf_row_repeats(id) == (id == WF_R_LENS || id == WF_R_LENSALL), "wf_row_repeats(%d)", id);
    {
        static char big[112 * 16];
        int o = 0;
        for (int i = 1; i <= 112; i++)
            o += snprintf(big + o, sizeof(big) - (size_t)o, "%d\tLens %d\n", i, i);
        wf_fill(g, 0, "");
        g.nl = wfl_list_parse(big, (size_t)o, g.l, WFL_MAX), g.ns = 0;
        g_wl_live_ok = 1;
        int worst = 0;
        for (int a = 0; a < g.nl; a++)
            for (int b2 = 0; b2 < g.nl; b2 += 7)
            {
                int best = 1 << 30;
                for (int d = -1; d <= 1; d += 2)
                {
                    g.lnum = g.l[a].num, g.lon = true;
                    int k = 0;
                    while (g.lnum != g.l[b2].num && k < 200)
                        wf_press(g, WF_R_LENSALL, d, false), k++;
                    best = k < best ? k : best;
                }
                worst = best > worst ? best : worst;
            }
        CHECK(g.nl == 112 && worst == 56, "112 lenses: the farthest is %d steps either way (56)", worst);
    }
    /* back to the build's state for the other tests */
    g_wf_caps = WF_CAPS;
    g_wl_live_ok = -1;
    wf_fill(g, 0, "");
    wf_publish(g);
}
/* lens looks (PCTAB, the owner's addition after P15): short.tsv's two optional columns - parsing, old two-column files,
 * no look, a look's OFF, the caps, the ViceFX rows' picks. Made-up names and values only (the PC's table is private) */
static const char *const WFL_T_LKLIST = "1\tTest Lens A 35\n"
                                        "2\tTest Lens B 50\n"
                                        "3\tTest Lens C 85\n"
                                        "4\tTest Lens Z 24\n"
                                        "6\tTest Lens F 28\n"
                                        "7\tTest Lens A 50\n"
                                        "8\tTest Lens K 10\n";
static const char *const WFL_T_LKSHORT = "\xef\xbb\xbf"
                                         "Look A\tTest Lens A\t0.5\t0.3\n"   /* 50, 30 */
                                         "Look B\tTest Lens B\t0\t0.45\r\n" /* a look's OFF aberration, CRLF */
                                         "Look C\tTest Lens C\n"              /* two columns: no look */
                                         "Look D\tTest Lens D\tlots\t0.3\n" /* not a number */
                                         "Look E\tTest Lens E\t0.25\n"       /* one value only */
                                         "Look F\tTest Lens F\t1.0\t0.35\tsoft\n" /* a fifth column passed over */
                                         "Look G\t\t0.5\t0.3\n"             /* no start */
                                         "Look H\tTest Lens H\t-0.5\t0.3\n" /* a sign */
                                         "Look J\tTest Lens J\tOFF\tOFF\n"  /* words */
                                         "Look K\tTest Lens K\t0.1\t0.1\n"  /* both nearest OFF */
                                         "Look I\tTest Lens I\t2\t.25";      /* no newline at the end */
static void test_wfl_looks(void)
{
    static const struct
    {
        const char *t;
        int want;
    } X[] = {{"0.25", 25}, {"1", 100}, {"1.0", 100}, {".5", 50}, {"0.355", 36}, {"2", 200}, {"0.12345", 12}, {"1.", 100},
             {"0", 0},     {"", -1},   {".", -1},    {"-1", -1}, {"0,5", -1},   {" 0.5", -1}, {"0.5 ", -1}, {"1e2", -1},
             {"OFF", -1},  {"12345", -1}};
    for (const auto &x : X)
        CHECK(wfl_x100(x.t, strlen(x.t)) == x.want, "wfl_x100(\"%s\") = %d, want %d", x.t, wfl_x100(x.t, strlen(x.t)), x.want);
    static wfl_look lk[WFL_LOOKS_MAX];
    CHECK(wfl_looks_parse(WFL_T_SHORT, strlen(WFL_T_SHORT), lk, WFL_LOOKS_MAX) == 0 &&
              wfl_looks_parse("", 0, lk, WFL_LOOKS_MAX) == 0,
          "an old two-column short.tsv: no looks");
    const int n = wfl_looks_parse(WFL_T_LKSHORT, strlen(WFL_T_LKSHORT), lk, WFL_LOOKS_MAX);
    CHECK(n == 5 && !strcmp(lk[0].start, "Test Lens A") && lk[0].ca == 50 && lk[0].vig == 30 &&
              !strcmp(lk[1].start, "Test Lens B") && lk[1].ca == 0 && lk[1].vig == 45 && !strcmp(lk[2].start, "Test Lens F") &&
              lk[2].ca == 100 && lk[2].vig == 35 && !strcmp(lk[3].start, "Test Lens K") && !strcmp(lk[4].start, "Test Lens I") &&
              lk[4].ca == 200 && lk[4].vig == 25,
          "short.tsv's looks: %d (A, B, F, K, I; two columns, a word, one value, no start, a sign dropped)", n);
    CHECK(wfl_looks_parse(WFL_T_LKSHORT, strlen(WFL_T_LKSHORT), lk, 2) == 2, "looks: no more than cap");
    static wf_page g;
    wf_fill(g, 72, "Cine Natural");
    wfl_fill(g, WFL_T_LKLIST, WFL_T_LKSHORT);
    CHECK(g.nl == 7 && g.ns == 5 && g.s[0].at == 0 && g.s[1].at == 1 && g.s[2].at == 2 && g.s[3].at == 4 &&
              !strcmp(g.s[3].look, "Look F") && g.s[4].at == 6 && !strcmp(g.s[0].look, "Look A"),
          "a four-column short.tsv: the short list as before (%d looks)", g.ns);
    g.nlk = wfl_looks_parse(WFL_T_LKSHORT, strlen(WFL_T_LKSHORT), g.lk, WFL_LOOKS_MAX);
    CHECK(wfl_look_of(g, "Test Lens A 35") == 0 && wfl_look_of(g, "Test Lens A 50") == 0 && wfl_look_of(g, "Test Lens C 85") < 0 &&
              wfl_look_of(g, "Test Lens") < 0 && wfl_look_of(g, "") < 0,
          "a look by how the name starts");
    g_wf_caps = WF_CAP_LENS | WF_CAP_GEO | WF_CAP_VIG;
    g_wl_live_ok = -1;
    wfl_set(g, 0, 100, 100);
    wfx_set(g, 0, 0, 50, 0, 0); /* natural vignetting 0.5 */
    /* the Lens row: 1 (A), 2 (B), 3 (C, no look), 6 (F), 8 (K), then 4, 7 */
    CHECK(wf_press(g, WF_R_LENS, 1, false) && g.lnum == 1 && g.xca == 2 && g.xvig == 2 && g.xnatvig == 1,
          "lens A: aberration 0.5, vignette 0.30, natural vignetting kept (%d %d %d)", g.xca, g.xvig, g.xnatvig);
    wf_check_page(g, "lens looks, lens A");
    CHECK(wf_press(g, WF_R_LENS, 1, false) && g.lnum == 2 && g.xca == 0 && g.xvig == 4,
          "lens B: its OFF aberration turns it OFF (as the PC), vignette 0.45 (%d %d)", g.xca, g.xvig);
    CHECK(wf_press(g, WF_R_LENS, 1, false) && g.lnum == 3 && g.xca == 0 && g.xvig == 4, "lens C, no look: kept (%d %d)", g.xca,
          g.xvig);
    CHECK(wf_press(g, WF_R_LENS, 1, false) && g.lnum == 6 && g.xca == 3 && g.xvig == 3, "lens F: 1, 0.35 (%d %d)", g.xca, g.xvig);
    CHECK(wf_press(g, WF_R_LENS, 1, false) && g.lnum == 8 && g.xca == 0 && g.xvig == 0, "lens K: both nearest OFF: OFF");
    CHECK(wf_press(g, WF_R_LENS, 1, false) && g.lnum == 4 && g.xca == 0 && g.xvig == 0, "lens Z, no look: kept");
    g.xca = 0, g.xvig = 0;
    CHECK(wf_press(g, WF_R_LENS, 0, true) && !g.lon && g.xca == 0 && g.xvig == 0 && wf_press(g, WF_R_LENS, 0, true) && g.lon &&
              g.xca == 0 && g.xvig == 0,
          "OFF and back ON with no look: nothing");
    CHECK(wf_press(g, WF_R_LENSALL, 1, false) && g.lnum == 6 && g.xca == 3 && g.xvig == 3, "All lenses: lens F's look");
    g.xca = 1, g.xvig = 1;
    CHECK(wf_press(g, WF_R_LENS, 0, true) && !g.lon && g.xca == 0 && g.xvig == 0, "the lens OFF: its look rows OFF (1.0.1) (%d %d)", g.xca, g.xvig);
    CHECK(wf_press(g, WF_R_LENS, 0, true) && g.lon && g.lnum == 6 && g.xca == 3 && g.xvig == 3,
          "back ON: the lens that runs changed, its look again");
    CHECK(wf_press(g, WF_R_ANA, 1, false) && wf_press(g, WF_R_AMT, 1, false) && (g.xca = 1, g.xvig = 1, true) &&
              wf_press(g, WF_R_AMT, -1, false) && g.xca == 1 && g.xvig == 1,
          "Anamorphic, Lens amount: no look");
    CHECK(wf_press(g, WF_R_LENSALL, 1, false) && g.lnum == 7 && g.xca == 2 && g.xvig == 2,
          "lens 7 (its name starts as A's, not in the short list): A's look (%d %d)", g.xca, g.xvig);
    CHECK(wf_press(g, WF_R_LENSALL, 1, false) && g.lnum == 8 && g.xca == 0 && g.xvig == 0, "lens K: both nearest OFF: OFF");
    /* each cap alone */
    g_wf_caps = WF_CAP_LENS | WF_CAP_VIG;
    g.xca = 0, g.xvig = 0;
    CHECK(wf_press(g, WF_R_LENSALL, 1, false) && g.lnum == 1 && g.xca == 0 && g.xvig == 2, "WF_CAP_VIG alone: the vignette");
    g_wf_caps = WF_CAP_LENS | WF_CAP_GEO;
    g.xca = 0, g.xvig = 0;
    CHECK(wf_press(g, WF_R_LENSALL, 1, false) && g.lnum == 2 && g.xca == 0 && g.xvig == 0 &&
              wf_press(g, WF_R_LENSALL, -1, false) && g.lnum == 1 && g.xca == 2 && g.xvig == 0,
          "WF_CAP_GEO alone: the aberration (B's OFF: nothing)");
    g_wf_caps = WF_CAP_LENS;
    g.xca = 0, g.xvig = 0;
    CHECK(wf_press(g, WF_R_LENSALL, 1, false) && wf_press(g, WF_R_LENSALL, -1, false) && g.lnum == 1 && g.xca == 0 &&
              g.xvig == 0,
          "neither cap: nothing");
    /* the tab's pick goes through wfl_looks_apply too (stab.inc stab_lens_pick): the lens that runs before */
    g_wf_caps = WF_CAP_LENS | WF_CAP_GEO | WF_CAP_VIG;
    g.lnum = 6, g.lon = true, g.xca = 0, g.xvig = 0;
    CHECK(!wfl_looks_apply(g, 6) && g.xca == 0 && wfl_looks_apply(g, 0) && g.xca == 3 && g.xvig == 3 &&
              !wfl_looks_apply(g, 1) && (g.lon = false, wfl_looks_apply(g, 6)) && g.xca == 0 && g.xvig == 0 &&
              !wfl_looks_apply(g, 6),
          "wfl_looks_apply: when the lens that runs changed to one with a look; the lens OFF: the rows OFF (1.0.1)");
    /* no looks (an old file): a pick changes nothing else */
    g.nlk = 0, g.lon = true, g.lnum = 1, g.xca = 0, g.xvig = 0;
    CHECK(wf_press(g, WF_R_LENSALL, 1, false) && wf_press(g, WF_R_LENSALL, -1, false) && g.xca == 0 && g.xvig == 0,
          "an old short.tsv: picks leave the aberration and vignette");
    /* softlens (THIET-KE-SOFTLENS-1218.md 7, 8 C4): short.tsv's 5th column, the look's softness */
    {
        static const char *const T5 = "Look A\tTest Lens A\t0.5\t0.3\t0.12\n"  /* 12 */
                                      "Look B\tTest Lens B\t0\t0.45\t0\r\n"   /* 0: OFF at the pick */
                                      "Look F\tTest Lens F\t1.0\t0.35\tsoft\n" /* a word: no softness */
                                      "Look K\tTest Lens K\t0.1\t0.1\t0.16";    /* nearest 0.15 */
        static wfl_look l5[WFL_LOOKS_MAX];
        const int n5 = wfl_looks_parse(T5, strlen(T5), l5, WFL_LOOKS_MAX);
        CHECK(n5 == 4 && l5[0].soft == 12 && l5[0].ca == 50 && l5[0].vig == 30 && l5[1].soft == 0 && l5[1].vig == 45 &&
                  l5[2].soft == -1 && l5[2].ca == 100 && l5[3].soft == 16 && !strcmp(l5[3].start, "Test Lens K"),
              "five columns: softness 12, 0, none (a word), 16; CA and vignette as with four (%d)", n5);
        const int n4 = wfl_looks_parse(WFL_T_LKSHORT, strlen(WFL_T_LKSHORT), l5, WFL_LOOKS_MAX);
        bool none = n4 == 5;
        for (int i = 0; i < n4; i++)
            none = none && l5[i].soft == -1;
        CHECK(none, "four columns (and the old file's \"soft\" word): no softness in any look");
        wf_fill(g, 72, "Cine Natural");
        wfl_fill(g, WFL_T_LKLIST, T5);
        CHECK(g.ns == 4 && g.s[0].at == 0 && g.s[1].at == 1 && g.s[2].at == 4 && !strcmp(g.s[2].look, "Look F") &&
                  g.s[3].at == 6,
              "a five-column short.tsv: the short list as with four (%d)", g.ns);
        g.nlk = wfl_looks_parse(T5, strlen(T5), g.lk, WFL_LOOKS_MAX);
        g_wf_caps = WF_CAP_LENS | WF_CAP_GEO | WF_CAP_VIG | WF_CAP_SOFT;
        g_wl_live_ok = -1;
        wfl_set(g, 0, 100, 100);
        wfx_set(g, 0, 0, 0, 0, 0, 10);
        CHECK(wf_press(g, WF_R_LENS, 1, false) && g.lnum == 1 && g.xsoft == 3 && g.xca == 2,
              "lens A: softness 0.12 with its aberration (%d)", g.xsoft);
        CHECK(wf_press(g, WF_R_LENS, 1, false) && g.lnum == 2 && g.xsoft == 0, "lens B: its 0 turns softness OFF");
        g.xsoft = 5; /* the Lens row: the short list (A, B, F, K), then C, Z, A 50 */
        CHECK(wf_press(g, WF_R_LENS, 1, false) && g.lnum == 6 && g.xsoft == 5 && g.xca == 3,
              "lens F, a word for softness: softness kept, its aberration set (%d %d)", g.lnum, g.xsoft);
        CHECK(wf_press(g, WF_R_LENS, 1, false) && g.lnum == 8 && g.xsoft == 4, "lens K: 0.16 to the nearest, 0.15 (%d)", g.xsoft);
        CHECK(wf_press(g, WF_R_LENS, 1, false) && g.lnum == 3 && g.xsoft == 4, "lens C, no look: softness kept (%d)", g.lnum);
        g_wf_caps = WF_CAP_LENS | WF_CAP_GEO | WF_CAP_VIG; /* without its cap: a pick leaves it */
        g.lnum = 1, g.lon = true, g.xsoft = 1, g.xca = 0;
        CHECK(wfl_looks_apply(g, 0) && g.xsoft == 1 && g.xca == 2, "without WF_CAP_SOFT: lens A leaves softness (%d)", g.xsoft);
        g_wf_caps = WF_CAP_LENS | WF_CAP_SOFT; /* the cap alone: softness only */
        g.xca = 0, g.xvig = 0, g.xsoft = 0;
        CHECK(wfl_looks_apply(g, 0) && g.xsoft == 3 && g.xca == 0 && g.xvig == 0,
              "WF_CAP_SOFT alone: lens A sets softness only (%d %d %d)", g.xsoft, g.xca, g.xvig);
        g.lnum = 1, g.lon = true, g.xsoft = 0;
        CHECK(wfl_looks_apply(g, 6) && g.xsoft == 3 && !wfl_looks_apply(g, 1),
              "wfl_looks_apply: true when only softness changed");
    }
    g_wf_caps = WF_CAPS;
    g_wl_live_ok = -1;
    wf_fill(g, 0, "");
    wf_publish(g);
}
/* FILM3 (THIET-KE-FILM3-1217.md 2): the Halation strength row - behind WF_CAP_HALSTR, on ADVANCED · FILM after LUT EI,
 * the file's values both ways (x 100, out of 25 .. 300: 1), the presses, greyed with no films, published */
static void test_wf_halstr(void)
{
    static wf_page g;
    wf_fill(g, 72, "Cine Natural");
    g_wf_caps = WF_CAP_LENS | WF_CAP_DOF;
    wf_check_page(g, "halstr, no cap");
    CHECK(wf_row_of(MD_WA, WF_R_HALSTR) < 0 && wf_row_of(MD_WF, WF_R_HALSTR) < 0 && wf_row_of(MD_WL, WF_R_HALSTR) < 0 &&
              !wf_press(g, WF_R_HALSTR, 1, false) && !wf_press(g, WF_R_HALSTR, 0, true) && g.hstr == WFX_HSTR_DEF,
          "no cap: no row, a press does nothing");
    g_wf_caps = WF_CAP_LENS | WF_CAP_DOF | WF_CAP_HALSTR;
    wf_check_page(g, "halstr");
    CHECK(wf_row_of(MD_WA, WF_R_EI) == 3 && wf_row_of(MD_WA, WF_R_HALSTR) == 4 && wf_row_of(MD_WA, WF_R_BLOOM) == 5 &&
              wf_row_of(MD_WA, WF_R_GAUGE) == 6 && g_wf_pg[WF_PG_WA].n == 7,
          "ADVANCED FILM: Halation strength 4, after LUT EI; 7 rows");
    {
        const md_item *I = wf_it(WF_R_HALSTR);
        CHECK(I && !strcmp(I->label, "Halation strength") && I->nvals == WFX_NHSTR && !strcmp(I->vals[0], "0.25") &&
                  !strcmp(I->vals[3], "1") && !strcmp(I->vals[6], "3") && wf_row_val(g, WF_R_HALSTR) == 3 && !I->greyed,
              "Halation strength 0.25 .. 3, at 1");
    }
    CHECK(WFX_HSTR_PCT[0] == 25 && WFX_HSTR_PCT[1] == 50 && WFX_HSTR_PCT[2] == 75 && WFX_HSTR_PCT[3] == 100 &&
              WFX_HSTR_PCT[4] == 150 && WFX_HSTR_PCT[5] == 200 && WFX_HSTR_PCT[6] == 300,
          "the values are the PC's row (wf_hal.h WF_HSTR_PCT)");
    static const int FIN[][2] = {{100, 3}, {25, 0}, {300, 6}, {110, 3}, {130, 4}, {260, 6}, {24, 3}, {301, 3},
                                 {0, 3},   {-5, 3}, {60, 1},  {62, 1},  {63, 2},  {175, 4}, {176, 5}};
    for (const auto &f : FIN)
    {
        wfx_set_hstr(g, f[0]);
        CHECK(g.hstr == f[1], "Halation strength file %d: index %d (want %d)", f[0], g.hstr, f[1]);
    }
    for (int i = 0; i < WFX_NHSTR; i++)
    {
        wfx_set_hstr(g, WFX_HSTR_PCT[i]);
        CHECK(g.hstr == i && wfx_hstr_pct(g) == WFX_HSTR_PCT[i], "Halation strength %s back to its file", WFX_HSTR_NAMES[i]);
    }
    wfx_set_hstr(g, 100);
    for (int k = 0; k < 9; k++)
        wf_press(g, WF_R_HALSTR, 1, false);
    CHECK(g.hstr == WFX_NHSTR - 1 && !wf_press(g, WF_R_HALSTR, 1, false) && wf_press(g, WF_R_HALSTR, 0, true) && g.hstr == 0 &&
              !wf_press(g, WF_R_HALSTR, -1, false) && wf_press(g, WF_R_HALSTR, 1, false) && g.hstr == 1,
          "presses: held at 3, Cross round to 0.25, held there, Right 0.5");
    wf_publish(g);
    CHECK(g_wf_live_halstr == 50, "published x 100: %d", g_wf_live_halstr);
    for (int i = 0; i < WFX_NHSTR; i++)
    {
        g.hstr = i;
        char w[64];
        snprintf(w, sizeof(w), "halstr %d", i);
        wf_check_page(g, w);
    }
    wf_fill(g, 0, ""); /* no films: greyed with the film's rows */
    wf_check_page(g, "halstr, no films");
    CHECK(wf_it(WF_R_HALSTR) && wf_it(WF_R_HALSTR)->greyed && !wf_press(g, WF_R_HALSTR, 1, false),
          "no films: greyed, no press");
    g_wf_caps = WF_CAPS;
    wf_fill(g, 0, "");
    wf_publish(g);
}
/* FILM3 (THIET-KE-FILM3-1217.md 1): the Film colour input row - behind WF_CAP_INPUT, on ADVANCED · FILM after LUT EI,
 * the file's values (1 Neutral, anything else sRGB), the presses, its two helps, greyed with no films, published */
static void test_wf_input(void)
{
    static wf_page g;
    wf_fill(g, 72, "Cine Natural");
    g_wf_caps = WF_CAP_LENS | WF_CAP_DOF | WF_CAP_HALSTR;
    wf_check_page(g, "input, no cap");
    CHECK(wf_row_of(MD_WA, WF_R_INPUT) < 0 && wf_row_of(MD_WF, WF_R_INPUT) < 0 && wf_row_of(MD_WL, WF_R_INPUT) < 0 &&
              !wf_press(g, WF_R_INPUT, 1, false) && !wf_press(g, WF_R_INPUT, 0, true) && g.input == 0,
          "no cap: no row, a press does nothing");
    g_wf_caps = WF_CAP_LENS | WF_CAP_DOF | WF_CAP_HALSTR | WF_CAP_INPUT;
    wf_check_page(g, "input");
    CHECK(wf_row_of(MD_WA, WF_R_EI) == 3 && wf_row_of(MD_WA, WF_R_INPUT) == 4 && wf_row_of(MD_WA, WF_R_HALSTR) == 5 &&
              wf_row_of(MD_WA, WF_R_GAUGE) == 7 && g_wf_pg[WF_PG_WA].n == 8,
          "ADVANCED FILM: Film colour input 4, after LUT EI; 8 rows");
    {
        const md_item *I = wf_it(WF_R_INPUT);
        CHECK(I && !strcmp(I->label, "Film colour input") && I->nvals == 2 && !strcmp(I->vals[0], "SRGB") &&
                  !strcmp(I->vals[1], "NEUTRAL") && wf_row_val(g, WF_R_INPUT) == 0 && !I->greyed && I->help == WF_H_INPUT,
              "Film colour input SRGB / NEUTRAL, at SRGB");
    }
    CHECK(wf_press(g, WF_R_INPUT, 1, false) && g.input == 1 && !wf_press(g, WF_R_INPUT, 1, false) &&
              wf_press(g, WF_R_INPUT, 0, true) && g.input == 0 && !wf_press(g, WF_R_INPUT, -1, false) &&
              wf_press(g, WF_R_INPUT, 0, true) && g.input == 1,
          "presses: Right NEUTRAL, held; Cross round to SRGB, Left held, Cross NEUTRAL");
    wf_publish(g);
    CHECK(g_wf_live_input == 1, "published: %d", g_wf_live_input);
    for (int ok = -1; ok <= 1; ok++)
        for (int v = 0; v < 2; v++)
        {
            g_wf_live_input_ok = ok, g.input = v;
            char w[64];
            snprintf(w, sizeof(w), "input %d, verdict %d", v, ok);
            wf_check_page(g, w);
            const md_item *I = wf_it(WF_R_INPUT);
            CHECK(I && !I->greyed && I->help == (v == 1 && ok == 0 ? WF_H_INPUT_NONE : WF_H_INPUT),
                  "%s: not greyed, its help", w);
        }
    g_wf_live_input_ok = -1;
    wf_fill(g, 0, ""); /* no films: greyed with the film's rows */
    wf_check_page(g, "input, no films");
    CHECK(wf_it(WF_R_INPUT) && wf_it(WF_R_INPUT)->greyed && !wf_press(g, WF_R_INPUT, 1, false), "no films: greyed, no press");
    g.input = 0;
    g_wf_caps = WF_CAPS;
    wf_fill(g, 0, "");
    wf_publish(g);
}
/* FILM3 (THIET-KE-FILM3-1217.md 3): the Mist filter row - behind WF_CAP_MIST, on ADVANCED · FILM after Bloom, nine
 * values, the presses, published, greyed with no films */
static void test_wf_mist(void)
{
    static wf_page g;
    wf_fill(g, 72, "Cine Natural");
    g_wf_caps = WF_CAP_LENS | WF_CAP_DOF | WF_CAP_HALSTR | WF_CAP_INPUT;
    wf_check_page(g, "mist, no cap");
    CHECK(wf_row_of(MD_WA, WF_R_MIST) < 0 && wf_row_of(MD_WF, WF_R_MIST) < 0 && wf_row_of(MD_WL, WF_R_MIST) < 0 &&
              !wf_press(g, WF_R_MIST, 1, false) && !wf_press(g, WF_R_MIST, 0, true) && g.mist == 0,
          "no cap: no row, a press does nothing");
    g_wf_caps = WF_CAP_LENS | WF_CAP_DOF | WF_CAP_HALSTR | WF_CAP_INPUT | WF_CAP_MIST;
    wf_check_page(g, "mist");
    CHECK(wf_row_of(MD_WA, WF_R_BLOOM) == 6 && wf_row_of(MD_WA, WF_R_MIST) == 7 && wf_row_of(MD_WA, WF_R_GAUGE) == 8 &&
              g_wf_pg[WF_PG_WA].n == 9,
          "ADVANCED FILM: Mist filter 7, after Bloom; 9 rows");
    {
        const md_item *I = wf_it(WF_R_MIST);
        CHECK(I && !strcmp(I->label, "Mist filter") && I->nvals == 9 && !strcmp(I->vals[0], "OFF") &&
                  !strcmp(I->vals[1], "WHITE 1/8") && !strcmp(I->vals[4], "WHITE 1") && !strcmp(I->vals[5], "BLACK 1/8") &&
                  !strcmp(I->vals[8], "BLACK 1") && wf_row_val(g, WF_R_MIST) == 0 && !I->greyed && I->help == WF_H_MIST,
              "Mist filter OFF, WHITE 1/8 .. 1, BLACK 1/8 .. 1, at OFF");
    }
    CHECK(wf_press(g, WF_R_MIST, 1, false) && g.mist == 1 && wf_press(g, WF_R_MIST, -1, false) && g.mist == 0 &&
              !wf_press(g, WF_R_MIST, -1, false) && g.mist == 0,
          "presses: Right WHITE 1/8, Left OFF, Left held");
    for (int k = 0; k < 8; k++)
        (void)wf_press(g, WF_R_MIST, 1, false);
    CHECK(g.mist == 8 && !wf_press(g, WF_R_MIST, 1, false) && wf_press(g, WF_R_MIST, 0, true) && g.mist == 0,
          "Right to BLACK 1, held there; Cross round to OFF");
    g.mist = 6;
    wf_publish(g);
    CHECK(g_wf_live_mist == 6, "published: %d", g_wf_live_mist);
    wf_fill(g, 0, ""); /* no films: greyed with the film's rows */
    wf_check_page(g, "mist, no films");
    CHECK(wf_it(WF_R_MIST) && wf_it(WF_R_MIST)->greyed && !wf_press(g, WF_R_MIST, 1, false), "no films: greyed, no press");
    g.mist = 0;
    g_wf_caps = WF_CAPS;
    wf_fill(g, 0, "");
    wf_publish(g);
}
/* grainhl (12-18): Even grain in highlights - behind WF_CAP_GRAINHL, on ADVANCED · FILM after Mist (10 rows), five
 * values, the presses only with the grain at Even (greyed otherwise, the pick kept), published, greyed with no films */
static void test_wf_grainhl(void)
{
    static wf_page g;
    wf_fill(g, 72, "Cine Natural");
    const uint32_t c9 = WF_CAP_LENS | WF_CAP_DOF | WF_CAP_HALSTR | WF_CAP_INPUT | WF_CAP_MIST;
    g_wf_caps = c9;
    g.grain = 5;
    wf_check_page(g, "grainhl, no cap");
    CHECK(wf_row_of(MD_WA, WF_R_GRAINHL) < 0 && wf_row_of(MD_WF, WF_R_GRAINHL) < 0 &&
              wf_row_of(MD_WL, WF_R_GRAINHL) < 0 && wf_row_of(MD_WA, WF_R_GAUGE) == 8 && g_wf_pg[WF_PG_WA].n == 9 &&
              !wf_press(g, WF_R_GRAINHL, 1, false) && !wf_press(g, WF_R_GRAINHL, 0, true) && g.grainhl == 0,
          "no cap: no row (Gauge 8, 9 rows), a press does nothing");
    g_wf_caps = c9 | WF_CAP_GRAINHL;
    wf_check_page(g, "grainhl");
    CHECK(wf_row_of(MD_WA, WF_R_MIST) == 7 && wf_row_of(MD_WA, WF_R_GRAINHL) == 8 && wf_row_of(MD_WA, WF_R_GAUGE) == 9 &&
              g_wf_pg[WF_PG_WA].n == 10,
          "ADVANCED FILM: Even grain in highlights 8, after Mist; Gauge 9; 10 rows");
    {
        const md_item *I = wf_it(WF_R_GRAINHL);
        CHECK(I && !strcmp(I->label, "Even grain in lights") && I->nvals == 5 && !strcmp(I->vals[0], "KEPT") &&
                  !strcmp(I->vals[1], "25 %") && !strcmp(I->vals[4], "100 %") && wf_row_val(g, WF_R_GRAINHL) == 0 &&
                  !I->greyed && I->help == WF_H_GRAINHL,
              "Even grain in highlights KEPT, 25 %% .. 100 %%, at KEPT, not greyed at Even");
    }
    CHECK(wf_press(g, WF_R_GRAINHL, 1, false) && g.grainhl == 1 && wf_press(g, WF_R_GRAINHL, -1, false) &&
              g.grainhl == 0 && !wf_press(g, WF_R_GRAINHL, -1, false) && g.grainhl == 0,
          "presses: Right 25 %%, Left KEPT, Left held");
    for (int k = 0; k < 4; k++)
        (void)wf_press(g, WF_R_GRAINHL, 1, false);
    CHECK(g.grainhl == 4 && !wf_press(g, WF_R_GRAINHL, 1, false) && wf_press(g, WF_R_GRAINHL, 0, true) && g.grainhl == 0,
          "Right to 100 %%, held there; Cross round to KEPT");
    g.grainhl = 3;
    wf_publish(g);
    CHECK(g_wf_live_grainhl == 3, "published: %d", g_wf_live_grainhl);
    for (int gr : {0, 1, 3, 7}) /* not Even: greyed, its help, no press, the pick kept */
    {
        g.grain = gr;
        wf_check_page(g, "grainhl, grain not Even");
        const md_item *I = wf_it(WF_R_GRAINHL);
        CHECK(I && I->greyed && I->help == WF_H_GRAINHL_NA && !wf_press(g, WF_R_GRAINHL, 1, false) &&
                  !wf_press(g, WF_R_GRAINHL, 0, true) && g.grainhl == 3 && wf_row_val(g, WF_R_GRAINHL) == 3,
              "grain %d: greyed, no press, 75 %% kept", gr);
    }
    for (int gr : {4, 6})
    {
        g.grain = gr;
        wf_check_page(g, "grainhl, Even");
        CHECK(wf_it(WF_R_GRAINHL) && !wf_it(WF_R_GRAINHL)->greyed && wf_press(g, WF_R_GRAINHL, -1, false) &&
                  g.grainhl == 2,
              "grain %d (Even): a press works", gr);
        g.grainhl = 3;
    }
    wf_fill(g, 0, ""); /* no films: greyed with the film's rows */
    wf_check_page(g, "grainhl, no films");
    CHECK(wf_it(WF_R_GRAINHL) && wf_it(WF_R_GRAINHL)->greyed && !wf_press(g, WF_R_GRAINHL, 1, false),
          "no films: greyed, no press");
    g.grainhl = 0, g.grain = 0;
    g_wf_caps = WF_CAPS;
    wf_fill(g, 0, "");
    wf_publish(g);
}
/* Step B's rows (B8, THIET-KE-DOF-B-1217.md 8): behind WF_CAP_DOF, their places, the files' values both ways (Focus 0 /
 * -1 / centimetres; #21 D3: Depth of field's 0 / 1 / 2 its index), the presses, every greyed rule (CINEMATICS as WHOLE
 * GAME), THE CHARACTER with no source, what is published; md_render of every state through wf_check_page */
/* lensview (#17, THIET-KE-LENSVIEW-1218.md 8.5): The lens's own view - ADVANCED LENS's first row with WF_CAP_LENS (none
 * without), never greyed (no lens file, no film), the PC's three as OFF / CINEMATICS / WHOLE GAME, Left / Right held at
 * the ends, Cross round, its help by the pick, published with the cap only */
static void test_wf_lview(void)
{
    static wf_page g;
    wf_fill(g, 0, "");
    g_wf_caps = 0;
    g.lview = 0;
    wf_check_page(g, "lens view, caps 0");
    CHECK(wf_row_of(MD_WL, WF_R_LVIEW) < 0 && !wf_press(g, WF_R_LVIEW, 1, false) && !wf_press(g, WF_R_LVIEW, 0, true) &&
              g.lview == 0,
          "caps 0: no row, a press does nothing");
    g_wf_caps = WF_CAP_LENS;
    g_wl_live_ok = 0; /* the lens file refused: the lens's rows grey, this one not */
    wf_check_page(g, "lens view, no lens file, no film");
    const md_item *it = wf_it(WF_R_LVIEW);
    CHECK(wf_row_of(MD_WL, WF_R_LVIEW) == 0 && it && !it->greyed && it->nvals == 3 && !strcmp(it->vals[0], "OFF") &&
              !strcmp(it->vals[1], "CINEMATICS") && !strcmp(it->vals[2], "WHOLE GAME") && md_pill_off(it->vals[0]),
          "WF_CAP_LENS: first on ADVANCED LENS, not greyed, OFF / CINEMATICS / WHOLE GAME");
    CHECK(it && strstr(it->label, "own view") && strstr(it->help, "Experimental.") && strstr(it->help, "Aiming still zooms."),
          "its label and help: \"%s\"", it ? it->help : "");
    if (it)
        check_help(it->help, "the lens's own view");
    const md_item *all = wf_it(WF_R_LENSALL);
    CHECK(all && all->greyed, "the lens file refused: All lenses greyed");
    CHECK(wf_press(g, WF_R_LVIEW, 1, false) && g.lview == 1 && wf_press(g, WF_R_LVIEW, 1, false) && g.lview == 2 &&
              !wf_press(g, WF_R_LVIEW, 1, false) && g.lview == 2,
          "Right: CINEMATICS, WHOLE GAME, held");
    CHECK(wf_press(g, WF_R_LVIEW, 0, true) && g.lview == 0 && wf_press(g, WF_R_LVIEW, 0, true) && g.lview == 1,
          "Cross: round, WHOLE GAME to OFF");
    CHECK(wf_press(g, WF_R_LVIEW, -1, false) && g.lview == 0 && !wf_press(g, WF_R_LVIEW, -1, false) && g.lview == 0 &&
              !wf_press(g, WF_R_LVIEW, 0, false),
          "Left: OFF, held; no press: nothing");
    g.lview = 1;
    wf_check_page(g, "lens view, CINEMATICS");
    it = wf_it(WF_R_LVIEW);
    CHECK(it && strstr(it->help, "cinematic camera only") && wf_row_val(g, WF_R_LVIEW) == 1,
          "CINEMATICS: its help says which camera (%s)", it ? it->help : "");
    if (it)
        check_help(it->help, "the lens's own view, CINEMATICS");
    g.lview = 7;
    CHECK(wf_row_val(g, WF_R_LVIEW) == 0 && wf_press(g, WF_R_LVIEW, 1, false) && g.lview == 1,
          "out of range: shown OFF, a press from OFF");
    g.lview = 2;
    wf_publish(g);
    CHECK(g_wf_live_lview == 2, "published: WHOLE GAME (%d)", g_wf_live_lview);
    g_wf_caps = 0;
    wf_publish(g);
    CHECK(g_wf_live_lview == 0 && g.lview == 2, "without the cap: 0 published, the pick kept");
    g_wf_caps = WF_CAPS;
    g_wl_live_ok = -1;
    wf_fill(g, 0, "");
    wf_publish(g);
}
static void test_wf_dof(void)
{
    static wf_page g;
    wf_fill(g, 72, "Cine Natural");
    wfl_fill(g, WFL_T_LIST, WFL_T_SHORT);
    wfl_set(g, 7, 100, 100);
    g_wl_live_ok = 1;
    g_wd_live_ok = 1;
    g_wd_subj_ok = 1;
    /* without the cap: no row, a press does nothing, nothing published; the pages the same as with other values */
    for (int caps = 0; caps <= 1; caps++)
    {
        g_wf_caps = caps ? WF_CAP_LENS : 0u;
        wfd_set(g, 0, 100, 140, 0, 0, 30);
        wf_check_page(g, caps ? "dof, caps LENS" : "dof, caps 0");
        static wf_pg_rows before[WF_NPG];
        memcpy(before, g_wf_pg, sizeof(before));
        for (int id = WF_R_DOF; id <= WF_R_DBOOSTAT; id++)
            for (int k = 0; k < WF_NPG; k++)
                CHECK(wf_row_of(WF_PG_PAGE[k], id) < 0, "caps %d: no row %d", caps, id);
        CHECK(!wf_press(g, WF_R_DOF, 1, false) && !wf_press(g, WF_R_DOF, 0, true) && !wf_press(g, WF_R_DSCALE, 1, false) &&
                  g.dfile == 0,
              "caps %d: a press does nothing", caps);
        wfd_set(g, 2, 600, 1600, -1, 600, 200);
        wf_publish(g);
        CHECK(g_wf_live_dof == 0, "caps %d: Depth of field not published (%d)", caps, g_wf_live_dof);
        md_build_wf_page(g);
        bool same = true;
        for (int k = 0; k < WF_NPG; k++)
        {
            same = same && before[k].n == g_wf_pg[k].n;
            for (int i = 0; i < g_wf_pg[k].n && same; i++)
                same = before[k].id[i] == g_wf_pg[k].id[i] && before[k].it[i].label == g_wf_pg[k].it[i].label &&
                       before[k].it[i].nvals == g_wf_pg[k].it[i].nvals && before[k].it[i].greyed == g_wf_pg[k].it[i].greyed &&
                       before[k].it[i].help == g_wf_pg[k].it[i].help;
        }
        CHECK(same, "caps %d: the pages do not change with the depth of field's values", caps);
    }
    /* with it: the places (design 8: WINDYLIGHTING after Streak, ADVANCED · LENS after Lens amount) */
    g_wf_caps = WF_CAP_LENS | WF_CAP_DOF;
    wfd_set(g, 0, 100, 0, 0, 0, 30);
    CHECK(g.dfile == 0 && g.dscale == WFD_SCALE_DEF && g.dstop == WFD_STOP_DEF && g.dfocus == 0 && g.dboost == 0 &&
              g.dboostat == WFD_BOOSTAT_DEF && !strcmp(WFD_STOP_NAMES[g.dstop], "AS THE LENS") &&
              !strcmp(WFD_BOOSTAT_NAMES[g.dboostat], "0.3") && !strcmp(WFD_SCALE_NAMES[g.dscale], "1"),
          "the defaults: OFF, 1, AS THE LENS, AUTO, OFF, 0.3");
    for (int light = 0; light <= 1; light++)
    {
        g_wf_light_rs = light ? TC_RS_GAME : -1;
        wf_check_page(g, light ? "dof, with the lighting" : "dof");
        const int n = g_wf_pg[WF_PG_WF].n;
        CHECK(wf_row_of(MD_WF, WF_R_STREAK) == 5 && wf_row_of(MD_WF, WF_R_DOF) == 6 && wf_row_of(MD_WF, WF_R_DSCALE) == 7 &&
                  n == 8 + (G6_FSR4_F4 ? 1 : 0) + light && n <= MD_MAX_ITEMS,
              "WINDYLIGHTING: Depth of field 6, Amount of blur 7, %d rows", n);
        CHECK(wf_row_of(MD_WL, WF_R_AMT) == 2 && wf_row_of(MD_WL, WF_R_DSTOP) == 3 && wf_row_of(MD_WL, WF_R_DFOCUS) == 4 &&
                  wf_row_of(MD_WL, WF_R_DBOOST) == 5 && wf_row_of(MD_WL, WF_R_DBOOSTAT) == 6 &&
                  wf_row_of(MD_WL, WF_R_DQUAL) == 7 && g_wf_pg[WF_PG_WL].n == 8 && wf_row_of(MD_WL, WF_R_SSTR) < 0 && wf_row_of(MD_WX, WF_R_SSTR) == 0,
              "ADVANCED LENS: Aperture 3 .. Boost threshold 6, DOF quality 7, 8 rows (the lens's own view first; the streak's on "
              "ADVANCED EXTRA since P14)");
    }
    g_wf_light_rs = -1;
    g_wf_caps = WF_CAP_DOF; /* without the lens's rows */
    wf_check_page(g, "dof without the lens");
    CHECK(wf_row_of(MD_WF, WF_R_DOF) == 4 && wf_row_of(MD_WL, WF_R_DSTOP) == 0, "caps DOF alone: Depth of field 4, Aperture 0");
    g_wf_caps = WF_CAP_LENS | WF_CAP_DOF;
    {
        const md_item *D = wf_it(WF_R_DOF), *F = wf_it(WF_R_DFOCUS);
        CHECK(D && F && !strcmp(D->label, "Depth of field") && D->nvals == 3 && !strcmp(D->vals[0], "OFF") &&
                  !strcmp(D->vals[1], "CINEMATICS") && !strcmp(D->vals[2], "WHOLE GAME") && !strcmp(F->label, "Focus") &&
                  F->nvals == WFD_NFOCUS && !strcmp(F->vals[1], "THE CHARACTER") && !strcmp(F->vals[10], "50 M"),
              "Depth of field OFF / CINEMATICS / WHOLE GAME; Focus AUTO, THE CHARACTER, .. 50 M");
        CHECK(D && strstr(D->help, "as a real camera.\nCINEMATICS: cutscenes and cinematic cameras, sharp in play."),
              "Depth of field's help: the PC's about (%s)", D ? D->help : "");
    }
    /* dofhalf (FABLE-DOFHALF-DESIGN.md 7 F): DOF quality AUTO / QUARTER / HALF, the file's value its index, QUARTER by
     * default and out of range; greyed with the depth of field OFF; Left / Right held, Cross round; published; the
     * no-memory help while Half was refused */
    {
        static wf_page q;
        CHECK(q.dqual == WFD_QUAL_DEF && WFD_QUAL_DEF == 1, "DOF quality: QUARTER by default (%d)", q.dqual);
        for (int f = -2; f <= 4; f++)
        {
            wfd_set_qual(g, f);
            const int want = f >= 0 && f <= 2 ? f : WFD_QUAL_DEF;
            wf_publish(g);
            CHECK(g.dqual == want && wf_row_val(g, WF_R_DQUAL) == want && g_wf_live_dqual == want,
                  "DOF quality file %d: index %d, published %d (want %d)", f, g.dqual, g_wf_live_dqual, want);
        }
        wfd_set(g, 0, 100, 140, 0, 0, 30);
        wfd_set_qual(g, 1);
        wf_check_page(g, "dof OFF, quality");
        const md_item *Q = wf_it(WF_R_DQUAL);
        CHECK(Q && !strcmp(Q->label, "DOF quality") && Q->nvals == 3 && !strcmp(Q->vals[0], "AUTO") &&
                  !strcmp(Q->vals[1], "QUARTER") && !strcmp(Q->vals[2], "HALF") && Q->greyed && Q->help == WFD_H_OFF &&
                  !wf_press(g, WF_R_DQUAL, 1, false),
              "DOF quality AUTO / QUARTER / HALF, greyed with the depth of field OFF");
        wfd_set(g, 2, 100, 140, 0, 0, 30);
        wf_check_page(g, "dof ON, quality");
        Q = wf_it(WF_R_DQUAL);
        CHECK(Q && !Q->greyed && Q->help == WFD_H_QUAL && strstr(Q->help, "AUTO: HALF on a PS5 Pro"),
              "DOF quality open with the depth of field on, its help");
        CHECK(wf_press(g, WF_R_DQUAL, 1, false) && g.dqual == 2 && !wf_press(g, WF_R_DQUAL, 1, false) &&
                  wf_press(g, WF_R_DQUAL, -1, false) && wf_press(g, WF_R_DQUAL, -1, false) && g.dqual == 0 &&
                  !wf_press(g, WF_R_DQUAL, -1, false) && wf_press(g, WF_R_DQUAL, 0, true) && g.dqual == 1 &&
                  wf_press(g, WF_R_DQUAL, 0, true) && wf_press(g, WF_R_DQUAL, 0, true) && g.dqual == 0,
              "DOF quality: Right HALF held, Left AUTO held, Cross round");
        g_wd_half_now = -1;
        wf_check_page(g, "dof quality, no memory");
        Q = wf_it(WF_R_DQUAL);
        CHECK(Q && !Q->greyed && Q->help == WFD_H_QUAL_NOMEM, "DOF quality: the no-memory help while Half is refused");
        g_wd_half_now = 0;
        wfd_set_qual(g, WFD_QUAL_DEF);
        wf_publish(g);
    }
    /* Focus's file values, both ways */
    static const int FIN[][2] = {{0, 0},     {-1, 1},    {100, 2},  {150, 3}, {5000, 10}, {120, 2}, {130, 3},
                                 {1000, 7},  {99, 0},    {5001, 0}, {-2, 0},  {-100, 0},  {50, 0},  {2000, 9}};
    for (const auto &f : FIN)
    {
        wfd_set(g, 2, 100, 140, f[0], 0, 30);
        CHECK(g.dfocus == f[1], "Focus file %d: index %d (want %d)", f[0], g.dfocus, f[1]);
    }
    for (int i = 0; i < WFD_NFOCUS; i++)
    {
        wfd_set(g, 2, 100, 140, WFD_FOCUS_CM[i], 0, 30);
        CHECK(g.dfocus == i && wfd_focus_cm(g) == WFD_FOCUS_CM[i], "Focus %s: back to the file as %d", WFD_FOCUS_NAMES[i],
              wfd_focus_cm(g));
    }
    /* the other rows' files: out of the effect's range the default, else the nearest */
    wfd_set(g, 7, 0, 70, 0, 150, 5);
    CHECK(g.dfile == 0 && g.dscale == WFD_SCALE_DEF && g.dstop == 1 && g.dboost == 1 && g.dboostat == WFD_BOOSTAT_DEF,
          "files 7 / 0 / 70 / 150 / 5: OFF, 1, F/0.95, 1, 0.3 (%d %d %d %d %d)", g.dfile, g.dscale, g.dstop, g.dboost, g.dboostat);
    /* #21 D3: Depth of field's file is its index - 0 / 1 / 2 both ways, anything else OFF */
    for (int f = -2; f <= 4; f++)
    {
        wfd_set(g, f, 100, 140, 0, 0, 30);
        const int want = f >= 0 && f <= 2 ? f : 0;
        wf_publish(g);
        CHECK(g.dfile == want && wf_row_val(g, WF_R_DOF) == want && wfd_on(g) == (want != 0) && g_wf_live_dof == want,
              "Depth of field file %d: index %d, published %d (want %d)", f, g.dfile, g_wf_live_dof, want);
    }
    wfd_set(g, 2, 600, 0, 0, 600, 200);
    CHECK(wfd_on(g) && wfd_scale_x100(g) == 600 && wfd_stop_x100(g) == 0 && wfd_boost_x100(g) == 600 &&
              wfd_boostat_x100(g) == 200,
          "files 2 / 600 / 0 / 600 / 200 both ways");
    /* #21 D3: a Depth of field file of 1 (CINEMATICS ONLY) is active: shown CINEMATICS, the other five open as with 2
     * (Boost threshold greyed while Bokeh boost is OFF), published 1 */
    wfd_set(g, 1, 100, 140, 0, 0, 30);
    wf_check_page(g, "dof file 1");
    wf_publish(g);
    CHECK(g.dfile == 1 && wf_row_val(g, WF_R_DOF) == 1 && wfd_on(g) && !wf_it(WF_R_DOF)->greyed &&
              !wf_it(WF_R_DSCALE)->greyed && !wf_it(WF_R_DSTOP)->greyed && !wf_it(WF_R_DFOCUS)->greyed &&
              !wf_it(WF_R_DBOOST)->greyed && wf_it(WF_R_DBOOSTAT)->greyed && g_wf_live_dof == 1,
          "file 1: CINEMATICS, the others open as WHOLE GAME's, published 1 (%d)", g_wf_live_dof);
    CHECK(wf_press(g, WF_R_DSCALE, 1, false) && wf_press(g, WF_R_DSCALE, -1, false) && g.dscale == WFD_SCALE_DEF,
          "CINEMATICS: Amount of blur moves");
    /* the presses: Left / Right one value, held at the ends; Cross the next, round */
    CHECK(wf_press(g, WF_R_DOF, 1, false) && g.dfile == 2 && !wf_press(g, WF_R_DOF, 1, false) && g.dfile == 2 &&
              wf_press(g, WF_R_DOF, -1, false) && g.dfile == 1 && wf_press(g, WF_R_DOF, -1, false) && g.dfile == 0 &&
              !wf_press(g, WF_R_DOF, -1, false) && g.dfile == 0,
          "Depth of field: Right WHOLE GAME, held; Left CINEMATICS, OFF, held");
    CHECK(wf_press(g, WF_R_DOF, 0, true) && g.dfile == 1 && wf_press(g, WF_R_DOF, 0, true) && g.dfile == 2 &&
              wf_press(g, WF_R_DOF, 0, true) && g.dfile == 0 && wf_press(g, WF_R_DOF, 0, true) && g.dfile == 1,
          "Depth of field: Cross CINEMATICS, WHOLE GAME, OFF, round");
    wf_check_page(g, "dof CINEMATICS");
    wf_press(g, WF_R_DOF, 1, false);
    wf_check_page(g, "dof ON");
    CHECK(g.dfile == 2 && !wf_it(WF_R_DSCALE)->greyed && !wf_it(WF_R_DFOCUS)->greyed && wf_it(WF_R_DBOOSTAT)->greyed,
          "ON: the rows open, Boost threshold greyed while Bokeh boost is OFF");
    /* the presses: one value, held at the ends; Cross round */
    for (int k = 0; k < 12; k++)
        wf_press(g, WF_R_DSCALE, 1, false);
    CHECK(g.dscale == WFD_NSCALE - 1 && !wf_press(g, WF_R_DSCALE, 1, false) && wf_press(g, WF_R_DSCALE, 0, true) &&
              g.dscale == 0 && !wf_press(g, WF_R_DSCALE, -1, false),
          "Amount of blur: held at 6, Cross round to 0.5, held there");
    CHECK(wf_press(g, WF_R_DFOCUS, 1, false) && g.dfocus == WFD_FOCUS_CHAR && wfd_focus_cm(g) == -1, "Focus Right: THE CHARACTER");
    CHECK(wf_press(g, WF_R_DSTOP, -1, false) && g.dstop == 1 && wf_press(g, WF_R_DSTOP, -1, false) && g.dstop == 0 &&
              !wf_press(g, WF_R_DSTOP, -1, false),
          "Aperture Left: F/0.95, AS THE LENS, held");
    CHECK(wf_press(g, WF_R_DBOOST, 1, false) && g.dboost == 1 && wf_press(g, WF_R_DBOOSTAT, 1, false) && g.dboostat == 2,
          "Bokeh boost 1 opens Boost threshold: 0.5");
    wf_check_page(g, "dof, every row moved");
    wf_publish(g);
    CHECK(g_wf_live_dof == 2 && g_wf_live_dscale == 50 && g_wf_live_dstop == 0 && g_wf_live_dfocus == -1 &&
              g_wf_live_dboost == 100 && g_wf_live_dboostat == 50,
          "published: 2, 50, 0, -1, 100, 50 (%d %d %d %d %d %d)", g_wf_live_dof, g_wf_live_dscale, g_wf_live_dstop,
          g_wf_live_dfocus, g_wf_live_dboost, g_wf_live_dboostat);
    /* THE CHARACTER with no source for this game build: not greyed, AUTO said */
    for (int src = -1; src <= 1; src++)
    {
        g_wd_subj_ok = src;
        wf_check_page(g, "dof, THE CHARACTER");
        const md_item *F = wf_it(WF_R_DFOCUS);
        CHECK(F && !F->greyed && (src == 0) == (strstr(F->help, "not found in this game version") != nullptr),
              "THE CHARACTER, source %d: not greyed, the help %s", src, F ? F->help : "");
    }
    g_wd_subj_ok = 0;
    wf_press(g, WF_R_DFOCUS, 1, false); /* 1 M: the usual help again */
    wf_check_page(g, "dof, 1 M with no source");
    CHECK(wf_it(WF_R_DFOCUS) && !strstr(wf_it(WF_R_DFOCUS)->help, "not found"), "1 M: the usual help");
    g_wd_subj_ok = 1;
    /* Depth of field OFF: the five greyed, their values shown and kept */
    wf_press(g, WF_R_DOF, 0, true);
    wf_check_page(g, "dof OFF, values kept");
    CHECK(g.dfile == 0, "Cross from WHOLE GAME: OFF (%d)", g.dfile);
    CHECK(!wfd_on(g) && wf_it(WF_R_DFOCUS)->greyed && wf_it(WF_R_DFOCUS)->nvals == WFD_NFOCUS &&
              wf_row_val(g, WF_R_DFOCUS) == 2 && strstr(wf_it(WF_R_DSTOP)->help, "Depth of field is OFF") &&
              !wf_press(g, WF_R_DFOCUS, 1, false) && g.dfocus == 2,
          "OFF: Focus greyed at 1 M, no press");
    /* not made this session: all six greyed, one pill */
    g_wd_live_ok = 0;
    wf_check_page(g, "dof not made");
    for (int id = WF_R_DOF; id <= WF_R_DBOOSTAT; id++)
    {
        const md_item *I = wf_it(id);
        CHECK(I && I->greyed && I->nvals == 1 && !strcmp(I->vals[0], WFD_PILL_NONE) && strstr(I->help, "could not be made") &&
                  wf_row_val(g, id) == 0 && !wf_press(g, id, 1, false) && !wf_press(g, id, 0, true),
              "not made: row %d greyed, \"%s\", no press", id, I ? I->vals[0] : "");
    }
    CHECK(g.dfile == 0 && g.dfocus == 2, "not made: the picks kept");
    g_wd_live_ok = -1; /* not looked yet: as made */
    wf_check_page(g, "dof not looked yet");
    CHECK(!wf_it(WF_R_DOF)->greyed && wf_press(g, WF_R_DOF, 1, false), "not looked yet: the rows work");
    /* every row value of every row, OFF / CINEMATICS / WHOLE GAME, made and not: wf_check_page renders each row
     * selected (and checks every greyed rule, CINEMATICS as WHOLE GAME) */
    for (int made = -1; made <= 1; made++)
        for (int on = 0; on < WFD_NDOF; on++)
            for (int b = 0; b < WFD_NBOOST; b += WFD_NBOOST - 1)
                for (int f = 0; f < WFD_NFOCUS; f++)
                {
                    g_wd_live_ok = made;
                    wfd_set(g, on, WFD_SCALE_X100[f % WFD_NSCALE], WFD_STOP_X100[f % WFD_NSTOP], WFD_FOCUS_CM[f],
                            WFD_BOOST_X100[b], WFD_BOOSTAT_X100[f % WFD_NBOOSTAT]);
                    char w[96];
                    snprintf(w, sizeof(w), "dof made %d on %d boost %d focus %d", made, on, b, f);
                    wf_check_page(g, w);
                }
    /* back to the build's state for the other tests */
    g_wf_caps = WF_CAPS;
    g_wl_live_ok = -1;
    g_wd_live_ok = -1;
    g_wd_subj_ok = -1;
    wf_fill(g, 0, "");
    wf_publish(g);
}
/* #21 D4 (THIET-KE-PCTAB-1217.md 3.1 / 3.4, Q5: the PC's rule): a lens picked where none ran, with the depth of field
 * OFF, sets CINEMATICS ONLY (file 1) - by the ViceFX rows (wf_press: Lens, All lenses; Cross, Left, Right) and by the
 * tab's pick (stab.inc stab_lens_pick: its lens set, then wfl_dof_apply, as here). Both ways: never without the cap or
 * with the objects refused, never for a lens changed to another, the lens going OFF, the lens's other rows, a lens
 * not in the list, or a depth of field already on (CINEMATICS kept, WHOLE GAME kept) */
static void test_wfl_dof(void)
{
    static wf_page g;
    wf_fill(g, 72, "Cine Natural");
    wfl_fill(g, WFL_T_LIST, WFL_T_SHORT);
    g_wl_live_ok = 1;
    g_wd_live_ok = 1;
    g_wf_caps = WF_CAP_LENS | WF_CAP_DOF;
    auto off = [&](int dof) { /* lens 7 kept OFF, the depth of field's file dof */
        wfl_set(g, -7, 100, 100);
        wfd_set(g, dof, 100, 0, 0, 0, 30);
    };
    static const struct
    {
        int row, d;
        bool cross;
        const char *what;
    } P[] = {{WF_R_LENS, 0, true, "Lens Cross"},
             {WF_R_LENS, 1, false, "Lens Right"},
             {WF_R_LENS, -1, false, "Lens Left"},
             {WF_R_LENSALL, 0, true, "All lenses Cross"},
             {WF_R_LENSALL, 1, false, "All lenses Right"},
             {WF_R_LENSALL, -1, false, "All lenses Left"}};
    for (const auto &q : P)
    {
        off(0);
        CHECK(wfl_live(g) == 0 && wf_press(g, q.row, q.d, q.cross) && wfl_live(g) > 0 && g.dfile == WFD_DOF_CINE,
              "%s from OFF, the depth of field OFF: lens %d, CINEMATICS ONLY (%d)", q.what, wfl_live(g), g.dfile);
        wf_check_page(g, q.what);
        wf_publish(g);
        CHECK(wf_row_val(g, WF_R_DOF) == WFD_DOF_CINE && wf_it(WF_R_DSCALE) && !wf_it(WF_R_DSCALE)->greyed &&
                  g_wf_live_dof == WFD_DOF_CINE,
              "%s: the row shows CINEMATICS, its rows open, published 1 (%d)", q.what, g_wf_live_dof);
        for (int dof = 1; dof <= 2; dof++)
        {
            off(dof);
            CHECK(wf_press(g, q.row, q.d, q.cross) && wfl_live(g) > 0 && g.dfile == dof,
                  "%s from OFF, the depth of field %d already: kept (%d)", q.what, dof, g.dfile);
        }
    }
    /* a lens that runs, changed or turned OFF; the lens's other rows; then back ON */
    off(0);
    wfl_set(g, 7, 100, 100);
    CHECK(wf_press(g, WF_R_LENS, 1, false) && wfl_live(g) > 0 && wfl_live(g) != 7 && g.dfile == 0 &&
              wf_press(g, WF_R_LENSALL, -1, false) && wfl_live(g) > 0 && g.dfile == 0,
          "a lens changed to another: the depth of field stays OFF (%d)", g.dfile);
    CHECK(wf_press(g, WF_R_LENS, 0, true) && wfl_live(g) == 0 && g.dfile == 0, "the lens OFF: nothing (%d)", g.dfile);
    CHECK(wf_press(g, WF_R_ANA, 1, false) && wf_press(g, WF_R_AMT, -1, false) && wfl_live(g) == 0 && g.dfile == 0,
          "Anamorphic, Lens amount with the lens OFF: nothing (%d)", g.dfile);
    CHECK(wf_press(g, WF_R_LENS, 0, true) && wfl_live(g) > 0 && g.dfile == WFD_DOF_CINE, "back ON: CINEMATICS ONLY (%d)",
          g.dfile);
    CHECK(wf_press(g, WF_R_LENS, 0, true) && wfl_live(g) == 0 && g.dfile == WFD_DOF_CINE,
          "the lens OFF again: CINEMATICS ONLY stays (%d)", g.dfile);
    CHECK(wf_press(g, WF_R_DOF, -1, false) && g.dfile == 0 && wf_press(g, WF_R_ANA, 1, false) && g.dfile == 0,
          "the depth of field OFF by hand, a lens row pressed with no lens running: stays OFF");
    /* the conditions: the cap and the objects not refused (as the rows shown / the tab's list) - by the ViceFX row and
     * by the tab's way (its lens set, then wfl_dof_apply with the lens that ran before) */
    for (int made = -1; made <= 1; made++)
        for (int cap = 0; cap <= 1; cap++)
        {
            g_wd_live_ok = made;
            g_wf_caps = WF_CAP_LENS | (cap ? WF_CAP_DOF : 0u);
            const int want = cap && made != 0 ? WFD_DOF_CINE : 0;
            off(0);
            CHECK(wf_press(g, WF_R_LENS, 0, true) && wfl_live(g) == 7 && g.dfile == want,
                  "the ViceFX row, cap %d, objects %d: the depth of field %d (want %d)", cap, made, g.dfile, want);
            off(0);
            const int live0 = wfl_live(g);
            g.lnum = 2, g.lon = true; /* stab_lens_pick's set */
            const bool ch = wfl_dof_apply(g, live0);
            CHECK(ch == (want != 0) && g.dfile == want, "the tab's pick, cap %d, objects %d: changed %d, %d (want %d)", cap,
                  made, ch, g.dfile, want);
        }
    g_wf_caps = WF_CAP_LENS | WF_CAP_DOF;
    g_wd_live_ok = 1;
    g.dfile = 0, g.lnum = 2, g.lon = true;
    CHECK(!wfl_dof_apply(g, 7) && g.dfile == 0, "the tab: a lens where one ran: nothing");
    g.lon = false;
    CHECK(!wfl_dof_apply(g, 0) && g.dfile == 0, "the tab: none before, none after (OFF picked): nothing");
    g.lon = true, g.dfile = WFD_DOF_ON;
    CHECK(!wfl_dof_apply(g, 0) && g.dfile == WFD_DOF_ON, "the tab: WHOLE GAME kept");
    g.dfile = 0, g.lnum = 99;
    CHECK(wfl_live(g) == 0 && !wfl_dof_apply(g, 0) && g.dfile == 0, "a lens not in the list does not run: nothing");
    /* back to the build's state for the other tests */
    g_wf_caps = WF_CAPS;
    g_wl_live_ok = -1;
    g_wd_live_ok = -1;
    wf_fill(g, 0, "");
    wf_publish(g);
}
/* LENSFX's rows (commit 4, THIET-KE-LENSFX-1217.md 8.1): ADVANCED · EXTRA behind WF_CAP_VIG / WF_CAP_GEO, the PC's
 * values and order, the files' values both ways, the presses, never greyed (no films too), what is published */
static void test_wf_extra(void)
{
    static wf_page g;
    wf_fill(g, 72, "Cine Natural");
    CHECK((WF_CAPS & WF_CAP_VIG) && (WF_CAPS & WF_CAP_GEO) && WF_CAP_VIG == 0x40u && WF_CAP_GEO == 0x80u,
          "WF_CAPS has LENSFX's two caps");
    CHECK(WFX_CA_X100[WFX_NCA - 1] == WX_CA_MAX && WFX_VIG_X100[WFX_NVIG - 1] == WX_VIG_MAX &&
              WFX_NATVIG_X100[WFX_NNATVIG - 1] == WX_NATVIG_MAX && WFX_RADIAL_X100[WFX_NRADIAL - 1] == WX_RADIAL_MAX &&
              WFX_DISTORT_X100[WFX_NDISTORT - 1] == WX_DISTORT_MAX,
          "the rows' largest values are wx_fx.h's caps");
    /* caps 0: no row, an empty page Square skips, a press does nothing, 0 published */
    for (uint32_t caps : {0u, WF_CAP_LENS | WF_CAP_DOF})
    {
        g_wf_caps = caps;
        wfx_set(g, 100, 30, 50, 25, 6);
        wf_check_page(g, "extra, no caps");
        CHECK(g_wf_pg[WF_PG_WX].n == 2 && wf_row_of(MD_WX, WF_R_SSTR) == 0 && wf_row_of(MD_WX, WF_R_SCOL) == 1,
              "caps %#x: ADVANCED EXTRA the streak's two rows alone (%d rows; P14)", caps, g_wf_pg[WF_PG_WX].n);
        int tp = -9, tr = -9;
        CHECK(wf_nav(g, MD_WL, 0, true, false, &tp, &tr) == 1 && tp == MD_WX,
              "caps %#x: Square on ADVANCED LENS: ADVANCED EXTRA, the streak's rows (%d)", caps, tp);
        for (int id = WF_R_XCA; id <= WF_R_XDISTORT; id++)
            CHECK(!wf_press(g, id, 1, false) && !wf_press(g, id, 0, true), "caps %#x: row %d's press does nothing", caps, id);
        wf_publish(g);
        CHECK(g_wf_live_xca == 0 && g_wf_live_xvig == 0 && g_wf_live_xnatvig == 0 && g_wf_live_xradial == 0 &&
                  g_wf_live_xdistort == 0,
              "caps %#x: nothing published", caps);
    }
    /* one cap: its rows alone */
    g_wf_caps = WF_CAP_VIG;
    wf_check_page(g, "extra, vignettes");
    CHECK(g_wf_pg[WF_PG_WX].n == 4 && wf_row_of(MD_WX, WF_R_XVIG) == 2 && wf_row_of(MD_WX, WF_R_XNATVIG) == 3,
          "WF_CAP_VIG: Lens vignette 2, Natural vignetting 3 (after the streak's two)");
    wf_publish(g);
    CHECK(g_wf_live_xvig == 30 && g_wf_live_xnatvig == 50 && g_wf_live_xca == 0 && g_wf_live_xdistort == 0,
          "WF_CAP_VIG: the vignettes published, the rest 0");
    g_wf_caps = WF_CAP_GEO;
    wf_check_page(g, "extra, geometry");
    CHECK(g_wf_pg[WF_PG_WX].n == 5 && wf_row_of(MD_WX, WF_R_XCA) == 2 && wf_row_of(MD_WX, WF_R_XRADIAL) == 3 &&
              wf_row_of(MD_WX, WF_R_XDISTORT) == 4,
          "WF_CAP_GEO: Chromatic aberration 2, Radial blur 3, Barrel distortion 4");
    /* both: the PC's order, the labels and values */
    g_wf_caps = WF_CAPS;
    wf_check_page(g, "extra");
    CHECK(g_wf_pg[WF_PG_WX].n == 9 && wf_row_of(MD_WX, WF_R_SSTR) == 0 && wf_row_of(MD_WX, WF_R_SCOL) == 1 &&
              wf_row_of(MD_WX, WF_R_XCA) == 2 && wf_row_of(MD_WX, WF_R_XSOFT) == 3 && wf_row_of(MD_WX, WF_R_XVIG) == 4 &&
              wf_row_of(MD_WX, WF_R_XNATVIG) == 5 && wf_row_of(MD_WX, WF_R_XRADIAL) == 6 &&
              wf_row_of(MD_WX, WF_R_XDISTORT) == 7 && wf_row_of(MD_WX, WF_R_EV) == 8,
          "ADVANCED EXTRA: the PC's order, Streak strength and colour first, Lens softness after the aberration, "
          "Exposure (EV) last (O17), 9 rows");
    /* softlens (THIET-KE-SOFTLENS-1218.md 6.1, 8 C2): Lens softness - its cap, label, values, files, presses, publish */
    {
        CHECK((WF_CAPS & WF_CAP_SOFT) && WF_CAP_SOFT == 0x1000u && WFX_SOFT_X100[WFX_NSOFT - 1] == WX_SOFT_MAX &&
                  wfx_row(WF_R_XSOFT) && wfx_cap(WF_R_XSOFT) == WF_CAP_SOFT,
              "WF_CAPS has WF_CAP_SOFT; its largest value is wx_fx.h's cap");
        const md_item *S = wf_it(WF_R_XSOFT);
        CHECK(S && !strcmp(S->label, "Lens softness") && S->nvals == 6 && !strcmp(S->vals[0], "OFF") &&
                  !strcmp(S->vals[1], "0.08") && !strcmp(S->vals[2], "0.10") && !strcmp(S->vals[3], "0.12") &&
                  !strcmp(S->vals[4], "0.15") && !strcmp(S->vals[5], "0.18") && !strcmp(S->icon, "\u2248"),
              "Lens softness: the PC's six values, OFF first");
        static const int SIN[][2] = {{0, 0}, {8, 1}, {10, 2}, {12, 3}, {15, 4}, {18, 5}, {11, 2}, {99, 5}, {-1, 0}, {13, 3}};
        for (const auto &f : SIN)
        {
            wfx_set(g, 0, 0, 0, 0, 0, f[0]);
            CHECK(g.xsoft == f[1] && wf_row_val(g, WF_R_XSOFT) == f[1], "softness file %d: index %d (want %d)", f[0], g.xsoft,
                  f[1]);
        }
        for (int i = 0; i < WFX_NSOFT; i++)
        {
            wfx_set(g, 0, 0, 0, 0, 0, WFX_SOFT_X100[i]);
            CHECK(wfx_x100(g, WF_R_XSOFT) == WFX_SOFT_X100[i], "softness %d both ways", WFX_SOFT_X100[i]);
        }
        wfx_set(g, 0, 0, 0, 0, 0, 0);
        CHECK(!wf_press(g, WF_R_XSOFT, -1, false) && g.xsoft == 0, "softness: Left at OFF, no change");
        for (int k = 1; k < WFX_NSOFT; k++)
            CHECK(wf_press(g, WF_R_XSOFT, 1, false) && g.xsoft == k, "softness Right: %d", k);
        CHECK(!wf_press(g, WF_R_XSOFT, 1, false) && wf_press(g, WF_R_XSOFT, 0, true) && g.xsoft == 0,
              "softness: held at 0.18, Cross round to OFF");
        wfx_set(g, 0, 0, 0, 0, 0, 12);
        wf_publish(g);
        CHECK(g_wf_live_xsoft == 12 && g_wf_live_xca == 0, "softness 0.12 published");
        g_wf_caps = WF_CAP_SOFT;
        wf_check_page(g, "extra, softness alone");
        CHECK(g_wf_pg[WF_PG_WX].n == 3 && wf_row_of(MD_WX, WF_R_XSOFT) == 2, "WF_CAP_SOFT alone: after the streak's two");
        g_wf_caps = WF_CAP_VIG | WF_CAP_GEO;
        wf_check_page(g, "extra, no softness");
        wf_publish(g);
        CHECK(wf_row_of(MD_WX, WF_R_XSOFT) < 0 && g_wf_live_xsoft == 0 && !wf_press(g, WF_R_XSOFT, 1, false),
              "without WF_CAP_SOFT: no row, 0 published, a press does nothing");
        g_wf_caps = WF_CAPS;
        wfx_set(g, 0, 0, 0, 0, 0, 0);
        wf_check_page(g, "extra");
    }
    {
        const md_item *A = wf_it(WF_R_XCA), *V = wf_it(WF_R_XVIG), *N = wf_it(WF_R_XNATVIG), *R = wf_it(WF_R_XRADIAL),
                      *D = wf_it(WF_R_XDISTORT);
        int pg = -1;
        CHECK(A && V && N && R && D && wf_it(WF_R_XCA, &pg) && pg == MD_WX, "every LENSFX row on ADVANCED EXTRA");
        if (A && V && N && R && D)
            CHECK(!strcmp(A->label, "Chromatic aberration") && A->nvals == 5 && !strcmp(A->vals[0], "OFF") &&
                      !strcmp(A->vals[4], "2") && !strcmp(V->label, "Lens vignette") && V->nvals == 5 &&
                      !strcmp(V->vals[1], "0.25") && !strcmp(V->vals[4], "0.45") && !strcmp(N->label, "Natural vignetting") &&
                      N->nvals == 3 && !strcmp(N->vals[2], "1") && !strcmp(R->label, "Radial blur") && R->nvals == 4 &&
                      !strcmp(R->vals[3], "0.5") && !strcmp(D->label, "Barrel distortion") && D->nvals == 4 &&
                      !strcmp(D->vals[1], "0.03") && !strcmp(D->vals[3], "0.1") && !strcmp(A->icon, "\u25c8") &&
                      !strcmp(V->icon, "\u25c9") && !strcmp(N->icon, "\u2726") && !strcmp(R->icon, "\u224b") &&
                      !strcmp(D->icon, "\u25a3"),
                  "the labels, icons and values (design 2-6)");
    }
    /* the files' values -> indexes: the nearest (past the largest the largest, as wx_clamp); below 0 OFF */
    static const int FIN[][6] = {{0, 0, 0, 0, 0, 0},       {100, 3, 30, 2, 50, 1},   {200, 4, 45, 4, 100, 2},
                                 {30, 1, 28, 2, 80, 2},    {-5, 0, -1, 0, -100, 0},  {201, 4, 46, 4, 101, 2},
                                 {60, 2, 33, 3, 49, 1}};
    for (const auto &f : FIN)
    {
        wfx_set(g, f[0], f[2], f[4], 0, 0);
        CHECK(g.xca == f[1] && g.xvig == f[3] && g.xnatvig == f[5], "files %d %d %d: %d %d %d (want %d %d %d)", f[0], f[2],
              f[4], g.xca, g.xvig, g.xnatvig, f[1], f[3], f[5]);
    }
    wfx_set(g, 0, 0, 0, 10, 3);
    CHECK(g.xradial == 1 && g.xdistort == 1 && wfx_x100(g, WF_R_XRADIAL) == 10 && wfx_x100(g, WF_R_XDISTORT) == 3,
          "Radial 0.1, Barrel 0.03 both ways");
    for (int id = WF_R_XCA; id <= WF_R_XDISTORT; id++) /* every value both ways */
    {
        const int *x = nullptr;
        int n = 0;
        wfx_idx(g, id, &x, &n);
        for (int i = 0; i < n; i++)
        {
            int in[5] = {0, 0, 0, 0, 0};
            in[id - WF_R_XCA] = x[i];
            wfx_set(g, in[0], in[1], in[2], in[3], in[4]);
            CHECK(wf_row_val(g, id) == i && wfx_x100(g, id) == x[i], "row %d value %d both ways", id, x[i]);
        }
    }
    /* presses: Right / Left held at the ends, Cross round; published */
    wfx_set(g, 0, 0, 0, 0, 0);
    CHECK(!wf_press(g, WF_R_XCA, -1, false) && g.xca == 0, "Left at OFF: no change");
    for (int k = 1; k < WFX_NCA; k++)
        CHECK(wf_press(g, WF_R_XCA, 1, false) && g.xca == k, "Right: %d", k);
    CHECK(!wf_press(g, WF_R_XCA, 1, false) && g.xca == WFX_NCA - 1, "Right at the end: held");
    CHECK(wf_press(g, WF_R_XCA, 0, true) && g.xca == 0, "Cross at the end: round to OFF");
    CHECK(wf_press(g, WF_R_XNATVIG, 0, true) && wf_press(g, WF_R_XNATVIG, 0, true) && g.xnatvig == 2 &&
              wf_press(g, WF_R_XVIG, 1, false) && wf_press(g, WF_R_XRADIAL, 1, false) &&
              wf_press(g, WF_R_XDISTORT, 1, false) && wf_press(g, WF_R_XCA, 1, false),
          "the other rows press");
    wf_publish(g);
    CHECK(g_wf_live_xca == 25 && g_wf_live_xvig == 25 && g_wf_live_xnatvig == 100 && g_wf_live_xradial == 10 &&
              g_wf_live_xdistort == 3,
          "published x 100: %d %d %d %d %d", g_wf_live_xca, g_wf_live_xvig, g_wf_live_xnatvig, g_wf_live_xradial,
          g_wf_live_xdistort);
    /* no films: the film's rows greyed, LENSFX's not, and they still press */
    wf_fill(g, 0, "");
    wf_check_page(g, "extra, no films.json");
    CHECK(wf_press(g, WF_R_XVIG, 1, false), "no films: Lens vignette presses");
    /* every value of every row drawn (md_render through wf_check_page) */
    for (int v = 0; v < WFX_NCA; v++)
    {
        wfx_set(g, WFX_CA_X100[v], WFX_VIG_X100[v], WFX_NATVIG_X100[v % WFX_NNATVIG], WFX_RADIAL_X100[v % WFX_NRADIAL],
                WFX_DISTORT_X100[v % WFX_NDISTORT]);
        wf_check_page(g, "extra, values");
    }
    /* back to the build's state for the other tests */
    g_wf_caps = WF_CAPS;
    wf_fill(g, 0, "");
    wf_publish(g);
}
/* car gloss's rows (O7 / O9, notes-2 FABLE-CGROWS-DESIGN.md 2, 3): ADVANCED · CARS behind WF_CAP_CARS (not in this
 * test's WF_CAPS: CG_HAVE 0 without cargloss.inc), the PC's words and order, never greyed by films; the five's presses
 * and thousandths, the rows file's values both ways; the mode row an ask (a new word each press, even to the same
 * mode), greyed by the worker's flags; what is published */
static void test_wf_cars(void)
{
    static wf_page g;
    wf_fill(g, 72, "Cine Natural");
    CHECK(!CG_HAVE && (WF_CAPS & WF_CAP_CARS) == 0u && WF_CAP_CARS == 0x200u &&
              (WF_CAP_CARS & (WF_CAP_LENS | WF_CAP_DOF | WF_CAP_HALSTR | WF_CAP_INPUT | WF_CAP_MIST | WF_CAP_VIG |
                              WF_CAP_GEO | WF_CAP_LENSPIC)) == 0u,
          "WF_CAP_CARS: its own bit, only where cargloss.inc is compiled");
    /* no cap: an empty page Square skips, presses do nothing, -1 published */
    g_wf_caps = WF_CAPS;
    wf_check_page(g, "cars, no cap");
    {
        int tp = -9, tr = -9;
        CHECK(g_wf_pg[WF_PG_WC].n == 0 && wf_nav(g, MD_WX, 0, true, false, &tp, &tr) == 1 && tp == MD_WF,
              "no WF_CAP_CARS: no car row, Square on ADVANCED EXTRA: WINDYLIGHTING (%d)", tp);
    }
    CHECK(!wf_press(g, WF_R_CGAMT, 1, false) && g.cgamt == 0, "no cap: Gloss amount does not press");
    wf_publish(g);
    CHECK(g_wf_live_cg[0] == -1 && g_wf_live_cg[4] == -1, "no cap: -1 published");
    /* the cap: six rows in the PC's order, after ADVANCED EXTRA */
    g_wf_caps = WF_CAPS | WF_CAP_CARS;
    wf_check_page(g, "cars");
    CHECK(g_wf_pg[WF_PG_WC].n == 7 && wf_row_of(MD_WC, WF_R_CGPRESET) == 0 && wf_row_of(MD_WC, WF_R_CGMODE) == 1 &&
              wf_row_of(MD_WC, WF_R_CGAMT) == 2 && wf_row_of(MD_WC, WF_R_CGSMOOTH) == 3 &&
              wf_row_of(MD_WC, WF_R_CGFRES) == 4 && wf_row_of(MD_WC, WF_R_CGMETAL) == 5 &&
              wf_row_of(MD_WC, WF_R_CGREACH) == 6,
          "ADVANCED CARS: the PC's order, 7 rows (%d)", g_wf_pg[WF_PG_WC].n);
    {
        int tp = -9, tr = -9;
        CHECK(wf_nav(g, MD_WX, 0, true, false, &tp, &tr) == 1 && tp == MD_WC &&
                  wf_nav(g, MD_WC, 0, true, false, &tp, &tr) == 1 && tp == MD_WF,
              "Square: ADVANCED EXTRA, ADVANCED CARS, WINDYLIGHTING");
        const md_item *M = wf_it(WF_R_CGMODE), *A = wf_it(WF_R_CGAMT), *S = wf_it(WF_R_CGSMOOTH), *F = wf_it(WF_R_CGFRES),
                      *T = wf_it(WF_R_CGMETAL), *R = wf_it(WF_R_CGREACH);
        CHECK(M && A && S && F && T && R, "every car row on ADVANCED CARS");
        if (M && A && S && F && T && R)
            CHECK(!strcmp(M->label, "Glossy cars") && M->nvals == 4 && !strcmp(A->label, "Gloss amount") && A->nvals == 5 &&
                      !strcmp(S->label, "Sharpness") && S->nvals == 6 && !strcmp(F->label, "Fresnel") &&
                      F->nvals == 8 && !strcmp(T->label, "Metallic") && T->nvals == 7 && !strcmp(R->label, "Reach") &&
                      R->nvals == 5 && !strcmp(S->vals[5], "0.99") && !strcmp(F->vals[1], "0.04") &&
                      !strcmp(R->vals[1], "GLOSSY ONLY") && !M->greyed && !A->greyed && strstr(M->help, "R3 + D-pad Up"),
                  "the car rows' labels, counts and words");
    }
    /* the five: Left / Right held at the ends, Cross round; thousandths; the file's values both ways */
    const int none[5] = {-1, -1, -1, -1, -1};
    wfc_set(g, none);
    CHECK(g.cgamt == 0 && g.cgreach == 0 && wfc_x1000(g, WF_R_CGAMT) == -1 && wfc_x1000(g, WF_R_CGREACH) == -1,
          "-1: As the mode");
    CHECK(!wf_press(g, WF_R_CGAMT, -1, false) && g.cgamt == 0, "Left at As the mode: held");
    for (int k = 1; k < WFC_NAMT; k++)
        CHECK(wf_press(g, WF_R_CGAMT, 1, false) && g.cgamt == k, "Gloss amount Right: %d", k);
    CHECK(!wf_press(g, WF_R_CGAMT, 1, false) && wfc_x1000(g, WF_R_CGAMT) == 1000, "Right at 100 %%: held");
    CHECK(wf_press(g, WF_R_CGAMT, 0, true) && g.cgamt == 0, "Cross at the end: round to As the mode");
    CHECK(!wf_press(g, WF_R_CGMODE, 1, false) && !wfc_press(g, WF_R_CGMODE, 1, false), "the mode row: not wf_press's");
    const int pc[5] = {1000, 990, 160, 450, 200}; /* the PC's Mirror-ish picks; 450 -> the nearest 0.4 */
    wfc_set(g, pc);
    CHECK(wfc_x1000(g, WF_R_CGAMT) == 1000 && wfc_x1000(g, WF_R_CGSMOOTH) == 990 && wfc_x1000(g, WF_R_CGFRES) == 160 &&
              (wfc_x1000(g, WF_R_CGMETAL) == 400 || wfc_x1000(g, WF_R_CGMETAL) == 600) &&
              wfc_x1000(g, WF_R_CGREACH) == 200,
          "the file's values to the nearest pick: %d %d %d %d %d", wfc_x1000(g, WF_R_CGAMT), wfc_x1000(g, WF_R_CGSMOOTH),
          wfc_x1000(g, WF_R_CGFRES), wfc_x1000(g, WF_R_CGMETAL), wfc_x1000(g, WF_R_CGREACH));
    for (int r = WF_R_CGAMT; r <= WF_R_CGREACH; r++)
    {
        const int *x = nullptr;
        int n = 0;
        (void)wfc_idx(g, r, &x, &n);
        for (int v = 0; v < n; v++)
        {
            int in[5] = {-1, -1, -1, -1, -1};
            in[r - WF_R_CGAMT] = x[v];
            wfc_set(g, in);
            CHECK(wfc_x1000(g, r) == x[v], "row %d value %d: the file's value round trip", r, v);
            wf_check_page(g, "cars, values");
        }
    }
    wfc_set(g, pc);
    wf_publish(g);
    CHECK(g_wf_live_cg[0] == 1000 && g_wf_live_cg[1] == 990 && g_wf_live_cg[2] == 160 && g_wf_live_cg[4] == 200,
          "published thousandths");
    /* the mode row: an ask, a new word each time; held at the ends; greyed (no press) by the kill switch / no state */
    g.cgmode = 0, g.cgask = 0, g.cgflags = 0;
    CHECK(!wfc_mode_press(g, -1, false) && g.cgask == 0, "Left at Off: no ask");
    CHECK(wfc_mode_press(g, 1, false) && g.cgmode == 1 && g.cgask == ((1u << 2) | 1u), "Right: Glossy asked (%#x)", g.cgask);
    const uint32_t a1 = g.cgask;
    wf_publish(g);
    CHECK(g_wf_live_cgask == a1, "the ask published");
    wf_publish(g);
    CHECK(g_wf_live_cgask == a1, "a publish for another row is no new ask");
    wfc_mode_ask(g, 1);
    CHECK(g.cgask != a1 && (g.cgask & 3u) == 1u, "the same mode asked again: a new word");
    CHECK(wfc_mode_press(g, 0, true) && wfc_mode_press(g, 0, true) && g.cgmode == 3 && !wfc_mode_press(g, 1, false) &&
              wfc_mode_press(g, 0, true) && g.cgmode == 0,
          "Cross round: Very glossy, Mirror, Off; Right at Mirror held");
    for (int fl : {(int)WFC_VF_KILL, (int)WFC_VF_NOSTATE})
    {
        g.cgflags = fl;
        const uint32_t a0 = g.cgask;
        CHECK(!wfc_mode_press(g, 1, false) && g.cgask == a0, "flags %#x: the mode row does not ask", fl);
        wf_check_page(g, "cars, greyed");
        const md_item *M = wf_it(WF_R_CGMODE), *A = wf_it(WF_R_CGAMT);
        CHECK(M && M->greyed && A && !A->greyed && strstr(M->help, fl == (int)WFC_VF_KILL ? "cargloss-off" : "could not start"),
              "flags %#x: the mode row greyed with why, the five not", fl);
    }
    g.cgflags = WFC_VF_PARAMS;
    wf_check_page(g, "cars, params");
    {
        const md_item *M = wf_it(WF_R_CGMODE), *A = wf_it(WF_R_CGAMT), *R = wf_it(WF_R_CGREACH);
        CHECK(M && !M->greyed && A && A->greyed && R && R->greyed && strstr(A->help, "params"),
              "the params file: the five greyed (its numbers win), the mode row not");
    }
    CHECK(wf_press(g, WF_R_CGAMT, -1, false) || wf_press(g, WF_R_CGAMT, 1, false), "greyed by params: kept, still presses");
    /* Car preset (FABLE-CARPRESET-DESIGN.md 5, 8): derived, picks, the grey rule, the own-number pills */
    g.cgflags = 0, g.cgmode = 0, g.cgbase = 1;
    wfc_set(g, none);
    wf_check_page(g, "cars, preset Off");
    {
        const md_item *P = wf_it(WF_R_CGPRESET), *M = wf_it(WF_R_CGMODE), *A = wf_it(WF_R_CGAMT);
        CHECK(P && !strcmp(P->label, "Car preset") && P->nvals == 6 && !strcmp(P->vals[0], "OFF") &&
                  !strcmp(P->vals[1], "GLOSSY") && !strcmp(P->vals[4], "INI") && !strcmp(P->vals[5], "CUSTOM") &&
                  wf_row_val(g, WF_R_CGPRESET) == CG_PICK_OFF && !P->greyed && M && !strcmp(M->vals[3], "MIRROR") &&
                  A && !strcmp(A->vals[0], "AS THE MODE"),
              "Car preset: Off, six pills; the mode row the first four; Off: AS THE MODE");
    }
    CHECK(!wfc_pick_press(g, -1, false) && wfc_pick_press(g, 1, false) && g.cgmode == 1 && (g.cgask & 3u) == 1u &&
              g.cgbase == 0 && wfc_pick(g) == CG_PICK_GLOSSY,
          "Right from Off: Glossy asked, base menu");
    wf_check_page(g, "cars, preset Glossy");
    {
        const md_item *A = wf_it(WF_R_CGAMT), *S = wf_it(WF_R_CGSMOOTH), *F = wf_it(WF_R_CGFRES), *R = wf_it(WF_R_CGREACH);
        CHECK(A && !strcmp(A->vals[0], "85 %") && S && !strcmp(S->vals[0], "0.94") && F && !strcmp(F->vals[0], "0.1") && R &&
                  !strcmp(R->vals[0], "0.3") && !strcmp(A->vals[1], "25 %"),
              "Glossy: the preset's own numbers in the As the mode pills (%s %s %s %s)", A ? A->vals[0] : "",
              S ? S->vals[0] : "", F ? F->vals[0] : "", R ? R->vals[0] : "");
    }
    CHECK(wf_press(g, WF_R_CGSMOOTH, 1, false) && wfc_pick(g) == CG_PICK_CUSTOM, "a row changed: Custom");
    CHECK(wf_press(g, WF_R_CGSMOOTH, 1, false) && wf_press(g, WF_R_CGSMOOTH, 1, false) &&
              wfc_x1000(g, WF_R_CGSMOOTH) == 940 && wfc_pick(g) == CG_PICK_GLOSSY,
          "the row at the preset's own 0.94: Glossy again");
    (void)wf_press(g, WF_R_CGSMOOTH, 1, false);
    CHECK(wfc_pick(g) == CG_PICK_CUSTOM && !wfc_pick_press(g, 1, false) && wfc_pick_press(g, -1, false) &&
              g.cgmode == 3 && g.cgsmooth == 0 && wfc_pick(g) == CG_PICK_MIRROR,
          "Custom on Glossy: Right held (the last), Left Mirror with the five back to its own");
    CHECK(wfc_pick_press(g, -1, false) && g.cgmode == 2 && wfc_pick(g) == CG_PICK_VERY, "Left: Very glossy");
    CHECK(wfc_pick_press(g, 1, false) && wfc_pick(g) == CG_PICK_MIRROR && !wfc_pick_press(g, 1, false),
          "Right at Mirror without an ini or Custom: held");
    (void)wf_press(g, WF_R_CGMETAL, 1, false);
    CHECK(wfc_pick(g) == CG_PICK_CUSTOM && !wfc_pick_press(g, 1, false) && wfc_pick_press(g, -1, false) &&
              wfc_pick(g) == CG_PICK_MIRROR && g.cgmetal == 0,
          "Custom: Right held; Left Mirror resets the rows");
    (void)wf_press(g, WF_R_CGMETAL, 1, false);
    const uint32_t ak = g.cgask;
    CHECK(wfc_pick_press(g, 0, true) && wfc_pick(g) == CG_PICK_OFF && g.cgmetal != 0 && g.cgask != ak && g.cgmode == 0,
          "Cross from Custom: Off, rows kept");
    /* INI: the worker's flags say the ini has keys for mode 2 */
    g.cgflags = 0x200;
    g.cgbase = 1;
    CHECK(wfc_pick_set(g, CG_PICK_INI) && g.cgmode == 2 && g.cgbase == 1 && wfc_pick(g) == CG_PICK_INI,
          "INI: the ini's mode asked, base ini");
    wf_check_page(g, "cars, INI");
    {
        const md_item *P = wf_it(WF_R_CGPRESET), *A = wf_it(WF_R_CGAMT);
        CHECK(P && !strcmp(P->vals[wf_row_val(g, WF_R_CGPRESET)], "INI") && A && A->greyed && strstr(A->help, "ini") &&
                  !strcmp(A->vals[0], "AS THE MODE"),
              "INI: the five greyed with why, no own pill");
    }
    CHECK(wf_press(g, WF_R_CGMETAL, 1, false) && g.cgbase == 0 && wfc_pick(g) == CG_PICK_CUSTOM, "a row under INI: Custom");
    CHECK(wfc_pick_set(g, CG_PICK_INI) && wfc_pick(g) == CG_PICK_INI && !wfc_pick_set(g, CG_PICK_PARAMS),
          "INI picked back; Params file never picked");
    /* Params file: shown, greyed, no press; the kill switch: greyed */
    g.cgflags = (int)WFC_VF_PARAMS;
    wf_check_page(g, "cars, preset params");
    {
        const md_item *P = wf_it(WF_R_CGPRESET);
        CHECK(P && P->greyed && P->nvals == 7 && !strcmp(P->vals[wf_row_val(g, WF_R_CGPRESET)], "PARAMS FILE") &&
                  strstr(P->help, "params") && !wfc_pick_press(g, 1, false) && !wfc_pick_set(g, CG_PICK_OFF),
              "Params file: greyed, seven pills, no pick");
    }
    g.cgflags = (int)WFC_VF_KILL;
    wf_check_page(g, "cars, preset kill");
    {
        const md_item *P = wf_it(WF_R_CGPRESET);
        CHECK(P && P->greyed && !wfc_pick_set(g, CG_PICK_GLOSSY), "kill switch: Car preset greyed, no pick");
    }
    /* no films: the film's rows greyed, the car rows not */
    g.cgflags = 0;
    wf_fill(g, 0, "");
    wf_check_page(g, "cars, no films.json");
    {
        const md_item *M = wf_it(WF_R_CGMODE), *A = wf_it(WF_R_CGAMT);
        CHECK(M && !M->greyed && A && !A->greyed && wf_press(g, WF_R_CGMETAL, 1, false), "no films: the car rows work");
    }
    /* back to the build's state for the other tests */
    g_wf_caps = WF_CAPS;
    wf_fill(g, 0, "");
    wf_publish(g);
}
/* O17 (THIET-KE-EV-1218.md 6, 7): Exposure (EV) last on ADVANCED · EXTRA behind WF_CAP_EV, the PC's 13 values with
 * "0.0" the default, the file's hundredths both ways (the nearest; past +-2 EV the end), the presses, never greyed (no
 * films too), what is published (0 without the cap: the block reads the file then) */
static void test_wf_ev(void)
{
    static wf_page g;
    wf_fill(g, 72, "Cine Natural");
    CHECK((WF_CAPS & WF_CAP_EV) != 0u && WF_CAP_EV == 0x400u && (WF_CAP_EV & (WF_CAP_LENS | WF_CAP_DOF | WF_CAP_STUDIO |
                                                                               WF_CAP_INPUT | WF_CAP_HALSTR | WF_CAP_MIST |
                                                                               WF_CAP_VIG | WF_CAP_GEO | WF_CAP_LENSPIC)) == 0u,
          "WF_CAPS has WF_CAP_EV, a bit of its own");
    CHECK(g.xev == WFX_EV_DEF && wfx_ev_x100(g) == 0 && !strcmp(wfw_ev(WFX_EV_DEF), "0.0") && !strcmp(wfw_ev(-5), "-2.0") && !strcmp(wfw_ev(99), "+2.0"), "the default: 0.0");
    /* without the cap: no row, no press, 0 published */
    g_wf_caps = WF_CAPS & ~WF_CAP_EV;
    wfx_set_ev(g, 100);
    wf_check_page(g, "ev, no cap");
    CHECK(wf_row_of(MD_WX, WF_R_EV) < 0 && g_wf_pg[WF_PG_WX].n == 8, "no WF_CAP_EV: no Exposure row (%d rows)",
          g_wf_pg[WF_PG_WX].n);
    CHECK(!wf_press(g, WF_R_EV, 1, false) && !wf_press(g, WF_R_EV, 0, true) && g.xev == 10, "no WF_CAP_EV: no press");
    wf_publish(g);
    CHECK(g_wf_live_ev == 0, "no WF_CAP_EV: 0 published (%d)", g_wf_live_ev);
    /* with it: the row, its label, icon and values */
    g_wf_caps = WF_CAPS;
    wf_check_page(g, "ev");
    const md_item *E = wf_it(WF_R_EV);
    int pg = -1;
    CHECK(E && wf_it(WF_R_EV, &pg) && pg == MD_WX && wf_row_of(MD_WX, WF_R_EV) == 8, "Exposure (EV) on ADVANCED EXTRA, last");
    if (E)
        CHECK(!strcmp(E->label, "Exposure (EV)") && E->nvals == 13 && !strcmp(E->vals[0], "-2.0") &&
                  !strcmp(E->vals[6], "0.0") && !strcmp(E->vals[12], "+2.0") && !strcmp(E->icon, "\u2600") && !E->greyed &&
                  E->help == WFX_H_EV,
              "the label, icon, 13 values, help");
    /* the file's hundredths -> index: the nearest, past +-2 EV the end */
    static const int FIN[][2] = {{0, 6},  {-200, 0}, {200, 12}, {300, 12}, {-999, 0}, {60, 8},
                                 {-80, 3}, {-12, 6}, {13, 7},   {125, 10}, {176, 12}, {-174, 1}};
    for (const auto &f : FIN)
    {
        wfx_set_ev(g, f[0]);
        CHECK(g.xev == f[1], "file %d: index %d (want %d)", f[0], g.xev, f[1]);
    }
    for (int i = 0; i < WFX_NEV; i++) /* every value both ways */
    {
        wfx_set_ev(g, WFX_EV_X100[i]);
        CHECK(g.xev == i && wf_row_val(g, WF_R_EV) == i && wfx_ev_x100(g) == WFX_EV_X100[i], "value %d both ways",
              WFX_EV_X100[i]);
    }
    /* presses: Left / Right one value, held at the ends; Cross the next, round; published */
    wfx_set_ev(g, 0);
    CHECK(wf_press(g, WF_R_EV, 1, false) && g.xev == 7, "Right from 0.0: +0.25");
    wf_publish(g);
    CHECK(g_wf_live_ev == 25, "published +25 (%d)", g_wf_live_ev);
    wfx_set_ev(g, -200);
    CHECK(!wf_press(g, WF_R_EV, -1, false) && g.xev == 0, "Left at -2.0: held");
    wfx_set_ev(g, 200);
    CHECK(!wf_press(g, WF_R_EV, 1, false) && g.xev == 12, "Right at +2.0: held");
    CHECK(wf_press(g, WF_R_EV, 0, true) && g.xev == 0, "Cross at +2.0: round to -2.0");
    wf_publish(g);
    CHECK(g_wf_live_ev == -200, "published -200 (%d)", g_wf_live_ev);
    /* no films: the film's rows greyed, the exposure not, and it still presses */
    wf_fill(g, 0, "");
    wf_check_page(g, "ev, no films.json");
    E = wf_it(WF_R_EV);
    CHECK(E && !E->greyed && wf_press(g, WF_R_EV, 1, false), "no films: Exposure (EV) not greyed, presses");
    /* every value drawn (md_render through wf_check_page) */
    for (int i = 0; i < WFX_NEV; i++)
    {
        wfx_set_ev(g, WFX_EV_X100[i]);
        wf_check_page(g, "ev, values");
    }
    /* back to the build's state for the other tests */
    g_wf_caps = WF_CAPS;
    wf_fill(g, 0, "");
    wfx_set_ev(g, 0);
    wf_publish(g);
}
/* #37 L2 (THIET-KE-PCTAB-1217 4.4-4.7): the lens picture card beside the ViceFX menu (wlp_menu.h) - its memory and
 * place, the rows that have it, WF_CAP_LENSPIC and the pack, the 150 ms rest, the file, the drawing. Made-up pictures
 * (one colour each) and the made-up lens list above only */
static void lp_put32(std::vector<uint8_t> &f, size_t at, uint32_t v)
{
    for (int i = 0; i < 4; i++)
        f[at + (size_t)i] = (uint8_t)(v >> (8 * i));
}
/* a pack of n_lens lenses: every lens of WFL_T_LIST a drawing, lens 1 a photo too, entry 0 its drawing; the named
 * round, sharp, aperture and ana150 (no flare, no streak-warm). Each picture one 565 colour, its seed */
struct lp_pack
{
    std::vector<uint8_t> f;
    uint32_t photo1, draw[16], named[WLP_NAMED];
};
static uint16_t lp_colour(int seed)
{
    return (uint16_t)(0x0841u * (uint32_t)(seed % 31 + 1));
}
static lp_pack lp_make(void)
{
    lp_pack k = {};
    const uint32_t n = 15, ib = WLP_HEAD + (n + 1u) * 8u + WLP_NAMED * 4u;
    k.f.assign((ib + 63u) / 64u * 64u, 0);
    memcpy(&k.f[0], "WLP1", 4);
    lp_put32(k.f, 4, 1), lp_put32(k.f, 8, WLP_W | WLP_H << 16), lp_put32(k.f, 12, WLP_W | WLP_H << 16);
    lp_put32(k.f, 16, n), lp_put32(k.f, 20, WLP_NAMED), lp_put32(k.f, 24, 1);
    auto blob = [&](int seed) {
        const uint32_t o = (uint32_t)k.f.size();
        k.f.resize(k.f.size() + WLP_BLOB, 0);
        for (uint32_t b = 0; b < WLP_BLOB / 8u; b++)
            k.f[o + 8u * b] = (uint8_t)lp_colour(seed), k.f[o + 8u * b + 1u] = (uint8_t)(lp_colour(seed) >> 8);
        return o;
    };
    static const int LENSES[6] = {1, 2, 7, 9, 12, 15};
    k.draw[0] = blob(100);
    lp_put32(k.f, WLP_HEAD + 4u, k.draw[0]);
    for (int l : LENSES)
    {
        k.draw[l] = blob(l);
        lp_put32(k.f, WLP_HEAD + 8u * (uint32_t)l + 4u, k.draw[l]);
    }
    k.photo1 = blob(50);
    lp_put32(k.f, WLP_HEAD + 8u, k.photo1);
    for (int nm : {WLP_ROUND, WLP_SHARP, WLP_APERTURE, WLP_ANA150})
    {
        k.named[nm] = blob(60 + nm);
        lp_put32(k.f, WLP_HEAD + 8u * (n + 1u) + 4u * (uint32_t)nm, k.named[nm]);
    }
    return k;
}
static bool lp_tiles_apart(uint32_t ax, uint32_t ay, uint32_t aw, uint32_t ah, uint32_t bx, uint32_t by, uint32_t bw,
                           uint32_t bh)
{
    return ax + aw <= bx || bx + bw <= ax || ay + ah <= by || by + bh <= ay;
}
static bool lp_write(const char *path, const std::vector<uint8_t> &f)
{
    FILE *const o = fopen(path, "wb");
    const bool ok = o && fwrite(f.data(), 1, f.size(), o) == f.size();
    if (o)
        fclose(o);
    return ok;
}
static void test_lenspic(void)
{
    /* memory and place */
    CHECK(WF_HAVE_LENSPIC == 1 && (WF_CAPS & WF_CAP_LENSPIC) != 0u && WF_CAP_LENSPIC == 0x100u &&
              (WF_CAP_LENSPIC & (WF_CAP_LENS | WF_CAP_DOF | WF_CAP_STUDIO | WF_CAP_INPUT | WF_CAP_HALSTR | WF_CAP_MIST |
                                 WF_CAP_VIG | WF_CAP_GEO)) == 0u,
          "WF_CAP_LENSPIC 0x100 in this tree's WF_CAPS (wlp_menu.h is here), apart from the other caps");
    CHECK(WLP_MEM_BYTES == 2031616u && WLP_MENU_MEM_BEFORE + WLP_MEM_BYTES == 27197504u,
          "MENU_MEM_BYTES: 25 165 888 + 1 984 KiB = 27 197 504 (menu.inc asserts the same)");
    CHECK(WLP_COL_BYTES == 12u * MD_TILE_TEXELS * 4u && WLP_ALPHA_BYTES == 12u * MD_TILE_TEXELS && WLP_IX_BYTES % 64u == 0,
          "the card's parts: 12 tiles each, multiples of 64 bytes");
    CHECK(WLP_CV_NEED <= sizeof(g_cv) && WLP_CV_BIG == (size_t)WLP_W * WLP_H * 8u, "the card's room in the one canvas: %zu of %zu",
          (size_t)WLP_CV_NEED, sizeof(g_cv));
    CHECK(WLP_TX0 == 16u && WLP_TY0 == 6u && WLP_TX0 + WLP_TW <= MD_BUF_TPR && WLP_TY0 + WLP_TH <= 17u,
          "the card at tiles (16, 6), 4 x 3, in the display buffer");
    CHECK(lp_tiles_apart(WLP_TX0, WLP_TY0, WLP_TW, WLP_TH, MD_TX0, MD_TY0, MD_TW, MD_TH) &&
              lp_tiles_apart(WLP_TX0, WLP_TY0, WLP_TW, WLP_TH, MS_TX0, MS_TY0, MS_TW, MS_TH) &&
              lp_tiles_apart(WLP_TX0, WLP_TY0, WLP_TW, WLP_TH, MS_BTX0, MS_TY0, MS_TW, MS_TH) &&
              lp_tiles_apart(WLP_TX0, WLP_TY0, WLP_TW, WLP_TH, MB_TX0, MB_TY_TOP, MB_TW, 1u) &&
              lp_tiles_apart(WLP_TX0, WLP_TY0, WLP_TW, WLP_TH, MB_TX0, MB_TY_BOTTOM, MB_TW, 1u) &&
              WLP_TX0 + WLP_TW == MD_TX0,
          "the card's tiles: beside the panel, clear of the menu, the stats corner and bar, the banner (md_copy_frame: layers "
          "do not overlap)");

    /* the rows: the PC's nine less none, and All lenses */
    int pictured = 0;
    for (int id = 0; id < WF_NIDS; id++)
        pictured += wlp_row_kind(id) >= 0;
    CHECK(pictured == 10 && wlp_row_kind(WF_R_LENS) == WLP_K_LENS && wlp_row_kind(WF_R_LENSALL) == WLP_K_LENS &&
              wlp_row_kind(WF_R_AMT) == WLP_K_AMOUNT && wlp_row_kind(WF_R_ANA) == WLP_K_ANA &&
              wlp_row_kind(WF_R_STREAK) == WLP_K_STREAK && wlp_row_kind(WF_R_SSTR) == WLP_K_STREAK &&
              wlp_row_kind(WF_R_SCOL) == WLP_K_STREAK && wlp_row_kind(WF_R_DOF) == WLP_K_BLUR &&
              wlp_row_kind(WF_R_DSTOP) == WLP_K_APERTURE && wlp_row_kind(WF_R_DSCALE) == WLP_K_APERTURE &&
              wlp_row_kind(WF_R_FILM) < 0 && wlp_row_kind(WF_R_DFOCUS) < 0 && wlp_row_kind(WF_R_XCA) < 0 &&
              wlp_row_kind(WF_R_LIGHT) < 0 && wlp_row_kind(-1) < 0,
          "pictured rows: %d (Lens, All lenses, Lens amount, Anamorphic, the three streak rows, Depth of field, Aperture, "
          "Amount of blur)",
          pictured);

    /* wanted: on those rows only, with the cap, the menu open, a WindyFilm page and a pack */
    const lp_pack k = lp_make();
    wlp_pack p;
    CHECK(!wlp_open(p, k.f.data(), k.f.size(), k.f.size()) && p.n_lens == 15, "the made-up pack opens");
    static wf_page g;
    wf_fill(g, 72, "Cine Natural");
    wfl_fill(g, WFL_T_LIST, WFL_T_SHORT);
    g_wf_caps = WF_CAPS;
    g_wl_live_ok = 1;
    g_wd_live_ok = 1;
    wfl_set(g, 1, 100, 100);
    wf_check_page(g, "lens picture card");
    int rows = 0, cards = 0;
    for (int pg : {MD_WF, MD_WA, MD_WL, MD_WX})
    {
        int n = 0;
        (void)md_page_items(pg, &n);
        for (int r = 0; r < n; r++)
        {
            const int id = wf_row_id(pg, r);
            const wlp_card c = wlp_menu_want(WF_CAPS, true, pg, id, g, p);
            rows++, cards += c.big != 0u;
            CHECK((c.big != 0u) == (wlp_row_kind(id) >= 0), "page %d row %d (id %d): a card %d", pg, r, id, c.big != 0u);
            CHECK(!wlp_menu_want(WF_CAPS & ~WF_CAP_LENSPIC, true, pg, id, g, p).big &&
                      !wlp_menu_want(WF_CAPS, false, pg, id, g, p).big && !wlp_menu_want(WF_CAPS, true, pg, id, g, wlp_pack{}).big,
                  "page %d row %d: no card without the cap, with the menu closed, or without a pack", pg, r);
        }
    }
    CHECK(cards == 10 && rows > cards, "a card on the 10 pictured rows of the WindyFilm pages (%d of %d rows)", cards, rows);
    for (int pg : {0, 1, MD_TR, MD_LK, MD_VP})
        for (int r = 0; r < MD_MAX_ITEMS; r++)
            CHECK(!wlp_menu_want(WF_CAPS, true, pg, wf_row_id(pg, r), g, p).big, "page %d row %d: no card off the WindyFilm pages", pg, r);
    auto want = [&](int id) { return wlp_menu_want(WF_CAPS, true, MD_WF, id, g, p); };
    auto is = [](wlp_card c, uint32_t big, uint32_t corner, int lens) {
        return c.big == big && c.corner == corner && c.lens == lens;
    };
    CHECK(is(want(WF_R_LENS), k.photo1, k.draw[1], 1) && is(want(WF_R_LENSALL), k.photo1, k.draw[1], 1),
          "lens 1 (a photo): the photo, its drawing in the corner, the lens in the caption");
    CHECK(is(want(WF_R_AMT), k.draw[1], 0, 1), "Lens amount: the drawing, full size");
    wfl_set(g, 7, 150, 100);
    CHECK(is(want(WF_R_LENS), k.draw[7], 0, 7) && is(want(WF_R_ANA), k.named[WLP_ANA150], k.draw[7], 7),
          "lens 7 (no photo): its drawing full size; Anamorphic 1.5x: ana150 + the drawing");
    wfl_set(g, -7, 133, 100);
    CHECK(is(want(WF_R_LENS), k.named[WLP_ROUND], k.draw[0], 0) && is(want(WF_R_ANA), k.draw[0], 0, 0),
          "lens OFF: the round photo + the plain drawing; Anamorphic 1.33x (no ana133 in the pack): the plain drawing");
    wfl_set(g, 2, 100, 100);
    wf_set_streak(g, 0, WL_SSTR_DEF, 0);
    CHECK(is(want(WF_R_STREAK), k.named[WLP_ROUND], k.draw[2], 2), "no streak: round");
    wf_set_streak(g, WL_STREAK_FLARE, WL_SSTR_DEF, 0);
    CHECK(is(want(WF_R_SSTR), k.draw[2], 0, 2), "the flare (none in the pack): the drawing");
    wf_set_streak(g, 2, 0, 2);
    CHECK(wlp_named_of([&] { wlp_shot s; wlp_shot_of(WF_R_SCOL, g, s); return s; }()) == WLP_STREAK_WARM,
          "AMBER, strength 0.25: a warm streak");
    wf_set_streak(g, 2, 0, 0);
    CHECK(wlp_named_of([&] { wlp_shot s; wlp_shot_of(WF_R_SCOL, g, s); return s; }()) == WLP_STREAK, "BLUE: the streak");
    g.dfile = WFD_DOF_ON;
    CHECK(is(want(WF_R_DOF), k.named[WLP_ROUND], k.draw[2], 2), "depth of field WHOLE GAME: round");
    g.dfile = WFD_DOF_CINE; /* #21 D3: the PC's lens_shot - its Dof knob on, Cinematics only too */
    CHECK(is(want(WF_R_DOF), k.named[WLP_ROUND], k.draw[2], 2), "depth of field CINEMATICS: round");
    g.dfile = 0;
    CHECK(is(wlp_menu_want(WF_CAPS, true, MD_WL, WF_R_DOF, g, p), k.named[WLP_SHARP], k.draw[2], 2),
          "depth of field OFF: sharp");
    CHECK(is(wlp_menu_want(WF_CAPS, true, MD_WL, WF_R_DSTOP, g, p), k.named[WLP_APERTURE], k.draw[2], 2) &&
              is(want(WF_R_DSCALE), k.named[WLP_APERTURE], k.draw[2], 2),
          "Aperture, Amount of blur: the aperture photo");
    wfl_set(g, 1, 100, 100);
    /* L3: the game's Settings tab's rows want a card by kind (stab_card.h) - the same as the menu's row of that kind */
    for (int pg : {MD_WF, MD_WA, MD_WL, MD_WX})
    {
        int n = 0;
        (void)md_page_items(pg, &n);
        for (int r = 0; r < n; r++)
        {
            const int id = wf_row_id(pg, r), kind = wlp_row_kind(id);
            const wlp_card a = wlp_menu_want(WF_CAPS, true, pg, id, g, p), b = wlp_want(WF_CAPS, kind, g, p);
            CHECK(wlp_same(a, b) && a.lens == b.lens && (kind < 0 || b.big), "page %d row %d (id %d): by kind %d as by row", pg,
                  r, id, kind);
        }
    }
    for (int kind = WLP_K_LENS; kind <= WLP_K_APERTURE; kind++)
        CHECK(wlp_want(WF_CAPS, kind, g, p).big && !wlp_want(WF_CAPS & ~WF_CAP_LENSPIC, kind, g, p).big &&
                  !wlp_want(WF_CAPS, kind, g, wlp_pack{}).big,
              "kind %d: a card, none without the cap or the pack", kind);
    CHECK(!wlp_want(WF_CAPS, -1, g, p).big && !wlp_want(WF_CAPS, WLP_K_APERTURE + 1, g, p).big, "no kind: none");
    /* L3: its place over the game's tab - tiles (22, 11), an assumption until probe K5 */
    CHECK(WLP_TAB_TX0 == 22u && WLP_TAB_TY0 == 11u && WLP_TAB_TX0 + WLP_TW <= MD_BUF_TPR && WLP_TAB_TY0 + WLP_TH <= 17u &&
              lp_tiles_apart(WLP_TAB_TX0, WLP_TAB_TY0, WLP_TW, WLP_TH, MS_TX0, MS_TY0, MS_TW, MS_TH) &&
              lp_tiles_apart(WLP_TAB_TX0, WLP_TAB_TY0, WLP_TW, WLP_TH, MS_BTX0, MS_TY0, MS_TW, MS_TH) &&
              lp_tiles_apart(WLP_TAB_TX0, WLP_TAB_TY0, WLP_TW, WLP_TH, MB_TX0, MB_TY_TOP, MB_TW, 1u) &&
              lp_tiles_apart(WLP_TAB_TX0, WLP_TAB_TY0, WLP_TW, WLP_TH, MB_TX0, MB_TY_BOTTOM, MB_TW, 1u) &&
              !lp_tiles_apart(WLP_TAB_TX0, WLP_TAB_TY0, WLP_TW, WLP_TH, MD_TX0, MD_TY0, MD_TW, MD_TH),
          "the tab's card at (22, 11): in the display buffer, clear of the stats corner, bar and banner; on the menu's "
          "tiles, so menu.inc shows it only with the menu closed");

    /* the 150 ms rest */
    {
        wlp_rest r = {};
        const wlp_card A = {1, 2, 1}, B = {3, 4, 2};
        const uint64_t ms = 1000000ull;
        CHECK(wlp_rest_step(r, A, 0) == WLP_HOLD && wlp_rest_step(r, A, 149 * ms) == WLP_HOLD &&
                  wlp_rest_step(r, A, 150 * ms) == WLP_SHOW && wlp_same(r.want, A) && wlp_rest_step(r, A, 900 * ms) == WLP_SHOW,
              "a card wanted 150 ms: shown, and stays");
        CHECK(wlp_rest_step(r, B, 1000 * ms) == WLP_HOLD && wlp_rest_step(r, B, 1149 * ms) == WLP_HOLD &&
                  wlp_rest_step(r, B, 1150 * ms) == WLP_SHOW && wlp_same(r.want, B),
              "another: the one on show stays 150 ms, then the new one");
        CHECK(wlp_rest_step(r, wlp_card{}, 1151 * ms) == WLP_HIDE && wlp_rest_step(r, B, 1152 * ms) == WLP_HOLD &&
                  wlp_rest_step(r, B, 1301 * ms) == WLP_HOLD && wlp_rest_step(r, B, 1302 * ms) == WLP_SHOW,
              "none: hidden at once; the same one again waits its 150 ms");
        /* a held Left on the lens list: 14 lenses a second, never shown until it rests */
        int shows = 0;
        uint64_t t = 2000 * ms;
        for (int i = 0; i < 14; i++, t += 70 * ms)
            shows += wlp_rest_step(r, wlp_card{100u + (uint32_t)i, 0, i}, t) == WLP_SHOW;
        CHECK(shows == 0 && wlp_rest_step(r, wlp_card{113u, 0, 13}, t + 80 * ms) == WLP_SHOW,
              "a held Left (70 ms a lens): no card read until it rests (%d)", shows);
    }

    /* the file */
    {
        char path[] = "/tmp/wlp_menu_test_XXXXXX";
        const int fd = mkstemp(path);
        CHECK(fd >= 0, "a temp file");
        if (fd >= 0)
            close(fd), unlink(path);
        wlp_file f;
        static uint8_t ix[WLP_IX_BYTES];
        CHECK(wlp_file_poll(f, path, ix, 0) && !f.p.ix && f.size == -1 && f.why, "no file: said once, no pack");
        CHECK(!wlp_file_poll(f, path, ix, WLP_RECHECK_NS - 1) && !wlp_file_poll(f, path, ix, WLP_RECHECK_NS),
              "no file: not looked at again before 2 s, then still none (not said again)");
        CHECK(lp_write(path, k.f), "the made-up pack written");
        CHECK(!wlp_file_poll(f, path, ix, WLP_RECHECK_NS + 1) && wlp_file_poll(f, path, ix, 2 * WLP_RECHECK_NS + 2) &&
                  f.p.ix == ix && f.p.n_lens == 15 && f.p.n_named == WLP_NAMED && !f.why,
              "the pack: read at the next look");
        CHECK(!wlp_file_poll(f, path, ix, 4 * WLP_RECHECK_NS) && f.p.ix == ix, "unchanged: not read again");
        std::vector<uint8_t> bad = k.f;
        bad[0] = 'X';
        bad.resize(bad.size() + 64);
        CHECK(lp_write(path, bad) && wlp_file_poll(f, path, ix, 6 * WLP_RECHECK_NS) && !f.p.ix && f.why,
              "a pack refused (%s): no pack", f.why ? f.why : "");
        CHECK(lp_write(path, k.f) && wlp_file_poll(f, path, ix, 8 * WLP_RECHECK_NS) && f.p.ix, "the pack again");
        std::vector<uint8_t> big(WLP_BLOB), corner(WLP_BLOB);
        const wlp_card c = wlp_menu_want(WF_CAPS, true, MD_WF, WF_R_LENS, g, f.p);
        CHECK(wlp_file_card(path, c, big.data(), corner.data()) &&
                  !memcmp(big.data(), &k.f[k.photo1], WLP_BLOB) && !memcmp(corner.data(), &k.f[k.draw[1]], WLP_BLOB),
              "a card's two pictures read from the file");
        unlink(path);
        CHECK(!wlp_file_card(path, c, big.data(), corner.data()), "the file gone: no card");
        CHECK(wlp_file_poll(f, path, ix, 10 * WLP_RECHECK_NS) && !f.p.ix, "... and no pack at the next look");
    }

    /* the drawing: the made-up pictures through the one canvas, the caption in the strip, converted SDR and HDR */
    {
        static uint16_t cv2[(size_t)MD_W * MD_H * 4u];
        uint8_t *const b = (uint8_t *)g_cv, *const b2 = (uint8_t *)cv2;
        memcpy(b + WLP_CV_BIG, &k.f[k.photo1], WLP_BLOB), memcpy(b + WLP_CV_CORNER, &k.f[k.draw[1]], WLP_BLOB);
        memcpy(b2 + WLP_CV_BIG, &k.f[k.photo1], WLP_BLOB), memcpy(b2 + WLP_CV_CORNER, &k.f[k.draw[1]], WLP_BLOB);
        char cap[96];
        wlp_caption_of(cap, sizeof(cap), g, 1);
        CHECK(!strcmp(cap, "1 Alpha 50 Prime"), "the caption: its number and list.tsv name (%s)", cap);
        wlp_draw_card(g_cv, true, cap);
        CHECK(g_md_cw == (int)WLP_W && g_md_ch == (int)WLP_H, "drawn at 512 x 384");
        wlp_compose(cv2, b2 + WLP_CV_BIG, b2 + WLP_CV_CORNER, true, b2 + WLP_CV_TMP); /* the strip, no text */
        int text = 0, outside = 0;
        for (uint32_t y = 0; y < WLP_H; y++)
            for (uint32_t x = 0; x < WLP_W; x++)
            {
                const bool differ = memcmp(&g_cv[4u * ((size_t)y * WLP_W + x)], &cv2[4u * ((size_t)y * WLP_W + x)], 8) != 0;
                const bool in_strip = y >= WLP_RIM && y < WLP_CAP_H && x >= WLP_RIM && x < WLP_W - WLP_RIM;
                text += differ && in_strip, outside += differ && !in_strip;
            }
        CHECK(text > 500 && outside == 0, "caption: %d texels of ink, all inside the strip (%d outside)", text, outside);
        wlp_caption_of(cap, sizeof(cap), g, 9); /* the made-up list's longest name */
        CHECK(cap[0] == '9' && md_text_w(MF_HELP, cap, 0.f) <= (float)WLP_W - 2.f * WLP_CAP_X && strlen(cap) > 10,
              "a long name cut to the strip (%s, %.0f px)", cap, (double)md_text_w(MF_HELP, cap, 0.f));
        wlp_caption_of(cap, sizeof(cap), g, 7);
        bool ascii = true;
        for (const char *q = cap; *q; q++)
            ascii = ascii && *q >= 0x20 && *q < 0x7f;
        CHECK(ascii && !strncmp(cap, "7 Catseye f/0.95 ", 17) && strlen(cap) == 2u + strlen(g.l[wfl_index(g, 7)].name),
              "not ASCII: spaces, one a byte (%s)", cap);
        wlp_caption_of(cap, sizeof(cap), g, 0);
        CHECK(!cap[0], "no lens: no caption");
        wlp_caption_of(cap, sizeof(cap), g, 3);
        CHECK(!strcmp(cap, "3 "), "a lens not in list.tsv: its number (%s)", cap);
        static uint32_t col[WLP_COL_BYTES / 4u];
        static uint8_t alpha[WLP_ALPHA_BYTES];
        md_init_tiling(); /* as the menu's bring-up (menu.inc) */
        md_convert(g_cv, col, alpha, false, WLP_W, WLP_H);
        int opaque = 0;
        for (size_t i = 0; i < WLP_COL_BYTES / 4u; i++)
            opaque += (col[i] >> 24) == 255u;
        CHECK(opaque == (int)(WLP_W * WLP_H), "SDR: every texel of the 12 tiles opaque (%d)", opaque);
        md_convert(g_cv, col, alpha, true, WLP_W, WLP_H);
        opaque = 0;
        for (size_t i = 0; i < WLP_ALPHA_BYTES; i++)
            opaque += alpha[i] == 255u;
        CHECK(opaque == (int)(WLP_W * WLP_H), "HDR: every texel opaque (%d)", opaque);
        g_md_cw = MD_W, g_md_ch = MD_H;
    }
    g_wf_caps = WF_CAPS;
    g_wl_live_ok = -1;
    g_wd_live_ok = -1;
}
static void test_windyfilm(void)
{
    static wf_page g;
    int n = -1;
    for (int k = 0; k < WF_NPG; k++)
        if (WF_PG_PAGE[k] >= 0)
            CHECK(md_page_items(WF_PG_PAGE[k], &n) == g_wf_pg[k].it && n == 0, "WindyFilm page %d before it is built: no rows (%d)",
                  WF_PG_PAGE[k], n);
    /* no tables on the console: greyed, nothing moves */
    wf_fill(g, 0, "");
    wf_check_page(g, "no films.json");
    CHECK(!strcmp(g.pill, "NO TABLES") && wf_it(WF_R_FILM)->help == WF_H_NONE, "no films.json: NO TABLES and its help");
    for (int r = 0; r < WF_NROWS; r++)
        for (int d = -1; d <= 1; d++)
            CHECK(!wf_press(g, r, d, true) && !wf_press(g, r, d, false) && g.pick == -1 && g.str == WF_STR_DEF &&
                      g.con == WF_CON_DEF && g.hdr == WF_HDR_DEF && g.ei == 0,
                  "no films.json: row %d d %d moves nothing", r, d);
    /* 72 films, the longest name the list keeps (27 characters) in capitals */
    wf_fill(g, 72, "Wwwwwwwwwwwwwwwwwwwwwwwwwww");
    CHECK(strlen(g.e[0].name) == WF_NAME_MAX - 1u, "the widest name: %zu characters", strlen(g.e[0].name));
    g.pick = 0, g.on = true;
    md_build_wf_page(g);
    CHECK(g.pill[strlen(g.pill) - 1] == '.' && md_text_w(MF_PILL, g.pill, 2.f) <= WF_PILL_MAX,
          "the widest name is cut with a dot: \"%s\"", g.pill);
    /* WINDYLIGHTING (owner 12-17): the Lighting row last, in every state of tclight.inc's store; none without a table */
    for (int rs = -1; rs < TC_RS_COUNT; rs++)
    {
        g_wf_light_rs = rs;
        char w2[64];
        snprintf(w2, sizeof(w2), "WINDYLIGHTING, lighting state %d", rs);
        wf_check_page(g, w2);
        int lp = -1;
        const md_item *Lp = wf_it(WF_R_LIGHT, &lp);
        if (rs < 0)
            CHECK(!Lp, "%s: no Lighting row", w2);
        else
        {
            CHECK(Lp && lp == MD_WF && wf_row_of(MD_WF, WF_R_LIGHT) == g_wf_pg[WF_PG_WF].n - 1,
                  "%s: the Lighting row last on WINDYLIGHTING", w2);
            if (!Lp)
                continue;
            const md_item &L = *Lp;
            /* the one row that changes it (owner 12-18): Left, Right or Cross, never greyed (menu.inc tc_row_press) */
            for (int d = -1; d <= 1; d++)
                for (int c = 0; c < 2; c++)
                    CHECK(wf_light_press(rs, L, d, c != 0) == ((d || c) && !L.greyed),
                          "%s: d %d cross %d presses %d", w2, d, c, (int)wf_light_press(rs, L, d, c != 0));
            CHECK(!wf_light_press(-1, L, 1, true), "%s: no table, no press", w2);
            CHECK(L.label && !strcmp(L.label, "Lighting") && L.nvals == 2 && !strcmp(L.vals[0], "GAME") &&
                      !strcmp(L.vals[1], TR_LIGHT_NAME) && L.vals[2] && !strcmp(L.vals[2], TR_LIGHT_HELD) &&
                      L.greyed == (rs == TC_RS_BLOCKED || rs == TC_RS_OFF || rs == TC_RS_HELD) &&
                      L.help == (rs == TC_RS_WAIT      ? TR_H_LIGHT_WAIT
                                 : rs == TC_RS_BLOCKED ? TR_H_LIGHT_BLOCKED
                                 : rs == TC_RS_OFF     ? TR_H_LIGHT_OFF
                                 : rs == TC_RS_HELD    ? TR_H_LIGHT_LOOK
                                                       : TR_H_LIGHT),
                  "%s: the Lighting row as WORLD's", w2);
            for (int val = 0; val <= 2; val++) /* 2: LOOK ON, shown only (tc_row_view) */
            {
                md_view v = {};
                v.page = MD_WF, v.sel = wf_row_of(MD_WF, WF_R_LIGHT), v.real_fps = 40, v.gen_fps = 80;
                v.vals[v.sel] = val;
                md_render(g_cv, v);
            }
        }
    }
    g_wf_light_rs = -1;
    /* WMENU3 L3: a Look holds the film - published id 0, the pick and the other rows kept; Film greyed LOOK ON */
    {
        g.pick = 5, g.on = true;
        md_build_wf_page(g);
        wf_publish(g);
        const int id_on = g_wf_live_id, str0 = g_wf_live_str, grain0 = g_wf_live_grain, hal0 = g_wf_live_hal,
                  streak0 = g_wf_live_streak, con0 = g_wf_live_con;
        CHECK(id_on == wf_id(g) && id_on > 0, "no hold: the film runs (%d)", id_on);
        g_wf_hold = 1;
        wf_check_page(g, "film held by a Look");
        wf_publish(g);
        CHECK(g_wf_live_id == 0 && g.on && g.pick == 5 && wf_file_id(g) == id_on && g_wf_live_str == str0 &&
                  g_wf_live_grain == grain0 && g_wf_live_hal == hal0 && g_wf_live_streak == streak0 &&
                  g_wf_live_con == con0,
              "held: id 0 published, the pick %d (file %d) and the rest kept", g.pick, wf_file_id(g));
        const md_item *F = wf_it(WF_R_FILM);
        CHECK(F && F->greyed && F->nvals == 1 && !strcmp(F->vals[0], WF_FILM_HELD) && F->help == WF_H_FILM_LOOK &&
                  md_text_w(MF_PILL, WF_FILM_HELD, 2.f) <= WF_PILL_MAX,
              "held: Film greyed, LOOK ON");
        if (F)
            check_help(F->help, "held: Film's help");
        CHECK(!wf_press(g, WF_R_FILM, 1, false) && !wf_press(g, WF_R_FILM, -1, false) && !wf_press(g, WF_R_FILM, 0, true) &&
                  g.on && g.pick == 5,
              "held: Cross / Left / Right on Film change nothing");
        static const int MOVES[] = {WF_R_STR, WF_R_GRAIN, WF_R_HAL, WF_R_STREAK};
        for (int id : MOVES)
        {
            const bool m = wf_press(g, id, 1, false) || wf_press(g, id, -1, false);
            CHECK(m, "held: row %d still moves", id);
            CHECK(!wf_it(id)->greyed, "held: row %d not greyed", id);
        }
        for (int s2 = 0; s2 < g_wf_pg[WF_PG_WF].n; s2++)
        {
            md_view v = {};
            v.page = MD_WF, v.sel = s2, v.real_fps = 40, v.gen_fps = 80;
            md_render(g_cv, v);
        }
        g_wf_hold = 0;
        md_build_wf_page(g);
        wf_publish(g);
        CHECK(g_wf_live_id == wf_id(g) && g_wf_live_id == id_on && !wf_it(WF_R_FILM)->greyed,
              "the hold gone: the film back (%d)", g_wf_live_id);
        /* no films: NO TABLES wins over the hold */
        static wf_page z;
        wf_fill(z, 0, "");
        g_wf_hold = 1;
        md_build_wf_page(z);
        const md_item *Z = wf_it(WF_R_FILM);
        CHECK(Z && Z->greyed && Z->help == WF_H_NONE && !strcmp(Z->vals[0], "NO TABLES"), "no films, held: NO TABLES");
        g_wf_hold = 0;
        g.pick = 0, g.on = true;
    }
    md_build_wf_page(g);
    char where[96];
    for (int k = 0; k <= 72; k++) /* 0: OFF (film 1 kept), then every film ON */
    {
        g.on = k > 0, g.pick = k > 0 ? k - 1 : 0;
        snprintf(where, sizeof(where), "72 widest films, %s %d", g.on ? "ON" : "OFF", k);
        wf_check_page(g, where);
    }
    /* the owner's press 12-16: 59, Cross OFF, Cross ON again - back to 59, not to film 1 ("đấy ko vào, về 1") */
    wf_fill(g, 72, "Cine Natural"); /* 59's name since 12-16 (was Luca Bono) */
    CHECK(!g.on && wf_pick_id(g) == 59 && wf_id(g) == 0 && wf_file_id(g) == -59, "fresh: OFF, ON would be 59");
    wf_set(g, 59, 100, 2);
    for (int k = 0; k < 6; k++)
    {
        CHECK(wf_press(g, WF_R_FILM, 0, true), "Cross %d changes", k);
        const bool on = k % 2 == 1;
        CHECK(g.on == on && wf_pick_id(g) == 59 && wf_id(g) == (on ? 59 : 0) && wf_file_id(g) == (on ? 59 : -59) &&
                  g.str == WF_STR_DEF && g.ei == 2,
              "Cross %d: %s, 59 kept (id %d, file %d)", k, on ? "ON" : "OFF", wf_id(g), wf_file_id(g));
        md_build_wf_page(g);
        CHECK(on ? !strcmp(g.pill, "59 CINE NATURAL") : !strcmp(g.pill, "OFF") && strstr(g.help, "back to 59 Cine Natural"),
              "Cross %d: \"%s\" / \"%s\"", k, g.pill, g.help);
    }
    /* Left / Right: the films only, round, and ON - from OFF, from the film kept */
    CHECK(wf_press(g, WF_R_FILM, 0, true) && !g.on && wf_press(g, WF_R_FILM, 1, false) && g.on && wf_id(g) == 60,
          "OFF at 59, Right: 60 ON (%d)", wf_id(g));
    CHECK(wf_press(g, WF_R_FILM, 0, true) && !g.on && wf_press(g, WF_R_FILM, -1, false) && g.on && wf_id(g) == 59,
          "OFF at 60, Left: 59 ON (%d)", wf_id(g));
    wf_set(g, 1, 100, 0);
    int seen = 0;
    for (int k = 0; k < 72; k++)
    {
        CHECK(wf_press(g, WF_R_FILM, 1, false) && g.on, "Right %d changes, ON", k);
        seen += wf_id(g) == k % 72 + 2 - (k == 71 ? 72 : 0);
    }
    CHECK(seen == 72 && wf_id(g) == 1, "Right x 72: every film once, round to 1 (%d, %d)", seen, wf_id(g));
    CHECK(wf_press(g, WF_R_FILM, -1, false) && wf_id(g) == 72 && wf_press(g, WF_R_FILM, -1, false) && wf_id(g) == 71,
          "Left from 1: 72, then 71");
    {
        wf_page h;
        wf_fill(h, 38, "Colour only"); /* no 59 in the list: ON goes to the first */
        CHECK(!h.on && wf_pick_id(h) == 1 && wf_press(h, WF_R_FILM, 0, true) && wf_id(h) == 1, "no 59: Cross -> 1 (%d)",
              wf_id(h));
    }
    /* Strength 30 50 70 85 100 and Contrast 0 25 50 75 100: Left / Right one value, held at the ends; Cross the next,
     * round. LUT EI: Left / Right clamp at -3 / +6, Cross +1 round */
    for (int row : {WF_R_STR, WF_R_CON, WF_R_HDR, WF_R_GRAIN, WF_R_GAUGE, WF_R_HAL, WF_R_BLOOM})
    {
        int &v = row == WF_R_STR      ? g.str
                 : row == WF_R_CON    ? g.con
                 : row == WF_R_HDR    ? g.hdr
                 : row == WF_R_GRAIN  ? g.grain
                 : row == WF_R_GAUGE  ? g.gauge
                 : row == WF_R_HAL    ? g.hal
                                      : g.bloom;
        const int m = row == WF_R_STR      ? WF_NSTR
                      : row == WF_R_CON    ? WF_NCON
                      : row == WF_R_HDR    ? WF_NHDR
                      : row == WF_R_GRAIN  ? WF_NGRAIN
                      : row == WF_R_GAUGE  ? WF_NGAUGE
                      : row == WF_R_HAL    ? WF_NHAL
                                           : WF_NBLOOM;
        v = 0;
        CHECK(!wf_press(g, row, -1, false) && v == 0, "row %d: Left at the first: nothing", row);
        for (int k = 1; k < m; k++)
            CHECK(wf_press(g, row, 1, false) && v == k, "row %d: Right to %d", row, k);
        CHECK(!wf_press(g, row, 1, false) && v == m - 1, "row %d: Right at the last: nothing", row);
        CHECK(wf_press(g, row, 0, true) && v == 0 && wf_press(g, row, 0, true) && v == 1, "row %d: Cross round", row);
    }
    g.str = WF_STR_DEF, g.con = WF_CON_DEF, g.hdr = WF_HDR_DEF;
    {
        wf_page d = wf_page{0, {}, -1, false, WF_STR_DEF, WF_CON_DEF, WF_HDR_DEF, 0, 0, 0, "", ""};
        CHECK(d.grain == 0 && d.gauge == 2, "grain defaults: OFF, 35 mm (the stock: the film's)");
        wf_set_grain(d, 9, 7);
        CHECK(d.grain == 7 && d.gauge == 3, "wf_set_grain clamps (%d %d): Lab is the last", d.grain, d.gauge);
        wf_set_grain(d, -2, -1);
        CHECK(d.grain == 0 && d.gauge == 0, "wf_set_grain clamps low (%d %d)", d.grain, d.gauge);
        wf_set_grain(d, 2, 0);
        const int s0 = g_wf_live_seq;
        wf_publish(d);
        CHECK(g_wf_live_seq == s0 + 1 && g_wf_live_grain == 2 && g_wf_live_gauge == 0, "wf_publish: grain NORMAL, 8 mm");
        d.grain = 0, d.gauge = 2;
        wf_publish(d);
        CHECK(d.hal == 0 && d.bloom == 0 && g_wf_live_hal == 0 && g_wf_live_bloom == 0,
              "halation and bloom defaults: OFF, OFF (step 5b: until measured on the console)");
        wf_set_hal(d, 5, -1);
        CHECK(d.hal == 4 && d.bloom == 0, "wf_set_hal clamps (%d %d; 5e: LAB the last)", d.hal, d.bloom);
        wf_set_hal(d, -1, 9);
        CHECK(d.hal == 0 && d.bloom == 4, "wf_set_hal clamps (%d %d; 5e: LAB the last)", d.hal, d.bloom);
        wf_set_hal(d, 1, 3);
        wf_publish(d);
        CHECK(g_wf_live_hal == 1 && g_wf_live_bloom == 3, "wf_publish: halation WIDE, bloom STRONG");
        wf_set_hal(d, 4, 0);
        wf_publish(d);
        CHECK(g_wf_live_hal == 4, "wf_publish: halation LAB is the value 4 (the PC's numbers, LENSFX 7.3)");
        wf_set_hal(d, 3, 2);
        wf_publish(d);
        CHECK(g_wf_live_hal == 3 && g_wf_live_bloom == 2, "wf_publish: halation WRAP is 3 (the block drops the bloom)");
        d.hal = 0, d.bloom = 0;
        wf_publish(d);
    }
    CHECK(wf_str_pct(g) == 100 && wf_con_pct(g) == 50 && wf_hdr_pct(g) == WF_HDR_PCT_DEF && g.ei == 0,
          "defaults (the PC's): strength 100 %%, contrast 50 %%, HDR contrast 100 %% (f0cfd878, 12-20), LUT EI 0");
    /* Fable 12-16 (3g, test 6): files older than WF_FILES_VER start over at the neutral rows, the film and its strength
     * kept; the start-over is written back with the version, so a second load changes nothing; files at the version
     * are kept as they are */
    {
        const wf_files a23{0, 12, 85, 2, 50, 80, 2, 1, 1, 2, 1, 4, 2}; /* the all23 owner's tries, no version file */
        const wf_files m = wf_files_start(a23), m2 = wf_files_start(m);
        CHECK(m.ver == WF_FILES_VER && m.id == -12 && m.str == 85 && m.ei == 0 && m.con == WF_CON_PCT_DEF && m.hdr == WF_HDR_PCT_DEF &&
                  m.grain == 0 && m.gauge == WF_GAUGE_DEF && m.hal == 0 && m.bloom == 0 && m.streak == 0 &&
                  m.sstr == WL_SSTR_DEF && m.scol == 0,
              "old files: film %d OFF (kept), strength %d kept, the rest neutral (EI %d, %d %%, %d %%)", m.id, m.str, m.ei, m.con,
              m.hdr);
        CHECK(!memcmp(&m, &m2, sizeof(m)), "the start-over loaded again: no change");
        const wf_files off{1, -7, 50, 1, 75, 90, 1, 2, 2, 1, 2, 0, 1}, mo = wf_files_start(off);
        CHECK(mo.id == -7 && mo.str == 50 && mo.ei == 0 && mo.con == WF_CON_PCT_DEF && mo.hdr == WF_HDR_PCT_DEF && mo.hal == 0,
              "version 1: a film picked OFF stays OFF (%d), the rest neutral", mo.id);
        const wf_files now{WF_FILES_VER, 3, 70, -2, 75, 90, 1, 0, 2, 3, 2, 1, 1}, mn = wf_files_start(now);
        CHECK(!memcmp(&now, &mn, sizeof(now)), "files at version %d: kept as they are", WF_FILES_VER);
        /* hotfix 1.0.1: version 2 or 3 -> 4, the film OFF (its pick kept), grain / halation / bloom / streak OFF, the
         * rest kept */
        bool v4 = true;
        for (int v = 2; v <= 3; v++)
            for (int h = 0; h <= 4; h++)
            {
                const wf_files o{v, 3, 70, -2, 75, 90, 1, 0, h, 3, 2, 1, 1}, m4 = wf_files_start(o), m5 = wf_files_start(m4);
                wf_files want = o;
                want.ver = WF_FILES_VER, want.id = -3, want.grain = 0, want.hal = 0, want.bloom = 0, want.streak = 0;
                v4 = v4 && !memcmp(&m4, &want, sizeof(want)) && !memcmp(&m4, &m5, sizeof(m5));
            }
        CHECK(WF_FILES_VER == 5 && v4, "versions 2 and 3: film OFF (kept), effects OFF, the rest kept, version 5; loaded "
                                       "again: no change");
        {
            /* version 4 -> 5 (owner 12-21): the film rows kept as they are, only the version (tclight: Windy Natural) */
            const wf_files o{4, 3, 70, -2, 75, 90, 1, 0, 2, 3, 2, 1, 1}, m5 = wf_files_start(o);
            wf_files want = o;
            want.ver = 5;
            CHECK(!memcmp(&m5, &want, sizeof(want)), "version 4: film %d, grain %d, halation %d kept, version 5", m5.id,
                  m5.grain, m5.hal);
        }
        {
            static const char *const HN[5] = {"OFF", "WIDE", "TIGHT", "WRAP", "LAB"};
            bool hn = WF_NHAL == 5;
            for (int h = 0; hn && h < 5; h++)
                hn = !strcmp(WF_HAL_NAMES[h], HN[h]);
            CHECK(hn, "Halation: five names in the PC's order, the pick its value (LENSFX 7.3)");
            /* a version 4 file of WRAP (3) on the page: WRAP */
            const wf_files l4{4, 3, 70, 0, 50, 85, 0, 2, 3, 0, 0, 2, 0};
            wf_page e = wf_page{0, {}, -1, false, WF_STR_DEF, WF_CON_DEF, WF_HDR_DEF, 0, 0, 0, "", ""};
            wf_set_hal(e, wf_files_start(l4).hal, 0);
            CHECK(!strcmp(WF_HAL_NAMES[e.hal], "WRAP"), "files: version 4's 3 shows WRAP (%d)", e.hal);
        }
        wf_page d = wf_page{0, {}, -1, false, WF_STR_DEF, WF_CON_DEF, WF_HDR_DEF, 0, 0, 0, "", ""};
        wf_set(d, m.id, m.str, m.ei, m.con, m.hdr), wf_set_grain(d, m.grain, m.gauge), wf_set_hal(d, m.hal, m.bloom),
            wf_set_streak(d, m.streak, m.sstr, m.scol);
        CHECK(wf_con_pct(d) == 50 && wf_hdr_pct(d) == WF_HDR_PCT_DEF && d.ei == 0 && d.grain == 0 && d.hal == 0 &&
                  d.bloom == 0 && d.streak == 0 && wf_str_pct(d) == 85,
              "the start-over on the page: 50 %%, HDR at its default, EI 0, effects OFF, strength 85 %%");
    }
    {
        static const int SP[][2] = {{30, 0}, {40, 0}, {41, 1}, {50, 1}, {65, 2}, {85, 3}, {93, 4}, {100, 4}, {0, 0}};
        for (const auto &p : SP)
        {
            wf_set(g, 59, p[0], 0, p[0]);
            CHECK(g.str == p[1], "strength file %d -> index %d (%d)", p[0], p[1], g.str);
        }
        static const int CP[][2] = {{0, 0}, {-9, 0}, {12, 0}, {13, 1}, {37, 1}, {50, 2}, {63, 3}, {85, 3}, {88, 4}, {130, 4}};
        for (const auto &p : CP)
        {
            wf_set(g, 59, 100, 0, p[0]);
            CHECK(g.con == p[1], "contrast file %d -> index %d (%d)", p[0], p[1], g.con);
        }
        wf_set(g, 59, 100, 0);
        CHECK(wf_con_pct(g) == 50 && wf_hdr_pct(g) == WF_HDR_PCT_DEF, "no contrast files: the defaults 50 %%, HDR 100 %%");
        static const int HP[][2] = {{70, 0}, {40, 0}, {74, 0}, {76, 1}, {83, 2}, {87, 2}, {88, 3}, {96, 4}, {140, 4}};
        for (const auto &p : HP)
        {
            wf_set(g, 59, 100, 0, 50, p[0]);
            CHECK(g.hdr == p[1], "HDR contrast file %d -> index %d (%d)", p[0], p[1], g.hdr);
        }
    }
    g.ei = 5;
    CHECK(wf_press(g, WF_R_EI, 1, false) && g.ei == 6 && !wf_press(g, WF_R_EI, 1, false) && g.ei == 6 &&
              wf_press(g, WF_R_EI, 0, true) && g.ei == -3 && !wf_press(g, WF_R_EI, -1, false) && g.ei == -3 &&
              wf_press(g, WF_R_EI, 1, false) && g.ei == -2,
          "LUT EI: clamps, Cross wraps (%d)", g.ei);
    /* the files' values back: wf_set, and what the block takes (wf_publish) */
    int seq0 = 0;
    wf_set(g, 59, 100, 2);
    CHECK(wf_id(g) == 59 && g.str == WF_STR_DEF && g.ei == 2, "wf_set 59 / 100 / +2");
    wf_set(g, -12, 100, 2);
    CHECK(!g.on && wf_pick_id(g) == 12 && wf_file_id(g) == -12, "wf_set -12: OFF, 12 kept");
    wf_set(g, 0, 100, 2);
    CHECK(!g.on && wf_pick_id(g) == 59, "wf_set 0 (wf4's OFF): OFF, 59 kept");
    wf_set(g, 99, 30, 9);
    CHECK(wf_id(g) == 0 && wf_pick_id(g) == 59 && g.str == 0 && g.ei == 6, "wf_set: a film not in the list is OFF, EI clamped");
    wf_set(g, 59, 70, 2, 25, 90);
    seq0 = g_wf_live_seq;
    wf_publish(g);
    CHECK(g_wf_live_seq == seq0 + 1 && g_wf_live_str == 70 && g_wf_live_con == 25 && g_wf_live_hdr == 90,
          "wf_publish: strength 70, contrast 25, HDR contrast 90");
    wf_set(g, -99, 30, 2);
    CHECK(wf_id(g) == 0 && wf_pick_id(g) == 59, "wf_set -99: OFF, 59 kept");
    seq0 = g_wf_live_seq;
    wf_publish(g);
    CHECK(g_wf_live_seq == seq0 + 1 && g_wf_live_id == 0, "wf_publish OFF: the block gets 0");
    wf_set(g, 59, 30, 2);
    seq0 = g_wf_live_seq;
    wf_publish(g);
    CHECK(g_wf_live_seq == seq0 + 1 && g_wf_live_id == 59 && g_wf_live_str == 30 && g_wf_live_ei == 2, "wf_publish");
    md_build_wf_page(g);
    CHECK(!strcmp(g.pill, "59 CINE NATURAL") && strstr(g.help, "Film LUT, 10 of 23"), "id 59: \"%s\" / \"%s\"", g.pill,
          g.help);
    /* owner 12-17 "để cái cinenatural là film 1": menu.inc puts 59 first (wf_lead_first); shown as 1, the id stays 59,
     * the others keep their order behind it and are shown one higher; Left from 1 goes round to the last */
    {
        wf_page h;
        wf_fill(h, 72, "Cine Natural");
        wf_lead_first(h.e, h.n);
        CHECK(h.e[0].id == 59 && h.e[1].id == 1 && h.e[58].id == 58 && h.e[59].id == 60 && h.e[71].id == 72,
              "wf_lead_first: %d %d %d %d %d", h.e[0].id, h.e[1].id, h.e[58].id, h.e[59].id, h.e[71].id);
        CHECK(wf_default_pick(h) == 0, "wf_lead_first: the default pick is the first");
        wf_set(h, 59, 100, 0);
        md_build_wf_page(h);
        CHECK(h.pick == 0 && wf_pick_id(h) == 59 && !strcmp(h.pill, "1 CINE NATURAL") &&
                  strstr(h.help, "Film LUT, 1 of 23"),
              "59 first: \"%s\" / \"%s\"", h.pill, h.help);
        wf_set(h, -59, 100, 0);
        md_build_wf_page(h);
        CHECK(!strcmp(h.pill, "OFF") && strstr(h.help, "back to 1 Cine Natural."), "59 first, OFF: \"%s\"", h.help);
        wf_set(h, 1, 100, 0);
        md_build_wf_page(h);
        CHECK(h.pick == 1 && !strcmp(h.pill, "2 CINE NATURAL"), "id 1 second: \"%s\"", h.pill);
        wf_set(h, 59, 100, 0);
        wf_step_film(h, -1);
        CHECK(wf_pick_id(h) == 72 && h.on, "Left from 1 goes to the last: %d", wf_pick_id(h));
        wf_page one;
        wf_fill(one, 3, "X"); /* no 59: the order is films.json's */
        wf_lead_first(one.e, one.n);
        CHECK(one.e[0].id == 1 && one.e[2].id == 3, "wf_lead_first without 59");
        wf_lead_first(one.e, 0);
    }
    /* Square from every other page opens WINDYLIGHTING at row 0 and Circle goes back there; Square on a WindyFilm page
     * the next, round: WINDYLIGHTING, ADVANCED · FILM, ADVANCED · LENS, ADVANCED · EXTRA (where it came from kept); Circle on any of
     * them goes back there; Circle elsewhere: nothing */
    for (int p = 0; p < MD_PAGES; p++)
    {
        int tp = -9, tr = -9;
        if (wf_page_is_wf(p))
            continue;
        CHECK(!wf_nav(g, p, 2, false, true, &tp, &tr), "Circle on page %d: not WindyFilm's", p);
        CHECK(wf_nav(g, p, 2, true, false, &tp, &tr) == 1 && tp == MD_WF && tr == 0, "Square on page %d", p);
        CHECK(wf_nav(g, MD_WF, 1, false, true, &tp, &tr) == 1 && tp == p && tr == 2, "Circle back to page %d row 2 (%d %d)",
              p, tp, tr);
        CHECK(wf_nav(g, MD_WF, 3, true, false, &tp, &tr) == 1 && tp == MD_WA && tr == 0, "Square on WINDYLIGHTING: ADVANCED FILM");
        CHECK(wf_nav(g, MD_WA, 3, true, false, &tp, &tr) == 1 && tp == MD_WL && tr == 0, "Square on ADVANCED FILM: ADVANCED LENS");
        CHECK(wf_nav(g, MD_WL, 1, true, false, &tp, &tr) == 1 && tp == MD_WX && tr == 0, "Square on ADVANCED LENS: ADVANCED EXTRA");
        CHECK(wf_nav(g, MD_WX, 1, true, false, &tp, &tr) == 1 && tp == MD_WF && tr == 0, "Square on ADVANCED EXTRA: WINDYLIGHTING");
        for (int q : {MD_WF, MD_WA, MD_WL, MD_WX})
            CHECK(wf_nav(g, q, 1, false, true, &tp, &tr) == 1 && tp == p && tr == 2,
                  "Circle on page %d: back to page %d row 2 (%d %d)", q, p, tp, tr);
        CHECK(wf_nav(g, MD_WL, 1, false, false, &tp, &tr) == 0, "no press on ADVANCED LENS: no move");
    }
    /* a page with no rows (a later step's, before it lands) is skipped by Square */
    {
        int tp = -9, tr = -9;
        const int keep = g_wf_pg[WF_PG_WA].n;
        g_wf_pg[WF_PG_WA].n = 0;
        CHECK(wf_nav(g, MD_WF, 0, true, false, &tp, &tr) == 1 && tp == MD_WL, "Square past an empty page: %d", tp);
        g_wf_pg[WF_PG_WA].n = keep;
        CHECK(wf_nav(g, MD_WF, 0, true, false, &tp, &tr) == 1 && tp == MD_WA, "and to it again: %d", tp);
    }
    /* owner 12-17 ("bấm tròn mãi mà ko thoát được"): Circle went round between WINDYFILM and the Trainer for ever. The
     * pad's order (menu.inc): tr_nav (Triangle / Circle / Cross), then wf_nav (Square / Circle), wf_tr_unloop after a
     * Circle move; Circle on the main page closes the menu (page -1 here) */
    {
        auto press = [&](tr_back &bk, int &page, int &row, bool tri, bool cir, bool cro, bool sq) {
            int tp = 0, tr = 0;
            const int n = tr_nav(bk, page, row, tri, cir, cro, &tp, &tr);
            if (n > 0)
            {
                if (cir && !tri)
                    wf_tr_unloop(g, bk, page, tp);
                page = tp, row = tr;
            }
            else if (n == 0 && wf_nav(g, page, row, sq, cir, &tp, &tr))
            {
                if (cir && !sq)
                    wf_tr_unloop(g, bk, page, tp);
                page = tp, row = tr;
            }
            else if (n == 0 && cir && page == 0)
                page = -1;
        };
        /* the Circles from (page, row) until the menu closes; -1: still open after 12 */
        auto circles = [&](tr_back &bk, int page, int row, int *first) {
            for (int k = 1; k <= 12; k++)
            {
                press(bk, page, row, false, true, false, false);
                if (k == 1)
                    *first = page;
                if (page < 0)
                    return k;
            }
            return -1;
        };
        struct
        {
            const char *name;
            const char *keys; /* T Triangle, X Cross (on TRAINER: its WORLD row), S Square, from the main page */
            int first;        /* where the first Circle goes */
        } seqs[] = {{"main > TRAINER > WORLD > Square > Triangle", "TXST", MD_WF},
                    {"main > Square > Triangle", "ST", MD_WF},
                    {"main > Triangle > Square", "TS", MD_TR},
                    {"main > Triangle > Square > Square (ADVANCED FILM) > Triangle", "TSST", MD_WA},
                    {"main > TRAINER > WORLD > Square", "TXS", MD_TRP + (TR_R_WORLD - TR_R_PLAYER)},
                    {"main > Triangle > Square > Square", "TSS", MD_TR},
                    {"main > Triangle > Square x3 (ADVANCED LENS)", "TSSS", MD_TR},
                    {"main > Triangle > Square x3 > Triangle", "TSSST", MD_WL},
                    {"main > TRAINER > WORLD > Square x3 > Triangle", "TXSSST", MD_WL},
                    {"main > Square x4 (ADVANCED EXTRA) > Triangle", "SSSST", MD_WX},
                    {"main > Square x5 (round) > Triangle", "SSSSST", MD_WF}};
        for (const auto &q : seqs)
        {
            tr_back bk = {0, 0};
            g.back_page = -1, g.back_row = 0;
            int page = 0, row = 0;
            for (const char *c = q.keys; *c; c++)
            {
                if (*c == 'X')
                    row = TR_R_WORLD;
                press(bk, page, row, *c == 'T', false, *c == 'X', *c == 'S');
            }
            int first = -9;
            const int n = circles(bk, page, row, &first);
            CHECK(n > 0 && n <= 4 && first == q.first, "%s: Circle closes the menu in %d presses (first to page %d, want %d)",
                  q.name, n, first, q.first);
        }
    }
    /* the owner's films.json, when given: every film's pill and help fit */
    const char *luts = getenv("WF_LUTS");
    if (luts && *luts)
    {
        char path[512];
        snprintf(path, sizeof(path), "%s/films.json", luts);
        FILE *f = fopen(path, "rb");
        static char js[32768];
        const size_t got = f ? fread(js, 1, sizeof(js), f) : 0;
        if (f)
            fclose(f);
        wf_fill(g, 0, "");
        g.n = wf_list_parse(js, got, g.e, WF_ID_MAX);
        wf_lead_first(g.e, g.n); /* as menu.inc */
        CHECK(g.n == 72, "WF_LUTS films.json: %d films", g.n);
        g.pick = wf_default_pick(g);
        md_build_wf_page(g);
        char want[96];
        snprintf(want, sizeof(want), "Cross: back to 1 %s.", g.pick >= 0 ? g.e[g.pick].name : "?");
        CHECK(wf_pick_id(g) == 59 && !strcmp(g.pill, "OFF") && strstr(g.help, want), "films.json OFF: \"%s\"", g.help);
        float widest = 0.f;
        char widest_s[48] = "";
        for (int k = 0; k <= g.n; k++)
        {
            g.on = k > 0, g.pick = k > 0 ? k - 1 : wf_default_pick(g);
            snprintf(where, sizeof(where), "films.json %s %d", g.on ? "ON" : "OFF", k);
            wf_check_page(g, where);
            const float w = md_text_w(MF_PILL, g.pill, 2.f);
            if (w > widest)
                widest = w, snprintf(widest_s, sizeof(widest_s), "%s", g.pill);
        }
        printf("WINDYFILM: the owner's %d films, widest pill %.0f px of %.0f (\"%s\")\n", g.n, (double)widest, (double)WF_PILL_MAX, widest_s);
    }
}
static void test_trainer_rows(void)
{
    const int NW = (int)(sizeof(TR_WANT_ROWS) / sizeof(TR_WANT_ROWS[0]));
    int nrd = 0;
    for (int p = MD_TRP; p <= MD_TRO; p++)
        for (int r = 0; r < TR_SUB_NROWS[p - MD_TRP]; r++)
            if (tr_rowdef_of(p, r))
            {
                nrd++;
                bool found = false;
                for (int i = 0; i < NW; i++)
                    found |= TR_WANT_ROWS[i].page == p && TR_WANT_ROWS[i].row == r;
                CHECK(found, "page %d row %d: a round 2 row the test does not list", p, r);
            }
    CHECK(nrd == NW, "%d round 2 rows, the test lists %d", nrd, NW);
    CHECK(TR_P_NROWS == 10 && TR_P_JUMP == 7 && TR_P_IGNORED == 9,
          "PLAYER: 10 rows (3.3, T10's Super jump, then the gap list's No ragdoll and Ignored by)");
    CHECK(TR_W_NROWS == 3 && TR_W_WSET == 2, "WEAPONS: 3 rows, T12's Weapon set last (3.4)");
    CHECK(TR_V_NROWS == 7 && TR_V_SPAWN == 0 && TR_V_FLIP == 3 && TR_V_WASH == 6,
          "VEHICLE: 7 rows, Spawn first (3.5), the gap list's Top speed, Seatbelt and Wash last");
    CHECK(TR_O_NROWS == 8, "WORLD: 8 rows (3.6)");
    char where[128];
    for (int st = 0; st < 4; st++)
        for (int bm = -2; bm < TR_N_COUNT; bm++)
            for (int nw = 0; nw < 18; nw++)
            {
                const int iv = nw % 6 / 2 - 1; /* in a vehicle: not known, on foot, in one */
                const int sp = nw / 6;         /* Spawn: 0 found, 1 the function's bytes not found, 2 spawning */
                tr_page_state s = {};
                s.in_veh = iv;
                s.spawn_ok = sp != 1, s.spawning = sp == 2;
                s.state = st, s.why = st == TR_ST_READY ? TR_WHY_READY : TR_WHY_NOT_STORY, s.clock = "12.00";
                s.bound = bm == -2 ? TR_ALL_BOUND : bm == -1 ? 0u : (TR_ALL_BOUND & ~TR_BIT(bm));
                s.season_ok = true;
                s.hold[TR_H_NOWANTED] = (uint8_t)(nw & 1);
                md_build_tr_page(s);
                snprintf(where, sizeof(where), "state %d bound %d never wanted %d in a vehicle %d spawn %d", st, bm, nw & 1,
                         iv, sp);
                for (int k = 0; k < TR_NSUB; k++)
                    tr_check_rows(g_tr_sub_items[k], TR_SUB_NROWS[k], TR_SUB_TITLES[k], where);
                for (int i = 0; i < NW; i++)
                {
                    const tr_want_row &w = TR_WANT_ROWS[i];
                    const tr_rowdef &d = *tr_rowdef_of(w.page, w.row);
                    const md_item &it = g_tr_sub_items[w.page - MD_TRP][w.row];
                    CHECK(it.label && !strcmp(it.label, w.label) && it.nvals == w.nvals &&
                              (!w.nvals || (!strcmp(it.vals[0], w.v0) && !strcmp(it.vals[w.nvals - 1], w.vlast))),
                          "%s: %s's label and values (section 3)", where, w.label);
                    const int rule = st == TR_ST_READY ? ((s.bound & d.need) == d.need ? -1 : 2) : st == TR_ST_NOTSTORY ? 1 : 0;
                    const char *const why[3] = {TR_NEEDS_TICK_SUB, TR_NEEDS_STORY, TR_NEEDS_ID};
                    const char *l1_end = strchr(w.help, '\n');
                    const std::string l1(w.help, l1_end ? (size_t)(l1_end - w.help) : strlen(w.help));
                    const bool r4 = rule < 0 && w.page == MD_TRP && w.row == TR_P_WANTED && (nw & 1);
                    const bool r5 = rule < 0 && w.page == MD_TRV &&
                                    (w.row == TR_V_REPAIR || w.row == TR_V_FLIP || w.row == TR_V_WASH) && iv == 0;
                    const bool spawn = rule < 0 && w.page == MD_TRV && w.row == TR_V_SPAWN && sp;
                    if (rule >= 0)
                        CHECK(it.greyed && it.help == std::string(why[rule]) + "\n" + l1, "%s: %s greyed by rule %d: \"%s\"",
                              where, w.label, rule + 1, it.help);
                    else if (r4)
                        CHECK(it.greyed && it.help == std::string(TR_NEEDS_NO_NOWANTED) + "\n" + l1,
                              "%s: Wanted level greyed while Never wanted is ON (rule 4)", where);
                    else if (r5)
                        CHECK(it.greyed && it.help == std::string(TR_NEEDS_VEH) + "\n" + l1,
                              "%s: %s greyed on foot (rule 5)", where, w.label);
                    else if (spawn) /* rule 3 (the function's bytes), rule 6 (in flight) */
                        CHECK(it.greyed && it.help == std::string(sp == 1 ? TR_NEEDS_ID : TR_NEEDS_SPAWNING) + "\n" + l1,
                              "%s: Spawn greyed (%s)", where, sp == 1 ? "rule 3: no spawn_ok" : "rule 6: spawning");
                    else
                        CHECK(!it.greyed && !strcmp(it.help, w.help), "%s: %s open, its own help", where, w.label);
                }
                if (bm == -2 && nw == 4 && (st == TR_ST_READY || st == TR_ST_NOTSTORY)) /* in a vehicle, Spawn found */
                    for (int k = 0; k < TR_NSUB; k++)
                        for (int sel = 0; sel < TR_SUB_NROWS[k]; sel++)
                        {
                            md_view v = {};
                            v.page = MD_TRP + k, v.sel = sel, v.real_fps = 40, v.gen_fps = 80;
                            for (int r = 0; r < TR_SUB_NROWS[k]; r++)
                                v.vals[r] = g_tr_sub_items[k][r].nvals ? (sel + r) % g_tr_sub_items[k][r].nvals : 0;
                            md_render(g_cv, v);
                        }
            }
    /* the presses (3.7): open (READY, all found), then greyed (NOT STORY) */
    for (int pass = 0; pass < 2; pass++)
    {
        tr_page_state s = {};
        s.state = pass ? TR_ST_NOTSTORY : TR_ST_READY, s.why = pass ? TR_WHY_NOT_STORY : TR_WHY_READY;
        s.bound = TR_ALL_BOUND, s.clock = "12.00", s.in_veh = 1, s.spawn_ok = true;
        md_build_tr_page(s);
        for (int i = 0; i < NW; i++)
        {
            const tr_want_row &w = TR_WANT_ROWS[i];
            const tr_rowdef &d = *tr_rowdef_of(w.page, w.row);
            const md_item &it = g_tr_sub_items[w.page - MD_TRP][w.row];
            CHECK(it.greyed == (pass == 1), "pass %d: %s greyed %d", pass, w.label, (int)it.greyed);
            const int n = w.nvals ? w.nvals : 1;
            for (int cur = 0; cur < n; cur++)
                for (int dd = -1; dd <= 1; dd++)
                    for (int cr = 0; cr < 2; cr++)
                    {
                        if (!dd && !cr)
                            continue;
                        const tr_press p = tr_pad_decide(w.page, w.row, it, cur, dd, cr != 0);
                        snprintf(where, sizeof(where), "pass %d %s cur %d d %d cross %d -> %d/%d/%d", pass, w.label, cur, dd,
                                 cr, p.kind, p.id, p.value);
                        if (d.hold >= 0 && TR_HOLD_NVALS[d.hold] == 2) /* OFF / ON: Left, Right or Cross toggles */
                            CHECK(pass ? p.kind == TR_PK_NONE
                                       : (p.kind == TR_PK_HOLD && p.id == d.hold && p.value == (cur ? 0 : 1)),
                                  "%s", where);
                        else if (d.hold >= 0) /* a value hold: steps, clamped at both ends; Cross nothing */
                        {
                            const int to = cur + dd;
                            const bool moves = !pass && dd && to >= 0 && to < n;
                            CHECK(moves ? (p.kind == TR_PK_HOLD && p.id == d.hold && p.value == to) : p.kind == TR_PK_NONE,
                                  "%s", where);
                        }
                        else if (d.pick >= 0) /* picks also while greyed; Cross applies when open */
                            CHECK(dd ? (p.kind == TR_PK_PICK && p.id == d.pick && p.value == (cur + n + dd) % n)
                                     : pass ? p.kind == TR_PK_NONE : (p.kind == TR_PK_REQ && p.id == d.req),
                                  "%s", where);
                        else /* an action: Cross when open (with or without a direction, as round 1's Clear weather) */
                            CHECK(cr && !pass ? (p.kind == TR_PK_REQ && p.id == d.req) : p.kind == TR_PK_NONE, "%s", where);
                    }
        }
    }
    /* Wanted level's pick values and Run speed's: what the tick is given */
    CHECK(TR_PICK_N[TR_PICK_WANTED] == 6 && TR_HOLD_NVALS[TR_H_RUN] == 4 && TR_HOLD_RUN_RATE[3] == 1.15f,
          "Wanted 0..5, Run speed up to +15%% (D4)");
    CHECK(TR_PICK_N[TR_PICK_VEH] == TR_NVEH && TR_NVEH <= MD_MAX_VALS, "Spawn: 16 picks, within a row's values");
    CHECK(TR_PICK_N[TR_PICK_WSET] == 3, "Weapon set: 3 picks");
    CHECK(strstr(TR_W_ROWS[TR_W_WSET].help, "Replaces what you carry") == TR_W_ROWS[TR_W_WSET].help &&
              strstr(TR_W_ROWS[TR_W_WSET].help, "Kept by your save") &&
              strstr(TR_W_ROWS[TR_W_WSET].grey[0], "Replaces what you carry"),
          "Weapon set: its first help line says it replaces the loadout and the save keeps it (also when greyed)");
    CHECK(!strcmp(TR_HELP_VEHICLE, "Spawn, repair, god mode, top speed, seatbelt, wash.\nCross opens the page."),
          "TRAINER's Vehicle row names Spawn (T9) and the gap list's rows");
}

/* V1 (THIET-KE-VICETUNER-PORT.md 3.1): the Field of view row's eight values, its help, and the live rule - the live
 * word is written only when the launch word says the view code went in; 100 % writes 100. PCTAB P9 (THIET-KE-PCTAB
 * 1.3): the PC's 70 .. 140 % with 100 % in OFF's place; no switch file = 100 % */
static int g_fov_sw[MD_FOV_NVALS + 1]; /* test_fov's switch files: their percents, 0 ends */
static void test_fov(void)
{
    const md_item &it = MD_IT[IT_FOV];
    static const char *const V[8] = {"70 %", "80 %", "90 %", "100 %", "110 %", "120 %", "130 %", "140 %"};
    CHECK(it.nvals == 8 && MD_FOV_NVALS == 8, "Field of view: %d values", it.nvals);
    for (int i = 0; i < 8 && i < it.nvals; i++)
    {
        CHECK(it.vals[i] && !strcmp(it.vals[i], V[i]), "Field of view value %d is %s", i, V[i]);
        CHECK(it.vals[i] && md_text_w(MF_PILL, it.vals[i], 2.f) < 330.f, "Field of view value %d fits its pill", i);
        CHECK(MD_FOV_PCT[i] == atoi(V[i]) && md_fov_on(i) == (i != MD_FOV_GAME), "pick %d -> %d %%", i, MD_FOV_PCT[i]);
    }
    CHECK(MD_FOV_PCT[MD_FOV_GAME] == 100 && !md_fov_on(-1) && !md_fov_on(8), "100 %%: the game's; out of range: no code");
    CHECK(strlen(it.label) <= 20, "Field of view label");
    check_help(it.help, "IT_FOV");
    CHECK(strstr(it.help, "narrower or wider") && strstr(it.help, "next launch") && strstr(it.help, "100 %"),
          "Field of view help: %s", it.help);
    uint32_t w = 12345;
    CHECK(!md_fov_live(5, 0, &w) && w == 12345, "launch word 0 (no view code): nothing written");
    CHECK(!md_fov_live(MD_FOV_GAME, 0, &w) && w == 12345, "launch word 0, 100 %%: nothing written");
    CHECK(!md_fov_live(2, 141, &w) && !md_fov_live(2, 69, &w) && !md_fov_live(2, 1000, &w),
          "a launch word no entry writes: nothing");
    /* lensview (#17, THIET-KE-LENSVIEW-1218.md 7): fov-100, the lens's own view's entry, writes launch word 100 */
    CHECK(!md_fov_code_in(0) && !md_fov_code_in(69) && md_fov_code_in(70) && md_fov_code_in(95) && md_fov_code_in(100) &&
              md_fov_code_in(140) && !md_fov_code_in(141),
          "md_fov_code_in: 70 .. 140, 100 included");
    CHECK(md_fov_live(2, 100, &w) && w == 90 && md_fov_live(MD_FOV_GAME, 100, &w) && w == 100,
          "launched at 100 %% (the lens's own view brought the code): the row is live too (90 %%, then 100 %%: %u)", w);
    CHECK(md_fov_live(2, 120, &w) && w == 90, "launched at 120 %%, pick 90 %%: the live word 90 (%u)", w);
    CHECK(md_fov_live(7, 120, &w) && w == 140, "launched at 120 %%, pick 140 %%: 140 (%u)", w);
    CHECK(md_fov_live(MD_FOV_GAME, 120, &w) && w == 100, "launched at 120 %%, 100 %%: 100, as shipped (%u)", w);
    CHECK(md_fov_live(0, 70, &w) && w == 70 && md_fov_live(4, 75, &w) && w == 110,
          "launched at 70 %% or VI-Patch's own 75 %%: live (70 %% %u)", w);
    CHECK(md_fov_live(9, 130, &w) && w == 100 && md_fov_live(-1, 130, &w) && w == 100, "a pick out of range: 100");
    /* the switch files -> the pick (menu.inc menu_read_values): none 100 %, one its own, two the widest; a stray
     * patch-fov-100 (no entry writes one) is not a pick */
    struct sw_case
    {
        int sw[4];
        int pick;
    };
    static const sw_case SW[] = {{{0}, MD_FOV_GAME}, {{70, 0}, 0},      {{90, 0}, 2},       {{110, 0}, 4},
                                 {{140, 0}, 7},      {{80, 130, 0}, 6}, {{100, 0}, MD_FOV_GAME}, {{100, 70, 0}, 0}};
    for (const sw_case &c : SW)
    {
        int n = 0;
        for (; n < 4 && c.sw[n]; n++)
            g_fov_sw[n] = c.sw[n];
        g_fov_sw[n] = 0;
        const int p = md_fov_from_switches([](int pct) {
            for (int k = 0; g_fov_sw[k]; k++)
                if (g_fov_sw[k] == pct)
                    return true;
            return false;
        });
        CHECK(p == c.pick, "switches %d %d: pick %d, want %d", c.sw[0], c.sw[1], p, c.pick);
    }
    CHECK(md_row_of(2, IT_FOV) >= 0, "Field of view on Game patches");
}

/* ViceTuner port (THIET-KE-VICETUNER-PORT.md 3.2-3.4): Tuning's Look & world row, the LOOK & WORLD page's rows in
 * every state, labels within 20 characters, every help two lines within 848 px, every value within its pill, and
 * md_render of every row selected */
static void lk_check_page(const char *where)
{
    int n = -1;
    const md_item *items = md_page_items(MD_LK, &n);
    CHECK(items == g_lk_items && n == g_lk_count && n >= 2 && n <= LK_NROWS && LK_NROWS <= MD_MAX_ITEMS,
          "%s: md_page_items gives %d rows", where, n);
    char w[160];
    for (int r = 0; r < g_lk_count; r++)
    {
        const md_item &it = g_lk_items[r];
        snprintf(w, sizeof(w), "%s row %d", where, r);
        CHECK(it.label && strlen(it.label) <= 20, "%s: label \"%s\" over 20 characters", w, it.label ? it.label : "(none)");
        const char *ic = it.icon ? it.icon : "";
        CHECK(*ic && md_glyph(MF_ICON, md_utf8(ic)), "%s: icon not in the icon face", w);
        check_help(it.help, w);
        for (const char *h = it.help ? it.help : "", *e; *h; h = *e ? e + 1 : e)
        {
            e = strchr(h, '\n');
            if (!e)
                e = h + strlen(h);
            CHECK(e - h <= 54, "%s: a help line of %d characters", w, (int)(e - h));
        }
        for (int v = 0; v < it.nvals; v++)
        {
            CHECK(it.vals[v] != nullptr, "%s: value %d", w, v);
            if (!it.vals[v])
                continue;
            for (const char *c = it.vals[v]; *c;)
            {
                const uint32_t cp = md_utf8(c); /* steps c past the character */
                CHECK(md_glyph(MF_PILL, cp) != nullptr, "%s: value \"%s\" has a character the pill face lacks", w,
                      it.vals[v]);
            }
            /* the row selected: its label whole (the regular face at worst) beside the pill (md_render's geometry).
             * Beside the greyed UNAVAILABLE pill, md_render's long-name rule (PCTAB P7, as WindyFilm's rows): the pill
             * down to the value + 82 - FABLE-VPVT-PCALIGN-1219 C8's TIMECYCLE BLOOM is 12 px over the full one there */
            char caps[64];
            const float tw = md_text_w(MF_PILL, it.vals[v], 2.f);
            const float pw = !strcmp(it.vals[v], "UNAVAILABLE") ? (float)(int)(tw + 82.f) : tw + 70.f + 36.f;
            const float room = (MD_W - MD_L + 6.f) - pw - 20.f - (MD_L + 82.f);
            const float need = md_text_w(MF_ROW, md_caps(it.label, caps, sizeof(caps)), 0.f);
            CHECK(need <= room, "%s: value \"%s\" too wide (label %.1f px, room %.1f)", w, it.vals[v], (double)need,
                  (double)room);
        }
    }
    for (int sel = 0; sel < g_lk_count; sel++)
    {
        md_view v = {};
        v.page = MD_LK, v.sel = sel, v.real_fps = 40, v.gen_fps = 80;
        for (int r = 0; r < g_lk_count; r++)
            v.vals[r] = g_lk_items[r].nvals > 0 ? (r + sel * 5) % g_lk_items[r].nvals : 0;
        md_render(g_cv, v);
    }
}
static void test_lookworld(void)
{
    build_main();
    const int row = md_row_of(1, IT_LOOKWORLD);
    CHECK(row >= 0 && row == g_md_rcount[1] - 1, "Tuning: Look & world is the last row (%d of %d)", row, g_md_rcount[1]);
    CHECK(g_md_rows[1][row >= 0 ? row : 0].nvals == 0, "Look & world is an action row");
    check_help(MD_IT[IT_LOOKWORLD].help, "IT_LOOKWORLD");
    CHECK(strstr(MD_IT[IT_LOOKWORLD].help, "HSgod") != nullptr, "the Tuning row names HSgod");
    /* Tuning at its most rows: LSFG in HDR */
    {
        md_state st = {};
        st.npresets = 1, st.preset_names[0] = "AUTO", st.preset_names[1] = "CUSTOM";
        st.v[IT_GEN] = GEN_LSFG, st.hdr = true;
        md_build_pages(st);
        CHECK(g_md_rcount[1] <= MD_MAX_ITEMS && md_row_of(1, IT_LOOKWORLD) == g_md_rcount[1] - 1,
              "LSFG in HDR: Tuning %d rows, Look & world last", g_md_rcount[1]);
        build_main();
    }
    /* DESIGN-GAMEBLOOM-1219 D1: ORIGINAL GAME SETTINGS - (Look,) Saturation, Exposure, Warmth, Timecycle bloom (was
     * Game bloom: FABLE-VPVT-PCALIGN-1219 C8), Film grain, Lens effects, Quality lock, LOD lock; an FSR4 build has the
     * Look on WINDYLIGHTING */
    {
        lk_page_state ps = {LK_ST_STOCK};
        md_build_lk_page(lk_defaults(), ps);
        static const char *const labels[] = {"Saturation", "Exposure",     "Warmth",       "Timecycle bloom",
                                             "Film grain", "Lens effects", "Quality lock", "LOD lock"};
        static const int ids[] = {LK_R_SAT, LK_R_EXP, LK_R_WARM, LK_R_GBLOOM, LK_R_GRAIN, LK_R_LENS, LK_R_QLOCK, LK_R_LLOCK};
        const int first = G6_FSR4_F4 ? 0 : 1;
        bool rows_ok = g_lk_count == 8 + first && g_lk_count <= MD_MAX_ITEMS &&
                       (first == 0 || (g_lk_rowid[0] == LK_R_LOOK && !strcmp(g_lk_items[0].label, "Look")));
        for (int r = 0; rows_ok && r < 8; r++)
            rows_ok = g_lk_rowid[first + r] == ids[r] && !strcmp(g_lk_items[first + r].label, labels[r]);
        CHECK(rows_ok, "ORIGINAL GAME SETTINGS: %d rows (want %d), in the design's order", g_lk_count, 8 + first);
        const md_item &tb = g_lk_items[first + 3];
        CHECK(tb.help && !strncmp(tb.help, "The game's bloom (timecycle). Lower: a smaller glow.\n", 53),
              "Timecycle bloom's help: \"%s\"", tb.help ? tb.help : "(none)");
        lk_check_page("Timecycle bloom's label and help");
        CHECK(!strcmp(MD_IT[IT_LOOKWORLD].label, "Original game") && strlen(MD_IT[IT_LOOKWORLD].label) == 13 &&
                  !strcmp(MD_IT[IT_LOOKWORLD].help,
                          "The game's own colour, bloom, grain and lens, and the\ntwo quality locks. From ViceTuner by HSgod."),
              "Tuning's row \"%s\" and its help", MD_IT[IT_LOOKWORLD].label);
        const float end = MD_L + 2 + md_text_w(MF_SUB, "ORIGINAL GAME SETTINGS", 7.f);
        CHECK(end < 747.f, "the title ORIGINAL GAME SETTINGS ends at x %.1f (the sun at 747)", end);
    }
    /* the six rows in every state x a spread of values: labels, helps, pills (lk_check_page), greyed UNAVAILABLE where
     * the payload refused the site (the locks not); the help's second line by the state */
    {
        struct spread
        {
            int gsat, gexp, gwarm, gbloom, ggrain, glens;
        } sp[] = {{100, 0, 0, 100, 1, 1},    {0, -150, -100, 0, 0, 0},   {180, 150, 100, 200, 1, 0},
                  {110, -30, 20, 50, 0, 1},  {90, 30, -20, 10, 1, 1},    {170, -10, -50, 125, 0, 0},
                  {100, 0, 0, 150, 1, 1},    {10, 10, 10, 25, 1, 1},     {180, -150, 100, 75, 0, 1}};
        for (int look = 0; look <= 9; look += 9)
            for (const spread &s : sp)
                for (int st = 0; st < LK_ST_COUNT; st++)
                {
                    lk_vals lv = lk_defaults();
                    lk_pick(lv, look);
                    lv.gsat = s.gsat, lv.gexp = s.gexp, lv.gwarm = s.gwarm, lv.gbloom = s.gbloom, lv.ggrain = s.ggrain,
                    lv.glens = s.glens;
                    lk_page_state ps = {st};
                    md_build_lk_page(lv, ps);
                    char w[96];
                    snprintf(w, sizeof(w), "ORIGINAL GAME SETTINGS look %d rows %d/%d/%d/%d/%d/%d state %d", look, s.gsat,
                             s.gexp, s.gwarm, s.gbloom, s.ggrain, s.glens, st);
                    lk_check_page(w);
                    for (int r = 0; r < g_lk_count; r++)
                    {
                        const int id = g_lk_rowid[r];
                        const md_item &it = g_lk_items[r];
                        const bool six = id >= LK_R_SAT && id <= LK_R_LENS;
                        if (id == LK_R_LOOK)
                            continue;
                        if (!six)
                        {
                            CHECK(!it.greyed && it.nvals == 2, "%s row %d: a lock, never greyed", w, r);
                            continue;
                        }
                        if (st == LK_ST_BYTES)
                        {
                            CHECK(it.greyed && it.nvals == 1 && !strcmp(it.vals[0], "UNAVAILABLE"),
                                  "%s row %d: greyed UNAVAILABLE", w, r);
                            continue;
                        }
                        const char *second = it.help ? strchr(it.help, '\n') : nullptr;
                        const char *want = st == LK_ST_READY    ? "\nLive."
                                           : st == LK_ST_NEXT   ? "\nRestart the game once to put it in; then it is live."
                                           : st == LK_ST_NOTICK ? "\nWaiting: no game frame for 5 s. Back by itself."
                                                                : "\nThe first change needs a restart; after that, live.";
                        CHECK(!it.greyed && second && !strcmp(second, want), "%s row %d: the help's second line by state", w, r);
                        const int val = lk_row_val(lv, id);
                        CHECK(val >= 0 && val < it.nvals, "%s row %d: value %d of %d", w, r, val, it.nvals);
                    }
                }
        /* the pills' texts */
        lk_vals lv = lk_defaults();
        lv.gsat = 180, lv.gexp = -150, lv.gwarm = -100, lv.gbloom = 0, lv.ggrain = 0, lv.glens = 0;
        lk_page_state ps = {LK_ST_READY};
        md_build_lk_page(lv, ps);
        auto pill = [&](int id) -> const char * {
            for (int r = 0; r < g_lk_count; r++)
                if (g_lk_rowid[r] == id)
                    return g_lk_items[r].vals[g_lk_items[r].nvals > 1 ? lk_row_val(lv, id) : 0];
            return "";
        };
        CHECK(!strcmp(pill(LK_R_SAT), "180 %") && !strcmp(pill(LK_R_EXP), "-1.5") && !strcmp(pill(LK_R_WARM), "-100") &&
                  !strcmp(pill(LK_R_GBLOOM), "OFF") && !strcmp(pill(LK_R_GRAIN), "OFF") && !strcmp(pill(LK_R_LENS), "OFF"),
              "the pills at one end: %s %s %s %s %s %s", pill(LK_R_SAT), pill(LK_R_EXP), pill(LK_R_WARM), pill(LK_R_GBLOOM),
              pill(LK_R_GRAIN), pill(LK_R_LENS));
        lv.gsat = 110, lv.gexp = 30, lv.gwarm = 20, lv.gbloom = 200, lv.ggrain = 1, lv.glens = 1;
        md_build_lk_page(lv, ps);
        CHECK(!strcmp(pill(LK_R_SAT), "110 %") && !strcmp(pill(LK_R_EXP), "+0.3") && !strcmp(pill(LK_R_WARM), "+20") &&
                  !strcmp(pill(LK_R_GBLOOM), "200 %") && !strcmp(pill(LK_R_GRAIN), "GAME") && !strcmp(pill(LK_R_LENS), "GAME"),
              "the pills: %s %s %s %s %s %s", pill(LK_R_SAT), pill(LK_R_EXP), pill(LK_R_WARM), pill(LK_R_GBLOOM),
              pill(LK_R_GRAIN), pill(LK_R_LENS));
        lv = lk_defaults();
        md_build_lk_page(lv, ps);
        CHECK(!strcmp(pill(LK_R_SAT), "100 %") && !strcmp(pill(LK_R_EXP), "0.0") && !strcmp(pill(LK_R_WARM), "0") &&
                  !strcmp(pill(LK_R_GBLOOM), "100 %"),
              "the pills at the game's own");
        /* FABLE-VPVT-PCALIGN-1219 C7: Saturation on a 5 grid (the ViceTuner tab's 75 / 125 %): its pill, Left / Right
         * by 5, the file's value kept */
        lv.gsat = 75;
        md_build_lk_page(lv, ps);
        CHECK(!strcmp(pill(LK_R_SAT), "75 %"), "Saturation 75 %%: \"%s\"", pill(LK_R_SAT));
        lk_check_page("Saturation 75 %");
        {
            lk_vals a = lv, b = lv, c = lk_defaults();
            CHECK(lk_step(a, LK_R_SAT, -1, false) && a.gsat == 70 && lk_step(b, LK_R_SAT, 1, false) && b.gsat == 80,
                  "Saturation 75 %%: Left 70, Right 80 (%d %d)", a.gsat, b.gsat);
            CHECK(lk_parse("profile=0 gsat=125", c) == 1 && c.gsat == 125, "gsat=125 kept (%d)", c.gsat);
        }
        lv = lk_defaults();
        /* every Timecycle bloom pill on the page, selected */
        for (int i = 0; i < LK_NGBLOOM; i++)
        {
            lv.gbloom = LK_GBLOOM_PCT[i];
            md_build_lk_page(lv, ps);
            CHECK(!strcmp(pill(LK_R_GBLOOM), LK_GBLOOM_NAMES[i]), "Timecycle bloom %d %%: \"%s\"", LK_GBLOOM_PCT[i],
                  pill(LK_R_GBLOOM));
            lk_check_page("Timecycle bloom's pills");
        }
    }
    /* WMENU3 3.1: the Look holds the film and Windy Natural while picked, unless the payload refused it */
    {
        lk_vals off = lk_defaults(), on = lk_defaults();
        lk_pick(on, 6);
        CHECK(!lk_holds(off, false) && !lk_holds(off, true) && lk_holds(on, false) && !lk_holds(on, true),
              "lk_holds: OFF never, a look unless refused");
        lk_vals kept = on;
        (void)lk_step(kept, LK_R_LOOK, 0, true);
        CHECK(!lk_holds(kept, false) && kept.kept == 6, "OFF with 6 kept: no hold");
    }
#if G6_FSR4_F4
    /* WMENU3 L6: the Look on WINDYLIGHTING, right before Lighting (last without a lighting table), every caps */
    {
        CHECK(WF_R_AMT == WF_R_LOOK - 1 && WF_R_DOF == WF_R_LOOK + 1 && WF_R_DBOOSTAT == WF_R_LOOK + 6 &&
                  WF_R_HALSTR == WF_R_DBOOSTAT + 1 && WF_R_INPUT == WF_R_HALSTR + 1 && WF_R_MIST == WF_R_INPUT + 1 &&
                  WF_R_XCA == WF_R_MIST + 1 && WF_R_XDISTORT == WF_R_XCA + 4 && WF_R_CGPRESET == WF_R_XDISTORT + 1 &&
                  WF_R_CGMODE == WF_R_CGPRESET + 1 &&
                  WF_R_CGREACH == WF_R_CGMODE + 5 && WF_R_XSOFT == WF_R_CGREACH + 1 && WF_R_LVIEW == WF_R_XSOFT + 1 &&
                  WF_R_DQUAL == WF_R_LVIEW + 1 && WF_R_GRAINHL == WF_R_DQUAL + 1 &&
                  WF_R_EV == WF_R_GRAINHL + 1 && WF_R_EV == WF_NIDS - 1 && WF_R_FILM == 0,
              "WF_R_LOOK after Lens amount, Step B's six after it, FILM3's after them, LENSFX's five, car gloss's seven, "
              "softlens's, lensview's, DOF quality, grainhl, O17's last, none moved");
        static wf_page g;
        for (int films = 0; films <= 1; films++)
            for (int caps = 0; caps <= 1; caps++)
                for (int light = 0; light <= 1; light++)
                    for (int st = 0; st < LK_ST_COUNT; st++)
                        for (int on = 0; on <= 1; on++)
                        {
                            wf_fill(g, films ? 72 : 0, films ? "Cine Natural" : "");
                            g_wf_caps = caps ? WF_CAP_LENS : 0u;
                            g_wf_light_rs = light ? TC_RS_GAME : -1;
                            lk_vals lv = lk_defaults();
                            lk_pick(lv, on ? 9 : 0);
                            g_wf_look_item = lk_look_item(lv, st);
                            g_wf_look_val = lk_row_val(lv, LK_R_LOOK);
                            g_wf_hold = lk_holds(lv, st == LK_ST_BYTES) ? 1 : 0;
                            char w[160];
                            snprintf(w, sizeof(w), "WINDYLIGHTING Look: films %d caps %d light %d state %d on %d", films,
                                     caps, light, st, on);
                            wf_check_page(g, w);
                            const int lr = wf_row_of(MD_WF, WF_R_LOOK), n = g_wf_pg[WF_PG_WF].n;
                            CHECK(lr >= 0 && lr == (light ? n - 2 : n - 1) && wf_row_id(MD_WF, 0) == WF_R_FILM,
                                  "%s: Look at %d of %d", w, lr, n);
                            CHECK(n == (light ? 1 : 0) + (caps ? 7 : 5), "%s: %d rows", w, n);
                            const md_item *L = wf_it(WF_R_LOOK);
                            if (!L)
                                continue;
                            CHECK(!strcmp(L->label, "Look") && L->greyed == (st == LK_ST_BYTES) &&
                                      (st == LK_ST_BYTES ? L->nvals == 1 : L->nvals == 16 && !strcmp(L->vals[0], "OFF")),
                                  "%s: the Look row (not greyed by the films)", w);
                            const md_item *F = wf_it(WF_R_FILM);
                            CHECK(F && F->greyed == (!films || g_wf_hold), "%s: Film greyed %d", w, F ? F->greyed : -1);
                            md_view v = {};
                            v.page = MD_WF, v.sel = lr, v.real_fps = 40, v.gen_fps = 80;
                            for (int r = 0; r < n; r++)
                                v.vals[r] = wf_row_val(g, wf_row_id(MD_WF, r));
                            CHECK(v.vals[lr] == (on ? 9 : 0), "%s: the Look's value %d", w, v.vals[lr]);
                            md_render(g_cv, v);
                        }
        g_wf_caps = WF_CAPS, g_wf_light_rs = -1, g_wf_look_item = md_item{}, g_wf_look_val = 0;
        g_wf_hold = 0;
        wf_fill(g, 0, "");
        md_build_wf_page(g);
        /* the Look's pill and the help the hold gives Film fit WINDYLIGHTING */
        for (int p = 0; p < VT_PRESET_COUNT; p++)
            CHECK(md_text_w(MF_PILL, lk_look_caps(p), 2.f) <= WF_PILL_MAX, "look %d's pill", p);
    }
#endif
    for (int look = 0; look < VT_PRESET_COUNT; look++)
        for (int st = 0; st < LK_ST_COUNT; st++)
        {
            lk_vals lv = lk_defaults();
            lk_pick(lv, look);
            lk_page_state ps = {st};
            md_build_lk_page(lv, ps);
            char w[48];
            snprintf(w, sizeof(w), "LOOK & WORLD look %d state %d", look, st);
            lk_check_page(w);
        }
    CHECK(md_text_w(MF_SUB, "LOOK & WORLD", 0.f) > 0.f && md_glyph(MF_SUB, '&') != nullptr, "the title's '&'");
    /* the locks: any press toggles, the values follow */
    lk_vals v = lk_defaults();
    {
        lk_page_state ps = {LK_ST_READY};
        md_build_lk_page(v, ps);
    }
    CHECK(lk_step(v, LK_R_QLOCK, 1, false) && v.qlock == 1 && lk_row_val(v, LK_R_QLOCK) == 1, "Quality lock ON");
    CHECK(lk_step(v, LK_R_QLOCK, 0, true) && v.qlock == 0, "Quality lock OFF with Cross");
    CHECK(lk_step(v, LK_R_LLOCK, -1, false) && v.llock == 1 && lk_row_val(v, LK_R_LLOCK) == 1, "LOD lock ON");
    CHECK(!lk_step(v, LK_R_LLOCK, 0, false) && v.llock == 1, "no press, no change");
    CHECK(lk_row_val(v, LK_R_LOOK) == 0 && v.profile == 0, "the locks leave the Look alone");
    for (int r = 0; r < g_lk_count; r++)
        if (g_lk_rowid[r] == LK_R_QLOCK || g_lk_rowid[r] == LK_R_LLOCK)
            CHECK(strstr(g_lk_items[r].help, g_lk_rowid[r] == LK_R_QLOCK ? "next launch" : "Next launch"),
                  "the locks say next launch");
    {
        md_view mv = {};
        mv.page = MD_LK, mv.sel = 0;
        md_render(g_cv, mv);
    }
}

/* DESIGN-GAMEBLOOM-1219 commit 3: Upscaling's Original game row in the place of Game graphics (that one back with
 * /data/viceFx/ps5-fg-menu-gamegfx: the page has no room for both); Graphics menu stays; Circle on ORIGINAL GAME SETTINGS
 * goes back to the row it was opened from */
static void test_origgame(void)
{
    const md_item &it = MD_IT[IT_ORIGGAME];
    CHECK(!strcmp(it.label, "Original game") && it.nvals == 0 && !strcmp(it.help, MD_IT[IT_LOOKWORLD].help),
          "IT_ORIGGAME: an action row \"%s\", Tuning's help", it.label);
    check_help(it.help, "IT_ORIGGAME");
    for (int sw = 0; sw <= 1; sw++)
        for (int pro = 0; pro <= 1; pro++)
            for (int top = -1; top <= 0; top++)
            {
                md_state s = {};
                s.gamegfx_row = sw != 0, s.pro = pro != 0, s.render_top = top;
                s.npresets = 1, s.preset_names[0] = "AUTO", s.preset_names[1] = "CUSTOM";
                md_build_pages(s);
                const int gt0 = md_row_of(4, IT_GFXTAB), gg = md_row_of(4, IT_GAMEGFX), og = md_row_of(4, IT_ORIGGAME);
                const int gt = MD_GFXTAB_ROW ? gt0 : md_row_of(4, IT_ULKEEP); /* all39d: the row before it */
                /* seriess-rt: switch off = Game graphics, then Original game (MD_GAMEGFX_BESIDE) */
                const bool beside = MD_GAMEGFX_BESIDE && !MD_GFXTAB_ROW;
                CHECK(gt >= 0 && (MD_GFXTAB_ROW || gt0 < 0) &&
                          (sw ? gg == gt + 1 && og < 0 : beside ? gg == gt + 1 && og == gg + 1 : og == gt + 1 && gg < 0) &&
                          g_md_rcount[4] <= MD_MAX_ITEMS,
                      "switch %d pro %d render %d: Graphics menu %d, Game graphics %d, Original game %d (%d rows)", sw, pro,
                      top, gt, gg, og, g_md_rcount[4]);
                CHECK(md_row_of(4, IT_F4TAA) == (G6_FSR4_F4 ? (sw ? gg : og) + 1 : -1),
                      "switch %d: Game TAA under FSR4 right after it", sw);
                CHECK(md_row_of(1, IT_LOOKWORLD) == g_md_rcount[1] - 1, "switch %d: Tuning's Original game stays", sw);
                int pages = 0;
                for (int pg = 0; pg < MD_PAGES; pg++)
                    pages += md_row_of(pg, IT_ORIGGAME) >= 0;
                CHECK(pages == (sw ? 0 : 1), "switch %d: Upscaling's Original game on %d pages", sw, pages);
                /* the page drawn with the row selected */
                md_view v = {};
                v.page = 4, v.sel = sw ? gg : og, v.real_fps = 40, v.gen_fps = 80;
                md_render(g_cv, v);
                /* Circle on ORIGINAL GAME SETTINGS: back to the row it was opened from */
                int row = -9;
                if (!sw)
                    CHECK(lk_back_to(4, IT_ORIGGAME, &row) == 4 && row == og, "opened from Upscaling: back to its row (%d)",
                          row);
                row = -9;
                CHECK(lk_back_to(1, IT_LOOKWORLD, &row) == 1 && row == md_row_of(1, IT_LOOKWORLD),
                      "opened from Tuning: back to its row (%d)", row);
                row = -9;
                if (sw)
                    CHECK(lk_back_to(4, IT_ORIGGAME, &row) == 1 && row == md_row_of(1, IT_LOOKWORLD),
                          "the opening row gone: Tuning's (%d)", row);
            }
    build_main();
}

/* the Menu button row (menu_key.h; owner 12-13): beside Anti-Lag on Tuning in every state that leaves room - every
 * state of an FSR4 build - and on Game patches before Your XML patches only where Tuning is full (a build with LSFG,
 * LSFG in HDR); on exactly one page; its label within 20 characters, its values in the pill face and beside the label,
 * two help lines of at most 54 characters and 848 px a value; the help follows the value; every value drawn */
static void test_menukey(void)
{
    const md_item &it = MD_IT[IT_MENUKEY];
    CHECK(strcmp(it.label, "Menu button") == 0 && strlen(it.label) <= 20, "Menu button label \"%s\"", it.label);
    {
        const char *ic = it.icon ? it.icon : "";
        CHECK(*ic && md_glyph(MF_ICON, md_utf8(ic)), "Menu button icon in the icon face");
    }
    CHECK(it.nvals == MK_COUNT && MK_COUNT == 4, "Menu button: %d values", it.nvals);
    char caps[64];
    const float lw = md_text_w(MF_ROW, md_caps(it.label, caps, sizeof(caps)), 0.f);
    for (int k = 0; k < MK_COUNT; k++)
    {
        CHECK(it.vals[k] && strcmp(it.vals[k], MK_NAMES[k]) == 0, "Menu button value %d is %s", k, MK_NAMES[k]);
        if (!it.vals[k])
            continue;
        for (const char *c = it.vals[k]; *c;)
        {
            const uint32_t cp = md_utf8(c);
            CHECK(md_glyph(MF_PILL, cp) != nullptr, "Menu button value \"%s\": U+%04X not in the pill face", it.vals[k],
                  cp);
        }
        /* the row selected: the label whole beside the pill (md_render's geometry, as lk_check_page) */
        const float pw = md_text_w(MF_PILL, it.vals[k], 2.f) + 70.f + 36.f;
        const float room = (MD_W - MD_L + 6.f) - pw - 20.f - (MD_L + 82.f);
        CHECK(lw <= room && md_text_w(MF_PILL, it.vals[k], 2.f) < 330.f, "Menu button value \"%s\" too wide", it.vals[k]);
        char w[48];
        snprintf(w, sizeof(w), "MK_HELP[%d]", k);
        check_help(MK_HELP[k], w);
        for (const char *h = MK_HELP[k], *e; *h; h = *e ? e + 1 : e)
        {
            e = strchr(h, '\n');
            if (!e)
                e = h + strlen(h);
            CHECK(e - h <= 54, "%s: a help line of %d characters", w, (int)(e - h));
        }
    }
    CHECK(strstr(MK_HELP[MK_TOUCH], "L1 + R1") && strstr(MK_HELP[MK_TOUCH], "touchpad") &&
              strstr(MK_HELP[MK_TOUCH_HOLD], "1 second") && strstr(MK_HELP[MK_L3R3], "L3 + R3") &&
              strstr(MK_HELP[MK_L3R3_HOLD], "1 second") && strstr(MK_HELP[MK_L3R3_HOLD], "L3 + R3"),
          "each help says how to open the menu with its value");
    check_help(MD_IT[IT_TUNING].help, "IT_TUNING");
    CHECK(strstr(MD_IT[IT_TUNING].help, "menu button") != nullptr, "the Tuning row names the menu button");
    for (int gen = 0; gen < 3; gen++)
        for (int hdr = 0; hdr < 2; hdr++)
        {
            md_state s = {};
            s.render_top = 0, s.npresets = 1, s.preset_names[0] = "AUTO", s.preset_names[1] = "CUSTOM";
            s.v[IT_GEN] = gen, s.hdr = hdr != 0;
            md_build_pages(s);
            const bool full = !G6_FSR4_F4 && gen == GEN_LSFG && hdr; /* the one state Tuning has no room */
            const int t = md_row_of(1, IT_MENUKEY), p = md_row_of(2, IT_MENUKEY);
            if (!full)
                CHECK(t >= 0 && t == md_row_of(1, IT_ANTILAG) + 1 && md_row_of(1, IT_FAN) == t + 1 && p < 0,
                      "gen %d hdr %d: Menu button on Tuning at %d (Anti-Lag %d, Fan %d), Game patches %d", gen, hdr, t,
                      md_row_of(1, IT_ANTILAG), md_row_of(1, IT_FAN), p);
            else
                CHECK(t < 0 && p >= 0 && md_row_of(2, IT_XML) == p + 1 && md_row_of(2, IT_AUTO) == p - 1,
                      "LSFG in HDR: Menu button on Game patches at %d (Auto-launch %d, Your XML patches %d), Tuning %d", p,
                      md_row_of(2, IT_AUTO), md_row_of(2, IT_XML), t);
            int pages = 0;
            for (int pg = 0; pg < MD_PAGES; pg++)
            {
                pages += md_row_of(pg, IT_MENUKEY) >= 0;
                CHECK(g_md_rcount[pg] <= MD_MAX_ITEMS, "gen %d hdr %d: page %d has %d rows", gen, hdr, pg, g_md_rcount[pg]);
            }
            CHECK(pages == 1, "gen %d hdr %d: the Menu button on %d pages", gen, hdr, pages);
            CHECK(md_row_of(1, IT_LOOKWORLD) == g_md_rcount[1] - 1 && md_row_of(1, IT_SAVE) == md_row_of(1, IT_FAN) + 1,
                  "gen %d hdr %d: Fan, Save as preset, Look & world still last", gen, hdr);
            CHECK(md_row_of(2, IT_XML) == g_md_rcount[2] - 1, "gen %d hdr %d: Your XML patches still last", gen, hdr);
            /* the help follows the value (an unknown one: the default's), every value drawn with every row selected */
            const int page = t >= 0 ? 1 : 2, row = t >= 0 ? t : p;
            for (int k = -1; row >= 0 && k <= MK_COUNT; k++)
            {
                s.v[IT_MENUKEY] = k;
                md_build_pages(s);
                const char *h = g_md_rows[page][row].help;
                CHECK(h == MK_HELP[k >= 0 && k < MK_COUNT ? k : MK_TOUCH], "value %d: help \"%s\"", k, h ? h : "(none)");
                if (k < 0 || k >= MK_COUNT)
                    continue;
                for (int sel = 0; sel < g_md_rcount[page]; sel++)
                {
                    md_view v = {};
                    v.page = page, v.sel = sel, v.real_fps = 40, v.gen_fps = 80;
                    for (int i = 0; i < g_md_rcount[page]; i++)
                        v.vals[i] = g_md_rowid[page][i] >= 0 && g_md_rowid[page][i] < IT_COUNT ? s.v[g_md_rowid[page][i]]
                                                                                              : 0;
                    md_render(g_cv, v);
                }
            }
        }
    build_main();
}

/* F4t (THIET-KE-F4T-LSFG.md 4.2): LSFG beside FSR4 - the Generator row's press (md_f4_gen_next: menu.inc's rule of
 * 6c716a8 to the value while LSFG is not offered; MOTION -> FSR3 -> LSFG when it is), LSFG's help by its state, and the
 * row as before while it is not offered (f4t_gen -1) */
/* G1 (THIET-KE-FILMOFF-1218.md 5): the film's effects run with the film colour OFF too - their helps say so; two lines
 * each, as before */
static void test_filmoff_help(void)
{
    for (const char *h : {WF_H_GRAIN, WF_H_HAL, WF_H_MIST, WF_H_BLOOM, WL_H_STREAK, WL_H_FLARE})
    {
        const char *nl = strchr(h, '\n');
        CHECK(!strstr(h, "nly with a film") && (strstr(h, "film ON or OFF") || strstr(h, "Film ON or OFF") ||
                                                 strstr(h, "film\nON or OFF")) &&
                  nl && !strchr(nl + 1, '\n'),
              "filmoff help: \"%s\"", h);
    }
}

static void test_f4t_menu(void)
{
    /* all4: picking FSR3 or LSFG with the Frame gen row OFF turns it back ON at the layout it had; MOTION and ON leave it */
    for (int last = -1; last <= 4; last++)
    {
        const int on = last >= 1 && last <= 3 ? last : 1;
        CHECK(md_f4fg_for_gen(0, GEN_LSFG, last) == on && md_f4fg_for_gen(0, GEN_FSR3, last) == on,
              "OFF + LSFG / FSR3 (last %d): ON at %d", last, on);
        CHECK(md_f4fg_for_gen(0, GEN_MOTION, last) == 0, "OFF + MOTION (last %d): stays OFF", last);
        for (int f = 1; f <= 3; f++)
            for (int g = GEN_MOTION; g <= GEN_FSR3; g++)
                CHECK(md_f4fg_for_gen(f, g, last) == f, "ON %d + generator %d (last %d): unchanged", f, g, last);
    }
    int cases = 0;
    for (int n = 2; n <= 3; n++)
        for (int cur = -1; cur <= 3; cur++)
            for (int d = -1; d <= 1; d += 2)
            {
                int old = cur < 0 || cur >= n ? (d > 0 ? 0 : n - 1) : (cur + n + d) % n; /* menu.inc at 6c716a8 */
                if (old == GEN_LSFG)
                    old = (old + n + d) % n;
                CHECK(md_f4_gen_next(cur, d, n, false) == old, "not offered: n %d cur %d d %d: %d, was %d", n, cur, d,
                      md_f4_gen_next(cur, d, n, false), old);
                cases++;
            }
    CHECK(md_f4_gen_next(GEN_MOTION, 1, 3, true) == GEN_FSR3 && md_f4_gen_next(GEN_FSR3, 1, 3, true) == GEN_LSFG &&
              md_f4_gen_next(GEN_LSFG, 1, 3, true) == GEN_MOTION,
          "offered: right MOTION -> FSR3 -> LSFG -> MOTION");
    CHECK(md_f4_gen_next(GEN_MOTION, -1, 3, true) == GEN_LSFG && md_f4_gen_next(GEN_LSFG, -1, 3, true) == GEN_FSR3 &&
              md_f4_gen_next(GEN_FSR3, -1, 3, true) == GEN_MOTION,
          "offered: left the other way");
    CHECK(md_f4_gen_next(-1, 1, 3, true) == GEN_MOTION && md_f4_gen_next(7, -1, 3, true) == GEN_LSFG,
          "offered: from OTHER, an end");
    CHECK(md_f4_gen_next(GEN_MOTION, 1, 2, true) == GEN_LSFG && md_f4_gen_next(GEN_LSFG, 1, 2, true) == GEN_MOTION,
          "offered, no FSR3: MOTION <-> LSFG");
    CHECK(cases == 20, "%d cases", cases);
#if G6_FSR4_F4 && G6_FSR4_LSFG
    static_assert((int)MD_F4T_MS_4K == (int)F4S_MS_COUNT && (int)MD_F4T_MS_COUNT == (int)F4S_MS_COUNT + 2, "LSFG's states after FSR3's");
    for (int i = 0; i < MD_F4T_MS_COUNT; i++)
    {
        char w[48];
        snprintf(w, sizeof(w), "Generator LSFG, state %d", i);
        check_help(MD_GEN_F4T_HELP[i], w);
    }
    for (int st = -1; st < MD_F4T_MS_COUNT; st++)
        for (int gen = 0; gen < 3; gen++)
        {
            md_item r[3];
            gen_rows(true, gen, F4S_MS_WAIT, r, st);
            const char *want = gen == GEN_FSR3   ? MD_GEN_F4_FSR3_HELP[F4S_MS_WAIT]
                               : gen == GEN_MOTION ? MD_GEN_F4_MOTION_HELP
                               : st < 0           ? MD_GEN_F4_LSFG_HELP
                                                  : MD_GEN_F4T_HELP[st];
            CHECK(r[0].help == want, "f4t_gen %d, gen %d: the Generator row's help", st, gen);
            CHECK(r[0].nvals == 3 && !r[0].greyed, "f4t_gen %d, gen %d: three values, open", st, gen);
            if (r[1].nvals > 0 && gen == GEN_LSFG)
                CHECK(r[1].greyed && r[1].help == MD_FGMULT_X2_HELP, "f4t_gen %d: Multiplier X2 on LSFG", st);
        }
#endif
    build_main();
}

/* F4W S2 (THIET-KE-F4W-ONE-GEN.md 4.1, 6.3): one generator a session - the Generator row shows the pick; with the
 * generator this session runs (gen_run) the same, today's help for its state; another, "at the next launch"; none
 * (-1), the next launch with real frames only now, the row open while the Frame gen row is ON. The Multiplier row
 * follows what runs (with none, the pick) */
static void test_f4w_menu(void)
{
#if G6_FSR4_F4
    int cases = 0;
    for (int pick = GEN_MOTION; pick <= GEN_FSR3; pick++)
    {
        char w[64];
        snprintf(w, sizeof(w), "no frame gen, pick %d", pick);
        check_help(MD_GEN_NONE_HELP[pick], w);
        for (int run = GEN_MOTION; run <= GEN_FSR3; run++)
        {
            if (pick != run)
            {
                snprintf(w, sizeof(w), "pick %d, run %d", pick, run);
                check_help(MD_GEN_NEXT_HELP[pick][run], w);
            }
            else
                CHECK(MD_GEN_NEXT_HELP[pick][run] == nullptr, "the diagonal is never shown");
            md_item r[3], t[3];
            gen_rows(true, pick, F4S_MS_LIVE, r, -1, run);
            gen_rows(true, pick, F4S_MS_LIVE, t); /* today's: no one-generator rule */
            CHECK(r[0].nvals == 3 && !r[0].greyed, "pick %d, run %d: three values, open", pick, run);
            CHECK(r[0].help == (pick == run ? t[0].help : MD_GEN_NEXT_HELP[pick][run]), "pick %d, run %d: the help", pick,
                  run);
            /* the Multiplier row: greyed at X2 unless FSR3 runs */
            if (r[1].nvals > 0)
                CHECK(r[1].greyed == (run != GEN_FSR3) && (r[1].help == MD_FGMULT_X2_HELP) == (run != GEN_FSR3),
                      "pick %d, run %d: the Multiplier row follows what runs", pick, run);
            cases++;
        }
    }
    /* pick == run: today's help for every state - FSR3's six, LSFG's eight */
    for (int st = 0; st < F4S_MS_COUNT; st++)
    {
        md_item r[3];
        gen_rows(true, GEN_FSR3, st, r, -1, GEN_FSR3);
        CHECK(r[0].help == MD_GEN_F4_FSR3_HELP[st], "FSR3 runs, state %d: today's help", st);
        cases++;
    }
#if G6_FSR4_LSFG
    for (int st = 0; st < MD_F4T_MS_COUNT; st++)
    {
        md_item r[3];
        gen_rows(true, GEN_LSFG, F4S_MS_WAIT, r, st, GEN_LSFG);
        CHECK(r[0].help == MD_GEN_F4T_HELP[st], "LSFG runs, state %d: today's help", st);
        cases++;
        /* F4W S3: an LSFG session without MOTION - the same states, real frames where MOTION ran */
        char w[48];
        snprintf(w, sizeof(w), "LSFG without MOTION, state %d", st);
        check_help(MD_GEN_F4T_LEAN_HELP[st], w);
        gen_rows(true, GEN_LSFG, F4S_MS_WAIT, r, st, GEN_LSFG, -1, true);
        CHECK(r[0].help == MD_GEN_F4T_LEAN_HELP[st] && !strstr(r[0].help, "MOTION run"),
              "LSFG without MOTION, state %d: its own help, never MOTION running", st);
        CHECK((st == F4S_MS_NONE || st == F4S_MS_LIVE) == (MD_GEN_F4T_LEAN_HELP[st] == MD_GEN_F4T_HELP[st] ||
                                                           strcmp(MD_GEN_F4T_LEAN_HELP[st], MD_GEN_F4T_HELP[st]) == 0),
              "LSFG without MOTION, state %d: only the running states read as before", st);
        /* the lean flag changes LSFG's helps only: MOTION / FSR3 picks and the other runs read as without it */
        for (int pick = GEN_MOTION; pick <= GEN_FSR3; pick++)
        {
            md_item a[3], b[3];
            gen_rows(true, pick, F4S_MS_LIVE, a, -1, GEN_LSFG, -1, true);
            gen_rows(true, pick, F4S_MS_LIVE, b, -1, GEN_LSFG);
            CHECK(a[0].help == b[0].help && a[1].greyed == b[1].greyed, "lean, pick %d: as without it", pick);
        }
    }
#endif
    /* none this session: the Frame gen row ON - open, the next launch; OFF - greyed, as before */
    for (int pick = GEN_MOTION; pick <= GEN_FSR3; pick++)
    {
        md_item r[3];
        gen_rows(false, pick, F4S_MS_NONE, r, -1, -1, 1);
        CHECK(!r[0].greyed && r[0].help == MD_GEN_NONE_HELP[pick], "none, Frame gen ON, pick %d: open, the next launch",
              pick);
        if (r[1].nvals > 0)
            CHECK(r[1].greyed == (pick != GEN_FSR3), "none, pick %d: the Multiplier row follows the pick", pick);
        gen_rows(false, pick, F4S_MS_NONE, r, -1, -1, 0);
        CHECK(r[0].greyed && r[0].help == MD_GEN_F4_OFF_HELP, "none, Frame gen OFF, pick %d: greyed as before", pick);
        cases += 2;
    }
    CHECK(cases == 9 + F4S_MS_COUNT + (G6_FSR4_LSFG ? MD_F4T_MS_COUNT : 0) + 6, "%d cases", cases);
#endif
    build_main();
}

/* --dump <file>: the main page rendered with the Generator row on each value (f4t_gen -1, not offered), byte for byte:
 * run_menu_test.sh compares the FSR4 build's with the LSFG build's (THIET-KE-F4T-LSFG.md 4.2: the same menu). F4W S2:
 * and with each generator this session runs (gen_run), and none */
static int dump_main(const char *path)
{
    FILE *f = fopen(path, "wb");
    if (!f)
        return 1;
    for (int run = MD_GEN_RUN_PICK; run <= GEN_FSR3; run++)
        for (int gen = 0; gen < 3; gen++)
            for (int fg = 0; fg < 2; fg++)
            {
                md_item r[3];
                gen_rows(fg != 0, gen, F4S_MS_LIVE, r, -1, run, run == -1 ? 1 : -1);
                if (run == MD_GEN_RUN_PICK) /* the page itself once; the runs change the rows' helps and greying */
                {
                    const int gr = md_row_of(0, IT_GEN);
                    md_view v = {};
                    v.page = 0, v.sel = gr >= 0 ? gr : 0, v.real_fps = 40, v.gen_fps = 80;
                    for (int i = 0; i < g_md_rcount[0]; i++)
                        v.vals[i] = g_md_rowid[0][i] == IT_GEN ? gen : 0;
                    memset(g_cv, 0, sizeof(g_cv));
                    md_render(g_cv, v);
                    fwrite(g_cv, 1, sizeof(g_cv), f);
                }
                for (int k = 0; k < 3; k++)
                {
                    if (r[k].help)
                        fputs(r[k].help, f);
                    fputc(r[k].greyed ? 'g' : 'o', f);
                }
            }
    fclose(f);
    return 0;
}

int main(int argc, char **argv)
{
    if (argc == 3 && strcmp(argv[1], "--dump") == 0)
        return dump_main(argv[2]);
    test_f4t_menu();
    test_filmoff_help();
    test_f4w_menu();
    test_menukey();
    test_f6g_frame_gen();
    test_fan();
    test_ovlpos();
    test_f4t_guard_row();
    test_f4t_mult_row();
    test_f6f_mult();
    test_f5_frame_gen();
    test_f5d_x4();
    test_structure();
    test_labels();
    test_back_and_actions();
    test_page_states();
    test_row_states();
    test_lower_only();
    test_full();
    test_pick();
    test_widths();
    test_render();
    test_pro_upscaler();
#if MD_VICE
    test_vice(); /* before test_trainer: it needs the Trainer page not built yet */
#endif
    test_pill_signs();
    test_pctab_pills();
    test_trainer();
    test_trainer_rows();
    test_tr_light();
    test_windyfilm();
    test_windylens();
    test_wf_lens();
    test_wf_lens_extra();
    test_wf_lens_bio();
    test_wfl_looks();
    test_wf_lview();
    test_wf_dof();
    test_wfl_dof(); /* #21 D4 */
    test_wf_halstr();
    test_wf_input();
    test_wf_mist();
    test_wf_grainhl();
    test_wf_extra();
    test_wf_cars();
    test_wf_ev();
    test_lenspic();
    test_fov();
    test_lookworld();
    test_origgame();
    test_vp_hub();
    test_vp_groups();
    test_vp_built_in();
    test_vp_picks();
    test_vp_rules();
    test_vp_set();
    test_vp_codemem();
    test_vp_render();
    printf("widest help line: %.1f px of 848 (\"%s\")\n", g_help_max, g_help_max_s);
    printf("menu_test: %s (%ld checks, %d failed)\n", g_fail ? "FAIL" : "PASS", g_checks, g_fail);
    return g_fail ? 1 : 0;
}
