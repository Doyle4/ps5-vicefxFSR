/* stage_host_test.c - host test of VI-Patch step 2's first stage (stage.c; run_stage_test.sh builds it).
 *
 * The stage runs inside the game, so this drives it with a fake game: fake direct-memory functions, the host's own
 * open / read / close (read returns at most 1000 bytes at a time, as a short read would), a thread that plays the
 * payload's answer. stage.c is built from the working tree with sp() pointed at g_stage instead of the patched movabs
 * immediate. Run in a scratch directory (argv[1]): the image files are made there under short relative names.
 *
 * Checks (THIET-KE-VIPATCH-STEP2.md section 6):
 *   0. stage_shared's layout: every field at the offset its comment in stage_shared.h names.
 *   1. the load works and the payload answers with the launch hook in the block; later calls go straight on with one
 *      allocation in all.
 *   2. nobody answers: after wait_ms the game's own function, with all 8 arguments; a late answer changes nothing.
 *   3. the allocation fails; 4. the mapping fails; 5. the file is missing; 6. the file is short: each is reported and
 *      the stage still asks.
 *   7. skip_load: nothing mapped or read, only the question.
 *   8. two threads call at once, 50 rounds (half of them with a slow read, so the second arrives while the first loads):
 *      one load, both go where the answer says.
 *   9. image_bytes larger than the block: the stage reads no byte past it.
 *  10. the payload answers with the game's own function (no room for the fallback): every call goes there.
 */
#define _GNU_SOURCE
#include <fcntl.h>
#include <pthread.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include "../stage_shared.h"

/* the stage reads its struct from here (the test's sp()) */
struct stage_shared *g_stage;
uint64_t stage_entry(uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t);

static int fails;
#define CHECK(c, ...)                                                                                                  \
    do {                                                                                                               \
        if (!(c)) {                                                                                                    \
            fails++;                                                                                                   \
            printf("  FAIL %s:%d: ", __FILE__, __LINE__);                                                              \
            printf(__VA_ARGS__);                                                                                       \
            printf("\n");                                                                                              \
        }                                                                                                              \
    } while (0)

/* ---- the fake game ---- */
#define PHYS INT64_C(0x182800000)
#define REGION_ALLOC 0x21000u /* the block (0x20000) and a 4 KiB guard after it */
static struct stage_shared S;
static int n_alloc, n_map, n_orig, n_hook, n_pad, alloc_fail, map_fail;
static unsigned read_delay_us;
static uint64_t seen[8];
static unsigned char *region;

static int32_t f_alloc(int64_t start, int64_t end, uint64_t size, uint64_t align, int32_t type, int64_t *phys) {
    __atomic_fetch_add(&n_alloc, 1, __ATOMIC_SEQ_CST);
    if (alloc_fail)
        return (int32_t)0x80020023u; /* the "no direct memory" code seen on the console */
    CHECK(start == 0 && end == S.search_end && size == STAGE_REGION_BYTES && align == STAGE_REGION_BYTES &&
              type == (int32_t)STAGE_MEM_TYPE,
          "alloc %#lx..%#lx size %#lx align %#lx type %d", (unsigned long)start, (unsigned long)end,
          (unsigned long)size, (unsigned long)align, type);
    *phys = PHYS;
    return 0;
}
static int32_t f_map(void **v, uint64_t size, int32_t prot, int32_t flags, int64_t phys, uint64_t align) {
    __atomic_fetch_add(&n_map, 1, __ATOMIC_SEQ_CST);
    if (map_fail)
        return (int32_t)0x80020016u;
    CHECK(size == STAGE_REGION_BYTES && prot == STAGE_MAP_PROT && flags == 0 && phys == PHYS &&
              align == STAGE_REGION_BYTES,
          "map size %#lx prot %#x flags %d phys %#lx align %#lx", (unsigned long)size, prot, flags, (unsigned long)phys,
          (unsigned long)align);
    *v = region;
    return 0;
}
static int f_open(const char *p, int fl) { return open(p, fl); }
static int64_t f_read(int fd, void *d, uint64_t n) {
    if (read_delay_us)
        usleep(read_delay_us);
    return read(fd, d, n > 1000 ? 1000 : n);
}
static int f_close(int fd) { return close(fd); }
static int f_usleep(unsigned us) { return usleep(us); }
#define TAKE(n)                                                                                                        \
    do {                                                                                                               \
        __atomic_fetch_add(&n, 1, __ATOMIC_SEQ_CST);                                                                   \
        seen[0] = a, seen[1] = b, seen[2] = c, seen[3] = d, seen[4] = e, seen[5] = f, seen[6] = g, seen[7] = h;        \
    } while (0)
