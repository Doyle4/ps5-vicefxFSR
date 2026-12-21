/* heap.cpp - M3c: override the module allocator so LARGE allocations (the driver's
 * 32 MB shader-compiler stack, ps5vk_pipeline.c PS5VK_COMPILE_STACK_BYTES) come
 * from GPU direct memory instead of the anonymous-mmap heap. In the game the
 * anonymous heap is tight (a 20 MB anonymous mmap fails) but direct memory has
 * >1 GiB free, and the driver already uses it for every GPU buffer. Without this
 * the compiler's pthread stack falls back to the small caller stack and the
 * ACO/SPIR-V compiler overflows it -> SIGSEGV in vkCreateComputePipelines.
 *
 * Small allocations (< 256 KiB) keep going to the system allocator (libSceLibcInternal),
 * whose address the loader stores in the shared struct (fn_malloc/fn_free/...). */
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <fcntl.h>
#include <unistd.h>

#define LSFG_LARGE_MIN   (256u * 1024u)     /* >= this -> direct memory */
#define LSFG_CHUNK       (64u * 1024u * 1024u)
#define LSFG_DIRECT_TYPE 12
#define LSFG_DIRECT_PROT 0x33
#define LSFG_PAGE        0x4000u            /* PS5 page = 16 KiB */
#define LSFG_MAX_CHUNKS  12                 /* up to 768 MiB of large allocations */

extern "C" {
int64_t sceKernelGetDirectMemorySize(void);
int32_t sceKernelAllocateDirectMemory(int64_t, int64_t, size_t, size_t, int, int64_t *);
int32_t sceKernelMapDirectMemory(void **, size_t, int, int, int64_t, size_t);
}

/* system allocator, set once by lsfg_heap_init from the shared struct */
static void *(*g_malloc)(size_t) = nullptr;
static void (*g_free)(void *) = nullptr;
static void *(*g_calloc)(size_t, size_t) = nullptr;
static void *(*g_realloc)(void *, size_t) = nullptr;
static int (*g_posix_memalign)(void **, size_t, size_t) = nullptr;

extern "C" void lsfg_heap_init(void *(*m)(size_t), void (*f)(void *), void *(*c)(size_t, size_t),
                               void *(*r)(void *, size_t), int (*pm)(void **, size_t, size_t))
{
    g_malloc = m;
    g_free = f;
    g_calloc = c;
    g_realloc = r;
    g_posix_memalign = pm;
}

/* a bump allocator over direct-memory chunks. Large allocations are page-aligned
 * (pthread_attr_setstack needs it). A freed direct block goes back on a reuse list (best fit by its
 * capacity); chunk space itself is never returned.
 *
 * 2026-11-28 (13.00, run fg60-run2): the blocks used to be leaked on free. The driver mallocs and frees
 * a 32 MiB compiler stack for EVERY pipeline (ps5vk_pipeline.c PS5VK_COMPILE_STACK_BYTES), so 76
 * compiles wanted ~2.4 GiB of the 768 MiB cap: after ~24 the chunks were full (later compiles fell
 * back to a pthread-allocated stack), and the frame worker's 8 MiB stack then got NULL from both here
 * and the tight system heap -> "worker: stack 0 ... create -99", return 18, loop never armed. */
struct chunk { uint8_t *base; size_t size; size_t used; };
static chunk g_chunks[LSFG_MAX_CHUNKS];
static int g_nchunks = 0;

/* every direct block handed out: ptr, the size asked for (realloc copies that much), its capacity
 * (what it can be reused for) and whether it is free for reuse. A block must ALWAYS be recorded here:
 * free() of an unrecorded pointer goes to the system allocator, which must never see a direct block. */
#define LSFG_MAX_LARGE 512
struct large_rec { void *ptr; size_t size; size_t cap; bool freed; };
static large_rec g_large[LSFG_MAX_LARGE];
static int g_nlarge = 0;

/* 2026-12-02 diagnostics: /data/viceFx/ps5-heap.txt. A large request the direct chunks had no room for is written at once
 * (the process may not live to report it: on 13.00 the game closed inside the shader compiler when MOTION's resolve
 * grew), and lsfg_heap_dump() writes the chunks and the block table. No allocation and no formatting library here:
 * open / write / close only. At most 160 lines a session. */
static int g_heap_notes = 0;
static char *put_s(char *o, const char *t)
{
    while (*t)
        *o++ = *t++;
    return o;
}
static char *put_u(char *o, unsigned long long v)
{
    char t[24];
    int n = 0;
    do {
        t[n++] = (char)('0' + v % 10);
        v /= 10;
    } while (v);
    while (n)
        *o++ = t[--n];
    return o;
}
static char *put_x(char *o, unsigned long long v)
{
    static const char hx[] = "0123456789abcdef";
    char t[20];
    int n = 0;
    do {
        t[n++] = hx[v & 15u];
        v >>= 4;
    } while (v);
    o = put_s(o, "0x");
    while (n)
        *o++ = t[--n];
    return o;
}
static void heap_write(const char *b, size_t n)
{
    const int first = g_heap_notes++ == 0;
    const int fd = open("/data/viceFx/ps5-framegen-logs/ps5-heap.txt", O_WRONLY | O_CREAT | (first ? O_TRUNC : O_APPEND), 0666);
    if (fd >= 0) {
        (void)!write(fd, b, n);
        close(fd);
    }
}

/* the module allocates from several threads (its own, the driver's compile thread, the frame worker) */
static volatile int g_heap_lock = 0;
static void heap_lock(void)
{
    while (__atomic_exchange_n(&g_heap_lock, 1, __ATOMIC_ACQUIRE))
#if defined(__x86_64__) || defined(__i386__)
        __asm__ volatile("pause");
#elif defined(__aarch64__) || defined(__arm__)
        __asm__ volatile("yield");
#else
        __atomic_signal_fence(__ATOMIC_ACQUIRE);
#endif
}
static void heap_unlock(void)
{
    __atomic_store_n(&g_heap_lock, 0, __ATOMIC_RELEASE);
}

/* diagnostics: how the kernel answered the chunk requests (13.00 under the backport shim: the 64 MiB
 * type-12 chunks appear never to allocate late from the module's thread - see lsfg_heap_stats) */
static int32_t g_kernel_alloc_rc = 0, g_kernel_map_rc = 0;
static int g_kernel_tries = 0;

static void *record_new(void *p, size_t size)
{
    g_large[g_nlarge].ptr = p;
    g_large[g_nlarge].size = size;
    g_large[g_nlarge].cap = size;
    g_large[g_nlarge].freed = false;
    g_nlarge++;
    return p;
}

/* 2026-12-14 (F4t, fsr4/fsr4_f4t.inc): the hold, while LSFG is built beside FSR4 in the middle of a session. On a
 * base PS5 there the kernel has ~72 MiB free - a new 64 MiB chunk would leave the game ~8 (the first console run of
 * F4t closed the game in the middle of that build). While held: a new chunk is the request's own size (whole MiB), and
 * only while the chunks taken so held stay within the hold's budget - past it the request goes on as if the chunks
 * were all taken (the system heap, noted in /data/viceFx/ps5-framegen-logs/ps5-heap.txt); and a request under the compiler
 * stack's size takes no freed block of that size or more, which the next compile's 32 MiB stack needs. Counted for
 * the build's checks (lsfg_heap_hold_stats). Off by default: nothing changes for any other build or time. */
#define LSFG_HOLD_KEEP (32u * 1024u * 1024u) /* ps5vk_pipeline.c PS5VK_COMPILE_STACK_BYTES */
#define LSFG_HOLD_STEP (1024u * 1024u)
static volatile int g_hold = 0;
static size_t g_hold_budget = 0, g_hold_taken = 0; /* the kernel bytes held chunks may take, and took */
static unsigned long long g_hold_refused = 0;      /* new chunks the hold refused */
static size_t g_hold_refused_max = 0;              /* the largest request among them */

/* 2026-12-16 (F4W S0, THIET-KE-F4W-ONE-GEN.md 0.1): the first request under the compiler stack's size that took a freed
 * block of that size or more (outside the hold, which never gives it). The next compile then finds no stack block and
 * bumps a new one - with the second chunk full, a third 64 MiB chunk from the kernel ("E64"). Kept once (no behaviour
 * change): what asked, how much, from where (the caller's return address), the block it took and the chunks then; the
 * caller writes the note to ps5-heap.txt after the lock (heap_stack_note), lsfg_heap_stack_taken reads it back */
static size_t g_stack_taken = 0, g_stack_taken_cap = 0;
static const char *g_stack_taken_what = nullptr;
static const void *g_stack_taken_by = nullptr;
static int g_stack_taken_chunks = 0, g_stack_taken_scope = 0;
static int g_stack_note_due = 0;
static int g_stack_rec = -1; /* hotfix 3: the record a block asked at the stack's size was last freed from (lsfg_heap_stack_ready) */
static volatile int g_arena_scope = 0; /* the arena (below): > 0 while a pipeline is compiled (lsfg_heap_scope) */

