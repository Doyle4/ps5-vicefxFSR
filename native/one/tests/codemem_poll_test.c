/* Host test of the payload's side of the first stage's handshake (native/one/codemem.inc, VI-Patch step 2): the real
 * one_stage_poll / one_codemem_world against a fake game memory, with the stage's moves played by hand. The cases are
 * the orders the console can produce:
 *   1. all15: the stage takes the answer before the next poll (it looks every 1 ms) and the launch hook bumps
 *      seen_calls, so m2inj's loop ends after the answering poll - m2inj's settle poll must still read the target back:
 *      IN USE once, the block known before the world (the module loader goes into it, not the padding).
 *   2. a padding fallback counted once however many times m2inj polls on (before the latch: bad 1 per poll, so a
 *      registration that took 2 polls turned code memory OFF from one launch).
 *   3. the world reached with the handshake never read back: the in-flight mark is cleared, neither good nor bad
 *      (all15 left good 0, bad 0, inflight 1 - the next launch would have counted it as failed).
 *   4. a good launch still counts good at the world; 5. a launch that dies after IN USE still counts as suspect;
 *   6. the stage giving up before the answer was taken: -1 once, counted once.
 * Built by run_codemem_poll_test.sh with -I native/one -I native/m2r -I native/m3b2. */
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <time.h>
#include <unistd.h>

#include "reg_shared.h"
#include "alloc_shared.h"
#include "vp_room.h"

/* what ps5fg.c and cave.inc give codemem.inc */
#define ONE_CONTROL 0
#define VA_REG_DATA 0xe7c6000u
#define VA_ALLOC_DATA 0xe7c7000u
#define VA_EBOOT_END 0xe7c8000u
static uintptr_t g_codemem_block;
static int g_codemem_mode = VP_CM_OFF;

/* the fake game: its eboot's data pages (reg_shared, stage_shared, alloc_shared) and its code padding */
#define BASE UINT64_C(0x400000)
#define BLOCK UINT64_C(0x200020000)
#define PAD_LO 0x8f69000u
#define PAD_HI 0x8f6c000u
#define PADDING_PLACE (BASE + 0x8f6a440u)
#define ORIG UINT64_C(0x800123450)
#define IMG_BYTES 6164u
#define IMG_SUM UINT64_C(0xc0939834714c0fef)
static uint8_t g_data[VA_EBOOT_END - VA_REG_DATA];
static uint8_t g_pad[PAD_HI - PAD_LO];
static int g_dead; /* the game's address space is gone: every read fails */

static uint8_t *fake_at(uintptr_t addr, size_t n) {
    if (addr >= BASE + VA_REG_DATA && addr + n <= BASE + VA_EBOOT_END)
        return g_data + (addr - BASE - VA_REG_DATA);
    if (addr >= BASE + PAD_LO && addr + n <= BASE + PAD_HI)
        return g_pad + (addr - BASE - PAD_LO);
    return NULL;
}
static int rd(pid_t pid, uintptr_t addr, void *dst, size_t n) {
    (void)pid;
    uint8_t *p = g_dead ? NULL : fake_at(addr, n);
    if (!p) {
        memset(dst, 0, n);
        return -1;
    }
    memcpy(dst, p, n);
    return 0;
}
typedef int (*copyin_t)(pid_t, const void *, intptr_t, size_t);
static int kernel_proc_copyin(pid_t pid, const void *src, intptr_t dst, size_t n) {
    (void)pid, (void)src, (void)dst, (void)n;
    return 0;
}
static int mdbg_copyin(pid_t pid, const void *src, intptr_t dst, size_t n) {
    (void)pid, (void)src, (void)dst, (void)n;
    return 0;
}
static int proc_copyin_paged(copyin_t fn, pid_t pid, const void *src, uintptr_t addr, size_t n) {
    (void)fn, (void)pid;
    uint8_t *p = g_dead ? NULL : fake_at(addr, n);
    if (!p)
        return -1;
    memcpy(p, src, n);
    return 0;
}
static int kernel_mprotect(pid_t pid, intptr_t addr, size_t n, int prot) {
    (void)pid, (void)addr, (void)n, (void)prot;
    return 0;
}
static int kernel_get_vmem_protection(pid_t pid, intptr_t addr, size_t n) {
    (void)pid, (void)addr, (void)n;
    return 7;
}
static void sleep_ms(int ms) {
    (void)ms;
}
static uint32_t kernel_get_fw_version(void) {
    return 0x10400007u;
}
/* the log: kept, so a case can count its lines */
static char g_log[1 << 16];
static size_t g_logn;
static void out(const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    const int k = vsnprintf(g_log + g_logn, sizeof(g_log) - g_logn, fmt, ap);
    va_end(ap);
    if (k > 0 && g_logn + (size_t)k < sizeof(g_log))
        g_logn += (size_t)k;
}
static uint8_t g_hook[64];
unsigned one_reghook_len(void) {
    return sizeof(g_hook);
}
unsigned one_threadblob_len(void) {
    return 32;
}
const uint8_t *one_reghook_bytes(void) {
    return g_hook;
}
uint64_t one_reghook_placeholder(void) {
    return UINT64_C(0x5a5a5a5a5a5a5a5a);
}
const uint8_t *one_threadblob_bytes(void) {
    return g_hook;
}
uint64_t one_threadblob_placeholder(void) {
    return UINT64_C(0x5b5b5b5b5b5b5b5b);
}
const char *one_stage_hash(void) {
    return "44dfd93e8ce82cad";
}
int64_t sceKernelGetDirectMemorySize(void) {
    return INT64_C(0x309600000);
}
uintptr_t one_cave_stage(int pid, uintptr_t base) {
    (void)pid;
    return base + 0x8f69bc0u;
}
uintptr_t one_cave_fallback(int pid, uintptr_t base) {
    (void)pid, (void)base;
    return PADDING_PLACE;
}

