/* Host test of volres.h (issue #16: VolumetricsRaymarchResolutionUnclamped held ON below a 1440p render): the height,
 * the edge rule, the gate behind Frame gen's first build (i16b), and its constants against the Series S table's row
 * (seriess_rows.h bit 30). */
#include "../volres.h"
#include "../../one/seriess_build.h"
#include <stdio.h>
#include <string.h>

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

static void test_height(void)
{
    /* launch 1440: as launched / 1080 / 720 */
    CHECK(vr_height(0, 1440) == 1440 && vr_height(1, 1440) == 1080 && vr_height(2, 1440) == 720);
    CHECK(!(vr_height(0, 1440) < VR_MIN_H) && vr_height(1, 1440) < VR_MIN_H && vr_height(2, 1440) < VR_MIN_H);
    /* a launch profile below 1440 (Perf 1116): every mode below */
    CHECK(vr_height(0, 1116) == 1116 && vr_height(1, 1116) == 1080 && vr_height(2, 1116) == 720);
    /* a launch at 720: the 1080 mode stays at 720 (the hook never raises the render) */
    CHECK(vr_height(1, 720) == 720 && vr_height(2, 720) == 720);
    /* not known (0): the mode's own height, as launched = 0 */
    CHECK(vr_height(1, 0) == 1080 && vr_height(0, 0) == 0);
    /* an unknown mode = as launched */
    CHECK(vr_height(7, 1440) == 1440);
}

static void test_edges(void)
{
    uint8_t w = 0xee;
    struct vr_state s = {};
    /* no edge while off */
    CHECK(vr_step(&s, false, 0, &w) == VR_NONE && w == 0xee);
    /* 0 -> set -> no re-assert -> restore */
    CHECK(vr_step(&s, true, 0, &w) == VR_SET && w == 1 && vr_holds(&s));
    w = 0xee;
    CHECK(vr_step(&s, true, 1, &w) == VR_NONE && w == 0xee);
    CHECK(vr_step(&s, true, 0, &w) == VR_NONE && w == 0xee); /* the player put 0 back: his */
    CHECK(vr_step(&s, false, 1, &w) == VR_RESTORE && w == 0 && !vr_holds(&s));
    /* already 1 (the player's): never restored */
    s = {};
    w = 0xee;
    CHECK(vr_step(&s, true, 1, &w) == VR_ALREADY && w == 0xee && !vr_holds(&s));
    CHECK(vr_step(&s, false, 1, &w) == VR_NONE && w == 0xee);
    /* ours, changed to 0 by the player while held: nothing written at the OFF edge */
    s = {};
    CHECK(vr_step(&s, true, 0, &w) == VR_SET);
    w = 0xee;
    CHECK(vr_step(&s, false, 0, &w) == VR_KEPT && w == 0xee);
    /* not a bool: left alone, said once */
    s = {};
    CHECK(vr_step(&s, true, 2, &w) == VR_ODD && w == 0xee);
    CHECK(vr_step(&s, false, 2, &w) == VR_NONE);
    CHECK(vr_step(&s, true, 2, &w) == VR_NONE && w == 0xee);
    /* the switch turning the rule off is the OFF edge (target_on false) */
    s = {};
    CHECK(vr_step(&s, true, 0, &w) == VR_SET);
    CHECK(vr_step(&s, false, 1, &w) == VR_RESTORE && w == 0);
    /* and back on: set again */
    CHECK(vr_step(&s, true, 0, &w) == VR_SET && w == 1);
}

