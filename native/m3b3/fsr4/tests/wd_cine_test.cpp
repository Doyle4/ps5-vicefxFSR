// wd_cine.h: the cinematic test's v1 rule (THIET-KE-PCTAB-1217.md 3.3, 3.5; pending console probe K2): the read (the
// threshold's two sides, planes not readable, the fixed-planes switch, a NaN, the field of view ignored), the state
// (two "yes" then "no" stays off, three "yes" on, three "no" off, odd frames do not flip it) and D2's glue (the row).
#include "../wd_cine.h"
#include <initializer_list>
#include <math.h>
#include <stdio.h>

static int g_fail = 0, g_checks = 0;
#define CHECK(c)                                                                                                       \
    do                                                                                                                 \
    {                                                                                                                  \
        g_checks++;                                                                                                    \
        if (!(c))                                                                                                      \
        {                                                                                                              \
            printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c);                                                         \
            g_fail++;                                                                                                  \
        }                                                                                                              \
    } while (0)

static const float PLAY = 0.05f, IDLE = 0.15f; /* the two measured near planes (THIET-KE-DOF-B-1217.md 763-769) */

static void test_read(void)
{
    CHECK(WD_CINE_NEAR == 0.10f && WD_CINE_RUN == 3);
    CHECK(PLAY < WD_CINE_NEAR && IDLE > WD_CINE_NEAR);
    CHECK(!wd_cine_read(true, PLAY, 0.f) && wd_cine_read(true, IDLE, 0.f));
    /* the threshold's two sides */
    CHECK(wd_cine_read(true, 0.10f, 0.f) && !wd_cine_read(true, nextafterf(0.10f, 0.f), 0.f));
    CHECK(wd_cine_read(true, 1000.f, 0.f) && !wd_cine_read(true, 0.f, 0.f) && !wd_cine_read(true, -1.f, 0.f));
    CHECK(!wd_cine_read(true, NAN, 0.f));
    /* planes not read: never cinematic, whatever near says */
    CHECK(!wd_cine_read(false, IDLE, 0.f) && !wd_cine_read(false, 1.f, 0.f));
    /* v1 ignores the field of view: the same answer for any */
    for (float fov : {0.f, 20.f, 32.79f, 60.f, 120.f, -5.f, NAN})
        CHECK(!wd_cine_read(true, PLAY, fov) && wd_cine_read(true, IDLE, fov) && !wd_cine_read(false, IDLE, fov));
    /* the fixed planes of /data/viceFx/ps5-fg-dof-z: not usable for the test */
    CHECK(wd_cine_planes_usable(true, false) && !wd_cine_planes_usable(true, true) && !wd_cine_planes_usable(false, false) &&
          !wd_cine_planes_usable(false, true));
    CHECK(!wd_cine_read(wd_cine_planes_usable(true, true), IDLE, 0.f));
}

/* steps a state through the near planes given (planes read), returns the state after the last */
static bool run(wd_cine &s, std::initializer_list<float> nears)
{
    bool on = s.on != 0;
    for (float n : nears)
        on = wd_cine_step(s, true, n, 0.f);
    return on;
}

static void test_state(void)
{
    {
        wd_cine s = {};
        CHECK(!run(s, {IDLE, IDLE}) && s.on == 0 && s.run == 2); /* two yes: still off */
        CHECK(!run(s, {PLAY}) && s.on == 0 && s.run == 0);       /* then no: stays off, the count starts over */
        CHECK(!run(s, {IDLE, IDLE}) && s.on == 0);
        CHECK(run(s, {IDLE}) && s.on == 1 && s.run == 0); /* three yes in a row: on */
        CHECK(run(s, {IDLE, IDLE, IDLE}) && s.run == 0); /* stays on */
        CHECK(run(s, {PLAY, PLAY}) && s.on == 1 && s.run == 2); /* two no: still on */
        CHECK(run(s, {IDLE}) && s.run == 0);                     /* one odd frame back: stays on */
        CHECK(!run(s, {PLAY, PLAY, PLAY}) && s.on == 0 && s.run == 0); /* three no: off */
    }
    {
        /* one odd frame at a time never flips it either way */
        wd_cine s = {};
        for (int i = 0; i < 20; i++)
            CHECK(!run(s, {IDLE, PLAY}) && !run(s, {IDLE, IDLE, PLAY}));
        s = {1, 0};
        for (int i = 0; i < 20; i++)
            CHECK(run(s, {PLAY, IDLE}) && run(s, {PLAY, PLAY, IDLE}));
    }
    {
        /* planes not readable: they read "no" - from on, off after three; from off, never on */
        wd_cine s = {1, 0};
        CHECK(wd_cine_step(s, false, IDLE, 0.f) && wd_cine_step(s, false, IDLE, 0.f));
        CHECK(!wd_cine_step(s, false, IDLE, 0.f) && s.on == 0);
        for (int i = 0; i < 10; i++)
            CHECK(!wd_cine_step(s, false, IDLE, 0.f));
        /* the fixed-planes switch: the same, near 0.15 or not */
        s = {};
        for (int i = 0; i < 10; i++)
            CHECK(!wd_cine_step(s, wd_cine_planes_usable(true, true), IDLE, 0.f));
        /* readable again: three reads to come on */
        CHECK(!wd_cine_step(s, true, IDLE, 0.f) && !wd_cine_step(s, true, IDLE, 0.f) && wd_cine_step(s, true, IDLE, 0.f));
    }
    {
        /* the field of view does not change a step (v1) */
        wd_cine a = {}, b = {};
        const float nears[] = {IDLE, IDLE, PLAY, IDLE, IDLE, IDLE, PLAY, PLAY, IDLE, PLAY, PLAY, PLAY};
        for (float n : nears)
            CHECK(wd_cine_step(a, true, n, 0.f) == wd_cine_step(b, true, n, 75.f) && a.on == b.on && a.run == b.run);
    }
}

