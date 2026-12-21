/* modregion.h - where the module image is loaded, and whether the flip hook takes a device-memory pool (m3b3c.c).
 * Pure arithmetic, host-tested (native/m3b3/tests/modregion_test.c).
 *
 * The launch hook (m2r/reghook.c hook2) takes two blocks EARLY, on the game's main thread at its 6236 MiB allocation,
 * while the kernel still has room: the module region (MOD_REGION_BYTES, 32 MiB) and the driver's device-memory pool
 * (1 GiB). Everything taken LATE (the SetFlip hook, threadblob a_sf) comes from what the game left, which on a PS5 Pro
 * is a few tens of MiB.
 *
 * 2026-12-14, a tester's PS5 Pro 13.40 (Balint): "Frame generation did not start." with the FSR4 build while upstream's
 * MVFG120 runs on the same console. The FSR4 module is 44.1 MiB (F7c: 0x2c1c000), upstream's fits the 32 MiB region.
 * Up to F7c the FSR4 module then left the early region unused and asked for its own region LATE (F6e), on a console
 * whose kernel had 63 MiB left at that point (its F4 log: 20 MiB after the region): a refusal there stops the load
 * before module_start ("thread did not allocate"), and whatever got through had no memory for anything after it.
 * m3_place: when the image does not fit the early region but the early pool is there, the image goes at the head of
 * that pool (the same memory type 12, mapped the same way) and the driver gets the rest of it - nothing is taken late.
 *
 * m3_pool_auto: the flip hook's own pool (the second chance when hook2 took none) by the console's direct memory -
 * 12438 MiB on a base PS5 (no room for a pool next to the game: none), 13654 MiB on a Pro. The payload's own reading
 * can be 0 (that Pro's report: "direct memory 0 MiB"); the game's reading, which the launch hook keeps in reg_shared,
 * decides then. No plausible reading at all keeps the pool (as before). */
#pragma once
#include <stdint.h>

#define M3_MIB (UINT64_C(1) << 20)
#define M3_POOL_ALIGN (2 * M3_MIB)       /* the pool's own alignment (reghook: 0x200000); its rest starts on it */
#define M3_POOL_KEEP_MIN (512 * M3_MIB)  /* the least the driver keeps: lsfg_test.cpp takes the heap's 64 MiB from the
                                          * pool's tail only from 8 x 64 MiB up */
#define M3_DMS_PLAUSIBLE (INT64_C(8) << 30)
#define M3_DMS_BASE_MAX (INT64_C(13056) << 20) /* 12.75 GiB: base PS5 below, PS5 Pro above */

enum {
    M3_PLACE_LATE = 0,      /* no early block for the image: the flip hook allocates its region late (as up to F7c) */
    M3_PLACE_REGION = 1,    /* the hook's early module region holds the image */
    M3_PLACE_POOL_HEAD = 2, /* the image at the head of the hook's early pool; the driver gets the rest */
};

struct m3_place {
    int how;             /* M3_PLACE_* */
    uint64_t ldbase;     /* where the image loads (0 for M3_PLACE_LATE: the flip hook picks it) */
    uint64_t pool_base;  /* the pool handed to the driver (0 = none from the hook) */
    uint64_t pool_bytes;
    uint64_t carved;     /* bytes taken from the pool's head for the image */
};

static inline uint64_t m3_align_up(uint64_t v, uint64_t a) { return a ? (v + a - 1) / a * a : v; }

/* region/region_bytes and pool/pool_bytes: what the launch hook took early (0 = not taken); image: the module's
 * total_size */
static inline struct m3_place m3_place(uint64_t region, uint64_t region_bytes, uint64_t pool, uint64_t pool_bytes,
                                       uint64_t image) {
    struct m3_place p = {M3_PLACE_LATE, 0, 0, 0, 0};
    if (pool && pool_bytes) {
        p.pool_base = pool;
        p.pool_bytes = pool_bytes;
    }
    if (!image)
        return p;
    if (region && region_bytes >= image) {
        p.how = M3_PLACE_REGION;
        p.ldbase = region;
        return p;
    }
    if (!p.pool_base)
        return p;
    const uint64_t carve = m3_align_up(image, M3_POOL_ALIGN);
    if (carve < image || pool_bytes < carve || pool_bytes - carve < M3_POOL_KEEP_MIN)
        return p; /* the pool would be left too small: as before, the image's region late, the pool whole */
    p.how = M3_PLACE_POOL_HEAD;
    p.ldbase = pool;
    p.carved = carve;
    p.pool_base = pool + carve;
    p.pool_bytes = pool_bytes - carve;
    return p;
}

/* 1 = the flip hook takes its own pool (a PS5 Pro, or no plausible reading); 0 = none (a base PS5).
 * payload_dms: this process's sceKernelGetDirectMemorySize(); game_dms: the launch hook's (reg_shared.dms, 0 = none);
 * force_off / force_on: /data/viceFx/ps5-fg-nopool, /data/viceFx/ps5-fg-pool. *used gets the reading that decided (0 = none). */
static inline int m3_pool_auto(int64_t payload_dms, int64_t game_dms, int force_off, int force_on, int64_t *used) {
    const int64_t dms = payload_dms >= M3_DMS_PLAUSIBLE ? payload_dms : game_dms >= M3_DMS_PLAUSIBLE ? game_dms : 0;
    if (used)
        *used = dms;
    if (force_off)
        return 0;
    if (force_on)
        return 1;
    return !(dms && dms < M3_DMS_BASE_MAX);
}
