/* f4o_pick_test.cpp - host test of F4o, one generator at a time (2026-12-14, the owner: only one generator runs, to save
 * memory for other things): f5_pick.h's f5_tier_one (the launch layout for the Generator row's pick) and f4o_pick.h
 * (freeing the generator the row left, then building the new one).
 *   bash native/m3b3/fsr4/tests/run_f4o_test.sh
 * (1) FSR3 picked: f5_tier_one is f5_tier to the byte (x3 / x4 asks kept), 200 000 random kernels;
 * (2) MOTION picked: f5_tier with no x3 / x4 ask, and those asks reported as passed over;
 * (3) LSFG picked: F5_TIER_LSFG (FSR4's 1440p pairs + the x2 pool) exactly when that keeps the game's 80 MiB and the
 *     largest block holds each, else MOTION's tier; never x3 / x4;
 * (4) the all1 run (12-14: the kernel's 546 MiB, FSR4 286 / 168, pools x2 178 / x3 232): what each pick keeps;
 * (5) f5_holds_1440; (6) f4o_free_due and (7) f4o_build_wait, every case and the settle's edge;
 * (8) a model of the worker (a block each 33 ms, the GPU two blocks behind, f4_poll each 500 ms in the order f4o_row_poll,
 *     f4t_poll, f4s_poll): passing through FSR3 on the way to LSFG builds nothing, never two generators built at once,
 *     the one left is freed only once the GPU has run its last block, the measure keeps both.
 * F4W (THIET-KE-F4W-ONE-GEN.md 6.3), one generator a session: (9) f5_tier_w with all18's numbers and 200 000 random
 * kernels; (10) f4o_gate_need; (11) f4o_block; (12) the row's values <-> F5_ONE_*; (13) f4t_pick with the session's
 * generator in place of the row.
 * Issue 29: (14) f5_lsfg_guard, the character Guard's parts beside LSFG; (15) LSFG's x3 / x4 layouts. */
#include "../f4o_pick.h"
#include "../f4t_pick.h"
#include "../f5_pick.h"
#include <cstdio>
#include <cstdlib>

static int g_checks = 0, g_failed = 0;
#define CHECK(c, what)                                                                                                 \
    do                                                                                                                 \
    {                                                                                                                  \
        g_checks++;                                                                                                    \
        if (!(c))                                                                                                      \
        {                                                                                                              \
            g_failed++;                                                                                                \
            printf("FAILED line %d: %s\n", __LINE__, what);                                                            \
        }                                                                                                              \
    } while (0)

static uint64_t g_seed = 0x2545f4914f6cdd1dull;
static uint64_t rnd(void)
{
    g_seed ^= g_seed << 13;
    g_seed ^= g_seed >> 7;
    g_seed ^= g_seed << 17;
    return g_seed;
}
#define MIB(x) ((uint64_t)((x) * 1048576.0))

static void test_random(void)
{
    for (int i = 0; i < 200000; i++)
    {
        const uint64_t sum = rnd() % MIB(700), big = rnd() % 4u == 0u ? rnd() % (sum + 1u) : sum;
        const uint64_t all = rnd() % MIB(320), n1440 = rnd() % 5u == 0u ? 0u : rnd() % (all + 1u);
        const uint64_t p1 = rnd() % 6u == 0u ? 0u : rnd() % MIB(260), p2 = rnd() % MIB(300), p3 = rnd() % MIB(320);
        const bool x3 = rnd() & 1u, x4 = rnd() & 1u;
        uint64_t t0 = 0, t1 = 0;
        bool passed = true;
        /* (1) FSR3 */
        const int a = f5_tier(sum, big, all, n1440, p1, p2, p3, x3, x4, &t0);
        const int b = f5_tier_one(sum, big, all, n1440, p1, p2, p3, x3, x4, F5_ONE_FSR3, &passed, &t1);
        CHECK(a == b && t0 == t1 && !passed, "FSR3 picked: f5_tier to the byte, nothing passed over");
        /* (2) MOTION */
        const int c = f5_tier(sum, big, all, n1440, p1, p2, p3, false, false, &t0);
        const int d = f5_tier_one(sum, big, all, n1440, p1, p2, p3, x3, x4, F5_ONE_MOTION, &passed, &t1);
        CHECK(c == d && t0 == t1, "MOTION picked: f5_tier without the x3 / x4 asks");
        CHECK(passed == (x3 || x4), "MOTION picked: the asks reported as passed over");
        CHECK(d != F5_TIER_X3 && d != F5_TIER_X4 && d != F5_TIER_LSFG, "MOTION picked: never x3 / x4 / LSFG's layout");
        /* (3) LSFG */
        const int e = f5_tier_one(sum, big, all, n1440, p1, p2, p3, x3, x4, F5_ONE_LSFG, &passed, &t1);
        const int64_t keep = (int64_t)sum - (int64_t)n1440 - (int64_t)p1;
        const bool fits = p1 != 0u && n1440 != 0u && keep >= (int64_t)F5_HEADROOM && big >= n1440 && big >= p1;
        if (fits)
            CHECK(e == F5_TIER_LSFG && t1 == n1440, "LSFG picked, it fits: FSR4's 1440p pairs + the x2 pool");
        else
            CHECK(e == c && t1 == t0, "LSFG picked, short: MOTION's tier");
        CHECK(passed == (x3 || x4), "LSFG picked: the asks reported as passed over");
        CHECK(e != F5_TIER_X3 && e != F5_TIER_X4, "LSFG picked: never x3 / x4");
        if (e == F5_TIER_LSFG)
            CHECK((int64_t)sum - (int64_t)t1 - (int64_t)p1 >= (int64_t)F5_HEADROOM, "LSFG's layout keeps the game's 80");
    }
    printf("(1)-(3) 200000 random kernels: FSR3 = f5_tier, MOTION = f5_tier without x3 / x4, LSFG = its layout or MOTION's\n");
}