/* the game's own sceVideoOutRegisterBuffers2, the launch hook in the block, the launch hook in the code padding */
static uint64_t f_orig(uint64_t a, uint64_t b, uint64_t c, uint64_t d, uint64_t e, uint64_t f, uint64_t g, uint64_t h) {
    TAKE(n_orig);
    return 0x1111;
}
static uint64_t f_hook(uint64_t a, uint64_t b, uint64_t c, uint64_t d, uint64_t e, uint64_t f, uint64_t g, uint64_t h) {
    TAKE(n_hook);
    return 0x2222;
}
static uint64_t f_pad(uint64_t a, uint64_t b, uint64_t c, uint64_t d, uint64_t e, uint64_t f, uint64_t g, uint64_t h) {
    TAKE(n_pad);
    return 0x3333;
}
#define ADDR(fn) ((uint64_t)(uintptr_t)(fn))

static uint64_t fnv(const uint8_t *p, size_t n) {
    uint64_t s = STAGE_FNV_BASIS;
    for (size_t i = 0; i < n; i++)
        s ^= p[i], s *= STAGE_FNV_PRIME;
    return s;
}
static uint8_t img[0x1814];                   /* the size of the image in the design (2.6) */
static uint8_t big[STAGE_REGION_BYTES + 0x800]; /* case 9 */
#define IMG "stage.img"
#define BIG "big.img"

/* arm the struct the way the payload does */
static void reset(void) {
    memset(&S, 0, sizeof(S));
    g_stage = &S;
    S.magic = STAGE_MAGIC;
    S.orig = ADDR(f_orig);
    S.fn_alloc = ADDR(f_alloc), S.fn_map = ADDR(f_map);
    S.fn_open = ADDR(f_open), S.fn_read = ADDR(f_read), S.fn_close = ADDR(f_close), S.fn_usleep = ADDR(f_usleep);
    S.region_bytes = STAGE_REGION_BYTES, S.image_bytes = sizeof(img), S.search_end = INT64_C(0x309600000);
    S.mem_type = STAGE_MEM_TYPE;
    S.wait_ms = 2000;
    S.alloc_rc = S.map_rc = S.open_rc = -111; /* not reached = left alone */
    strcpy(S.path, IMG);
    n_alloc = n_map = n_orig = n_hook = n_pad = alloc_fail = map_fail = 0;
    read_delay_us = 0;
    memset(seen, 0, sizeof(seen));
    memset(region, 0xee, REGION_ALLOC);
}

