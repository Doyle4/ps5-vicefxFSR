/* Host test of tc_switch.h (the lighting switch, step 1: the read-only look) and of gen_tc_table_h.py's header, on a
 * fake store: run_tc_switch_test.sh builds it twice, with a synthetic table (TC_GEN) and with the empty one (TC_EMPTY). */
#include "../tc_switch.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <vector>
#if defined(TC_GEN) || defined(TC_EMPTY)
#include "tc_table_data.h"
#endif

static int g_fail = 0, g_checks = 0;
#define CHECK(c)                                                                                                       \
    do                                                                                                                 \
    {                                                                                                                  \
        g_checks++;                                                                                                    \
        if (!(c))                                                                                                      \
        {                                                                                                              \
            g_fail++;                                                                                                  \
            fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #c);                                               \
        }                                                                                                              \
    } while (0)

/* a store of `cap` cycles, as the title allocates it: 0x20 header (its +0x18 = 64), then the cycles */
struct fake_store
{
    std::vector<uint8_t> mem;
    uint8_t *store() { return mem.data() + 0x20; }
    explicit fake_store(uint32_t cap) : mem(0x20 + (size_t)cap * tc_lay_now()->cycle, 0)
    {
        const uint64_t c = TC_STORE_CAP;
        memcpy(mem.data() + 0x18, &c, 8);
    }
    void hash(uint32_t i, uint32_t h) { memcpy(store() + (uint64_t)i * tc_lay_now()->cycle + tc_lay_now()->hash_at, &h, 4); }
    void put(uint32_t ci, const tc_entry &e, uint16_t v) { memcpy(store() + tc_offset(ci, e), &v, 2); }
    uint16_t get(uint32_t ci, const tc_entry &e)
    {
        uint16_t v;
        memcpy(&v, store() + tc_offset(ci, e), 2);
        return v;
    }
};

static void test_hash_and_shape(void)
{
    CHECK(tc_joaat("a") == 0xCA2E9442u); /* Jenkins one-at-a-time; names are lowered first */
    CHECK(tc_joaat("A") == 0xCA2E9442u);
    CHECK(tc_joaat("The quick brown fox jumps over the lazy dog") == 0x2D1643CEu);
    CHECK(tc_joaat("") == 0u);
    const tc_entry urban0 = {0, 0, 1u << 4 | 0u, 1, 2};
    const tc_lay &l = *tc_lay_now();
    CHECK(tc_lay_known());
    CHECK(tc_offset(0, urban0) == 0x20u + l.region); /* region 1 starts where the blend reads it */
    const tc_entry last = {TC_VAR_COUNT - 1u, 0, 1u << 4 | 12u, 1, 2};
    CHECK(tc_fits(last, 1));
    CHECK(tc_offset(0, last) + 2u <= l.hash_at); /* the last value ends before the cycle's hash */
    CHECK(tc_offset(3, urban0) == 3u * l.cycle + 0x20u + l.region);
    if (g_gb == GB_0102) /* the sizes measured on 01.002.001, as before the second build */
        CHECK(l.vars == TC_VAR_COUNT && l.sample == TC_SAMPLE_SIZE && l.region == TC_REGION_SIZE &&
              l.hash_at == TC_CYCLE_HASH && l.cycle == TC_CYCLE_SIZE && l.ren_off == 0x16C0u);
    CHECK(!tc_fits(tc_entry{0, 0, 2u << 4, 1, 2}, 1));          /* region 2 */
    CHECK(!tc_fits(tc_entry{0, 0, 13u, 1, 2}, 1));              /* sample 13 */
    CHECK(!tc_fits(tc_entry{TC_VAR_COUNT, 0, 0, 1, 2}, 1));     /* var 1407 */
    CHECK(!tc_fits(tc_entry{0, 1, 0, 1, 2}, 1));                /* a cycle the table does not have */
}

/* three table cycles 0xA, 0xB, 0xC; the store holds 0xA, 0xB (and 0xC once loaded), not in the table's order */
static const uint32_t k_cyc[3] = {0xA, 0xB, 0xC};
static const tc_entry k_ent[6] = {
    {0, 0, 0x00, 0x100, 0x200},   {1406, 0, 0x1c, 0x101, 0x201}, {5, 1, 0x05, 0x102, 0x202},
    {7, 2, 0x10, 0x103, 0x203},   {8, 2, 0x11, 0x104, 0x204},    {9, 1, 0x0c, 0x105, 0x205},
};
static const tc_var k_var[1] = {{0, 0}};
static const tc_table k_tab = {"test", k_ent, 6, k_cyc, 3, k_var, 0};