#include "codemem.inc"

static int g_fail;
#define CHECK(c, ...)                                                                                                  \
    do {                                                                                                               \
        if (!(c)) {                                                                                                    \
            g_fail++;                                                                                                  \
            printf("FAIL %s:%d: ", __FILE__, __LINE__);                                                                \
            printf(__VA_ARGS__);                                                                                       \
            printf("\n");                                                                                              \
        }                                                                                                              \
    } while (0)

static int log_count(const char *needle) {
    int n = 0;
    for (const char *p = g_log; (p = strstr(p, needle)) != NULL; p++)
        n++;
    return n;
}
static struct stage_shared *fake_stage(void) {
    return (struct stage_shared *)fake_at(BASE + STAGE_VA_SHARED, sizeof(struct stage_shared));
}

/* a launch as one_stage_setup leaves it: stage_shared written, the payload's handshake state reset, in flight */
static void arm(void) {
    memset(g_data, 0, sizeof(g_data));
    memset(g_pad, 0, sizeof(g_pad));
    g_dead = 0;
    g_logn = 0;
    g_log[0] = 0;
    struct stage_shared *s = fake_stage();
    s->magic = STAGE_MAGIC;
    s->orig = ORIG;
    s->image_bytes = IMG_BYTES;
    cm_state_new(&g_cm_st, 0x10400007u, "44dfd93e8ce82cad");
    g_codemem_block = 0;
    g_cm_test = CM_T_NONE;
    g_cm_load_payload = 0;
    g_cm_use = 1;
    g_cm_image_bytes = IMG_BYTES;
    g_cm_image_sum = IMG_SUM;
    g_cm_eboot = BASE;
    g_cm_answer = 0;
    g_cm_fb_kind = 0;
    g_cm_ans_why[0] = 0;
    g_cm_ask_ms = -1;
    g_cm_settled = 0; /* one_stage_setup resets it with the rest */
    g_cm_hook_ms = cm_now_ms();
    g_cm_last_calls = -1;
    g_cm_last_state = -1;
    g_cm_seen_shared = 0;
    g_cm_lost_shared = 0;
    codemem_inflight(&g_cm_st);
}
/* the stage at the game's first registration: block mapped, image read (sum = ours, or not), asking */
static void stage_asks(uint64_t sum) {
    struct stage_shared *s = fake_stage();
    s->calls = 1;
    s->alloc_rc = 0;
    s->map_rc = 0;
    s->phys = UINT64_C(0x182800000);
    s->base = BLOCK;
    s->open_rc = 13;
    s->got = IMG_BYTES;
    s->sum = sum;
    s->state = STAGE_ST_ASKED;
}
/* the stage sees the answer and sets its target (it jumps there; the launch hook then bumps seen_calls) */
static void stage_takes(void) {
    struct stage_shared *s = fake_stage();
    if (s->answer)
        s->target = s->answer;
}
/* the module loader's thread ran (alloc_shared as m3b3c leaves it at the world) */
static void loader_ran(void) {
    struct alloc_shared a;
    memset(&a, 0, sizeof(a));
    a.magic = A_MAGIC;
    a.created = 1;
    a.create_rc = 0;
    a.alloc_done = 1;
    memcpy(fake_at(BASE + VA_ALLOC_DATA, sizeof(a)), &a, sizeof(a));
}

