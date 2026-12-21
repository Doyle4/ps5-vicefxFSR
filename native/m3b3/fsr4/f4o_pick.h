/* f4o_pick.h - F4o (2026-12-14, the owner: only one generator runs at a time, to save memory for other things): the pure
 * decisions of switching the Generator row between MOTION, FSR3 and LSFG in a session. No Vulkan, no globals:
 * fsr4/fsr4_f4s.inc (FSR3) and fsr4/fsr4_f4t.inc (LSFG) feed it the session's state, tests/f4o_pick_test.cpp checks it.
 * The launch layout is f5_pick.h's f5_tier_one.
 *
 * What a generator holds, and what freeing it gives back (2026-12-14, the all1 log and the code):
 *   MOTION  the Frame gen pool (the store + its pyramids, one VMA block from the kernel at module start). Never freed:
 *           FSR3 reads its pyramid level 1 and keys, LSFG needs the store and g_fg_ready, and MOTION is what runs while
 *           the others build or when they cannot. Freeing allocations inside the pool gives the kernel nothing back.
 *   FSR3    images + buffers placed in the module's own VMA blocks (12.3 MiB: room for the next one, not the kernel's),
 *           17..20 pipelines (their code: 16 KiB pages from the kernel, given back by vkDestroyPipeline), a descriptor
 *           pool, and its compile's heap records (kept by heap.cpp for the next build). fsr3_drop + its pool.
 *   LSFG    76 pipelines (kernel code pages, ~1.2 MiB), ~150 images + buffers placed in the module's blocks (~41 MiB of
 *           their unused room), its shader modules and descriptor pools (the module heap). DetachDietChain.
 * So freeing a generator gives the next one its placement room, its pipelines' kernel pages and heap records to reuse;
 * the kernel's free memory a build needs comes from the launch layout (f5_tier_one) and the build's own guards
 * (heap.cpp's hold, f4t_pick.h's budgets).
 *
 * The switch: the row's pick has to settle (F4O_SETTLE_MS: the row steps MOTION -> FSR3 -> LSFG, so passing through FSR3
 * on the way to LSFG builds nothing), the generator it left is freed once the GPU has run its last block, and only then
 * is the new one built. The measure switches (/data/viceFx/ps5-fg-f4s-ms, /data/viceFx/ps5-fg-f4t-ms) want both built: nothing is
 * freed while they run.
 *
 * F4W (THIET-KE-F4W-ONE-GEN.md, 2026-12-16): one generator a session. The row's pick at launch is the session's
 * generator (S2: the row's later picks apply at the next launch; the switch above runs only on the legacy layout -
 * /data/viceFx/ps5-fg-f4o-live or a measure). S3: an LSFG pick builds no MOTION - the pool holds LSFG's store and mvfg's tags
 * only (f5_pick.h F5_PARTS_LSFG, f5_tier_w), the store's own path (the copy into P) stands in for g_fg_ready, and a
 * block LSFG cannot make is the copy-only block (real frame only: f4o_block / f4o_nogen_why below). FSR3 keeps MOTION's
 * whole block under it until S4. The pure rules of F4W are at the end of this file. */
#pragma once
#include <stdint.h>

#include "f5_pick.h" /* F4W: F5_ONE_* */

#define F4O_SETTLE_MS 2000ull /* the row holds a pick this long before a build or a free follows it */

/* free the generator the row left: built, no longer picked, no measure wanting it, the row settled, the GPU past its last
 * block (gpu_done: true also when it never ran a block) */
static inline bool f4o_free_due(bool built, bool wanted, bool measuring, uint64_t settled_ms, bool gpu_done)
{
    return built && !wanted && !measuring && settled_ms >= F4O_SETTLE_MS && gpu_done;
}

enum
{
    F4O_W_NONE = 0,   /* build now (the generator's own checks still apply: Frame gen running, resets, the kernel) */
    F4O_W_SETTLE = 1, /* the row picked it less than F4O_SETTLE_MS ago */
    F4O_W_OTHER = 2   /* the other generator is still built: it is freed first */
};
/* may the picked generator be built now? at_launch: picked at launch (built at once, before the 4K gate - its own
 * rule); measuring: a measure switch wants both built */
static inline int f4o_build_wait(bool other_built, bool measuring, bool at_launch, uint64_t settled_ms)
{
    if (measuring)
        return F4O_W_NONE;
    if (!at_launch && settled_ms < F4O_SETTLE_MS)
        return F4O_W_SETTLE;
    if (other_built)
        return F4O_W_OTHER;
    return F4O_W_NONE;
}
static inline const char *f4o_wait_name(int w)
{
    return w == F4O_W_SETTLE ? "the Generator row has not settled (2 s)"
           : w == F4O_W_OTHER ? "the other generator is still built - freed first (one generator at a time)"
                              : "-";
}

