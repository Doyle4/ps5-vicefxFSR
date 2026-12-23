/* f4t_pick.h - F4t (ps5-fsr4-lite/THIET-KE-F4T-LSFG.md): the pure rules of LSFG 3.1 beside FSR4, kept apart from the
 * console code (fsr4/fsr4_f4t.inc, fsr4_f4s.inc) so that fsr4/tests/f4t_pick_test.cpp runs them on x86-64:
 *   - f4t_flow_pick: the flow scale at the build (0.5; /data/viceFx/ps5-fg-f4t-flow38 0.375; the menu's flow75 / flow100 files
 *     do not fit beside FSR4 and are passed over);
 *   - f4t_chain_bytes: the chain's images for a frame and a flow scale - the performance set's 150 images (lsfg_mipmaps,
 *     lsfg_alpha, lsfg_beta, lsfg_gamma, lsfg_delta) and the 1x1 black one; the frames are borrowed (patch_lsfg_diet.py);
 *   - f4t_placed, f4t_leak: the placed YES / NO verdict of a build and the kernel's memory not given back (design 1.1);
 *   - f4t_build_room, f4t_compile_stop: the memory a build needs to start, and the budget that stops it before a compile
 *     (2026-12-14, after the first console run closed the game in the middle of the build);
 *   - f4t_guard: the crash markers found at launch (design 4.4);
 *   - f4t_can, f4t_target: whether LSFG can record a block (shown or dry) and through which views (8-bit / 10-bit);
 *   - f4t_pick: the generator of the block about to be recorded - f4s_block_gen's rule (fsr4_f4s.inc as of 6c716a8)
 *     with LSFG beside FSR3, the same rule to the value while LSFG is not offered (design 4.3);
 *   - f4t_reset_due: LSFG's history starts again (design 2.2 step 1);
 *   - f4t_scene_restart / _hold: no generated frame across a menu's end or a camera cut;
 *   - f4t_menu_state: the Generator row's LSFG help (F4S_MS_* values, as FSR3's, and two of LSFG's own);
 *   - f4t_verdict: the dry measure's verdict (design 3.3).
 * No console header, no globals. */
#pragma once

#include <stdint.h>

/* ---- the generators of a block (fsr4_f4s.inc's F4S_GEN_*: the same numbers; the old four never change) */
enum
{
    F4T_GEN_MOTION = 0,
    F4T_GEN_FSR3 = 1,      /* the measure's FSR3 window: dry */
    F4T_GEN_FSR3_NOOF = 2, /* ... without optical flow: dry */
    F4T_GEN_FSR3_LIVE = 3, /* the Generator row's FSR3, shown */
    F4T_GEN_LSFG = 4,      /* F4t: the measure's LSFG window: dry */
    F4T_GEN_LSFG_LIVE = 5  /* F4t: the Generator row's LSFG, shown */
};
static inline bool f4t_gen_is_fsr3(int g)
{
    return g == F4T_GEN_FSR3 || g == F4T_GEN_FSR3_NOOF || g == F4T_GEN_FSR3_LIVE;
}
static inline bool f4t_gen_is_lsfg(int g)
{
    return g == F4T_GEN_LSFG || g == F4T_GEN_LSFG_LIVE;
}
/* the measure's dry windows: written, never shown */
static inline bool f4t_gen_is_dry(int g)
{
    return g == F4T_GEN_FSR3 || g == F4T_GEN_FSR3_NOOF || g == F4T_GEN_LSFG;
}
/* the status line's eng= (g_f4s_eng): 0 MOTION (mvfg), 1 FSR3, 2 LSFG - what the SHOWN frames come from */
static inline int f4t_eng(int g)
{
    return g == F4T_GEN_FSR3_LIVE ? 1 : g == F4T_GEN_LSFG_LIVE ? 2 : 0;
}

