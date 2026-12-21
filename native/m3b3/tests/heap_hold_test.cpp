/* Host test for heap.cpp's hold (2026-12-14, F4t: LSFG built beside FSR4 in the middle of a session). Build + run in
 * WSL, from native/m3b3 (or tests/run_heap_test.sh, with heap_reuse_test.cpp):
 *   g++ -O1 -std=c++17 -c -Dmalloc=lsfg_malloc -Dfree=lsfg_free -Dcalloc=lsfg_calloc -Drealloc=lsfg_realloc
 *       -Dposix_memalign=lsfg_posix_memalign -Daligned_alloc=lsfg_aligned_alloc -Dmemalign=lsfg_memalign
 *       heap.cpp -o /tmp/heap.o
 *   g++ -O1 -std=c++17 tests/heap_hold_test.cpp /tmp/heap.o -o /tmp/heap_hold_test && /tmp/heap_hold_test
 * The first console run of F4t closed the game in the middle of LSFG's 76 compiles, with 71.6 MiB of kernel memory
 * free. Without the hold a request under 32 MiB takes the freed compiler stack's block (best fit, ahead of the chunks'
 * ends) and the next compile's stack then takes a new 64 MiB chunk from the kernel - all but ~8 MiB of what the game
 * had. Held: the stack's block stays for the stack, a new chunk is the request's own size within the budget, and past
 * it nothing more comes from the kernel (counted). Unheld, nothing changed until hotfix 3 (21 Dec): the stack's block is
 * kept there too, by an own-size chunk without the hold's budget (heap_spare_test.cpp). */
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <sys/mman.h>

extern "C" {
void *lsfg_malloc(size_t);
void lsfg_free(void *);
void lsfg_heap_init(void *(*)(size_t), void (*)(void *), void *(*)(size_t, size_t), void *(*)(void *, size_t),
                    int (*)(void **, size_t, size_t));
void lsfg_heap_hold(int on, size_t budget);
void lsfg_heap_hold_stats(unsigned long long *refused, size_t *largest, size_t *taken);
size_t lsfg_heap_room(size_t *tail, int *chunks);
int g_kernel_allocs = 0;
size_t g_kernel_bytes = 0;
int64_t sceKernelGetDirectMemorySize(void) { return INT64_C(0x355600000); }
int32_t sceKernelAllocateDirectMemory(int64_t, int64_t, size_t len, size_t, int, int64_t *phys)
{
    g_kernel_allocs++;
    g_kernel_bytes += len;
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

static void *sys_malloc(size_t n) { return n >= (1u << 20) ? nullptr : std::malloc(n); } // tight heap: no big blocks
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

int main()
{
    const size_t M = 1u << 20, stack = 32 * M;
    lsfg_heap_init(sys_malloc, sys_free, sys_calloc, sys_realloc, sys_pm);
    unsigned long long refused = 0;
    size_t largest = 0, taken = 0, tail = 0;
    int chunks = 0;
    // the session so far: a compile's stack, then the first chunk's end filled - one freed 32 MiB block, 0.5 MiB of end
    void *first = lsfg_malloc(stack);
    void *fill = lsfg_malloc(31 * M + M / 2);
    CHECK(first && fill && g_kernel_allocs == 1, "setup: one 64 MiB chunk (%d)", g_kernel_allocs);
    lsfg_free(first);
    CHECK(lsfg_heap_room(&tail, &chunks) == stack && tail == M / 2 && chunks == 1, "room: the freed stack block, 0.5 MiB end");

    // held (the F4t build): a 1 MiB request leaves the stack's block alone and takes a 1 MiB chunk (the budget is 2)
    lsfg_heap_hold(1, 2 * M);
    void *a = lsfg_malloc(M);
    CHECK(a && a != first, "held: 1 MiB did not take the stack's block");
    CHECK(g_kernel_allocs == 2 && g_kernel_bytes == 64 * M + M, "held: a 1 MiB chunk, not 64 (%d, %zu)", g_kernel_allocs,
          g_kernel_bytes);
    lsfg_heap_hold_stats(&refused, &largest, &taken);
    CHECK(refused == 0 && taken == M, "held: 1 MiB taken (%llu, %zu)", refused, taken);
    // the next compile's stack takes its block again: nothing from the kernel
    void *s = lsfg_malloc(stack);
    CHECK(s == first && g_kernel_allocs == 2, "held: the stack did not get its block back");
    lsfg_free(s);
    // past the budget: refused, nothing from the kernel (the tight system heap gives nothing either)
    void *b = lsfg_malloc(2 * M);
    CHECK(b == nullptr && g_kernel_allocs == 2, "held: 2 MiB past the budget came from the kernel");
    lsfg_heap_hold_stats(&refused, &largest, &taken);
    CHECK(refused == 1 && largest == 2 * M && taken == M, "held: one refused, 2 MiB (%llu, %zu, %zu)", refused, largest,
          taken);
    // a request of the stack's size or more is not held back from the block
    void *s2 = lsfg_malloc(stack);
    CHECK(s2 == first, "held: a 32 MiB request did not take the 32 MiB block");
    lsfg_free(s2);
    lsfg_free(a);
    lsfg_heap_hold(0, 0);
    CHECK(lsfg_heap_room(&tail, &chunks) == stack && chunks == 2, "room after the hold: the stack block, 2 chunks");

    // held again: the budget counts from what was taken before
    lsfg_heap_hold(1, 2 * M);
    void *c = lsfg_malloc(2 * M);
    CHECK(c && c != first && g_kernel_allocs == 3, "held again: 2 MiB within the new budget (%d)", g_kernel_allocs);
    lsfg_heap_hold_stats(&refused, &largest, &taken);
    CHECK(taken == 3 * M && refused == 1, "held again: 3 MiB taken in all (%zu)", taken);
    lsfg_free(c);
    lsfg_heap_hold(0, 0);

    // unheld: the freed 1 MiB block serves 1 MiB. A 4 MiB request used to take the stack's block (best fit) and the next
    // stack a new 64 MiB chunk - what the hold was there to stop. Hotfix 3 (21 Dec, heap_spare_test.cpp): unheld too it
    // gets a chunk of its own size, and the stack its block
    void *d = lsfg_malloc(M);
    CHECK(d == a, "unheld: 1 MiB did not take the freed 1 MiB block");
    void *e = lsfg_malloc(4 * M);
    CHECK(e && e != first && g_kernel_allocs == 4 && g_kernel_bytes == 64 * M + M + 2 * M + 4 * M,
          "unheld: 4 MiB took the stack's block or no 4 MiB chunk (%d, %zu)", g_kernel_allocs, g_kernel_bytes);
    void *s3 = lsfg_malloc(stack);
    CHECK(s3 == first && g_kernel_allocs == 4, "unheld: the stack did not get its block back (%d, %zu)", g_kernel_allocs,
          g_kernel_bytes);
    std::printf("%s: kernel chunks %d (%zu MiB)\n", fails ? "FAILED" : "all heap hold checks passed", g_kernel_allocs,
                g_kernel_bytes >> 20);
    return fails ? 1 : 0;
}
