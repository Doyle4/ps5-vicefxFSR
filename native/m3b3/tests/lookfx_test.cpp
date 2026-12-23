/* Host test of the look tick and the LOOK & WORLD page (ps5-fsr4-lite THIET-KE-VICETUNER-PORT.md 3.3, 3.4):
 *   - lk_apply_entries (look_rows.h, ViceTuner's cave in C) on two fake arrays: SET / MUL / ADD, both arrays, index
 *     1407 refused, 65 entries capped at 64, an empty table leaves the arrays untouched;
 *   - the site: the three replayed instructions' offsets and operands (the guard's address, the stack slot), the
 *     jump written over it (movabs r11 + jmp r11 + 5 nop, 18 bytes), lk_site_check on every kind of bytes, the
 *     thunk's head and file round trip, the shared words' layout;
 *   - vt_look.h with Film grain and Lens effects OFF: exactly 4 entries (655, 822, 823, 820 SET 0); stock: none;
 *   - /data/viceFx/ps5-fg-look.txt: format and parse round trip, clamps, a damaged line, an empty file;
 *   - V4 golden: for each of the 16 looks, vt_look.h's table equals ViceTuner's own (vt_golden.h, made from their
 *     vt_timecycle.c at 3bc7287) entry by entry, value bits included; the page's pick of a look gives the same table
 *     (plus lens distortion 820 where the look turns the colour fringes off: our Lens effects row); the names; the
 *     slider clamps; Left / Right on the number rows (snap to the 10 grid, the ends);
 *   - ORIGINAL GAME SETTINGS' six rows (DESIGN-GAMEBLOOM-1219 section 4): each alone and all six with the Look OFF
 *     (exact entries), on top of a Look, lk_pick keeping them, stock / NEXT LAUNCH, their keys' round trips, clamps,
 *     snaps and the token rule;
 *   - the State row for every input; the page built in every state;
 *   - VPVT 5's eight more (notes-2 FABLE-VPVT-DESIGN-1219.md 5): each alone with the Look OFF (exact entries), on top
 *     of a Look, the longest line, every grid value's round trip, clamps, snaps, lk_pick keeping them, the worst table;
 *   - VPVT 5's Settings tab ViceTuner page: lk_words.h's grids against menu_lk.h (ranges, steps, keys, neutral), the
 *     State row's order and words against LK_ST_* and lk_state;
 *   - with EBOOT=<eboot.bin>: the 18 bytes at 0x64b3f68 in the eboot and the instruction after them.
 *   bash native/m3b3/tests/run_lookfx_test.sh */
#include <stdio.h>
#include <stdlib.h>

#include "../menu_draw.h"
#include "../stab.h" /* VPVT 5: the Settings tab's ViceTuner page (with lk_words.h); the module's TU has both */
#include "vt_golden.h"

static int g_fail = 0;
static long g_checks = 0;
#define CHECK(c, ...)                                                                                                  \
    do                                                                                                                 \
    {                                                                                                                  \
        g_checks++;                                                                                                    \
        if (!(c))                                                                                                      \
        {                                                                                                              \
            g_fail++;                                                                                                  \
            printf("FAIL %s:%d: ", __FILE__, __LINE__);                                                                \
            printf(__VA_ARGS__);                                                                                       \
            printf("\n");                                                                                              \
        }                                                                                                              \
    } while (0)

static float g_arr[(LK_REN_OFF / 4u) + LK_VAR_COUNT + 64]; /* + room for a later build's bigger arrays */
static void arr_fill(void)
{
    for (size_t i = 0; i < sizeof(g_arr) / sizeof(g_arr[0]); i++)
        g_arr[i] = 1.0f + (float)(i % 97) * 0.25f;
}
static bool arr_same_as_fill(void)
{
    for (size_t i = 0; i < sizeof(g_arr) / sizeof(g_arr[0]); i++)
        if (g_arr[i] != 1.0f + (float)(i % 97) * 0.25f)
            return false;
    return true;
}

static void test_apply(void)
{
    const uint32_t R = LK_REN_OFF / 4u;
    CHECK(R == 0x5B0u && LK_VA_UPD + LK_REN_OFF == 0xD79AC40u, "the render array at 0xd79ac40 (+0x16c0)");
    arr_fill();
    CHECK(lk_apply_entries(g_arr, nullptr, 0) == 0 && arr_same_as_fill(), "an empty table: the arrays untouched");
    const float a648 = g_arr[648], a794 = g_arr[794];
    lk_entry e[4] = {{655, LK_MODE_SET, 0.0f}, {648, LK_MODE_MUL, 2.0f}, {794, LK_MODE_ADD, 0.5f}, {1407, LK_MODE_SET, 9.f}};
    CHECK(lk_apply_entries(g_arr, e, 4) == 3, "three entries applied, index 1407 refused");
    CHECK(g_arr[655] == 0.0f && g_arr[655 + R] == 0.0f, "SET: both arrays");
    CHECK(g_arr[648] == a648 * 2.0f && g_arr[648 + R] == a648 * 2.0f, "MUL: the first array's value, to both");
    CHECK(g_arr[794] == a794 + 0.5f && g_arr[794 + R] == a794 + 0.5f, "ADD: the first array's value, to both");
    CHECK(g_arr[1407] == 1.0f + (float)(1407 % 97) * 0.25f && g_arr[1407 + R] == 1.0f + (float)((1407 + R) % 97) * 0.25f,
          "index 1407: nothing written");
    /* an unknown mode stores the value (the cave's fall-through) */
    lk_entry u = {10, 7, 3.0f};
    (void)lk_apply_entries(g_arr, &u, 1);
    CHECK(g_arr[10] == 3.0f && g_arr[10 + R] == 3.0f, "mode 7: the value stored");
    /* 65 entries: 64 applied */
    lk_entry m[65];
    for (int i = 0; i < 65; i++)
        m[i] = lk_entry{(uint16_t)(100 + i), LK_MODE_SET, -1.0f};
    arr_fill();
    CHECK(lk_apply_entries(g_arr, m, 65) == 64, "65 entries: 64 applied");
    CHECK(g_arr[163] == -1.0f && g_arr[164] != -1.0f, "the 65th is not");
    /* the table is 8-byte entries, as ViceTuner's */
    CHECK(sizeof(lk_entry) == 8 && offsetof(lk_table, e) == 8 && sizeof(lk_table) == 8 + 64 * 8, "the table's layout");
}

#if GB_HAVE_TC_0103
/* 01.003.001: each look entry (named by its number on 01.002.001) lands on the same variable's number there, in both
 * arrays at that build's distance, and on nothing else */
static void test_apply_0103(void)
{
    g_gb = GB_0103;
    const uint32_t R = tc_lay_now()->ren_off / 4u;
    CHECK(R != LK_REN_OFF / 4u && R + tc_lay_now()->vars <= sizeof(g_arr) / sizeof(g_arr[0]), "that build's arrays");
    for (uint32_t i = 0; i < LK_VAR_COUNT; i++)
    {
        arr_fill();
        const uint32_t k = tc_var_now(i);
        const float was = g_arr[k];
        lk_entry e = {(uint16_t)i, LK_MODE_MUL, 3.0f};
        CHECK(lk_apply_entries(g_arr, &e, 1) == 1, "var %u: applied", i);
        CHECK(g_arr[k] == was * 3.0f && g_arr[k + R] == was * 3.0f, "var %u -> %u: both arrays", i, k);
        int other = 0;
        for (size_t j = 0; j < sizeof(g_arr) / sizeof(g_arr[0]); j++)
            other += j != k && j != k + R && g_arr[j] != 1.0f + (float)(j % 97) * 0.25f;
        CHECK(other == 0, "var %u: %d other values changed", i, other);
    }
    lk_entry past = {1407, LK_MODE_SET, 9.f};
    arr_fill();
    CHECK(lk_apply_entries(g_arr, &past, 1) == 0 && arr_same_as_fill(), "index 1407 is refused there too");
    g_gb = GB_0102;
}
#endif