/* the best-fitting freed block for a request (-1: none); skip_stack: not one of the compiler stack's size or more */
static int da_best_locked(size_t size, size_t align, bool skip_stack)
{
    int best = -1;
    for (int i = 0; i < g_nlarge; i++) {
        const large_rec *r = &g_large[i];
        if (skip_stack && r->cap >= LSFG_HOLD_KEEP)
            continue;
        if (r->freed && r->cap >= size && ((uintptr_t)r->ptr & (align - 1)) == 0 &&
            (best < 0 || r->cap < g_large[best].cap))
            best = i;
    }
    return best;
}
/* a chunk's unused end, recorded (the caller checked there is a record free), or nullptr */
static void *da_chunk_end_locked(size_t size, size_t align)
{
    for (int i = 0; i < g_nchunks; i++) {
        /* align the ADDRESS, not the offset: the mapped base is only 16 KiB-aligned, so a 2 MiB
         * request needs base+off aligned (the old code aligned off alone and broke the contract) */
        size_t off = g_chunks[i].used;
        const size_t mis = ((uintptr_t)g_chunks[i].base + off) & (align - 1);
        if (mis)
            off += align - mis;
        if (off <= g_chunks[i].size && size <= g_chunks[i].size - off) {
            void *p = g_chunks[i].base + off;
            g_chunks[i].used = off + size;
            return record_new(p, size);
        }
    }
    return nullptr;
}

/* a freed block put back in use; the first request under the stack's size to take the compiler stack's block is noted
 * (F4W S0) */
static void *da_use_locked(int best, size_t size, const char *what, const void *by)
{
    if (g_stack_taken == 0 && size < LSFG_HOLD_KEEP && g_large[best].cap >= LSFG_HOLD_KEEP) {
        g_stack_taken = size; /* F4W S0: once, the request that took the compiler stack's block */
        g_stack_taken_cap = g_large[best].cap;
        g_stack_taken_what = what;
        g_stack_taken_by = by;
        g_stack_taken_chunks = g_nchunks;
        g_stack_taken_scope = __atomic_load_n(&g_arena_scope, __ATOMIC_ACQUIRE);
        g_stack_note_due = 1;
    }
    g_large[best].freed = false;
    g_large[best].size = size;
    return g_large[best].ptr;
}
/* direct_alloc_locked's mode (2026-12-17, the compile arena's extensions) */
#define DA_KEEP_STACK 1u /* as under the hold: no freed block of the compiler stack's size, a new chunk only of the request's size */
#define DA_NO_KERNEL 2u  /* no new kernel chunk */
/* a new chunk of `need` bytes (whole pages) from the kernel, or nullptr (the rcs are kept for the logs) */
static chunk *da_kernel_chunk_locked(size_t need)
{
    int64_t phys = -1;
    g_kernel_tries++;
    g_kernel_alloc_rc = sceKernelAllocateDirectMemory(0, sceKernelGetDirectMemorySize(), need, LSFG_PAGE,
                                                      LSFG_DIRECT_TYPE, &phys);
    if (g_kernel_alloc_rc != 0)
        return nullptr;
    void *addr = nullptr;
    g_kernel_map_rc = sceKernelMapDirectMemory(&addr, need, LSFG_DIRECT_PROT, 0, phys, LSFG_PAGE);
    if (g_kernel_map_rc != 0 || !addr)
        return nullptr;
    chunk *ch = &g_chunks[g_nchunks++];
    ch->base = (uint8_t *)addr;
    ch->size = need;
    ch->used = 0;
    return ch;
}
/* the first block of a chunk just taken, recorded (the caller checked there is a record free) */
static void *da_chunk_first_locked(chunk *ch, size_t size, size_t align)
{
    size_t off = 0;
    const size_t mis = (uintptr_t)ch->base & (align - 1);
    if (mis)
        off = align - mis;
    void *p = ch->base + off;
    ch->used = off + size;
    return record_new(p, size);
}
/* a chunk of the request's own size: whole MiB, with room for an alignment over a page (the hold's sizing) */
static size_t da_own_need(size_t size, size_t align)
{
    const size_t need = size + (align > LSFG_PAGE ? align : 0);
    return (need + LSFG_HOLD_STEP - 1) / LSFG_HOLD_STEP * LSFG_HOLD_STEP;
}

/* hotfix 3 (21 Dec, THIET-KE-HOTFIX3-E64.md; THIET-KE-F4W-ONE-GEN.md 0.1 / S6): a request under the compiler stack's
 * size, outside the hold, that has nothing left but the stack's freed 32 MiB block takes a kernel chunk of its own size
 * and leaves the block for the stack. The console's ps5-heap.txt (S0's note) named a 25 165 824-byte malloc and a
 * 27 197 504-byte posix_memalign, both outside a compile: each took the block, the next compile then took a new 64 MiB
 * chunk - the kernel 77.5 -> 13.5 MiB, FSR3's build (24 wanted) and Output 4K (64 wanted) waited for ever. An own chunk
 * costs the request's 24-26 MiB, not 64. At least LSFG_SPARE_MIN (small requests then share its end); at most
 * LSFG_SPARE_MAX in all and LSFG_SPARE_CHUNKS chunks a session, so a growing series of requests never costs more than
 * the block it protects nor the chunk slots the hold and the arena need. Past that, or the kernel refusing: the stack's
 * block, as before (S0's note says so). A line in ps5-heap.txt for each chunk and for the first refusal - made under the
 * lock, written by direct_alloc after it */
#define LSFG_SPARE_MIN (4u * 1024u * 1024u)
#define LSFG_SPARE_MAX LSFG_HOLD_KEEP
#define LSFG_SPARE_CHUNKS 4
static size_t g_spare_bytes = 0; /* the kernel bytes of the own-size chunks */
static int g_spare_chunks = 0;
static int g_spare_refused = 0;
static char g_da_note[640];
static size_t g_da_note_n = 0;
static char *da_note_head(size_t size, const char *what, const void *by, const char *verb)
{
    char *o = g_da_note; /* one line a call at the most (under 420 bytes), written before the next call's */
    o = put_s(o, verb);
    o = put_u(o, size);
    o = put_s(o, " bytes (");
    o = put_s(o, what ? what : "?");
    o = put_s(o, " from ");
    o = put_x(o, (unsigned long long)(uintptr_t)by);
    o = put_s(o, __atomic_load_n(&g_arena_scope, __ATOMIC_ACQUIRE) > 0 ? ", inside a pipeline compile)" : ", outside a pipeline compile)");
    return o;
}
static void *da_spare_locked(size_t size, size_t align, const char *what, const void *by, unsigned mode)
{
    size_t need = da_own_need(size, align);
    if (need < LSFG_SPARE_MIN)
        need = LSFG_SPARE_MIN;
    need = (need + LSFG_PAGE - 1) & ~(size_t)(LSFG_PAGE - 1);
    const char *why = nullptr;
    chunk *ch = nullptr;
    if (g_nchunks >= LSFG_MAX_CHUNKS)
        why = "no chunk slot left";
    else if (mode & DA_NO_KERNEL)
        why = "no kernel chunk allowed";
    else if (g_spare_chunks >= LSFG_SPARE_CHUNKS || g_spare_bytes + need > LSFG_SPARE_MAX)
        why = "32 MiB or 4 chunks given already this session";
    else if (!(ch = da_kernel_chunk_locked(need)))
        why = "the kernel refused it";
    if (!ch) {
        if (g_spare_refused++ == 0) {
            char *o = da_note_head(size, what, by, "heap: hotfix 3 - no chunk of its own for a request of ");
            o = put_s(o, ": ");
            o = put_s(o, why);
            o = put_s(o, " (");
            o = put_u(o, need >> 10);
            o = put_s(o, " KiB wanted, ");
            o = put_u(o, g_spare_bytes >> 10);
            o = put_s(o, " KiB given so far, last kernel rc ");
            o = put_x(o, (unsigned long long)(uint32_t)g_kernel_alloc_rc);
            o = put_s(o, " map rc ");
            o = put_x(o, (unsigned long long)(uint32_t)g_kernel_map_rc);
            o = put_s(o, ") - it takes the compiler stack's block, as before hotfix 3");
            *o++ = (char)10;
            g_da_note_n = (size_t)(o - g_da_note);
        }
        return nullptr;
    }
    g_spare_bytes += need;
    g_spare_chunks++;
    char *o = da_note_head(size, what, by, "heap: hotfix 3 - a request of ");
    o = put_s(o, " got a kernel chunk of its own (");
    o = put_u(o, need >> 10);
    o = put_s(o, " KiB; ");
    o = put_u(o, g_spare_bytes >> 10);
    o = put_s(o, " KiB in ");
    o = put_u(o, (unsigned long long)g_spare_chunks);
    o = put_s(o, " such chunk(s) this session, module heap ");
    o = put_u(o, (unsigned long long)g_nchunks);
    o = put_s(o, " chunks): the compiler stack's 32 MiB block stays free, no 64 MiB chunk for the next compile");
    *o++ = (char)10;
    g_da_note_n = (size_t)(o - g_da_note);
    return da_chunk_first_locked(ch, size, align);
}

