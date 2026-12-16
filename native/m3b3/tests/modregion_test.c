/* Host test of native/m3b3/modregion.h: where the module image loads (the launch hook's early region, the head of its
 * early pool, or late) and whether the flip hook takes its own pool (base PS5 / PS5 Pro by direct memory).
 *   bash native/m3b3/tests/run_modregion_test.sh */
#include <inttypes.h>
#include <stdio.h>

#include "../modregion.h"

static int g_fail;
#define CHECK(c)                                                                                                       \
    do {                                                                                                               \
        if (!(c)) {                                                                                                    \
            fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #c);                                               \
            g_fail = 1;                                                                                                \
        }                                                                                                              \
    } while (0)

#define REGION UINT64_C(0x8000000000)      /* reghook.c: the module region's VA hint */
#define REGION_BYTES UINT64_C(0x2000000)   /* MOD_REGION_BYTES, 32 MiB */
#define POOL UINT64_C(0x8002000000)        /* reghook.c: the pool's VA hint */
#define POOL_BYTES UINT64_C(0x40000000)    /* 1 GiB */
#define F7C_IMAGE UINT64_C(0x2c1c000)      /* F7c's vk.bin total_size, 44.1 MiB */
#define UPSTREAM_IMAGE UINT64_C(0x1ff0000) /* an upstream-sized module: fits the 32 MiB region */

static void test_place(void) {
    /* upstream's module: the early region, the pool whole */
    struct m3_place p = m3_place(REGION, REGION_BYTES, POOL, POOL_BYTES, UPSTREAM_IMAGE);
    CHECK(p.how == M3_PLACE_REGION);
    CHECK(p.ldbase == REGION);
    CHECK(p.pool_base == POOL && p.pool_bytes == POOL_BYTES && p.carved == 0);

    /* exactly the region's size still fits */
    p = m3_place(REGION, REGION_BYTES, POOL, POOL_BYTES, REGION_BYTES);
    CHECK(p.how == M3_PLACE_REGION && p.ldbase == REGION);

    /* the FSR4 module (Balint's PS5 Pro 13.40): the head of the early pool, nothing late */
    p = m3_place(REGION, REGION_BYTES, POOL, POOL_BYTES, F7C_IMAGE);
    CHECK(p.how == M3_PLACE_POOL_HEAD);
    CHECK(p.ldbase == POOL);
    CHECK(p.carved == UINT64_C(46) << 20); /* 44.1 MiB up to 2 MiB */
    CHECK(p.carved >= F7C_IMAGE && p.carved % M3_POOL_ALIGN == 0);
    CHECK(p.pool_base == POOL + p.carved);
    CHECK(p.pool_base % M3_POOL_ALIGN == 0);
    CHECK(p.pool_bytes == POOL_BYTES - p.carved);
    CHECK(p.pool_bytes == UINT64_C(978) << 20);
    CHECK(p.pool_bytes >= M3_POOL_KEEP_MIN); /* the module heap's 64 MiB from the pool's tail still allowed */

    /* the same image with no early region at all, the pool there: still the pool's head */
    p = m3_place(0, 0, POOL, POOL_BYTES, F7C_IMAGE);
    CHECK(p.how == M3_PLACE_POOL_HEAD && p.ldbase == POOL);

    /* a pool that would be left under 512 MiB: late, the pool kept whole (the F6e path) */
    const uint64_t small = M3_POOL_KEEP_MIN + (UINT64_C(40) << 20); /* 552 MiB: 552 - 46 = 506 < 512 */
    p = m3_place(REGION, REGION_BYTES, POOL, small, F7C_IMAGE);
    CHECK(p.how == M3_PLACE_LATE && p.ldbase == 0);
    CHECK(p.pool_base == POOL && p.pool_bytes == small && p.carved == 0);

    /* the boundary: exactly 512 MiB left is enough */
    p = m3_place(REGION, REGION_BYTES, POOL, M3_POOL_KEEP_MIN + (UINT64_C(46) << 20), F7C_IMAGE);
    CHECK(p.how == M3_PLACE_POOL_HEAD && p.pool_bytes == M3_POOL_KEEP_MIN);

    /* a pool smaller than the image: late */
    p = m3_place(REGION, REGION_BYTES, POOL, UINT64_C(16) << 20, F7C_IMAGE);
    CHECK(p.how == M3_PLACE_LATE && p.pool_bytes == UINT64_C(16) << 20);

    /* no pool, region too small (a base PS5's hook makes neither; or the hook took nothing): late, no pool */
    p = m3_place(REGION, REGION_BYTES, 0, 0, F7C_IMAGE);
    CHECK(p.how == M3_PLACE_LATE && p.ldbase == 0 && p.pool_base == 0 && p.pool_bytes == 0);
    p = m3_place(0, 0, 0, 0, F7C_IMAGE);
    CHECK(p.how == M3_PLACE_LATE && p.pool_base == 0);

    /* a pool address with no size (or a size with no address) is no pool */
    p = m3_place(0, 0, POOL, 0, F7C_IMAGE);
    CHECK(p.how == M3_PLACE_LATE && p.pool_base == 0 && p.pool_bytes == 0);
    p = m3_place(0, 0, 0, POOL_BYTES, F7C_IMAGE);
    CHECK(p.how == M3_PLACE_LATE && p.pool_base == 0 && p.pool_bytes == 0);

    /* a region with no size is no region */
    p = m3_place(REGION, 0, 0, 0, UPSTREAM_IMAGE);
    CHECK(p.how == M3_PLACE_LATE);

    /* no image size: nothing placed, the pool passed on as it is */
    p = m3_place(REGION, REGION_BYTES, POOL, POOL_BYTES, 0);
    CHECK(p.how == M3_PLACE_LATE && p.pool_base == POOL && p.pool_bytes == POOL_BYTES);

    /* an image already 2 MiB aligned is carved as it is */
    p = m3_place(0, 0, POOL, POOL_BYTES, UINT64_C(48) << 20);
    CHECK(p.how == M3_PLACE_POOL_HEAD && p.carved == UINT64_C(48) << 20);

    /* a huge image cannot wrap the carve */
    p = m3_place(0, 0, POOL, POOL_BYTES, UINT64_MAX - 5);
    CHECK(p.how == M3_PLACE_LATE && p.pool_bytes == POOL_BYTES);
}