/* ---- memory (design 1.1) */
#define F4T_KFREE_NEED (32ull << 20) /* the kernel's free memory a build wants: FSR3's 24 + 8 for Lossless.dll read whole */
/* 2026-12-14: on a base PS5 (no flip-hook pool) the driver maps each pipeline's code from the kernel, a whole number of
 * 16 KiB pages: LSFG's 76 pipelines, 6-18 KB of code each, take ~1.2-2.4 MiB and keep it while the chain lives; and the
 * heap's hold (below) may take up to F4T_HOLD_BUDGET for good. The first console run never reached these checks; with
 * the old 1 / 2 MiB a good build would have read placed NO / LEAK there */
#define F4T_CODE_ROOM (3ull << 20)   /* the pipelines' code */
#define F4T_HOLD_BUDGET (2ull << 20) /* new heap chunks while the build holds the heap (heap.cpp lsfg_heap_hold) */
#define F4T_KDROP_BUILD ((1ull << 20) + F4T_CODE_ROOM + F4T_HOLD_BUDGET) /* the build stops past this (6 MiB) */
#define F4T_KDROP_MAX F4T_KDROP_BUILD /* placed YES: the kernel's free memory down by at most this */
#define F4T_LEAK_MIB ((2ull << 20) + F4T_CODE_ROOM + F4T_HOLD_BUDGET) /* LEAK: not back within this after the build */

/* the flow scale (read once, at the build): 0.5, or 0.375 with /data/viceFx/ps5-fg-f4t-flow38. The menu's flow75 / flow100
 * (LSFG's own rows in the builds without FSR4) do not fit beside FSR4 (76.9 and 136.7 MiB): passed over, *ignored names
 * the file for the log line (nullptr: none there) */
#define F4T_FLOW_DEFAULT 0.5f
#define F4T_FLOW_SMALL 0.375f
static inline float f4t_flow_pick(bool flow38, bool flow75, bool flow100, const char **ignored)
{
    if (ignored)
        *ignored = flow100 ? "/data/viceFx/ps5-fg-flow100" : flow75 ? "/data/viceFx/ps5-fg-flow75" : nullptr;
    return flow38 ? F4T_FLOW_SMALL : F4T_FLOW_DEFAULT;
}