/* D2's glue (wd_cine_insert): only a row at CINEMATICS ONLY (the Depth of field's or, lensview #17, The lens's own
 * view's) steps the test; neither (or the depth of field not made and the lens view not at it) starts it over; the
 * planes not read or fixed: never cinematic. The render thread's ask: wd_cine_asked below, as fsr4_f4.inc has it */
static bool wd_cine_asked(int dof_row, int lview_row)
{
    return dof_row == 1 || lview_row == 1;
}
static void test_insert(void)
{
    for (int row : {0, 2, 3, -1})
    {
        wd_cine s = {1, 2};
        CHECK(!wd_cine_insert(s, wd_cine_asked(row, row), true, false, IDLE) && s.on == 0 && s.run == 0); /* off at once */
        for (int i = 0; i < 6; i++)
            CHECK(!wd_cine_insert(s, wd_cine_asked(row, 0), true, false, IDLE) && s.on == 0 && s.run == 0); /* never on */
    }
    CHECK(wd_cine_asked(1, 0) && wd_cine_asked(0, 1) && wd_cine_asked(2, 1) && wd_cine_asked(1, 2) && !wd_cine_asked(2, 2) &&
          !wd_cine_asked(0, 0));
    {
        wd_cine s = {};
        CHECK(!wd_cine_insert(s, true, true, false, IDLE) && !wd_cine_insert(s, true, true, false, IDLE) &&
              wd_cine_insert(s, true, true, false, IDLE) && s.on == 1); /* CINEMATICS ONLY: three reads, on */
        CHECK(!wd_cine_insert(s, wd_cine_asked(2, 0), true, false, IDLE) && s.on == 0); /* WHOLE GAME: started over */
        CHECK(!wd_cine_insert(s, true, true, false, IDLE) && !wd_cine_insert(s, true, true, false, IDLE) &&
              wd_cine_insert(s, true, true, false, IDLE)); /* back: its three reads again */
        CHECK(wd_cine_insert(s, true, true, false, PLAY) && wd_cine_insert(s, true, true, false, PLAY) &&
              !wd_cine_insert(s, true, true, false, PLAY)); /* play: off after three */
        /* the lens's own view at CINEMATICS ONLY with the depth of field OFF: the same test, on after three */
        wd_cine l = {};
        CHECK(!wd_cine_insert(l, wd_cine_asked(0, 1), true, false, IDLE) &&
              !wd_cine_insert(l, wd_cine_asked(0, 1), true, false, IDLE) &&
              wd_cine_insert(l, wd_cine_asked(0, 1), true, false, IDLE) && l.on == 1);
    }
    {
        /* the planes not read (no camera, not this game build, a check failed) or fixed (/data/viceFx/ps5-fg-dof-z): from off
         * never on; from on, off after three */
        for (int k = 0; k < 2; k++)
        {
            wd_cine s = {};
            for (int i = 0; i < 10; i++)
                CHECK(!wd_cine_insert(s, true, k == 0 ? false : true, k == 1, IDLE));
            s = {1, 0};
            CHECK(wd_cine_insert(s, true, k == 0 ? false : true, k == 1, IDLE) &&
                  wd_cine_insert(s, true, k == 0 ? false : true, k == 1, IDLE) &&
                  !wd_cine_insert(s, true, k == 0 ? false : true, k == 1, IDLE));
        }
    }
    {
        /* the same as wd_cine_step with usable planes, step for step */
        wd_cine a = {}, b = {};
        const float nears[] = {IDLE, PLAY, IDLE, IDLE, IDLE, PLAY, IDLE, PLAY, PLAY, PLAY, IDLE};
        for (float n : nears)
            CHECK(wd_cine_insert(a, true, true, false, n) == wd_cine_step(b, true, n, 0.f) && a.on == b.on && a.run == b.run);
    }
}

int main(void)
{
    test_read();
    test_state();
    test_insert();
    if (g_fail)
    {
        printf("wd_cine_test: %d of %d checks FAILED\n", g_fail, g_checks);
        return 1;
    }
    printf("wd_cine_test: all %d checks passed\n", g_checks);
    return 0;
}