#define MIB(x) ((int64_t)(x) << 20)

static void test_pool_auto(void) {
    int64_t used = -1;
    /* a base PS5 (the owner's 10.40): none */
    CHECK(m3_pool_auto(MIB(12438), 0, 0, 0, &used) == 0 && used == MIB(12438));
    CHECK(m3_pool_auto(MIB(12438), MIB(12438), 0, 0, &used) == 0);
    /* a PS5 Pro: a pool */
    CHECK(m3_pool_auto(MIB(13654), 0, 0, 0, &used) == 1 && used == MIB(13654));
    /* Balint's Pro: this process reads 0, the game 13654 -> a pool, the game's reading decided */
    used = -1;
    CHECK(m3_pool_auto(0, MIB(13654), 0, 0, &used) == 1 && used == MIB(13654));
    /* a base PS5 whose payload cannot read it: the game's reading still says none */
    used = -1;
    CHECK(m3_pool_auto(0, MIB(12438), 0, 0, &used) == 0 && used == MIB(12438));
    /* an implausible payload reading (below 8 GiB) gives way to the game's */
    CHECK(m3_pool_auto(MIB(5000), MIB(12438), 0, 0, &used) == 0 && used == MIB(12438));
    /* the payload's plausible reading wins over the game's */
    CHECK(m3_pool_auto(MIB(13654), MIB(12438), 0, 0, &used) == 1 && used == MIB(13654));
    /* no reading at all: the pool kept (as before) */
    used = -1;
    CHECK(m3_pool_auto(0, 0, 0, 0, &used) == 1 && used == 0);
    CHECK(m3_pool_auto(-1, MIB(100), 0, 0, &used) == 1 && used == 0);
    /* the line: 13056 MiB is a Pro, one below a base */
    CHECK(m3_pool_auto(MIB(13056), 0, 0, 0, NULL) == 1);
    CHECK(m3_pool_auto(MIB(13056) - 1, 0, 0, 0, NULL) == 0);
    /* by hand */
    CHECK(m3_pool_auto(MIB(13654), MIB(13654), 1, 0, NULL) == 0);
    CHECK(m3_pool_auto(MIB(12438), MIB(12438), 0, 1, NULL) == 1);
    CHECK(m3_pool_auto(0, 0, 1, 1, NULL) == 0); /* off wins */
}

int main(void) {
    test_place();
    test_pool_auto();
    if (g_fail)
        return 1;
    printf("modregion_test: OK\n");
    return 0;
}