static void *direct_alloc_locked(size_t size, size_t align, const char *what, const void *by, unsigned mode)
{
    if (size == 0)
        size = 1;
    if (align < sizeof(void *))
        align = sizeof(void *);
    if ((align & (align - 1)) != 0)
        align = LSFG_PAGE;
    const bool held = __atomic_load_n(&g_hold, __ATOMIC_ACQUIRE) != 0;
    const bool keep = held || (mode & DA_KEEP_STACK) != 0;
    /* 1. a freed block that fits (best fit, so an 8 MiB request leaves a 32 MiB block alone). 2026-12-17 (the F8 LSFG
     * launches): a request under the compiler stack's size takes a block of that size or more only after the chunks'
     * unused ends - F4t's read of Lossless.dll (7 521 280 bytes) took the stack's freed 32 MiB block while a chunk end
     * had 32 MiB, and every compile after it cut its stack from that end (seen in the crashing launch and in passing
     * ones; F8's LSFG crash has no record, its cause is open); under the hold (or DA_KEEP_STACK) never. Hotfix 3: and
     * after a kernel chunk of the request's own size (da_spare_locked) */
    const bool small = size < LSFG_HOLD_KEEP;
    int best = da_best_locked(size, align, small);
    if (best < 0 && small) {
        if (g_nlarge >= LSFG_MAX_LARGE)
            return nullptr;
        void *const p = da_chunk_end_locked(size, align);
        if (p)
            return p;
        if (!keep) {
            best = da_best_locked(size, align, false);
            if (best >= 0) {
                void *const own = da_spare_locked(size, align, what, by, mode);
                if (own)
                    return own;
            }
        }
    }
    if (best >= 0)
        return da_use_locked(best, size, what, by);
    /* 2. new space - only while it can be recorded */
    if (g_nlarge >= LSFG_MAX_LARGE)
        return nullptr;
    if (!small) {
        void *const p = da_chunk_end_locked(size, align);
        if (p)
            return p;
    }
    if (g_nchunks >= LSFG_MAX_CHUNKS || (mode & DA_NO_KERNEL))
        return nullptr;
    size_t need = (size > LSFG_CHUNK) ? size : LSFG_CHUNK;
    if (keep) {
        /* the hold: a chunk of the request's own size (whole MiB, with room for its alignment), within the budget */
        need = da_own_need(size, align);
        if (held && g_hold_taken + need > g_hold_budget) {
            g_hold_refused++;
            if (size > g_hold_refused_max)
                g_hold_refused_max = size;
            return nullptr;
        }
    }
    need = (need + LSFG_PAGE - 1) & ~(LSFG_PAGE - 1);
    chunk *const ch = da_kernel_chunk_locked(need);
    if (!ch)
        return nullptr;
    if (held)
        g_hold_taken += need;
    return da_chunk_first_locked(ch, size, align);
}

/* F4t: the hold on, with the kernel bytes its chunks may take in all (0: none) - or off; and what it refused and
 * took since the module started */
extern "C" void lsfg_heap_hold(int on, size_t budget)
{
    heap_lock();
    g_hold_budget = on ? g_hold_taken + budget : 0;
    __atomic_store_n(&g_hold, on ? 1 : 0, __ATOMIC_RELEASE);
    heap_unlock();
}
extern "C" void lsfg_heap_hold_stats(unsigned long long *refused, size_t *largest, size_t *taken)
{
    heap_lock();
    *refused = g_hold_refused;
    *largest = g_hold_refused_max;
    *taken = g_hold_taken;
    heap_unlock();
}
/* F4t: the largest freed block kept for reuse (what the compiler's 32 MiB stack takes again; the hold keeps it for
 * that), the largest unused end of a chunk, and the module's chunks (never given back) */
extern "C" size_t lsfg_heap_room(size_t *tail, int *chunks)
{
    heap_lock();
    size_t room = 0, t = 0;
    for (int i = 0; i < g_nlarge; i++)
        if (g_large[i].freed && g_large[i].cap > room)
            room = g_large[i].cap;
    for (int i = 0; i < g_nchunks; i++)
        if (g_chunks[i].size - g_chunks[i].used > t)
            t = g_chunks[i].size - g_chunks[i].used;
    if (tail)
        *tail = t;
    if (chunks)
        *chunks = g_nchunks;
    heap_unlock();
    return room;
}
/* hotfix 3 (THIET-KE-HOTFIX3-E64.md 2-3): does the next compile's 32 MiB stack need nothing from the kernel? Yes with a
 * freed block of that size or more, a chunk end that holds it, or the block a stack was last freed from back in use
 * at exactly that size (a compile holds its stack now and frees it - not any live 32 MiB block: the arena keeps one
 * for good). No: the next compile takes a new 64 MiB chunk ("E64" is pending) - the 4K gate
 * keeps room for it (fsr4_f4.inc f4q_reset_need). The chunk count says nothing of this: the hold's and the arena's
 * chunks, the handed-over one and hotfix 3's own-size chunks all count */
extern "C" int lsfg_heap_stack_ready(void)
{
    heap_lock();
    int ready = 0;
    for (int i = 0; i < g_nlarge && !ready; i++)
        ready = g_large[i].freed && g_large[i].cap >= LSFG_HOLD_KEEP;
    if (!ready && g_stack_rec >= 0)
        ready = !g_large[g_stack_rec].freed && g_large[g_stack_rec].size == LSFG_HOLD_KEEP;
    for (int i = 0; i < g_nchunks && !ready; i++) {
        size_t off = g_chunks[i].used;
        const size_t mis = ((uintptr_t)g_chunks[i].base + off) & (LSFG_PAGE - 1);
        if (mis)
            off += LSFG_PAGE - mis;
        ready = off <= g_chunks[i].size && g_chunks[i].size - off >= LSFG_HOLD_KEEP;
    }
    heap_unlock();
    return ready;
}
/* hotfix 3: the kernel bytes of the chunks given at a request's own size in place of the stack's block, and how many */
extern "C" size_t lsfg_heap_spared(int *chunks)
{
    heap_lock();
    const size_t n = g_spare_bytes;
    if (chunks)
        *chunks = g_spare_chunks;
    heap_unlock();
    return n;
}
/* F4W S0: the request that took the compiler stack's block (0: none yet this session); *cap: the block's capacity */
extern "C" size_t lsfg_heap_stack_taken(size_t *cap)
{
    heap_lock();
    const size_t n = g_stack_taken;
    if (cap)
        *cap = g_stack_taken_cap;
    heap_unlock();
    return n;
}
/* F4W S0: the one note, written once its request has its block (outside the lock: open / write / close only) */
static void heap_stack_note(void)
{
    heap_lock();
    const int due = g_stack_note_due;
    g_stack_note_due = 0;
    const size_t size = g_stack_taken, cap = g_stack_taken_cap;
    const char *const what = g_stack_taken_what ? g_stack_taken_what : "?";
    const void *const by = g_stack_taken_by;
    const int chunks = g_stack_taken_chunks, scope = g_stack_taken_scope;
    heap_unlock();
    if (!due || g_heap_notes >= 160)
        return;
    char b[320];
    char *o = b;
    o = put_s(o, "heap: the 32 MiB stack block was taken by a request of ");
    o = put_u(o, size);
    o = put_s(o, " bytes (");
    o = put_s(o, what);
    o = put_s(o, " from ");
    o = put_x(o, (unsigned long long)(uintptr_t)by);
    o = put_s(o, scope > 0 ? ", inside a pipeline compile" : ", outside a pipeline compile");
    o = put_s(o, "; block ");
    o = put_u(o, cap >> 10);
    o = put_s(o, " KiB, module heap ");
    o = put_u(o, (unsigned long long)chunks);
    o = put_s(o, " chunks): the next compile's stack has no freed block - with the chunks full it takes a new 64 MiB chunk");
    *o++ = (char)10;
    heap_write(b, (size_t)(o - b));
}

static void *direct_alloc(size_t size, size_t align, const char *what, const void *by)
{
    char b[sizeof(g_da_note)];
    heap_lock();
    void *const p = direct_alloc_locked(size, align, what, by, 0u);
    const int note = g_stack_note_due;
    const size_t n = g_da_note_n; /* hotfix 3's lines, made under the lock */
    if (n)
        memcpy(b, g_da_note, n);
    g_da_note_n = 0;
    heap_unlock();
    if (n && g_heap_notes < 160)
        heap_write(b, n);
    if (note)
        heap_stack_note();
    return p;
}

