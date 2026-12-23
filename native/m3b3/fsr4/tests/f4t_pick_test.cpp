/* f4t_pick_test.cpp - host test of f4t_pick.h (F4t, ps5-fsr4-lite/THIET-KE-F4T-LSFG.md 1.1, 2.2, 3.3, 4.3, 4.4):
 *   bash native/m3b3/fsr4/tests/run_f4t_test.sh
 * (1) f4t_pick while LSFG is not offered is f4s_block_gen's rule as it stood at 6c716a8 (copied below) on every input;
 *     offered: LSFG's windows and its row, FSR3's row untouched, MOTION whenever LSFG cannot run;
 * (2) f4t_guard over the 16 marker combinations; (3) f4t_can (dry / shown) and f4t_target; (4) f4t_reset_due;
 * (5) f4t_menu_state; (6) f4t_verdict at its edges; (7) f4t_placed / f4t_leak at their edges, and the build's memory
 * (f4t_build_room, f4t_compile_stop - 2026-12-14); (8) f4t_flow_pick;
 * (9) f4t_chain_bytes: the performance set's images at 3840x2160 for flow 0.5 / 0.375 / 0.25 / 0.75 / 1.0 (the design's
 *     numbers, + the 1x1 black image); (10) the status line's eng= and the dry windows. */
#include "../f4t_pick.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

static int g_checks = 0, g_failed = 0;
#define CHECK(c, what)                                                                                                 \
    do                                                                                                                 \
    {                                                                                                                  \
        g_checks++;                                                                                                    \
        if (!(c))                                                                                                      \
        {                                                                                                              \
            g_failed++;                                                                                                \
            if (g_failed <= 40)                                                                                        \
                fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, what);                                         \
        }                                                                                                              \
    } while (0)

/* f4s_block_gen at 6c716a8 (fsr4_f4s.inc:615-637), its choice only: win_gen -1 outside the measure's run */
static int old_block_gen(uint32_t gens, int win_gen, bool freezing, int row, bool fsr3_can)
{
    if (gens == 0u)
        return F4T_GEN_MOTION;
    int g = F4T_GEN_MOTION;
    if (win_gen >= 0)
        g = win_gen != F4T_GEN_MOTION && fsr3_can ? win_gen : F4T_GEN_MOTION;
    else if (!freezing && row == 2 && fsr3_can)
        g = F4T_GEN_FSR3_LIVE;
    return g;
}

static void test_pick(void)
{
    /* (1a) not offered: the old rule on every input, whatever LSFG could do */
    for (uint32_t gens = 0; gens < 4u; gens++)
        for (int win = -1; win <= F4T_GEN_FSR3_NOOF; win++)
            for (int fz = 0; fz < 2; fz++)
                for (int row = 0; row < 3; row++)
                    for (int bits = 0; bits < 8; bits++)
                    {
                        const bool fc = bits & 1, lc = bits & 2, ldc = bits & 4;
                        const int a = f4t_pick(gens, win, fz, row, fc, false, lc, ldc);
                        const int b = old_block_gen(gens, win, fz, row, fc);
                        CHECK(a == b, "not offered: f4t_pick == f4s_block_gen at 6c716a8");
                    }
    /* (1b) offered: FSR3's choices exactly as before (its windows, its row) */
    for (uint32_t gens = 0; gens < 4u; gens++)
        for (int win = -1; win <= F4T_GEN_FSR3_NOOF; win++)
            for (int fz = 0; fz < 2; fz++)
                for (int row = 0; row < 3; row++)
                    for (int bits = 0; bits < 8; bits++)
                    {
                        const bool fc = bits & 1, lc = bits & 2, ldc = bits & 4;
                        const int a = f4t_pick(gens, win, fz, row, fc, true, lc, ldc);
                        const int b = old_block_gen(gens, win, fz, row, fc);
                        if (row != 1 || win >= 0 || fz || gens == 0u)
                            CHECK(a == b, "offered: every choice but the LSFG row's is the old rule's");
                        else
                            CHECK(a == (lc ? F4T_GEN_LSFG_LIVE : F4T_GEN_MOTION), "offered: the LSFG row: LSFG or MOTION");
                    }
    /* (1c) LSFG's window: dry LSFG when it can record, else MOTION; never shown; offered or not */
    for (int off = 0; off < 2; off++)
        for (int row = 0; row < 3; row++)
        {
            CHECK(f4t_pick(1, F4T_GEN_LSFG, false, row, true, off, true, true) == F4T_GEN_LSFG, "LSFG window: dry LSFG");
            CHECK(f4t_pick(1, F4T_GEN_LSFG, false, row, true, off, true, false) == F4T_GEN_MOTION,
                  "LSFG window, cannot record: MOTION");
            CHECK(f4t_pick(0, F4T_GEN_LSFG, false, row, true, off, true, true) == F4T_GEN_MOTION, "no gens: MOTION");
            CHECK(f4t_pick(1, F4T_GEN_FSR3, false, row, true, off, true, true) == F4T_GEN_FSR3, "FSR3 window: dry FSR3");
            CHECK(f4t_pick(1, F4T_GEN_MOTION, false, row, true, off, true, true) == F4T_GEN_MOTION,
                  "MOTION window: MOTION whatever the row");
        }
    CHECK(f4t_pick(2, -1, true, 1, true, true, true, true) == F4T_GEN_MOTION, "the freeze: MOTION");
    CHECK(f4t_pick(2, -1, false, 1, true, true, true, true) == F4T_GEN_LSFG_LIVE, "the LSFG row, gens 2: one LSFG frame");
    CHECK(f4t_pick(1, -1, false, 1, true, false, true, true) == F4T_GEN_MOTION, "the LSFG row not offered: MOTION");
}