static void test_all1(void)
{
    /* the all1 log (12-14): kernel 546.0 in one block at module start; FSR4 with its 4K pairs 286.0, with its 1440p pairs
     * only 168.0; the x2 pool 178.0, the x3 pool 232.0 (store 96 + MOTION 130.1 + 4), the x4 pool 254.0 (option B) */
    const uint64_t K = MIB(546), ALL = MIB(286), N1440 = MIB(168), P1 = MIB(178), P2 = MIB(232), P3 = MIB(254);
    uint64_t take = 0;
    bool passed = false;
    /* as all1 ran: the Frame gen row at ON X3 (left there by an FSR3 session), MOTION live */
    const int was = f5_tier(K, K, ALL, N1440, P1, P2, P3, true, false, &take);
    CHECK(was == F5_TIER_X3 && take == N1440, "all1 as it ran: X3");
    const int64_t kept_was = (int64_t)K - (int64_t)take - (int64_t)P2;
    CHECK(kept_was == (int64_t)MIB(146), "all1 as it ran: the kernel keeps 146 after both pools");
    /* MOTION picked: x2 - BOTH (Output 4K with Frame gen), the game keeps 82 (80 wanted) */
    const int m = f5_tier_one(K, K, ALL, N1440, P1, P2, P3, true, false, F5_ONE_MOTION, &passed, &take);
    CHECK(m == F5_TIER_BOTH && take == ALL && passed, "all1, MOTION picked: BOTH, x3 passed over");
    CHECK((int64_t)K - (int64_t)take - (int64_t)P1 == (int64_t)MIB(82), "all1, MOTION picked: the game keeps 82");
    /* LSFG picked: FSR4's 1440p pairs + the x2 pool - the kernel keeps 200, 54 more than all1 */
    const int l = f5_tier_one(K, K, ALL, N1440, P1, P2, P3, true, false, F5_ONE_LSFG, &passed, &take);
    CHECK(l == F5_TIER_LSFG && take == N1440, "all1, LSFG picked: LSFG's layout");
    const int64_t kept_l = (int64_t)K - (int64_t)take - (int64_t)P1;
    CHECK(kept_l == (int64_t)MIB(200) && kept_l - kept_was == (int64_t)MIB(54), "all1, LSFG picked: 200 kept, +54");
    /* FSR3 picked with ON X3: as all1 (x3), ON X4: x4 */
    CHECK(f5_tier_one(K, K, ALL, N1440, P1, P2, P3, true, false, F5_ONE_FSR3, &passed, &take) == F5_TIER_X3 && !passed,
          "all1, FSR3 picked, ON X3: X3");
    CHECK(f5_tier_one(K, K, ALL, N1440, P1, P2, P3, false, true, F5_ONE_FSR3, &passed, &take) == F5_TIER_X4,
          "all1, FSR3 picked, ON X4: X4 (546 - 168 - 254 = 124 kept)");
    /* the F4z2 run (548, x2 not asked): LSFG keeps 202 */
    CHECK(f5_tier_one(MIB(548), MIB(548), ALL, N1440, P1, P2, P3, false, false, F5_ONE_LSFG, &passed, &take) ==
                  F5_TIER_LSFG &&
              !passed,
          "f4z2, LSFG picked: LSFG's layout");
    /* LSFG at the edge: one byte short of the game's 80 falls to MOTION's tier */
    const uint64_t edge = N1440 + P1 + F5_HEADROOM;
    CHECK(f5_tier_one(edge, edge, ALL, N1440, P1, P2, P3, false, false, F5_ONE_LSFG, &passed, &take) == F5_TIER_LSFG,
          "LSFG at the edge: fits");
    CHECK(f5_tier_one(edge - 1u, edge - 1u, ALL, N1440, P1, P2, P3, false, false, F5_ONE_LSFG, &passed, &take) ==
              f5_tier(edge - 1u, edge - 1u, ALL, N1440, P1, P2, P3, false, false, &take),
          "LSFG a byte short: MOTION's tier");
    /* no 1440p pair in the table, or the diet store refused / switched off: no LSFG layout */
    CHECK(f5_tier_one(K, K, ALL, 0, P1, P2, P3, false, false, F5_ONE_LSFG, &passed, &take) != F5_TIER_LSFG,
          "LSFG without a 1440p pair: not its layout");
    CHECK(f5_tier_one(K, K, ALL, N1440, 0, P2, P3, false, false, F5_ONE_LSFG, &passed, &take) == F5_TIER_F4N,
          "LSFG with the diet store off: F4n as always");
    printf("(4) all1: as it ran X3, 146 kept; MOTION BOTH 82 (Output 4K with Frame gen); LSFG 200 (+54); FSR3 X3 / X4\n");
}

static void test_holds(void)
{
    CHECK(!f5_holds_1440(F5_TIER_F4N) && !f5_holds_1440(F5_TIER_BOTH) && !f5_holds_1440(F5_TIER_BOTH_M8),
          "F4n / BOTH: Output not held");
    CHECK(f5_holds_1440(F5_TIER_X3) && f5_holds_1440(F5_TIER_X4) && f5_holds_1440(F5_TIER_LSFG),
          "X3 / X4 / LSFG: Output held at 1440P");
    printf("(5) f5_holds_1440\n");
}

static void test_free_due(void)
{
    for (int m = 0; m < 32; m++)
    {
        const bool built = m & 1, wanted = m & 2, measuring = m & 4, gpu = m & 8, settled = m & 16;
        const uint64_t ms = settled ? F4O_SETTLE_MS : F4O_SETTLE_MS - 1u;
        CHECK(f4o_free_due(built, wanted, measuring, ms, gpu) == (built && !wanted && !measuring && gpu && settled),
              "f4o_free_due: built, left, no measure, settled, the GPU past it");
    }
    CHECK(f4o_free_due(true, false, false, ~0ull, true), "as at launch (never changed): settled");
    CHECK(!f4o_free_due(true, false, false, 0, true), "just left: not yet");
    printf("(6) f4o_free_due: 32 cases + the settle's edge\n");
}

static void test_build_wait(void)
{
    for (int m = 0; m < 16; m++)
    {
        const bool other = m & 1, measuring = m & 2, launch = m & 4, settled = m & 8;
        const uint64_t ms = settled ? F4O_SETTLE_MS : F4O_SETTLE_MS - 1u;
        const int w = f4o_build_wait(other, measuring, launch, ms);
        const int want = measuring                ? F4O_W_NONE
                         : !launch && !settled    ? F4O_W_SETTLE
                         : other                  ? F4O_W_OTHER
                                                  : F4O_W_NONE;
        CHECK(w == want, "f4o_build_wait: measure, settle, the other generator");
    }
    CHECK(f4o_wait_name(F4O_W_OTHER)[0] != '-' && f4o_wait_name(F4O_W_SETTLE)[0] != '-' &&
              f4o_wait_name(F4O_W_NONE)[0] == '-',
          "the wait's names");
    printf("(7) f4o_build_wait: 16 cases\n");
}

