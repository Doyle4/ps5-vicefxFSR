/* native_pace_test.cpp - host test of native_pace.h (I6, issue 6's FSR4-only mode):
 *   bash native/m3b3/tests/run_native_pace_test.sh
 * (1) np_rate on the rates the module meets (59.94 / 60 / 119.88 / 120 / 50 / 100 Hz) for the game's frame rates it
 *     keeps (30 stock, 40 LOCK, 60, free), through a copy of loop_label_inline.inc's game_vblanks: 30 at 60 Hz -> 1
 *     (the unmodded game's own rate), 40 at 120 Hz -> 2, free -> 0, 4+ vblanks -> -1; no vblank -> -1.
 * (2) np_gate_step: native exactly when the last NP_ENTER_FRAMES+ frames were all ok and the run is NP_ENTER_MS old
 *     (random streams and frame times against a reference); out at the first frame that is not ok.
 * (3) np_watch_fast: a steady game, a 25 / 50 ms alternation, a hitch followed by up to 7 back-to-back frames are
 *     never too fast; a game at twice its speed is caught within 13 frames; nothing before the window is full.
 * (4) np_pend_step, (5) np_need_set, (6) every reason has a distinct name. */
#include "../native_pace.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>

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

static const uint64_t TSC_HZ = 1596300119ull; /* the base PS5's, as the module reads it */

/* loop_label_inline.inc's game_vblanks, copied (fps 0 = free) */
static uint64_t game_vblanks(uint32_t fps, uint64_t vb)
{
    if (!fps || !vb)
        return 0;
    const double need = (double)TSC_HZ / (double)fps / (double)vb - 0.02;
    uint64_t k = need > 0.0 ? (uint64_t)need : 0;
    if ((double)k < need)
        k++;
    return k;
}

static uint32_t g_seed = 0x1234567u;
static uint32_t rnd(void)
{
    g_seed = g_seed * 1664525u + 1013904223u;
    return g_seed >> 8;
}

