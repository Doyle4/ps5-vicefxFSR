/* Host test of the look tick and the LOOK & WORLD page (ps5-fsr4-lite THIET-KE-VICETUNER-PORT.md 3.3, 3.4):
 *   - lk_apply_entries (look_rows.h, ViceTuner's cave in C) on two fake arrays: SET / MUL / ADD, both arrays, index
 *     1407 refused, 65 entries capped at 64, an empty table leaves the arrays untouched;
 *   - the site: the three replayed instructions' offsets and operands (the guard's address, the stack slot), the
 *     jump written over it (movabs r11 + jmp r11 + 5 nop, 18 bytes), lk_site_check on every kind of bytes, the
 *     thunk's head and file round trip, the shared words' layout;
 *   - vt_look.h with Film grain and Lens effects OFF: exactly 4 entries (655, 822, 823, 820 SET 0); stock: none;
 *   - /data/ps5-fg-look.txt: format and parse round trip, clamps, a damaged line, an empty file;
 *   - V4 golden: for each of the 16 looks, vt_look.h's table equals ViceTuner's own (vt_golden.h, made from their
 *     vt_timecycle.c at 3bc7287) entry by entry, value bits included; the page's pick of a look gives the same table
 *     (plus lens distortion 820 where the look turns the colour fringes off: our Lens effects row); the names; the
 *     slider clamps; Left / Right on the number rows (snap to the 10 grid, the ends);
 *   - the State row for every input; the page built in every state;
 *   - with EBOOT=<eboot.bin>: the 18 bytes at 0x64b3f68 in the eboot and the instruction after them.
 *   bash native/m3b3/tests/run_lookfx_test.sh */
#include <stdio.h>
#include <stdlib.h>

#include "../menu_draw.h"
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

static float g_arr[(LK_REN_OFF / 4u) + LK_VAR_COUNT + 16];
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
    uint8_t h[LK_THUNK_HEAD_LEN];
    lk_thunk_head(h, 0x400000ull);
    uint64_t a;
    memcpy(&a, h + 2, 8);
    CHECK(h[0] == 0x48 && h[1] == 0xB8 && a == 0xA7E9FA8ull, "the thunk starts with movabs rax, 0xa7e9fa8");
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
    CHECK(!lk_is_stock(v) && lk_build_table(v, t) == 1 && has(t, 655, LK_MODE_SET, 0.f), "Film grain OFF: 655 SET 0");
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
        /* the page's line round trip keeps the table */
        char line[96];
        lk_vals r = lk_defaults();
        CHECK(lk_format(line, sizeof(line), v) > 0 && lk_parse(line, r) == 7 && !memcmp(&r, &v, sizeof(v)),
              "look %u: look.txt round trip", p);
    }
    printf("golden: 16 looks = ViceTuner's tables; %d of them also drop the lens distortion (Lens effects OFF)\n",
           extra820);
    /* the 16 names as the Look row shows them */
    lk_page_state ps = {LK_ST_READY};
    md_build_lk_page(lk_defaults(), ps);
    CHECK(g_lk_items[LK_R_LOOK].nvals == 16 && !strcmp(g_lk_items[LK_R_LOOK].vals[9], "NEO-NOIR B&W") &&
              !strcmp(g_lk_items[LK_R_LOOK].vals[11], "80S VHS RETRO") && !strcmp(g_lk_items[LK_R_LOOK].vals[0], "STOCK"),
          "the Look row's 16 names in capitals");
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
    /* Left / Right on the number rows */
    CHECK(lk_snap(108, 1, 10, 0, 180) == 110 && lk_snap(108, -1, 10, 0, 180) == 100, "108 %%: 110 / 100");
    CHECK(lk_snap(-15, 1, 10, -150, 150) == -10 && lk_snap(-15, -1, 10, -150, 150) == -20, "-0.15: -0.10 / -0.20");
    CHECK(lk_snap(100, 1, 10, 0, 180) == 110 && lk_snap(100, -1, 10, 0, 180) == 90, "100 %%: 110 / 90");
    CHECK(lk_snap(180, 1, 10, 0, 180) == 180 && lk_snap(0, -1, 10, 0, 180) == 0, "the ends hold");
    lk_vals v = lk_defaults();
    CHECK(lk_step(v, LK_R_SAT, 1, false) && v.sat == 110, "Saturation Right: 110 %%");
    v.sat = 180;
    CHECK(!lk_step(v, LK_R_SAT, 1, false) && v.sat == 180, "Saturation at 180 %%: no change");
    CHECK(!lk_step(v, LK_R_EXP, 0, true), "Cross on a number row: nothing");
    CHECK(lk_step(v, LK_R_EXP, -1, false) && v.exp == -10 && lk_step(v, LK_R_WARM, 1, false) && v.warm == 10 &&
              lk_step(v, LK_R_BLOOM, -1, false) && v.bloom == 90,
          "Exposure / Warmth / Bloom step");
    lk_table t;
    (void)lk_build_table(v, t);
    CHECK(has(t, 794, LK_MODE_ADD, -0.1f) && has(t, 679, LK_MODE_MUL, 1.0f + 0.1f * 0.20f) && has(t, 648, LK_MODE_MUL, 0.9f) &&
              has(t, 654, LK_MODE_MUL, 1.8f),
          "the rows' entries in the table");
    /* the Look row: Left / Right round the 16, each pick resets the six rows under it */
    v = lk_defaults();
    CHECK(lk_step(v, LK_R_LOOK, -1, false) && v.profile == 15 && v.sat == 65 && v.exp == -10 && v.bloom == 125 &&
              v.lens == 0 && v.grain == 1,
          "Look Left from STOCK: EMERALD CINEMA with its values");
    CHECK(lk_step(v, LK_R_LOOK, 1, false) && v.profile == 0 && lk_is_stock(v), "Look Right: STOCK, all rows back");
    CHECK(lk_step(v, LK_R_LOOK, 0, true) && v.profile == 1, "Cross: the next look");
    /* the number rows' texts */
    v = lk_defaults();
    lk_pick(v, VT_PRESET_FILMIC);
    md_build_lk_page(v, ps);
    CHECK(!strcmp(g_lk_items[LK_R_SAT].vals[0], "88 %") && !strcmp(g_lk_items[LK_R_EXP].vals[0], "-0.15") &&
              !strcmp(g_lk_items[LK_R_WARM].vals[0], "0") && !strcmp(g_lk_items[LK_R_BLOOM].vals[0], "125 %"),
          "Filmic Cinema's rows: %s %s %s %s", g_lk_items[LK_R_SAT].vals[0], g_lk_items[LK_R_EXP].vals[0],
          g_lk_items[LK_R_WARM].vals[0], g_lk_items[LK_R_BLOOM].vals[0]);
    v.exp = 150, v.warm = -100;
    md_build_lk_page(v, ps);
    CHECK(!strcmp(g_lk_items[LK_R_EXP].vals[0], "+1.5") && !strcmp(g_lk_items[LK_R_WARM].vals[0], "-100"), "the ends' texts");
    v.exp = 0, v.warm = 30;
    md_build_lk_page(v, ps);
    CHECK(!strcmp(g_lk_items[LK_R_EXP].vals[0], "0.0") && !strcmp(g_lk_items[LK_R_WARM].vals[0], "+30"), "0.0 and +30");
}