/* (8) the worker: generator 0 FSR3, 1 LSFG; rows: 0 MOTION, 1 FSR3, 2 LSFG */
struct model
{
    int row = 0, row_seen = -1;
    uint64_t now_ms = 0, row_t = 0; /* row_t: ms of the last change + 1 (0: as at launch) */
    bool built[2] = {false, false};
    int builds[2] = {0, 0}, frees[2] = {0, 0};
    uint64_t used[2] = {~0ull, ~0ull};
    uint64_t seq = 100, gpu = 98; /* the chain marker: the GPU two blocks behind */
    bool measuring = false, both_seen = false, freed_early = false;
    uint64_t settled(void) const
    {
        return row_t == 0 ? ~0ull : now_ms - (row_t - 1u);
    }
    bool gpu_done(int i) const
    {
        return used[i] == ~0ull || gpu >= used[i];
    }
    void block(void)
    {
        seq++;
        gpu = seq - 2u;
        const int g = row == 1 && built[0] ? 0 : row == 2 && built[1] ? 1 : -1;
        if (g >= 0)
            used[g] = seq;
        if (measuring)
        {
            if (built[0])
                used[0] = seq;
            if (built[1])
                used[1] = seq;
        }
    }
    void poll_one(int i)
    {
        const bool want = row == i + 1;
        if (built[i] && f4o_free_due(true, want, measuring, settled(), gpu_done(i)))
        {
            if (!gpu_done(i))
                freed_early = true;
            built[i] = false;
            frees[i]++;
            used[i] = ~0ull;
        }
        if (!built[i] && (want || measuring) && f4o_build_wait(built[1 - i], measuring, false, settled()) == F4O_W_NONE)
        {
            built[i] = true;
            builds[i]++;
            used[i] = ~0ull;
        }
    }
    void poll(void)
    {
        if (row_seen >= 0 && row != row_seen)
            row_t = now_ms + 1u;
        row_seen = row;
        poll_one(1); /* f4t_poll */
        poll_one(0); /* f4s_poll */
        if (built[0] && built[1] && !measuring)
            both_seen = true;
    }
    void run(uint64_t ms)
    {
        for (uint64_t t = 0; t < ms; t++)
        {
            now_ms++;
            if (now_ms % 33u == 0u)
                block();
            if (now_ms % 500u == 0u)
                poll();
        }
    }
};
static void test_model(void)
{
    model M;
    M.run(3000);
    CHECK(!M.built[0] && !M.built[1], "MOTION at launch: nothing else built");
    /* the row stepped MOTION -> FSR3 -> LSFG, 300 ms apart: FSR3 passed through, never built */
    M.row = 1;
    M.run(300);
    M.row = 2;
    M.run(1900);
    CHECK(M.builds[0] == 0 && !M.built[1], "passing through FSR3: nothing built, LSFG not before the settle");
    M.run(1500);
    CHECK(M.built[1] && M.builds[1] == 1 && M.builds[0] == 0, "LSFG built after the settle, FSR3 never");
    /* LSFG -> FSR3: LSFG freed after the settle and its last block, then FSR3 */
    M.row = 1;
    M.run(1000);
    CHECK(M.built[1] && !M.built[0], "1 s after: LSFG still built, FSR3 not yet");
    M.run(3000);
    CHECK(!M.built[1] && M.built[0] && M.frees[1] == 1 && M.builds[0] == 1, "LSFG freed, then FSR3 built");
    /* FSR3 -> MOTION: freed, nothing built */
    M.row = 0;
    M.run(4000);
    CHECK(!M.built[0] && !M.built[1] && M.frees[0] == 1, "MOTION: FSR3 freed, nothing else built");
    /* MOTION -> LSFG -> MOTION before the settle: nothing */
    M.row = 2;
    M.run(1000);
    M.row = 0;
    M.run(4000);
    CHECK(M.builds[1] == 1, "LSFG picked for 1 s: not built");
    /* the measure: both built, nothing freed while it runs */
    M.measuring = true;
    M.run(3000);
    CHECK(M.built[0] && M.built[1], "the measure: both built");
    const int f0 = M.frees[0] + M.frees[1];
    M.run(5000);
    CHECK(M.frees[0] + M.frees[1] == f0, "the measure: nothing freed");
    M.measuring = false;
    M.run(3000);
    CHECK(!M.built[0] && !M.built[1], "the measure over, the row MOTION: both freed");
    CHECK(!M.both_seen, "never two generators built at once outside the measure");
    CHECK(!M.freed_early, "never freed before the GPU ran its last block");
    /* the GPU stalls: no free until it has run the last block */
    model G;
    G.row = 1;
    G.run(3000);
    CHECK(G.built[0], "FSR3 built");
    G.row = 0;
    const uint64_t last = G.used[0];
    G.run(1000);
    G.gpu = last - 1u; /* the GPU stops short of FSR3's last block */
    for (int k = 0; k < 10; k++)
    {
        G.now_ms += 500u;
        G.poll();
    }
    CHECK(G.built[0], "the GPU short of FSR3's last block: not freed");
    G.gpu = last;
    G.now_ms += 500u;
    G.poll();
    CHECK(!G.built[0], "the GPU past it: freed");
    printf("(8) the worker model: pass-through builds nothing, one at a time, frees after the GPU, the measure keeps both\n");
}

/* ---- F4W (THIET-KE-F4W-ONE-GEN.md 6.3): one frame generator a session ---- */
/* (9) f5_tier_w with all18's numbers (design 1.3: K0 546, FSR4 286 / 168, pools MOTION 178, FSR3 lean 134 / 174 / 214,
 *     LSFG 68 as estimated and 70 as f5_fg_pool_parts places the store + the tags), then 200 000 random kernels */