static void test_guard(void)
{
    for (int m = 0; m < 16; m++)
    {
        const bool bld = m & 1, dry = m & 2, live = m & 4, mk = m & 8;
        const f4t_guard_out o = f4t_guard(bld, dry, live, mk);
        const bool any = bld || dry || live || !mk;
        CHECK(o.clear_flag == (bld || live), "guard: the flag goes after an unfinished build or a live crash");
        CHECK(o.measure == !any && o.build == !any && o.show == !any, "guard: any marker - nothing this session");
        CHECK((o.why != nullptr) == any, "guard: a reason exactly when something is held");
        if (bld)
            CHECK(o.why && strstr(o.why, "did not finish"), "guard: building says so first");
        else if (live)
            CHECK(o.why && strstr(o.why, "300 shown"), "guard: live next");
        else if (dry)
            CHECK(o.why && strstr(o.why, "dry window"), "guard: dryrun next");
        else if (!mk)
            CHECK(o.why && strstr(o.why, "crash guard"), "guard: no marker possible");
    }
}

static void test_can(void)
{
    for (int m = 0; m < 1024; m++)
    {
        f4t_can_in c = {};
        c.built = m & 1;
        c.leak = m & 2;
        c.diet = m & 4;
        c.fg_on = m & 8;
        c.fg_ready = m & 16;
        c.fg_copy = m & 32;
        c.hdr = m & 64;
        c.views_ok = m & 128;
        c.out4k = m & 256;
        c.allow4k = m & 512;
        const bool base = c.built && c.diet && c.fg_on && c.fg_ready && !c.fg_copy;
        CHECK(f4t_can(c, true) == base, "can (dry): built, the diet store, Frame gen running, not written through");
        const bool shown = base && !c.leak && (!c.hdr || c.views_ok) && (!c.out4k || c.allow4k);
        CHECK(f4t_can(c, false) == shown, "can (shown): + no LEAK, HDR only with its views, 4K only with f4t-4k");
        if (f4t_can(c, false))
            CHECK(f4t_can(c, true), "shown implies dry");
    }
    for (int m = 0; m < 8; m++)
    {
        const bool hdr = m & 1, ok = m & 2, raw = m & 4;
        CHECK(f4t_target(hdr, ok, raw) == ((ok && (hdr || raw)) ? 1u : 0u), "target: raw views in HDR or rawcheck");
    }
    CHECK(f4t_target(true, false, true) == 0u, "target: no usable views, never the raw set");
}