/* requests passed to the system heap (calls, bytes asked for - not what is live), and one it refused */
static volatile unsigned long long g_sys_calls = 0, g_sys_bytes = 0;
static void heap_small(const char *what, size_t size, unsigned long long rescued = 0)
{
    if (g_heap_notes >= 160)
        return;
    char b[200];
    char *o = b;
    o = put_s(o, "SYSTEM HEAP REFUSED ");
    o = put_s(o, what);
    o = put_s(o, " ");
    o = put_u(o, size);
    o = put_s(o, " bytes (after ");
    o = put_u(o, g_sys_calls);
    o = put_s(o, " calls, ");
    o = put_u(o, g_sys_bytes >> 10);
    o = put_s(o, " KiB asked for in all)");
    if (rescued) {
        o = put_s(o, " - the compile arena served it (");
        o = put_u(o, rescued);
        o = put_s(o, rescued == 1 ? " so far; the next notes at 2, 4, 8, ...)" : " so far)");
    }
    *o++ = (char)10;
    heap_write(b, (size_t)(o - b));
}

/* a large request with no room in the chunks: what was asked, what the system heap answered, and the chunks' state */
static void heap_note(const char *what, size_t size, int sys_tried, const void *sys)
{
    static int stacks = 0;
    if (g_heap_notes >= 160 || (size == 32u * 1024u * 1024u && ++stacks > 3))
        return;
    char b[320];
    char *o = b;
    heap_lock();
    size_t used = 0, total = 0, free_blocks = 0, free_max = 0;
    for (int i = 0; i < g_nchunks; i++)
        used += g_chunks[i].used, total += g_chunks[i].size;
    for (int i = 0; i < g_nlarge; i++)
        if (g_large[i].freed) {
            free_blocks++;
            if (g_large[i].cap > free_max)
                free_max = g_large[i].cap;
        }
    const int blocks = g_nlarge, chunks = g_nchunks;
    heap_unlock();
    o = put_s(o, what);
    o = put_s(o, " ");
    o = put_u(o, size);
    o = put_s(o, " bytes: no room in the chunks");
    o = put_s(o, !sys_tried ? " -> NULL (no system fallback)" : (sys ? " -> the system heap gave it" : " -> the system heap: NULL"));
    o = put_s(o, " | chunks ");
    o = put_u(o, (unsigned long long)chunks);
    o = put_s(o, ", used ");
    o = put_u(o, used >> 10);
    o = put_s(o, " of ");
    o = put_u(o, total >> 10);
    o = put_s(o, " KiB, blocks ");
    o = put_u(o, (unsigned long long)blocks);
    o = put_s(o, ", free ");
    o = put_u(o, free_blocks);
    o = put_s(o, " (largest ");
    o = put_u(o, free_max >> 10);
    o = put_s(o, " KiB)");
    *o++ = (char)10;
    heap_write(b, (size_t)(o - b));
}

static void lsfg_heap_arena_line(const char *title); /* below: the arena's state */
/* the chunks and every block (KiB; f = free for reuse), under a title */
extern "C" void lsfg_heap_dump(const char *title)
{
    static char b[8192];
    static volatile int busy = 0;
    if (__atomic_exchange_n(&busy, 1, __ATOMIC_ACQUIRE))
        return;
    char *o = b;
    o = put_s(o, "-- ");
    o = put_s(o, title);
    o = put_s(o, ": ");
    heap_lock();
    for (int i = 0; i < g_nchunks; i++) {
        o = put_s(o, "chunk ");
        o = put_u(o, g_chunks[i].used >> 10);
        o = put_s(o, "/");
        o = put_u(o, g_chunks[i].size >> 10);
        o = put_s(o, " KiB; ");
    }
    o = put_s(o, "system heap calls ");
    o = put_u(o, g_sys_calls);
    o = put_s(o, " for ");
    o = put_u(o, g_sys_bytes >> 10);
    o = put_s(o, " KiB; kernel tries ");
    o = put_u(o, (unsigned long long)g_kernel_tries);
    o = put_s(o, "; blocks:");
    for (int i = 0; i < g_nlarge && o < b + sizeof(b) - 64; i++) {
        o = put_s(o, " ");
        o = put_u(o, g_large[i].cap >> 10);
        if (g_large[i].freed)
            o = put_s(o, "f");
        else if (g_large[i].size != g_large[i].cap) {
            o = put_s(o, "(");
            o = put_u(o, g_large[i].size >> 10);
            o = put_s(o, ")");
        }
    }
    heap_unlock();
    *o++ = (char)10;
    heap_write(b, (size_t)(o - b));
    lsfg_heap_arena_line(title);
    __atomic_store_n(&busy, 0, __ATOMIC_RELEASE);
}

/* the record of a direct block (live or freed), or -1 for a system-heap pointer */
static int find_direct_locked(const void *p)
{
    for (int i = 0; i < g_nlarge; i++)
        if (g_large[i].ptr == p)
            return i;
    return -1;
}

/* a LIVE direct block, and the size it was asked for */
static bool is_direct(const void *p, size_t *size_out)
{
    heap_lock();
    const int i = find_direct_locked(p);
    const bool live = i >= 0 && !g_large[i].freed;
    if (live && size_out)
        *size_out = g_large[i].size;
    heap_unlock();
    return live;
}

/* for the module's logs: kernel chunk attempts, chunks held, the last kernel rcs, blocks recorded */
extern "C" void lsfg_heap_stats(int *tries, int *chunks, int32_t *alloc_rc, int32_t *map_rc, int *records)
{
    heap_lock();
    *tries = g_kernel_tries;
    *chunks = g_nchunks;
    *alloc_rc = g_kernel_alloc_rc;
    *map_rc = g_kernel_map_rc;
    *records = g_nlarge;
    heap_unlock();
}

/* 2026-12-01: when the kernel gives this heap no 64 MiB chunk (13.00 under the backport shim: "kernel chunk tries N,
 * chunks held 0"), every driver shader compile asked for its 32 MiB stack in vain and ran on the calling thread's own
 * stack (ps5vk_pipeline.c's last fallback, whose handler catches no stack overflow). Deep enough for LSFG's and
 * MOTION's shaders; FSR3's largest resolve took the game down inside the compiler. module_start probes for a kernel
 * chunk before it hands the device-memory pool to the driver, and on a no gives the heap the pool's last 64 MiB
 * (CPU-cached type 12, CPU read/write) - the compile stacks then come from here, freed and reused per compile. */
extern "C" bool lsfg_heap_probe(void)
{
    heap_lock();
    bool ok = g_nchunks > 0;
    if (!ok && g_nchunks < LSFG_MAX_CHUNKS) {
        int64_t phys = -1;
        g_kernel_tries++;
        g_kernel_alloc_rc = sceKernelAllocateDirectMemory(0, sceKernelGetDirectMemorySize(), LSFG_CHUNK, LSFG_PAGE,
                                                          LSFG_DIRECT_TYPE, &phys);
        void *addr = nullptr;
        if (g_kernel_alloc_rc == 0)
            g_kernel_map_rc = sceKernelMapDirectMemory(&addr, LSFG_CHUNK, LSFG_DIRECT_PROT, 0, phys, LSFG_PAGE);
        if (g_kernel_alloc_rc == 0 && g_kernel_map_rc == 0 && addr) {
            chunk *ch = &g_chunks[g_nchunks++];
            ch->base = (uint8_t *)addr;
            ch->size = LSFG_CHUNK;
            ch->used = 0;
            ok = true;
        }
    }
    heap_unlock();
    return ok;
}
extern "C" void lsfg_heap_add_chunk(void *base, size_t size)
{
    heap_lock();
    if (base && size && g_nchunks < LSFG_MAX_CHUNKS) {
        chunk *ch = &g_chunks[g_nchunks++];
        ch->base = (uint8_t *)base;
        ch->size = size;
        ch->used = 0;
    }
    heap_unlock();
}

/* free a direct block for reuse; false = not ours (a system-heap pointer) */
static bool direct_free_locked(void *p)
{
    const int i = find_direct_locked(p);
    if (i >= 0) {
        if (!g_large[i].freed && g_large[i].size == LSFG_HOLD_KEEP)
            g_stack_rec = i; /* hotfix 3: the compiler's stack, freed after its compile */
        g_large[i].freed = true; /* a second free of the same block stays a no-op */
    }
    return i >= 0;
}