static void test_tier_w(void)
{
    const uint64_t K = MIB(546), ALL = MIB(286), N1440 = MIB(168);
    const f5_pools motion = {MIB(178), 0, 0, MIB(68)}, lean = {MIB(134), MIB(174), MIB(214), MIB(68)};
    uint64_t take = 0;
    bool passed = false;
    const auto kept = [&](uint64_t pool) { return (int64_t)K - (int64_t)take - (int64_t)pool; };
    CHECK(f5_tier_w(K, K, ALL, N1440, motion, f5_asks{true, false, false}, F5_ONE_MOTION, &passed, &take) == F5_TIER_BOTH &&
              take == ALL && passed && kept(MIB(178)) == (int64_t)MIB(82),
          "all18, MOTION x2: BOTH, 82 kept, x3 passed over");
    CHECK(f5_tier_w(K, K, ALL, N1440, lean, f5_asks{}, F5_ONE_FSR3, &passed, &take) == F5_TIER_BOTH && take == ALL &&
              !passed && kept(MIB(134)) == (int64_t)MIB(126),
          "all18, FSR3 x2 lean: BOTH, 126 kept");
    CHECK(f5_tier_w(K, K, ALL, N1440, lean, f5_asks{true, false, false}, F5_ONE_FSR3, &passed, &take) == F5_TIER_X3 &&
              take == N1440 && kept(MIB(174)) == (int64_t)MIB(204),
          "all18, FSR3 x3 lean at 1440P: X3, 204 kept");
    CHECK(f5_tier_w(K, K, ALL, N1440, lean, f5_asks{false, true, false}, F5_ONE_FSR3, &passed, &take) == F5_TIER_X4 &&
              take == N1440 && kept(MIB(214)) == (int64_t)MIB(164),
          "all18, FSR3 x4 lean at 1440P: X4, 164 kept");
    CHECK(f5_tier_w(K, K, ALL, N1440, lean, f5_asks{true, false, false}, F5_ONE_LSFG, &passed, &take) == F5_TIER_LSFG &&
              take == N1440 && !passed && kept(MIB(68)) == (int64_t)MIB(310),
          "all18, LSFG without the 4K ask, its x3 pool refused: LSFG at 1440P, 310 kept");
    CHECK(f5_tier_w(K, K, ALL, N1440, lean, f5_asks{false, false, true}, F5_ONE_LSFG, &passed, &take) == F5_TIER_LSFG_4K &&
              take == ALL && !passed && kept(MIB(68)) == (int64_t)MIB(192),
          "all18, LSFG with the 4K ask: LSFG_4K, 192 kept");
    const f5_pools placed = {MIB(178), 0, 0, MIB(70)};
    CHECK(f5_tier_w(K, K, ALL, N1440, placed, f5_asks{false, false, true}, F5_ONE_LSFG, &passed, &take) ==
                  F5_TIER_LSFG_4K &&
              kept(MIB(70)) == (int64_t)MIB(190),
          "all18, LSFG 4K with the store + tags placed (70): 190 kept");
    /* the 4K ask short, 1440P fits: LSFG at 1440P; neither fits: NONE, never MOTION's layout */
    CHECK(f5_tier_w(MIB(400), MIB(400), ALL, N1440, lean, f5_asks{false, false, true}, F5_ONE_LSFG, &passed, &take) ==
                  F5_TIER_LSFG &&
              take == N1440,
          "LSFG 4K short (46 kept), 1440P fits: LSFG");
    CHECK(f5_tier_w(MIB(300), MIB(300), ALL, N1440, lean, f5_asks{false, false, true}, F5_ONE_LSFG, &passed, &take) ==
                  F5_TIER_NONE &&
              take == ALL,
          "LSFG fits nowhere (64 kept at 1440P): NONE, FSR4 with all its pairs");
    CHECK(f5_tier_w(K, K, ALL, 0, lean, f5_asks{}, F5_ONE_LSFG, &passed, &take) == F5_TIER_NONE,
          "LSFG without a 1440p pair and without the 4K ask: NONE");
    CHECK(f5_tier_w(K, K, ALL, 0, lean, f5_asks{false, false, true}, F5_ONE_LSFG, &passed, &take) == F5_TIER_LSFG_4K,
          "LSFG without a 1440p pair, the 4K ask: LSFG_4K");
    CHECK(f5_tier_w(K, ALL - 1u, ALL, N1440, lean, f5_asks{false, false, true}, F5_ONE_LSFG, &passed, &take) ==
              F5_TIER_LSFG,
          "LSFG 4K: the largest block a byte under FSR4's 286 - LSFG at 1440P");
    {
        const uint64_t edge = ALL + MIB(68) + F5_HEADROOM;
        CHECK(f5_tier_w(edge, edge, ALL, N1440, lean, f5_asks{false, false, true}, F5_ONE_LSFG, &passed, &take) ==
                  F5_TIER_LSFG_4K,
              "LSFG 4K at the edge: fits");
        CHECK(f5_tier_w(edge - 1u, edge - 1u, ALL, N1440, lean, f5_asks{false, false, true}, F5_ONE_LSFG, &passed,
                        &take) == F5_TIER_LSFG,
              "LSFG 4K a byte short: 1440P");
    }
    CHECK(!f5_holds_1440(F5_TIER_LSFG_4K) && !f5_holds_1440(F5_TIER_NONE) && f5_holds_1440(F5_TIER_LSFG),
          "LSFG_4K and NONE: Output not held; LSFG: held");
    CHECK(f5_tier_pool(F5_TIER_LSFG_4K, lean) == MIB(68) && f5_tier_pool(F5_TIER_LSFG, lean) == MIB(68) &&
              f5_tier_pool(F5_TIER_X3, lean) == MIB(174) && f5_tier_pool(F5_TIER_X4, lean) == MIB(214) &&
              f5_tier_pool(F5_TIER_BOTH, lean) == MIB(134) && f5_tier_pool(F5_TIER_BOTH_M8, lean) == MIB(134) &&
              f5_tier_pool(F5_TIER_F4N, lean) == 0 && f5_tier_pool(F5_TIER_NONE, lean) == 0,
          "f5_tier_pool: each tier's pool");
    int n_4k = 0, n_none = 0;
    for (int i = 0; i < 200000; i++)
    {
        const uint64_t sum = rnd() % MIB(700), big = rnd() % 4u == 0u ? rnd() % (sum + 1u) : sum;
        const uint64_t all = rnd() % MIB(320), n1440 = rnd() % 5u == 0u ? 0u : rnd() % (all + 1u);
        f5_pools p = {};
        p.x2 = rnd() % 6u == 0u ? 0u : rnd() % MIB(260);
        p.x3 = rnd() % MIB(300);
        p.x4 = rnd() % MIB(320);
        p.lsfg = rnd() % 6u == 0u ? 0u : rnd() % MIB(120);
        /* issue 29: LSFG's x3 / x4 pools are test (15)'s - here not asked (0, as f4q_diet_decide leaves them without the
         * asks): the rule as it was before them */
        const f5_asks a = {(rnd() & 1u) != 0, (rnd() & 1u) != 0, (rnd() & 1u) != 0};
        uint64_t t0 = 0, t1 = 0;
        bool ps = true;
        /* MOTION: f5_tier without the asks, to the byte */
        const int m = f5_tier_w(sum, big, all, n1440, p, a, F5_ONE_MOTION, &ps, &t1);
        CHECK(m == f5_tier(sum, big, all, n1440, p.x2, p.x3, p.x4, false, false, &t0) && t0 == t1 && ps == (a.x3 || a.x4),
              "MOTION: f5_tier without the x3 / x4 asks, to the byte");
        /* FSR3: f5_tier with the asks, to the byte (its lean pools are the caller's) */
        const int f = f5_tier_w(sum, big, all, n1440, p, a, F5_ONE_FSR3, &ps, &t1);
        CHECK(f == f5_tier(sum, big, all, n1440, p.x2, p.x3, p.x4, a.x3, a.x4, &t0) && t0 == t1 && !ps,
              "FSR3: f5_tier with the asks, to the byte");
        /* LSFG: only its own tiers, the 4K one only when asked */
        const int l = f5_tier_w(sum, big, all, n1440, p, a, F5_ONE_LSFG, &ps, &t1);
        CHECK(l == F5_TIER_LSFG_4K || l == F5_TIER_LSFG || l == F5_TIER_NONE, "LSFG: never a MOTION / FSR3 tier");
        CHECK(l != F5_TIER_LSFG_4K || a.lsfg_4k, "LSFG_4K only when asked");
        CHECK((l == F5_TIER_LSFG_4K) == (a.lsfg_4k && f5_fits_all(sum, big, all, p.lsfg)), "LSFG_4K exactly when it fits");
        CHECK((l == F5_TIER_NONE) == (!(a.lsfg_4k && f5_fits_all(sum, big, all, p.lsfg)) &&
                                      !f5_fits_1440(sum, big, n1440, p.lsfg)),
              "NONE exactly when neither fits");
        CHECK(l != F5_TIER_LSFG || t1 == n1440, "LSFG: the 1440p pairs");
        CHECK(l == F5_TIER_LSFG ? t1 == n1440 : t1 == all, "LSFG_4K / NONE: all the pairs");
        n_4k += l == F5_TIER_LSFG_4K;
        n_none += l == F5_TIER_NONE;
        /* every tier with a pool keeps the game's 80 after FSR4's take and that pool, the largest block holding each */
        const int tiers[3] = {m, f, l};
        for (int k = 0; k < 3; k++)
        {
            uint64_t tk = 0;
            bool pk = false;
            const int g = k == 0 ? F5_ONE_MOTION : k == 1 ? F5_ONE_FSR3 : F5_ONE_LSFG;
            (void)f5_tier_w(sum, big, all, n1440, p, a, g, &pk, &tk);
            const uint64_t pool = f5_tier_pool(tiers[k], p);
            if (tiers[k] == F5_TIER_F4N || tiers[k] == F5_TIER_NONE)
                continue;
            CHECK(pool != 0 && (int64_t)sum - (int64_t)tk - (int64_t)pool >= (int64_t)F5_HEADROOM && big >= tk && big >= pool,
                  "a tier with a pool keeps 80 and the largest block holds each");
        }
    }
    CHECK(n_4k > 1000 && n_none > 1000, "the random kernels reach LSFG_4K and NONE");
    printf("(9) f5_tier_w: all18 MOTION 82, FSR3 x2 126 / x3 204 / x4 164 (lean), LSFG 310 / 4K 192 (store + tags placed: "
           "190); 200 000 random kernels (LSFG_4K %d, NONE %d)\n",
           n_4k, n_none);
}
/* (14) issue 29, f5_lsfg_guard: asked after f5_tier_w picked the layout. The dry line (342 kept at 1440P / 224 with the
 *      4K pairs, LSFG's pool 70, FSR4 168 / 286): both fit with the Guard's 134. Then the edges, and 200 000 random
 *      kernels: only on LSFG's own tiers, never under F5_GUARD_KEEP, never what the tier or its take depend on */
