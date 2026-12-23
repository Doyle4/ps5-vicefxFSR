/* fsr4_f4t.inc - FSR4 fork, F4t (ps5-fsr4-lite/THIET-KE-F4T-LSFG.md, steps T0 + T1): Lossless Scaling's LSFG 3.1 as a
 * third generator beside FSR4 (MOTION / FSR3 / LSFG), built with G6_FSR4_LSFG=1 only - the owner's console, never a
 * release (its shaders are read from the owner's Lossless.dll at run time).
 *   - the chain: the performance set at flow 0.5 (/data/viceFx/ps5-fg-f4t-flow38: 0.375), x2, on F4q's diet store with BORROWED
 *     frames (patch_lsfg_diet.py): the current frame is the game's display buffer through g_f4q_gview, the previous one P,
 *     the generated frame goes to the store's output [0][0]. Its 150 images and buffers are placed inside the blocks the
 *     allocator holds already (NEVER_ALLOCATE on one host-visible type, as FSR3's - F4s); nothing from the kernel.
 *   - /data/viceFx/ps5-fg-f4t-ms at launch (T0, the dry measure lsfg-ms): LSFG is built on the worker right after Frame gen
 *     READY - before FSR3 and before Output 4K's reset (the 4K gate waits for it) - and F4s' measure runs its windows
 *     MOTION, LSFG, FSR3, MOTION again: LSFG's frames are written, never shown. Its numbers: the "F4s ms" line, the first
 *     blocks one by one, lsfg-ms.txt (300 lines) beside the frozen frame in /data/viceFx/ps5-fg-compare/<stamp>-f4t/.
 *   - /data/viceFx/ps5-fg-f4t-on at launch (T1): the Generator row has LSFG (MOTION -> FSR3 -> LSFG). Picked, it is built once
 *     a session and SHOWN, one generated frame a real one; MOTION at once whenever it cannot run a block. Output 4K only
 *     with /data/viceFx/ps5-fg-f4t-4k (after the T2 gate's GO both).
 *   - /data/viceFx/ps5-fg-f4t-off: never built, the menu as without F4t. Crash guards: /data/viceFx/ps5-fg-f4t-building around the
 *     build, -dryrun around an LSFG window, -live over the first 300 shown blocks (f4t_guard).
 *   - 10-bit (HDR): the game's frame, P and the output read / written with format word 50 (2_10_10_10) through raw views
 *     around the LSFG dispatches of a block; the two slots come from g_mv_views[0..1] (taken out of the driver's table,
 *     every user of theirs sets their words again before its own dispatches) and are given back before the copy into P.
 *     /data/viceFx/ps5-fg-f4t-rawcheck: the same path in SDR with word 56 (must look exactly as without it).
 *   - the character Guard (issue 29, 12-23): the plain path runs it after LSFG's passes (mvfg.inc lsfg_guard_record), this
 *     one did not, and her head and shoulders wobbled when the camera turned. An LSFG session now also builds the
 *     motion snapshot, the keys buffer and passes 0 and 9 (70.1 MiB in the Frame gen pool with the UI masks, only when the game keeps
 *     F5_GUARD_KEEP with them: f5_pick.h) and each block runs them between LSFG's passes and the copy into P (mvfg.inc
 *     lsfg_guard_diet). Live: /data/viceFx/ps5-fg-noguard, /data/viceFx/ps5-fg-noheadfix, as on the plain path. The legacy
 *     layout (MOTION built beside LSFG) has no Guard. /data/viceFx/ps5-fg-f4t-guard-off at launch: nothing of it is
 *     built, LSFG as before.
 *   - the exact UI masks and the LSFG check (12-23, mvfg.comp pass 14): in a fast turn LSFG carried the money away with
 *     the wall and drew lines twice. An LSFG session builds MOTION's UI masks too (6.8 MiB, pass 11 and pass 7's
 *     self-check), and after the Guard each generated frame gets its still UI back from the real frame, and the pixels
 *     that fit neither real frame replaced. Live: /data/viceFx/ps5-fg-nouimask (all of it),
 *     /data/viceFx/ps5-fg-nolsfgcheck (the scene's part), /data/viceFx/ps5-fg-uimaskdebug (what it changed, tinted).
 *   - x3 / x4 (issue 29): an LSFG session asked for the x3 / x4 layout (Frame gen ON X3 / ON X4, the Multiplier row: FSR3's
 *     switches) has two / three outputs by generation (f5_pick.h F5_TIER_LSFG_X3 / _X4; 32 MiB each, Output held at
 *     1440P as FSR3's). A block runs LSFG's shared passes once and its generation passes once a generated frame, each at
 *     its own time (thirds, quarters) into its own output, then the Guard on all of them. How many, and the pacing, are
 *     FSR3's rules (f5_gens_cap, f5d_poll). The chain takes no more memory for it. The legacy layout stays x2.
 * Every line goes through f4s_log: the F4 log and the worker log (/data/viceFx/ps5-framegen-logs/ps5-worker.txt).
 * Included by loop_label_inline.inc after fsr4_f4s.inc. Everything here runs on the frame worker unless said otherwise. */

#if G6_FSR4_FG && G6_FSR4_LSFG
#if !G6_FSR3
#error "F4t needs G6_FSR3 (fsr4_f4s.inc's placement helpers)"
#endif
#include "f4t_pick.h"

/* the same numbers as fsr4_f4s.inc's F4S_GEN_* and menu_draw.h's F4S_MS_* / MD_F4T_MS_* (separate enums: compared as int) */
#define F4T_SAME(a, b) ((int)(a) == (int)(b))
static_assert(F4T_SAME(F4T_GEN_MOTION, F4S_GEN_MOTION) && F4T_SAME(F4T_GEN_FSR3, F4S_GEN_FSR3) &&
                  F4T_SAME(F4T_GEN_FSR3_NOOF, F4S_GEN_FSR3_NOOF) && F4T_SAME(F4T_GEN_FSR3_LIVE, F4S_GEN_FSR3_LIVE) &&
                  F4T_SAME(F4T_GEN_LSFG, F4S_GEN_LSFG) && F4T_SAME(F4T_GEN_LSFG_LIVE, F4S_GEN_LSFG_LIVE),
              "f4t_pick.h's generators are fsr4_f4s.inc's");
static_assert(F4T_SAME(F4T_MS_NONE, F4S_MS_NONE) && F4T_SAME(F4T_MS_WAIT, F4S_MS_WAIT) &&
                  F4T_SAME(F4T_MS_WAIT4K, F4S_MS_WAIT4K) && F4T_SAME(F4T_MS_LIVE, F4S_MS_LIVE) &&
                  F4T_SAME(F4T_MS_FAILED, F4S_MS_FAILED) && F4T_SAME(F4T_MS_OFF, F4S_MS_OFF) &&
                  F4T_SAME(F4T_MS_4K, MD_F4T_MS_4K) && F4T_SAME(F4T_MS_SDR, MD_F4T_MS_SDR) &&
                  F4T_SAME(F4T_MS_ALL, MD_F4T_MS_COUNT),
              "f4t_pick.h's menu states are menu_draw.h's");

#define F4T_TAG "F4t (LSFG beside FSR4)" /* build-f1-wsl.sh looks for it in vk.bin */
#define F4T_FLAG_MS "/data/viceFx/ps5-fg-f4t-ms"
#define F4T_FLAG_ON "/data/viceFx/ps5-fg-f4t-on"
#define F4T_FLAG_OFF "/data/viceFx/ps5-fg-f4t-off"
#define F4T_FLAG_4K "/data/viceFx/ps5-fg-f4t-4k" /* F8: not needed any more - the 4K layout is the default */
#define F4T_FLAG_NO4K "/data/viceFx/ps5-fg-f4t-no4k" /* F8: an LSFG session holds Output at 1440P (the old default) */
#define F4T_FLAG_FLOW38 "/data/viceFx/ps5-fg-f4t-flow38"
#define F4T_FLAG_RAWCHECK "/data/viceFx/ps5-fg-f4t-rawcheck"
#define F4T_FLAG_GUARD_OFF "/data/viceFx/ps5-fg-f4t-guard-off" /* issue 29: the Guard's parts are not built (at launch) */
#define F4T_BUILDING "/data/viceFx/ps5-fg-f4t-building"
#define F4T_DRYRUN "/data/viceFx/ps5-fg-f4t-dryrun"
#define F4T_LIVE "/data/viceFx/ps5-fg-f4t-live"
#define F4T_LSFG_FLAG "/data/viceFx/ps5-fg-lsfg" /* the Generator row's LSFG (menu.inc flag "lsfg") */
#define F4T_LIVE_BLOCKS 300u              /* -live goes once this many shown LSFG blocks have run */
#define F4T_FIRST_MS 16u                  /* the first active blocks of a window / of LSFG ON, one line each */
static_assert(F5_GUARD_BUILD_ROOM == F4T_KFREE_NEED, "f5_pick.h keeps LSFG's build its room beside the Guard");