static void test_site(void)
{
    const uint8_t *b = LK_SITE_BYTES;
    /* 1. mov rax, [rip + disp32]: 48 8B 05, the target = the next instruction + disp */
    int32_t d1;
    memcpy(&d1, b + LK_I1_OFF + 3, 4);
    CHECK(b[0] == 0x48 && b[1] == 0x8B && b[2] == 0x05 && LK_VA_SITE + LK_I1_LEN + (uint32_t)d1 == LK_VA_GUARD,
          "instruction 1 loads [%#x] (want %#x)", LK_VA_SITE + LK_I1_LEN + (uint32_t)d1, LK_VA_GUARD);
    /* 2. mov rax, [rax] */
    CHECK(b[LK_I2_OFF] == 0x48 && b[LK_I2_OFF + 1] == 0x8B && b[LK_I2_OFF + 2] == 0x00, "instruction 2: mov rax, [rax]");
    /* 3. mov [rsp + disp32], rax: 48 89 84 24 disp32 */
    uint32_t d3;
    memcpy(&d3, b + LK_I3_OFF + 4, 4);
    CHECK(b[LK_I3_OFF] == 0x48 && b[LK_I3_OFF + 1] == 0x89 && b[LK_I3_OFF + 2] == 0x84 && b[LK_I3_OFF + 3] == 0x24 &&
              d3 == LK_GUARD_SLOT,
          "instruction 3: mov [rsp + %#x], rax", d3);
    CHECK(LK_I1_LEN + LK_I2_LEN + LK_I3_LEN == LK_SITE_LEN && LK_VA_RESUME == 0x64B3F7Au, "18 bytes, back at 0x64b3f7a");
    /* the jump over it: movabs r11, thunk ; jmp r11 ; 5 nop */
    const uint64_t thunk = 0x2000123440ull;
    uint8_t p[LK_SITE_LEN];
    CHECK(tr_detour_bytes(p, LK_SITE_LEN, thunk) == 0, "the jump builds for 18 bytes");
    uint64_t got;
    memcpy(&got, p + 2, 8);
    CHECK(p[0] == 0x49 && p[1] == 0xBB && got == thunk && p[10] == 0x41 && p[11] == 0xFF && p[12] == 0xE3,
          "movabs r11, thunk ; jmp r11");
    bool nops = true;
    for (unsigned i = TR_JMP_LEN; i < LK_SITE_LEN; i++)
        nops = nops && p[i] == 0x90;
    CHECK(nops, "the last 5 bytes nop");
    bool ff25 = false;
    for (unsigned i = 0; i + 1 < LK_SITE_LEN; i++)
        ff25 = ff25 || (p[i] == 0xFF && p[i + 1] == 0x25);
    CHECK(!ff25, "no jmp [rip + ...] (the game's code is execute-only)");
    /* the three writes */
    tr_wstep st[3];
    CHECK(tr_detour_steps(LK_SITE_BYTES, p, LK_SITE_LEN, st) == 0 && st[0].b[0] == 0xEB && st[0].b[1] == 0xFE &&
              st[1].off == 2 && st[1].len == 16 && !memcmp(st[2].b, p, 8),
          "EB FE first, then bytes 2..17, then the first 8");
    /* the site's kinds */
    CHECK(lk_site_check(LK_SITE_BYTES, p) == LK_SITE_ORIG, "the expected bytes: ORIG");
    CHECK(lk_site_check(p, p) == LK_SITE_OURS, "our jump: OURS");
    uint8_t other[LK_SITE_LEN];
    (void)tr_detour_bytes(other, LK_SITE_LEN, thunk + 0x1000);
    CHECK(lk_site_check(other, p) == LK_SITE_ELSEWHERE, "another movabs r11 jump: ELSEWHERE");
    for (unsigned i = 0; i < LK_SITE_LEN; i++)
    {
        uint8_t x[LK_SITE_LEN];
        memcpy(x, LK_SITE_BYTES, LK_SITE_LEN);
        x[i] ^= 0x01;
        CHECK(lk_site_check(x, p) == LK_SITE_OTHER, "byte %u changed: OTHER (not written)", i);
    }
    /* ViceTuner's own 5-byte call there: OTHER */
    uint8_t vt[LK_SITE_LEN];
    memcpy(vt, LK_SITE_BYTES, LK_SITE_LEN);
    const uint8_t vtc[7] = {0xe8, 0x93, 0x74, 0xab, 0x02, 0x90, 0x90};
    memcpy(vt, vtc, 7);
    CHECK(lk_site_check(vt, p) == LK_SITE_OTHER, "ViceTuner's call at the site: OTHER");
    /* the thunk's head */
    uint8_t h[LK_THUNK_HEAD_LEN] = {0x48, 0x8B, 0x05, 0xF9, 0xEF, 0xFF, 0xFF, 0x48, 0x8B, 0x00};
    CHECK(lk_thunk_word(0x2000123440ull, h) == 0x2000122440ull, "the thunk's word: rip-relative, behind it");
    h[3] = 0x39, h[4] = 0x60, h[5] = 0xF3, h[6] = 0x03;
    CHECK(lk_thunk_word(0x2000123440ull, h) == 0x2004059480ull, "... and after it");
    h[1] = 0xB8;
    CHECK(lk_thunk_word(0x2000123440ull, h) == 0, "another first instruction: not our thunk");
    h[1] = 0x8B, h[9] = 0x01;
    CHECK(lk_thunk_word(0x2000123440ull, h) == 0, "another second instruction: not our thunk");
    /* the file */
    char s[128];
    uint64_t t2 = 0, sh2 = 0;
    CHECK(lk_thunk_format(s, sizeof(s), 0x2000123440ull, 0x2000abc000ull) > 0 && lk_thunk_parse(s, &t2, &sh2) &&
              t2 == 0x2000123440ull && sh2 == 0x2000abc000ull,
          "the thunk file round trip: %s", s);
    CHECK(!lk_thunk_parse("thunk=0x10 shared=0x2000abc000", &t2, &sh2), "a thunk below 64 KiB refused");
    CHECK(!lk_thunk_parse("shared=0x2000abc000", &t2, &sh2) && !lk_thunk_parse(nullptr, &t2, &sh2), "a missing key");
    CHECK(lk_thunk_format(s, 8, 1, 2) < 0, "a short buffer");
    CHECK(offsetof(lk_shared, seen) == 8 && offsetof(lk_shared, anchor) == 12 && offsetof(lk_shared, fail) == 16,
          "the shared words' layout");
    CHECK(LK_THUNK_MAGIC != TR_THUNK_MAGIC && LK_SHARED_MAGIC != TR_SHARED_MAGIC && strcmp(LK_THUNK_FILE, TR_THUNK_FILE),
          "not the Trainer's marks or file");
}

static bool has(const lk_table &t, uint16_t idx, uint16_t mode, float val)
{
    for (uint32_t i = 0; i < t.count; i++)
        if (t.e[i].idx == idx && t.e[i].mode == mode && t.e[i].val == val)
            return true;
    return false;
}
static void test_table(void)
{
    lk_vals v = lk_defaults();
    lk_table t;
    CHECK(lk_is_stock(v) && lk_build_table(v, t) == 0, "stock: no entry");
    v.grain = 0;
    CHECK(lk_is_stock(v) && lk_build_table(v, t) == 1 && has(t, 655, LK_MODE_SET, 0.f), "the grain field 0: 655 SET 0 (lk_is_stock is the pick alone)");
    v.lens = 0;
    CHECK(lk_build_table(v, t) == 4 && has(t, 655, LK_MODE_SET, 0.f) && has(t, 822, LK_MODE_SET, 0.f) &&
              has(t, 823, LK_MODE_SET, 0.f) && has(t, 820, LK_MODE_SET, 0.f),
          "Film grain and Lens effects OFF: exactly 4 entries (%u)", t.count);
    v.grain = 1;
    CHECK(lk_build_table(v, t) == 3 && !has(t, 655, LK_MODE_SET, 0.f), "Lens effects OFF only: 3 entries");
}

static bool same_entry(const lk_entry &a, const vt_golden_entry &g)
{
    uint32_t b;
    memcpy(&b, &a.val, 4);
    return a.idx == g.idx && a.mode == g.mode && b == g.bits;
}
static void test_golden(void)
{
    int extra820 = 0;
    for (uint32_t p = 0; p < VT_PRESET_COUNT; p++)
    {
        const vt_golden &g = VT_GOLDEN[p];
        CHECK(g.preset == p && !strcmp(g.name, VT_PRESET_NAMES[p]), "look %u: the name %s", p, VT_PRESET_NAMES[p]);
        /* vt_look.h's builder from the look's own sliders: ViceTuner's table */
        vt_sliders sl;
        vt_sliders_from_preset(&sl, p);
        vt_sliders_clamp(&sl);
        lk_table t;
        vt_build(&t, p, &sl, 1.0f);
        bool same = t.count == g.count;
        for (uint32_t i = 0; same && i < t.count; i++)
            same = same_entry(t.e[i], g.e[i]);
        CHECK(same, "look %u (%s): vt_build = ViceTuner's table (%u / %u entries)", p, g.name, t.count, g.count);
        /* the page: the look picked, nothing moved */
        lk_vals v = lk_defaults();
        lk_pick(v, (int)p);
        CHECK(v.profile == (int)p && lk_is_stock(v) == (p == 0), "look %u picked", p);
        lk_table u;
        const uint32_t n = lk_build_table(v, u);
        const bool lens_off = sl.no_ca != 0;
        extra820 += lens_off;
        bool page_same = n == g.count + (lens_off ? 1u : 0u);
        for (uint32_t i = 0; page_same && i < g.count; i++)
            page_same = same_entry(u.e[i], g.e[i]);
        if (page_same && lens_off)
            page_same = u.e[g.count].idx == 820 && u.e[g.count].mode == LK_MODE_SET && u.e[g.count].val == 0.0f;
        CHECK(page_same, "look %u (%s) from the page: ViceTuner's table%s (%u entries)", p, g.name,
              lens_off ? " + 820 SET 0 (Lens effects OFF)" : "", n);
        /* the page's line round trip keeps the look */
        char line[96];
        lk_vals r = lk_defaults();
        CHECK(lk_format(line, sizeof(line), v) > 0 && lk_parse(line, r) == 1 && !memcmp(&r, &v, sizeof(v)),
              "look %u: look.txt round trip", p);
    }
    printf("golden: 15 looks + OFF = ViceTuner's tables; %d of them also drop the lens distortion (their Lens effects OFF)\n",
           extra820);
    /* the Look row: OFF and the 15 names in capitals */
    const md_item L = lk_look_item(lk_defaults(), LK_ST_READY);
    CHECK(L.nvals == 16 && !strcmp(L.vals[9], "NEO-NOIR B&W") && !strcmp(L.vals[11], "80S VHS RETRO") &&
              !strcmp(L.vals[0], "OFF") && !strcmp(L.vals[15], "EMERALD CINEMA"),
          "the Look row: OFF and the 15 names in capitals");
    /* the sliders: ViceTuner's clamps */
    vt_sliders sl;
    vt_sliders_defaults(&sl);
    sl.saturation = 9.f, sl.contrast = 0.f, sl.exposure = -9.f, sl.bloom = 9.f, sl.neon_boost = 0.f;
    sl.black_level = 9.f, sl.hdr_white = 0.f, sl.color_temp = 9.f, sl.shadow_dist = 0.f, sl.lod_mult = 9.f;
    sl.far_clip_mult = 0.f, sl.no_grain = 7;
    vt_sliders_clamp(&sl);
    CHECK(sl.saturation == 1.80f && sl.contrast == 0.50f && sl.exposure == -1.50f && sl.bloom == 2.50f &&
              sl.neon_boost == 0.50f && sl.black_level == 1.50f && sl.hdr_white == 0.50f && sl.color_temp == 1.00f &&
              sl.shadow_dist == 0.40f && sl.lod_mult == 1.50f && sl.far_clip_mult == 0.50f && sl.no_grain == 1u,
          "vt_sliders_clamp: ViceTuner's ends");
    /* the fields still feed the table (always the look's own now; lk_sliders' mapping) */
    lk_vals v = lk_defaults();
    v.exp = -10, v.warm = 10, v.bloom = 90, v.sat = 180;
    lk_table t;
    (void)lk_build_table(v, t);
    CHECK(has(t, 794, LK_MODE_ADD, -0.1f) && has(t, 679, LK_MODE_MUL, 1.0f + 0.1f * 0.20f) && has(t, 648, LK_MODE_MUL, 0.9f) &&
              has(t, 654, LK_MODE_MUL, 1.8f),
          "the fields' entries in the table");
    /* the Look row's hands (WMENU3 2.2): Cross OFF / ON (the look kept); Left / Right round 1..15, and ON, never OFF */
    v = lk_defaults();
    CHECK(lk_step(v, LK_R_LOOK, -1, false) && v.profile == 15 && v.kept == 15 && v.sat == 65 && v.exp == -10 &&
              v.bloom == 125 && v.lens == 0 && v.grain == 1,
          "Look Left from OFF (look 1 kept): EMERALD CINEMA with its values");
    CHECK(lk_step(v, LK_R_LOOK, 1, false) && v.profile == 1 && !lk_is_stock(v), "Look Right from 15: 1 (round, never OFF)");
    CHECK(lk_step(v, LK_R_LOOK, 0, true) && v.profile == 0 && v.kept == 1 && lk_is_stock(v), "Cross: OFF, look 1 kept");
    CHECK(lk_step(v, LK_R_LOOK, 0, true) && v.profile == 1, "Cross again: back ON at the look kept");
    lk_pick(v, 7);
    CHECK(lk_step(v, LK_R_LOOK, 0, true) && v.profile == 0 && v.kept == 7, "OFF keeps 7");
    CHECK(lk_step(v, LK_R_LOOK, 1, false) && v.profile == 8, "Right from OFF: from the kept 7 to 8, ON");
    v = lk_defaults();
    lk_pick(v, 7);
    (void)lk_step(v, LK_R_LOOK, 0, true);
    CHECK(lk_step(v, LK_R_LOOK, -1, false) && v.profile == 6, "Left from OFF: from the kept 7 to 6, ON");
    for (int p = 1; p <= 15; p++)
    {
        lk_vals w = lk_defaults();
        lk_pick(w, p);
        for (int d = -1; d <= 1; d += 2)
        {
            lk_vals x = w;
            CHECK(lk_step(x, LK_R_LOOK, d, false) && x.profile >= 1 && x.profile <= 15 &&
                      x.profile == (p - 1 + (d < 0 ? 14 : 1)) % 15 + 1,
                  "look %d, d %d -> %d", p, d, x.profile);
        }
    }
    CHECK(!lk_step(v, LK_R_LOOK, 0, false), "no press, no change");
}