/* the chain's images (the performance set; lsfg-vk as patched: frames borrowed, the flow images R32_SFLOAT on ps5vk) */
struct f4t_chain_size
{
    uint32_t images;  /* with memory: 150 + the 1x1 black one */
    uint64_t bytes;   /* w x h x bytes per pixel of each, summed */
    uint64_t rounded; /* each one rounded up to 64 KiB (the console's own sizes are not measured: the placed line says) */
    uint64_t largest; /* the largest one */
    uint32_t fw, fh;  /* the flow extent (mip level 0) */
};
static inline void f4t_cs_add(f4t_chain_size &c, uint32_t w, uint32_t h, uint32_t bpp)
{
    w = w ? w : 1u; /* lsfg-vk makes every image at least 1x1 */
    h = h ? h : 1u;
    const uint64_t b = (uint64_t)w * h * bpp;
    c.images++;
    c.bytes += b;
    c.rounded += (b + 65535u) / 65536u * 65536u;
    if (b > c.largest)
        c.largest = b;
}
/* flow_bpp: 4 with the flow images in R32_SFLOAT (ps5vk takes no R8_UNORM storage image), 1 in R8_UNORM */
static inline f4t_chain_size f4t_chain_bytes(uint32_t w, uint32_t h, float flow, uint32_t flow_bpp)
{
    enum
    {
        MIPS = 7,        /* LSFG_MIP_LEVELS */
        HIST = 3,        /* LSFG_HISTORY_SLOTS */
        BETA_OUT = 6,    /* LSFG_BETA_OUTPUTS */
        GAMMA_TEMPS = 3, /* LSFG_GAMMA_TEMPS */
        DELTA_TEMPS = 3, /* LSFG_DELTA_TEMPS */
        DELTAS = 3,      /* LSFG_DELTA_INSTANCES */
        FIRST_DELTA = 4, /* lsfg_chain.cpp FIRST_DELTA_LEVEL */
        RGBA8 = 4,       /* LSFG_DEFAULT_FORMAT */
        RGBA16F = 8      /* LSFG_MOTION_FORMAT */
    };
    f4t_chain_size c = {};
    /* lsfg_mipmaps.cpp: flow_extent = (u32)(input * flow_scale), at least 1; level i = flow >> i */
    const uint32_t fw0 = (uint32_t)((float)w * flow), fh0 = (uint32_t)((float)h * flow);
    c.fw = fw0 ? fw0 : 1u;
    c.fh = fh0 ? fh0 : 1u;
    uint32_t mw[MIPS], mh[MIPS];
    for (int i = 0; i < MIPS; i++)
    {
        mw[i] = c.fw >> i;
        mh[i] = c.fh >> i;
        f4t_cs_add(c, mw[i], mh[i], flow_bpp);
    }
    /* lsfg_alpha.cpp: per level, half = (x + 1) >> 1 of the mip level (at least 1), quarter = half of that; temp1, temp2
     * at half, temp3[2] + out[3][2] at quarter, RGBA8 */
    uint32_t qw[MIPS], qh[MIPS];
    for (int i = 0; i < MIPS; i++)
    {
        const uint32_t iw = mw[i] ? mw[i] : 1u, ih = mh[i] ? mh[i] : 1u;
        const uint32_t hw = (iw + 1u) >> 1, hh = (ih + 1u) >> 1;
        qw[i] = (hw + 1u) >> 1;
        qh[i] = (hh + 1u) >> 1;
        f4t_cs_add(c, hw, hh, RGBA8);
        f4t_cs_add(c, hw, hh, RGBA8);
        for (int k = 0; k < 2 * (1 + HIST); k++)
            f4t_cs_add(c, qw[i], qh[i], RGBA8);
    }
    /* lsfg_beta.cpp: at alpha level 0's quarter, temp1[2] + temp2[2] RGBA8, out level i = that >> i in the flow format */
    for (int k = 0; k < 4; k++)
        f4t_cs_add(c, qw[0], qh[0], RGBA8);
    for (int i = 0; i < BETA_OUT; i++)
        f4t_cs_add(c, qw[0] >> i, qh[0] >> i, flow_bpp);
    /* lsfg_gamma.cpp: gamma i reads alpha level MIPS - 1 - i: 3 + 2 RGBA8 temps and its RGBA16F output;
     * lsfg_delta.cpp: from gamma FIRST_DELTA on, at the same level: 3 + 2 RGBA8 temps, two RGBA16F outputs */
    for (int i = 0; i < MIPS; i++)
    {
        const int lv = MIPS - 1 - i;
        for (int k = 0; k < GAMMA_TEMPS + 2; k++)
            f4t_cs_add(c, qw[lv], qh[lv], RGBA8);
        f4t_cs_add(c, qw[lv], qh[lv], RGBA16F);
        if (i >= FIRST_DELTA && i - FIRST_DELTA < DELTAS)
        {
            for (int k = 0; k < DELTA_TEMPS + 2; k++)
                f4t_cs_add(c, qw[lv], qh[lv], RGBA8);
            f4t_cs_add(c, qw[lv], qh[lv], RGBA16F);
            f4t_cs_add(c, qw[lv], qh[lv], RGBA16F);
        }
    }
    f4t_cs_add(c, 1u, 1u, RGBA8); /* lsfg_chain.cpp: the black 1x1 image */
    return c;
}

/* the placement verdict (design 1.1 rung 1, 3.2): YES only when every image and buffer of the chain was made inside the
 * blocks held (none refused), the allocator has the same blocks, and the kernel's free memory went down by at most
 * F4T_KDROP_MAX (the chain's descriptor pool is the driver's, not the blocks') */