static struct
{
    bool started;  /* f4t_start has read the switches (atomic) */
    bool ms;       /* F4T_FLAG_MS at launch, the guard lets it */
    bool offered;  /* F4T_FLAG_ON at launch, the guard lets it (atomic: the menu reads it) */
    bool want0;    /* offered and the row LSFG at launch: built at once, Output 4K waits */
    bool allow4k;  /* F4T_FLAG_4K */
    bool rawcheck; /* F4T_FLAG_RAWCHECK */
    int build;     /* 0 still to come, 1 built and placed, -1 unavailable, -2 not this session */
    bool leak;     /* the build did not give the kernel back its memory: measured, never shown */
    bool views_ok; /* the 10-bit words of P and the output are usable */
    bool gate_gave_up;
    bool live;      /* the last block with a generated frame asked was LSFG's, shown (the "live:" lines) */
    bool off_logged;
    uint64_t t_first;
    uint64_t reset_t0; /* F8.3: when the build first waited for an open game reset (0: none open) */
    char wait_said[120];
    float flow;
    /* the build's placement (lsfg_alloc_typebits / lsfg_alloc_note: lsfg_vk.cpp's makers, while it runs) */
    uint32_t typebits, type, blocks0, ntypes, made_img, made_buf, refused;
    uint64_t made_bytes, largest, kfree0, unused0;
    /* the views; the outputs by generation (one; x3 / x4: two / three) */
    VkImageView pview, oview[3];
    uintptr_t paddr, oaddr[3];
    uint32_t outs;
    /* the blocks */
    uint64_t last_seq;
    uint32_t last_target;
    uint64_t calls_seen, cuts_seen;
    uint32_t zero_run;
    f4t_scene scene;      /* a menu's end, a cut: held back, then the history starts again (f4t_pick.h) */
    uint64_t scene_restarts;
    uint64_t blocks, generated, resets, held_back, slot_errors, guarded;
    uint64_t by_count[3]; /* the blocks that made one, two, three */
    uint32_t first_said, ms_said;
    bool slots_bad; /* a block did not give its raw-view slots back: LSFG off this session */
    bool no_room;   /* the build stopped at one of its memory budgets (g_f4t_bc): "no room", not "failed" */
    /* the -live marker */
    bool live_marker, live_done;
    uint32_t live_shown;
    uint64_t live_end_seq;
} g_f4t = {};
static volatile int g_f4t_menu = -1; /* the Generator row's LSFG help (F4T_MS_*), -1: LSFG not offered */

/* ================================================================ the build's memory (2026-12-14, f4t_pick.h)
 * heap.cpp: the hold while the chain is built, and what the module's heap keeps */
extern "C" void lsfg_heap_hold(int on, size_t budget);
extern "C" void lsfg_heap_hold_stats(unsigned long long *refused, size_t *largest, size_t *taken);
extern "C" size_t lsfg_heap_room(size_t *tail, int *chunks);
static struct
{
    bool on;           /* the chain is being built (AttachDietChain), the heap held */
    int stop;          /* F4T_STOP_*: the budget that stopped it */
    uint32_t compiles; /* compiles checked so far */
    uint64_t t0, kfree0;
    unsigned long long refused0, full0;
    char why[200];
} g_f4t_bc = {};
/* one line: the kernel, the module's heap, the compile arena - written at once (a build that closes the game leaves its
 * last numbers behind) */
static void f4t_heap_line(const char *what)
{
    size_t tail = 0, largest = 0, taken = 0;
    int chunks = 0;
    const size_t room = lsfg_heap_room(&tail, &chunks);
    unsigned long long refused = 0;
    lsfg_heap_hold_stats(&refused, &largest, &taken);
    size_t a_size = 0, a_cut = 0, a_live = 0, a_peak = 0;
    unsigned long long a_allocs = 0, a_full = 0;
    lsfg_heap_arena_stats(&a_size, &a_cut, &a_live, &a_peak, &a_allocs, &a_full);
    const uint64_t k = f4q_kfree();
    size_t m_peak = 0, m_asked = 0, m_ext = 0, m_ext_peak = 0, m_free = 0;
    int m_taken = 0;
    unsigned long long m_bad = 0;
    lsfg_heap_arena_more(&m_peak, &m_asked, &m_ext, &m_ext_peak, &m_taken, &m_free, &m_bad);
    f4s_log("F4t: %s: kernel free %.1f MiB | module heap %d chunks, largest freed block %.1f MiB, largest chunk end %.1f MiB, "
            "held: %llu refused (largest %zu bytes), %.1f MiB taken | arena high water %zu of %zu KiB, %zu KiB live, "
            "extensions %zu KiB, %llu requests without room\n",
            what, f4s_mib(k), chunks, f4s_mib(room), f4s_mib(tail), refused, largest, f4s_mib(taken), a_cut >> 10,
            a_size >> 10, a_live >> 10, m_ext >> 10, a_full);
}
/* lsfg_common.cpp (patch_lsfg_diet.py), before each compile of the chain: null - go on; else why the build stops
 * (the device fails with it: no pass after it makes anything, AttachDietChain takes the chain down) */
extern "C" const char *lsfg_f4t_compile_check(void)
{
    if (!g_f4t_bc.on)
        return nullptr;
    if (g_f4t_bc.stop != F4T_STOP_NONE)
        return g_f4t_bc.why;
    unsigned long long refused = 0;
    size_t largest = 0, taken = 0;
    lsfg_heap_hold_stats(&refused, &largest, &taken);
    const size_t room = lsfg_heap_room(nullptr, nullptr);
    size_t a_size = 0, a_cut = 0, a_live = 0, a_peak = 0;
    unsigned long long a_allocs = 0, a_full = 0;
    lsfg_heap_arena_stats(&a_size, &a_cut, &a_live, &a_peak, &a_allocs, &a_full);
    const uint64_t k = f4q_kfree();
    const int st = f4t_compile_stop(g_f4t_bc.refused0, refused, room, g_f4t_bc.full0, a_full, g_f4t_bc.kfree0, k);
    const uint32_t n = ++g_f4t_bc.compiles;
    if (st != F4T_STOP_NONE || n == 1u || n % 4u == 0u) /* 19 lines over 76 compiles */
    {
        char what[64];
        snprintf(what, sizeof(what), "before compile %u (%llu ms)", n,
                 (unsigned long long)(TSC_NS(g_f4t_bc.t0, tsc()) / 1000000ull));
        f4t_heap_line(what);
    }
    if (st == F4T_STOP_NONE)
        return nullptr;
    g_f4t_bc.stop = st;
    snprintf(g_f4t_bc.why, sizeof(g_f4t_bc.why), "the LSFG build stopped before compile %u - %s (kernel free %.1f -> %.1f MiB)",
             n, f4t_stop_name(st), f4s_mib(g_f4t_bc.kfree0), f4s_mib(k));
    f4s_log("F4t: %s - the chain is taken down, %s, the game runs on\n", g_f4t_bc.why,
            g_fg_nomotion ? "real frames only (no MOTION this session)" : "MOTION stays");
    return g_f4t_bc.why;
}

/* ================================================================ lsfg_vk.cpp's placement hooks (patch_lsfg_diet.py) */
extern "C" uint32_t lsfg_alloc_typebits(void)
{
    return g_f4t.typebits;
}
extern "C" void lsfg_alloc_note(VmaAllocator allocator, VmaAllocation allocation, int ok, int image)
{
    if (!ok || allocation == VK_NULL_HANDLE)
    {
        g_f4t.refused++;
        return;
    }
    VmaAllocationInfo info = {};
    vmaGetAllocationInfo(allocator, allocation, &info);
    if (image)
        g_f4t.made_img++;
    else
        g_f4t.made_buf++;
    g_f4t.made_bytes += info.size;
    if (info.size > g_f4t.largest)
        g_f4t.largest = info.size;
}

/* ================================================================ what fsr4_f4s.inc and menu.inc ask */
static bool f4t_ms_on(void)
{
    return __atomic_load_n(&g_f4t.started, __ATOMIC_ACQUIRE) && g_f4t.ms;
}
static bool f4t_offered_now(void)
{
    return __atomic_load_n(&g_f4t.started, __ATOMIC_ACQUIRE) && __atomic_load_n(&g_f4t.offered, __ATOMIC_ACQUIRE);
}
/* F8: LSFG is offered by default - what /data/viceFx/ps5-fg-f4t-on (F4T_FLAG_ON) used to switch on; F4T_FLAG_OFF takes it away */
static bool f4t_on_switch(void)
{
    return true;
}
static bool f4t_offered(void) /* menu.inc: the Generator row steps through LSFG (for the next launch: f4t_row_offer) */
{
    if (f4t_offered_now())
        return true;
    struct stat st;
    const f4t_guard_out gd =
        f4t_guard(stat(F4T_BUILDING, &st) == 0, stat(F4T_DRYRUN, &st) == 0, stat(F4T_LIVE, &st) == 0, true);
    return f4t_row_offer(false, f4t_on_switch(), sw_on(F4T_FLAG_OFF), gd.show);
}
static int f4t_menu_gen(void) /* menu.inc -> md_state.f4t_gen */
{
    return __atomic_load_n(&g_f4t_menu, __ATOMIC_ACQUIRE);
}
/* the row is LSFG and LSFG is offered - F4W S2: this session's generator is LSFG (the legacy layout: the row's live
 * pick, f4o_pick_row) */