static void test_file(void)
{
    char s[128];
    lk_vals v = lk_defaults();
    CHECK(lk_format(s, sizeof(s), v) > 0 && !strcmp(s, "profile=0\n"), "the default line: %s", s);
    /* every look ON and every look OFF-kept: a round trip */
    for (int p = 1; p <= 15; p++)
        for (int on = 0; on < 2; on++)
        {
            lk_vals w = lk_defaults();
            lk_pick(w, p);
            if (!on)
                lk_pick(w, 0);
            CHECK(w.kept == p && w.profile == (on ? p : 0), "look %d %s: picked", p, on ? "ON" : "OFF");
            lk_vals r = lk_defaults();
            r.qlock = 1;
            CHECK(lk_format(s, sizeof(s), w) > 0 && lk_parse(s, r) == 1 && r.profile == w.profile && r.kept == w.kept &&
                      r.sat == w.sat && r.qlock == 1,
                  "look %d %s: round trip \"%s\"", p, on ? "ON" : "OFF", s);
            char want[32];
            snprintf(want, sizeof(want), "profile=%d\n", on ? p : p > 1 ? -p : 0);
            CHECK(!strcmp(s, want), "look %d %s: \"%s\"", p, on ? "ON" : "OFF", s);
        }
    /* an older line: only profile= counts, the look's own values */
    lk_vals r = lk_defaults();
    CHECK(lk_parse("profile=0 sat=140 exp=30 warm=-20 bloom=50 grain=0 lens=0\n", r) == 1 && lk_is_stock(r) &&
              r.kept == 1 && r.sat == 100 && r.grain == 1 && r.lens == 1,
          "an older stock line with sliders: OFF, the sliders gone");
    lk_table t;
    CHECK(lk_build_table(r, t) == 0, "... and an empty table");
    CHECK(lk_format(s, sizeof(s), r) > 0 && strcmp(s, "profile=0 sat=140 exp=30 warm=-20 bloom=50 grain=0 lens=0\n") != 0 &&
              !strcmp(s, "profile=0\n"),
          "... written again as \"profile=0\"");
    lk_vals k3 = lk_defaults();
    lk_pick(k3, 3);
    r = lk_defaults();
    CHECK(lk_parse("profile=3 sat=120", r) == 1 && !memcmp(&r, &k3, sizeof(r)), "\"profile=3 sat=120\": exactly look 3");
    lk_table t3, u3;
    CHECK(lk_build_table(r, t3) == lk_build_table(k3, u3) && !memcmp(&t3, &u3, sizeof(t3)), "... with look 3's table");
    r = lk_defaults();
    CHECK(lk_parse("profile=5", r) == 1 && r.profile == 5 && r.kept == 5, "profile=5: ON");
    r = lk_defaults();
    CHECK(lk_parse("profile=-5\r\n", r) == 1 && r.profile == 0 && r.kept == 5, "profile=-5: OFF, 5 kept");
    r = lk_defaults();
    CHECK(lk_parse("profile=99", r) == 1 && r.profile == 0 && r.kept == 1, "profile=99: OFF");
    r = lk_defaults();
    CHECK(lk_parse("profile=-99", r) == 1 && r.profile == 0 && r.kept == 1, "profile=-99: OFF");
    r = lk_defaults();
    CHECK(lk_parse("", r) == 0 && lk_is_stock(r) && r.kept == 1, "an empty file: OFF");
    r = lk_defaults();
    CHECK(lk_parse("xprofile=4", r) == 0 && lk_is_stock(r), "xprofile= is not profile=");
    CHECK(lk_format(s, 6, v) < 0, "a short buffer");
}