static void test_lsfg_guard(void)
{
    const uint64_t ALL = MIB(286), N1440 = MIB(168), POOL = MIB(70), PG = MIB(134);
    const uint64_t s1440 = N1440 + POOL + MIB(342), s4k = ALL + POOL + MIB(224);
    CHECK(F5_GUARD_KEEP == MIB(112), "80 for the game + 32 for LSFG's build");
    CHECK(f5_lsfg_guard(s1440, s1440, F5_TIER_LSFG, N1440, PG) && s1440 - N1440 - PG == MIB(278),
          "a base PS5 at 1440P: the Guard, 278 kept (342 without)");
    CHECK(f5_lsfg_guard(s4k, s4k, F5_TIER_LSFG_4K, ALL, PG) && s4k - ALL - PG == MIB(160),
          "a base PS5 with the 4K pairs: the Guard, 160 kept (224 without)");
    /* f4fg_build's second look: FSR4's block is made, take 0 */
    CHECK(f5_lsfg_guard(s4k - ALL, s4k - ALL, F5_TIER_LSFG, 0, PG), "the second look: the same answer without FSR4's take");
    const uint64_t edge = ALL + PG + F5_GUARD_KEEP;
    CHECK(f5_lsfg_guard(edge, edge, F5_TIER_LSFG_4K, ALL, PG), "at the edge: fits");
    CHECK(!f5_lsfg_guard(edge - 1u, edge - 1u, F5_TIER_LSFG_4K, ALL, PG), "a byte short: LSFG without it");
    CHECK(!f5_lsfg_guard(edge, ALL - 1u, F5_TIER_LSFG_4K, ALL, PG), "the largest block under FSR4's take: no");
    CHECK(!f5_lsfg_guard(MIB(500), PG - 1u, F5_TIER_LSFG, 0, PG), "the largest block under the pool: no");
    CHECK(!f5_lsfg_guard(edge, edge, F5_TIER_LSFG_4K, ALL, 0), "the pool refused, or its switch: no");
    CHECK(!f5_lsfg_guard(MIB(94), MIB(94), F5_TIER_LSFG, 0, PG), "94 MiB in all: no");
    int n_yes = 0, n_no = 0;
    for (int i = 0; i < 200000; i++)
    {
        const uint64_t sum = rnd() % MIB(700), big = rnd() % 4u == 0u ? rnd() % (sum + 1u) : sum;
        const uint64_t all = rnd() % MIB(320), n1440 = rnd() % 5u == 0u ? 0u : rnd() % (all + 1u);
        f5_pools p = {MIB(134), MIB(174), MIB(214), rnd() % 6u == 0u ? 0u : rnd() % MIB(120)};
        const f5_asks a = {(rnd() & 1u) != 0, (rnd() & 1u) != 0, (rnd() & 1u) != 0};
        const int one = (int)(rnd() % 3u) == 0 ? F5_ONE_FSR3 : (rnd() & 1u) ? F5_ONE_LSFG : F5_ONE_MOTION;
        if (rnd() & 1u) /* half of them with LSFG's x3 / x4 pools too */
        {
            p.lsfg3 = p.lsfg ? p.lsfg + MIB(32) : 0u;
            p.lsfg4 = p.lsfg ? p.lsfg + MIB(64) : 0u;
        }
        uint64_t take = 0;
        bool ps = false;
        const int t = f5_tier_w(sum, big, all, n1440, p, a, one, &ps, &take);
        const uint64_t own = f5_tier_pool(t, p), pg = own ? own + rnd() % MIB(80) : 0u;
        const bool g = f5_lsfg_guard(sum, big, t, take, pg);
        CHECK(!g || (one == F5_ONE_LSFG && f5_lsfg_tier(t)), "only an LSFG session has it");
        CHECK(!g || (int64_t)sum - (int64_t)take - (int64_t)pg >= (int64_t)F5_GUARD_KEEP, "never under the reserve");
        CHECK(!g || (big >= take && big >= pg), "the largest block holds each");
        /* its pool refused at launch (f4fg_build): LSFG's own still fits, that is what the tier says */
        CHECK(!g || (int64_t)sum - (int64_t)take - (int64_t)own >= (int64_t)F5_HEADROOM, "LSFG alone still fits");
        n_yes += g;
        n_no += !g && f5_lsfg_tier(t);
    }
    CHECK(n_yes > 1000 && n_no > 1000, "the random kernels reach both answers");
    printf("(14) f5_lsfg_guard (issue 29): a base PS5 keeps 278 / 160 with the Guard (342 / 224 without); 200 000 random "
           "kernels (with %d, without %d)\n",
           n_yes, n_no);
}
/* (15) issue 29, LSFG's x3 / x4 (f5_tier_w): the console's numbers (K0 546, FSR4 286 / 168; pools 70 / 102 / 134, with
 *      the Guard 134 / 166 / 198), each edge, the fall from x4 to x3 to x2, and 200 000 random kernels: without an ask
 *      the rule is the one before (copied below) to the byte, whatever the two pools; with one, x4 first, then x3 */