static bool f4t_want(void)
{
    return f4t_offered_now() && f4o_pick_row() == GEN_LSFG;
}
/* F4o (fsr4_f4s.inc): LSFG's chain is built and placed */
static bool f4t_built(void)
{
    return g_f4t.build == 1;
}
/* F4o: the Generator row is LSFG at launch, for the layout (before f4t_start): its flag and the offer switch, less what
 * f4t_start's guard takes away */
static bool f4t_launch_pick(void)
{
    if (!sw_on(F4T_LSFG_FLAG) || !f4t_on_switch() || sw_on(F4T_FLAG_OFF))
        return false;
    struct stat st;
    const f4t_guard_out gd =
        f4t_guard(stat(F4T_BUILDING, &st) == 0, stat(F4T_DRYRUN, &st) == 0, stat(F4T_LIVE, &st) == 0, true);
    return gd.show;
}
static bool f4t_ok(void)
{
    return g_f4t.build == 1 && g_backend && g_backend->DietChainReady() && !g_f4t.slots_bad;
}
static f4t_can_in f4t_can_state(void)
{
    f4t_can_in c = {};
    c.built = f4t_ok();
    c.leak = g_f4t.leak;
    c.diet = g_f4q_diet;
    /* F4W S3: without MOTION (an LSFG session) Frame gen runs when the store's path is up: g_fg_on / g_fg_ready are
     * MOTION's own there, never set */
    c.fg_on = g_fg_nomotion ? __atomic_load_n(&g_f4fg_on, __ATOMIC_ACQUIRE) : g_fg_on;
    c.fg_ready = g_fg_nomotion ? g_fg_store_ready : g_fg_ready;
    c.fg_copy = g_fg_copy;
    c.hdr = g_fg_hdr;
    c.views_ok = g_f4t.views_ok;
    c.out4k = f5_out_4k();
    c.allow4k = g_f4t.allow4k;
    return c;
}
static bool f4t_can_now(bool dry)
{
    return f4t_can(f4t_can_state(), dry);
}
/* issue 29, x3 / x4: this session's generator is LSFG and it is built - g_f5_x3_ready / g_f5_x4_ready are then LSFG's
 * (f4t_multi_ready). Not once the hook could not put a block of three or four times the generation in the game's stream
 * (g_inline_cut_off). The legacy layout: never, they are FSR3's there */
static bool f4t_multi(void)
{
    return g_fg_nomotion && f4t_want() && f4t_ok() && !g_inline_cut_off;
}
/* why LSFG cannot show this block (the "live: ... off" line, the help) */
static const char *f4t_why_not(void)
{
    const f4t_can_in c = f4t_can_state();
    return f4o_pick_row() != GEN_LSFG            ? (g_f4o_live ? "the Generator row is not LSFG"
                                                               : "this session runs another generator (the row: next launch)")
           : g_f4t.build == 0                    ? "not built yet"
           : g_f4t.build != 1 || g_f4t.slots_bad ? "not built this session (the F4t lines say why)"
           : c.leak                              ? "the build did not give the kernel its memory back (LEAK)"
           : !c.diet || !c.fg_on || !c.fg_ready  ? "Frame gen is not running"
           : c.fg_copy                           ? "the real frame is written through"
           : c.hdr && !c.views_ok                ? "10-bit buffers and no usable 10-bit views: SDR only"
           : c.out4k && !c.allow4k               ? "Output 4K with " F4T_FLAG_NO4K
                                                 : "it cannot run this block";
}
/* the build is still to come at the session's start: FSR3's waits for it, and so does the measure */
static bool f4t_first(void)
{
    if (!__atomic_load_n(&g_f4t.started, __ATOMIC_ACQUIRE))
        return !sw_on(F4T_FLAG_OFF) && (sw_on(F4T_FLAG_MS) || (f4t_on_switch() && sw_on(F4T_LSFG_FLAG)));
    return (g_f4t.ms || g_f4t.want0) && g_f4t.build == 0 && !g_f4t.gate_gave_up;
}
static bool f4t_holds_4k(void)
{
    return f4t_first();
}
/* F8.5 (trainer.inc tr_quiet_publish): LSFG's build is still to come this session, with Frame gen asked for - with
 * Frame gen off the build never comes, and the Trainer's jump must not wait for it */
static bool f4t_build_to_come(void)
{
    return f4t_first() && sw_on(F4FG_FLAG);
}
/* i16b (upscale_live.inc ul_volres_poll): LSFG's first build of the session is still to come or running, with Frame
 * gen asked - as f4t_build_to_come, but past the 4K gate's 60 s too (the build can still come after the gate gives up) */
static bool f4t_build_open(void)
{
    if (!sw_on(F4FG_FLAG))
        return false;
    if (!__atomic_load_n(&g_f4t.started, __ATOMIC_ACQUIRE))
        return f4t_first();
    return (g_f4t.ms || g_f4t.want0) && __atomic_load_n(&g_f4t.build, __ATOMIC_ACQUIRE) == 0;
}
/* F4W S3 (fsr4_f4.inc f4q_diet_decide): with LSFG picked, its 4K layout is asked - F8: by default, unless
 * /data/viceFx/ps5-fg-f4t-no4k is there at launch */
static bool f4t_4k_asked(void)
{
    return !sw_on(F4T_FLAG_NO4K);
}
/* issue 29 (fsr4_f4.inc f4q_diet_decide): the Guard's parts are wanted in an LSFG session, unless the launch switch */
static bool f4t_guard_asked(void)
{
    return !sw_on(F4T_FLAG_GUARD_OFF);
}
/* F4W S3: what runs in LSFG's place when it cannot - MOTION, or real frames only in an LSFG session (no MOTION) */
static const char *f4t_instead(void)
{
    return g_fg_nomotion ? "real frames only" : "MOTION stays";
}
/* the measure's switch, before f4t_start has read it (f4s_holds_4k: FSR3's window is built before the 4K reset too) */
static bool f4t_ms_asked(void)
{
    if (__atomic_load_n(&g_f4t.started, __ATOMIC_ACQUIRE))
        return g_f4t.ms;
    return sw_on(F4T_FLAG_MS) && !sw_on(F4T_FLAG_OFF);
}
/* the measure waits for LSFG's build (F4S_IDLE) */
static bool f4t_pending(void)
{
    return f4t_ms_on() && g_f4t.build == 0;
}
/* F4T_DRYRUN there while an LSFG window of the measure runs */
static void f4t_dry_mark(bool on)
{
    static bool there = false;
    if (on == there)
        return;
    there = on;
    if (on)
        (void)mkdir(F4T_DRYRUN, 0777);
    else if (rmdir(F4T_DRYRUN) != 0)
        (void)unlink(F4T_DRYRUN);
}
static void f4t_flow_size(uint32_t *w, uint32_t *h)
{
    const VkExtent2D e = g_backend ? g_backend->DietFlowExtent() : VkExtent2D{0, 0};
    *w = e.width;
    *h = e.height;
}

