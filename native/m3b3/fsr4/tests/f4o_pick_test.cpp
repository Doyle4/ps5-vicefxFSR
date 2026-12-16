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
 *     the one left is freed only once the GPU has run its last block, the measure keeps both. */
#include "../f4o_pick.h"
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

int main(void)
{
    test_random();
    test_all1();
    test_holds();
    test_free_due();
    test_build_wait();
    test_model();
    printf("f4o_pick_test: %d checks, %d failed\n", g_checks, g_failed);
    return g_failed ? 1 : 0;
}