static void fill(fake_store &f, const uint32_t *order, uint32_t n, bool mod)
{
    for (uint32_t i = 0; i < n; i++)
        f.hash(i, order[i]);
    for (const tc_entry &e : k_ent)
        for (uint32_t i = 0; i < n; i++)
            if (order[i] == k_cyc[e.cyc])
                f.put(i, e, mod ? e.mod_half : e.game_half);
}

static void test_look(void)
{
    fake_store f(TC_MAX_CYCLES);
    const uint32_t order[3] = {0xB, 0xA, 0xC};
    fill(f, order, 3, false);
    tc_seen s;
    /* 0xC not loaded yet (count 2) */
    tc_look(f.store(), 2, k_tab, &s);
    CHECK(s.cycles == 2);
    CHECK(s.at[0] == 1 && s.at[1] == 0 && s.at[2] == -1);
    CHECK(s.games == 4 && s.mods == 0 && s.other == 0 && s.missing == 2 && s.miss[2] == 2);
    CHECK(tc_verdict(s) == TC_V_GAME);
    CHECK(s.first_other == -1 && s.dup == 0);
    /* loaded */
    tc_look(f.store(), 3, k_tab, &s);
    CHECK(s.games == 6 && s.missing == 0 && tc_verdict(s) == TC_V_GAME);
    /* one holds the mod's: MIXED; all: MOD */
    f.put(0, k_ent[2], k_ent[2].mod_half);
    tc_look(f.store(), 3, k_tab, &s);
    CHECK(s.games == 5 && s.mods == 1 && tc_verdict(s) == TC_V_MIXED);
    fill(f, order, 3, true);
    tc_look(f.store(), 3, k_tab, &s);
    CHECK(s.mods == 6 && tc_verdict(s) == TC_V_MOD);
    /* one holds neither: NEITHER, the first one named; the look itself writes nothing */
    f.put(1, k_ent[1], 0x7777);
    const std::vector<uint8_t> before = f.mem;
    tc_look(f.store(), 3, k_tab, &s);
    CHECK(s.other == 1 && s.first_other == 1 && s.first_other_val == 0x7777 && tc_verdict(s) == TC_V_NEITHER);
    CHECK(f.mem == before);
    /* nothing loaded */
    tc_look(f.store(), 0, k_tab, &s);
    CHECK(s.cycles == 0 && tc_present(s) == 0 && s.missing == 6 && tc_verdict(s) == TC_V_NONE);
    /* a count over 64 is capped */
    tc_look(f.store(), 1000, k_tab, &s);
    CHECK(s.cycles == TC_MAX_CYCLES);
    /* a cycle the store has twice: the first is taken, counted */
    fake_store g(TC_MAX_CYCLES);
    const uint32_t twice[4] = {0xA, 0xB, 0xA, 0xC};
    fill(g, twice, 4, false);
    g.put(2, k_ent[0], 0x5555); /* the second 0xA: not read */
    tc_look(g.store(), 4, k_tab, &s);
    CHECK(s.dup == 1 && s.at[0] == 0 && s.games == 6 && s.other == 0);
    /* same / not same */
    tc_seen a, b;
    tc_look(g.store(), 4, k_tab, &a);
    tc_look(g.store(), 4, k_tab, &b);
    CHECK(tc_same(a, b));
    tc_look(g.store(), 3, k_tab, &b);
    CHECK(!tc_same(a, b));
}