static void test_reset(void)
{
    CHECK(f4t_reset_due(10, ~0ull, true, 0, 0), "reset: the first block");
    CHECK(!f4t_reset_due(11, 10, true, 0, 0), "reset: the next frame keeps the history");
    CHECK(f4t_reset_due(12, 10, true, 0, 0), "reset: a gap (another generator in between)");
    CHECK(f4t_reset_due(11, 10, false, 0, 0), "reset: P not filled by the last block");
    CHECK(f4t_reset_due(11, 10, true, 1, 0), "reset: HDR changed (the view set)");
    CHECK(!f4t_reset_due(11, 10, true, 1, 1), "reset: the same raw set");
}

/* one run of blocks: what each block's counters say ('.' live, 's' no new motion for long, 'c' a cut); a block is shown
 * when it is not held and LSFG's history is long enough (count >= 2: f4t_reset_due's two blocks after a reset). Returns
 * the blocks shown */
static std::string scene_run(const char *in)
{
    f4t_scene s = {};
    std::string out;
    int count = 100; /* a long history */
    for (const char *p = in; *p; p++)
    {
        if (f4t_scene_restart(&s))
            count = 0;
        const bool made = count >= 2;
        count++;
        out += !f4t_scene_hold(&s, *p == 's', *p == 'c') && made ? '1' : '0';
    }
    return out;
}
static void test_scene(void)
{
    CHECK(scene_run("......") == "111111", "scene: play - every block shown");
    /* the live picture comes in the block that ends the run or in the next one: neither pair is shown */
    CHECK(scene_run("..sss.....") == "1100000011", "scene: a menu's end - held, then the history starts again");
    CHECK(scene_run("..c.....") == "11000111", "scene: a cut - held, then the history starts again");
    CHECK(scene_run("..cc.....") == "110000111", "scene: two cuts in a row");
    CHECK(scene_run("..sc.....") == "110000111", "scene: a menu left with a cut");
    CHECK(scene_run("..s.s.....") == "1100000011", "scene: a short live block between two menus");
    CHECK(scene_run("ssss") == "0000", "scene: a menu alone never starts the history again");
    f4t_scene s = {};
    CHECK(f4t_scene_hold(&s, true, false) && !s.restart, "scene: in a menu held, no restart asked");
    CHECK(f4t_scene_hold(&s, false, false) && s.restart && f4t_scene_restart(&s) && !f4t_scene_restart(&s),
          "scene: the restart is asked once");
    CHECK(!f4t_scene_hold(&s, false, false) && !s.restart, "scene: play goes on");
}

static void test_menu(void)
{
    for (int b = -2; b <= 1; b++)
        for (int m = 0; m < 8; m++)
            CHECK(f4t_menu_state(false, b, m & 1, m & 2, m & 4) == F4T_MS_NONE, "menu: the row not LSFG: none");
    CHECK(f4t_menu_state(true, 0, false, false, false) == F4T_MS_WAIT, "menu: still to come");
    CHECK(f4t_menu_state(true, 0, true, false, false) == F4T_MS_WAIT4K, "menu: waits for the kernel");
    CHECK(f4t_menu_state(true, 1, false, false, false) == F4T_MS_LIVE, "menu: live");
    CHECK(f4t_menu_state(true, 1, false, true, false) == F4T_MS_4K, "menu: held at 4K");
    CHECK(f4t_menu_state(true, 1, false, true, true) == F4T_MS_SDR, "menu: no 10-bit path before 4K");
    CHECK(f4t_menu_state(true, -1, false, false, false) == F4T_MS_FAILED, "menu: failed");
    CHECK(f4t_menu_state(true, -1, true, false, false) == F4T_MS_WAIT4K, "menu: stopped at a budget: no room, restart");
    CHECK(f4t_menu_state(true, -2, true, true, true) == F4T_MS_OFF, "menu: not this session");
    CHECK(F4T_MS_4K == 6 && F4T_MS_SDR == 7 && F4T_MS_ALL == 8, "menu: LSFG's own after the six F4S_MS_* values");
}