static int lsfg_x2_rule(uint64_t sum, uint64_t big, uint64_t all, uint64_t n1440, uint64_t pool, bool k4, uint64_t *take)
{
    const auto fits = [&](uint64_t need) {
        return pool != 0 && need != 0 && (int64_t)sum - (int64_t)need - (int64_t)pool >= (int64_t)MIB(80) && big >= need &&
               big >= pool;
    };
    *take = all;
    if (k4 && fits(all))
        return F5_TIER_LSFG_4K;
    if (fits(n1440))
    {
        *take = n1440;
        return F5_TIER_LSFG;
    }
    return F5_TIER_NONE;
}
static void test_lsfg_x34(void)
{
    const uint64_t K = MIB(546), ALL = MIB(286), N1440 = MIB(168);
    const f5_pools p = {MIB(178), 0, 0, MIB(70), MIB(102), MIB(134)};
    const f5_asks none = {false, false, true}, x3 = {true, false, true}, x4 = {false, true, true};
    uint64_t take = 0;
    bool passed = true;
    const auto kept = [&](uint64_t pool) { return (int64_t)K - (int64_t)take - (int64_t)pool; };
    CHECK(f5_tier_w(K, K, ALL, N1440, p, none, F5_ONE_LSFG, &passed, &take) == F5_TIER_LSFG_4K && take == ALL && !passed &&
              kept(MIB(70)) == (int64_t)MIB(190),
          "no ask: x2 with the 4K pairs, 190 kept, as before");
    CHECK(f5_tier_w(K, K, ALL, N1440, p, x3, F5_ONE_LSFG, &passed, &take) == F5_TIER_LSFG_X3 && take == N1440 && !passed &&
              kept(MIB(102)) == (int64_t)MIB(276) && f5_lsfg_guard(K, K, F5_TIER_LSFG_X3, take, MIB(166)) &&
              kept(MIB(166)) == (int64_t)MIB(212),
          "ON X3: LSFG x3 with the 1440p pairs only, 276 kept, 212 with the Guard");
    CHECK(f5_tier_w(K, K, ALL, N1440, p, x4, F5_ONE_LSFG, &passed, &take) == F5_TIER_LSFG_X4 && take == N1440 && !passed &&
              kept(MIB(134)) == (int64_t)MIB(244) && f5_lsfg_guard(K, K, F5_TIER_LSFG_X4, take, MIB(198)) &&
              kept(MIB(198)) == (int64_t)MIB(180),
          "ON X4: LSFG x4 with the 1440p pairs only, 244 kept, 180 with the Guard");
    /* the edges: x4 a byte short is x3, x3 a byte short is x2, there a byte short is none */
    const uint64_t e4 = N1440 + MIB(134) + F5_HEADROOM, e3 = N1440 + MIB(102) + F5_HEADROOM, e2 = N1440 + MIB(70) + F5_HEADROOM;
    CHECK(f5_tier_w(e4, e4, ALL, N1440, p, x4, F5_ONE_LSFG, &passed, &take) == F5_TIER_LSFG_X4, "x4 at its edge");
    CHECK(f5_tier_w(e4 - 1u, e4 - 1u, ALL, N1440, p, x4, F5_ONE_LSFG, &passed, &take) == F5_TIER_LSFG_X3 && take == N1440,
          "x4 a byte short: x3");
    CHECK(f5_tier_w(e3 - 1u, e3 - 1u, ALL, N1440, p, x4, F5_ONE_LSFG, &passed, &take) == F5_TIER_LSFG && take == N1440,
          "x3 a byte short: x2 with the 1440p pairs");
    CHECK(f5_tier_w(e2 - 1u, e2 - 1u, ALL, N1440, p, x4, F5_ONE_LSFG, &passed, &take) == F5_TIER_NONE && take == ALL,
          "x2 a byte short: none, FSR4 with all its pairs");
    const f5_pools r4 = {MIB(178), 0, 0, MIB(70), MIB(102), 0}, r34 = {MIB(178), 0, 0, MIB(70), 0, 0};
    CHECK(f5_tier_w(K, K, ALL, N1440, r4, x4, F5_ONE_LSFG, &passed, &take) == F5_TIER_LSFG_X3, "x4's pool refused: x3");
    CHECK(f5_tier_w(K, K, ALL, N1440, r34, x4, F5_ONE_LSFG, &passed, &take) == F5_TIER_LSFG_4K, "both refused: x2 as before");
    CHECK(f5_tier_w(K, K, ALL, 0, p, x4, F5_ONE_LSFG, &passed, &take) == F5_TIER_LSFG_4K,
          "no 1440p pair in the table: x2 with the 4K pairs");
    /* the other generators never take LSFG's pools; MOTION still passes the asks over */
    CHECK(f5_tier_w(K, K, ALL, N1440, p, x4, F5_ONE_MOTION, &passed, &take) == F5_TIER_BOTH && passed, "MOTION: as before");
    CHECK(f5_tier_w(K, K, ALL, N1440, p, x4, F5_ONE_FSR3, &passed, &take) == F5_TIER_BOTH && !passed,
          "FSR3 with its own x3 / x4 pools refused: x2, never LSFG's");
    CHECK(f5_holds_1440(F5_TIER_LSFG_X3) && f5_holds_1440(F5_TIER_LSFG_X4), "LSFG's x3 / x4 hold Output at 1440P");
    CHECK(f5_tier_pool(F5_TIER_LSFG_X3, p) == MIB(102) && f5_tier_pool(F5_TIER_LSFG_X4, p) == MIB(134), "their pools");
    static const uint32_t OUTS[10] = {0, 1, 1, 2, 3, 1, 1, 0, 2, 3};
    for (int t = F5_TIER_F4N; t <= F5_TIER_LSFG_X4; t++)
    {
        CHECK(f5_tier_outs(t) == OUTS[t], "f5_tier_outs: each tier's outputs");
        CHECK(f5_lsfg_tier(t) == (t == F5_TIER_LSFG || t == F5_TIER_LSFG_4K || t >= F5_TIER_LSFG_X3), "f5_lsfg_tier");
    }
    int n3 = 0, n4 = 0, n2 = 0;
    for (int i = 0; i < 200000; i++)
    {
        const uint64_t sum = rnd() % MIB(700), big = rnd() % 4u == 0u ? rnd() % (sum + 1u) : sum;
        const uint64_t all = rnd() % MIB(320), n1440 = rnd() % 5u == 0u ? 0u : rnd() % (all + 1u);
        f5_pools q = {MIB(134), MIB(174), MIB(214), 0, 0, 0};
        q.lsfg = rnd() % 6u == 0u ? 0u : rnd() % MIB(120);
        q.lsfg3 = rnd() % 6u == 0u ? 0u : q.lsfg + rnd() % MIB(40);
        q.lsfg4 = rnd() % 6u == 0u ? 0u : q.lsfg3 + rnd() % MIB(40);
        const f5_asks a = {(rnd() & 1u) != 0, (rnd() & 1u) != 0, (rnd() & 1u) != 0};
        uint64_t t0 = 0, t1 = 0;
        bool ps = true;
        const int old = lsfg_x2_rule(sum, big, all, n1440, q.lsfg, a.lsfg_4k, &t0);
        const int t = f5_tier_w(sum, big, all, n1440, q, a, F5_ONE_LSFG, &ps, &t1);
        CHECK(!ps, "LSFG never passes the asks over");
        const bool f3 = f5_fits_1440(sum, big, n1440, q.lsfg3), f4 = f5_fits_1440(sum, big, n1440, q.lsfg4);
        CHECK((t == F5_TIER_LSFG_X4) == (a.x4 && f4), "x4 exactly when asked and it fits");
        CHECK((t == F5_TIER_LSFG_X3) == ((a.x3 || a.x4) && f3 && !(a.x4 && f4)), "x3 exactly when asked, x4 not taken, it fits");
        if (t != F5_TIER_LSFG_X3 && t != F5_TIER_LSFG_X4)
            CHECK(t == old && t0 == t1, "without x3 / x4 (not asked, or short): the x2 rule as before, to the byte");
        else
            CHECK(t1 == n1440 && (int64_t)sum - (int64_t)t1 - (int64_t)f5_tier_pool(t, q) >= (int64_t)F5_HEADROOM &&
                      big >= t1 && big >= f5_tier_pool(t, q),
                  "x3 / x4: the 1440p pairs only, 80 kept, the largest block holds each");
        n4 += t == F5_TIER_LSFG_X4;
        n3 += t == F5_TIER_LSFG_X3;
        n2 += t == F5_TIER_LSFG || t == F5_TIER_LSFG_4K;
    }
    CHECK(n4 > 1000 && n3 > 1000 && n2 > 1000, "the random kernels reach x4, x3 and x2");
    printf("(15) LSFG x3 / x4 (issue 29): of 546 with FSR4's 1440p pairs 276 / 244 kept, with the Guard 212 / 180; 200 000 "
           "random kernels (x4 %d, x3 %d, x2 %d)\n",
           n4, n3, n2);
}
/* (10) f4o_gate_need (hotfix 3): the compiler stack has its block: 8; it has none (E64 pending): 72. The console's
 * numbers: 53.5 MiB free with the block kept opens; 9.8 after E64 has landed opens (it waited for ever at 64); 77.5 with
 * E64 pending opens and keeps 13.5, 70 with E64 pending waits */
