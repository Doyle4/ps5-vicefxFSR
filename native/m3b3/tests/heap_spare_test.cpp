/* Host test for heap.cpp's hotfix 3 (21 Dec, THIET-KE-HOTFIX3-E64.md): the compiler stack's freed 32 MiB block kept by a
 * kernel chunk of the request's own size. Run by tests/run_heap_test.sh (each case its own process: the heap's state is
 * global):
 *   heap_spare_test          the console's session (all39q): a 25 165 824-byte malloc outside a compile, with a 17 MiB
 *                            chunk end, used to take the stack's block - the next compile then took a new 64 MiB chunk
 *                            (kernel 77.5 -> 13.5 MiB). Now: a 24 MiB chunk, the stack reuses its block
 *   heap_spare_test refuse   the kernel refuses the mapping, then the chunk: the stack's block, as before; the next stack
 *                            takes the 64 MiB chunk and lsfg_heap_stack_ready says so before and after (the 4K gate)
 *   heap_spare_test cap      at most 32 MiB in own-size chunks a session; a chunk is whole MiB
 *   heap_spare_test slots    at least 4 MiB a chunk (small requests share its end); at most 4 such chunks */
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <sys/mman.h>

extern "C" {
void *lsfg_malloc(size_t);
void lsfg_free(void *);
int lsfg_posix_memalign(void **, size_t, size_t);
void lsfg_heap_init(void *(*)(size_t), void (*)(void *), void *(*)(size_t, size_t), void *(*)(void *, size_t),
                    int (*)(void **, size_t, size_t));
size_t lsfg_heap_room(size_t *tail, int *chunks);
size_t lsfg_heap_stack_taken(size_t *cap);
int lsfg_heap_stack_ready(void);
size_t lsfg_heap_spared(int *chunks);
int g_kernel_allocs = 0, g_kernel_refused = 0;
size_t g_kernel_bytes = 0;
bool g_refuse_alloc = false, g_refuse_map = false;
int64_t sceKernelGetDirectMemorySize(void) { return INT64_C(0x355600000); }
int32_t sceKernelAllocateDirectMemory(int64_t, int64_t, size_t len, size_t, int, int64_t *phys)
{
    if (g_refuse_alloc) {
        g_kernel_refused++;
        return (int32_t)0x8002000c; /* ENOMEM, as the console answers */
    }
    g_kernel_allocs++;
    g_kernel_bytes += len;
    *phys = 0x1000;
    return 0;
}
int32_t sceKernelMapDirectMemory(void **addr, size_t len, int, int, int64_t, size_t align)
{
    if (g_refuse_map) {
        g_kernel_refused++;
        return (int32_t)0x8002000c;
    }
    /* the console maps at the asked alignment (16 KiB pages); Linux mmap gives 4 KiB, so map more and align the base */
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

static const size_t M = 1u << 20, STACK = 32 * M;
static void *g_stack = nullptr;
/* the session so far: a compile's stack (freed), the first 64 MiB chunk's end filled but for `end` bytes */
static void setup(size_t end)
{
    g_stack = lsfg_malloc(STACK);
    void *fill = lsfg_malloc(32 * M - end);
    CHECK(g_stack && fill && g_kernel_allocs == 1 && g_kernel_bytes == 64 * M, "setup: one 64 MiB chunk (%d)", g_kernel_allocs);
    lsfg_free(g_stack);
    size_t tail = 0;
    int chunks = 0;
    CHECK(lsfg_heap_room(&tail, &chunks) == STACK && tail == end && chunks == 1, "setup: the freed stack block, the end %zu", tail);
    CHECK(lsfg_heap_stack_ready() == 1, "setup: the stack has its block");
}
static int done(const char *name)
{
    std::printf("%s: %s, kernel chunks %d (%zu MiB), refused %d\n", name, fails ? "FAILED" : "all checks passed", g_kernel_allocs,
                g_kernel_bytes >> 20, g_kernel_refused);
    return fails ? 1 : 0;
}

/* the console's session */
static int replay_case(void)
{
    size_t cap = 0, tail = 0;
    int chunks = 0, own = 0;
    setup(17 * M); /* the log: "largest freed block 32.0 MiB, chunk end 16.8 MiB" */
    void *big = lsfg_malloc(25165824); /* the request ps5-heap.txt named: 24 MiB, more than the end */
    CHECK(big && big != g_stack, "24 MiB took the stack's block");
    CHECK(lsfg_heap_stack_taken(&cap) == 0, "S0's note counts the stack's block as taken");
    CHECK(g_kernel_allocs == 2 && g_kernel_bytes == 64 * M + 24 * M, "24 MiB of kernel for it, not 64 (%d, %zu)", g_kernel_allocs,
          g_kernel_bytes);
    CHECK(lsfg_heap_spared(&own) == 24 * M && own == 1, "spared: %zu in %d", lsfg_heap_spared(nullptr), own);
    CHECK(lsfg_heap_room(&tail, &chunks) == STACK && chunks == 2 && tail == 17 * M, "the block is free, 2 chunks (%d)", chunks);
    CHECK(lsfg_heap_stack_ready() == 1, "the stack has its block: the 4K gate wants 8");
    memset(big, 0x5a, 25165824); /* all of it is ours */
    /* FSR4's build: every compile's stack is the same block, nothing from the kernel (it was 64 MiB here) */
    for (int i = 0; i < 20; i++) {
        void *s = lsfg_malloc(STACK);
        CHECK(s == g_stack && g_kernel_allocs == 2, "compile %d: stack %p (the block %p), %d kernel chunks", i, s, g_stack,
              g_kernel_allocs);
        CHECK(lsfg_heap_stack_ready() == 1, "compile %d: the stack is in use, not given away - still ready", i);
        lsfg_free(s);
    }
    /* the same request again after a free: its own block, no more kernel */
    lsfg_free(big);
    void *again = nullptr;
    CHECK(lsfg_posix_memalign(&again, 0x4000, 24 * M) == 0 && again == big && g_kernel_allocs == 2,
          "24 MiB again: block %p (first %p), %d kernel chunks", again, big, g_kernel_allocs);
    /* requests of the stack's size and more are not this rule's: 32 MiB takes the block, as always */
    void *s = lsfg_malloc(STACK);
    CHECK(s == g_stack && g_kernel_allocs == 2, "a 32 MiB request did not take the 32 MiB block");
    lsfg_free(s);
    CHECK(g_kernel_bytes == 88 * M, "the session: 88 MiB of kernel (it was 128) - %zu", g_kernel_bytes >> 20);
    return done("heap spare (the console's replay)");
}

/* the kernel refuses: the old path, and the gate's question answered either way */
static int refuse_case(void)
{
    size_t cap = 0;
    int own = 0;
    setup(M / 2);
    g_refuse_map = true; /* the chunk is given, its mapping is not */
    void *x = lsfg_malloc(M);
    g_refuse_map = false;
    CHECK(x == g_stack && lsfg_heap_stack_taken(&cap) == M && cap == STACK, "map refused: 1 MiB did not fall back to the stack's block");
    CHECK(lsfg_heap_spared(&own) == 0 && own == 0, "map refused: counted as given (%zu)", lsfg_heap_spared(nullptr));
    CHECK(lsfg_heap_stack_ready() == 0, "the block is given away: not ready (the gate wants 72)");
    lsfg_free(x);
    CHECK(lsfg_heap_stack_ready() == 1, "the block is back: ready");
    const int allocs0 = g_kernel_allocs;
    g_refuse_alloc = true;
    void *a = lsfg_malloc(24 * M);
    g_refuse_alloc = false;
    CHECK(a == g_stack && g_kernel_allocs == allocs0 && g_kernel_refused == 2, "refused: 24 MiB did not fall back to the stack's block (%d)",
          g_kernel_refused);
    CHECK(lsfg_heap_stack_ready() == 0, "E64 is pending: not ready");
    /* the next compile: the 64 MiB chunk (E64), as before hotfix 3 */
    const size_t bytes0 = g_kernel_bytes;
    void *s = lsfg_malloc(STACK);
    CHECK(s && s != g_stack && g_kernel_bytes == bytes0 + 64 * M, "the stack after the fallback: %zu MiB more", (g_kernel_bytes - bytes0) >> 20);
    CHECK(lsfg_heap_stack_ready() == 1, "E64 has landed (the new chunk's end holds a stack): ready, the gate wants 8");
    void *fill = lsfg_malloc(31 * M); /* the new chunk's end goes; the stack in use is still the stack */
    CHECK(fill && lsfg_heap_stack_ready() == 0, "a stack never freed yet is not known as one (the conservative answer)");
    lsfg_free(s);
    CHECK(lsfg_heap_stack_ready() == 1, "the new stack block is free: ready");
    void *s2 = lsfg_malloc(STACK);
    CHECK(s2 == s && lsfg_heap_stack_ready() == 1, "a compile holds its stack: ready");
    lsfg_free(s2);
    /* the kernel gives again: the next small request spares the new block */
    void *b = lsfg_malloc(8 * M);
    CHECK(b && b != s && b != g_stack && lsfg_heap_spared(&own) == 8 * M && own == 1, "8 MiB after the kernel came back: %zu in %d",
          lsfg_heap_spared(nullptr), own);
    return done("heap spare (the kernel refuses)");
}

/* 32 MiB in all */
static int cap_case(void)
{
    size_t cap = 0;
    int own = 0;
    setup(M / 2);
    /* a page-aligned posix_memalign is the same rule (an alignment the stack's block does not have never took the block:
     * that request is not this rule's) */
    void *al = nullptr;
    CHECK(lsfg_posix_memalign(&al, 0x4000, 4 * M + 4096) == 0 && al && al != g_stack && ((uintptr_t)al & 0x3fff) == 0,
          "4 MiB + 4 KiB at a page alignment: %p", al);
    CHECK(g_kernel_bytes == 64 * M + 5 * M && lsfg_heap_spared(&own) == 5 * M && own == 1, "its chunk: whole MiB (%zu)",
          g_kernel_bytes >> 20);
    memset(al, 1, 4 * M + 4096);
    void *a = lsfg_malloc(20 * M);
    CHECK(a && a != g_stack && lsfg_heap_spared(&own) == 25 * M && own == 2, "20 MiB: %zu in %d", lsfg_heap_spared(nullptr), own);
    CHECK(lsfg_heap_stack_taken(&cap) == 0 && lsfg_heap_stack_ready() == 1, "the block is kept so far");
    const int allocs0 = g_kernel_allocs;
    void *b = lsfg_malloc(10 * M); /* 25 + 10 > 32: the old path */
    CHECK(b == g_stack && g_kernel_allocs == allocs0 && lsfg_heap_stack_taken(&cap) == 10 * M,
          "10 MiB past the cap: block %p (the stack's %p), %d kernel chunks", b, g_stack, g_kernel_allocs);
    CHECK(lsfg_heap_spared(&own) == 25 * M && own == 2 && lsfg_heap_stack_ready() == 0, "past the cap: nothing more given, not ready");
    lsfg_free(b);
    void *c = lsfg_malloc(7 * M); /* 25 + 7 = 32: still within */
    CHECK(c && c != g_stack && lsfg_heap_spared(&own) == 32 * M && own == 3, "7 MiB to the cap exactly: %zu in %d",
          lsfg_heap_spared(nullptr), own);
    CHECK(g_kernel_bytes == 64 * M + 32 * M, "never more than the block it protects (%zu)", g_kernel_bytes >> 20);
    return done("heap spare (the 32 MiB cap)");
}

/* 4 MiB at least, 4 chunks at most */
static int slots_case(void)
{
    size_t cap = 0;
    int own = 0;
    setup(128 * 1024);
    void *a = lsfg_malloc(300 * 1024);
    CHECK(a && a != g_stack && g_kernel_bytes == 64 * M + 4 * M && lsfg_heap_spared(&own) == 4 * M, "300 KiB: a 4 MiB chunk (%zu)",
          g_kernel_bytes >> 20);
    void *b = lsfg_malloc(M);
    CHECK(b && b != g_stack && g_kernel_allocs == 2, "1 MiB: the new chunk's end, no kernel (%d)", g_kernel_allocs);
    void *v[3];
    for (int i = 0; i < 3; i++) {
        v[i] = lsfg_malloc(4 * M);
        CHECK(v[i] && v[i] != g_stack && g_kernel_allocs == 3 + i, "4 MiB #%d: its own chunk (%d)", i, g_kernel_allocs);
    }
    CHECK(lsfg_heap_spared(&own) == 16 * M && own == 4 && lsfg_heap_stack_taken(&cap) == 0, "4 chunks, 16 MiB (%d)", own);
    void *c = lsfg_malloc(5 * M); /* a fifth: the old path */
    CHECK(c == g_stack && g_kernel_allocs == 5 && lsfg_heap_stack_taken(&cap) == 5 * M, "the fifth chunk was given (%d)", g_kernel_allocs);
    return done("heap spare (4 MiB at least, 4 chunks at most)");
}

int main(int argc, char **argv)
{
    lsfg_heap_init(sys_malloc, sys_free, sys_calloc, sys_realloc, sys_pm);
    if (argc > 1 && !strcmp(argv[1], "refuse"))
        return refuse_case();
    if (argc > 1 && !strcmp(argv[1], "cap"))
        return cap_case();
    if (argc > 1 && !strcmp(argv[1], "slots"))
        return slots_case();
    return replay_case();
}