/* ---- the arena: the module's own small blocks while a shader is compiled (2026-12-02) ----
 * Small allocations go to the game's own heap (above), and in the game that heap is nearly full: on a PS5 Pro 13.00 it
 * refused a 6,848-byte request in the middle of compiling MOTION's resolve once that shader had grown from 12,958 to
 * 15,981 words (/data/viceFx/ps5-heap.txt: "SYSTEM HEAP REFUSED"), and Mesa does not check - the game closed in
 * nir_opt_copy_prop_vars. So while a compile runs (lsfg_heap_scope: LSFG's, MOTION's, FSR3's, FSR4's pipelines) blocks
 * under 256 KiB come from an arena of our own instead. Outside a scope nothing changes; a block is recognised by its
 * address whoever frees it, and whenever.
 *
 * 2026-12-17 (THIET-KE-ARENA-TLSF-1217.md): TLSF - two-level segregated fit, split on allocate, join on free. The old
 * arena (size classes, no split / join) was used up by the sum of every class's own peak, ~1.6x the live peak: FSR4's
 * last pass (f4_rcas.comp, 93 356 B of SPIR-V with the lens and Even / Lab grain) cut all 80 MiB and sent 13-30 MiB to
 * the game's heap, which refused, and the game closed inside the compiler (CE-108255-1, SIGSEGV at 0x30). Now:
 *  - every block has a 16-byte header (payload size, the size of the block before it, the bytes asked for, a magic, the
 *    region); free blocks join with free neighbours at once, so freed memory serves any later size;
 *  - regions: the blocks lsfg_heap_arena hands over (two: F4's 80 MiB and the 32 MiB thread-test stack that used to
 *    idle), then up to 6 extensions of 16 MiB from the direct chunks when they are full - never the compiler stack's
 *    32 MiB freed block, never a 64 MiB kernel chunk (a new chunk is the extension's own 16 MiB, at most 3 of them),
 *    within the F4t hold's budget; an empty extension goes back to the direct reuse list when the scope ends;
 *  - only then the game's heap, counted as before ("requests without room").
 * Every step is O(1) under the heap's spinlock. ps5-heap.txt gets a line for each extension and for the first request
 * that goes to the game's heap in a scope - written at once, the process may not live to report it. */
#define AR_HDR 16u
#define AR_MIN 16u                     /* the smallest payload: a free block keeps its two list links there */
#define AR_LIVE 0xA7E5u
#define AR_FREE 0xF4EEu
#define AR_SENT 0x8000u                /* flags: the region's end sentinel (a live block of size 0) */
#define AR_RMASK 7u                    /* flags: the region's index */
#define AR_FL 21                       /* first level 0: payloads under 256 bytes; 1..20: 2^8 .. 2^27 */
#define AR_SL 16                       /* second level: 16 steps a level (the 16-byte steps under 256) */
#define AR_REGIONS 8                   /* 0-1 handed over (lsfg_heap_arena), 2-7 extensions */
#define AR_GIVEN 2                     /* handed-over regions */
#define AR_REGION_MAX (255u << 20)     /* payload sizes fit the header's 32 bits and the bins */
#define AR_EXT (16u * 1024u * 1024u)   /* an extension region */
#define AR_EXT_MAX 6
#define AR_EXT_KERNEL_MAX 3            /* extensions that may take a new kernel chunk (48 MiB in all) */

struct ablk {
    uint32_t size;      /* payload bytes, a multiple of 16 (0: the region's end sentinel) */
    uint32_t prev_size; /* the payload of the block before it in the region; 0: the region's first block */
    uint32_t req;       /* the bytes asked for (realloc copies that much); 0 while free */
    uint16_t magic;     /* AR_LIVE / AR_FREE */
    uint16_t flags;     /* AR_RMASK: the region; AR_SENT */
};
struct afree { ablk *next, *prev; }; /* the first 16 payload bytes of a free block */
static_assert(sizeof(ablk) == AR_HDR, "the arena's header is 16 bytes: payloads stay 16-aligned");

struct aregion { uint8_t *base; size_t size; int kind; /* 0 unused, 1 handed over, 2 extension */ bool kernel; uint32_t live; };
static aregion g_ar[AR_REGIONS];
static ablk *g_ar_bin[AR_FL][AR_SL];
static uint32_t g_ar_flmap = 0;
static uint16_t g_ar_slmap[AR_FL];
/* g_arena_scope: above, with the F4W S0 note that reads it */
static size_t g_arena_size = 0;                    /* the handed-over regions together */
static size_t g_arena_inuse = 0, g_arena_used = 0; /* bytes in use (headers included) now, and their all-time high */
static size_t g_arena_live = 0, g_arena_live_peak = 0;       /* payload bytes live now, and their all-time high */
static size_t g_arena_scope_peak = 0, g_arena_req = 0, g_arena_scope_req = 0; /* in use since the scope last began; asked */
static unsigned long long g_arena_allocs = 0, g_arena_full = 0;
static unsigned long long g_arena_full_bytes = 0; /* what the requests it had no room for asked for, in all */
static size_t g_arena_full_max = 0;               /* and the largest of them */
static unsigned long long g_arena_bad = 0, g_arena_aligned = 0; /* frees of no live block; over-aligned requests */
static size_t g_ext_now = 0, g_ext_peak = 0;
static int g_ext_taken = 0, g_ext_kernel = 0;
static int g_ext_blocked = 0;  /* a refusal this scope: no more tries until the scope begins again or one is given back */
static int g_arena_full_noted = 0;
static char g_ar_note[1024];   /* ps5-heap.txt lines made under the lock, written after it (ar_flush) */
static size_t g_ar_note_n = 0;