static void test_verdict(void)
{
    CHECK(f4t_verdict(0.0, 0, 0, false, 0.5f) == F4T_V_NA, "verdict: nothing measured");
    CHECK(f4t_verdict(4.0, 60, 60, false, 0.5f) == F4T_V_GO, "verdict: 4.00 GO");
    CHECK(f4t_verdict(4.01, 60, 60, false, 0.5f) == F4T_V_1440, "verdict: 4.01 1440P");
    CHECK(f4t_verdict(7.0, 60, 60, true, 0.5f) == F4T_V_1440, "verdict: 7.00 1440P");
    CHECK(f4t_verdict(7.01, 60, 60, false, 0.5f) == F4T_V_RETRY38, "verdict: over 7 at 0.5: retry 0.375");
    CHECK(f4t_verdict(7.01, 60, 60, false, 0.375f) == F4T_V_STOP, "verdict: over 7 at 0.375: STOP");
    CHECK(f4t_verdict(3.0, 38.9, 40.0, true, 0.5f) == F4T_V_1440, "verdict: 4K, real fps 1.1 under MOTION: 1440P");
    CHECK(f4t_verdict(3.0, 39.0, 40.0, true, 0.5f) == F4T_V_GO, "verdict: 4K, 1.0 under: GO");
    CHECK(f4t_verdict(3.0, 30.0, 40.0, false, 0.5f) == F4T_V_GO, "verdict: the fps rule is 4K's only");
    CHECK(f4t_verdict(3.0, 0.0, 40.0, true, 0.5f) == F4T_V_GO, "verdict: no fps measured: the ms decide");
    CHECK(!strcmp(f4t_verdict_name(F4T_V_GO), "GO both") && !strcmp(f4t_verdict_name(F4T_V_STOP), "STOP") &&
              strstr(f4t_verdict_name(F4T_V_RETRY38), "f4t-flow38"),
          "verdict: names");
}

static void test_placed(void)
{
    const uint64_t M = 1ull << 20;
    /* 2026-12-14: the pipelines' code (base PS5: from the kernel) and the hold's chunks are inside the allowance */
    CHECK(F4T_KDROP_MAX == 6 * M && F4T_LEAK_MIB == 7 * M && F4T_KDROP_BUILD == 6 * M, "memory: 6 / 7 / 6 MiB");
    CHECK(F4T_KDROP_MAX >= 1 * M + 76ull * 32768ull + F4T_HOLD_BUDGET, "placed: 76 pipelines of 32 KiB code fit");
    CHECK(f4t_placed(151, 0, 80 * M, 78 * M, 5, 5) == F4T_PLACED_YES, "placed: 2.0 MiB down (the code): YES");
    CHECK(f4t_placed(151, 0, 80 * M, 74 * M, 5, 5) == F4T_PLACED_YES, "placed: 6.0 MiB down: YES");
    CHECK(f4t_placed(151, 0, 80 * M, 74 * M - 1, 5, 5) == F4T_PLACED_KERNEL, "placed: a byte more: NO (kernel)");
    CHECK(f4t_placed(151, 0, 80 * M, 81 * M, 5, 5) == F4T_PLACED_YES, "placed: the kernel up: YES");
    CHECK(f4t_placed(151, 1, 80 * M, 80 * M, 5, 5) == F4T_PLACED_REFUSED, "placed: one refused");
    CHECK(f4t_placed(0, 1, 80 * M, 80 * M, 5, 5) == F4T_PLACED_REFUSED, "placed: refused before nothing");
    CHECK(f4t_placed(151, 0, 80 * M, 80 * M, 5, 6) == F4T_PLACED_NEWBLOCK, "placed: a new block");
    CHECK(f4t_placed(0, 0, 80 * M, 80 * M, 5, 5) == F4T_PLACED_NOTHING, "placed: nothing made");
    CHECK(!f4t_leak(80 * M, 78 * M), "leak: 2.0 MiB not back (the pipelines' code) is within");
    CHECK(!f4t_leak(80 * M, 73 * M), "leak: 7.0 MiB not back is within");
    CHECK(f4t_leak(80 * M, 73 * M - 1), "leak: a byte more is a LEAK");
    CHECK(!f4t_leak(80 * M, 90 * M), "leak: more back is fine");
}