static void test_gate_need(void)
{
    CHECK(f4o_gate_need(true) == MIB(8), "the stack's block is there: 8");
    CHECK(f4o_gate_need(false) == MIB(72), "no block for the next compile's stack: 64 + 8");
    CHECK(F4O_GATE_E64 == MIB(64) && F4O_GATE_RESET == MIB(8), "the gate's two parts");
    const uint64_t k_kept = MIB(77) + MIB(1) / 2 - MIB(24), k_landed = MIB(9) + MIB(8) / 10;
    CHECK(k_kept >= f4o_gate_need(true), "hotfix 3's own chunk taken, the block kept: 53.5 opens");
    CHECK(k_landed >= f4o_gate_need(true), "E64 landed, the stack has a block again: 9.8 opens");
    CHECK(MIB(77) + MIB(1) / 2 >= f4o_gate_need(false), "E64 pending: 77.5 opens (13.5 left after it)");
    CHECK(MIB(70) < f4o_gate_need(false), "E64 pending: 70 waits");
    CHECK(MIB(7) < f4o_gate_need(true), "under the reset's 8: waits");
    printf("(10) f4o_gate_need\n");
}
/* (11) f4o_block: every row of design 3's table, and all 16 inputs */
static void test_block(void)
{
    CHECK(f4o_block(false, false, false, false) == F4O_B_COPY_ONLY, "not built yet / failed / LEAK: real frame only");
    CHECK(f4o_block(true, true, true, false) == F4O_B_WHOLE, "a reset / Focus / capture hold: whole");
    CHECK(f4o_block(false, false, true, false) == F4O_B_WHOLE, "a hold, not built: whole");
    CHECK(f4o_block(true, true, false, true) == F4O_B_COPY_ONLY, "g_fg_copy: real frame only");
    CHECK(f4o_block(true, false, false, false) == F4O_B_COPY_ONLY, "HDR without 10-bit views / held back: real only");
    CHECK(f4o_block(true, true, false, false) == F4O_B_GENERATE, "built and can: generates");
    for (int m = 0; m < 16; m++)
    {
        const bool built = m & 1, can = m & 2, hold = m & 4, copy = m & 8;
        const int b = f4o_block(built, can, hold, copy);
        CHECK((b == F4O_B_WHOLE) == hold, "WHOLE exactly when held");
        CHECK((b == F4O_B_GENERATE) == (built && can && !hold && !copy), "GENERATE exactly when built, can, no hold, no copy");
        const int w = f4o_nogen_why(built, can, copy);
        CHECK(hold || (b == F4O_B_COPY_ONLY) == (w != F4O_NG_NONE), "a reason exactly for a copy-only block");
        CHECK(w >= 0 && w < F4O_NG_COUNT, "a reason in range");
        CHECK(built || w == F4O_NG_NOT_BUILT, "not built: that reason first");
    }
    printf("(11) f4o_block: design 3's rows, 16 inputs\n");
}
/* (12) the Generator row's values <-> F5_ONE_*, both ways */
static void test_map(void)
{
    CHECK(F4O_ROW_MOTION == 0 && F4O_ROW_LSFG == 1 && F4O_ROW_FSR3 == 2, "the row's values as menu_draw.h's GEN_*");
    CHECK(F5_ONE_MOTION == 0 && F5_ONE_FSR3 == 1 && F5_ONE_LSFG == 2, "F5_ONE_* as f5_pick.h has them");
    CHECK(f4o_one_of_row(F4O_ROW_MOTION) == F5_ONE_MOTION && f4o_one_of_row(F4O_ROW_LSFG) == F5_ONE_LSFG &&
              f4o_one_of_row(F4O_ROW_FSR3) == F5_ONE_FSR3,
          "row -> F5_ONE_*");
    CHECK(f4o_row_of_one(F5_ONE_MOTION) == F4O_ROW_MOTION && f4o_row_of_one(F5_ONE_LSFG) == F4O_ROW_LSFG &&
              f4o_row_of_one(F5_ONE_FSR3) == F4O_ROW_FSR3,
          "F5_ONE_* -> row");
    for (int v = 0; v < 3; v++)
    {
        CHECK(f4o_row_of_one(f4o_one_of_row(v)) == v, "row -> one -> row");
        CHECK(f4o_one_of_row(f4o_row_of_one(v)) == v, "one -> row -> one");
    }
    CHECK(f4o_row_of_one(-1) == -1 && f4o_row_of_one(3) == -1, "no generator: -1");
    CHECK(f4o_one_of_row(-1) == F5_ONE_MOTION && f4o_one_of_row(3) == F5_ONE_MOTION, "an unknown row: MOTION");
    printf("(12) GEN_* <-> F5_ONE_*\n");
}
/* (13) f4t_pick / f4s_block_gen with the session's generator in place of the row (design 4.3): the row equal to it is
 *      today's rule to the value; a row that differs never gets its own generator shown */