enum
{
    F4T_PLACED_YES = 0,
    F4T_PLACED_REFUSED = 1, /* an image or buffer did not fit in the blocks */
    F4T_PLACED_NEWBLOCK = 2,
    F4T_PLACED_KERNEL = 3, /* the kernel's free memory went down more than F4T_KDROP_MAX */
    F4T_PLACED_NOTHING = 4 /* the chain did not come up (nothing made) */
};
static inline int f4t_placed(uint32_t made, uint32_t refused, uint64_t kfree0, uint64_t kfree1, uint32_t blocks0,
                             uint32_t blocks1)
{
    if (refused != 0u)
        return F4T_PLACED_REFUSED;
    if (made == 0u)
        return F4T_PLACED_NOTHING;
    if (blocks1 != blocks0)
        return F4T_PLACED_NEWBLOCK;
    if (kfree1 + F4T_KDROP_MAX < kfree0)
        return F4T_PLACED_KERNEL;
    return F4T_PLACED_YES;
}
/* the build did not give the kernel its memory back (Lossless.dll read whole, the SPIR-V, the driver's pipelines):
 * before -> after the build down by more than F4T_LEAK_MIB. The measure still runs (that is the number wanted), LSFG
 * is never shown this session */
static inline bool f4t_leak(uint64_t kfree_before, uint64_t kfree_after)
{
    return kfree_after + F4T_LEAK_MIB < kfree_before;
}

/* ---- the crash markers at launch (design 4.4) ----
 * building: /data/viceFx/ps5-fg-f4t-building (the last build did not finish); dryrun: -dryrun (the last session stopped inside
 * an LSFG dry window); live: -live (the last session stopped in its first 300 shown LSFG blocks); mkdir_ok: the build's
 * marker can be made (else nothing runs without its crash guard) */
struct f4t_guard_out
{
    bool clear_flag; /* /data/viceFx/ps5-fg-lsfg goes, the Generator row back to MOTION */
    bool measure;    /* the dry measure may run this session (with /data/viceFx/ps5-fg-f4t-ms) */
    bool build;      /* LSFG may be built this session */
    bool show;       /* LSFG may be shown this session (with /data/viceFx/ps5-fg-f4t-on) */
    const char *why; /* nullptr: no marker */
};
static inline f4t_guard_out f4t_guard(bool building, bool dryrun, bool live, bool mkdir_ok)
{
    f4t_guard_out o = {false, true, true, true, nullptr};
    if (building || live)
        o.clear_flag = true; /* the flag with Keep after restart would bring the same crash back */
    if (building)
        o.why = "the last build did not finish";
    else if (live)
        o.why = "the last session stopped in its first 300 shown LSFG blocks";
    else if (dryrun)
        o.why = "the last session stopped inside an LSFG dry window";
    else if (!mkdir_ok)
        o.why = "not built without its crash guard (the marker cannot be made)";
    if (o.why)
        o.measure = o.build = o.show = false;
    return o;
}

/* ---- can LSFG record this block ----
 * dry: the measure's window (written, never shown) - the colours do not count there; shown: the Generator row's */
struct f4t_can_in
{
    bool built;    /* built and placed YES this session */
    bool leak;     /* the build did not give the kernel back its memory (never shown) */
    bool diet;     /* g_f4q_diet */
    bool fg_on, fg_ready;
    bool fg_copy;  /* the real frame written through (no trusted format yet, generation blocked) */
    bool hdr;      /* 10-bit display buffers */
    bool views_ok; /* the 10-bit views' words (P, the output) are usable */
    bool out4k;    /* FSR4's chain outputs 4K now */
    bool allow4k;  /* /data/viceFx/ps5-fg-f4t-4k (after the T2 gate's GO both) */
};
static inline bool f4t_can(const f4t_can_in &i, bool dry)
{
    if (!i.built || !i.diet || !i.fg_on || !i.fg_ready || i.fg_copy)
        return false;
    if (dry)
        return true;
    return !i.leak && (!i.hdr || i.views_ok) && (!i.out4k || i.allow4k);
}
/* the view set a block records through: 1 - the game's frame, P and the output with format word 50 (2_10_10_10, through
 * raw views) in HDR with usable views, or word 56 with /data/viceFx/ps5-fg-f4t-rawcheck on 8-bit buffers (LSFG must look
 * exactly as through target 0); 0 - P's and the output's own views, the game's frame with word 56 */
