/* Host test for issue #12 (PS5 Pro 13.60, ViceFX 1.0.0; heap_pool.h): the module heap on a Pro, where the kernel has
 * ~94 MiB of direct memory free at module start. Run by tests/run_heap_test.sh (each case its own process):
 *   heap_pro_pool_test        the fix: the pool's last 224 MiB are the heap's first chunk - the probe takes no kernel,
 *                             the 32 MiB test block and the 80 MiB arena fit, the 24 MiB capture leaves the compiler
 *                             stack's block alone, every compile reuses it, nothing comes from the kernel
 *   heap_pro_pool_test nofix  without the fix: one 64 MiB kernel chunk, the 80 MiB arena refused (the console's log);
 *                             hotfix 3 keeps the stack's block (6 MiB of kernel left), but the arena stays 32 MiB and
 *                             finds no extension
 *   heap_pro_pool_test slice  m3_heap_pool_slice: a Pro's 978 MiB -> 224, a base PS5's 0 -> 0, a small pool -> 0 */
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <sys/mman.h>

#include "../heap_pool.h"

extern "C" {
void *lsfg_malloc(size_t);
void lsfg_free(void *);
void lsfg_heap_init(void *(*)(size_t), void (*)(void *), void *(*)(size_t, size_t), void *(*)(void *, size_t),
                    int (*)(void **, size_t, size_t));
bool lsfg_heap_probe(void);
void lsfg_heap_add_chunk(void *base, size_t size);
size_t lsfg_heap_stack_taken(size_t *cap);
int lsfg_heap_stack_ready(void);
static const size_t M = 1u << 20;
size_t g_kernel_free = 94 * M; /* the Pro's kernel at module start (ps5-fsr4-f4.txt: 30.0 MiB after one 64 MiB chunk) */
int g_kernel_allocs = 0, g_kernel_refused = 0;
int64_t sceKernelGetDirectMemorySize(void) { return INT64_C(0x355600000); }
int32_t sceKernelAllocateDirectMemory(int64_t, int64_t, size_t len, size_t, int, int64_t *phys)
{
    if (len > g_kernel_free) {
        g_kernel_refused++;
        return (int32_t)0x8002000c;
    }
    g_kernel_free -= len;
    g_kernel_allocs++;
    *phys = 0x1000;
    return 0;
}
int32_t sceKernelMapDirectMemory(void **addr, size_t len, int, int, int64_t, size_t align)
{
    if (align < 4096)
        align = 4096;
    void *p = mmap(nullptr, len + align, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
    if (p == MAP_FAILED)
        return -1;
    *addr = (void *)(((uintptr_t)p + align - 1) & ~(uintptr_t)(align - 1));
    return 0;
}
}

static void *sys_malloc(size_t n) { return n >= (1u << 20) ? nullptr : std::malloc(n); } // the game's heap: no big blocks
static void sys_free(void *p) { std::free(p); }
static void *sys_calloc(size_t a, size_t b) { return std::calloc(a, b); }
static void *sys_realloc(void *p, size_t n) { return std::realloc(p, n); }
static int sys_pm(void **m, size_t a, size_t n) { return posix_memalign(m, a, n); }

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

static const size_t STACK = 32 * M, CAPTURE = 25165824; /* ps5-heap.txt's request outside a compile */

static int done(const char *name)
{
    std::printf("%s: %s, kernel chunks %d, refused %d, kernel free %zu MiB\n", name, fails ? "FAILED" : "all checks passed",
                g_kernel_allocs, g_kernel_refused, g_kernel_free >> 20);
    return fails ? 1 : 0;
}

/* module start as lsfg_test.cpp runs it: the test block, the arena, then the session's first compile (its stack freed) */
static void module_start(void **test_block, void **arena, void **stack)
{
    *test_block = lsfg_malloc(STACK);
    *arena = lsfg_malloc(80 * M);
    *stack = lsfg_malloc(STACK);
    if (*stack)
        lsfg_free(*stack);
}

static int fix_case(void)
{
    const uint64_t pool = 978 * M; /* the driver's part of the Pro's pool (ps5-fg-loader.txt) */
    const uint64_t slice = m3_heap_pool_slice(pool);
    CHECK(slice == 224 * M, "slice %llu", (unsigned long long)slice);
    void *mem = mmap(nullptr, slice, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
    CHECK(mem != MAP_FAILED, "mmap");
    lsfg_heap_add_chunk(mem, slice);
    CHECK(lsfg_heap_probe() && g_kernel_allocs == 0, "the probe takes no kernel chunk (%d)", g_kernel_allocs);
    void *tb = nullptr, *ar = nullptr, *st = nullptr;
    module_start(&tb, &ar, &st);
    const uint8_t *lo = (const uint8_t *)mem, *hi = lo + slice;
    CHECK(tb && ar && st, "test block %p, arena %p, stack %p", tb, ar, st);
    CHECK((const uint8_t *)ar >= lo && (const uint8_t *)ar + 80 * M <= hi, "the 80 MiB arena is in the pool's slice");
    memset(ar, 0x5a, 80 * M);
    void *cap = lsfg_malloc(CAPTURE);
    size_t capb = 0;
    CHECK(cap && cap != st, "the capture took the stack's block");
    CHECK(lsfg_heap_stack_taken(&capb) == 0, "no S0 note");
    CHECK(lsfg_heap_stack_ready() == 1, "the next compile's stack is ready");
    for (int i = 0; i < 20; i++) { /* FSR3's resolve, FSR4's chains */
        void *s = lsfg_malloc(STACK);
        CHECK(s == st, "compile %d: stack %p, the block %p", i, s, st);
        lsfg_free(s);
    }
    void *other = lsfg_malloc(26 * M); /* the 26 MiB request a base PS5 logs */
    CHECK(other && (const uint8_t *)other >= lo && (const uint8_t *)other < hi, "26 MiB from the slice's end");
    CHECK(g_kernel_allocs == 0 && g_kernel_free == 94 * M, "the kernel untouched (%d chunks)", g_kernel_allocs);
    return done("heap_pro_pool_test");
}

static int old_case(void)
{
    CHECK(lsfg_heap_probe() && g_kernel_allocs == 1 && g_kernel_free == 30 * M, "one 64 MiB chunk, 30 MiB left");
    void *tb = nullptr, *ar = nullptr, *st = nullptr;
    module_start(&tb, &ar, &st);
    CHECK(tb && !ar && st, "the 80 MiB arena refused, as the log says (%p)", ar);
    /* hotfix 3 (the release after the report): the capture gets a 24 MiB kernel chunk of its own, 6 MiB stay */
    void *cap = lsfg_malloc(CAPTURE);
    CHECK(cap && cap != st && g_kernel_free == 6 * M, "hotfix 3's own-size chunk (kernel free %zu MiB)", g_kernel_free >> 20);
    CHECK(lsfg_heap_stack_ready() == 1, "the stack keeps its block");
    /* but the arena is only the 32 MiB test block (F4 sized it 80 for LSFG + MOTION + FSR4's kernels): FSR4's compiles
     * outgrow it, and the kernel has 6 MiB left for its 16 MiB extensions */
    std::printf("nofix: arena %s, kernel free %zu MiB\n", ar ? "80 MiB" : "REFUSED (32 MiB only)", g_kernel_free >> 20);
    return done("heap_pro_pool_test nofix");
}

static int slice_case(void)
{
    CHECK(m3_heap_pool_slice(978 * M) == 224 * M, "a Pro");
    CHECK(m3_heap_pool_slice(0) == 0, "a base PS5");
    CHECK(m3_heap_pool_slice(767 * M) == 0, "a small pool");
    CHECK(m3_heap_pool_slice(768 * M) == 224 * M, "the edge");
    return done("heap_pro_pool_test slice");
}

int main(int argc, char **argv)
{
    lsfg_heap_init(sys_malloc, sys_free, sys_calloc, sys_realloc, sys_pm);
    const char *c = argc > 1 ? argv[1] : "";
    if (!strcmp(c, "nofix"))
        return old_case();
    if (!strcmp(c, "slice"))
        return slice_case();
    return fix_case();
}