static void test_session_pick(void)
{
    int cases = 0;
    const int wins[4] = {-1, F4T_GEN_FSR3, F4T_GEN_LSFG, F4T_GEN_MOTION};
    for (uint32_t gens = 0; gens <= 3; gens++)
        for (int wi = 0; wi < 4; wi++)
            for (int m = 0; m < 32; m++)
                for (int run = F5_ONE_MOTION; run <= F5_ONE_LSFG; run++)
                    for (int row = 0; row < 3; row++)
                    {
                        const bool frz = m & 1, fc = m & 2, lo = m & 4, lc = m & 8, ld = m & 16;
                        const int rr = f4o_row_of_one(run);
                        const int g = f4t_pick(gens, wins[wi], frz, rr, fc, lo, lc, ld);
                        if (row == rr)
                            CHECK(g == f4t_pick(gens, wins[wi], frz, row, fc, lo, lc, ld), "row == run: today's rule");
                        else if (wins[wi] < 0)
                        {
                            const int row_live = row == F4O_ROW_FSR3 ? F4T_GEN_FSR3_LIVE
                                                 : row == F4O_ROW_LSFG ? F4T_GEN_LSFG_LIVE
                                                                       : -1;
                            CHECK(g != row_live, "row != run: never the row's generator shown");
                        }
                        cases++;
                    }
    CHECK(cases == 4 * 4 * 32 * 3 * 3, "every case");
    printf("(13) f4t_pick with the session's generator: %d cases\n", cases);
}

int main(void)
{
    test_random();
    test_all1();
    test_holds();
    test_free_due();
    test_build_wait();
    test_model();
    test_tier_w();
    test_lsfg_guard();
    test_lsfg_x34();
    test_gate_need();
    test_block();
    test_map();
    test_session_pick();
    printf("f4o_pick_test: %d checks, %d failed\n", g_checks, g_failed);
    return g_failed ? 1 : 0;
}