/* step 2: the write */
static void test_set(void)
{
    fake_store f(TC_MAX_CYCLES);
    const uint32_t order[3] = {0xB, 0xA, 0xC};
    fill(f, order, 3, false);
    tc_seen s;
    /* 0xC not loaded (count 2): its two entries are skipped and left as they are */
    CHECK(tc_set(f.store(), 2, k_tab, true, &s) == 4);
    CHECK(s.games == 4 && s.mods == 0 && s.missing == 2); /* what the look before the stores saw */
    CHECK(f.get(1, k_ent[0]) == k_ent[0].mod_half && f.get(0, k_ent[2]) == k_ent[2].mod_half);
    CHECK(f.get(2, k_ent[3]) == k_ent[3].game_half && f.get(2, k_ent[4]) == k_ent[4].game_half);
    tc_look(f.store(), 2, k_tab, &s);
    CHECK(tc_verdict(s) == TC_V_MOD);
    CHECK(tc_set(f.store(), 2, k_tab, true, &s) == 0); /* already there: nothing written */
    /* 0xC loaded since: MIXED, the next write takes it too */
    tc_look(f.store(), 3, k_tab, &s);
    CHECK(tc_verdict(s) == TC_V_MIXED && s.mods == 4 && s.games == 2);
    CHECK(tc_set(f.store(), 3, k_tab, true, &s) == 2);
    tc_look(f.store(), 3, k_tab, &s);
    CHECK(tc_verdict(s) == TC_V_MOD && s.mods == 6);
    /* back to the game's */
    CHECK(tc_set(f.store(), 3, k_tab, false, &s) == 6);
    tc_look(f.store(), 3, k_tab, &s);
    CHECK(tc_verdict(s) == TC_V_GAME);
    /* only the named u16s change: everything else in the store is as before */
    {
        fake_store g(TC_MAX_CYCLES);
        fill(g, order, 3, false);
        for (size_t i = 0; i < g.mem.size(); i++)
            if (!g.mem[i])
                g.mem[i] = (uint8_t)(i * 31u + 7u); /* noise where the table names nothing */
        fill(g, order, 3, false);
        std::vector<uint8_t> before = g.mem;
        CHECK(tc_set(g.store(), 3, k_tab, true, &s) == 6);
        size_t changed = 0;
        for (size_t i = 0; i < g.mem.size(); i++)
            changed += g.mem[i] != before[i];
        CHECK(changed <= 12); /* 6 u16s at most */
        CHECK(tc_set(g.store(), 3, k_tab, false, &s) == 6);
        CHECK(g.mem == before);
    }
    /* one holds neither: nothing at all is written, either way */
    fill(f, order, 3, false);
    f.put(0, k_ent[5], 0x7777);
    const std::vector<uint8_t> before = f.mem;
    CHECK(tc_set(f.store(), 3, k_tab, true, &s) == -1 && s.other == 1);
    CHECK(tc_set(f.store(), 3, k_tab, false, &s) == -1);
    CHECK(f.mem == before);
    /* nothing loaded: nothing written */
    CHECK(tc_set(f.store(), 0, k_tab, true, &s) == -1);
    CHECK(f.mem == before);
}