int main()
{
    /* (1) */
    struct Case
    {
        double hz;
        uint32_t fps;
        int want;
        const char *what;
    };
    static const Case cases[] = {
        {59.94, 30, 1, "30 at 59.94 Hz: every 2nd vblank, the stock game's own rate"},
        {60.0, 30, 1, "30 at 60 Hz"},
        {59.94, 0, 0, "free at 59.94 Hz: every vblank"},
        {59.94, 60, 0, "60 at 59.94 Hz"},
        {119.88, 40, 2, "40 LOCK at 119.88 Hz: every 3rd vblank"},
        {120.0, 40, 2, "40 at 120 Hz"},
        {119.88, 0, 0, "free at 119.88 Hz (UNLOCKED)"},
        {119.88, 60, 1, "60 at 119.88 Hz"},
        {119.88, 30, -1, "30 at 119.88 Hz: 4 vblanks, no rate"},
        {120.0, 30, -1, "30 at 120 Hz"},
        {50.0, 30, 1, "30 at 50 Hz: 2 vblanks (25 fps, as the limiter)"},
        {100.0, 30, -1, "30 at 100 Hz: 4 vblanks"},
        {100.0, 40, 2, "40 at 100 Hz: 3 vblanks"},
    };
    for (const Case &c : cases)
    {
        const uint64_t vb = (uint64_t)((double)TSC_HZ / c.hz + 0.5);
        const int r = np_rate(game_vblanks(c.fps, vb), vb);
        if (r != c.want)
            printf("  %s: got %d\n", c.what, r);
        CHECK(r == c.want, c.what);
    }
    CHECK(np_rate(2, 0) == -1, "no vblank");
    CHECK(np_rate(0, 0) == -1, "no vblank, free");
    for (uint64_t k = 0; k <= 9; k++)
        CHECK(np_rate(k, 26632000) == (k == 0 ? 0 : k <= 3 ? (int)k - 1 : -1), "k -> rate");

    /* (2) */
    for (uint32_t pass = 0; pass < 4; pass++)
    {
        np_gate g = {};
        uint32_t ref_run = 0;
        uint64_t ref_t0 = 0, now = 1000;
        const uint64_t need = (uint64_t)NP_ENTER_MS * (TSC_HZ / 1000u);
        for (int i = 0; i < 300000; i++)
        {
            /* frame times of 8..60 ms (a free game at 120 Hz to a slow 30), ok runs with breaks */
            now += (8u + rnd() % 53u) * (TSC_HZ / 1000u) / (pass + 1u);
            const bool ok = (rnd() % 1000u) < (i % 4000 < 2000 ? 998u : 900u);
            const bool n = np_gate_step(&g, ok, now, need);
            if (!ok)
                ref_run = 0;
            else
            {
                if (ref_run == 0)
                    ref_t0 = now;
                ref_run++;
            }
            CHECK(n == (ref_run >= NP_ENTER_FRAMES && now - ref_t0 >= need), "native after 8+ ok frames and 1 s");
            if (!ok)
                CHECK(!n && g.frames == 0u, "out at the first frame that is not ok");
            CHECK(g.frames <= NP_ENTER_FRAMES, "the frame count saturates");
        }
    }
    {
        np_gate g = {};
        const uint64_t ms = TSC_HZ / 1000u, need = 1000u * ms;
        uint64_t now = 5;
        for (int i = 0; i < 7; i++, now += 200u * ms)
            CHECK(!np_gate_step(&g, true, now, need), "1.4 s but 7 frames: not yet");
        CHECK(np_gate_step(&g, true, now, need), "the 8th frame after 1 s: native");
        np_gate h = {};
        now = 5;
        for (int i = 0; i < 125; i++, now += 8u * ms)
            CHECK(!np_gate_step(&h, true, now, need), "125 frames at 125 fps, the last at 0.992 s: not yet");
        CHECK(np_gate_step(&h, true, now, need), "the next, at 1.0 s: native");
        CHECK(!np_gate_step(&h, false, now, need), "out");
        CHECK(!np_gate_step(&h, true, now + ms, need), "the delay again after an exit");
    }

    /* (3) */
    const uint64_t P = TSC_HZ / 30u, ms = TSC_HZ / 1000u;
    {
        np_watch w = {};
        bool fast = false;
        for (int i = 0; i < 5000; i++)
            fast |= np_watch_fast(&w, P + (rnd() % 2u ? 1u : 0u) * ms - ms / 2u, P);
        CHECK(!fast, "a steady 30: never too fast");
        np_watch_reset(&w);
        fast = false;
        for (int i = 0; i < 5000; i++)
            fast |= np_watch_fast(&w, (i & 1) ? 25u * ms : 50u * ms, P);
        CHECK(!fast, "25 / 50 ms alternating (37.5 average): never too fast");
        np_watch_reset(&w);
        fast = false;
        for (int i = 0; i < 5000; i++)
            fast |= np_watch_fast(&w, (i & 1) ? 22u * ms : 45u * ms, P);
        CHECK(!fast, "22 / 45 ms alternating (a 30 that misses half its vblanks the other way): never too fast");
    }
    for (uint32_t burst = 1; burst <= 9; burst++)
    {
        np_watch w = {};
        bool fast = false;
        for (int i = 0; i < 100; i++)
            fast |= np_watch_fast(&w, P, P);
        fast |= np_watch_fast(&w, 5u * P, P); /* a hitch */
        for (uint32_t i = 0; i < burst; i++)
            fast |= np_watch_fast(&w, 5u * ms, P); /* the frames its free buffers allow, back to back */
        for (int i = 0; i < 100; i++)
            fast |= np_watch_fast(&w, P, P);
        if (burst <= 7)
            CHECK(!fast, "a hitch and up to 7 frames back to back: not too fast");
        else
            CHECK(fast, "8+ frames back to back in a window of 32: too fast");
    }
    {
        np_watch w = {};
        for (int i = 0; i < 100; i++)
            CHECK(!np_watch_fast(&w, P, P), "steady");
        int at = -1;
        for (int i = 1; i <= 40 && at < 0; i++)
            if (np_watch_fast(&w, P / 2u, P))
                at = i;
        printf("  twice its speed: caught at frame %d\n", at);
        CHECK(at >= 1 && at <= 13, "twice its speed: caught within 13 frames");
        np_watch_reset(&w);
        bool fast = false;
        for (uint32_t i = 0; i + 1u < NP_WATCH; i++)
            fast |= np_watch_fast(&w, P / 4u, P);
        CHECK(!fast, "nothing before the window is full");
        CHECK(np_watch_fast(&w, P / 4u, P), "the window full: too fast");
        CHECK(!np_watch_fast(&w, 1, 0), "no period: never");
    }

    /* (4) */
    {
        uint32_t run = 0;
        for (uint32_t i = 1; i < NP_PEND_RUN; i++)
            CHECK(!np_pend_step(&run, NP_PEND_MAX), "a full queue, not long enough");
        CHECK(np_pend_step(&run, NP_PEND_MAX + 3), "8 frames in a row: out");
        CHECK(np_pend_step(&run, NP_PEND_MAX), "and stays");
        CHECK(!np_pend_step(&run, NP_PEND_MAX - 1), "a frame below: the run starts over");
        CHECK(run == 0u, "reset");
        CHECK(!np_pend_step(&run, -1), "GetFlipStatus failed (-1): not full");
    }

    /* (5) */
    {
        np_set s = {};
        const uint64_t gap = 500u * ms;
        CHECK(np_need_set(&s, 3, 1, 1000, gap), "nothing set yet");
        s = np_set{3, 1, 1000, true};
        CHECK(!np_need_set(&s, 3, 1, 1000 + 400u * ms, gap), "same handle, same rate, 0.4 s: no");
        CHECK(np_need_set(&s, 3, 1, 1000 + 600u * ms, gap), "0.6 s since the last frame: again");
        CHECK(np_need_set(&s, 4, 1, 1001, gap), "another handle");
        CHECK(np_need_set(&s, 3, 2, 1001, gap), "another rate");
        s.valid = false;
        CHECK(np_need_set(&s, 3, 1, 1001, gap), "invalidated");
    }

    /* (6) */
    for (int i = 0; i < NPW_COUNT; i++)
    {
        CHECK(k_np_why[i] != nullptr && k_np_why[i][0] != 0, "a name");
        for (int j = 0; j < i; j++)
            CHECK(k_np_why[i] && k_np_why[j] && strcmp(k_np_why[i], k_np_why[j]) != 0, "distinct names");
    }
    printf("native_pace_test: %s (%d checks, %d failed)\n", g_failed ? "FAIL" : "PASS", g_checks, g_failed);
    return g_failed ? 1 : 0;
}
