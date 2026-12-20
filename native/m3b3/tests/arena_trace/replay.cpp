/* replay malloc traces (mtrace.so records) through heap.cpp's allocator with its compile arena.
 * usage: replay <MiB>[+<MiB>] trace1.bin [trace2.bin ...] - the arena's blocks (lsfg_heap_arena, one call each), then each
 * trace as one compile inside its own scope, in order. Every block carries its id in its first bytes, checked at free /
 * realloc. Prints one line a trace; exit 3 when a block's contents were lost. */
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <unordered_map>
#include <sys/mman.h>
extern "C" {
void *lsfg_malloc(size_t); void lsfg_free(void *); void *lsfg_calloc(size_t, size_t); void *lsfg_realloc(void *, size_t);
int lsfg_posix_memalign(void **, size_t, size_t);
void lsfg_heap_init(void *(*)(size_t), void (*)(void *), void *(*)(size_t, size_t), void *(*)(void *, size_t), int (*)(void **, size_t, size_t));
void lsfg_heap_arena(void *, size_t); void lsfg_heap_scope(int);
void lsfg_heap_arena_stats(size_t *, size_t *, size_t *, size_t *, unsigned long long *, unsigned long long *);
void lsfg_heap_arena_misses(unsigned long long *, size_t *);
void lsfg_heap_arena_more(size_t *, size_t *, size_t *, size_t *, int *, size_t *, unsigned long long *) __attribute__((weak));
int lsfg_heap_arena_check(void) __attribute__((weak));
int64_t sceKernelGetDirectMemorySize(void) { return INT64_C(0x355600000); }
int32_t sceKernelAllocateDirectMemory(int64_t, int64_t, size_t, size_t, int, int64_t *phys) { *phys = 0x1000; return 0; }
int32_t sceKernelMapDirectMemory(void **addr, size_t len, int, int, int64_t, size_t)
{
    void *p = mmap(nullptr, len, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
    if (p == MAP_FAILED) return -1;
    *addr = p; return 0;
}
}
static unsigned long long g_sys_n = 0, g_sys_b = 0;
static void *sys_malloc(size_t n) { g_sys_n++; g_sys_b += n; return std::malloc(n); }
static void sys_free(void *p) { std::free(p); }
static void *sys_calloc(size_t a, size_t b) { g_sys_n++; g_sys_b += a * b; return std::calloc(a, b); }
static void *sys_realloc(void *p, size_t n) { g_sys_n++; g_sys_b += n; return std::realloc(p, n); }
static int sys_pm(void **m, size_t a, size_t n) { g_sys_n++; g_sys_b += n; return posix_memalign(m, a, n); }
struct rec { uint32_t op, tid; uint64_t a, b, c; };
int main(int argc, char **argv)
{
    lsfg_heap_init(sys_malloc, sys_free, sys_calloc, sys_realloc, sys_pm);
    for (const char *a = argv[1]; *a;) {
        char *e = nullptr;
        const size_t asz = (size_t)strtoul(a, &e, 10) << 20;
        void *ar = mmap(nullptr, asz, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
        lsfg_heap_arena(ar, asz);
        a = *e == '+' ? e + 1 : e;
    }
    int lost = 0;
    uint64_t id = 0;
    for (int t = 2; t < argc; t++) {
        FILE *f = fopen(argv[t], "rb"); fseek(f, 0, SEEK_END); const long n = ftell(f) / (long)sizeof(rec); fseek(f, 0, SEEK_SET);
        rec *r = (rec *)std::malloc((size_t)n * sizeof(rec));
        if (fread(r, sizeof(rec), (size_t)n, f) != (size_t)n) return 1;
        fclose(f);
        struct live_t { void *p; size_t sz; uint64_t id; };
        std::unordered_map<uint64_t, live_t> m; /* trace ptr -> replay block */
        size_t live = 0, live_peak = 0, nsmall = 0, nlive = 0, nlive_at_peak = 0;
        const unsigned long long s0n = g_sys_n, s0b = g_sys_b;
        lsfg_heap_scope(1);
        for (long i = 0; i < n; i++) {
            const rec &e = r[i];
            void *p = nullptr; size_t sz = e.b;
            if (e.op == 9) continue;
            auto chk = [&](const live_t &b, void *at, size_t n) {
                if (n >= 8 && b.sz >= 8 && memcmp(at, &b.id, 8) != 0) lost++;
            };
            if (e.op == 2) {
                auto it = m.find(e.a);
                if (it != m.end()) {
                    chk(it->second, it->second.p, it->second.sz);
                    if (it->second.sz < 262144) live -= it->second.sz, nlive--;
                    lsfg_free(it->second.p); m.erase(it);
                }
                continue;
            }
            uint64_t keep_id = 0;
            if (e.op == 4) {
                auto it = m.find(e.a);
                if (e.a && it != m.end()) {
                    if (it->second.sz < 262144) live -= it->second.sz, nlive--;
                    const live_t old = it->second;
                    p = lsfg_realloc(old.p, sz); m.erase(it);
                    if (!sz) continue;
                    if (p) chk(old, p, sz < old.sz ? sz : old.sz);
                    keep_id = old.sz >= 8 && sz >= 8 ? old.id : 0;
                } else p = lsfg_malloc(sz);
            } else if (e.op == 1) p = lsfg_malloc(sz);
            else if (e.op == 3) p = lsfg_calloc(1, sz);
            else if (e.op == 5) { if (lsfg_posix_memalign(&p, e.a < 8 ? 8 : e.a, sz)) p = nullptr; }
            if (!p) { printf("NULL for op %u size %zu at %ld\n", e.op, sz, i); return 2; }
            if (sz < 262144) { live += sz; nsmall++; nlive++; if (live > live_peak) live_peak = live, nlive_at_peak = nlive; }
            const uint64_t bid = keep_id ? keep_id : ++id;
            if (sz >= 8 && !keep_id) memcpy(p, &bid, 8);
            m[e.c] = {p, sz, bid};
        }
        lsfg_heap_scope(-1);
        size_t a_size, a_used, a_live, a_peak; unsigned long long a_allocs, a_full, mb; size_t mmax;
        lsfg_heap_arena_stats(&a_size, &a_used, &a_live, &a_peak, &a_allocs, &a_full);
        lsfg_heap_arena_misses(&mb, &mmax);
        const char *nm = strrchr(argv[t], '/');
        printf("%s: %zu small allocs, asked live peak %zu KiB (%zu blocks then), left %zu KiB | arena %zu KiB, high/cut %zu, live %zu, "
               "live peak %zu KiB; misses %llu (%llu KiB in all); system-heap calls this trace %llu (%llu KiB)",
               nm ? nm + 1 : argv[t], nsmall, live_peak >> 10, nlive_at_peak, live >> 10, a_size >> 10, a_used >> 10, a_live >> 10,
               a_peak >> 10, a_full, mb >> 10, g_sys_n - s0n, (g_sys_b - s0b) >> 10);
        if (lsfg_heap_arena_more) {
            size_t sp, sa, en, ep, lf; int et; unsigned long long bf;
            lsfg_heap_arena_more(&sp, &sa, &en, &ep, &et, &lf, &bf);
            printf(" | this scope: high %zu KiB, asked %zu KiB; extensions now %zu KiB, at most %zu KiB, taken %d; largest free %zu KiB; bad frees %llu",
                   sp >> 10, sa >> 10, en >> 10, ep >> 10, et, lf >> 10, bf);
        }
        if (lsfg_heap_arena_check) printf(" | walker faults %d", lsfg_heap_arena_check());
        printf("\n");
        /* one machine-readable line a trace for run_arena_trace.sh (KiB; -1: the old allocator has no such number) */
        size_t sp = a_used, sa = live_peak, en = 0; long et = -1; int wf = 0;
        if (lsfg_heap_arena_more) {
            size_t ep, lf; int t2; unsigned long long bf;
            lsfg_heap_arena_more(&sp, &sa, &en, &ep, &t2, &lf, &bf);
            et = t2;
        }
        if (lsfg_heap_arena_check) wf = lsfg_heap_arena_check();
        printf("R %s asked=%zu scope_high=%zu high=%zu misses=%llu ext_taken=%ld ext_now=%zu walker=%d lost=%d\n",
               nm ? nm + 1 : argv[t], live_peak >> 10, sp >> 10, a_used >> 10, a_full, et, en >> 10, wf, lost);
        /* blocks the trace never freed stay live (like the driver's pipeline objects) */
        std::free(r);
    }
    if (lost) printf("LOST %d blocks' contents\n", lost);
    return lost ? 3 : 0;
}
