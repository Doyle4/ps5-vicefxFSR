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
 * is the new one built. The measure switches (/data/ps5-fg-f4s-ms, /data/ps5-fg-f4t-ms) want both built: nothing is
 * freed while they run. */
#pragma once
#include <stdint.h>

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