static inline uint32_t f4t_target(bool hdr, bool views_ok, bool rawcheck)
{
    return views_ok && (hdr || rawcheck) ? 1u : 0u;
}

/* ---- the generator of a block (design 4.3; fsr4_f4s.inc f4s_block_gen) ----
 * gens: the generated frames the worker asks of this block (0: none). win_gen: the measure's window while it runs
 * (F4T_GEN_*), -1 otherwise. freezing: the measure's freeze capture holds Frame gen. row: the Generator row (0 MOTION,
 * 1 LSFG, 2 FSR3 - menu_draw.h GEN_*). fsr3_can: FSR3 could record it; lsfg_offered: /data/viceFx/ps5-fg-f4t-on in an LSFG
 * build; lsfg_can: LSFG could show it; lsfg_dry_can: LSFG could record it dry */
static inline int f4t_pick(uint32_t gens, int win_gen, bool freezing, int row, bool fsr3_can, bool lsfg_offered,
                           bool lsfg_can, bool lsfg_dry_can)
{
    if (gens == 0u)
        return F4T_GEN_MOTION;
    if (win_gen >= 0)
    {
        if (f4t_gen_is_fsr3(win_gen))
            return fsr3_can ? win_gen : F4T_GEN_MOTION;
        if (f4t_gen_is_lsfg(win_gen))
            return lsfg_dry_can ? win_gen : F4T_GEN_MOTION;
        return F4T_GEN_MOTION;
    }
    if (freezing)
        return F4T_GEN_MOTION;
    if (row == 2 && fsr3_can)
        return F4T_GEN_FSR3_LIVE;
    if (row == 1 && lsfg_offered && lsfg_can)
        return F4T_GEN_LSFG_LIVE;
    return F4T_GEN_MOTION;
}

/* ---- LSFG's history (design 2.2 step 1) ----
 * last_seq: the last block LSFG recorded (~0: none yet); prev_ok: block seq - 1 ran and copied frame seq - 1 into P
 * (loop_label_inline.inc g_f4q_prev_ok); target, last_target: the view set of this block and of that one (an HDR
 * change). Another generator in between (the measure's windows, the row) is a gap in seq. A reset costs two blocks
 * without a generated frame (count 0: nothing, count 1: the shared passes) */
static inline bool f4t_reset_due(uint64_t seq, uint64_t last_seq, bool prev_ok, uint32_t target, uint32_t last_target)
{
    return !prev_ok || last_seq == ~0ull || last_seq + 1u != seq || target != last_target;
}

/* ---- LSFG across a menu or a camera cut ----
 * A generated frame of block seq lies between the real frames seq - 1 and seq. The game's calls and cuts are counted
 * when the block is recorded: what they say may be about frame seq or, the game's render thread being ahead, about
 * frame seq + 1 already. MOTION and FSR3 ask both real frames' tags; LSFG asked this block only, so the first block
 * after a menu showed the menu's still picture blended into the live scene (all39u, 12-23: the pause screen in the
 * frame after it), and a cut counted one frame early let the pair across it through.
 * stale: this block is in a run without new motion (a menu); cut: a cut was counted in this block. hold: not shown;
 * restart (kept for the next block): LSFG's history starts again there, so the pair across the change - this block's or
 * the next one's - is never shown and nothing from before it stays in the flow's history. */