/* ORIGINAL GAME SETTINGS' rows (DESIGN-GAMEBLOOM-1219 D2-D4, section 4): the player's adjustment on top of the Look */
static bool only(const lk_table &t, uint32_t n, const lk_entry *want)
{
    if (t.count != n)
        return false;
    for (uint32_t i = 0; i < n; i++)
        if (!has(t, want[i].idx, want[i].mode, want[i].val))
            return false;
    return true;
}
static float val_of(const lk_table &t, uint16_t idx)
{
    for (uint32_t i = 0; i < t.count; i++)
        if (t.e[i].idx == idx)
            return t.e[i].val;
    return -999.0f;
}
static void test_rows(void)
{
    lk_vals v = lk_defaults();
    lk_table t;
    char s[128];
    CHECK(lk_rows_neutral(v) && lk_is_stock(v) && lk_build_table(v, t) == 0 && lk_format(s, sizeof(s), v) > 0 &&
              !strcmp(s, "profile=0\n"),
          "stock: neutral rows, 0 entries, \"profile=0\"");
    CHECK(v.gsat == 100 && v.gexp == 0 && v.gwarm == 0 && v.gbloom == 100 && v.ggrain == 1 && v.glens == 1 &&
              LK_GBLOOM_PCT[LK_GBLOOM_DEF] == 100 && LK_NGBLOOM == (int)(sizeof(LK_GBLOOM_PCT) / sizeof(LK_GBLOOM_PCT[0])),
          "the rows' defaults; Timecycle bloom's default step is 100 %%");
    /* each row alone, Look OFF */
    struct one
    {
        int lk_vals::*f;
        int x;
        uint32_t n;
        lk_entry e[3];
        const char *line;
    } rows[] = {
        {&lk_vals::gsat, 50, 1, {{654, LK_MODE_MUL, 0.5f}}, "profile=0 gsat=50\n"},
        {&lk_vals::gexp, 30, 3, {{794, LK_MODE_ADD, 0.3f}, {796, LK_MODE_ADD, 0.3f}, {797, LK_MODE_ADD, 0.3f}}, "profile=0 gexp=30\n"},
        {&lk_vals::gwarm, 20, 2, {{679, LK_MODE_MUL, 1.0f + 0.2f * 0.20f}, {681, LK_MODE_MUL, 1.0f - 0.2f * 0.20f}}, "profile=0 gwarm=20\n"},
        {&lk_vals::gbloom, 50, 1, {{648, LK_MODE_MUL, 0.5f}}, "profile=0 gbloom=50\n"},
        {&lk_vals::gbloom, 0, 1, {{648, LK_MODE_MUL, LK_GBLOOM_OFF_MUL}}, "profile=0 gbloom=0\n"},
        {&lk_vals::ggrain, 0, 1, {{655, LK_MODE_SET, 0.0f}}, "profile=0 ggrain=0\n"},
        {&lk_vals::glens, 0, 3, {{822, LK_MODE_SET, 0.0f}, {823, LK_MODE_SET, 0.0f}, {820, LK_MODE_SET, 0.0f}}, "profile=0 glens=0\n"},
    };
    for (const one &r : rows)
    {
        lk_vals w = lk_defaults();
        w.*r.f = r.x;
        CHECK(!lk_rows_neutral(w) && !lk_is_stock(w) && lk_build_table(w, t) == r.n && only(t, r.n, r.e),
              "%s alone, Look OFF: %u entries (%u)", r.line, r.n, t.count);
        CHECK(lk_format(s, sizeof(s), w) > 0 && !strcmp(s, r.line), "the line \"%s\" (want \"%s\")", s, r.line);
        lk_vals p = lk_defaults();
        CHECK(lk_parse(s, p) == 1 && !memcmp(&p, &w, sizeof(p)), "%s: round trip", r.line);
        CHECK(!lk_holds(w, false), "%s: does not hold the film or Windy Natural", r.line);
        CHECK(lk_state(false, false, false, lk_is_stock(w)) == LK_ST_NEXT, "%s, no tick at this launch: NEXT LAUNCH", r.line);
    }
    CHECK(LK_GBLOOM_OFF_MUL == 0.02f && lk_gbloom_mul(0) == 0.02f && lk_gbloom_mul(25) == 0.25f && lk_gbloom_mul(200) == 2.0f,
          "Timecycle bloom OFF sends 2 %%, the others pct / 100");
    /* all six */
    lk_vals a = lk_defaults();
    a.gsat = 150, a.gexp = -50, a.gwarm = -30, a.gbloom = 25, a.ggrain = 0, a.glens = 0;
    CHECK(lk_build_table(a, t) == 11, "all six rows, Look OFF: 11 entries (%u)", t.count);
    CHECK(lk_format(s, sizeof(s), a) > 0 && !strcmp(s, "profile=0 gsat=150 gexp=-50 gwarm=-30 gbloom=25 ggrain=0 glens=0\n"),
          "all six: \"%s\"", s);
    /* with a Look */
    lk_vals k = lk_defaults(), w = lk_defaults();
    lk_table base;
    lk_pick(k, 3);
    const uint32_t n3 = lk_build_table(k, base);
    w = k, w.gbloom = 50;
    CHECK(lk_build_table(w, t) == n3 && has(t, 648, LK_MODE_MUL, (float)k.bloom / 100.0f * 0.5f) && k.bloom == 125 &&
              val_of(t, 648) == 0.625f,
          "look 3 + Timecycle bloom 50 %%: 648 MUL 0.625, the look's count (%u)", t.count);
    w = k, w.gsat = 50;
    CHECK(lk_build_table(w, t) > 0 && val_of(t, 654) == (float)k.sat / 100.0f * 0.5f && val_of(t, 654) > 0.4399f &&
              val_of(t, 654) < 0.4401f,
          "look 3 + Saturation 50 %%: 654 MUL %.4f", (double)val_of(t, 654));
    w = k, w.gexp = 30;
    CHECK(lk_build_table(w, t) > 0 && val_of(t, 794) == (float)k.exp / 100.0f + 0.3f && val_of(t, 794) > 0.1499f &&
              val_of(t, 794) < 0.1501f,
          "look 3 + Exposure +0.3: 794 ADD %.4f", (double)val_of(t, 794));
    CHECK(lk_holds(k, false) && lk_holds(w, false), "a Look still holds the film with rows");
    lk_vals k1 = lk_defaults();
    lk_pick(k1, 1);
    k1.gbloom = 200;
    CHECK(lk_build_table(k1, t) > 0 && val_of(t, 648) == 2.5f,
          "look 1 + Timecycle bloom 200 %%: 648 MUL 2.5 (the clamp)");
    lk_vals k2 = lk_defaults();
    lk_pick(k2, 2);
    CHECK(k2.grain == 0, "look 2 has its grain OFF");
    k2.ggrain = 1;
    CHECK(lk_build_table(k2, t) > 0 && has(t, 655, LK_MODE_SET, 0.0f), "look 2 (grain OFF) + Film grain GAME: still 655 SET 0");
    /* lk_pick keeps the six */
    lk_vals p = a;
    lk_pick(p, 7);
    CHECK(p.gsat == 150 && p.gexp == -50 && p.gwarm == -30 && p.gbloom == 25 && p.ggrain == 0 && p.glens == 0 && p.profile == 7,
          "lk_pick keeps the rows");
    lk_pick(p, 0);
    CHECK(p.gbloom == 25 && !lk_is_stock(p) && !lk_holds(p, false), "Look OFF, rows kept: not stock, no hold");
    /* the file: every row's value alone and all together, with profile 5, -5, 0 */
    const int profs[3] = {5, -5, 0};
    for (int pi = 0; pi < 3; pi++)
    {
        lk_vals base5 = lk_defaults();
        if (profs[pi] != 0)
        {
            lk_pick(base5, profs[pi] < 0 ? -profs[pi] : profs[pi]);
            if (profs[pi] < 0)
                lk_pick(base5, 0);
        }
        int bad = 0, count = 0;
        for (int x = 0; x <= 180; x += LK_GSAT_STEP) /* C7: the 5 grid */
        {
            lk_vals q = base5, r = lk_defaults();
            q.gsat = x;
            count++;
            bad += !(lk_format(s, sizeof(s), q) > 0 && lk_parse(s, r) == 1 && !memcmp(&r, &q, sizeof(r)));
        }
        for (int x = -150; x <= 150; x += 10)
        {
            lk_vals q = base5, r = lk_defaults();
            q.gexp = x;
            count++;
            bad += !(lk_format(s, sizeof(s), q) > 0 && lk_parse(s, r) == 1 && !memcmp(&r, &q, sizeof(r)));
        }
        for (int x = -100; x <= 100; x += 10)
        {
            lk_vals q = base5, r = lk_defaults();
            q.gwarm = x;
            count++;
            bad += !(lk_format(s, sizeof(s), q) > 0 && lk_parse(s, r) == 1 && !memcmp(&r, &q, sizeof(r)));
        }
        for (int i = 0; i < LK_NGBLOOM; i++)
        {
            lk_vals q = base5, r = lk_defaults();
            q.gbloom = LK_GBLOOM_PCT[i];
            count++;
            bad += !(lk_format(s, sizeof(s), q) > 0 && lk_parse(s, r) == 1 && !memcmp(&r, &q, sizeof(r)));
        }
        for (int x = 0; x < 4; x++)
        {
            lk_vals q = base5, r = lk_defaults();
            q.ggrain = x & 1, q.glens = x >> 1;
            count++;
            bad += !(lk_format(s, sizeof(s), q) > 0 && lk_parse(s, r) == 1 && !memcmp(&r, &q, sizeof(r)));
        }
        lk_vals q = base5, r = lk_defaults();
        q.gsat = 180, q.gexp = -150, q.gwarm = -100, q.gbloom = 125, q.ggrain = 0, q.glens = 0;
        const int len = lk_format(s, sizeof(s), q);
        bad += !(len > 0 && lk_parse(s, r) == 1 && !memcmp(&r, &q, sizeof(r)));
        CHECK(!bad, "profile %d: %d of %d row values do not round trip", profs[pi], bad, count + 1);
        CHECK(len > 0 && len < 96, "profile %d: the longest line %d bytes (< 96: line[], g_lk_saved[])", profs[pi], len);
        lk_vals nb = base5;
        CHECK(lk_format(s, sizeof(s), nb) > 0 && !strstr(s, " g"), "profile %d, neutral rows: no row key (\"%s\")", profs[pi], s);
    }
    lk_vals r = lk_defaults();
    CHECK(lk_parse("xgbloom=50 profile=0", r) == 1 && r.gbloom == 100 && lk_is_stock(r), "\"xgbloom=50\" is not read");
    r = lk_defaults();
    CHECK(lk_parse("profile=0 gbloom=60", r) == 1 && r.gbloom == 50, "gbloom=60 -> 50 (%d)", r.gbloom);
    CHECK(lk_format(s, sizeof(s), r) > 0 && !strcmp(s, "profile=0 gbloom=50\n"), "... written again as \"%s\"", s);
    r = lk_defaults();
    CHECK(lk_parse("profile=0 gsat=999", r) == 1 && r.gsat == 180, "gsat=999 -> 180");
    r = lk_defaults();
    CHECK(lk_parse("profile=0 gexp=-999 gwarm=999 gsat=-5 gbloom=9999", r) == 1 && r.gexp == -150 && r.gwarm == 100 &&
              r.gsat == 0 && r.gbloom == 200,
          "out of range: clamped");
    r = lk_defaults();
    CHECK(lk_parse("profile=0 gsat=104 gexp=-26 gwarm=35", r) == 1 && r.gsat == 105 && r.gexp == -30 && r.gwarm == 40,
          "off the grid: the nearest (gsat on the 5 grid since C7; %d %d %d)", r.gsat, r.gexp, r.gwarm);
    r = lk_defaults();
    CHECK(lk_parse("profile=0 gsat=75", r) == 1 && r.gsat == 75 && lk_format(s, sizeof(s), r) > 0 &&
              !strcmp(s, "profile=0 gsat=75\n") && lk_parse("profile=0 gsat=125", r) == 1 && r.gsat == 125 &&
              lk_parse("profile=0 gsat=102", r) == 1 && r.gsat == 100 && lk_parse("profile=0 gsat=103", r) == 1 &&
              r.gsat == 105,
          "gsat 75 / 125 kept and written; 102 -> 100, 103 -> 105");
    r = lk_defaults();
    CHECK(lk_parse("gbloom=25\n", r) == 0 && r.gbloom == 25 && r.profile == 0 && !lk_is_stock(r),
          "the rows are read without profile=");
    r = lk_defaults();
    CHECK(lk_parse("profile=4 ggrain=7 glens=0", r) == 1 && r.profile == 4 && r.ggrain == 1 && r.glens == 0,
          "ggrain=7 is not OFF; glens=0 is");
    lk_vals big = lk_defaults();
    big.gbloom = 25;
    CHECK(lk_format(s, 16, big) == -1, "a 16-byte buffer: -1");
    /* the state with the rows: no tick at this launch -> NEXT; the tick in -> READY */
    CHECK(lk_state(false, false, false, lk_is_stock(big)) == LK_ST_NEXT && lk_state(true, true, false, lk_is_stock(big)) == LK_ST_READY &&
              lk_state(false, false, false, lk_is_stock(lk_defaults())) == LK_ST_STOCK,
          "the rows alone: NEXT LAUNCH without the tick, READY with it");
}