/* ================================================================ the switches (module start, after f4s_start) */
static void f4t_start(void)
{
    struct stat st;
    const bool building = stat(F4T_BUILDING, &st) == 0, dryrun = stat(F4T_DRYRUN, &st) == 0,
               live = stat(F4T_LIVE, &st) == 0;
    for (const char *m : {F4T_BUILDING, F4T_DRYRUN, F4T_LIVE})
        if (stat(m, &st) == 0 && rmdir(m) != 0)
            (void)unlink(m);
    const f4t_guard_out gd = f4t_guard(building, dryrun, live, true);
    if (gd.clear_flag)
    {
        sw_set(F4T_LSFG_FLAG, false);
        if (g_ival[IT_GEN] == GEN_LSFG)
        {
            /* the menu read the flag before it was taken away: the row shows MOTION now */
            g_ival[IT_GEN] = GEN_MOTION;
            __atomic_add_fetch(&g_menu_change, 1u, __ATOMIC_RELEASE);
        }
    }
    /* F8: LSFG is offered with no /data/viceFx/ps5-fg-f4t-on (the player brings Lossless.dll; F4T_FLAG_OFF takes it away), and
     * runs at Output 4K with no /data/viceFx/ps5-fg-f4t-4k (F4T_FLAG_NO4K holds it at 1440P) */
    const bool off = sw_on(F4T_FLAG_OFF), ms = sw_on(F4T_FLAG_MS), on = f4t_on_switch();
    g_f4t.allow4k = !sw_on(F4T_FLAG_NO4K);
    g_f4t.rawcheck = sw_on(F4T_FLAG_RAWCHECK);
    g_f4t.last_seq = ~0ull;
    const bool fg = __atomic_load_n(&g_f4fg_on, __ATOMIC_ACQUIRE);
    const char *why = off              ? F4T_FLAG_OFF " is there"
                      : gd.why         ? gd.why
                      : !ms && !on     ? "no " F4T_FLAG_ON " and no " F4T_FLAG_MS
                      : !fg            ? "Frame gen was not built"
                      : !g_f4q_diet    ? "not on the diet store"
                      : !g_backend     ? "no store"
                                       : nullptr;
    g_f4t.ms = !why && ms && gd.measure;
    g_f4t.offered = !why && on && gd.show;
    g_f4t.build = why ? -2 : 0;
    g_f4t.want0 = g_f4t.offered && f4o_pick_row() == GEN_LSFG; /* F4W S2: this session's generator */
    __atomic_store_n(&g_f4t_menu, !g_f4t.offered ? -1 : g_f4t.want0 ? F4T_MS_WAIT : F4T_MS_NONE, __ATOMIC_RELEASE);
    __atomic_store_n(&g_f4t.started, true, __ATOMIC_RELEASE);
    f4s_log(F4T_TAG ": built with G6_FSR4_LSFG=1 (the player's own Lossless.dll in /data/viceFx/ps5-lsfg); offered, Output 4K "
            "%s; switches %s%s%s\n",
            g_f4t.allow4k ? "open" : "held at 1440P (" F4T_FLAG_NO4K ")", ms ? F4T_FLAG_MS " " : "",
            off ? F4T_FLAG_OFF " " : "", g_f4t.rawcheck ? F4T_FLAG_RAWCHECK : "");
    if (why)
    {
        f4s_log("F4t: LSFG beside FSR4: off this session (%s)%s\n", why,
                gd.clear_flag ? " - Generator back to MOTION, " F4T_LSFG_FLAG " taken away" : "");
        return;
    }
    if (g_f4t.ms || g_f4t.want0)
        f4s_log("F4t: LSFG is built on the worker now that Frame gen is READY (%s; Output 4K waits for it)\n",
                g_f4t.ms ? F4T_FLAG_MS ": measured dry against MOTION and FSR3" : "the Generator row is LSFG");
    else if (g_f4o_live)
        f4s_log("F4t: LSFG is offered in the Generator row (F8: by default): built when the row picks it\n");
    else
        f4s_log("F4t: LSFG is offered in the Generator row (F8: by default): not built this session (F4W: one generator "
                "a session - the row picks it for the next launch)\n");
}

/* ================================================================ the build */
/* the memory type with the most unused room in the blocks held (host-visible: the chain's uniform buffers are mapped) */
static bool f4t_place_before(void)
{
    uint64_t unused[VK_MAX_MEMORY_TYPES] = {};
    g_f4t.ntypes = f4s_default_unused(unused);
    const VkPhysicalDeviceMemoryProperties *mp = nullptr;
    vmaGetMemoryProperties(g_f4.va, &mp);
    uint32_t best = ~0u;
    for (uint32_t t = 0; t < g_f4t.ntypes && mp; t++)
        if (unused[t] > 0 && (mp->memoryTypes[t].propertyFlags & VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT) &&
            (best == ~0u || unused[t] > unused[best]))
            best = t;
    f4s_kernel_blocks(&g_f4t.kfree0, &g_f4t.blocks0);
    g_f4t.made_img = g_f4t.made_buf = g_f4t.refused = 0;
    g_f4t.made_bytes = g_f4t.largest = 0;
    if (best == ~0u)
        return false;
    g_f4t.type = best;
    g_f4t.unused0 = unused[best];
    return true;
}
static bool f4t_place_after(bool made)
{
    uint64_t k1 = 0;
    uint32_t b1 = 0;
    f4s_kernel_blocks(&k1, &b1);
    uint64_t unused[VK_MAX_MEMORY_TYPES] = {};
    (void)f4s_default_unused(unused);
    const uint64_t u1 = g_f4t.type < VK_MAX_MEMORY_TYPES ? unused[g_f4t.type] : 0;
    const int v = !made && g_f4t.refused == 0u ? F4T_PLACED_NOTHING
                                               : f4t_placed(g_f4t.made_img + g_f4t.made_buf, g_f4t.refused, g_f4t.kfree0,
                                                            k1, g_f4t.blocks0, b1);
    char why[160] = "";
    if (v == F4T_PLACED_REFUSED)
        snprintf(why, sizeof(why), "%u image(s) / buffer(s) did not fit in the blocks, %u made", g_f4t.refused,
                 g_f4t.made_img + g_f4t.made_buf);
    else if (v == F4T_PLACED_NOTHING)
        snprintf(why, sizeof(why), "the chain did not come up");
    else if (v == F4T_PLACED_NEWBLOCK)
        snprintf(why, sizeof(why), "the allocator took a new block");
    else if (v == F4T_PLACED_KERNEL)
        snprintf(why, sizeof(why), "the kernel's free memory went down %.1f MiB (%.1f allowed)",
                 f4s_mib(g_f4t.kfree0 - k1), f4s_mib(F4T_KDROP_MAX));
    f4s_log("F4t: LSFG chain %u images + %u buffers %.1f MiB (largest %.1f) placed in the module's own blocks: %s%s%s(type "
            "%u, %.1f -> %.1f MiB unused; kernel free %.1f -> %.1f, blocks %u -> %u)%s\n",
            g_f4t.made_img, g_f4t.made_buf, f4s_mib(g_f4t.made_bytes), f4s_mib(g_f4t.largest),
            v == F4T_PLACED_YES ? "YES " : "NO (", why, v == F4T_PLACED_YES ? "" : "; ", g_f4t.type,
            f4s_mib(g_f4t.unused0), f4s_mib(u1), f4s_mib(g_f4t.kfree0), f4s_mib(k1), g_f4t.blocks0, b1,
            v == F4T_PLACED_YES ? "" : g_fg_nomotion ? ") - LSFG unavailable, real frames only" : ") - LSFG unavailable, MOTION stays");
    return v == F4T_PLACED_YES;
}
/* the 10-bit words of P and the output (lsfg_hdr.inc lh_words: tiled 64KB_R_X 3840x2160 at the mapping; as lh_init) */
static void f4t_views(void)
{
    g_f4t.pview = g_backend->FrameView(0);
    g_f4t.paddr = (uintptr_t)g_backend->FrameMappedAt(0);
    g_f4t.outs = g_backend->DietOuts();
    const auto good = [](VkImageView v, uintptr_t a) { return v != VK_NULL_HANDLE && a != 0 && (a & 0x1fffffu) == 0; };
    g_f4t.views_ok = good(g_f4t.pview, g_f4t.paddr) && g_mv_views[0] != VK_NULL_HANDLE && g_mv_views[1] != VK_NULL_HANDLE;
    for (uint32_t g = 0; g < 3u; g++)
    {
        g_f4t.oview[g] = g < g_f4t.outs ? g_backend->OutputView(g, 0) : VK_NULL_HANDLE;
        g_f4t.oaddr[g] = g < g_f4t.outs ? (uintptr_t)g_backend->OutputMapped(g, 0) : 0u;
        g_f4t.views_ok = g_f4t.views_ok && ((g > 0u && g >= g_f4t.outs) || good(g_f4t.oview[g], g_f4t.oaddr[g]));
    }
    uint32_t pw[8], ow[8];
    lh_words(g_f4t.paddr, 50u, pw);
    lh_words(g_f4t.oaddr[0], 50u, ow);
    f4s_log("F4t: 10-bit views: P %p at %#llx words %08x %08x %08x %08x, out %p at %#llx words %08x %08x %08x %08x: usable "
            "%s; two raw-view slots borrowed per block (g_mv_views[0..1])\n",
            (void *)g_f4t.pview, (unsigned long long)g_f4t.paddr, pw[0], pw[1], pw[2], pw[3], (void *)g_f4t.oview[0],
            (unsigned long long)g_f4t.oaddr[0], ow[0], ow[1], ow[2], ow[3],
            g_f4t.views_ok ? "YES" : "NO (no view, no mapping, not 2 MiB aligned, or no mvview slots) - SDR only");
}
/* issue 29, x3 / x4: from here a shown LSFG block may carry two / three generated frames (f5_gens_cap, f5_block_gens) -
 * the layout has the outputs, the chain writes each of them, and the 10-bit views of all are usable (without them LSFG
 * is SDR only, and the 40 fps limit would hold a game that shows no generated frame in HDR). on false: one again */