static void test_flow(void)
{
    const char *ign = "x";
    CHECK(f4t_flow_pick(false, false, false, &ign) == F4T_FLOW_DEFAULT && ign == nullptr, "flow: 0.5 by default");
    CHECK(f4t_flow_pick(true, false, false, &ign) == F4T_FLOW_SMALL && ign == nullptr, "flow: flow38 0.375");
    ign = nullptr;
    CHECK(f4t_flow_pick(false, true, false, &ign) == F4T_FLOW_DEFAULT && ign && strstr(ign, "flow75"),
          "flow: flow75 passed over");
    ign = nullptr;
    CHECK(f4t_flow_pick(true, false, true, &ign) == F4T_FLOW_SMALL && ign && strstr(ign, "flow100"),
          "flow: flow100 passed over, flow38 kept");
}

static void test_chain(void)
{
    struct row
    {
        float flow;
        uint64_t bytes, rounded, largest;
        uint32_t fw, fh;
    };
    /* the design's numbers (1.1) + the 1x1 black image (4 bytes; 64 KiB rounded) */
    static const row R[] = {
        {0.5f, 35850304ull, 41156608ull, 8294400ull, 1920, 1080},
        {0.375f, 20201960ull, 28114944ull, 4665600ull, 1440, 810},
        {0.25f, 8968272ull, 0, 0, 960, 540},
        {0.75f, 80682272ull, 0, 0, 2880, 1620},
        {1.0f, 143378464ull, 0, 0, 3840, 2160},
    };
    for (const row &r : R)
    {
        const f4t_chain_size c = f4t_chain_bytes(3840, 2160, r.flow, 4);
        char what[96];
        snprintf(what, sizeof(what), "chain at flow %.3f: 151 images, %llu bytes", (double)r.flow,
                 (unsigned long long)r.bytes);
        CHECK(c.images == 151u && c.bytes == r.bytes, what);
        CHECK(c.fw == r.fw && c.fh == r.fh, "chain: flow level 0's size");
        if (r.rounded)
            CHECK(c.rounded == r.rounded && c.largest == r.largest, "chain: 64 KiB rounding, the largest image");
        CHECK(c.rounded >= c.bytes && c.rounded % 65536u == 0u, "chain: rounded up to 64 KiB");
    }
    /* flow 0.5 beside FSR4: the 41.2 MiB fit the 45.6 MiB unused in the blocks held (12-10), flow 0.75 does not */
    CHECK(f4t_chain_bytes(3840, 2160, 0.5f, 4).rounded < 45600000ull, "chain: 0.5 fits 45.6 MiB");
    CHECK(f4t_chain_bytes(3840, 2160, 0.75f, 4).bytes > 45600000ull, "chain: 0.75 does not");
}

static void test_eng(void)
{
    CHECK(f4t_eng(F4T_GEN_MOTION) == 0 && f4t_eng(F4T_GEN_FSR3) == 0 && f4t_eng(F4T_GEN_LSFG) == 0,
          "eng: dry windows show MOTION's frames");
    CHECK(f4t_eng(F4T_GEN_FSR3_LIVE) == 1 && f4t_eng(F4T_GEN_LSFG_LIVE) == 2, "eng: fsr3 / lsfg");
    for (int g = 0; g <= 5; g++)
    {
        CHECK(f4t_gen_is_dry(g) == (g == 1 || g == 2 || g == 4), "dry: the measure's windows");
        CHECK(!(f4t_gen_is_fsr3(g) && f4t_gen_is_lsfg(g)), "a generator is one of them");
    }
}

/* 2026-12-14: the build's memory - the room before it, the stop before each compile (the first console run closed the
 * game after 62 of 76 compiles, kernel 71.6 MiB free beside FSR4 on a base PS5) */
