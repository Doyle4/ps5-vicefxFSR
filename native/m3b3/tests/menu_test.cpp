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

#include "../menu_draw.h"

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

/* the normal pages, so md_row_of(4, IT_GAMEGFX) has its page */
static void build_main(void)
{
    md_state s = {};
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
    CHECK(MD_PAGES == 20 && MD_VP == 18 && MD_VPG == 19 && MD_LK == 12 && MD_TR == 13 && MD_TRP == 14 && MD_TRW == 15 && MD_TRV == 16 && MD_TRO == 17 &&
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
    static const int WANT[4] = {10, 8, 7, 10};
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
    CHECK(page_of(bit_of("BvhQuality")) < 0 && page_of(bit_of("VolumetricsQuality")) < 0, "file-only / note rows");
    /* the Upscaling page: Game graphics right after the Graphics menu row */
    const int gt = md_row_of(4, IT_GFXTAB), gg = md_row_of(4, IT_GAMEGFX);
    CHECK(gt >= 0 && gg == gt + 1, "Upscaling: Graphics menu at %d, Game graphics at %d", gt, gg);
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
    CHECK(strstr(item_of(bit_of("LodScale")).help, "OFF (/data/ps5-fg-patch-seriess-off)") != nullptr, "-off help");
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
              strcmp(line2(hs.help), "/data/ps5-fg-patch-lightgfx-off lets this row work.") == 0,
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
    const char *subs[8 + MD_GG_NPAGES] = {"TRAINER", "LOOK & WORLD", "UPSCALING", "YOUR XML PATCHES", "GAME PATCHES",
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
    CHECK(strcmp(m->vals[MODE_40_120], "40 LOCK 120HZ") == 0 && m->help == MD_MODE_FG_HELP[MODE_40_120],
          "x2: the first slot is the lock (\"%s\")", m->vals[MODE_40_120]);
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
    CHECK(MD_VP == 18 && MD_VPG == 19 && MD_PAGES == 20, "the VI-Patch pages 18 / 19 of 20");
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
    vp_check_page("hub, no file");

    /* v1.9.5 on a Pro, untested HIDE: the four groups, Built in (11), Untested entries, Code room, the credit */
    vp_load(2, false);
    CHECK(g_tvp.found && g_tvp.n == 33 && g_tvp.pieces_ok, "the list: %d entries, room %d", g_tvp.n, g_tvp.pieces_ok);
    static const char *const HUB[8] = {"Camera & controls", "Characters",       "Gore",      "Picture",
                                       "Built in (11)",     "Untested entries", "Code room", "VI-Patch by ZiZc3"};
    CHECK(g_md_xcount == 8, "hub: %d rows", g_md_xcount);
    for (int i = 0; i < 8 && i < g_md_xcount; i++)
        CHECK(strcmp(g_md_xitems[i].label, HUB[i]) == 0, "hub row %d: \"%s\", want \"%s\"", i, g_md_xitems[i].label, HUB[i]);
    vp_check_page("hub");
    CHECK(strcmp(vp_help("Camera & controls"),
                 "First person, Freecam, Gyro aim, No camera shake.\n0 of 4 switched on.") == 0,
          "Camera's help: \"%s\"", vp_help("Camera & controls"));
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
        static const char *const VP_HUBS[5] = {"Camera & controls", "Characters", "Gore", "Picture", "Built in (11)"};
        for (int k = 0; k < 5; k++)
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
    CHECK(strcmp(vp_help("Characters"), "Mandy or Vicky, No clothing, Uncensored, No criminal profile.\n0 of 4 switched on.") == 0,
          "Characters' help: \"%s\"", vp_help("Characters"));
}

static void test_vp_groups(void)
{
    struct want
    {
        const char *hub, *title;
        int n;
        const char *rows[5];
    };
    static const want W[4] = {
        {"Camera & controls", "VI-PATCH · CAMERA", 4, {"First person", "Freecam", "Gyro aim", "No camera shake"}},
        {"Characters", "VI-PATCH · CHARACTERS", 4, {"Play as", "No clothing", "Uncensored", "No criminal profile"}},
        {"Gore", "VI-PATCH · GORE", 3, {"Gore dead bodies", "Dismemberment", "Blast dismemberment"}},
        {"Picture", "VI-PATCH · PICTURE", 2, {"Ultrawide", "No Bloom"}},
    };
    for (int show = 0; show < 2; show++)
    {
        vp_load(2, show == 1);
        for (int k = 0; k < 4; k++)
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
        vp_open("Camera & controls");
        const md_item &fp = g_md_xitems[vp_row("First person")], &cs = g_md_xitems[vp_row("No camera shake")];
        CHECK(show ? !fp.greyed && fp.nvals == 2 : fp.greyed && strcmp(fp.vals[0], "UNTESTED") == 0, "First person %s",
              show ? "pickable" : "UNTESTED");
        CHECK(!cs.greyed && cs.nvals == 2 && strcmp(cs.vals[0], "OFF") == 0 && strcmp(cs.vals[1], "ON") == 0,
              "No camera shake: OFF / ON");
        if (!show)
            CHECK(strcmp(line2(fp.help), MD_VP_L2_UNTESTED) == 0, "UNTESTED's line 2: \"%s\"", line2(fp.help));
    }
    /* the families' values (SHOW) */
    vp_load(2, true);
    vp_open("Characters");
    {
        const md_item &it = g_md_xitems[vp_row("Play as")];
        CHECK(it.nvals == 3 && strcmp(it.vals[0], "LUCIA") == 0 && strcmp(it.vals[1], "MANDY") == 0 &&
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
    CHECK(g_md_xcount == 9, "hub with a new entry: %d rows", g_md_xcount);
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
    CHECK(md_vp_back(g_tvp, MD_VPG, &row) == MD_VP && row == 4 && g_md_xcount == 8, "Circle on Built in -> hub row %d", row);
    vp_open("Gore");
    CHECK(md_vp_back(g_tvp, MD_VPG, &row) == MD_VP && row == 2, "Circle on Gore -> hub row %d", row);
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
        vp_open("Characters");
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
        CHECK(vp_press("Dismemberment", 1) == MD_VPP_PICK && strcmp(vp_val("Dismemberment"), "OFF") == 0, "-> OFF");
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
    int fov = 2;
    CHECK(vp_press("Ultrawide", 1, &fov) == MD_VPP_PICK && fov == 0 && !(g_tvp.bmask & MD_VPB_FOV),
          "R2: 21:9 sets Field of view OFF (fov %d)", fov);
    CHECK(strcmp(line2(vp_help("Ultrawide")), MD_VP_L2_FOV) == 0, "R2's line 2: \"%s\"", line2(vp_help("Ultrawide")));
    vp_check_page("R2");
    CHECK(md_vp_builtin_set(g_tvp, IT_FOV, MD_VPB_FOV) == 1 && !g_tvp.e[vp_ent("uw-219")].pick,
          "R2: Field of view 120 %% sets Ultrawide OFF");
    {
        md_state s = {};
        s.render_top = 0, s.npresets = 1, s.preset_names[0] = "AUTO", s.preset_names[1] = "CUSTOM";
        s.v[IT_FOV] = 2;
        s.vp_note_item = g_tvp.note_item, s.vp_note_help = g_tvp.note[g_tvp.note_set & 1];
        md_build_pages(s);
        const int r = md_row_of(2, IT_FOV);
        CHECK(r >= 0 && strcmp(line2(g_md_rows[2][r].help), "VI-Patch's Ultrawide goes OFF (the same game code).") == 0,
              "the Field of view row says so: \"%s\"", r >= 0 ? g_md_rows[2][r].help : "");
        if (r >= 0)
            check_help(g_md_rows[2][r].help, "Field of view's R2 note");
        build_main();
    }
    CHECK(md_vp_builtin_set(g_tvp, IT_FOV, 0) == 0 && g_tvp.note_item == -1, "Field of view OFF: no note");

    /* R9: No clothing with Story Mode Weather Fix on - refused, naming the built-in */
    vp_load(2, true);
    g_tvp.bmask = MD_VPB_WSTORY;
    vp_open("Characters");
    CHECK(vp_press("No clothing", 1) == MD_VPP_DRAW && !g_tvp.e[vp_ent("noclothing")].pick, "R9: No clothing refused");
    CHECK(strcmp(vp_val("No clothing"), "OFF") == 0, "the pill stays");
    snprintf(h, sizeof(h), "%s", line2(vp_help("No clothing")));
    CHECK(strcmp(h, "No room: switch off Story Mode Weather Fix first.") == 0, "R9's line 2: \"%s\"", h);
    vp_check_page("R9 refused");
    /* R9 among picks: Freecam, then Gyro aim - the largest pick whose removal makes room */
    vp_load(2, true);
    vp_open("Camera & controls");
    CHECK(vp_press("Freecam", 1) == MD_VPP_PICK, "Freecam fits alone");
    CHECK(vp_press("Gyro aim", 1) == MD_VPP_DRAW && !g_tvp.e[vp_ent("gyroaim")].pick, "Freecam + Gyro aim refused");
    CHECK(strcmp(line2(vp_help("Gyro aim")), "No room: switch off Freecam first.") == 0, "\"%s\"", line2(vp_help("Gyro aim")));
    /* a family refused names its member */
    vp_load(2, true);
    vp_open("Characters");
    CHECK(vp_press("No clothing", 1) == MD_VPP_PICK && vp_press("Play as", 1) == MD_VPP_DRAW, "No clothing + Mandy refused");
    CHECK(strcmp(line2(vp_help("Play as")), "No room: switch off No clothing first.") == 0, "\"%s\"", line2(vp_help("Play as")));
    CHECK(strcmp(vp_val("Play as"), "LUCIA") == 0, "Play as stays LUCIA");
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
    vp_open("Camera & controls");
    CHECK(md_vp_series_s(g_tvp) == nullptr, "R7: none picked");
    vp_press("Freecam", 1);
    CHECK(md_vp_series_s(g_tvp) && strcmp(md_vp_series_s(g_tvp), "Freecam") == 0, "R7: Freecam");
    CHECK(strcmp(line2(vp_help("Freecam")), MD_VP_L2_SS_NEXT) == 0, "R7's line 2: \"%s\"", line2(vp_help("Freecam")));
    g_tvp.e[vp_ent("freecam")].state = MD_VPS_APPLIED;
    md_vp_build(g_tvp, MD_VPG);
    CHECK(strcmp(line2(vp_help("Freecam")), MD_VP_L2_SS_ON) == 0, "R7 applied: \"%s\"", line2(vp_help("Freecam")));
    {
        md_gg g = normal();
        g.vp_s_label = md_vp_series_s(g_tvp);
        build(g);
        CHECK(strcmp(line2(g_md_rows[MD_GG][0].help), "Skipped while VI-Patch's Freecam is on.") == 0, "R7 on page 5: \"%s\"",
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
    static const char *const HUBS[6] = {"", "Camera & controls", "Characters", "Gore", "Picture", "Built in (11)"};
    for (int k = 0; k < 6; k++)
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
static void tr_check_rows(const md_item *items, int n, const char *page, const char *where0)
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
            CHECK(it.vals[v] && md_text_w(MF_PILL, it.vals[v], 2.f) < 330.f, "%s: value %d too wide", where, v);
    }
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
    CHECK(strstr(g_tr_items[TR_R_SAVE].help, "/data/ps5-fg-tr-slots.txt") || g_tr_items[TR_R_SAVE].greyed,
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
 * word is written only when the launch word says the view code went in; OFF writes 100 */
static void test_fov(void)
{
    const md_item &it = MD_IT[IT_FOV];
    static const char *const V[8] = {"OFF", "70 %", "80 %", "90 %", "110 %", "120 %", "130 %", "140 %"};
    CHECK(it.nvals == 8 && MD_FOV_NVALS == 8, "Field of view: %d values", it.nvals);
    for (int i = 0; i < 8 && i < it.nvals; i++)
    {
        CHECK(it.vals[i] && !strcmp(it.vals[i], V[i]), "Field of view value %d is %s", i, V[i]);
        CHECK(it.vals[i] && md_text_w(MF_PILL, it.vals[i], 2.f) < 330.f, "Field of view value %d fits its pill", i);
        CHECK(i == 0 ? MD_FOV_PCT[i] == 0 : MD_FOV_PCT[i] == atoi(V[i]), "pick %d -> %d %%", i, MD_FOV_PCT[i]);
    }
    CHECK(strlen(it.label) <= 20, "Field of view label");
    check_help(it.help, "IT_FOV");
    CHECK(strstr(it.help, "narrower or wider") && strstr(it.help, "next launch"), "Field of view help: %s", it.help);
    uint32_t w = 12345;
    CHECK(!md_fov_live(5, 0, &w) && w == 12345, "launch word 0 (no view code): nothing written");
    CHECK(!md_fov_live(0, 0, &w) && w == 12345, "launch word 0, OFF: nothing written");
    CHECK(!md_fov_live(3, 100, &w) && !md_fov_live(3, 141, &w) && !md_fov_live(3, 69, &w) && !md_fov_live(3, 95, &w),
          "a launch word no entry writes: nothing");
    CHECK(md_fov_live(3, 120, &w) && w == 90, "launched at 120 %%, pick 90 %%: the live word 90 (%u)", w);
    CHECK(md_fov_live(7, 120, &w) && w == 140, "launched at 120 %%, pick 140 %%: 140 (%u)", w);
    CHECK(md_fov_live(0, 120, &w) && w == 100, "launched at 120 %%, OFF: 100, as shipped (%u)", w);
    CHECK(md_fov_live(1, 70, &w) && w == 70 && md_fov_live(4, 75, &w) && w == 110,
          "launched at 70 %% or VI-Patch's own 75 %%: live");
    CHECK(md_fov_live(9, 130, &w) && w == 100, "a pick out of range: 100");
    CHECK(md_row_of(2, IT_FOV) >= 0, "Field of view on Game patches");
}

/* ViceTuner port (THIET-KE-VICETUNER-PORT.md 3.2-3.4): Tuning's Look & world row, the LOOK & WORLD page's rows in
 * every state, labels within 20 characters, every help two lines within 848 px, every value within its pill, and
 * md_render of every row selected */
static void lk_check_page(const char *where)
{
    int n = -1;
    const md_item *items = md_page_items(MD_LK, &n);
    CHECK(items == g_lk_items && n == LK_NROWS && LK_NROWS <= MD_MAX_ITEMS, "%s: md_page_items gives %d rows", where, n);
    char w[160];
    for (int r = 0; r < LK_NROWS; r++)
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
            /* the row selected: its label whole (the regular face at worst) beside the pill (md_render's geometry) */
            char caps[64];
            const float pw = md_text_w(MF_PILL, it.vals[v], 2.f) + 70.f + 36.f;
            const float room = (MD_W - MD_L + 6.f) - pw - 20.f - (MD_L + 82.f);
            CHECK(md_text_w(MF_ROW, md_caps(it.label, caps, sizeof(caps)), 0.f) <= room, "%s: value \"%s\" too wide", w,
                  it.vals[v]);
        }
    }
    for (int sel = 0; sel < LK_NROWS; sel++)
    {
        md_view v = {};
        v.page = MD_LK, v.sel = sel, v.real_fps = 40, v.gen_fps = 80;
        for (int r = 0; r < LK_NROWS; r++)
            v.vals[r] = (r + sel) % 3;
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
    lk_vals v = lk_defaults();
    for (int look = 0; look < VT_PRESET_COUNT; look++)
        for (int st = 0; st < LK_ST_COUNT; st++)
        {
            lk_vals lv = lk_defaults();
            lk_pick(lv, look);
            if (look == 3)
                lv.exp = -150, lv.warm = -100, lv.bloom = 250; /* the widest texts */
            lk_page_state ps = {st};
            md_build_lk_page(lv, ps);
            char w[48];
            snprintf(w, sizeof(w), "LOOK & WORLD look %d state %d", look, st);
            lk_check_page(w);
        }
    {
        lk_page_state ps = {LK_ST_READY};
        md_build_lk_page(v, ps);
    }
    CHECK(md_text_w(MF_SUB, "LOOK & WORLD", 0.f) > 0.f && md_glyph(MF_SUB, '&') != nullptr, "the title's '&'");
    /* Film grain and Lens effects: ON is the game's own (index 0), any press toggles */
    CHECK(lk_row_val(v, LK_R_GRAIN) == 0 && lk_row_val(v, LK_R_LENS) == 0, "grain and lens ON by default");
    CHECK(lk_step(v, LK_R_GRAIN, 1, false) && v.grain == 0 && lk_row_val(v, LK_R_GRAIN) == 1, "Film grain OFF");
    CHECK(lk_step(v, LK_R_LENS, 0, true) && v.lens == 0 && lk_row_val(v, LK_R_LENS) == 1, "Lens effects OFF");
    CHECK(!lk_step(v, LK_R_STATE, 1, true), "State: no press changes it");
    v = lk_defaults();
    /* the locks: any press toggles, the values follow */
    CHECK(lk_step(v, LK_R_QLOCK, 1, false) && v.qlock == 1 && lk_row_val(v, LK_R_QLOCK) == 1, "Quality lock ON");
    CHECK(lk_step(v, LK_R_QLOCK, 0, true) && v.qlock == 0, "Quality lock OFF with Cross");
    CHECK(lk_step(v, LK_R_LLOCK, -1, false) && v.llock == 1 && lk_row_val(v, LK_R_LLOCK) == 1, "LOD lock ON");
    CHECK(!lk_step(v, LK_R_LLOCK, 0, false) && v.llock == 1, "no press, no change");
    CHECK(strstr(g_lk_items[LK_R_QLOCK].help, "next launch") && strstr(g_lk_items[LK_R_LLOCK].help, "Next launch"),
          "the locks say next launch");
    {
        md_view mv = {};
        mv.page = MD_LK, mv.sel = 0;
        md_render(g_cv, mv);
    }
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
    test_f4w_menu();
    test_menukey();
    test_f6g_frame_gen();
    test_fan();
    test_ovlpos();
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
    test_trainer();
    test_trainer_rows();
    test_fov();
    test_lookworld();
    test_vp_hub();
    test_vp_groups();
    test_vp_built_in();
    test_vp_picks();
    test_vp_rules();
    test_vp_codemem();
    test_vp_render();
    printf("widest help line: %.1f px of 848 (\"%s\")\n", g_help_max, g_help_max_s);
    printf("menu_test: %s (%ld checks, %d failed)\n", g_fail ? "FAIL" : "PASS", g_checks, g_fail);
    return g_fail ? 1 : 0;
}