/* the payload: waits for the question, notes what it saw, then answers (0 = stays silent) */
static uint64_t answer_with, got_at_ask, sum_at_ask;
static void *payload(void *arg) {
    (void)arg;
    while (__atomic_load_n(&S.state, __ATOMIC_SEQ_CST) != STAGE_ST_ASKED)
        usleep(200);
    got_at_ask = S.got, sum_at_ask = S.sum;
    usleep(3000); /* its checks and kernel_mprotect */
    if (answer_with)
        __atomic_store_n(&S.answer, answer_with, __ATOMIC_SEQ_CST);
    return 0;
}
static uint64_t call(void) { return stage_entry(1, 2, 3, 4, 5, 6, 7, 8); }
static void *caller(void *arg) {
    *(uint64_t *)arg = call();
    return 0;
}
static int args_ok(void) {
    for (int i = 0; i < 8; i++)
        if (seen[i] != (uint64_t)i + 1)
            return 0;
    return 1;
}
/* one first call with the payload answering `ans` */
static uint64_t first_call(uint64_t ans) {
    pthread_t t;
    answer_with = ans;
    got_at_ask = sum_at_ask = 0;
    pthread_create(&t, 0, payload, 0);
    const uint64_t r = call();
    pthread_join(t, 0);
    return r;
}
static double ms_since(const struct timespec *t0) {
    struct timespec t1;
    clock_gettime(CLOCK_MONOTONIC, &t1);
    return (double)(t1.tv_sec - t0->tv_sec) * 1e3 + (double)(t1.tv_nsec - t0->tv_nsec) / 1e6;
}
static int write_file(const char *p, const uint8_t *d, size_t n) {
    const int fd = open(p, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    const int ok = fd >= 0 && write(fd, d, n) == (ssize_t)n;
    if (fd >= 0)
        close(fd);
    return ok;
}

int main(int argc, char **argv) {
    if (argc != 2 || chdir(argv[1]) != 0) {
        printf("usage: stage_host_test <scratch directory>\n");
        return 2;
    }
    /* a stage that never returns (a read loop that does not end, a wait with no way out) fails the run; the lines
     * printed so far name the case */
    setvbuf(stdout, 0, _IOLBF, 0);
    alarm(30);
    if (posix_memalign((void **)&region, STAGE_REGION_BYTES, REGION_ALLOC))
        return 2;
    for (size_t i = 0; i < sizeof(img); i++)
        img[i] = (uint8_t)(i * 131 + 7);
    for (size_t i = 0; i < sizeof(big); i++)
        big[i] = (uint8_t)(i * 29 + 3);
    if (!write_file(IMG, img, sizeof(img)) || !write_file(BIG, big, sizeof(big)))
        return 2;
    uint64_t r;

    printf("0. stage_shared's layout (%zu bytes at eboot %#x)\n", sizeof(struct stage_shared), STAGE_VA_SHARED);
    {
        static const struct {
            const char *name;
            size_t off, want;
        } L[] = {
#define F(n, w) {#n, offsetof(struct stage_shared, n), w}
            F(magic, 0x00),     F(orig, 0x08),        F(fn_alloc, 0x10),     F(fn_map, 0x18),      F(fn_open, 0x20),
            F(fn_read, 0x28),   F(fn_close, 0x30),    F(fn_usleep, 0x38),    F(region_bytes, 0x40), F(image_bytes, 0x48),
            F(search_end, 0x50), F(mem_type, 0x58),   F(wait_ms, 0x60),      F(skip_load, 0x68),   F(state, 0x70),
            F(answer, 0x78),    F(target, 0x80),      F(calls, 0x88),        F(alloc_rc, 0x90),    F(map_rc, 0x98),
            F(open_rc, 0xa0),   F(phys, 0xa8),        F(base, 0xb0),         F(got, 0xb8),         F(sum, 0xc0),
            F(path, 0xc8),      F(pass_calls, 0xf8),
#undef F
        };
        for (size_t i = 0; i < sizeof(L) / sizeof(L[0]); i++)
            CHECK(L[i].off == L[i].want, "%s at %#zx, stage_shared.h says %#zx", L[i].name, L[i].off, L[i].want);
        CHECK(sizeof(struct stage_shared) == 256 && STAGE_VA_SHARED + sizeof(struct stage_shared) <= STAGE_VA_PAGE_END,
              "size %zu", sizeof(struct stage_shared));
    }

    printf("1. the load works and the payload answers with the launch hook in the block\n");
    reset();
    r = first_call(ADDR(f_hook));
    CHECK(r == 0x2222 && n_hook == 1 && n_orig == 0 && args_ok(), "first call r %#lx hook %d orig %d", (unsigned long)r,
          n_hook, n_orig);
    CHECK(S.state == STAGE_ST_ASKED && S.alloc_rc == 0 && S.map_rc == 0 && S.open_rc >= 0, "results %ld %ld %ld",
          (long)S.alloc_rc, (long)S.map_rc, (long)S.open_rc);
    CHECK(S.base == ADDR(region) && S.phys == (uint64_t)PHYS, "base %#lx phys %#lx", (unsigned long)S.base,
          (unsigned long)S.phys);
    CHECK(S.got == sizeof(img) && S.sum == fnv(img, sizeof(img)) && !memcmp(region, img, sizeof(img)), "image");
    CHECK(got_at_ask == S.got && sum_at_ask == S.sum, "the results were final when the question was asked");
    CHECK(S.target == ADDR(f_hook) && S.calls == 1, "target %#lx calls %lu", (unsigned long)S.target,
          (unsigned long)S.calls);
    r = call();
    r = call();
    CHECK(r == 0x2222 && n_hook == 3 && n_alloc == 1 && n_map == 1 && S.calls == 1,
          "later calls go straight on: hook %d alloc %d map %d calls %lu", n_hook, n_alloc, n_map,
          (unsigned long)S.calls);

    printf("2. nobody answers: the game's own function after wait_ms, at this call and after; a late answer changes "
           "nothing\n");
    reset();
    S.wait_ms = 40;
    {
        struct timespec t0;
        clock_gettime(CLOCK_MONOTONIC, &t0);
        r = first_call(0);
        const double ms = ms_since(&t0);
        CHECK(r == 0x1111 && n_orig == 1 && n_hook == 0 && args_ok() && S.target == S.orig, "timeout r %#lx",
              (unsigned long)r);
        CHECK(ms >= 40.0, "the stage waited %.1f ms, wait_ms is 40", ms);
        printf("  waited %.1f ms for wait_ms 40\n", ms);
    }
    S.answer = ADDR(f_hook);
    r = call();
    CHECK(r == 0x1111 && n_orig == 2 && n_hook == 0 && S.target == S.orig, "late answer ignored");

    printf("3. the allocation fails: the stage still asks, the payload answers with the launch hook in the padding\n");
    reset();
    alloc_fail = 1;
    r = first_call(ADDR(f_pad));
    CHECK(r == 0x3333 && n_pad == 1 && args_ok(), "padding r %#lx", (unsigned long)r);
    CHECK(S.state == STAGE_ST_ASKED && S.alloc_rc == (int32_t)0x80020023u && S.map_rc == -111 && S.open_rc == -111 &&
              S.base == 0 && n_map == 0,
          "allocation failure reported: alloc %#lx map %ld base %#lx", (unsigned long)S.alloc_rc, (long)S.map_rc,
          (unsigned long)S.base);

    printf("4. the mapping fails\n");
    reset();
    map_fail = 1;
    r = first_call(ADDR(f_pad));
    CHECK(r == 0x3333 && S.alloc_rc == 0 && S.map_rc == (int32_t)0x80020016u && S.base == 0 && S.open_rc == -111,
          "mapping failure reported: map %#lx base %#lx open %ld", (unsigned long)S.map_rc, (unsigned long)S.base,
          (long)S.open_rc);

    printf("5. the file cannot be opened\n");
    reset();
    strcpy(S.path, "missing.img");
    r = first_call(ADDR(f_pad));
    CHECK(r == 0x3333 && S.open_rc < 0 && S.got == 0 && S.base == ADDR(region) && S.sum == STAGE_FNV_BASIS,
          "open failure reported: open %ld got %lu", (long)S.open_rc, (unsigned long)S.got);

    printf("6. the file is shorter than image_bytes\n");
    reset();
    S.image_bytes = sizeof(img) + 100;
    r = first_call(ADDR(f_pad));
    CHECK(r == 0x3333 && S.got == sizeof(img) && S.got != S.image_bytes && S.sum == fnv(img, sizeof(img)),
          "short read reported: got %lu of %lu", (unsigned long)S.got, (unsigned long)S.image_bytes);

    printf("7. skip_load: nothing mapped or read, only the question\n");
    reset();
    S.skip_load = STAGE_LOAD_NONE;
    r = first_call(ADDR(f_pad));
    CHECK(r == 0x3333 && n_alloc == 0 && n_map == 0 && S.alloc_rc == -111 && S.base == 0 && S.got == 0 &&
              S.state == STAGE_ST_ASKED,
          "skip_load: alloc %d map %d", n_alloc, n_map);

    printf("8. two threads call at once, 50 rounds: one load, both go to the launch hook\n");
    for (int round = 0; round < 50; round++) {
        pthread_t t, t2;
        reset();
        read_delay_us = (round & 1) ? 2000 : 0; /* the second caller arrives while the first is reading */
        answer_with = ADDR(f_hook);
        uint64_t r1 = 0, r2 = 0;
        pthread_create(&t, 0, payload, 0);
        pthread_create(&t2, 0, caller, &r2);
        r1 = call();
        pthread_join(t2, 0);
        pthread_join(t, 0);
        CHECK(r1 == 0x2222 && r2 == 0x2222 && n_alloc == 1 && n_map == 1 && n_orig == 0 && n_hook == 2 &&
                  S.target == ADDR(f_hook) && S.calls >= 1 && S.calls <= 2 && S.got == sizeof(img),
              "round %d: r %#lx %#lx alloc %d map %d hook %d calls %lu", round, (unsigned long)r1, (unsigned long)r2,
              n_alloc, n_map, n_hook, (unsigned long)S.calls);
    }

    printf("9. image_bytes is larger than the block: nothing is read past it\n");
    reset();
    strcpy(S.path, BIG);
    S.image_bytes = sizeof(big);
    r = first_call(ADDR(f_pad));
    {
        int guard = 1;
        for (size_t i = STAGE_REGION_BYTES; i < REGION_ALLOC; i++)
            guard &= region[i] == 0xee;
        CHECK(r == 0x3333 && S.got == STAGE_REGION_BYTES && !memcmp(region, big, STAGE_REGION_BYTES) && guard &&
                  S.sum == fnv(big, STAGE_REGION_BYTES),
              "got %lu, the guard after the block %s", (unsigned long)S.got, guard ? "kept" : "WRITTEN");
    }

    printf("10. the payload answers with the game's own function (no room for the launch hook)\n");
    reset();
    r = first_call(ADDR(f_orig));
    CHECK(r == 0x1111 && n_orig == 1 && args_ok() && S.target == S.orig, "r %#lx", (unsigned long)r);
    r = call();
    CHECK(r == 0x1111 && n_orig == 2 && n_hook == 0 && n_pad == 0 && n_alloc == 1, "later calls: orig %d", n_orig);

    printf("11. skip_load MAP (fix a): the stage allocates and maps the block but reads no file; the payload loads it\n");
    reset();
    S.skip_load = STAGE_LOAD_MAP;
    r = first_call(ADDR(f_hook));
    CHECK(r == 0x2222 && n_hook == 1 && n_orig == 0 && n_alloc == 1 && n_map == 1 && args_ok(),
          "map-only first call r %#lx hook %d alloc %d map %d", (unsigned long)r, n_hook, n_alloc, n_map);
    CHECK(S.state == STAGE_ST_ASKED && S.alloc_rc == 0 && S.map_rc == 0 && S.base == ADDR(region) &&
              S.phys == (uint64_t)PHYS,
          "map-only mapped: alloc %ld map %ld base %#lx", (long)S.alloc_rc, (long)S.map_rc, (unsigned long)S.base);
    CHECK(S.open_rc == -111 && S.got == 0 && S.sum == 0,
          "map-only did not read: open %ld got %lu sum %#lx", (long)S.open_rc, (unsigned long)S.got,
          (unsigned long)S.sum);
    {
        int clean = 1; /* the stage wrote nothing into the block (the payload does, from outside) */
        for (size_t i = 0; i < 128; i++)
            clean &= region[i] == 0xee;
        CHECK(clean, "map-only left the block's first bytes as the fake game mapped them");
    }
    r = call();
    CHECK(r == 0x2222 && n_hook == 2 && n_alloc == 1 && n_map == 1 && S.calls == 1,
          "map-only later call: hook %d alloc %d calls %lu", n_hook, n_alloc, (unsigned long)S.calls);

    printf("12. pass_calls (fix b): the first call goes to the game's own function; the stage asks on the next one\n");
    reset();
    S.pass_calls = 1;
    r = call(); /* passthrough: no load, no wait, no question - straight to the game's own function */
    CHECK(r == 0x1111 && n_orig == 1 && n_alloc == 0 && n_map == 0 && S.state == STAGE_ST_IDLE && S.calls == 1 &&
              S.base == 0 && args_ok(),
          "passthrough first call r %#lx orig %d alloc %d state %lu calls %lu", (unsigned long)r, n_orig, n_alloc,
          (unsigned long)S.state, (unsigned long)S.calls);
    r = first_call(ADDR(f_hook)); /* the next call asks and the payload answers with the launch hook */
    CHECK(r == 0x2222 && n_hook == 1 && n_orig == 1 && n_alloc == 1 && n_map == 1 && S.state == STAGE_ST_ASKED &&
              S.calls == 2 && S.target == ADDR(f_hook) && S.got == sizeof(img),
          "the stage asks on the next call: hook %d alloc %d calls %lu target %#lx", n_hook, n_alloc,
          (unsigned long)S.calls, (unsigned long)S.target);
    r = call();
    CHECK(r == 0x2222 && n_hook == 2 && n_alloc == 1 && S.calls == 2, "later calls go to the launch hook: hook %d",
          n_hook);

    unlink(IMG);
    unlink(BIG);
    free(region);
    printf(fails ? "\nstage_host_test: %d check(s) FAILED\n" : "\nstage_host_test: all checks passed\n", fails);
    return fails != 0;
}
