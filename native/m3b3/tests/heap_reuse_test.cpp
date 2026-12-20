/* Host test for heap.cpp's large-block reuse (2026-11-28). Build + run in WSL, from native/m3b3:
 *   g++ -O1 -std=c++17 -c -Dmalloc=lsfg_malloc -Dfree=lsfg_free -Dcalloc=lsfg_calloc -Drealloc=lsfg_realloc
 *       -Dposix_memalign=lsfg_posix_memalign -Daligned_alloc=lsfg_aligned_alloc -Dmemalign=lsfg_memalign
 *       heap.cpp -o /tmp/heap.o
 *   g++ -O1 -std=c++17 tests/heap_reuse_test.cpp /tmp/heap.o -o /tmp/heap_reuse_test && /tmp/heap_reuse_test */
// The console's direct-memory calls are stubbed with mmap; the "system allocator" is a counting stub
// that refuses big requests, like the game's tight libc heap.
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <sys/mman.h>

extern "C" {
void *lsfg_malloc(size_t);
void lsfg_free(void *);
void *lsfg_realloc(void *, size_t);
int lsfg_posix_memalign(void **, size_t, size_t);
size_t lsfg_heap_stack_taken(size_t *cap);
void lsfg_heap_init(void *(*)(size_t), void (*)(void *), void *(*)(size_t, size_t), void *(*)(void *, size_t),
                    int (*)(void **, size_t, size_t));
int g_kernel_allocs = 0;
int64_t sceKernelGetDirectMemorySize(void) { return INT64_C(0x355600000); }
int32_t sceKernelAllocateDirectMemory(int64_t, int64_t, size_t, size_t, int, int64_t *phys)
{
    g_kernel_allocs++;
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

static int g_sys_frees = 0;
static void *sys_malloc(size_t n) { return n >= (1u << 20) ? nullptr : std::malloc(n); } // tight heap: no big blocks
static void sys_free(void *p) { g_sys_frees++; std::free(p); }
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

int main()
{
    lsfg_heap_init(sys_malloc, sys_free, sys_calloc, sys_realloc, sys_pm);
    const size_t stack = 32u << 20;
    void *first = nullptr;
    // the driver: malloc + free a 32 MiB compiler stack for each of 76 pipelines
    for (int i = 0; i < 76; i++) {
        void *s = lsfg_malloc(stack);
        CHECK(s != nullptr, "compile %d: 32 MiB stack is NULL", i);
        CHECK(((uintptr_t)s & 0x3fff) == 0, "compile %d: stack not page aligned", i);
        if (i == 0)
            first = s;
        CHECK(s == first, "compile %d: did not reuse the freed stack", i);
        lsfg_free(s);
    }
    CHECK(g_kernel_allocs == 1, "76 compiles took %d kernel chunks (want 1)", g_kernel_allocs);
    size_t cap0 = 1;
    CHECK(lsfg_heap_stack_taken(&cap0) == 0 && cap0 == 0, "F4W S0: the stack block counted as taken too early");
    // the frame worker's 8 MiB stack, after bring-up: the chunk's unused end serves it, not the freed 32 MiB stack
    // (2026-12-17, seen in F8's LSFG launches: the compiler stack's block goes to a smaller request only when nothing else
    // fits), no new chunk
    void *w = lsfg_malloc(8u << 20);
    CHECK(w && w != first, "worker stack took the freed compiler stack while the chunk's end had room");
    CHECK(g_kernel_allocs == 1, "worker stack took a new kernel chunk");
    size_t cap1 = 1;
    CHECK(lsfg_heap_stack_taken(&cap1) == 0, "F4W S0: the stack block counted as taken");
    lsfg_free(w);
    // best fit among the smaller freed blocks: with a freed 32 MiB, 9 MiB and 8 MiB block, an 8 MiB request takes the 8
    void *big = lsfg_malloc(stack);  // = first
    void *nine = lsfg_malloc(9u << 20); // the chunk's end (the freed 8 MiB block is too small)
    CHECK(big == first && nine && nine != big && nine != w, "setup for best fit");
    lsfg_free(big);
    lsfg_free(nine);
    void *w2 = lsfg_malloc(8u << 20);
    CHECK(w2 == w, "8 MiB did not take the smallest freed block that fits");
    void *big2 = lsfg_malloc(stack);
    CHECK(big2 == first, "32 MiB did not reuse the freed stack");
    // live blocks are never handed out twice
    void *x = lsfg_malloc(8u << 20);
    CHECK(x != w2 && x != big2, "a live block was handed out again");
    // double free stays a no-op and never reaches the system allocator
    const int sf = g_sys_frees;
    lsfg_free(x);
    lsfg_free(x);
    CHECK(g_sys_frees == sf, "a direct block reached the system free");
    // realloc of a direct block copies and frees the old one for reuse
    unsigned char *r = (unsigned char *)lsfg_malloc(1u << 20);
    for (int i = 0; i < 4096; i++)
        r[i] = (unsigned char)i;
    unsigned char *r2 = (unsigned char *)lsfg_realloc(r, 2u << 20);
    CHECK(r2 && r2 != r, "realloc grow failed");
    bool same = true;
    for (int i = 0; i < 4096 && r2; i++)
        same = same && r2[i] == (unsigned char)i;
    CHECK(same, "realloc lost the contents");
    void *r3 = lsfg_malloc(1u << 20);
    CHECK(r3 == r, "realloc's old block was not reused");
    // posix_memalign honours a 2 MiB alignment
    void *al = nullptr;
    CHECK(lsfg_posix_memalign(&al, 0x200000, 3u << 20) == 0 && ((uintptr_t)al & 0x1fffff) == 0,
          "posix_memalign 2 MiB alignment");
    // small allocations still go to the system heap and come back there
    void *s = lsfg_malloc(64);
    lsfg_free(s);
    CHECK(g_sys_frees == sf + 1, "small block did not go back to the system free");
    std::printf("%s: kernel chunks %d\n", fails ? "FAILED" : "all heap reuse checks passed", g_kernel_allocs);
    return fails ? 1 : 0;
}