struct f4t_scene
{
    bool stale;   /* the last block's */
    bool restart; /* the next block starts the history again */
};
static inline bool f4t_scene_restart(f4t_scene *s) /* at the block's start: once */
{
    const bool r = s->restart;
    s->restart = false;
    return r;
}
static inline bool f4t_scene_hold(f4t_scene *s, bool stale, bool cut) /* once stale / cut are known */
{
    const bool resumed = s->stale && !stale;
    s->stale = stale;
    s->restart = cut || resumed;
    return stale || cut || resumed;
}

/* ---- the Generator row's LSFG help: menu_draw.h's F4S_MS_* values, then two of LSFG's own (menu_draw.h F4T_MS_*) */
enum
{
    F4T_MS_NONE = 0,   /* the row is not LSFG */
    F4T_MS_WAIT = 1,   /* built in a moment */
    F4T_MS_WAIT4K = 2, /* no room in the kernel to build it now */
    F4T_MS_LIVE = 3,
    F4T_MS_FAILED = 4,
    F4T_MS_OFF = 5,
    F4T_MS_4K = 6,  /* built, but held at Output 4K (no /data/viceFx/ps5-fg-f4t-4k) */
    F4T_MS_SDR = 7, /* built, but its 10-bit views are not usable: SDR only */
    F4T_MS_ALL = 8
};
/* want: the row is LSFG; build: 0 still to come, 1 built and placed, -1 failed / placed NO / LEAK, -2 not this session;
 * no_room: build 0 - the build waits for memory (f4t_build_room); build -1 - a budget stopped it (f4t_compile_stop):
 * both "no room ... restart the game"; held4k / hdr_nopath: built, but this block cannot show it */
static inline int f4t_menu_state(bool want, int build, bool no_room, bool held4k, bool hdr_nopath)
{
    if (!want)
        return F4T_MS_NONE;
    if (build == 1)
        return hdr_nopath ? F4T_MS_SDR : held4k ? F4T_MS_4K : F4T_MS_LIVE;
    if (build == -2)
        return F4T_MS_OFF;
    if (build == 0)
        return no_room ? F4T_MS_WAIT4K : F4T_MS_WAIT;
    return no_room ? F4T_MS_WAIT4K : F4T_MS_FAILED;
}

/* ---- the build's memory (2026-12-14: the first console run closed the game in the middle of the build) ----
 * Beside FSR4 on a base PS5 the kernel had 71.6 MiB free when LSFG was picked; the game closed after 62 of the 76
 * compiles, with no fault of ours caught. The module's heap takes 64 MiB chunks from the kernel when its own are full
 * (heap.cpp; one went that way in the same session while FSR4's teacher chain was built: 137.5 -> 73.5 MiB), and the
 * compile arena sends what it has no room for to the game's own heap: either leaves the game short. So the build starts
 * only with room for the compiler's 32 MiB stack in the heap's own chunks, runs with the heap held (no new chunk), and
 * before each compile stops at the first budget crossed - the chain is taken down, MOTION stays, the game runs on. */