/* the six rows' hands (DESIGN-GAMEBLOOM D2): Left / Right one step, held at the ends; Cross nothing on the number rows,
 * the other value on Film grain and Lens effects; no press, no change */
static void test_steps(void)
{
    CHECK(lk_snap(108, 1, 10, 0, 180) == 110 && lk_snap(108, -1, 10, 0, 180) == 100 && lk_snap(100, -1, 10, 0, 180) == 90 &&
              lk_snap(-15, 1, 10, -150, 150) == -10 && lk_snap(-15, -1, 10, -150, 150) == -20 &&
              lk_snap(180, 1, 10, 0, 180) == 180 && lk_snap(0, -1, 10, 0, 180) == 0,
          "lk_snap: the 10 grid, clamped");
    struct num
    {
        int id;
        int lk_vals::*f;
        int lo, hi, def, step;
    } nums[] = {{LK_R_SAT, &lk_vals::gsat, 0, 180, 100, 5}, /* C7: Saturation by 5 */
                {LK_R_EXP, &lk_vals::gexp, -150, 150, 0, 10},
                {LK_R_WARM, &lk_vals::gwarm, -100, 100, 0, 10}};
    for (const num &n : nums)
    {
        lk_vals v = lk_defaults();
        CHECK(!lk_step(v, n.id, 0, true) && v.*n.f == n.def, "row %d: Cross changes nothing", n.id);
        CHECK(!lk_step(v, n.id, 0, false), "row %d: no press, no change", n.id);
        int steps = 0;
        while (lk_step(v, n.id, 1, false))
            steps++;
        CHECK(v.*n.f == n.hi && steps == (n.hi - n.def) / n.step && !lk_step(v, n.id, 1, false),
              "row %d: Right to %d in %d steps, held", n.id, n.hi, steps);
        steps = 0;
        while (lk_step(v, n.id, -1, false))
            steps++;
        CHECK(v.*n.f == n.lo && steps == (n.hi - n.lo) / n.step && !lk_step(v, n.id, -1, false), "row %d: Left to %d, held",
              n.id, n.lo);
        CHECK(v.profile == 0 && v.sat == 100 && v.bloom == 100, "row %d: the Look's own values untouched", n.id);
    }
    lk_vals v = lk_defaults();
    v.gsat = 75;
    CHECK(lk_step(v, LK_R_SAT, -1, false) && v.gsat == 70, "Saturation 75 Left: 70");
    v.gsat = 75;
    CHECK(lk_step(v, LK_R_SAT, 1, false) && v.gsat == 80, "Saturation 75 Right: 80");
    v.gsat = 108; /* a stray value: to the next multiple of 5 */
    CHECK(lk_step(v, LK_R_SAT, 1, false) && v.gsat == 110, "Saturation 108 Right: 110");
    v = lk_defaults();
    CHECK(!lk_step(v, LK_R_GBLOOM, 0, true) && v.gbloom == 100, "Timecycle bloom: Cross changes nothing");
    int seen = 0;
    for (int i = LK_GBLOOM_DEF + 1; i < LK_NGBLOOM; i++)
        seen += lk_step(v, LK_R_GBLOOM, 1, false) && v.gbloom == LK_GBLOOM_PCT[i] && lk_row_val(v, LK_R_GBLOOM) == i;
    CHECK(seen == LK_NGBLOOM - 1 - LK_GBLOOM_DEF && !lk_step(v, LK_R_GBLOOM, 1, false) && v.gbloom == 200,
          "Timecycle bloom Right: 125, 150, 200, held");
    seen = 0;
    for (int i = LK_NGBLOOM - 2; i >= 0; i--)
        seen += lk_step(v, LK_R_GBLOOM, -1, false) && v.gbloom == LK_GBLOOM_PCT[i] && lk_row_val(v, LK_R_GBLOOM) == i;
    CHECK(seen == LK_NGBLOOM - 1 && !lk_step(v, LK_R_GBLOOM, -1, false) && v.gbloom == 0,
          "Timecycle bloom Left: all 9 down to OFF, held");
    for (int i = 1; i <= LK_GBLOOM_DEF; i++)
        (void)lk_step(v, LK_R_GBLOOM, 1, false);
    CHECK(v.gbloom == 100 && lk_rows_neutral(v), "... and back to 100 %%: neutral");
    v.gbloom = 60; /* a value off the steps (not from the file: lk_clamp would snap it) */
    CHECK(lk_step(v, LK_R_GBLOOM, 1, false) && v.gbloom == 75, "Timecycle bloom from 60 Right: 75");
    static const int toggles[2] = {LK_R_GRAIN, LK_R_LENS};
    for (int id : toggles)
    {
        int lk_vals::*f = id == LK_R_GRAIN ? &lk_vals::ggrain : &lk_vals::glens;
        lk_vals w = lk_defaults();
        CHECK(lk_row_val(w, id) == 0 && lk_step(w, id, 0, true) && w.*f == 0 && lk_row_val(w, id) == 1 && !lk_is_stock(w),
              "row %d: Cross OFF", id);
        CHECK(lk_step(w, id, 0, true) && w.*f == 1 && lk_is_stock(w), "row %d: Cross back to GAME", id);
        CHECK(lk_step(w, id, 1, false) && w.*f == 0 && lk_step(w, id, -1, false) && w.*f == 1, "row %d: Left / Right too", id);
        CHECK(!lk_step(w, id, 0, false), "row %d: no press, no change", id);
    }
    /* the page's rows in a build: the six, then the locks (the Look first without FSR4) */
    lk_page_state ps = {LK_ST_STOCK};
    md_build_lk_page(lk_defaults(), ps);
    CHECK(g_lk_count == (G6_FSR4_F4 ? 8 : 9) && g_lk_rowid[g_lk_count - 1] == LK_R_LLOCK &&
              g_lk_rowid[g_lk_count - 2] == LK_R_QLOCK && g_lk_rowid[G6_FSR4_F4 ? 0 : 1] == LK_R_SAT,
          "the page: %d rows", g_lk_count);
}

static bool same(const char *a, const char *b)
{
    return a && b && !strcmp(a, b);
}
static void test_state(void)
{
    CHECK(lk_state(true, true, false, true) == LK_ST_READY, "the tick in and running: READY (stock too)");
    CHECK(lk_state(true, false, false, false) == LK_ST_NOTICK, "in, no tick for 5 s: OFF");
    CHECK(lk_state(false, false, true, false) == LK_ST_BYTES && lk_state(false, false, true, true) == LK_ST_BYTES,
          "refused: OFF");
    CHECK(lk_state(false, false, false, true) == LK_ST_STOCK, "not in, stock: STOCK");
    CHECK(lk_state(false, false, false, false) == LK_ST_NEXT, "not in, a change: NEXT LAUNCH");
    /* the Look row's help by state (WMENU3 2.3) */
    lk_vals on = lk_defaults(), off = lk_defaults();
    lk_pick(on, 4);
    for (int s = 0; s < LK_ST_COUNT; s++)
    {
        const md_item a = lk_look_item(off, s), b = lk_look_item(on, s);
        if (s == LK_ST_BYTES)
            CHECK(a.greyed && b.greyed && a.nvals == 1 && !strcmp(a.vals[0], "UNAVAILABLE") && same(a.help, LK_H_LOOK_REFUSED) &&
                      same(b.help, LK_H_LOOK_REFUSED),
                  "refused: UNAVAILABLE, greyed, whatever the pick");
        else
            CHECK(!a.greyed && !b.greyed && a.nvals == 16 && same(a.help, LK_H_LOOK_OFF) &&
                      same(b.help, s == LK_ST_READY    ? LK_H_LOOK_LIVE
                                   : s == LK_ST_NOTICK ? LK_H_LOOK_WAIT
                                                       : LK_H_LOOK_NEXT),
                  "state %d: OFF's help, ON's by state", s);
    }
}

/* VPVT 5 (notes-2 FABLE-VPVT-DESIGN-1219.md 5): the eight more values - each alone with the Look OFF gives exactly its
 * entries, on top of a Look (Black level added, a clamp), neutral exact (test_golden's loop), the file's keys, the
 * longest line, clamps and snaps, lk_pick keeping them, the worst table */