static void f4t_multi_ready(bool on)
{
    if (!g_fg_nomotion)
        return; /* the legacy layout: the two are FSR3's (fsr3.inc) */
    const bool ok = on && g_f4t.views_ok && !g_f4t.leak;
    const bool x3 = ok && g_f5_x3 && g_f4t.outs >= 2u, x4 = x3 && g_f5_x4 && g_f4t.outs >= 3u;
    __atomic_store_n(&g_f5_x4_ready, x4, __ATOMIC_RELEASE);
    __atomic_store_n(&g_f5_x3_ready, x3, __ATOMIC_RELEASE);
    if (on && g_f5_x3)
        f4s_log("F5: LSFG on the %s store: up to %u generated frames a real one (Mode 40->120 two, UNLOCK 120HZ by the frame "
                "rate or the Multiplier row)%s\n",
                g_f5_x4 ? "x4" : "x3", x4 ? 3u : x3 ? 2u : 1u,
                x3 ? "" : " - x2 only: an output's 10-bit view is not usable, or the build leaked");
}
static void f4t_build(void)
{
    g_f4t.build = -1;
    f4s_log("F4t: building LSFG beside FSR4 on the frame worker (Frame gen pauses for it; " F4T_BUILDING
            " until it is done)\n");
    if (mkdir(F4T_BUILDING, 0777) != 0)
    {
        struct stat st;
        if (stat(F4T_BUILDING, &st) != 0)
        {
            const f4t_guard_out gd = f4t_guard(false, false, false, false);
            f4s_log("F4t: could not make " F4T_BUILDING " (errno %d) - %s; LSFG unavailable, %s\n", errno, gd.why,
                    f4t_instead());
            return;
        }
    }
    const char *ignored = nullptr;
    g_f4t.flow = f4t_flow_pick(sw_on(F4T_FLAG_FLOW38), sw_on("/data/viceFx/ps5-fg-flow75"), sw_on("/data/viceFx/ps5-fg-flow100"),
                               &ignored);
    if (ignored)
        f4s_log("F4t: %s passed over: flow 0.75 / 1.0 do not fit beside FSR4 (flow %.3f)\n", ignored, (double)g_f4t.flow);
    size_t a_size = 0, a0 = 0, a1 = 0, a_live = 0, a_peak = 0;
    unsigned long long a_allocs = 0, a_full = 0;
    lsfg_heap_arena_stats(&a_size, &a0, &a_live, &a_peak, &a_allocs, &a_full);
    const uint64_t k0 = f4q_kfree();
    uint64_t k1 = k0, dll_bytes = 0;
    const uint64_t t0 = tsc();
    bool attached = false, placed = false;
    std::string err;
    f4t_heap_line("the build starts");
    lsfg_heap_scope(1); /* the compiler's small blocks from our own arena, not the game's heap (heap.cpp) */
    {
        const std::string path = lsfg::FindLosslessDllAny(LSFG_VFX_FOLDER, LSFG_FOLDER);
        lsfg::ShaderModules modules;
        const lsfg::LosslessStatus ls = path.empty() ? lsfg::LosslessStatus::Ok : lsfg::LoadShaderModules(path, modules,
                                                                                                         &dll_bytes);
        k1 = f4q_kfree();
        if (path.empty() || ls != lsfg::LosslessStatus::Ok || modules.empty())
            err = path.empty() ? "no Lossless.dll in " LSFG_VFX_FOLDER " or " LSFG_FOLDER
                               : "Lossless.dll could not be read (Lossless Scaling 3.3: its SPIR-V is made by the loader, "
                                 "see ps5-fg-loader.txt)";
        else if (!f4t_place_before())
            err = "no host-visible memory type has unused room in the module's blocks";
        else
        {
            /* the heap held (no 64 MiB chunk), the budgets checked before each compile (lsfg_f4t_compile_check) */
            unsigned long long hl_refused = 0;
            size_t hl_largest = 0, hl_taken = 0;
            lsfg_heap_hold_stats(&hl_refused, &hl_largest, &hl_taken);
            size_t b_size = 0, b_cut = 0, b_live = 0, b_peak = 0;
            unsigned long long b_allocs = 0, b_full = 0;
            lsfg_heap_arena_stats(&b_size, &b_cut, &b_live, &b_peak, &b_allocs, &b_full);
            g_f4t_bc.stop = F4T_STOP_NONE;
            g_f4t_bc.compiles = 0;
            g_f4t_bc.t0 = tsc();
            g_f4t_bc.kfree0 = k0;
            g_f4t_bc.refused0 = hl_refused;
            g_f4t_bc.full0 = b_full;
            g_f4t_bc.why[0] = 0;
            lsfg_heap_hold(1, F4T_HOLD_BUDGET);
            g_f4t_bc.on = true;
            g_f4t.typebits = 1u << g_f4t.type;
            attached = g_backend->AttachDietChain(modules, g_f4t.flow, LSFG_FORMAT, g_f4q_gview, err);
            g_f4t.typebits = 0;
            g_f4t_bc.on = false;
            lsfg_heap_hold(0, 0);
            if (g_f4t_bc.stop != F4T_STOP_NONE)
                g_f4t.no_room = true;
            f4t_heap_line(attached ? "the chain is built" : "the chain did not come up");
            placed = f4t_place_after(attached);
            if (attached && !placed)
                g_backend->DetachDietChain();
        }
    } /* Lossless.dll's bytes and the SPIR-V go back here */
    lsfg_heap_scope(-1);
    const uint64_t ms = TSC_NS(t0, tsc()) / 1000000ull;
    lsfg_heap_arena_stats(&a_size, &a1, &a_live, &a_peak, &a_allocs, &a_full);
    const uint64_t k2 = f4q_kfree();
    g_f4t.leak = f4t_leak(k0, k2);
    if (rmdir(F4T_BUILDING) != 0)
        (void)unlink(F4T_BUILDING);
    if (attached || dll_bytes)
    {
        uint32_t fw = 0, fh = 0;
        f4t_flow_size(&fw, &fh);
        char leak[96] = "";
        if (g_f4t.leak)
            snprintf(leak, sizeof(leak), " - LEAK: the kernel did not get %.1f MiB back", f4s_mib(k0 - k2));
        f4s_log("F4t: LSFG 3.1 beside FSR4: Lossless.dll %llu bytes read, performance set, flow %.3f (%ux%u), %s (%llu ms), "
                "arena high water %zu -> %zu of %zu KiB; kernel free %.1f -> %.1f -> %.1f MiB (before / shaders loaded / "
                "built)%s\n",
                (unsigned long long)dll_bytes, (double)g_f4t.flow, fw, fh,
                attached ? "76 pipelines ok" : "the chain did not come up", (unsigned long long)ms, a0 >> 10, a1 >> 10,
                a_size >> 10, f4s_mib(k0), f4s_mib(k1), f4s_mib(k2), leak);
        if (attached)
            f4s_log("F4t: %s\n", g_backend->Notes().c_str());
    }
    if (!placed)
    {
        f4s_log("F4t: LSFG unavailable - %s (%s)%s\n", f4t_instead(), err.empty() ? "placed NO" : err.c_str(),
                g_f4t.no_room ? "; the row says: no room, restart the game" : "");
        return;
    }
    f4t_views();
    g_f4t.build = 1;
    f4t_multi_ready(true);
    g_f4o.used[1] = ~0ull; /* F4o: no LSFG block of this build yet */
    g_f4t.last_seq = ~0ull;
    g_f4t.first_said = 0;
    f4s_log("F4t: LSFG READY - %s (%llu ms in all; kernel free %.1f -> %.1f MiB)%s\n",
            g_f4t.ms && g_f4t.offered ? "dry in the measure's windows, shown while the Generator row is LSFG"
            : g_f4t.ms                ? "dry in the measure's windows"
                                      : "shown while the Generator row is LSFG",
            (unsigned long long)ms, f4s_mib(k0), f4s_mib(k2), g_f4t.leak ? " - never shown this session (LEAK)" : "");
}

/* the help of the Generator row (menu.inc reads it), from what this session knows now */
static void f4t_menu_note(bool short_k)
{
    if (!g_f4t.offered)
    {
        __atomic_store_n(&g_f4t_menu, -1, __ATOMIC_RELEASE);
        return;
    }
    const bool want = f4o_pick_row() == GEN_LSFG; /* F4W S2: this session's generator (legacy: the row) */
    const int b = g_f4t.build == 1 && (g_f4t.leak || g_f4t.slots_bad) ? -1 : g_f4t.build;
    const int st = f4t_menu_state(want, b, short_k || g_f4t.no_room, f5_out_4k() && !g_f4t.allow4k,
                                  g_fg_hdr && !g_f4t.views_ok);
    __atomic_store_n(&g_f4t_menu, st, __ATOMIC_RELEASE);
}
/* the -live marker: gone once its 300th shown block has run (the chain marker passed it) */
static void f4t_live_marker_poll(void)
{
    if (!g_f4t.live_marker || g_f4t.live_done || g_f4t.live_end_seq == 0)
        return;
    ps5vk_flush_cpu_cache((const void *)g_chain_marker, 4);
    if ((int32_t)(*g_chain_marker - (uint32_t)g_f4t.live_end_seq) < 0)
        return;
    g_f4t.live_done = true;
    if (rmdir(F4T_LIVE) != 0)
        (void)unlink(F4T_LIVE);
    f4s_log("F4t: %u shown LSFG blocks have run - " F4T_LIVE " taken away\n", F4T_LIVE_BLOCKS);
}
/* F4o: the Generator row left LSFG, settled, and the GPU has run LSFG's last block: the chain goes back
 * (DetachDietChain: its 76 pipelines' code pages to the kernel, its images and buffers' room in the module's blocks,
 * its shader modules and descriptor pools to the heap). The store, P and the output stay (MOTION's). Built again
 * (f4t_build) when the row picks it */