/* ---- F4W (THIET-KE-F4W-ONE-GEN.md): one frame generator a session ----
 * The Generator row's pick at launch is the session's generator (fsr4_f4.inc g_f4o_gen, F5_ONE_*); the row's later picks
 * apply at the next launch. The in-session switch above (f4o_free_due, f4o_build_wait) is reached only on the legacy
 * layout (/data/viceFx/ps5-fg-f4o-live, or a measure switch). */

/* the row's values (menu_draw.h GEN_*: MOTION 0, LSFG 1, FSR3 2 - fsr4_f4s.inc checks they are these) and F5_ONE_*
 * (MOTION 0, FSR3 1, LSFG 2) are not the same numbers: these two are the only way between them */
#define F4O_ROW_MOTION 0
#define F4O_ROW_LSFG 1
#define F4O_ROW_FSR3 2
/* a row value -> F5_ONE_* (anything else: MOTION, as menu_read_values reads an unknown flag set) */
static inline int f4o_one_of_row(int row)
{
    return row == F4O_ROW_FSR3 ? F5_ONE_FSR3 : row == F4O_ROW_LSFG ? F5_ONE_LSFG : F5_ONE_MOTION;
}
/* F5_ONE_* -> the row's value; anything else (-1: no frame gen this session) -> -1 */
static inline int f4o_row_of_one(int one)
{
    return one == F5_ONE_MOTION ? F4O_ROW_MOTION : one == F5_ONE_FSR3 ? F4O_ROW_FSR3 : one == F5_ONE_LSFG ? F4O_ROW_LSFG : -1;
}

/* the 4K gate's kernel need (design 2.3; hotfix 3, 21 Dec: THIET-KE-HOTFIX3-E64.md 3). S0's lines have shown that the
 * 64 MiB lost "at the game's 4K reset" is a new chunk of the module heap (E64): a request under 32 MiB took the compiler
 * stack's freed block, the next compile's stack then took 64 MiB from the kernel. Room is kept for it only while it is
 * pending - the heap says so (heap.cpp lsfg_heap_stack_ready: false = the next compile's stack has no block); 8 MiB
 * covers the reset itself (0.0-0.7 measured). Not the design's "chunks >= 3": the all39q log has 3 chunks at module
 * start and E64 as the fourth, and the hold's, the arena's and hotfix 3's own-size chunks count too. Called by
 * fsr4_f4.inc f4q_reset_need (F4Q_RESET_NEED) */
#define F4O_GATE_E64 (64ull << 20)
#define F4O_GATE_RESET (8ull << 20)
static inline uint64_t f4o_gate_need(bool stack_ready)
{
    return (stack_ready ? 0ull : F4O_GATE_E64) + F4O_GATE_RESET;
}

/* what a frame becomes when the session's generator is FSR3 or LSFG (design 3; a MOTION session is not asked: MOTION's
 * paths, as always):
 *   WHOLE      Frame gen held (g_f4q_fg_hold: a reset, Focus, a capture's freeze) - gens 0, the frame goes out whole
 *              (loop_label_inline.inc wf_begin), as today whatever the generator;
 *   COPY_ONLY  the block is recorded but makes no generated frame: the diet store's head and tail only (the game's frame
 *              into P, so the next block has its previous frame and the present thread shows P as the real one) -
 *              the generator is not built (yet, or failed, or LEAK), cannot run this block (HDR without 10-bit views,
 *              held back) or the real frame is written through (g_fg_copy);
 *   GENERATE   the generator records its block. */
enum
{
    F4O_B_GENERATE = 0,
    F4O_B_COPY_ONLY = 1,
    F4O_B_WHOLE = 2
};
static inline int f4o_block(bool built, bool can, bool hold, bool copy)
{
    if (hold)
        return F4O_B_WHOLE;
    if (!built || !can || copy)
        return F4O_B_COPY_ONLY;
    return F4O_B_GENERATE;
}
/* why a COPY_ONLY block has no generated frame (the "no generator for this block" line, first of each reason) */
enum
{
    F4O_NG_NONE = 0,
    F4O_NG_NOT_BUILT = 1, /* the session's generator is not built (yet, or its build failed) */
    F4O_NG_COPY = 2,      /* the real frame is written through (g_fg_copy) */
    F4O_NG_CANNOT = 3,    /* built, but it cannot run this block (its own rule) */
    F4O_NG_COUNT = 4
};
static inline int f4o_nogen_why(bool built, bool can, bool copy)
{
    return !built ? F4O_NG_NOT_BUILT : copy ? F4O_NG_COPY : !can ? F4O_NG_CANNOT : F4O_NG_NONE;
}