static void test_build_memory(void)
{
    const uint64_t M = 1ull << 20;
    CHECK(f4t_build_room(71 * M + M / 2, 32 * M) == F4T_ROOM_OK, "room: the crash's 71.6 MiB with the stack block: builds");
    CHECK(f4t_build_room(32 * M, 32 * M) == F4T_ROOM_OK, "room: 32 MiB free is enough");
    CHECK(f4t_build_room(32 * M - 1, 64 * M) == F4T_ROOM_KERNEL, "room: a byte under: waits (kernel)");
    CHECK(f4t_build_room(200 * M, 32 * M - 1) == F4T_ROOM_STACK, "room: no freed 32 MiB block: waits (a new chunk)");
    CHECK(f4t_build_room(200 * M, 0) == F4T_ROOM_STACK, "room: nothing freed: waits");
    CHECK(f4t_build_room(0, 0) == F4T_ROOM_KERNEL, "room: the kernel first");
    const uint64_t k0 = 71 * M;
    CHECK(f4t_compile_stop(3, 3, 32 * M, 0, 0, k0, k0) == F4T_STOP_NONE, "stop: nothing crossed");
    CHECK(f4t_compile_stop(3, 3, 32 * M, 0, 0, k0, k0 - 6 * M) == F4T_STOP_NONE, "stop: 6 MiB down is within");
    CHECK(f4t_compile_stop(3, 3, 32 * M, 0, 0, k0, k0 - 6 * M - 1) == F4T_STOP_KERNEL, "stop: a byte more: kernel");
    CHECK(f4t_compile_stop(3, 3, 32 * M, 0, 0, k0, k0 - 64 * M) == F4T_STOP_KERNEL, "stop: a 64 MiB chunk: kernel");
    CHECK(f4t_compile_stop(3, 3, 32 * M, 0, 0, k0, k0 + 10 * M) == F4T_STOP_NONE, "stop: the kernel up");
    CHECK(f4t_compile_stop(3, 4, 32 * M, 0, 0, k0, k0) == F4T_STOP_HEAP, "stop: the held heap refused one");
    CHECK(f4t_compile_stop(3, 3, 32 * M - 1, 0, 0, k0, k0) == F4T_STOP_STACK, "stop: no block for the next stack");
    CHECK(f4t_compile_stop(3, 3, 32 * M, 5, 6, k0, k0) == F4T_STOP_ARENA, "stop: the arena sent one away");
    CHECK(f4t_compile_stop(3, 3, 32 * M, 5, 5, k0, k0) == F4T_STOP_NONE, "stop: misses before the build do not count");
    CHECK(f4t_compile_stop(0, 9, 0, 0, 9, k0, 0) == F4T_STOP_HEAP, "stop: the heap's refusal named first");
    CHECK(f4t_compile_stop(0, 0, 0, 0, 9, k0, 0) == F4T_STOP_STACK, "stop: then the stack");
    CHECK(f4t_compile_stop(0, 0, 64 * M, 0, 9, k0, 0) == F4T_STOP_ARENA, "stop: then the arena");
    for (int st = F4T_STOP_NONE; st <= F4T_STOP_KERNEL; st++)
        CHECK(f4t_stop_name(st) != nullptr && f4t_stop_name(st)[0] != 0, "stop: every reason has a name");
    CHECK(f4t_menu_state(true, 0, true, false, false) == F4T_MS_WAIT4K, "room: waiting for memory shows no room");
}

static void test_row_offer()
{
    /* all20 (owner 12-16): LSFG on the Generator row for the next launch, also with Frame gen OFF this session */
    for (int m = 0; m < 16; m++)
    {
        const bool now = m & 1, on = m & 2, off = m & 4, show = m & 8;
        CHECK(f4t_row_offer(now, on, off, show) == (now || (on && !off && show)), "row offer: the rule, every input");
    }
    CHECK(f4t_row_offer(false, true, false, true), "row offer: Frame gen OFF, f4t-on there, the guard lets it: LSFG");
    CHECK(!f4t_row_offer(false, true, true, true), "row offer: f4t-off wins");
    CHECK(!f4t_row_offer(false, true, false, false), "row offer: the crash guard hides it");
    CHECK(!f4t_row_offer(false, false, false, true), "row offer: no f4t-on: no LSFG");
    CHECK(f4t_row_offer(true, false, false, false), "row offer: offered this session: as before");
}

int main()
{
    test_pick();
    test_guard();
    test_can();
    test_reset();
    test_scene();
    test_menu();
    test_verdict();
    test_placed();
    test_build_memory();
    test_flow();
    test_chain();
    test_eng();
    test_row_offer();
    printf("f4t_pick_test: %d checks, %d failed\n", g_checks, g_failed);
    return g_failed ? 1 : 0;
}