#define F4T_STACK_NEED (32ull << 20) /* a freed heap block of the compiler's stack size (ps5vk_pipeline.c) */
enum
{
    F4T_ROOM_OK = 0,
    F4T_ROOM_KERNEL = 1, /* the kernel has less than F4T_KFREE_NEED free */
    F4T_ROOM_STACK = 2   /* the heap keeps no freed block of F4T_STACK_NEED: a compile would take a new 64 MiB chunk */
};
/* kfree: the kernel's free memory; stack_room: the heap's largest freed block (lsfg_heap_room) */
static inline int f4t_build_room(uint64_t kfree, uint64_t stack_room)
{
    if (kfree < F4T_KFREE_NEED)
        return F4T_ROOM_KERNEL;
    if (stack_room < F4T_STACK_NEED)
        return F4T_ROOM_STACK;
    return F4T_ROOM_OK;
}
enum
{
    F4T_STOP_NONE = 0,
    F4T_STOP_HEAP = 1,   /* the held heap refused a new chunk since the build started (the request went to the game's) */
    F4T_STOP_STACK = 2,  /* no freed block for the next compile's stack (the driver would fall back to a small stack) */
    F4T_STOP_ARENA = 3,  /* the compile arena sent requests to the game's heap since the build started */
    F4T_STOP_KERNEL = 4  /* the kernel's free memory down by more than F4T_KDROP_BUILD since the build started */
};
/* before each compile: *0 at the build's start, the others now */
static inline int f4t_compile_stop(uint64_t refused0, uint64_t refused, uint64_t stack_room, uint64_t arena_full0,
                                   uint64_t arena_full, uint64_t kfree0, uint64_t kfree)
{
    if (refused > refused0)
        return F4T_STOP_HEAP;
    if (stack_room < F4T_STACK_NEED)
        return F4T_STOP_STACK;
    if (arena_full > arena_full0)
        return F4T_STOP_ARENA;
    if (kfree + F4T_KDROP_BUILD < kfree0)
        return F4T_STOP_KERNEL;
    return F4T_STOP_NONE;
}
static inline const char *f4t_stop_name(int s)
{
    return s == F4T_STOP_HEAP    ? "the held heap refused a new chunk (a request went to the game's heap)"
           : s == F4T_STOP_STACK ? "the heap keeps no freed 32 MiB block for the compiler's stack"
           : s == F4T_STOP_ARENA ? "the compile arena sent requests to the game's heap"
           : s == F4T_STOP_KERNEL ? "the kernel's free memory went down past the build's budget"
                                  : "none";
}

/* ---- the dry measure's verdict (design 3.3) ----
 * avg: LSFG's block ms (the window's average); fps_lsfg / fps_motion: the real fps of the LSFG window and of MOTION's in
 * the same run (0: not measured); out4k: the run was at Output 4K; flow: the scale measured */
enum
{
    F4T_V_GO = 0,      /* <= 4 ms: GO at both outputs */
    F4T_V_1440 = 1,    /* 4..7 ms, or at 4K LSFG's real fps more than 1 under MOTION's: Output 1440P only */
    F4T_V_RETRY38 = 2, /* > 7 ms at flow 0.5: measure again with /data/viceFx/ps5-fg-f4t-flow38 */
    F4T_V_STOP = 3,    /* > 7 ms at flow 0.375: LSFG does not go into the FSR4 build */
    F4T_V_NA = 4       /* not measured */
};
static inline int f4t_verdict(double avg, double fps_lsfg, double fps_motion, bool out4k, float flow)
{
    if (avg <= 0.0)
        return F4T_V_NA;
    if (avg > 7.0)
        return flow > 0.4f ? F4T_V_RETRY38 : F4T_V_STOP;
    if (avg > 4.0)
        return F4T_V_1440;
    if (out4k && fps_lsfg > 0.0 && fps_motion > 0.0 && fps_lsfg < fps_motion - 1.0)
        return F4T_V_1440;
    return F4T_V_GO;
}
/* all20 (owner 12-16: with Frame gen OFF at launch the Generator row stepped MOTION <-> FSR3 only - LSFG came back
 * only after a launch with FSR3's Frame gen): one generator a session, the row picks the next launch's generator. So it
 * offers LSFG whenever LSFG is offered this session, or its switch is there (/data/viceFx/ps5-fg-f4t-on, no -off) and the crash
 * guard lets it be shown - also when f4t_start never ran (Frame gen OFF, or not built this session) */
static inline bool f4t_row_offer(bool offered_now, bool on, bool off, bool guard_show)
{
    return offered_now || (on && !off && guard_show);
}
static inline const char *f4t_verdict_name(int v)
{
    return v == F4T_V_GO        ? "GO both"
           : v == F4T_V_1440    ? "1440P only"
           : v == F4T_V_RETRY38 ? "retry flow 0.375 (/data/viceFx/ps5-fg-f4t-flow38)"
           : v == F4T_V_STOP    ? "STOP"
                                : "n/a";
}