static void f4t_free(void)
{
    const double settled = (double)f4o_settled_ms() / 1000.0;
    uint64_t un0[VK_MAX_MEMORY_TYPES] = {}, un1[VK_MAX_MEMORY_TYPES] = {};
    (void)f4s_default_unused(un0);
    const uint64_t k0 = f4q_kfree();
    f4_mem_report("F4o: before LSFG is freed - the Generator row left it", 0, true);
    f4t_heap_line("before LSFG is freed");
    g_f4t.build = 0; /* first: no block records it from here (this is the worker) */
    f4t_multi_ready(false);
    g_backend->DetachDietChain();
    g_f4t.want0 = false;
    g_f4t.gate_gave_up = true; /* a build later in the session never holds the 4K gate */
    g_f4t.t_first = 0;
    g_f4t.wait_said[0] = 0;
    g_f4t.last_seq = ~0ull;
    g_f4o.used[1] = ~0ull;
    if (g_f4t.live_marker && !g_f4t.live_done)
    {
        /* its shown blocks ended cleanly (the GPU ran the last): not a crash for the next launch's guard; a build later
         * in the session sets the marker again on its first shown block */
        if (rmdir(F4T_LIVE) != 0)
            (void)unlink(F4T_LIVE);
        f4s_log("F4o: " F4T_LIVE " taken away after %u shown LSFG blocks (LSFG freed, not a crash)\n", g_f4t.live_shown);
    }
    g_f4t.live_marker = g_f4t.live_done = false;
    g_f4t.live_shown = 0;
    g_f4t.live_end_seq = 0;
    (void)f4s_default_unused(un1);
    const uint64_t k1 = f4q_kfree();
    f4_mem_report("F4o: after LSFG was freed", 0, true);
    f4t_heap_line("after LSFG was freed");
    const uint32_t t = g_f4t.type < VK_MAX_MEMORY_TYPES ? g_f4t.type : 0u;
    f4s_log("F4o: LSFG freed - the Generator row left it %.1f s ago and the GPU has run its last LSFG block (one generator "
            "at a time): kernel free %.1f -> %.1f MiB, type %u's unused room in the module's blocks %.1f -> %.1f MiB; "
            "built again when the row picks it\n",
            settled, f4s_mib(k0), f4s_mib(k1), t, f4s_mib(un0[t]), f4s_mib(un1[t]));
}
/* F8.3: the game's own reset is open - a render / output switch waits for it (ours: asked for, not run yet), the
 * game's bytes say asked for or running, or it has run and f4s_poll has not counted it yet (its 120-frame gate in
 * f4t_poll takes over once it has). Every LSFG crash on the console (7 kernel reports 12-16/17: a game thread's XO
 * fault at eboot+0x15f1c4b reading eboot+0x8a23bd0) came 0.6-1.0 s into a build started right after reset #1 was
 * asked for, the window that reset runs in. Bounded: after F4T_RESET_WAIT_S the build goes ahead as before */
#define F4T_RESET_WAIT_S 20.0
static bool f4t_reset_open(uint64_t now, double *secs)
{
    const bool bytes = *(volatile uint8_t *)(uintptr_t)UL_RESET_PENDING != 0 ||
                       *(volatile uint8_t *)(uintptr_t)UL_IN_RESET != 0;
    const bool unseen = __atomic_load_n(&g_ul_resets_done, __ATOMIC_ACQUIRE) != g_f4s.resets_seen;
    if (!g_ul_req_open && !bytes && !unseen && ul_menu_state() != 1)
    {
        if (g_f4t.reset_t0 != 0)
            f4s_log("F8.3: the game's reset closed after %.1f s of the LSFG build's wait (the 120-frame gate next)\n",
                    (double)TSC_NS(g_f4t.reset_t0, now) / 1e9);
        g_f4t.reset_t0 = 0;
        return false;
    }
    if (g_f4t.reset_t0 == 0)
        g_f4t.reset_t0 = now;
    *secs = (double)TSC_NS(g_f4t.reset_t0, now) / 1e9;
    if (*secs < F4T_RESET_WAIT_S)
        return true;
    static bool said = false;
    if (!said)
    {
        said = true;
        f4s_log("F8.3: the game's reset still open after %.0f s (asked %d, bytes %d, uncounted %d, switch waits %d) - "
                "the LSFG build goes ahead\n",
                F4T_RESET_WAIT_S, g_ul_req_open ? 1 : 0, bytes ? 1 : 0, unseen ? 1 : 0, ul_menu_state() == 1 ? 1 : 0);
    }
    return false;
}
/* twice a second (f4_poll), before f4s_poll and the 4K gate */
static void f4t_poll(void)
{
    if (!__atomic_load_n(&g_f4t.started, __ATOMIC_ACQUIRE))
        return;
    f4t_live_marker_poll();
    static bool cut_said = false;
    if (g_inline_cut_off && !cut_said)
    {
        cut_said = true;
        f4s_log("F5: LSFG back to x2 for this session - a block of x3 / x4 did not go into the game's command buffer "
                "(%llu went in before; the last: %u words in %u NOPs, %u words left)\n",
                (unsigned long long)g_inline_cuts, g_inline_cut_words, g_inline_cut_n, g_inline_cut_left);
    }
    const bool want = f4t_want();
    /* F4o: LSFG's measure (f4t-ms) runs it whatever the row says: never freed then. F4W S2: freed on the legacy layout
     * only - one generator a session keeps its generator for the session */
    if (g_f4o_live && g_f4t.build == 1 && f4o_free_due(true, want, g_f4t.ms, f4o_settled_ms(), f4o_gpu_done(1)))
        f4t_free();
    if (g_f4t.build != 0 || (!g_f4t.ms && !want))
    {
        f4t_menu_note(false);
        return;
    }
    const uint64_t now = tsc();
    if (g_f4t.t_first == 0)
        g_f4t.t_first = now;
    if (!g_f4t.gate_gave_up && TSC_NS(g_f4t.t_first, now) > 60000000000ull)
    {
        g_f4t.gate_gave_up = true;
        f4s_log("F4t: the LSFG build still waits after 60 s - Output 4K and FSR3's build no longer wait for it\n");
    }
    char why[200] = "";
    const uint64_t since = __atomic_load_n(&g_flip_seq, __ATOMIC_ACQUIRE) - g_f4s.reset_seq;
    double reset_s = 0.0;
    if (!__atomic_load_n(&g_f4fg_on, __ATOMIC_ACQUIRE) || !(g_fg_nomotion ? g_fg_store_ready : g_fg_ready))
        snprintf(why, sizeof(why), "Frame gen is not running"); /* F4W S3: the store's path in an LSFG session */
    else if (g_f4.phase == F4P_BUILDING)
        snprintf(why, sizeof(why), "an FSR4 chain is being built");
    else if (__atomic_load_n(&g_f4q_fg_hold, __ATOMIC_ACQUIRE) != 0u)
        snprintf(why, sizeof(why), "Frame gen is held (%#x: a reset, the odd shape or a capture)",
                 __atomic_load_n(&g_f4q_fg_hold, __ATOMIC_ACQUIRE));
    else if (f4t_reset_open(now, &reset_s))
        snprintf(why, sizeof(why), "F8.3: the game's reset is open (asked for, running or not counted yet) - then 120 "
                 "real frames");
    else if (g_f4s.reset_any && since < 120u)
        snprintf(why, sizeof(why), "%llu of 120 real frames since the game's last reset", (unsigned long long)since);
    else if (const int ow = f4o_build_wait(g_f4s.build == 1, g_f4t.ms || g_f4s.ms, g_f4t.want0, f4o_settled_ms()))
        snprintf(why, sizeof(why), "F4o: %s", f4o_wait_name(ow));
    bool short_k = false;
    if (!why[0])
    {
        const uint64_t k = f4q_kfree();
        size_t tail = 0;
        int chunks = 0;
        const size_t room = lsfg_heap_room(&tail, &chunks);
        const int r = f4t_build_room(k, room);
        short_k = r != F4T_ROOM_OK;
        if (r == F4T_ROOM_KERNEL)
            snprintf(why, sizeof(why), "the kernel has %.1f MiB free, %.0f wanted (module heap %d chunks)", f4s_mib(k),
                     f4s_mib(F4T_KFREE_NEED), chunks); /* hotfix 3: not "at Output 1440P it has more" */
        else if (r == F4T_ROOM_STACK)
            snprintf(why, sizeof(why), "the module's heap keeps no freed 32 MiB block for the compiler (largest %.1f MiB, "
                     "chunk end %.1f MiB, %d chunks): a compile would take a new 64 MiB chunk from the kernel (%.1f MiB free)",
                     f4s_mib(room), f4s_mib(tail), chunks, f4s_mib(k));
    }
    f4t_menu_note(short_k);
    if (why[0])
    {
        if (strncmp(why, g_f4t.wait_said, 12) != 0)
        {
            snprintf(g_f4t.wait_said, sizeof(g_f4t.wait_said), "%s", why);
            f4s_log("F4t: the LSFG build waits: %s\n", why);
        }
        return;
    }
    f4t_build();
    f4t_menu_note(false);
}