static inline ablk *ab_next(ablk *b) { return (ablk *)((uint8_t *)(b + 1) + b->size); }
static inline ablk *ab_prev(ablk *b) { return (ablk *)((uint8_t *)b - b->prev_size - AR_HDR); }
static inline void ab_map(size_t size, int *fl, int *sl)
{
    if (size < 256) {
        *fl = 0;
        *sl = (int)(size >> 4);
        return;
    }
    const int msb = 63 - __builtin_clzll((unsigned long long)size); /* 8..27 */
    *fl = msb - 7;
    *sl = (int)((size >> (msb - 4)) & 15u);
}
static void ab_insert(ablk *b)
{
    int fl, sl;
    ab_map(b->size, &fl, &sl);
    afree *const f = (afree *)(b + 1);
    f->prev = nullptr;
    f->next = g_ar_bin[fl][sl];
    if (f->next)
        ((afree *)(f->next + 1))->prev = b;
    g_ar_bin[fl][sl] = b;
    g_ar_flmap |= 1u << fl;
    g_ar_slmap[fl] = (uint16_t)(g_ar_slmap[fl] | (1u << sl));
    b->magic = AR_FREE;
    b->req = 0;
}
static void ab_remove(ablk *b)
{
    int fl, sl;
    ab_map(b->size, &fl, &sl);
    afree *const f = (afree *)(b + 1);
    if (f->prev)
        ((afree *)(f->prev + 1))->next = f->next;
    else
        g_ar_bin[fl][sl] = f->next;
    if (f->next)
        ((afree *)(f->next + 1))->prev = f->prev;
    if (!g_ar_bin[fl][sl]) {
        g_ar_slmap[fl] = (uint16_t)(g_ar_slmap[fl] & ~(1u << sl));
        if (!g_ar_slmap[fl])
            g_ar_flmap &= ~(1u << fl);
    }
}
/* the head of the first list whose every block holds `size` (the request rounded up to its list's top) */
static ablk *ab_find(size_t size)
{
    if (size >= 256)
        size += ((size_t)1 << (63 - __builtin_clzll((unsigned long long)size) - 4)) - 1;
    int fl, sl;
    ab_map(size, &fl, &sl);
    if (fl >= AR_FL)
        return nullptr;
    uint32_t sm = g_ar_slmap[fl] & (~0u << sl);
    if (!sm) {
        const uint32_t fm = g_ar_flmap & (~0u << (fl + 1));
        if (!fm)
            return nullptr;
        fl = __builtin_ctz(fm);
        sm = g_ar_slmap[fl];
    }
    return g_ar_bin[fl][__builtin_ctz(sm)];
}
/* a block in no list, with free neighbours joined to it, onto its list (b's magic need not be set) */
static ablk *ab_release(ablk *b)
{
    ablk *const n = ab_next(b);
    if (n->magic == AR_FREE) {
        ab_remove(n);
        b->size += AR_HDR + n->size;
        ab_next(b)->prev_size = b->size;
    }
    if (b->prev_size) {
        ablk *const p = ab_prev(b);
        if (p->magic == AR_FREE) {
            ab_remove(p);
            p->size += AR_HDR + b->size;
            ab_next(p)->prev_size = p->size;
            b->magic = AR_FREE; /* its header is now inside p's payload */
            b = p;
        }
    }
    ab_insert(b);
    return b;
}
/* a live block keeps `size` payload bytes; the rest (when it can hold a block) goes back to the lists */
static void ab_split(ablk *b, size_t size)
{
    if (b->size < size + AR_HDR + AR_MIN)
        return;
    ablk *const r = (ablk *)((uint8_t *)(b + 1) + size);
    r->size = (uint32_t)(b->size - size - AR_HDR);
    r->prev_size = (uint32_t)size;
    r->flags = (uint16_t)(b->flags & AR_RMASK);
    r->magic = AR_FREE;
    b->size = (uint32_t)size;
    ab_next(r)->prev_size = r->size;
    ab_release(r);
}
static void ar_region_init(int i, void *base, size_t size, int kind, bool kernel)
{
    size &= ~(size_t)15;
    if (size > AR_REGION_MAX)
        size = AR_REGION_MAX;
    aregion *const g = &g_ar[i];
    g->base = (uint8_t *)base;
    g->size = size;
    g->kind = kind;
    g->kernel = kernel;
    g->live = 0;
    ablk *const b = (ablk *)base;
    b->size = (uint32_t)(size - 2 * AR_HDR);
    b->prev_size = 0;
    b->flags = (uint16_t)i;
    ablk *const s = ab_next(b);
    s->size = 0;
    s->prev_size = b->size;
    s->req = 0;
    s->magic = AR_LIVE;
    s->flags = (uint16_t)(i | AR_SENT);
    ab_insert(b);
}
/* the largest free block now (logs only) */
static size_t ar_largest_free_locked(void)
{
    if (!g_ar_flmap)
        return 0;
    const int fl = 31 - __builtin_clz(g_ar_flmap);
    const int sl = 31 - __builtin_clz((uint32_t)g_ar_slmap[fl]);
    size_t m = 0;
    for (ablk *b = g_ar_bin[fl][sl]; b; b = ((afree *)(b + 1))->next)
        if (b->size > m)
            m = b->size;
    return m;
}
static void ar_note_begin(void)
{
    if (g_ar_note_n > sizeof(g_ar_note) - 256)
        g_ar_note_n = sizeof(g_ar_note) - 256; /* a full buffer: the last line is overwritten, nothing runs over */
}
static void ar_note_state(char *&o)
{
    o = put_s(o, ": in use ");
    o = put_u(o, g_arena_inuse >> 10);
    o = put_s(o, " KiB (this scope's high ");
    o = put_u(o, g_arena_scope_peak >> 10);
    o = put_s(o, "), live ");
    o = put_u(o, g_arena_live >> 10);
    o = put_s(o, " KiB, largest free ");
    o = put_u(o, ar_largest_free_locked() >> 10);
    o = put_s(o, " KiB, extensions ");
    o = put_u(o, g_ext_now >> 20);
    o = put_s(o, " MiB");
    *o++ = (char)10;
}
static void ar_note_ext(const char *what, int i, const char *how)
{
    ar_note_begin();
    char *o = g_ar_note + g_ar_note_n;
    o = put_s(o, "arena: extension ");
    if (i >= 0)
        o = put_u(o, (unsigned long long)(i - AR_GIVEN + 1));
    o = put_s(o, " ");
    o = put_s(o, what);
    if (how) {
        o = put_s(o, " (");
        o = put_s(o, how);
        o = put_s(o, ")");
    }
    ar_note_state(o);
    g_ar_note_n = (size_t)(o - g_ar_note);
}
/* the lines made under the lock, written after it (call with the lock NOT held) */
static void ar_flush(void)
{
    char b[sizeof(g_ar_note)];
    heap_lock();
    const size_t n = g_ar_note_n;
    if (n)
        memcpy(b, g_ar_note, n);
    g_ar_note_n = 0;
    heap_unlock();
    if (n && g_heap_notes < 160)
        heap_write(b, n);
}
/* one more region from the direct chunks (none while a refusal stands this scope) */
static bool ar_extend_locked(void)
{
    if (g_ext_blocked)
        return false;
    int slot = -1, n = 0;
    for (int i = AR_GIVEN; i < AR_REGIONS; i++) {
        if (g_ar[i].kind)
            n++;
        else if (slot < 0)
            slot = i;
    }
    if (n >= AR_EXT_MAX || slot < 0) {
        g_ext_blocked = 1;
        ar_note_ext("refused", -1, "6 taken");
        return false;
    }
    const int chunks0 = g_nchunks, recs0 = g_nlarge;
    const unsigned long long hold0 = g_hold_refused;
    void *const p = direct_alloc_locked(AR_EXT, LSFG_PAGE, "arena+", nullptr,
                                        DA_KEEP_STACK | (g_ext_kernel >= AR_EXT_KERNEL_MAX ? DA_NO_KERNEL : 0u));
    if (!p) {
        g_ext_blocked = 1;
        ar_note_ext("refused", -1,
                    g_hold_refused != hold0                ? "the F4t hold's budget"
                    : g_ext_kernel >= AR_EXT_KERNEL_MAX    ? "3 new chunks taken"
                    : g_nlarge >= LSFG_MAX_LARGE           ? "no block record left"
                    : g_nchunks >= LSFG_MAX_CHUNKS         ? "no chunk slot left"
                                                           : "the kernel gave no chunk");
        return false;
    }
    const bool kernel = g_nchunks > chunks0;
    if (kernel)
        g_ext_kernel++;
    ar_region_init(slot, p, AR_EXT, 2, kernel);
    g_ext_taken++;
    g_ext_now += AR_EXT;
    if (g_ext_now > g_ext_peak)
        g_ext_peak = g_ext_now;
    ar_note_ext("taken", slot, kernel ? "16384 KiB, a new kernel chunk" : g_nlarge > recs0 ? "16384 KiB, a chunk's end" : "16384 KiB, a freed block");
    return true;
}
/* an extension that is one whole free block goes back to the direct reuse list */
static bool ar_give_back_locked(int i)
{
    aregion *const g = &g_ar[i];
    ablk *const b = (ablk *)g->base;
    if (g->kind != 2 || b->magic != AR_FREE || !(ab_next(b)->flags & AR_SENT))
        return false;
    ab_remove(b);
    g->kind = 0;
    g_ext_now -= AR_EXT;
    direct_free_locked(g->base);
    g_ext_blocked = 0;
    ar_note_ext("given back", i, nullptr);
    return true;
}
static void ar_account(ablk *b, size_t old_size, size_t old_req, int blocks)
{
    g_arena_inuse += b->size - old_size;
    g_arena_live += b->size - old_size;
    g_arena_req += b->req - old_req;
    if (blocks)
        g_arena_inuse += AR_HDR;
    if (g_arena_inuse > g_arena_used)
        g_arena_used = g_arena_inuse;
    if (g_arena_inuse > g_arena_scope_peak)
        g_arena_scope_peak = g_arena_inuse;
    if (g_arena_live > g_arena_live_peak)
        g_arena_live_peak = g_arena_live;
    if (g_arena_req > g_arena_scope_req)
        g_arena_scope_req = g_arena_req;
}
static void *ar_alloc_locked(size_t req)
{
    const size_t size = req <= AR_MIN ? AR_MIN : (req + 15u) & ~(size_t)15u;
    ablk *b = ab_find(size);
    while (!b && ar_extend_locked())
        b = ab_find(size);
    if (!b) {
        g_arena_full++;
        g_arena_full_bytes += req;
        if (req > g_arena_full_max)
            g_arena_full_max = req;
        if (!g_arena_full_noted) {
            g_arena_full_noted = 1;
            ar_note_begin();
            char *o = g_ar_note + g_ar_note_n;
            o = put_s(o, "arena: full - a request of ");
            o = put_u(o, req);
            o = put_s(o, " bytes goes to the game's heap");
            ar_note_state(o);
            g_ar_note_n = (size_t)(o - g_ar_note);
        }
        return nullptr;
    }
    ab_remove(b);
    b->magic = AR_LIVE;
    ab_split(b, size);
    b->req = (uint32_t)req;
    g_ar[b->flags & AR_RMASK].live++;
    g_arena_allocs++;
    ar_account(b, 0, 0, 1);
    return b + 1;
}
/* the live block p is, or nullptr; *bad: p is inside a region but no live block (a double free, a stray pointer) */
static ablk *ar_owner_locked(const void *p, int *bad)
{
    const uint8_t *const q = (const uint8_t *)p;
    for (int i = 0; i < AR_REGIONS; i++) {
        const aregion *const g = &g_ar[i];
        if (!g->kind || q < g->base + AR_HDR || q >= g->base + g->size - AR_HDR)
            continue;
        ablk *const b = (ablk *)q - 1;
        if (((uintptr_t)q & 15u) != 0 || b->magic != AR_LIVE || (b->flags & (AR_RMASK | AR_SENT)) != (unsigned)i ||
            b->size > g->size || (uint8_t *)ab_next(b) > g->base + g->size - AR_HDR || ab_next(b)->prev_size != b->size) {
            *bad = 1;
            return nullptr;
        }
        return b;
    }
    return nullptr;
}
static void ar_free_locked(ablk *b)
{
    const int i = b->flags & AR_RMASK;
    g_ar[i].live--;
    g_arena_inuse -= b->size + AR_HDR;
    g_arena_live -= b->size;
    g_arena_req -= b->req;
    b->magic = AR_FREE;
    ab_release(b);
    if (g_ar[i].kind == 2 && __atomic_load_n(&g_arena_scope, __ATOMIC_ACQUIRE) == 0)
        ar_give_back_locked(i);
}
/* realloc in place: a shrink keeps the block (its tail goes back when it is >= 4 KiB or a quarter), a growth takes a free
 * next block; nullptr: it has to move */