/* i16b: the gate behind Frame gen's first build (vr_step_fg) - args: target_on, fg_open, reset_next, now_ms, cur */
static void test_fg(void)
{
    uint8_t w = 0xee;
    struct vr_state s = {};
    /* Frame gen OFF (the build never open): written at once, with the reset or before it - as on 12-17 */
    CHECK(vr_step_fg(&s, true, false, true, 0, 0, &w) == VR_SET && w == 1 && vr_holds(&s));
    s = {};
    w = 0xee;
    CHECK(vr_step_fg(&s, true, false, false, 0, 0, &w) == VR_SET && w == 1 && vr_holds(&s));
    w = 0xee;
    CHECK(vr_step_fg(&s, false, false, false, 0, 1, &w) == VR_RESTORE && w == 0 && !vr_holds(&s));

    /* FG pending at the launch's reset: deferred, nothing written, said once */
    s = {};
    w = 0xee;
    CHECK(vr_step_fg(&s, true, true, true, 1000, 0, &w) == VR_DEFER && w == 0xee && s.deferred && !vr_holds(&s));
    CHECK(vr_step_fg(&s, true, true, true, 1500, 0, &w) == VR_NONE && w == 0xee); /* a reset overlapping the build */
    CHECK(vr_step_fg(&s, true, true, false, 20000, 0, &w) == VR_NONE && w == 0xee);
    /* FG READY, no reset asked yet: still nothing */
    CHECK(vr_step_fg(&s, true, false, false, 21000, 0, &w) == VR_NONE && w == 0xee && s.deferred);
    /* FG READY + the next reset (the 4K output one): written now */
    CHECK(vr_step_fg(&s, true, false, true, 22000, 0, &w) == VR_SET && w == 1 && vr_holds(&s) && !s.deferred);
    w = 0xee;
    CHECK(vr_step_fg(&s, true, false, true, 22500, 1, &w) == VR_NONE && w == 0xee);
    /* the way back is the edge rule's */
    CHECK(vr_step_fg(&s, false, false, true, 23000, 1, &w) == VR_RESTORE && w == 0 && !vr_holds(&s));

    /* FG READY and no reset in 30 s: said once, still waiting; the next render change writes it (no reset forced) */
    s = {};
    w = 0xee;
    CHECK(vr_step_fg(&s, true, true, true, 0, 0, &w) == VR_DEFER);
    CHECK(vr_step_fg(&s, true, false, false, 5000, 0, &w) == VR_NONE);
    CHECK(vr_step_fg(&s, true, false, false, 5000 + VR_WAIT_MS - 1, 0, &w) == VR_NONE);
    CHECK(vr_step_fg(&s, true, false, false, 5000 + VR_WAIT_MS, 0, &w) == VR_WAIT && w == 0xee && s.deferred);
    CHECK(vr_step_fg(&s, true, false, false, 5000 + 3 * VR_WAIT_MS, 0, &w) == VR_NONE && w == 0xee);
    CHECK(vr_step_fg(&s, true, false, true, 5000 + 4 * VR_WAIT_MS, 0, &w) == VR_SET && w == 1 && !s.deferred);

    /* the build seen open again after a done reading: the 30 s count from the next done */
    s = {};
    CHECK(vr_step_fg(&s, true, true, false, 0, 0, &w) == VR_DEFER);
    CHECK(vr_step_fg(&s, true, false, false, 1000, 0, &w) == VR_NONE);
    CHECK(vr_step_fg(&s, true, true, false, 20000, 0, &w) == VR_NONE);
    CHECK(vr_step_fg(&s, true, false, false, 25000, 0, &w) == VR_NONE);
    CHECK(vr_step_fg(&s, true, false, false, 25000 + VR_WAIT_MS - 1, 0, &w) == VR_NONE);
    CHECK(vr_step_fg(&s, true, false, false, 25000 + VR_WAIT_MS, 0, &w) == VR_WAIT);

    /* deferred, then the render back to 1440 (or the switch): dropped, nothing written; a later ON edge with the build
     * done goes in at once */
    s = {};
    w = 0xee;
    CHECK(vr_step_fg(&s, true, true, false, 0, 0, &w) == VR_DEFER);
    CHECK(vr_step_fg(&s, false, true, false, 100, 0, &w) == VR_DROP && w == 0xee && !s.deferred && !s.on);
    CHECK(vr_step_fg(&s, false, false, false, 200, 0, &w) == VR_NONE && w == 0xee);
    CHECK(vr_step_fg(&s, true, false, false, 300, 0, &w) == VR_SET && w == 1);

    /* deferred, and the player set 1 in the Graphics tab meanwhile: already 1 when it goes in, never restored */
    s = {};
    w = 0xee;
    CHECK(vr_step_fg(&s, true, true, false, 0, 0, &w) == VR_DEFER);
    CHECK(vr_step_fg(&s, true, false, true, 100, 1, &w) == VR_ALREADY && w == 0xee && !vr_holds(&s));
    CHECK(vr_step_fg(&s, false, false, true, 200, 1, &w) == VR_NONE && w == 0xee);

    /* a build open only after the rule holds (a later pick): the 1 stays, nothing deferred; the OFF edge restores */
    s = {};
    CHECK(vr_step_fg(&s, true, false, true, 0, 0, &w) == VR_SET);
    w = 0xee;
    CHECK(vr_step_fg(&s, true, true, true, 100, 1, &w) == VR_NONE && w == 0xee && !s.deferred && vr_holds(&s));
    CHECK(vr_step_fg(&s, false, true, true, 200, 1, &w) == VR_RESTORE && w == 0);
}

static void test_row(void)
{
    const struct ss_row *r = ss_row_by_bit(VR_BIT);
    CHECK(r != nullptr);
    if (!r)
        return;
    CHECK(strcmp(r->name, "VolumetricsRaymarchResolutionUnclamped") == 0);
    CHECK(r->gfx_off == VR_OFF_UNCLAMPED);
    CHECK(r->type == SS_T_BOOL);
    CHECK(r->off + 0x808u == r->gfx_off);
    CHECK(0xc18u + 0x194u == VR_OFF_UNCLAMPED); /* the restart compare's base + offset */
}

int main(void)
{
    test_height();
    test_edges();
    test_fg();
    test_row();
    printf("volres_test: %d checks, %d failed\n", g_checks, g_fail);
    return g_fail ? 1 : 0;
}