static int more_n(const lk_more_row &m) /* a row's values: its list's, or lo..hi by step */
{
    return m.steps ? m.nsteps : (m.hi - m.lo) / m.step + 1;
}
static int more_value(const lk_more_row &m, int i)
{
    return m.steps ? m.steps[i] : m.lo + i * m.step;
}
static void test_more(void)
{
    char s[LK_LINE_MAX + 64];
    lk_table t;
    const lk_vals d = lk_defaults();
    CHECK(LK_NMORE == 10 && lk_more_neutral(d) && d.gcon == 100 && d.gneon == 100 && d.gblack == 100 && d.ghdrw == 100 &&
              d.gshadow == 100 && d.glod == 100 && d.gfar == 100 && d.gvig == 100 && d.gstars == 100 && d.gsun == 100 &&
              LK_GSHADOW_MAX == 120 && LK_GLOD_MAX == 120 && LK_GFAR_MAX == 130,
          "the ten's defaults: the game's own; the draw distance's tops 120 / 120 / 130");
    static const char *const KEYS[10] = {"gcon", "gneon", "gblack", "ghdrw", "gshadow", "glod", "gfar", "gvig", "gstars", "gsun"};
    for (int i = 0; i < LK_NMORE && i < 10; i++)
        CHECK(!strcmp(LK_MORE[i].key, KEYS[i]), "key %d: %s", i, LK_MORE[i].key);
    CHECK(TC_FILMIC_A == 838 && TC_FILMIC_B == 839 && TC_REFLECTION_TWEAK_EMISSIVE == 1313 && TC_POSTFX_SHIFT_COL_R == 683 &&
              TC_POSTFX_SHIFT_COL_G == 684 && TC_POSTFX_SHIFT_COL_B == 685 && TC_FILMIC_W == 844 &&
              TC_DIR_SHADOW_DIST_MULT == 177 && TC_LOD_MULT == 1331 && TC_FAR_CLIP == 1329 && TC_POSTFX_VIGNETTE == 741 &&
              TC_SKY_STARS_ITEN == 472 && TC_LIGHT_DIR_MULT == 3,
          "the timecycle indexes the design names");
    /* each alone, Look OFF: exactly its entries, its line, a round trip, not stock, no hold */
    const float bl90 = ((1.0f + (float)(90 - 100) / 100.0f) - 1.0f) * 0.18f;
    struct one
    {
        int lk_vals::*f;
        int x;
        uint32_t n;
        lk_entry e[8];
        const char *line;
    } rows[] = {
        {&lk_vals::gcon, 120, 2, {{838, LK_MODE_MUL, (float)120 / 100.0f}, {839, LK_MODE_MUL, (float)120 / 100.0f}}, "profile=0 gcon=120\n"},
        {&lk_vals::gneon, 150, 1, {{1313, LK_MODE_MUL, 1.5f}}, "profile=0 gneon=150\n"},
        {&lk_vals::gblack, 90, 3, {{683, LK_MODE_ADD, bl90}, {684, LK_MODE_ADD, bl90}, {685, LK_MODE_ADD, bl90}}, "profile=0 gblack=90\n"},
        {&lk_vals::ghdrw, 150, 1, {{844, LK_MODE_MUL, (float)150 / 100.0f}}, "profile=0 ghdrw=150\n"},
        {&lk_vals::gshadow, 75, 1, {{177, LK_MODE_MUL, (float)75 / 100.0f}}, "profile=0 gshadow=75\n"},
        {&lk_vals::glod, 75, 8, {{1331, LK_MODE_MUL, 0.75f}, {1332, LK_MODE_MUL, 0.75f}, {1333, LK_MODE_MUL, 0.75f}, {1334, LK_MODE_MUL, 0.75f},
                                 {1335, LK_MODE_MUL, 0.75f}, {1336, LK_MODE_MUL, 0.75f}, {1337, LK_MODE_MUL, 0.75f}, {1338, LK_MODE_MUL, 0.75f}},
         "profile=0 glod=75\n"},
        {&lk_vals::gfar, 75, 1, {{1329, LK_MODE_MUL, (float)75 / 100.0f}}, "profile=0 gfar=75\n"},
        {&lk_vals::gvig, 0, 1, {{741, LK_MODE_SET, 0.0f}}, "profile=0 gvig=0\n"}, /* 927a4fe's Off, the same entry */
        {&lk_vals::gvig, 50, 1, {{741, LK_MODE_MUL, 0.5f}}, "profile=0 gvig=50\n"},   /* PCALIGN 3: a scale */
        {&lk_vals::gvig, 150, 1, {{741, LK_MODE_MUL, 1.5f}}, "profile=0 gvig=150\n"},
        {&lk_vals::gstars, 400, 1, {{472, LK_MODE_MUL, 4.0f}}, "profile=0 gstars=400\n"}, /* PCALIGN 4 */
        {&lk_vals::gstars, 0, 1, {{472, LK_MODE_MUL, 0.0f}}, "profile=0 gstars=0\n"},
        {&lk_vals::gsun, 75, 1, {{3, LK_MODE_MUL, 0.75f}}, "profile=0 gsun=75\n"},
        {&lk_vals::gsun, 150, 1, {{3, LK_MODE_MUL, 1.5f}}, "profile=0 gsun=150\n"},
    };
    CHECK(bl90 > -0.01801f && bl90 < -0.01799f, "Black level 90 %%: ADD %.5f (-0.018)", (double)bl90);
    for (const one &r : rows)
    {
        lk_vals w = lk_defaults();
        w.*r.f = r.x;
        CHECK(!lk_rows_neutral(w) && !lk_more_neutral(w) && !lk_is_stock(w) && lk_build_table(w, t) == r.n && only(t, r.n, r.e),
              "%s alone, Look OFF: %u entries (%u)", r.line, r.n, t.count);
        CHECK(lk_format(s, sizeof(s), w) > 0 && !strcmp(s, r.line), "the line \"%s\" (want \"%s\")", s, r.line);
        lk_vals p = lk_defaults();
        CHECK(lk_parse(s, p) == 1 && !memcmp(&p, &w, sizeof(p)), "%s: round trip", r.line);
        CHECK(!lk_holds(w, false) && lk_state(false, false, false, lk_is_stock(w)) == LK_ST_NEXT,
              "%s: no hold; no tick at this launch: NEXT LAUNCH", r.line);
    }
    /* on top of a Look: Filmic's black level 0.76 + 10 % = 0.86 (an offset of -0.0252); Crisp's far clip 1.30 x 130 % is
     * held at ViceTuner's 1.5 */
    lk_vals w = lk_defaults();
    lk_pick(w, VT_PRESET_FILMIC);
    w.gblack = 110;
    float bl = 0.76f;
    bl += (float)(110 - 100) / 100.0f;
    const float off = (bl - 1.0f) * 0.18f;
    CHECK(lk_build_table(w, t) > 0 && has(t, 683, LK_MODE_ADD, off) && has(t, 685, LK_MODE_ADD, off) && off > -0.02521f &&
              off < -0.02519f,
          "Filmic + Black level 110 %%: 683..685 ADD %.5f", (double)off);
    w = lk_defaults();
    lk_pick(w, VT_PRESET_CRISP);
    w.gfar = 130;
    CHECK(lk_build_table(w, t) > 0 && val_of(t, 1329) == 1.5f, "Crisp + Far clip 130 %%: 1329 MUL 1.5 (the clamp; %.3f)",
          (double)val_of(t, 1329));
    w.gfar = 100, w.gvig = 100;
    lk_table base;
    lk_vals k = lk_defaults();
    lk_pick(k, VT_PRESET_CRISP);
    CHECK(lk_build_table(w, t) == lk_build_table(k, base) && !memcmp(&t, &base, sizeof(t)), "Crisp, the eight neutral: its table");
    w.gvig = 0;
    CHECK(lk_build_table(w, t) == base.count, "Crisp has no vignette already: Vignette 0 %% adds nothing (%u)", t.count);
    /* Vignette as a scale (FABLE-VPVT-PCALIGN-1219 3): a Look with none keeps its SET 0 and nothing is pushed; a Look
     * with the game's vignette gets one MUL, last; 100 % is the Look's table byte for byte */
    w.gvig = 150;
    CHECK(lk_build_table(w, t) == base.count && !memcmp(&t, &base, sizeof(t)) && has(t, 741, LK_MODE_SET, 0.0f),
          "Crisp (no vignette) + Vignette 150 %%: Crisp's table, %u entries", t.count);
    lk_vals fm = lk_defaults();
    lk_pick(fm, VT_PRESET_FILMIC);
    lk_table fbase;
    const uint32_t fn = lk_build_table(fm, fbase);
    fm.gvig = 50;
    CHECK(lk_build_table(fm, t) == fn + 1 && !memcmp(t.e, fbase.e, sizeof(lk_entry) * fn) && t.e[fn].idx == 741 &&
              t.e[fn].mode == LK_MODE_MUL && t.e[fn].val == 0.5f,
          "Filmic + Vignette 50 %%: Filmic's %u entries, then 741 MUL 0.5", fn);
    fm.gvig = 100;
    CHECK(lk_build_table(fm, t) == fn && !memcmp(&t, &fbase, sizeof(t)), "Filmic + Vignette 100 %%: Filmic's table byte for byte");
    int vig_entries = 0;
    static const int VIGS[4] = {0, 25, 125, 150};
    for (int look = 0; look < VT_PRESET_COUNT; look++)
        for (int x : VIGS)
        {
            lk_vals a = lk_defaults();
            lk_pick(a, look);
            a.gvig = x;
            (void)lk_build_table(a, t);
            int n741 = 0;
            for (uint32_t i = 0; i < t.count; i++)
                n741 += t.e[i].idx == 741;
            vig_entries += n741 == 1;
        }
    CHECK(vig_entries == VT_PRESET_COUNT * 4, "every look, Vignette 0 / 25 / 125 / 150 %%: one 741 entry (%d of %d)",
          vig_entries, VT_PRESET_COUNT * 4);
    /* an older line's gvig=1 (the old neutral, never written: neutral keys are left out) is 0 % by the nearest step */
    lk_vals r0 = lk_defaults();
    CHECK(lk_parse("profile=0 gvig=1", r0) == 1 && r0.gvig == 0, "gvig=1: the nearest step 0 %% (%d)", r0.gvig);
    /* Stars on a Look with its own 472 (Clear Night's MUL 3.0, the only one): ours after it, the product held to 8.0 */
    lk_vals cn = lk_defaults();
    lk_pick(cn, VT_PRESET_CLEAR_NIGHT);
    lk_table cbase;
    const uint32_t cnn = lk_build_table(cn, cbase);
    CHECK(cnn > 0 && cbase.e[0].idx == 472 && cbase.e[0].mode == LK_MODE_MUL && cbase.e[0].val == 3.0f,
          "Clear Night's own 472 MUL 3.0 first");
    static const int STARS[4] = {800, 400, 200, 50};
    for (int x : STARS)
    {
        cn.gstars = x;
        const float want = x * 3 > 800 ? 8.0f / 3.0f : (float)x / 100.0f;
        CHECK(lk_build_table(cn, t) == cnn + 1 && !memcmp(t.e, cbase.e, sizeof(lk_entry) * cnn) && t.e[cnn].idx == 472 &&
                  t.e[cnn].mode == LK_MODE_MUL && t.e[cnn].val == want,
              "Clear Night + Stars %d %%: 3.0 then %.4f (want %.4f)", x, (double)t.e[cnn].val, (double)want);
    }
    for (int look = 0; look < VT_PRESET_COUNT; look++) /* no other look touches 472 or 3 */
    {
        lk_vals a = lk_defaults();
        lk_pick(a, look);
        (void)lk_build_table(a, t);
        int n = 0;
        for (uint32_t i = 0; i < t.count; i++)
            n += (t.e[i].idx == 472) * (look == VT_PRESET_CLEAR_NIGHT ? 0 : 1) + (t.e[i].idx == 3);
        CHECK(n == 0, "look %d: no 472 (but Clear Night) and no 3 of its own", look);
    }
    lk_vals ss = lk_defaults();
    ss.gstars = 200, ss.gsun = 125;
    lk_pick(ss, 7);
    CHECK(ss.gstars == 200 && ss.gsun == 125 && lk_build_table(ss, t) > 0 && t.e[t.count - 2].idx == 472 &&
              t.e[t.count - 1].idx == 3 && t.e[t.count - 1].val == 1.25f,
          "lk_pick keeps Stars and Sun light; their entries last, Stars then Sun light");
    /* the file: the neutral line as before; the longest (every key, profile=-15) fits and round-trips */
    CHECK(lk_format(s, sizeof(s), lk_defaults()) > 0 && !strcmp(s, "profile=0\n"), "neutral: \"profile=0\"");
    lk_vals q = lk_defaults();
    lk_pick(q, 15);
    lk_pick(q, 0);
    q.gsat = 180, q.gexp = -150, q.gwarm = -100, q.gbloom = 125, q.ggrain = 0, q.glens = 0;
    q.gcon = 180, q.gneon = 300, q.gblack = 150, q.ghdrw = 200, q.gshadow = 120, q.glod = 120, q.gfar = 130, q.gvig = 150;
    q.gstars = 800, q.gsun = 150;
    const int len = lk_format(s, sizeof(s), q);
    lk_vals r = lk_defaults();
    CHECK(len > 0 && len < LK_LINE_MAX && !strncmp(s, "profile=-15 ", 12) && lk_parse(s, r) == 1 && !memcmp(&r, &q, sizeof(r)),
          "the longest line: %d bytes of %d, a round trip", len, LK_LINE_MAX);
    const char *tail = strstr(s, " gvig=150 gstars=800 gsun=150\n");
    CHECK(tail && tail[30] == 0, "the new keys after gvig=: \"%s\"", s);
    printf("look.txt: the longest line %d bytes (LK_LINE_MAX %d)\n", len, LK_LINE_MAX);
    CHECK(lk_format(s, (size_t)len, q) == -1 && lk_format(s, (size_t)len + 1, q) == len, "a buffer one short: -1");
    /* every value of each on its grid or list: a round trip */
    int bad = 0, count = 0;
    for (const lk_more_row &m : LK_MORE)
        for (int i = 0; i < more_n(m); i++)
        {
            lk_vals a = lk_defaults(), b = lk_defaults();
            lk_pick(a, 5);
            a.*m.f = more_value(m, i);
            count++;
            bad += !(lk_format(s, sizeof(s), a) > 0 && lk_parse(s, b) == 1 && !memcmp(&a, &b, sizeof(a)));
        }
    CHECK(!bad && count == 14 + 11 + 21 + 5 + 4 + 4 + 3 + 7 + 6 + 5, "%d of %d grid values do not round trip", bad, count);
    /* a list is the PC's steps (FABLE-VPVT-PCALIGN-1219 1.1), rising, its ends lo and hi, the top of the draw
     * distance's three their caps */
    static const int HDRW[] = {50, 75, 100, 150, 200}, SHADOW[] = {50, 75, 100, 120}, FAR[] = {75, 100, 130},
                     VIG[] = {0, 25, 50, 75, 100, 125, 150}, STARS6[] = {0, 50, 100, 200, 400, 800},
                     SUN[] = {50, 75, 100, 125, 150};
    const struct
    {
        const char *key;
        const int *s;
        int n;
    } lists[] = {{"ghdrw", HDRW, 5}, {"gshadow", SHADOW, 4}, {"glod", SHADOW, 4}, {"gfar", FAR, 3}, {"gvig", VIG, 7},
                 {"gstars", STARS6, 6},  {"gsun", SUN, 5}};
    for (const auto &l : lists)
    {
        const lk_more_row *m = nullptr;
        for (const lk_more_row &x : LK_MORE)
            m = !strcmp(x.key, l.key) ? &x : m;
        CHECK(m && m->steps && m->nsteps == l.n && !memcmp(m->steps, l.s, sizeof(int) * (size_t)l.n) && m->step == 0 &&
                  m->lo == l.s[0] && m->hi == l.s[l.n - 1] && m->neutral == 100,
              "%s: the PC's steps", l.key);
    }
    /* clamp and snap: a grid's nearest step (a half up), a list's nearest (a tie the lower); a stored value above a
     * lower top: the top, written again */
    r = lk_defaults();
    CHECK(lk_parse("profile=0 gcon=999 gneon=10 gblack=92 ghdrw=130 gshadow=150 glod=30 gfar=999 gvig=60", r) == 1 &&
              r.gcon == 180 && r.gneon == 50 && r.gblack == 90 && r.ghdrw == 150 && r.gshadow == 120 && r.glod == 50 &&
              r.gfar == 130 && r.gvig == 50,
          "clamped and snapped (%d %d %d %d %d %d %d %d)", r.gcon, r.gneon, r.gblack, r.ghdrw, r.gshadow, r.glod, r.gfar, r.gvig);
    CHECK(lk_format(s, sizeof(s), r) > 0 &&
              !strcmp(s, "profile=0 gcon=180 gneon=50 gblack=90 ghdrw=150 gshadow=120 glod=50 gfar=130 gvig=50\n"),
          "... written again as \"%s\"", s);
    r = lk_defaults();
    CHECK(lk_parse("profile=0 gblack=93 gneon=62 ghdrw=125 gvig=0", r) == 1 && r.gblack == 95 && r.gneon == 50 &&
              r.ghdrw == 100 && r.gvig == 0,
          "93 -> 95, 62 -> 50, 125 -> 100 (a tie: the lower), gvig=0 none (%d %d %d)", r.gblack, r.gneon, r.ghdrw);
    r = lk_defaults();
    CHECK(lk_parse("profile=0 gvig=999", r) == 1 && r.gvig == 150 && lk_parse("profile=0 gvig=-5", r) == 1 && r.gvig == 0 &&
              lk_parse("profile=0 gvig=112", r) == 1 && r.gvig == 100 && lk_parse("profile=0 gvig=113", r) == 1 &&
              r.gvig == 125,
          "Vignette: held to 0 .. 150 %%, 112 -> 100 (a tie: the lower), 113 -> 125");
    r = lk_defaults();
    CHECK(lk_parse("profile=0 ghdrw=120 gshadow=115 glod=110 gfar=60", r) == 1 && r.ghdrw == 100 && r.gshadow == 120 &&
              r.glod == 100 && r.gfar == 75,
          "the PC's steps: 120 -> 100, 115 -> 120, 110 -> 100 (a tie: the lower), 60 -> 75 (%d %d %d %d)", r.ghdrw,
          r.gshadow, r.glod, r.gfar);
    r = lk_defaults();
    CHECK(lk_parse("profile=0 gshadow=110 glod=999 gfar=150", r) == 1 && r.gshadow == 100 && r.glod == LK_GLOD_MAX &&
              r.gfar == LK_GFAR_MAX && lk_format(s, sizeof(s), r) > 0 && !strcmp(s, "profile=0 glod=120 gfar=130\n"),
          "a tie the lower; over a cap: the cap (\"%s\")", s);
    r = lk_defaults();
    CHECK(lk_parse("profile=0 xgcon=50 gfar=", r) == 1 && lk_is_stock(r), "\"xgcon=\" and an empty value: not read");
    /* lk_pick keeps the eight */
    lk_vals p = q;
    lk_pick(p, 7);
    CHECK(p.profile == 7 && p.gcon == 180 && p.gneon == 300 && p.gblack == 150 && p.ghdrw == 200 && p.gshadow == 120 &&
              p.glod == 120 && p.gfar == 130 && p.gvig == 150 && p.gstars == 800 && p.gsun == 150,
          "lk_pick keeps the ten");
    /* the worst table: every look with all sixteen off the game's own - at most 38 of LK_MAX_ENTRIES (FABLE-VPVT-PCALIGN
     * 4: 36 + Stars + Sun light; Vignette's MUL takes its SET's place) */
    uint32_t worst = 0;
    for (int look = 0; look < VT_PRESET_COUNT; look++)
    {
        lk_vals a = q;
        lk_pick(a, look);
        const uint32_t n = lk_build_table(a, t);
        worst = n > worst ? n : worst;
    }
    CHECK(worst <= 38 && worst <= LK_MAX_ENTRIES, "the worst table: %u entries (38 at most, LK_MAX_ENTRIES %d)", worst,
          (int)LK_MAX_ENTRIES);
    printf("look tick: the worst table %u entries of %d\n", worst, (int)LK_MAX_ENTRIES);
}