static void *ar_resize_locked(ablk *b, size_t req)
{
    const size_t size = req <= AR_MIN ? AR_MIN : (req + 15u) & ~(size_t)15u;
    const size_t old = b->size, old_req = b->req;
    if (size <= b->size) {
        const size_t spare = b->size - size;
        if (spare >= AR_HDR + AR_MIN && (spare >= 4096 || spare >= b->size / 4))
            ab_split(b, size);
    } else {
        ablk *const n = ab_next(b);
        if (n->magic != AR_FREE || b->size + AR_HDR + n->size < size)
            return nullptr;
        ab_remove(n);
        b->size += AR_HDR + n->size;
        ab_next(b)->prev_size = b->size;
        ab_split(b, size);
    }
    b->req = (uint32_t)req;
    ar_account(b, old, old_req, 0);
    return b + 1;
}
static bool arena_on(void)
{
    return g_ar[0].kind != 0 && __atomic_load_n(&g_arena_scope, __ATOMIC_ACQUIRE) > 0;
}
static void *arena_alloc(size_t size)
{
    heap_lock();
    void *const p = ar_alloc_locked(size);
    const size_t notes = g_ar_note_n;
    heap_unlock();
    if (notes)
        ar_flush();
    return p;
}
/* 2026-12-17 (the all31 / all32 crash at 'compile rcas', CE-108255-1): the last resort for a small request the game's
 * heap refused - the compile arena, inside a compile or not. That crash's record: radv_optimize_nir ->
 * nir_opt_copy_prop_vars -> nir_get_deref_path's ralloc got NULL from malloc (ps5-heap.txt "SYSTEM HEAP REFUSED malloc
 * 112 bytes") and nir_deref_path_init wrote through it (`movq $0, 0x30(%rdi)`); Mesa does not check its allocations. free() knows an arena block wherever it came from.
 * Counted; ps5-heap.txt notes the 1st, 2nd, 4th, 8th, ... */
static unsigned long long g_rescued = 0, g_rescued_bytes = 0;
static void *arena_rescue(size_t size, unsigned long long *nth)
{
    *nth = 0;
    if (g_ar[0].kind == 0)
        return nullptr;
    heap_lock();
    void *const p = ar_alloc_locked(size);
    if (p) {
        *nth = ++g_rescued;
        g_rescued_bytes += size;
    }
    const size_t notes = g_ar_note_n;
    heap_unlock();
    if (notes)
        ar_flush();
    return p;
}
/* a small request the game's heap refused: the arena, noted; nullptr if it has no room either (noted too) */
static void *heap_refused(const char *what, size_t size)
{
    unsigned long long nth = 0;
    void *const p = arena_rescue(size, &nth);
    if (!p)
        heap_small(what, size);
    else if ((nth & (nth - 1)) == 0)
        heap_small(what, size, nth);
    return p;
}
extern "C" void lsfg_heap_rescued(unsigned long long *n, unsigned long long *bytes)
{
    heap_lock();
    *n = g_rescued;
    *bytes = g_rescued_bytes;
    heap_unlock();
}
/* the bytes the requests it had no room for asked for (they went to the system heap), and the largest */
extern "C" void lsfg_heap_arena_misses(unsigned long long *bytes, size_t *largest)
{
    heap_lock();
    *bytes = g_arena_full_bytes;
    *largest = g_arena_full_max;
    heap_unlock();
}
/* module_start hands over blocks nobody else uses: F4's 80 MiB (F1's 128) and its thread test's 32 MiB stack - both are
 * regions (a third call is ignored) */
extern "C" void lsfg_heap_arena(void *base, size_t size)
{
    heap_lock();
    if (base && size >= (1u << 20) && ((uintptr_t)base & 15u) == 0)
        for (int i = 0; i < AR_GIVEN; i++)
            if (!g_ar[i].kind) {
                ar_region_init(i, base, size, 1, false);
                g_arena_size += g_ar[i].size;
                break;
            }
    heap_unlock();
}
/* +1 before pipelines are built, -1 after: small blocks come from the arena in between (any thread). When the count
 * returns to 0 an empty extension goes back; one that still holds blocks stays (noted) and serves the next scope. */
extern "C" void lsfg_heap_scope(int delta)
{
    heap_lock();
    const int now = __atomic_add_fetch(&g_arena_scope, delta, __ATOMIC_ACQ_REL);
    if (delta > 0 && now == delta) {
        g_arena_scope_peak = g_arena_inuse;
        g_arena_scope_req = g_arena_req;
        g_ext_blocked = 0;
        g_arena_full_noted = 0;
    }
    if (delta < 0 && now == 0)
        for (int i = AR_GIVEN; i < AR_REGIONS; i++)
            if (g_ar[i].kind == 2 && !ar_give_back_locked(i)) {
                char t[40], *e = put_s(put_u(t, g_ar[i].live), " live blocks");
                *e = 0;
                ar_note_ext("kept", i, t);
            }
    const size_t notes = g_ar_note_n;
    heap_unlock();
    if (notes)
        ar_flush();
}
/* size: the handed-over regions; used: the all-time high of bytes in use (headers included, extensions too); live: payload
 * bytes live now; peak: their all-time high; allocs: blocks handed out; full: requests sent to the game's heap */
extern "C" void lsfg_heap_arena_stats(size_t *size, size_t *used, size_t *live, size_t *peak, unsigned long long *allocs,
                                      unsigned long long *full)
{
    heap_lock();
    *size = g_arena_size;
    *used = g_arena_used;
    *live = g_arena_live;
    *peak = g_arena_live_peak;
    *allocs = g_arena_allocs;
    *full = g_arena_full;
    heap_unlock();
}
/* 2026-12-17: since the scope count last went 0 -> 1, the high of bytes in use and of bytes asked for; the extensions
 * now, at most at once, and taken this session; the largest free block; frees of no live block (ignored) */
extern "C" void lsfg_heap_arena_more(size_t *scope_peak, size_t *scope_asked, size_t *ext_now, size_t *ext_peak,
                                     int *ext_taken, size_t *largest_free, unsigned long long *bad_free)
{
    heap_lock();
    *scope_peak = g_arena_scope_peak;
    *scope_asked = g_arena_scope_req;
    *ext_now = g_ext_now;
    *ext_peak = g_ext_peak;
    *ext_taken = g_ext_taken;
    *largest_free = ar_largest_free_locked();
    *bad_free = g_arena_bad;
    heap_unlock();
}

static void lsfg_heap_arena_line(const char *title)
{
    char b[400];
    char *o = b;
    heap_lock();
    const size_t size = g_arena_size, used = g_arena_used, inuse = g_arena_inuse, live = g_arena_live,
                 peak = g_arena_live_peak, ext = g_ext_now, ext_peak = g_ext_peak, lf = ar_largest_free_locked();
    const unsigned long long allocs = g_arena_allocs, full = g_arena_full, bad = g_arena_bad, al = g_arena_aligned;
    heap_unlock();
    o = put_s(o, "-- ");
    o = put_s(o, title);
    o = put_s(o, ": arena ");
    o = put_u(o, size >> 10);
    o = put_s(o, " KiB, in use ");
    o = put_u(o, inuse >> 10);
    o = put_s(o, ", high water ");
    o = put_u(o, used >> 10);
    o = put_s(o, ", live ");
    o = put_u(o, live >> 10);
    o = put_s(o, ", live peak ");
    o = put_u(o, peak >> 10);
    o = put_s(o, " KiB, largest free ");
    o = put_u(o, lf >> 10);
    o = put_s(o, " KiB, extensions ");
    o = put_u(o, ext >> 10);
    o = put_s(o, " KiB (at most ");
    o = put_u(o, ext_peak >> 10);
    o = put_s(o, "); ");
    o = put_u(o, allocs);
    o = put_s(o, " blocks handed out, ");
    o = put_u(o, full);
    o = put_s(o, " requests it had no room for, ");
    o = put_u(o, bad);
    o = put_s(o, " frees of no live block, ");
    o = put_u(o, al);
    o = put_s(o, " over-aligned requests");
    *o++ = (char)10;
    heap_write(b, (size_t)(o - b));
}

/* a free of a pointer inside the arena that is no live block: ignored (the game's free must never see it), counted, one
 * line a session */