/* ================================================================ one LSFG block (the worker) */
/* the raw-view table around LSFG's dispatches in 10-bit: the slots of g_mv_views[0..1] for P's and the output's words */
static int f4t_slots_held = 0;
static void f4t_slots_take(uint32_t fmt)
{
    uint32_t pw[8], ow[8];
    lh_words(g_f4t.paddr, fmt, pw);
    lh_words(g_f4t.oaddr[0], fmt, ow);
    ps5vk_ps5_set_raw_view(g_mv_views[0], nullptr); /* removals first: the table is full (8) */
    ps5vk_ps5_set_raw_view(g_mv_views[1], nullptr);
    ps5vk_ps5_set_raw_view(g_f4t.pview, pw);
    ps5vk_ps5_set_raw_view(g_f4t.oview[0], ow);
    f4t_slots_held += 2;
}
/* x3 / x4: the output's slot goes from one generated frame's image to the next's - a dispatch takes its views' words when
 * it is recorded, so the frames before keep theirs */
static void f4t_slot_next(uint32_t from, uint32_t to, uint32_t fmt)
{
    uint32_t ow[8];
    lh_words(g_f4t.oaddr[to], fmt, ow);
    ps5vk_ps5_set_raw_view(g_f4t.oview[from], nullptr);
    ps5vk_ps5_set_raw_view(g_f4t.oview[to], ow);
}
static void f4t_slots_give(uint32_t at)
{
    ps5vk_ps5_set_raw_view(g_f4t.pview, nullptr);
    ps5vk_ps5_set_raw_view(g_f4t.oview[at], nullptr);
    f4t_slots_held -= 2; /* g_mv_views[0..1]: their users set their words again before their own dispatches */
}
/* F4S_GEN_LSFG (the measure's window: written, never shown) or F4S_GEN_LSFG_LIVE (the Generator row's, shown when a
 * frame was made): the diet store's head and tail around LSFG's shared passes and its generation (t 1/2, output
 * [0][0]). LSFG's history starts again after a gap (f4t_reset_due): two blocks without a generated frame.
 * gens: the block's count (f5_block_gens: 2 and 3 on the x3 / x4 layout only) - the generation passes once for each,
 * frame g at (g + 1) / (gens + 1) into output [g][0]; shown only when every frame asked for was made */
static bool f4t_lsfg_block(VkCommandBuffer cmd, uint64_t seq, uint32_t gens, int gen)
{
    const uint32_t ready = gen != F4S_GEN_LSFG_LIVE || !f4t_multi()            ? 1u
                           : __atomic_load_n(&g_f5_x4_ready, __ATOMIC_ACQUIRE) ? 3u
                           : __atomic_load_n(&g_f5_x3_ready, __ATOMIC_ACQUIRE) ? 2u
                                                                               : 1u;
    const uint32_t asked = gens < 1u ? 1u : gens, count = asked > ready ? ready : asked;
    f4q_diet_begin(seq); /* the game's frame under g_f4q_gview, word 56 */
    const bool hdr = g_fg_hdr;
    const uint32_t target = f4t_target(hdr, g_f4t.views_ok, g_f4t.rawcheck);
    const bool changed = f4t_scene_restart(&g_f4t.scene); /* the last block saw a menu's end or a cut */
    g_f4t.scene_restarts += changed;
    const bool reset = f4t_reset_due(seq, g_f4t.last_seq, g_f4q_prev_ok, target, g_f4t.last_target) || changed;
    if (reset)
    {
        g_backend->DietReset();
        g_f4t.resets++;
    }
    g_f4t.last_seq = seq;
    g_f4t.last_target = target;
    const uint32_t fmt = hdr ? 50u : 56u; /* 2_10_10_10 / 8_8_8_8 (rawcheck) */
    if (target == 1u)
    {
        uint32_t gw[8];
        lh_words(g_f4q_gsrc, fmt, gw);
        ps5vk_ps5_set_raw_view(g_f4q_gview, gw);
        f4t_slots_take(fmt);
    }
    const uint64_t n = g_backend->RecordDietShared(cmd);
    /* the motion snapshot's stale / cut (mvfg.inc lsfg_guard_record's rule, LSFG's own counters) */
    const uint64_t calls = g_mv_calls, new_calls = calls - g_f4t.calls_seen;
    g_f4t.calls_seen = calls;
    g_f4t.zero_run = new_calls ? 0u : g_f4t.zero_run + 1u;
    const bool stale = g_fg_stale_on && g_f4t.zero_run >= FG_STALE_RUN;
    const uint64_t cuts = g_mv_cuts;
    const bool cut = g_fg_cut_on && cuts != g_f4t.cuts_seen && new_calls != 0;
    g_f4t.cuts_seen = cuts;
    const bool hold = f4t_scene_hold(&g_f4t.scene, stale, cut);
    const bool active = n >= 3u;
    f4s_mark(cmd, F4S_MARK_RES, active); /* F4s: shared = RES - 0, generation = COPY - RES */
    uint32_t n_made = 0, at = 0; /* at: the output that has the raw-view slot */
    for (uint32_t g = 0; active && g < count; g++)
    {
        if (target == 1u && g != at)
        {
            f4t_slot_next(at, g, fmt);
            at = g;
        }
        if (!g_backend->RecordDietGeneration(cmd, n, count, g))
            break;
        n_made++;
    }
    const bool made = n_made == count;
    if (target == 1u)
    {
        f4t_slots_give(at);
        ps5vk_ps5_set_raw_view(g_f4q_gview, g_f4q_gw); /* word 56 again: the copy into P is byte for byte */
    }
    if (g_fg_lguard)
    {
        /* issue 29: every view 8-bit again, P still the previous frame */
        f4s_mark(cmd, F4S_MARK_B, false); /* its share: snapshot + Guard = COPY - B, one block in four */
        if (lsfg_guard_diet(cmd, seq, stale, cut, made && !hold ? count : 0u) == 2 && g_f4t.guarded++ == 0)
            f4s_log("F4t: the Guard runs on LSFG's frames from frame %llu on (issue 29): head fix %s, motion %s, %s\n",
                    (unsigned long long)seq, g_fg_headfix_on ? "on" : "off",
                    es_early(seq) ? "from the early snapshot" : "read in the block",
                    !hdr              ? "SDR"
                    : g_fg_lguard_uim ? "HDR, the exact UI masks while their self-check agrees"
                                      : "HDR without the exact UI masks: near geometry behind the HUD may be drawn over it "
                                        "(/data/viceFx/ps5-fg-noguard: off, live)");
    }
    f4q_diet_end(cmd, seq);
    g_f4t.blocks++;
    g_f4t.generated += n_made;
    if (made && g_f4t.by_count[count - 1u]++ == 0 && count > 1u)
        f4s_log("F5: live: LSFG x%u - frame %llu is the first block with %s\n", count + 1u, (unsigned long long)seq,
                count == 3u ? "three generated frames (t 1/4, 2/4 and 3/4)" : "two generated frames (t 1/3 and 2/3)");
    if (f4t_slots_held != 0 && !g_f4t.slots_bad)
    {
        g_f4t.slots_bad = true;
        g_f4t.slot_errors++;
        f4s_log("F4t: block %llu kept %d raw-view slot(s) - LSFG off this session (MOTION / FSR3 would read wrong "
                "words; without MOTION: real frames only)\n",
                (unsigned long long)seq, f4t_slots_held);
    }
    if (g_f4t.first_said < 3u)
    {
        g_f4t.first_said++;
        f4s_log("F4t: LSFG block %u after the build: frame %llu count %llu (%s), %s views%s\n", g_f4t.first_said,
                (unsigned long long)seq, (unsigned long long)(n ? n - 1u : 0u),
                n <= 1u ? "reset" : n == 2u ? "shared" : "shared + generation", target ? "10-bit raw" : "8-bit own",
                reset ? ", history started again" : "");
    }
    const bool shown = gen == F4S_GEN_LSFG_LIVE && made && count == asked && !hold;
    if (gen == F4S_GEN_LSFG_LIVE && made && hold)
        g_f4t.held_back++;
    if (shown && !g_f4t.live_done)
    {
        if (!g_f4t.live_marker)
        {
            g_f4t.live_marker = mkdir(F4T_LIVE, 0777) == 0;
            g_f4t.live_shown = 0;
        }
        if (++g_f4t.live_shown == F4T_LIVE_BLOCKS)
            g_f4t.live_end_seq = seq;
        f4t_live_marker_poll();
    }
    return shown;
}