/* VPVT 5 (FABLE-VPVT-DESIGN-1219.md 1.2, 5): the Settings tab's ViceTuner page against this page's values - lk_words.h's
 * grids are menu_lk.h's ranges and steps (every value one lk_clamp keeps, the ends), Timecycle bloom's steps
 * LK_GBLOOM_PCT, each grid's field its look.txt key, the neutral lk_defaults'; stab.h's State order LK_ST_*'s, its word
 * lk_state's */
static void test_vt_grids(void)
{
    CHECK(LK_NGBLOOM == 9 && sizeof(LKW_GBLOOM_PCT) == sizeof(LK_GBLOOM_PCT) &&
              !memcmp(LKW_GBLOOM_PCT, LK_GBLOOM_PCT, sizeof(LK_GBLOOM_PCT)) && LKW_GRIDS[LKW_GBLOOM].nsteps == LK_NGBLOOM,
          "Timecycle bloom's steps: LK_GBLOOM_PCT's");
    lk_vals d = lk_defaults();
    int *seen[LKW_N] = {};
    for (int k = 0; k < LKW_N; k++)
    {
        const lkw_grid &g = LKW_GRIDS[k];
        lk_vals v = lk_defaults();
        int *f = lkw_field(v, k);
        seen[k] = f;
        CHECK(f && *lkw_field(d, k) == g.neutral, "%s: the game's own %d is lk_defaults'", g.key, g.neutral);
        for (int j = 0; f && j < k; j++)
            CHECK(seen[j] != f, "%s: its own field", g.key);
        if (!f)
            continue;
        /* every value one lk_clamp keeps; past the ends the ends */
        int kept = 0;
        for (int i = 0; i < lkw_n(k); i++)
        {
            *f = lkw_value(k, i);
            lk_vals c = v;
            lk_clamp(c);
            kept += !memcmp(&c, &v, sizeof(c));
        }
        CHECK(kept == lkw_n(k), "%s: %d of %d values kept by lk_clamp", g.key, kept, lkw_n(k));
        const int lo = g.first < g.last ? g.first : g.last, hi = g.first < g.last ? g.last : g.first;
        *f = g.fmt == LKW_F_GAME ? 0 : lo - 1000; /* a GAME row: 0 stays, any other number is 1 */
        lk_clamp(v);
        const int got_lo = *f;
        *f = hi + 1000;
        lk_clamp(v);
        /* Desaturation, a mirror: the PC's top 150 % under the page's 180 (FABLE-VPVT-PCALIGN-1219 2) */
        CHECK(got_lo == lo && (*f == hi || (k == LKW_SAT && hi == 150 && *f == 180)),
              "%s: lk_clamp's ends %d .. %d (the grid's %d .. %d)", g.key, got_lo, *f, lo, hi);
        /* the field is the key's: a value off the game's own is written as key=value */
        v = lk_defaults();
        *f = lkw_value(k, lkw_index(k, g.neutral) == 0 ? 1 : 0);
        char line[LK_LINE_MAX], want[32];
        snprintf(want, sizeof(want), " %s=%d", g.key, *f);
        CHECK(lk_format(line, sizeof(line), v) > 0 && strstr(line, want) && !lk_is_stock(v), "%s: \"%s\" in \"%s\"", g.key, want,
              line);
    }
    CHECK(lkw_field(d, LKW_N) == nullptr && lkw_field(d, -1) == nullptr, "no field past the grids");
    /* LK_MORE's grids are the tab's */
    for (const lk_more_row &m : LK_MORE)
    {
        int k = 0;
        while (k < LKW_N && strcmp(LKW_GRIDS[k].key, m.key))
            k++;
        const lkw_grid &g = LKW_GRIDS[k < LKW_N ? k : 0];
        const bool same_grid = m.steps ? g.steps && g.nsteps == m.nsteps &&
                                             !memcmp(g.steps, m.steps, sizeof(int) * (size_t)m.nsteps) &&
                                             g.first == m.lo && g.last == m.hi && g.step == 0
                                       : !g.steps && g.first == m.lo && g.last == m.hi && g.step == m.step;
        CHECK(k < LKW_N && same_grid && g.neutral == m.neutral, "%s: the tab's grid is LK_MORE's", m.key);
    }
    CHECK(LKW_GRIDS[LKW_SHADOW].last == LK_GSHADOW_MAX && LKW_GRIDS[LKW_LOD].last == LK_GLOD_MAX &&
              LKW_GRIDS[LKW_FAR].last == LK_GFAR_MAX,
          "the draw distance's tops: LK_G*_MAX");
    /* the mirror rule through the page's two helpers (stab.h stab_vt_from / stab_vt_to, FABLE-VPVT-PCALIGN-1219 2): a
     * value off the tab's grid shows the nearest word, never The game's off the game's own; a sync with no pick writes
     * nothing back; a pick stores its step exactly */
    {
        stab_vals sv{}, old{};
        lk_vals g = lk_defaults();
        stab_vt_from(g, sv);
        bool neutral = true;
        for (int f = STAB_F_TEXP; f < STAB_NF; f++)
            if (lkw_of(f) >= 0)
                neutral = neutral && lkw_value(lkw_of(f), sv.v[f]) == LKW_GRIDS[lkw_of(f)].neutral;
        CHECK(neutral, "the game's own: every value row at its The game's");
        g.gexp = 20, g.gsat = 90, g.gwarm = 30, g.gbloom = 75, g.gstars = 200;
        const lk_vals before = g;
        stab_vt_from(g, sv);
        old = sv;
        CHECK(sv.v[STAB_F_TEXP] == 4 && sv.v[STAB_F_TSAT] == 2 && sv.v[STAB_F_TWARM] == 13 && sv.v[STAB_F_TGBLOOM] == 4 &&
                  sv.v[STAB_F_TSTARS] == 3,
              "Exposure +0.2: +0.5 EV (not The game's); Saturation 90: Desaturation 75 %%; exact elsewhere (%d %d)",
              sv.v[STAB_F_TEXP], sv.v[STAB_F_TSAT]);
        CHECK(!stab_vt_to(sv, old, g) && !memcmp(&g, &before, sizeof(g)), "no pick: nothing written back (gexp 20, gsat 90)");
        sv.v[STAB_F_TEXP] = 5, sv.v[STAB_F_TSUN] = 1;
        CHECK(stab_vt_to(sv, old, g) && g.gexp == 100 && g.gsun == 75 && g.gsat == 90 && g.gwarm == 30,
              "a pick of +1 EV and Sun light 75 %%: gexp 100, gsun 75, the rest as they were (%d %d)", g.gexp, g.gsun);
        lk_vals c = g;
        lk_clamp(c);
        CHECK(!memcmp(&c, &g, sizeof(c)), "the picks are values lk_clamp keeps");
        char line[LK_LINE_MAX];
        CHECK(lk_format(line, sizeof(line), g) > 0 && strstr(line, " gexp=100") && strstr(line, " gsat=90") &&
                  strstr(line, " gsun=75"),
              "look.txt: \"%s\"", line);
    }
    /* State: stab.h's order is LK_ST_*'s; the word of every state lk_state gives, and the prediction of NEXT / STOCK */
    CHECK((int)STAB_VT_ST_READY == (int)LK_ST_READY && (int)STAB_VT_ST_NEXT == (int)LK_ST_NEXT &&
              (int)STAB_VT_ST_BYTES == (int)LK_ST_BYTES && (int)STAB_VT_ST_NOTICK == (int)LK_ST_NOTICK &&
              (int)STAB_VT_ST_STOCK == (int)LK_ST_STOCK && (int)STAB_VT_NST == (int)LK_ST_COUNT,
          "State's order: LK_ST_*");
    static const int WORD[LK_ST_COUNT] = {STAB_LK_LIVE, STAB_LK_RESTART, STAB_LK_VERSION, STAB_LK_WAITING, STAB_LK_STOCK};
    for (int b = 0; b < 16; b++)
    {
        const bool tick_in = b & 1, ticking = b & 2, refused = b & 4, stock = b & 8;
        const int st = lk_state(tick_in, ticking, refused, stock);
        CHECK(stab_vt_state_word(st, stock) == WORD[st], "lk_state %d (in %d ticking %d refused %d stock %d): \"%s\"", st,
              tick_in, ticking, refused, stock, STAB_LOCK_NAMES[stab_vt_state_word(st, stock)]);
        for (int s2 = 0; s2 < 2; s2++) /* the rows changed since lk_poll: the word it will give */
            CHECK(tick_in || refused || stab_vt_state_word(st, s2 != 0) == WORD[lk_state(false, false, false, s2 != 0)],
                  "lk_state %d, stock now %d: the next poll's word", st, s2);
    }
}