static void ar_bad_note(const void *p)
{
    static int noted = 0;
    if (noted++ || g_heap_notes >= 160)
        return;
    char b[160];
    char *o = b;
    o = put_s(o, "arena: a free / realloc of ");
    o = put_x(o, (unsigned long long)(uintptr_t)p);
    o = put_s(o, ", inside the arena but no live block (a double free?) - ignored");
    *o++ = (char)10;
    heap_write(b, (size_t)(o - b));
}
#ifdef LSFG_HEAP_TEST
/* host tests only: walk every region and the lists; the number of faults found */
extern "C" int lsfg_heap_arena_check(void)
{
    int bad = 0;
    heap_lock();
    size_t inuse = 0, nfree_walk = 0;
    for (int i = 0; i < AR_REGIONS; i++) {
        const aregion *const g = &g_ar[i];
        if (!g->kind)
            continue;
        ablk *b = (ablk *)g->base;
        uint32_t prev = 0, live = 0;
        int prev_free = 0;
        for (;;) {
            if ((uint8_t *)b < g->base || (uint8_t *)b > g->base + g->size - AR_HDR) {
                bad++;
                break;
            }
            if (b->prev_size != prev || (b->flags & AR_RMASK) != (unsigned)i)
                bad++;
            if (b->flags & AR_SENT) {
                if ((uint8_t *)b != g->base + g->size - AR_HDR || b->size != 0)
                    bad++;
                break;
            }
            if (b->size < AR_MIN || (b->size & 15u) != 0) {
                bad++;
                break;
            }
            if (b->magic == AR_FREE) {
                if (prev_free)
                    bad++; /* two free neighbours */
                prev_free = 1;
                nfree_walk++;
                int fl, sl;
                ab_map(b->size, &fl, &sl);
                bool found = false;
                for (ablk *f = g_ar_bin[fl][sl]; f && !found; f = ((afree *)(f + 1))->next)
                    found = f == b;
                if (!found)
                    bad++;
            } else if (b->magic == AR_LIVE) {
                prev_free = 0;
                live++;
                inuse += b->size + AR_HDR;
            } else {
                bad++;
                break;
            }
            prev = b->size;
            b = ab_next(b);
        }
        if (live != g->live)
            bad++;
    }
    size_t nfree_lists = 0;
    for (int fl = 0; fl < AR_FL; fl++)
        for (int sl = 0; sl < AR_SL; sl++) {
            const bool bit = (g_ar_slmap[fl] >> sl) & 1u;
            if (bit != (g_ar_bin[fl][sl] != nullptr))
                bad++;
            ablk *back = nullptr;
            for (ablk *f = g_ar_bin[fl][sl]; f; f = ((afree *)(f + 1))->next) {
                if (f->magic != AR_FREE || ((afree *)(f + 1))->prev != back)
                    bad++;
                back = f;
                nfree_lists++;
            }
        }
    for (int fl = 0; fl < AR_FL; fl++)
        if (((g_ar_flmap >> fl) & 1u) != (g_ar_slmap[fl] != 0))
            bad++;
    if (nfree_lists != nfree_walk || inuse != g_arena_inuse)
        bad++;
    heap_unlock();
    return bad;
}
#endif

extern "C" void *malloc(size_t size)
{
    if (size >= LSFG_LARGE_MIN) {
        void *p = direct_alloc(size, LSFG_PAGE, "malloc", __builtin_return_address(0));
        if (p)
            return p;
        if (g_malloc) {
            void *q = g_malloc(size);
            heap_note("malloc", size, 1, q);
            return q;
        }
    } else if (arena_on()) {
        void *p = arena_alloc(size);
        if (p)
            return p;
    }
    if (g_malloc) {
        void *q = g_malloc(size);
        g_sys_calls++;
        g_sys_bytes += size;
        if (!q)
            q = heap_refused("malloc", size);
        return q;
    }
    return direct_alloc(size, 16, "malloc", __builtin_return_address(0)); /* before lsfg_heap_init: serve from direct memory too */
}

extern "C" void free(void *p)
{
    if (!p)
        return;
    heap_lock();
    int bad = 0, i = -1;
    ablk *const b = ar_owner_locked(p, &bad);
    if (b)
        ar_free_locked(b); /* joined with its free neighbours, onto its list */
    else if (bad)
        g_arena_bad++;
    else
        i = direct_free_locked(p) ? 1 : -1; /* back on the reuse list */
    const size_t notes = g_ar_note_n;
    heap_unlock();
    if (notes)
        ar_flush();
    if (bad)
        ar_bad_note(p);
    if (b || bad || i >= 0)
        return;
    if (g_free)
        g_free(p);
}

extern "C" void *calloc(size_t n, size_t s)
{
    if (n && s > (size_t)-1 / n)
        return nullptr;
    const size_t total = n * s;
    if (total >= LSFG_LARGE_MIN) {
        void *p = direct_alloc(total, LSFG_PAGE, "calloc", __builtin_return_address(0));
        if (p) {
            memset(p, 0, total);
            return p;
        }
        heap_note("calloc", total, 0, nullptr);
        return nullptr;
    }
    if (arena_on()) {
        void *p = arena_alloc(total);
        if (p) {
            memset(p, 0, total ? total : 1);
            return p;
        }
    }
    if (g_calloc) {
        void *q = g_calloc(n, s);
        g_sys_calls++;
        g_sys_bytes += total;
        if (!q) {
            q = heap_refused("calloc", total);
            if (q)
                memset(q, 0, total ? total : 1);
        }
        return q;
    }
    void *p = direct_alloc(total ? total : 1, 16, "calloc", __builtin_return_address(0));
    if (p)
        memset(p, 0, total ? total : 1);
    return p;
}

extern "C" void *realloc(void *p, size_t size)
{
    if (!p)
        return malloc(size);
    heap_lock();
    int bad = 0;
    ablk *const b = ar_owner_locked(p, &bad);
    if (b) {
        /* an arena block: in place when it can; else another arena block (even outside a scope - it stays where it
         * began); 256 KiB and more, or the arena full: malloc (the direct chunks / the game's heap) */
        const size_t old_req = b->req;
        void *q = nullptr;
        if (size < LSFG_LARGE_MIN) {
            q = ar_resize_locked(b, size);
            if (!q && (q = ar_alloc_locked(size)) != nullptr) {
                memcpy(q, p, old_req < size ? old_req : size);
                ar_free_locked(b);
            }
        }
        const size_t notes = g_ar_note_n;
        heap_unlock();
        if (notes)
            ar_flush();
        if (q)
            return q;
        q = malloc(size);
        if (q) {
            memcpy(q, p, old_req < size ? old_req : size);
            free(p);
        }
        return q;
    }
    if (bad)
        g_arena_bad++;
    heap_unlock();
    if (bad) {
        ar_bad_note(p);
        return nullptr; /* no live block: nothing to copy, and p must not reach the game's realloc */
    }
    size_t old = 0;
    if (is_direct(p, &old)) {
        void *q = malloc(size);
        if (q) {
            const size_t copy = old < size ? old : size;
            if (copy)
                memcpy(q, p, copy);
            free(p); /* the old block goes back on the reuse list (after the copy) */
        }
        return q;
    }
    if (g_realloc) {
        void *q = g_realloc(p, size);
        g_sys_calls++;
        g_sys_bytes += size;
        if (!q && size)
            heap_small("realloc", size);
        return q;
    }
    return nullptr;
}

extern "C" int posix_memalign(void **memptr, size_t alignment, size_t size)
{
    if (alignment < sizeof(void *))
        alignment = sizeof(void *);
    if ((alignment & (alignment - 1)) != 0)
        return 22; /* EINVAL */
    if (size >= LSFG_LARGE_MIN || !g_posix_memalign) {
        void *p = direct_alloc(size, alignment, "posix_memalign", __builtin_return_address(0));
        if (!p)
            return 12; /* ENOMEM */
        *memptr = p;
        return 0;
    }
    if (alignment <= 16 && arena_on()) {
        void *p = arena_alloc(size);
        if (p) {
            *memptr = p;
            return 0;
        }
    } else if (arena_on()) {
        heap_lock();
        g_arena_aligned++; /* over 16: the game's heap, as before - counted */
        heap_unlock();
    }
    const int rc = g_posix_memalign(memptr, alignment, size);
    g_sys_calls++;
    g_sys_bytes += size;
    if (rc != 0) {
        void *const p = alignment <= 16 ? heap_refused("posix_memalign", size) : nullptr;
        if (p) {
            *memptr = p;
            return 0;
        }
        if (alignment > 16)
            heap_small("posix_memalign", size);
    }
    return rc;
}

/* aligned_alloc/memalign in terms of posix_memalign (which routes large to direct memory) */
extern "C" void *aligned_alloc(size_t alignment, size_t size)
{
    void *p = nullptr;
    if (posix_memalign(&p, alignment, size) != 0)
        return nullptr;
    return p;
}

extern "C" void *memalign(size_t alignment, size_t size)
{
    return aligned_alloc(alignment, size);
}
