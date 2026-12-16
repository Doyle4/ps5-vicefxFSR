/* stage.c - the first stage of VI-Patch step 2 (2026-12-14, AI-assisted; THIET-KE-VIPATCH-STEP2.md section 2).
 *
 * Flat, position-independent blob (stage.ld), entry at offset 0, execute-only safe (no data reads of its own; the
 * shared-struct address is a movabs immediate the payload patches). It sits in the game's code padding and is the
 * address in the sceVideoOutRegisterBuffers2 GOT slot for the whole life of the game process.
 *
 * The first call takes a block of direct memory, reads the prepared image (launch hook + module loader) into it with the
 * game's own open / read / close, reports the results in stage_shared and waits for the payload's answer. That call and
 * every later one then continue at target with the caller's 8 arguments (the last two on the stack): the launch hook in
 * the block, the launch hook in the code padding (the fallback), or the game's own function. The stage holds no policy:
 * which memory, which file, how long to wait and where to continue all come from stage_shared.
 *
 * build-stage.sh builds it into stage_blob.h (no relocations, no RIP-relative access, the placeholder once, at most
 * STAGE_MAX bytes); tests/run_stage_test.sh runs it on the host against a fake game.
 */
#include <stdint.h>

#include "stage_shared.h"

static inline __attribute__((always_inline)) struct stage_shared *sp(void) {
    uint64_t p;
    __asm__ volatile("movabsq $0x5a5a4753425a5a5a, %0" : "=r"(p)); /* STAGE_PLACEHOLDER */
    return (struct stage_shared *)(uintptr_t)p;
}

typedef uint64_t (*reg8_t)(uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t);
typedef int32_t (*alloc_t)(int64_t, int64_t, uint64_t, uint64_t, int32_t, int64_t *);
typedef int32_t (*map_t)(void **, uint64_t, int32_t, int32_t, int64_t, uint64_t);
typedef int (*open_t)(const char *, int);
typedef int64_t (*read_t)(int, void *, uint64_t);
typedef int (*close_t)(int);
typedef int (*usleep_t)(unsigned);

/* The caller that won the claim: map the block, read the image into it, sum what was read. A step that fails skips the
 * rest; its rc stays in the struct for the payload. */
static inline __attribute__((always_inline)) void stage_load(struct stage_shared *s) {
    int64_t phys = 0;
    void *v = 0;
    const int32_t arc = ((alloc_t)s->fn_alloc)(0, s->search_end, s->region_bytes, s->region_bytes,
                                               (int32_t)s->mem_type, &phys);
    s->alloc_rc = arc;
    s->phys = (uint64_t)phys;
    if (arc != 0)
        return;
    const int32_t mrc = ((map_t)s->fn_map)(&v, s->region_bytes, STAGE_MAP_PROT, 0, phys, s->region_bytes);
    s->map_rc = mrc;
    if (mrc != 0 || !v)
        return;
    s->base = (uint64_t)(uintptr_t)v;
    /* fix (a): the payload writes the image into the block from outside (and reads it back), so the game's own open /
     * read / close never run on its thread. The stage stops here with the block mapped. */
    if (s->skip_load == STAGE_LOAD_MAP)
        return;
    /* never past the block, whatever image_bytes says */
    const uint64_t want = s->image_bytes < s->region_bytes ? s->image_bytes : s->region_bytes;
    uint64_t off = 0, sum = STAGE_FNV_BASIS;
    const int fd = ((open_t)s->fn_open)(s->path, 0 /* O_RDONLY */);
    s->open_rc = fd;
    if (fd >= 0) {
        while (off < want) {
            const int64_t n = ((read_t)s->fn_read)(fd, (char *)v + off, want - off);
            if (n <= 0)
                break;
            off += (uint64_t)n;
        }
        ((close_t)s->fn_close)(fd);
        /* one pass over 6 KiB, once a launch: not unrolled (the unrolled loop costs ~100 of STAGE_MAX's bytes) */
#pragma GCC unroll 1
        for (uint64_t i = 0; i < off; i++) {
            sum ^= (uint64_t)((volatile const uint8_t *)v)[i];
            sum *= STAGE_FNV_PRIME;
        }
    }
    s->got = off;
    s->sum = sum;
}

__attribute__((section(".text.entry"), used)) uint64_t
stage_entry(uint64_t a1, uint64_t a2, uint64_t a3, uint64_t a4, uint64_t a5, uint64_t a6, uint64_t a7, uint64_t a8) {
    struct stage_shared *s = sp();
    uint64_t t = __atomic_load_n(&s->target, __ATOMIC_ACQUIRE);
    if (__builtin_expect(!t, 0)) {
        const uint64_t prev = __atomic_fetch_add(&s->calls, 1, __ATOMIC_RELAXED);
        /* fix (b): the first pass_calls registrations go straight to the game's own function - the stage does not load
         * or wait, so the display thread is never held during boot. It takes over at the next registration. */
        if (prev < s->pass_calls)
            return ((reg8_t)s->orig)(a1, a2, a3, a4, a5, a6, a7, a8);
        /* the first caller loads; any other one waits below with it */
        if (__sync_bool_compare_and_swap(&s->state, STAGE_ST_IDLE, STAGE_ST_LOADING)) {
            if (s->skip_load != STAGE_LOAD_NONE) /* FULL or MAP: allocate and map (MAP stops there, fix a) */
                stage_load(s);
            __atomic_store_n(&s->state, STAGE_ST_ASKED, __ATOMIC_RELEASE); /* the results above are final */
        }
        for (uint64_t waited = 0;;) {
            t = __atomic_load_n(&s->target, __ATOMIC_ACQUIRE);
            if (t)
                break;
            if (__atomic_load_n(&s->state, __ATOMIC_ACQUIRE) == STAGE_ST_ASKED) {
                t = __atomic_load_n(&s->answer, __ATOMIC_ACQUIRE);
                if (!t && waited >= s->wait_ms)
                    t = s->orig; /* nobody answered: the game's own function, at this call and every later one */
                if (t) {
                    /* only the stage writes target, once: whoever sets it first decides for every caller */
                    const uint64_t prev = __sync_val_compare_and_swap(&s->target, 0, t);
                    if (prev)
                        t = prev;
                    break;
                }
                waited++;
            }
            ((usleep_t)s->fn_usleep)(1000);
        }
    }
    return ((reg8_t)t)(a1, a2, a3, a4, a5, a6, a7, a8);
}