static void test_decide(void)
{
    /* never on NOTHING LOADED or NEITHER */
    for (int w = 0; w < 2; w++)
        for (int wr = TC_W_NONE; wr <= TC_W_GAME; wr++)
        {
            CHECK(tc_decide(w, wr, TC_V_NONE) == TC_DO_NOTHING);
            CHECK(tc_decide(w, wr, TC_V_NEITHER) == TC_DO_NOTHING);
        }
    /* the row at NH9iG: the mod's unless all of it is there */
    for (int wr = TC_W_NONE; wr <= TC_W_GAME; wr++)
    {
        CHECK(tc_decide(true, wr, TC_V_GAME) == TC_DO_MOD);
        CHECK(tc_decide(true, wr, TC_V_MIXED) == TC_DO_MOD);
        CHECK(tc_decide(true, wr, TC_V_MOD) == TC_DO_NOTHING);
    }
    /* the row at GAME, nothing of ours written this launch: the stock store is left alone, whatever it holds */
    CHECK(tc_decide(false, TC_W_NONE, TC_V_GAME) == TC_DO_NOTHING);
    CHECK(tc_decide(false, TC_W_NONE, TC_V_MIXED) == TC_DO_NOTHING);
    CHECK(tc_decide(false, TC_W_NONE, TC_V_MOD) == TC_DO_NOTHING);
    /* ... after a write of ours: the game's back */
    for (int wr = TC_W_MOD; wr <= TC_W_GAME; wr++)
    {
        CHECK(tc_decide(false, wr, TC_V_MOD) == TC_DO_GAME);
        CHECK(tc_decide(false, wr, TC_V_MIXED) == TC_DO_GAME);
        CHECK(tc_decide(false, wr, TC_V_GAME) == TC_DO_NOTHING);
    }
    /* the row's state */
    for (int v = 0; v < TC_V_COUNT; v++)
        CHECK(tc_row_state(false, v, true) == TC_RS_OFF && tc_row_state(false, v, false) == TC_RS_OFF);
    CHECK(tc_row_state(true, TC_V_GAME, false) == TC_RS_WAIT);
    CHECK(tc_row_state(true, TC_V_NONE, true) == TC_RS_WAIT);
    CHECK(tc_row_state(true, TC_V_NEITHER, true) == TC_RS_BLOCKED);
    CHECK(tc_row_state(true, TC_V_GAME, true) == TC_RS_GAME);
    CHECK(tc_row_state(true, TC_V_MIXED, true) == TC_RS_GAME);
    CHECK(tc_row_state(true, TC_V_MOD, true) == TC_RS_MOD);
    /* WMENU3: a Look's hold shows HELD; OFF and BLOCKED keep their own */
    for (int rs = 0; rs < TC_RS_COUNT; rs++)
    {
        CHECK(tc_row_shown_state(rs, false) == rs);
        CHECK(tc_row_shown_state(rs, true) == (rs == TC_RS_OFF || rs == TC_RS_BLOCKED ? rs : TC_RS_HELD));
    }
    /* ... and the hold asks for the game's: back after a write of ours, nothing on a stock game */
    CHECK(tc_decide(false, TC_W_MOD, TC_V_MOD) == TC_DO_GAME);
    CHECK(tc_decide(false, TC_W_NONE, TC_V_MOD) == TC_DO_NOTHING);
    CHECK(tc_decide(false, TC_W_NONE, TC_V_GAME) == TC_DO_NOTHING);
}

/* the crash guard: what a launch does with it, and whether a write holds it */
static void test_guard(void)
{
    /* no guard at launch: the switch as it is */
    tc_start_out o = tc_guard_start(false, false);
    CHECK(!o.want && !o.clear_sw && o.why == nullptr);
    o = tc_guard_start(false, true);
    CHECK(o.want && !o.clear_sw && o.why == nullptr);
    /* the guard there: never NH9iG at launch; the switch goes when it is there; always a reason to log */
    o = tc_guard_start(true, true);
    CHECK(!o.want && o.clear_sw && o.why != nullptr);
    o = tc_guard_start(true, false);
    CHECK(!o.want && !o.clear_sw && o.why != nullptr);
    /* after a write: something written holds it (a new window), whether or not it was there */
    CHECK(tc_guard_after(false, 1) == TC_G_HOLD);
    CHECK(tc_guard_after(true, 17720) == TC_G_HOLD);
    /* nothing written: an earlier window goes on; with none, it goes now */
    CHECK(tc_guard_after(true, 0) == TC_G_KEEP);
    CHECK(tc_guard_after(true, -1) == TC_G_KEEP);
    CHECK(tc_guard_after(false, 0) == TC_G_DROP);
    CHECK(tc_guard_after(false, -1) == TC_G_DROP);
}

/* a variable's number in the running build: in order, inside the table, never one the build added */
static void test_var_numbers(void)
{
    uint32_t prev = 0;
    for (uint32_t i = 0; i < TC_VAR_COUNT; i++)
    {
        const uint32_t n = tc_var_now(i);
        CHECK(n < tc_lay_now()->vars && (i == 0 || n > prev));
        if (g_gb == GB_0102)
            CHECK(n == i);
        prev = n;
    }
    CHECK(prev == tc_lay_now()->vars - 1u); /* the last is the last */
#if GB_HAVE_TC_0103
    if (g_gb == GB_0103)
    {
        uint32_t skipped = 0, want = 0;
        for (uint32_t i = 0; i < TC_VAR_COUNT; i++)
            for (want = i ? tc_var_now(i - 1) + 1u : 0u; want < tc_var_now(i); want++, skipped++)
                CHECK(GB_0103_TC_ADDED[skipped] == want);
        CHECK(skipped == sizeof(GB_0103_TC_ADDED) / sizeof(GB_0103_TC_ADDED[0]) && TC_VAR_COUNT + skipped == GB_0103_TC_VARS);
        CHECK(2u * GB_0103_TC_VARS <= GB_0103_TC_SAMPLE);
    }
#endif
}