static void test_file(void)
{
    char s[128];
    lk_vals v = lk_defaults();
    CHECK(lk_format(s, sizeof(s), v) > 0 && !strcmp(s, "profile=0 sat=100 exp=0 warm=0 bloom=100 grain=1 lens=1\n"),
          "the default line: %s", s);
    lk_vals w = lk_defaults();
    w.profile = 9, w.sat = 0, w.exp = -10, w.warm = 30, w.bloom = 145, w.grain = 0, w.lens = 0;
    CHECK(lk_format(s, sizeof(s), w) > 0, "format");
    lk_vals r = lk_defaults();
    CHECK(lk_parse(s, r) == 7 && r.profile == 9 && r.sat == 0 && r.exp == -10 && r.warm == 30 && r.bloom == 145 &&
              r.grain == 0 && r.lens == 0,
          "round trip: %s", s);
    r = lk_defaults();
    CHECK(lk_parse("profile=99 sat=500 exp=-900 warm=300 bloom=-5 grain=7 lens=0\r\n", r) == 7 && r.profile == 15 &&
              r.sat == 180 && r.exp == -150 && r.warm == 100 && r.bloom == 0 && r.grain == 1 && r.lens == 0,
          "clamped");
    r = lk_defaults();
    CHECK(lk_parse("xsat=10 sat=x bloom=120", r) == 1 && r.sat == 100 && r.bloom == 120, "a damaged line: what is good");
    r = lk_defaults();
    CHECK(lk_parse("", r) == 0 && lk_is_stock(r), "an empty file: stock");
    CHECK(lk_format(s, 10, v) < 0, "a short buffer");
}

static void test_state(void)
{
    CHECK(lk_state(true, true, false, true) == LK_ST_READY, "the tick in and running: READY (stock too)");
    CHECK(lk_state(true, false, false, false) == LK_ST_NOTICK, "in, no tick for 5 s: OFF");
    CHECK(lk_state(false, false, true, false) == LK_ST_BYTES && lk_state(false, false, true, true) == LK_ST_BYTES,
          "refused: OFF");
    CHECK(lk_state(false, false, false, true) == LK_ST_STOCK, "not in, stock: STOCK");
    CHECK(lk_state(false, false, false, false) == LK_ST_NEXT, "not in, a change: NEXT LAUNCH");
    for (int s = 0; s < LK_ST_COUNT; s++)
    {
        lk_page_state ps = {s};
        md_build_lk_page(lk_defaults(), ps);
        CHECK(g_lk_items[LK_R_STATE].greyed && !strcmp(g_lk_items[LK_R_STATE].vals[0], LK_STATE_NAMES[s]) &&
                  g_lk_items[LK_R_STATE].help == LK_STATE_HELP[s],
              "State %d shown", s);
        const char *h = LK_STATE_HELP[s];
        CHECK(!strncmp(h, LK_STATE_NAMES[s], strlen(LK_STATE_NAMES[s])), "State %d's help starts with its name", s);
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
    test_site();
    test_table();
    test_golden();
    test_file();
    test_state();
    const char *eb = getenv("EBOOT");
    if (eb && *eb)
        test_eboot(eb);
    else
        printf("eboot: not given (EBOOT=<eboot.bin> also checks the look site's bytes)\n");
    printf("lookfx_test: %s (%ld checks, %d failed)\n", g_fail ? "FAIL" : "PASS", g_checks, g_fail);
    return g_fail ? 1 : 0;
}