/* ================================================================ fsr4_f4s.inc's measure and minute lines */
/* the "live:" lines (f4s_block_gen, every block with a generated frame asked) */
static void f4t_live_note(int gen, bool running)
{
    const bool live = gen == F4S_GEN_LSFG_LIVE;
    if (live == g_f4t.live || !(live || !running) || !f4t_offered_now())
        return;
    g_f4t.live = live;
    if (live)
        g_f4t.ms_said = 0; /* its first blocks' ms, one line each */
    if (live)
        f4s_log("F4t: live: LSFG ON (%s)\n", g_f4o_live ? "the Generator row is LSFG"
                                             : g_fg_nomotion ? "this session's generator, no MOTION"
                                                             : "this session's generator");
    else
        f4s_log("F4t: live: LSFG off - %s (%s)\n", g_fg_nomotion ? "real frames only" : "MOTION", f4t_why_not());
}
/* one active LSFG block's stamps (f4s_harvest): the first ones of a window / of LSFG ON, one line each */
static void f4t_block_ms(uint64_t seq, int gen, double ms, double sh, double ge, double cp, uint32_t words)
{
    if (g_f4t.ms_said >= F4T_FIRST_MS)
        return;
    g_f4t.ms_said++;
    f4s_log("F4t: LSFG block %llu (%s): %.2f ms GPU (shared %.2f, generation%s %.2f, copy %.2f), %u words\n",
            (unsigned long long)seq, gen == F4S_GEN_LSFG ? "dry" : "shown", ms, sh, g_fg_lguard ? " + Guard" : "", ge, cp,
            words);
}
static void f4t_window_start(void)
{
    g_f4t.ms_said = 0;
}
/* the memory LSFG holds now, once a minute while it is built (f4s_bg_line) */
static void f4t_minute(double secs)
{
    if (g_f4t.build != 1)
        return;
    uint64_t unused[VK_MAX_MEMORY_TYPES] = {};
    (void)f4s_default_unused(unused);
    char multi[200] = "";
    if (g_f5_x3) /* the x3 / x4 layout: the counts, and how the hook put its longest blocks in (inline_chain_into) */
        snprintf(multi, sizeof(multi), " | blocks at x2 %llu, x3 %llu, x4 %llu | blocks cut in several NOPs %llu (the last: "
                 "%u words in %u, %u left in the game's buffer), refused %llu",
                 (unsigned long long)g_f4t.by_count[0], (unsigned long long)g_f4t.by_count[1],
                 (unsigned long long)g_f4t.by_count[2], (unsigned long long)g_inline_cuts, g_inline_cut_words,
                 g_inline_cut_n, g_inline_cut_left, (unsigned long long)g_inline_cut_refused);
    f4s_log("F4t: memory (the last %.0f s): chain %u images + %u buffers %.1f MiB in type %u, its blocks %.1f MiB unused; "
            "kernel free %.1f MiB | blocks %llu, generated %llu, guarded %llu, resets %llu (after a menu / cut %llu), held back %llu%s%s\n",
            secs, g_f4t.made_img, g_f4t.made_buf, f4s_mib(g_f4t.made_bytes), g_f4t.type,
            f4s_mib(g_f4t.type < VK_MAX_MEMORY_TYPES ? unused[g_f4t.type] : 0), f4s_mib(f4q_kfree()),
            (unsigned long long)g_f4t.blocks, (unsigned long long)g_f4t.generated, (unsigned long long)g_f4t.guarded,
            (unsigned long long)g_f4t.resets, (unsigned long long)g_f4t.scene_restarts,
            (unsigned long long)g_f4t.held_back, multi,
            g_f4t.slots_bad ? " | OFF: raw-view slots not given back" : "");
}
/* the shown LSFG blocks' ms of the last minute (f4s_bg_line) */
static void f4t_bg_line(const f4s_bg &G, double secs)
{
    const uint32_t n = G.n < 2048u ? G.n : 2048u;
    char gd[80] = ""; /* issue 29: B (slot 5) - RES is LSFG's own generation, COPY (slot 2) - B the snapshot + Guard */
    if (G.nseg[5] && G.nseg[2])
        snprintf(gd, sizeof(gd), ": LSFG %.2f + Guard %.2f in %u blocks", f4s_avg(G.seg[5], G.nseg[5]),
                 f4s_avg(G.seg[2], G.nseg[2]), G.nseg[2]);
    f4s_log("F4t: FG block ms (LSFG, the last %.0f s, %u active blocks): %.2f avg / %.2f min / %.2f p95 (shared %.2f, "
            "generation %.2f%s, copy %.2f) | words avg %llu\n",
            secs, G.n, f4s_avg(G.sum, G.n), G.minv, f4s_p95(G.v, n), f4s_avg(G.f, G.nsplit), f4s_avg(G.r, G.nsplit), gd,
            f4s_avg(G.c, G.ncopy), (unsigned long long)(G.n ? G.words / G.n : 0));
}
/* lsfg-ms.txt: the LSFG window's active blocks, one ms a line, beside the frozen frame (or in a folder of its own) */
static void f4t_write_ms(const f4s_win &L)
{
    char dir[96] = "";
    if (g_f4s_fz.dir[0] && !g_f4s_fz.manual && g_f4s_fz.gen == F4S_GEN_LSFG)
        snprintf(dir, sizeof(dir), "%s", g_f4s_fz.dir);
    else
    {
        char stamp[32];
        f4k_make_stamp(stamp, sizeof(stamp));
        snprintf(dir, sizeof(dir), "%s/%s-f4t", F4K_DIR, stamp);
        mkdir(F4K_DIR, 0777);
        mkdir(dir, 0777);
    }
    char path[128];
    snprintf(path, sizeof(path), "%s/lsfg-ms.txt", dir);
    const int fd = open(path, O_WRONLY | O_CREAT | O_TRUNC, 0777);
    if (fd < 0)
    {
        f4s_log("F4t: %s could not be written (errno %d)\n", path, errno);
        return;
    }
    const uint32_t n = L.n < F4S_ACTIVE ? L.n : F4S_ACTIVE;
    char line[48];
    for (uint32_t i = 0; i < n; i++)
    {
        const int k = snprintf(line, sizeof(line), "%.3f\n", (double)L.ms[i]);
        (void)!write(fd, line, (size_t)k);
    }
    close(fd);
    f4s_log("F4t: the LSFG window's %u active blocks' ms -> %s\n", n, path);
}
/* the measure's line on LSFG's schedule (MOTION, LSFG, FSR3, MOTION again) - design 3.2 */
static void f4t_report(void)
{
    const auto &S = g_f4s_ms;
    const f4s_win &M = S.w[0], &L = S.w[1], &F = S.w[2], &M2 = S.w[3];
    const uint32_t mn = M.n < F4S_ACTIVE ? M.n : F4S_ACTIVE, ln = L.n < F4S_ACTIVE ? L.n : F4S_ACTIVE;
    const uint32_t fn = F.n < F4S_ACTIVE ? F.n : F4S_ACTIVE;
    const double ma = f4s_avg(M.sum, M.n), la = f4s_avg(L.sum, L.n), fa = f4s_avg(F.sum, F.n), m2a = f4s_avg(M2.sum, M2.n);
    char lsfg[220], fsr3[160];
    if (L.skipped || L.n == 0)
        snprintf(lsfg, sizeof(lsfg), "LSFG n/a (%s)", L.skipped ? "unavailable" : "no active block measured");
    else
        snprintf(lsfg, sizeof(lsfg), "LSFG %.2f avg / %.2f min / %.2f p95 (shared %.2f, generation %.2f, copy %.2f)", la,
                 L.minv, f4s_p95(L.ms, ln), f4s_avg(L.field, L.nsplit), f4s_avg(L.res, L.nsplit),
                 f4s_avg(L.copy, L.ncopy));
    if (F.skipped || F.n == 0)
        snprintf(fsr3, sizeof(fsr3), "FSR3 n/a (%s)", F.skipped ? "unavailable" : "no active block measured");
    else
        snprintf(fsr3, sizeof(fsr3), "FSR3 %.2f avg / %.2f min / %.2f p95", fa, F.minv, f4s_p95(F.ms, fn));
    const int v = L.skipped || L.n == 0 ? F4T_V_NA : f4t_verdict(la, f4s_fps(L), f4s_fps(M), S.out4k, g_f4t.flow);
    f4s_log("F4s ms (%s, hdr=%d, shadowfade=%d): MOTION %.2f avg / %.2f min / %.2f p95 (%u blocks) | %s | %s | MOTION "
            "again %.2f (%u blocks) | real fps MOTION %.1f, LSFG (dry) %.1f, FSR3 (dry) %.1f | words avg MOTION %llu, "
            "LSFG %llu, FSR3 %llu | verdict: %s%s\n",
            S.where, g_fg_hdr ? 1 : 0, g_fg_shadow_fade ? 1 : 0, ma, M.minv, f4s_p95(M.ms, mn), M.n, lsfg, fsr3, m2a,
            M2.n, f4s_fps(M), f4s_fps(L), f4s_fps(F), (unsigned long long)(M.built_active ? M.words / M.built_active : 0),
            (unsigned long long)(L.built_active ? L.words / L.built_active : 0),
            (unsigned long long)(F.built_active ? F.words / F.built_active : 0), f4t_verdict_name(v),
            g_f4t.flow > 0.4f ? "" : " (flow 0.375)");
    if (L.n)
        f4t_write_ms(L);
}

#endif /* G6_FSR4_FG && G6_FSR4_LSFG */