static void test_vars(void)
{
    std::vector<uint8_t> vt((size_t)tc_lay_now()->vars * TC_VAR_ROW, 0);
    for (uint32_t i = 0; i < TC_VAR_COUNT; i++)
    {
        const uint32_t h = 0x1000u + i * 7u, at = tc_var_now(i);
        memcpy(&vt[(size_t)at * TC_VAR_ROW], &at, 4);
        memcpy(&vt[(size_t)at * TC_VAR_ROW + 4], &h, 4);
    }
    const tc_var vars[3] = {{0, 0x1000u}, {700, 0x1000u + 4900u}, {1406, 0x1000u + 1406u * 7u}};
    tc_table t = {"v", nullptr, 0, nullptr, 0, vars, 3};
    uint32_t bad = 99;
    CHECK(tc_vars_agree(vt.data(), t, &bad));
    const uint32_t wrong = 0xdead;
    memcpy(&vt[(size_t)tc_var_now(700) * TC_VAR_ROW + 4], &wrong, 4);
    CHECK(!tc_vars_agree(vt.data(), t, &bad) && bad == 1);
    const tc_var out[1] = {{TC_VAR_COUNT, 0}};
    t.vars = out, t.nvars = 1;
    CHECK(!tc_vars_agree(vt.data(), t, &bad) && bad == 0);
}

#if defined(TC_GEN)
/* the synthetic table run_tc_switch_test.sh wrote: cycles 0x11 0x22 0x33 (first seen order), 7 entries */
static void test_generated(void)
{
    CHECK(TC_TAB_PRESENT == 1);
    CHECK(strcmp(k_tc_table.label, "synthetic") == 0);
    CHECK(k_tc_table.n == 7 && k_tc_table.ncyc == 3 && k_tc_table.nvars == 3);
    CHECK(k_tc_cycles[0] == 0x22u && k_tc_cycles[1] == 0x11u && k_tc_cycles[2] == 0x33u);
    CHECK(k_tc_vars[0].index == 3 && k_tc_vars[0].hash == 0xAAAA0003u && k_tc_vars[2].index == 1406);
    const tc_entry &e = k_tc_entries[6];
    CHECK(e.var == 1406 && e.cyc == 2 && tc_region(e) == 1 && tc_sample(e) == 12 && e.mod_half == 0x3c00 &&
          e.game_half == 0x3800);
    for (uint32_t k = 0; k < k_tc_table.n; k++)
        CHECK(tc_fits(k_tc_entries[k], k_tc_table.ncyc));
    /* a store with the three cycles, game halves: GAME */
    fake_store f(TC_MAX_CYCLES);
    for (uint32_t i = 0; i < 3; i++)
        f.hash(i, k_tc_cycles[2 - i]);
    for (uint32_t k = 0; k < k_tc_table.n; k++)
        f.put(2u - k_tc_entries[k].cyc, k_tc_entries[k], k_tc_entries[k].game_half);
    tc_seen s;
    tc_look(f.store(), 3, k_tc_table, &s);
    CHECK(s.games == 7 && tc_verdict(s) == TC_V_GAME);
}
#elif defined(TC_EMPTY)
static void test_generated(void)
{
    CHECK(TC_TAB_PRESENT == 0);
    CHECK(k_tc_table.n == 0 && k_tc_table.ncyc == 0 && k_tc_table.nvars == 0);
    fake_store f(1);
    tc_seen s;
    tc_look(f.store(), 1, k_tc_table, &s);
    CHECK(tc_verdict(s) == TC_V_NONE);
}
#endif

int main(void)
{
    for (g_gb = 0; g_gb < 1 + GB_HAVE_TC_0103; g_gb++) /* every build whose shape is known: all of it on each */
    {
        test_hash_and_shape();
        test_look();
        test_set();
        test_decide();
        test_guard();
        test_var_numbers();
        test_vars();
#if defined(TC_GEN) || defined(TC_EMPTY)
        test_generated();
#endif
    }
    printf("game builds tested: %d; ", g_gb);
    printf("tc_switch_test: %d checks, %d failed\n", g_checks, g_fail);
    return g_fail ? 1 : 0;
}
