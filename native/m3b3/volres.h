/* volres.h - issue #16's pure pieces: "Volumetrics Raymarch Res Unclamped" held ON while the render is below 1440p
 * (design: FABLE-I16-DESIGN.md). No console code: upscale_live.inc uses it on the worker, tests/volres_test.cpp on
 * the host.
 *
 * Below a 1440p render the game's volumetric raymarch buffer is sized for 1440p and the bottom band of the screen
 * shows flickering squares (game TAA at 1080p too; 1440p clean). The game's own option
 * AdvancedGraphics.VolumetricsRaymarchResolutionUnclamped (one byte, default 0) is the owner's pick for the fix.
 *
 * The PS5 game, 01.002.00x (eboot-B6.elf, static, offsets from the image base = GAME_BASE + x at run time):
 *   holder   qword at 0xe76f510 -> {vtable 0xa3d84b8, the settings manager at +8} (stores 0x41ec175 / 0x41ec17c)
 *   manager  its first qword = vtable 0xa3d8378 (the constructor 0x3e51a50); the current settings block at +0x808
 *   member   manager + 0xdac, one byte (block + 0x5a4; seriess_rows.h bit 30)
 *   restart  0x6f71e00 compares [mgr + 0xc18 + 0x194] = +0xdac: the game counts it as needing the frame reset, so a
 *            write shows after the next device reset - the render switch's own reset, which follows the write.
 * No reader of the member was found statically (only the restart compare): the console decides whether it works.
 * (12-17: it does - the owner saw the squares go with it and come back without it, 1080 render, Frame gen OFF.)
 *
 * i16b (12-18): with Frame gen ON + LSFG at launch, the 1 written right before the launch's render reset, and the NH9iG
 * lighting write in the same seconds, the game died with CE-108255-1 in 4 of 5 launches (flicker's runs A / V, cine1:
 * STATE-flicker.md); with the switch below 0 of 3. So while Frame gen's first build of the session (LSFG / FSR3) is still
 * to come or running, the ON edge waits (vr_step_fg) and goes in right before the next render reset asked after the build
 * (a good FG ON launch has one: the 4K output reset). No reset is forced: 30 s after the build with none, it is said once
 * and waits for the next render or output switch. With Frame gen OFF nothing changes (written at once, as on 12-17). */
#pragma once
#include <stdbool.h>
#include <stdint.h>

#define VR_VA_HOLDER 0xe76f510u     /* qword: the holder {vtable, manager} */
#define VR_VA_MGR_VT 0xa3d8378u     /* the manager's vtable */
#define VR_OFF_UNCLAMPED 0xdacu     /* the member, from the manager */
#define VR_BIT 30u                  /* its row in seriess_rows.h */
#define VR_MIN_H 1440u              /* render heights below this get the member */
#define VR_WAIT_MS 30000u           /* i16b: after Frame gen's build, said once if no render reset came in this time */

/* the effective render height: the launch render height, lowered by the live mode (r: 0 as launched, 1 = 1080, 2 = 720;
 * the hook never raises the render above the launch's) */
static inline uint32_t vr_height(uint32_t r, uint32_t boot_rh)
{
    if (r != 1u && r != 2u)
        return boot_rh;
    const uint32_t m = r == 1u ? 1080u : 720u;
    return boot_rh && boot_rh < m ? boot_rh : m;
}

struct vr_state {
    bool on;       /* the rule wants the member held (render below 1440p, switch not set) */
    bool wrote;    /* we wrote the 1 (so we may put the 0 back) */
    bool said_odd; /* a value that is not a bool was said once */
    /* i16b (vr_step_fg) */
    bool deferred;     /* the ON edge waits: Frame gen's first build was still open when it came (nothing written) */
    bool ready_seen;   /* while deferred: the build was seen done, at ready_ms */
    bool said_wait;    /* while deferred: VR_WAIT was said */
    uint64_t ready_ms;
};

enum { VR_NONE, VR_SET, VR_RESTORE, VR_ALREADY, VR_ODD, VR_KEPT, VR_DEFER, VR_WAIT, VR_DROP };

/* one step on the worker: target_on = the rule now, cur = the member's byte. Edge-triggered: nothing happens while
 * target_on does not change, so a value the player sets in the game's Graphics tab stays his. *write gets the byte to
 * store when the result is VR_SET or VR_RESTORE. */
static inline int vr_step(struct vr_state *s, bool target_on, uint8_t cur, uint8_t *write)
{
    if (target_on == s->on)
        return VR_NONE;
    s->on = target_on;
    if (target_on)
    {
        s->wrote = false;
        if (cur == 0u)
        {
            s->wrote = true;
            *write = 1u;
            return VR_SET;
        }
        if (cur == 1u)
            return VR_ALREADY;
        if (s->said_odd)
            return VR_NONE;
        s->said_odd = true;
        return VR_ODD;
    }
    const bool ours = s->wrote;
    s->wrote = false;
    if (ours && cur == 1u)
    {
        *write = 0u;
        return VR_RESTORE;
    }
    return ours ? VR_KEPT : VR_NONE; /* VR_KEPT: ours, but the player changed it since - left as he set it */
}

static inline void vr_defer_end(struct vr_state *s)
{
    s->deferred = s->ready_seen = s->said_wait = false;
    s->ready_ms = 0;
}

/* i16b: vr_step behind Frame gen's first build. fg_open = that build (LSFG / FSR3) is still to come or running;
 * reset_next = this poll asks for a render reset, none open (the write goes in right before it); now_ms = any clock.
 *   - the ON edge with fg_open: VR_DEFER, nothing written (said once)
 *   - deferred: nothing while fg_open (a reset asked then overlaps the build: still nothing); once the build is done, the
 *     edge goes in at the first poll with reset_next (vr_step's result: VR_SET, VR_ALREADY, VR_ODD); VR_WAIT once, still
 *     deferred, if VR_WAIT_MS go by after the build with no such poll (no reset is forced); the OFF edge: VR_DROP
 *   - everything else (Frame gen OFF, or its build done before the edge): vr_step at once, as before */
static inline int vr_step_fg(struct vr_state *s, bool target_on, bool fg_open, bool reset_next, uint64_t now_ms,
                             uint8_t cur, uint8_t *write)
{
    if (s->deferred)
    {
        if (!target_on)
        {
            vr_defer_end(s);
            return VR_DROP;
        }
        if (fg_open)
        {
            s->ready_seen = false;
            return VR_NONE;
        }
        if (!reset_next)
        {
            if (!s->ready_seen)
            {
                s->ready_seen = true;
                s->ready_ms = now_ms;
            }
            if (!s->said_wait && now_ms - s->ready_ms >= VR_WAIT_MS)
            {
                s->said_wait = true;
                return VR_WAIT;
            }
            return VR_NONE;
        }
        vr_defer_end(s);
        return vr_step(s, true, cur, write); /* s->on is still false: the ON edge now */
    }
    if (target_on && !s->on && fg_open)
    {
        vr_defer_end(s);
        s->deferred = true;
        return VR_DEFER;
    }
    return vr_step(s, target_on, cur, write);
}

/* the rule holds the member now with our own 1 (gfxset's "in effect" check leaves it alone then) */
static inline bool vr_holds(const struct vr_state *s) { return s->on && s->wrote; }