/* the eboot's 18 bytes (text: file offset = va + 0x4000) */
static void test_eboot(const char *path)
{
    FILE *f = fopen(path, "rb");
    CHECK(f != nullptr, "open %s", path);
    if (!f)
        return;
    uint8_t b[LK_SITE_LEN + 2];
    const bool ok = fseek(f, (long)(LK_VA_SITE + 0x4000u), SEEK_SET) == 0 && fread(b, 1, sizeof(b), f) == sizeof(b);
    fclose(f);
    CHECK(ok && !memcmp(b, LK_SITE_BYTES, LK_SITE_LEN), "the eboot's bytes at 0x64b3f68 are the expected 18");
    CHECK(ok && b[LK_SITE_LEN] == 0x80 && b[LK_SITE_LEN + 1] == 0x3D, "0x64b3f7a: cmp byte [rip + ...] (flags anew)");
    printf("eboot: the look site checked against %s\n", path);
}

int main(void)
{
    test_apply();
#if GB_HAVE_TC_0103
    test_apply_0103();
#endif
    test_site();
    test_table();
    test_golden();
    test_file();
    test_rows();
    test_steps();
    test_state();
    test_more();
    test_vt_grids();
    const char *eb = getenv("EBOOT");
    if (eb && *eb)
        test_eboot(eb);
    else
        printf("eboot: not given (EBOOT=<eboot.bin> also checks the look site's bytes)\n");
    printf("lookfx_test: %s (%ld checks, %d failed)\n", g_fail ? "FAIL" : "PASS", g_checks, g_fail);
    return g_fail ? 1 : 0;
}
