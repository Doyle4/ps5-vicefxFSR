/* Host test for heap.cpp's compile arena (TLSF, 2026-12-17, THIET-KE-ARENA-TLSF-1217.md): split and join, reuse across
 * sizes, realloc in place, bad pointers, calloc, the extensions (never the compiler stack's 32 MiB block, a chunk's end
 * before a new chunk, a new chunk of 16 MiB, at most 6 / 3 from the kernel, given back at scope end, kept while pinned,
 * refused under the F4t hold), and a random stress with every block's id checked, on 1 and 4 threads, the structure
 * walker (lsfg_heap_arena_check) every 50 000 steps. Built by run_heap_test.sh with -DLSFG_HEAP_TEST; "hold" as the
 * first argument runs the hold case alone (the heap's state is global, so it needs a fresh process). */
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <pthread.h>
#include <set>
#include <sys/mman.h>
#include <vector>

extern "C" {
void *lsfg_malloc(size_t);
void lsfg_free(void *);
void *lsfg_calloc(size_t, size_t);
void *lsfg_realloc(void *, size_t);
int lsfg_posix_memalign(void **, size_t, size_t);
void lsfg_heap_rescued(unsigned long long *n, unsigned long long *bytes);
void lsfg_heap_init(void *(*)(size_t), void (*)(void *), void *(*)(size_t, size_t), void *(*)(void *, size_t),
                    int (*)(void **, size_t, size_t));
void lsfg_heap_arena(void *, size_t);
void lsfg_heap_scope(int);
void lsfg_heap_arena_stats(size_t *, size_t *, size_t *, size_t *, unsigned long long *, unsigned long long *);
void lsfg_heap_arena_misses(unsigned long long *, size_t *);
void lsfg_heap_arena_more(size_t *, size_t *, size_t *, size_t *, int *, size_t *, unsigned long long *);
int lsfg_heap_arena_check(void);
size_t lsfg_heap_room(size_t *tail, int *chunks);
size_t lsfg_heap_stack_taken(size_t *cap);
void lsfg_heap_hold(int on, size_t budget);
void lsfg_heap_hold_stats(unsigned long long *refused, size_t *largest, size_t *taken);
int g_kernel_allocs = 0;
size_t g_kernel_last = 0;
int64_t sceKernelGetDirectMemorySize(void) { return INT64_C(0x355600000); }
int32_t sceKernelAllocateDirectMemory(int64_t, int64_t, size_t len, size_t, int, int64_t *phys)
{
    g_kernel_allocs++;
    g_kernel_last = len;
    *phys = 0x1000;
    return 0;
}
int32_t sceKernelMapDirectMemory(void **addr, size_t len, int, int, int64_t, size_t align)
{
    /* the console maps at the asked alignment (16 KiB pages); Linux mmap gives 4 KiB, so map more and align the base,
     * or chunk-end offsets pick up padding the PS5 never has (heap_hold_test failed ~3 runs in 4 on a 5.15 WSL kernel) */
    if (align < 4096)
        align = 4096;
    void *p = mmap(nullptr, len + align, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
    if (p == MAP_FAILED)
        return -1;
    *addr = (void *)(((uintptr_t)p + align - 1) & ~(uintptr_t)(align - 1));
    return 0;
}
}

/* the "game's heap": counts, and remembers what it handed out (its free must never see anything else) */
static pthread_mutex_t g_sys_mu = PTHREAD_MUTEX_INITIALIZER;
static std::set<void *> *g_sys_live;
static int g_sys_frees = 0, g_sys_foreign = 0;
static volatile int g_sys_refuse = 0; /* the game's heap out of room (the all31 / all32 rcas crash) */
static void *sys_track(void *p)
{
    if (p) {
        pthread_mutex_lock(&g_sys_mu);
        g_sys_live->insert(p);
        pthread_mutex_unlock(&g_sys_mu);
    }
    return p;
}
static void *sys_malloc(size_t n) { return g_sys_refuse ? nullptr : sys_track(std::malloc(n)); }
static void sys_free(void *p)
{
    pthread_mutex_lock(&g_sys_mu);
    g_sys_frees++;
    if (!g_sys_live->erase(p))
        g_sys_foreign++;
    pthread_mutex_unlock(&g_sys_mu);
    std::free(p);
}
static void *sys_calloc(size_t a, size_t b) { return g_sys_refuse ? nullptr : sys_track(std::calloc(a, b)); }
static void *sys_realloc(void *p, size_t n)
{
    pthread_mutex_lock(&g_sys_mu);
    if (p && !g_sys_live->erase(p))
        g_sys_foreign++;
    pthread_mutex_unlock(&g_sys_mu);
    return sys_track(std::realloc(p, n));
}
static int sys_pm(void **m, size_t a, size_t n)
{
    if (g_sys_refuse)
        return 12;
    const int r = posix_memalign(m, a, n);
    if (!r)
        sys_track(*m);
    return r;
}

static int fails = 0;
#define CHECK(c, ...)                                                                                              \
    do {                                                                                                           \
        if (!(c)) {                                                                                                \
            fails++;                                                                                               \
            std::printf("FAIL %s:%d: ", __FILE__, __LINE__);                                                       \
            std::printf(__VA_ARGS__);                                                                              \
            std::printf("\n");                                                                                     \
        }                                                                                                          \
    } while (0)

struct more_t {
    size_t scope_peak, scope_asked, ext_now, ext_peak, largest;
    int ext_taken;
    unsigned long long bad;
};
static more_t more(void)
{
    more_t m;
    lsfg_heap_arena_more(&m.scope_peak, &m.scope_asked, &m.ext_now, &m.ext_peak, &m.ext_taken, &m.largest, &m.bad);
    return m;
}
static unsigned long long misses(void)
{
    size_t s, u, l, p;
    unsigned long long a, f;
    lsfg_heap_arena_stats(&s, &u, &l, &p, &a, &f);
    return f;
}

static uint8_t *g_region;
static const size_t REGION = 32u << 20;
static bool in_region(const void *p)
{
    return (const uint8_t *)p >= g_region && (const uint8_t *)p < g_region + REGION;
}
static void *region_alloc(size_t n)
{
    void *p = mmap(nullptr, n, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
    return p == MAP_FAILED ? nullptr : p;
}

/* ---- random stress: blocks carry their id at both ends (when they fit), checked on free / realloc ---- */
struct sblk {
    void *p;
    size_t n;
    uint64_t id;
};
static void stamp(const sblk &b)
{
    if (b.n >= 8)
        memcpy(b.p, &b.id, 8);
    if (b.n >= 16)
        memcpy((uint8_t *)b.p + b.n - 8, &b.id, 8);
}
static bool stamped(const sblk &b, size_t n)
{
    if (n >= 8 && b.n >= 8 && memcmp(b.p, &b.id, 8) != 0)
        return false;
    if (n >= b.n && b.n >= 16 && memcmp((uint8_t *)b.p + b.n - 8, &b.id, 8) != 0)
        return false;
    return true;
}
static size_t rnd_size(uint64_t &s)
{
    s = s * 6364136223846793005ull + 1442695040888963407ull;
    const unsigned r = (unsigned)(s >> 33);
    if (r % 100 < 70)
        return r % 128;          /* most of a compiler's blocks are tiny */
    if (r % 100 < 95)
        return 128 + r % 4096;
    return 4096 + r % (200 * 1024);
}
struct stress_arg {
    int steps;
    uint64_t seed;
    int lost, walk;
};
static void *stress(void *v)
{
    stress_arg *const a = (stress_arg *)v;
    std::vector<sblk> live;
    uint64_t s = a->seed, id = a->seed << 32;
    for (int i = 0; i < a->steps; i++) {
        s = s * 6364136223846793005ull + 1442695040888963407ull;
        const unsigned op = (unsigned)(s >> 40) % 100;
        if (op < 50 || live.empty()) {
            if (live.size() >= 3000)
                continue;
            sblk b{nullptr, rnd_size(s), ++id};
            b.p = (op & 1) ? lsfg_calloc(1, b.n) : lsfg_malloc(b.n);
            if (!b.p) {
                a->lost++;
                continue;
            }
            stamp(b);
            live.push_back(b);
        } else {
            const size_t k = (size_t)(s >> 20) % live.size();
            sblk b = live[k];
            if (op < 85) {
                if (!stamped(b, b.n))
                    a->lost++;
                lsfg_free(b.p);
                live[k] = live.back();
                live.pop_back();
            } else {
                const size_t n = rnd_size(s) + 1; /* realloc(p, 0) frees on the game's heap */
                void *q = lsfg_realloc(b.p, n);
                if (!q) {
                    a->lost++;
                    continue;
                }
                sblk nb{q, b.n, b.id};
                if (!stamped(nb, n < b.n ? n : b.n))
                    a->lost++;
                nb.n = n;
                stamp(nb);
                live[k] = nb;
            }
        }
        if (a->walk && i % 50000 == 0 && lsfg_heap_arena_check() != 0)
            a->lost += 1000000;
    }
    for (const sblk &b : live) {
        if (!stamped(b, b.n))
            a->lost++;
        lsfg_free(b.p);
    }
    return nullptr;
}

static int hold_case(void)
{
    /* no direct chunk at all, the hold on with no budget: an extension needs a new chunk, which the hold refuses (once
     * a scope); the requests then go to the game's heap, counted, and nothing crashes */
    lsfg_heap_arena(region_alloc(REGION), REGION);
    lsfg_heap_hold(1, 0);
    lsfg_heap_scope(1);
    std::vector<void *> v;
    for (int i = 0; i < 200; i++)
        v.push_back(lsfg_malloc(200 * 1024)); /* 40 MB of blocks in a 32 MiB arena */
    unsigned long long refused = 0;
    size_t largest = 0, taken = 0;
    lsfg_heap_hold_stats(&refused, &largest, &taken);
    const more_t m = more();
    CHECK(refused == 1, "the hold refused %llu extensions (1 expected: no retry in the same scope)", refused);
    CHECK(m.ext_taken == 0, "%d extensions taken under a zero hold budget", m.ext_taken);
    CHECK(misses() > 0, "the arena found room for 40 MB in 32 MiB");
    CHECK(g_kernel_allocs == 0, "%d kernel chunks under the hold", g_kernel_allocs);
    for (void *p : v)
        CHECK(p != nullptr, "a request got NULL");
    for (void *p : v)
        lsfg_free(p);
    lsfg_heap_scope(-1);
    lsfg_heap_hold(0, 0);
    CHECK(lsfg_heap_arena_check() == 0, "walker faults after the hold case");
    CHECK(g_sys_foreign == 0, "the game's free saw %d pointers it never gave", g_sys_foreign);
    if (fails) {
        std::printf("%d heap arena (hold) checks FAILED\n", fails);
        return 1;
    }
    std::printf("all heap arena hold checks passed\n");
    return 0;
}

/* the direct chunks' order (2026-12-17, seen in F8's LSFG launches): a request under 32 MiB takes the chunk's end before the
 * compiler stack's freed 32 MiB block; when nothing else fits, a kernel chunk of its own size (hotfix 3), never that block
 * while the kernel gives one */
static int order_case(void)
{
    size_t cap = 0, tail = 0;
    int chunks = 0;
    void *stack = lsfg_malloc(32u << 20);
    CHECK(stack && g_kernel_allocs == 1, "the stack: %d kernel chunks", g_kernel_allocs);
    lsfg_free(stack); /* a 64 MiB chunk: the freed 32 MiB block, then a 32 MiB end */
    void *dll = lsfg_malloc(7521280); /* Lossless.dll's bytes */
    CHECK(dll && lsfg_heap_stack_taken(&cap) == 0, "a 7.5 MB request took the stack's block while the chunk's end had room");
    CHECK(lsfg_heap_room(&tail, &chunks) == (32u << 20), "the stack's block is not free any more");
    void *stack2 = lsfg_malloc(32u << 20);
    CHECK(stack2 == stack && g_kernel_allocs == 1, "the next stack: block %p (first %p), %d kernel chunks", stack2, stack,
          g_kernel_allocs);
    lsfg_free(stack2);
    void *e = lsfg_malloc(20u << 20); /* fits in the end that is left (24.8 MiB) */
    CHECK(e && lsfg_heap_stack_taken(&cap) == 0 && g_kernel_allocs == 1, "20 MiB with the chunk's end free");
    /* the end has 4.8 MiB: only the stack's block fits. Hotfix 3 (21 Dec): a kernel chunk of the request's own size, the
     * stack's block left for the stack (it used to be taken here; heap_spare_test.cpp has the whole rule) */
    void *f = lsfg_malloc(8u << 20);
    CHECK(f && f != stack && lsfg_heap_stack_taken(&cap) == 0 && g_kernel_allocs == 2,
          "8 MiB with no end left: block %p (the stack's %p), taken %zu, %d kernel chunks", f, stack, lsfg_heap_stack_taken(&cap),
          g_kernel_allocs);
    CHECK(lsfg_heap_room(&tail, &chunks) == (32u << 20) && chunks == 2, "the stack's block is still free (%d chunks)", chunks);
    lsfg_free(f);
    lsfg_free(e);
    lsfg_free(dll);
    if (fails) {
        std::printf("%d heap order checks FAILED\n", fails);
        return 1;
    }
    std::printf("all heap order checks passed\n");
    return 0;
}

int main(int argc, char **argv)
{
    g_sys_live = new std::set<void *>;
    lsfg_heap_init(sys_malloc, sys_free, sys_calloc, sys_realloc, sys_pm);
    if (argc > 1 && !strcmp(argv[1], "hold"))
        return hold_case();
    if (argc > 1 && !strcmp(argv[1], "order"))
        return order_case();

    g_region = (uint8_t *)region_alloc(REGION);
    lsfg_heap_arena(g_region, REGION);
    const size_t whole = REGION - 32; /* one free block: the region less its first header and its end sentinel */
    CHECK(more().largest == whole, "a fresh region is one free block of %zu (got %zu)", whole, more().largest);

    /* 1. basics */
    lsfg_heap_scope(1);
    {
        const size_t sizes[] = {0, 1, 15, 16, 17, 255, 256, 4095, 65536, 255 * 1024};
        void *p[10];
        for (int i = 0; i < 10; i++) {
            p[i] = lsfg_malloc(sizes[i]);
            CHECK(p[i] && in_region(p[i]) && ((uintptr_t)p[i] & 15u) == 0, "malloc(%zu) not a 16-aligned arena block", sizes[i]);
        }
        void *big = lsfg_malloc(256 * 1024);
        CHECK(big && !in_region(big), "256 KiB must go to the direct chunks");
        lsfg_free(big);
        for (int i = 0; i < 10; i++)
            lsfg_free(p[i]);
        CHECK(lsfg_heap_arena_check() == 0, "walker faults after basics");
        CHECK(more().largest == whole, "basics: everything joined back (largest free %zu)", more().largest);
    }

    /* 2. split and join, every free order */
    {
        const int orders[6][3] = {{0, 1, 2}, {0, 2, 1}, {1, 0, 2}, {1, 2, 0}, {2, 0, 1}, {2, 1, 0}};
        for (int o = 0; o < 6; o++) {
            void *b[3] = {lsfg_malloc(1000), lsfg_malloc(3000), lsfg_malloc(70)};
            for (int k = 0; k < 3; k++) {
                lsfg_free(b[orders[o][k]]);
                CHECK(lsfg_heap_arena_check() == 0, "walker faults, order %d step %d", o, k);
            }
            CHECK(more().largest == whole, "order %d: not joined back (largest %zu)", o, more().largest);
        }
    }

    /* 3. reuse across sizes: 16 MiB of 4 KiB blocks, all freed, then 17 MiB of 96-byte blocks - the old arena needed both
     * at once (34 MiB, more than the region); now the second set reuses the first's room */
    {
        std::vector<void *> v;
        for (int i = 0; i < 4000; i++)
            v.push_back(lsfg_malloc(4096));
        for (void *p : v)
            lsfg_free(p);
        v.clear();
        for (int i = 0; i < 160000; i++)
            v.push_back(lsfg_malloc(96));
        const more_t m = more();
        CHECK(m.ext_taken == 0 && misses() == 0, "reuse: %d extensions, %llu misses", m.ext_taken, misses());
        for (void *p : v)
            CHECK(in_region(p), "a 96-byte block outside the region");
        for (void *p : v)
            lsfg_free(p);
        CHECK(lsfg_heap_arena_check() == 0, "walker faults after reuse");
    }

    /* 4. realloc */
    {
        void *p = lsfg_malloc(100), *q = lsfg_malloc(100), *fence = lsfg_malloc(16);
        lsfg_free(q);
        memset(p, 0x5a, 100);
        void *r = lsfg_realloc(p, 150);
        CHECK(r == p, "growing into a free neighbour must stay in place");
        void *n = lsfg_malloc(100); /* a live neighbour now */
        memset(r, 0x33, 150);
        void *m = lsfg_realloc(r, 5000);
        CHECK(m && m != r, "growing with a live neighbour must move");
        bool same = true;
        for (int i = 0; i < 150; i++)
            same = same && ((uint8_t *)m)[i] == 0x33;
        CHECK(same, "realloc lost the contents");
        void *s = lsfg_realloc(m, 64);
        CHECK(s == m, "a shrink keeps the pointer");
        lsfg_heap_scope(-1);
        void *t = lsfg_realloc(s, 900); /* outside the scope: stays in the arena */
        CHECK(t && in_region(t), "an arena block grown outside the scope left the arena");
        lsfg_heap_scope(1);
        lsfg_free(t);
        lsfg_free(n);
        lsfg_free(fence);
        CHECK(lsfg_heap_arena_check() == 0, "walker faults after realloc");
        CHECK(more().largest == whole, "realloc: not joined back");
    }

    /* 5. bad pointers: never the game's free */
    {
        const int frees0 = g_sys_frees;
        void *p = lsfg_malloc(64);
        lsfg_free(p);
        lsfg_free(p); /* double free */
        lsfg_free(g_region + (1u << 20) + 64); /* inside the region, no block there */
        CHECK(more().bad == 2, "bad frees counted %llu (2 expected)", more().bad);
        CHECK(g_sys_frees == frees0, "the game's free saw an arena pointer");
        lsfg_heap_scope(-1);
        void *sys = lsfg_malloc(100); /* outside a scope: the game's heap */
        CHECK(sys && !in_region(sys), "outside a scope a small block must come from the game's heap");
        lsfg_free(sys);
        CHECK(g_sys_frees == frees0 + 1, "the game's own pointer must reach its free");
        lsfg_heap_scope(1);
        CHECK(lsfg_heap_arena_check() == 0, "walker faults after bad frees");
    }

    /* 6. calloc zeroes a dirtied block */
    {
        void *p = lsfg_malloc(512);
        memset(p, 0xab, 512);
        lsfg_free(p);
        uint8_t *q = (uint8_t *)lsfg_calloc(4, 128);
        bool zero = q != nullptr;
        for (int i = 0; zero && i < 512; i++)
            zero = q[i] == 0;
        CHECK(zero, "calloc returned dirty bytes");
        lsfg_free(q);
    }
    lsfg_heap_scope(-1);

    /* 7. extensions: fill the 32 MiB region with 200 KiB blocks until it overflows - with the compiler stack's freed
     * 32 MiB block in the direct chunks, as after any compile (made here: the 256 KiB request of item 1 would have taken
     * it - that is the direct heap's own order, the separate LSFG case, not the arena's) */
    {
        void *stack = lsfg_malloc(32u << 20);
        lsfg_free(stack);
        size_t tail = 0;
        int chunks = 0;
        CHECK(lsfg_heap_room(&tail, &chunks) == (32u << 20) && tail >= (16u << 20), "room before the extensions: tail %zu", tail);
        lsfg_heap_scope(1);
        const int k0 = g_kernel_allocs;
        std::vector<void *> v;
        while (more().ext_taken < 1)
            v.push_back(lsfg_malloc(200 * 1024));
        size_t cap = 0;
        CHECK(lsfg_heap_stack_taken(&cap) == 0, "an extension took the compiler stack's block");
        CHECK(lsfg_heap_room(nullptr, nullptr) == (32u << 20), "the 32 MiB freed block is gone");
        CHECK(g_kernel_allocs == k0, "extension 1 took a kernel chunk though a chunk's end had room");
        int kernel_seen = g_kernel_allocs;
        for (int i = 0; i < 1000; i++) { /* far past 6 extensions */
            v.push_back(lsfg_malloc(200 * 1024));
            if (g_kernel_allocs != kernel_seen) {
                CHECK(g_kernel_last == (16u << 20), "an extension's new chunk is %zu bytes (16 MiB expected)", g_kernel_last);
                kernel_seen = g_kernel_allocs;
            }
        }
        more_t m = more();
        /* the chunk's end gave what it had (16 MiB pieces), then new 16 MiB chunks - 3 at most; then the game's heap */
        CHECK(g_kernel_allocs - k0 == 3, "%d kernel chunks for extensions (3 expected: the cap)", g_kernel_allocs - k0);
        CHECK(m.ext_taken >= 4 && m.ext_taken <= 6 && m.ext_now == (size_t)m.ext_taken * (16u << 20),
              "extensions: %d taken, %zu now", m.ext_taken, m.ext_now);
        CHECK(misses() > 0, "past 6 extensions the requests must go to the game's heap");
        CHECK(lsfg_heap_room(nullptr, nullptr) == (32u << 20) && lsfg_heap_stack_taken(&cap) == 0, "the stack block was taken");
        CHECK(lsfg_heap_arena_check() == 0, "walker faults with 6 extensions");
        for (void *p : v)
            lsfg_free(p);
        v.clear();
        lsfg_heap_scope(-1);
        m = more();
        CHECK(m.ext_now == 0, "%zu bytes of extensions kept after the scope with nothing live", m.ext_now);
        CHECK(lsfg_heap_room(nullptr, nullptr) == (32u << 20), "the largest freed direct block changed");
        CHECK(lsfg_heap_arena_check() == 0, "walker faults after giving back");

        /* a pinned extension stays and serves the next scope; freeing its last block outside the scope gives it back */
        lsfg_heap_scope(1);
        const int t0 = more().ext_taken;
        while (more().ext_taken == t0)
            v.push_back(lsfg_malloc(200 * 1024));
        void *pin = v.back();
        v.pop_back();
        for (void *p : v)
            lsfg_free(p);
        v.clear();
        lsfg_heap_scope(-1);
        CHECK(more().ext_now == (16u << 20), "a pinned extension must stay (%zu now)", more().ext_now);
        lsfg_heap_scope(1);
        void *x = lsfg_malloc(1000);
        CHECK(x != nullptr, "the next scope");
        lsfg_free(x);
        lsfg_heap_scope(-1);
        lsfg_free(pin);
        CHECK(more().ext_now == 0, "freeing the pinning block outside a scope must give the extension back");
        CHECK(lsfg_heap_arena_check() == 0, "walker faults after the pinned extension");
    }

    /* 8. random stress, one thread then four */
    {
        lsfg_heap_scope(1);
        stress_arg a{2000000, 12345, 0, 1};
        stress(&a);
        CHECK(a.lost == 0, "stress: %d blocks lost or corrupted", a.lost);
        CHECK(lsfg_heap_arena_check() == 0, "walker faults after the stress");
        pthread_t th[4];
        stress_arg ta[4];
        for (int i = 0; i < 4; i++) {
            ta[i] = stress_arg{400000, 777u + (uint64_t)i, 0, 0};
            pthread_create(&th[i], nullptr, stress, &ta[i]);
        }
        for (int i = 0; i < 4; i++) {
            pthread_join(th[i], nullptr);
            CHECK(ta[i].lost == 0, "thread %d: %d blocks lost or corrupted", i, ta[i].lost);
        }
        lsfg_heap_scope(-1);
        CHECK(lsfg_heap_arena_check() == 0, "walker faults after the 4-thread stress");
        CHECK(more().largest == whole, "after the stress the region is not one free block again (largest %zu)", more().largest);
    }
    /* 9. the game's heap refuses (the all31 / all32 rcas crash): a small request is served by the arena, in or out of a compile */
    {
        g_sys_refuse = 1;
        void *a = lsfg_malloc(100);
        CHECK(a && in_region(a), "a refused malloc outside a compile was not served by the arena");
        unsigned char *c = (unsigned char *)lsfg_calloc(10, 10);
        bool zero = c && in_region(c);
        for (int i = 0; zero && i < 100; i++)
            zero = c[i] == 0;
        CHECK(zero, "a refused calloc: not a zeroed arena block");
        void *m16 = nullptr, *m64 = nullptr;
        CHECK(lsfg_posix_memalign(&m16, 16, 200) == 0 && in_region(m16), "a refused posix_memalign(16)");
        CHECK(lsfg_posix_memalign(&m64, 64, 200) == 12, "posix_memalign(64) refused by the game cannot come from the arena");
        lsfg_heap_scope(1);
        void *b = lsfg_malloc(64);
        CHECK(b && in_region(b), "inside a compile");
        lsfg_heap_scope(-1);
        unsigned long long n = 0, bytes = 0;
        lsfg_heap_rescued(&n, &bytes);
        CHECK(n == 3 && bytes == 400, "rescued %llu (%llu bytes): 3 (400) expected", n, bytes);
        lsfg_free(a);
        lsfg_free(c);
        lsfg_free(m16);
        lsfg_free(b);
        g_sys_refuse = 0;
        CHECK(more().largest == whole, "rescued blocks did not all come back (largest %zu)", more().largest);
        CHECK(lsfg_heap_arena_check() == 0, "walker faults after the rescue");
    }
    CHECK(g_sys_foreign == 0, "the game's free saw %d pointers it never gave", g_sys_foreign);

    if (fails) {
        std::printf("%d heap arena checks FAILED\n", fails);
        return 1;
    }
    std::printf("all heap arena checks passed (%llu requests went to the game's heap, all in the overflow case)\n", misses());
    return 0;
}