int main(void) {
    const pid_t pid = 114;

    /* 1. all15's order: the answering poll, the stage takes it at once, m2inj's loop ends, m2inj's settle poll */
    arm();
    stage_asks(IMG_SUM);
    CHECK(one_stage_poll(pid, BASE) == 0, "1: the answering poll returns 0");
    CHECK(fake_stage()->answer == BLOCK, "1: the answer is the block (%#llx)", (unsigned long long)fake_stage()->answer);
    stage_takes();
    CHECK(g_codemem_block == 0, "1: nothing known before the read-back");
    CHECK(one_stage_poll(pid, BASE) == 1, "1: the settle poll returns 1");
    CHECK(g_codemem_block == BLOCK, "1: g_codemem_block = the block (%#llx)", (unsigned long long)g_codemem_block);
    CHECK(one_codemem_preloaded() == 1, "1: the module loader is in the block (M3B3C_PRELOADED)");
    for (int k = 0; k < 5; k++)
        CHECK(one_stage_poll(pid, BASE) == 1, "1: later polls return 1 again");
    CHECK(log_count("IN USE") == 1, "1: IN USE logged once (%d)", log_count("IN USE"));
    CHECK(g_cm_st.inflight == 1 && g_cm_st.good == 0 && g_cm_st.bad == 0, "1: in flight until the world (%d/%u/%u)",
          g_cm_st.inflight, g_cm_st.good, g_cm_st.bad);

    /* 4. ... and that launch reaches the world with the loader run from the block: good, PROVEN next */
    loader_ran();
    one_codemem_world(pid, BASE);
    CHECK(g_cm_st.good == 1 && g_cm_st.bad == 0 && g_cm_st.inflight == 0, "4: good launch (%u/%u/%d)", g_cm_st.good,
          g_cm_st.bad, g_cm_st.inflight);
    CHECK(cm_counts_mode(&g_cm_st) == CM_PROVEN, "4: PROVEN next");
    CHECK(log_count("good launch") == 1, "4: the good-launch line");

    /* 2. a wrong sum: the padding fallback, polled on 6 times while the registration runs - bad once, still TRIAL */
    arm();
    stage_asks(~IMG_SUM);
    CHECK(one_stage_poll(pid, BASE) == 0, "2: the answering poll returns 0");
    CHECK(fake_stage()->answer == PADDING_PLACE, "2: the answer is the padding (%#llx)",
          (unsigned long long)fake_stage()->answer);
    stage_takes();
    for (int k = 0; k < 6; k++)
        CHECK(one_stage_poll(pid, BASE) == 1, "2: poll %d returns 1 (frame generation from the padding)", k);
    CHECK(g_cm_st.bad == 1 && g_cm_st.inflight == 0, "2: bad counted once (bad %u)", g_cm_st.bad);
    CHECK(cm_counts_mode(&g_cm_st) == CM_TRIAL, "2: still TRIAL after one launch");
    CHECK(g_codemem_block == 0, "2: the block is not used");
    one_codemem_world(pid, BASE);
    CHECK(g_cm_st.bad == 1 && g_cm_st.good == 0, "2: the world adds nothing to a recorded fallback");
    CHECK(log_count("neither good nor bad") == 0, "2: no not-counted line after a recorded fallback");

    /* 3. the old m2inj: the answering poll, the stage takes it, no settle poll, then the world */
    arm();
    stage_asks(IMG_SUM);
    CHECK(one_stage_poll(pid, BASE) == 0, "3: the answering poll returns 0");
    stage_takes();
    one_codemem_world(pid, BASE);
    CHECK(g_cm_st.inflight == 0 && g_cm_st.good == 0 && g_cm_st.bad == 0, "3: not counted (%d/%u/%u)",
          g_cm_st.inflight, g_cm_st.good, g_cm_st.bad);
    CHECK(log_count("neither good nor bad") == 1, "3: the not-counted line");
    CHECK(codemem_start(&g_cm_st, 0x10400007u, "44dfd93e8ce82cad") == CM_START_SAME,
          "3: the next launch sees no suspect launch");

    /* 5. IN USE, then the game dies before the world: the next launch counts it as suspect */
    arm();
    stage_asks(IMG_SUM);
    (void)one_stage_poll(pid, BASE);
    stage_takes();
    CHECK(one_stage_poll(pid, BASE) == 1, "5: IN USE");
    g_dead = 1;
    CHECK(one_stage_poll(pid, BASE) == 1, "5: a poll after the death returns the result already read");
    CHECK(codemem_start(&g_cm_st, 0x10400007u, "44dfd93e8ce82cad") == CM_START_SUSPECT && g_cm_st.bad == 1,
          "5: the next launch counts the in-flight launch (bad %u)", g_cm_st.bad);

    /* 6. the stage gave up waiting and took the game's own function before the answer was read: -1, counted once */
    arm();
    stage_asks(IMG_SUM);
    (void)one_stage_poll(pid, BASE);
    fake_stage()->target = ORIG;
    for (int k = 0; k < 3; k++)
        CHECK(one_stage_poll(pid, BASE) == -1, "6: poll %d returns -1", k);
    CHECK(g_cm_st.bad == 1, "6: bad counted once (bad %u)", g_cm_st.bad);
    CHECK(log_count("before the payload's answer was taken") == 1, "6: its line once");

    /* 7. a struct written over after the setup is logged (once) and nothing is answered */
    arm();
    memset(fake_stage(), 0, sizeof(struct stage_shared));
    for (int k = 0; k < 3; k++)
        CHECK(one_stage_poll(pid, BASE) == 0, "7: poll %d returns 0", k);
    CHECK(log_count("does not hold its magic") == 1, "7: the written-over line once (%d)",
          log_count("does not hold its magic"));

    if (g_fail) {
        printf("codemem_poll_test: %d failed\n", g_fail);
        return 1;
    }
    printf("codemem_poll_test: all passed (7 cases)\n");
    return 0;
}
