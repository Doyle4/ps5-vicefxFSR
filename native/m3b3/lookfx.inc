/* lookfx.inc - the look tick, the module's half (ps5-fsr4-lite THIET-KE-VICETUNER-PORT.md 3.3). Included by menu.inc
 * before menu_lk.inc.
 *
 * Only with /data/viceFx/ps5-fg-look at the launch, the payload (native/one/lookhook.inc) writes "movabs r11, lk_thunk ; jmp
 * r11" over the 18 bytes at 0x64b3f68 (three whole instructions right after the prologue of the function that builds
 * the post-effect constants). lk_thunk replays them, keeps every register the function may still need, calls lk_apply
 * and jumps back to 0x64b3f7a. lk_apply runs on the game's render thread once a frame: it applies the published table
 * (up to 64 entries, SET / MUL / ADD) to both timecycle arrays just before the game loads them, and counts the ticks.
 * It never opens a file, allocates, locks or logs. Without the switch nothing jumps here and this file only keeps a
 * table nobody reads.
 *
 * Credits: ../one/look_rows.h (the site, the arrays and the entry semantics from ViceTuner v2.3.0 by HSgod, GPL-3.0). */

#define LK_LOG "/data/viceFx/ps5-framegen-logs/ps5-worker.txt"

/* ---- what the payload writes (look_rows.h struct lk_shared; its address is in LK_THUNK_FILE) ---- */
static volatile lk_shared g_lk_shared __attribute__((used, aligned(64))) = {LK_SHARED_MAGIC, 0, 0, 0, 0};

/* ---- the table: two buffers; the worker writes the one not published, then publishes it. A buffer is written again
 * only when no tick is reading (g_lk_readers 0), so the tick never sees a half-built table. ---- */
static lk_table g_lk_tab[2] __attribute__((aligned(64)));
static volatile uint32_t g_lk_pub = 0;      /* the published buffer, 0 / 1 */
static volatile uint32_t g_lk_readers = 0;  /* ticks inside lk_apply */
static volatile uint64_t g_lk_ticks = 0;    /* lk_apply's calls since the start */
static volatile uint32_t g_lk_applied = 0;  /* entries the last tick applied */

extern "C" __attribute__((used)) void lk_apply(void)
{
    __atomic_add_fetch(&g_lk_readers, 1u, __ATOMIC_SEQ_CST);
    const lk_table *t = &g_lk_tab[__atomic_load_n(&g_lk_pub, __ATOMIC_SEQ_CST) & 1u];
    const uint32_t n = t->count;
    const uint32_t done = n ? lk_apply_entries((float *)(uintptr_t)(GAME_BASE + GB(LK_VA_UPD)), t->e, n) : 0u;
    __atomic_sub_fetch(&g_lk_readers, 1u, __ATOMIC_SEQ_CST);
    g_lk_applied = done;
    __atomic_add_fetch(&g_lk_ticks, 1ull, __ATOMIC_RELAXED);
}

/* ---- the thunk: the payload checks the 8-byte mark before it and its first 10 bytes (look_rows.h lk_thunk_head) ---- */
extern "C" __attribute__((visibility("hidden"))) void lk_thunk(void);
/* where it goes back to: the game's next instruction after the 18 bytes */
extern "C" __attribute__((used)) uint64_t lk_resume = GAME_BASE + GB(LK_VA_SITE) + LK_SITE_LEN;
/* what the replayed load reads: its place is another in each game build, so the thunk takes it from here */
extern "C" __attribute__((used)) uint64_t lk_guard = GAME_BASE + GB(LK_VA_GUARD);
static_assert(LK_THUNK_MAGIC == 0x314B4E4854544B4Cull, "the mark in the asm below is look_rows.h's");
static_assert(LK_I1_LEN + LK_I2_LEN + LK_I3_LEN == LK_SITE_LEN && LK_I2_OFF == LK_I1_OFF + LK_I1_LEN &&
                  LK_I3_OFF == LK_I2_OFF + LK_I2_LEN,
              "the three replayed instructions cover the site");
__asm__(".text\n"
        ".p2align 4\n"
        ".quad 0x314B4E4854544B4C\n" /* LK_THUNK_MAGIC */
        ".globl lk_thunk\n"
        ".hidden lk_thunk\n"
        ".type lk_thunk, @function\n"
        "lk_thunk:\n"                    /* reached by jmp: rsp as the game left it (32-aligned there), r11 = us */
        "  mov lk_guard(%rip), %rax\n"   /* 1. mov rax, [rip + 0x3f36039]: the slot's address (48 8B 05 rel32) ... */
        "  mov (%rax), %rax\n"           /*    ... and the stack guard's address in it */
        "  mov (%rax), %rax\n"           /* 2. mov rax, [rax] */
        "  mov %rax, 0x9ac0(%rsp)\n"     /* 3. mov [rsp + 0x9ac0], rax */
        "  lea -768(%rsp), %rsp\n"       /* clear of anything near rsp; still 32-aligned; the flags untouched */
        "  vmovdqu %ymm0, 0(%rsp)\n"
        "  vmovdqu %ymm1, 32(%rsp)\n"
        "  vmovdqu %ymm2, 64(%rsp)\n"
        "  vmovdqu %ymm3, 96(%rsp)\n"
        "  vmovdqu %ymm4, 128(%rsp)\n"
        "  vmovdqu %ymm5, 160(%rsp)\n"
        "  vmovdqu %ymm6, 192(%rsp)\n"
        "  vmovdqu %ymm7, 224(%rsp)\n"
        "  vmovdqu %ymm8, 256(%rsp)\n"
        "  vmovdqu %ymm9, 288(%rsp)\n"
        "  vmovdqu %ymm10, 320(%rsp)\n"
        "  vmovdqu %ymm11, 352(%rsp)\n"
        "  vmovdqu %ymm12, 384(%rsp)\n"
        "  vmovdqu %ymm13, 416(%rsp)\n"
        "  vmovdqu %ymm14, 448(%rsp)\n"
        "  vmovdqu %ymm15, 480(%rsp)\n"
        "  mov %rax, 512(%rsp)\n"
        "  mov %rcx, 520(%rsp)\n"
        "  mov %rdx, 528(%rsp)\n"
        "  mov %rsi, 536(%rsp)\n"
        "  mov %rdi, 544(%rsp)\n"
        "  mov %r8, 552(%rsp)\n"
        "  mov %r9, 560(%rsp)\n"
        "  mov %r10, 568(%rsp)\n"
        "  mov %r11, 576(%rsp)\n"
        "  call lk_apply\n"              /* rsp 0 mod 16 here: lk_apply starts at 8 mod 16 (the ABI's) */
        "  mov 576(%rsp), %r11\n"
        "  mov 568(%rsp), %r10\n"
        "  mov 560(%rsp), %r9\n"
        "  mov 552(%rsp), %r8\n"
        "  mov 544(%rsp), %rdi\n"
        "  mov 536(%rsp), %rsi\n"
        "  mov 528(%rsp), %rdx\n"
        "  mov 520(%rsp), %rcx\n"
        "  mov 512(%rsp), %rax\n"
        "  vmovdqu 480(%rsp), %ymm15\n"
        "  vmovdqu 448(%rsp), %ymm14\n"
        "  vmovdqu 416(%rsp), %ymm13\n"
        "  vmovdqu 384(%rsp), %ymm12\n"
        "  vmovdqu 352(%rsp), %ymm11\n"
        "  vmovdqu 320(%rsp), %ymm10\n"
        "  vmovdqu 288(%rsp), %ymm9\n"
        "  vmovdqu 256(%rsp), %ymm8\n"
        "  vmovdqu 224(%rsp), %ymm7\n"
        "  vmovdqu 192(%rsp), %ymm6\n"
        "  vmovdqu 160(%rsp), %ymm5\n"
        "  vmovdqu 128(%rsp), %ymm4\n"
        "  vmovdqu 96(%rsp), %ymm3\n"
        "  vmovdqu 64(%rsp), %ymm2\n"
        "  vmovdqu 32(%rsp), %ymm1\n"
        "  vmovdqu 0(%rsp), %ymm0\n"
        "  lea 768(%rsp), %rsp\n"
        "  jmp *lk_resume(%rip)\n");     /* the game's 0x64b3f7a: cmp byte [rip + ...], 1 sets the flags anew */

/* ---- the worker's half ---- */
/* a table -> the buffer not published, then published; false when a tick stayed inside for 100 ms (next poll) */
static bool lk_publish_table(const lk_table &t)
{
    for (int i = 0; i < 200 && __atomic_load_n(&g_lk_readers, __ATOMIC_SEQ_CST) != 0; i++)
        usleep(500);
    if (__atomic_load_n(&g_lk_readers, __ATOMIC_SEQ_CST) != 0)
        return false;
    const uint32_t nxt = (__atomic_load_n(&g_lk_pub, __ATOMIC_SEQ_CST) ^ 1u) & 1u;
    g_lk_tab[nxt] = t;
    __atomic_store_n(&g_lk_pub, nxt, __ATOMIC_SEQ_CST);
    return true;
}
static uint32_t lk_published_count(void)
{
    return g_lk_tab[__atomic_load_n(&g_lk_pub, __ATOMIC_SEQ_CST) & 1u].count;
}

/* menu_install: tell the payload where the thunk and the shared words are */
static bool lk_publish_thunk(void)
{
    char s[128];
    const int n = lk_thunk_format(s, sizeof(s), (uint64_t)(uintptr_t)&lk_thunk, (uint64_t)(uintptr_t)&g_lk_shared);
    if (n <= 0)
        return false;
    const int fd = open(LK_THUNK_FILE, O_WRONLY | O_CREAT | O_TRUNC, 0777);
    if (fd < 0)
        return false;
    const bool ok = write(fd, s, (size_t)n) == (ssize_t)n;
    close(fd);
    return ok;
}

/* the tick's health for the State row and the log (the worker, twice a second) */
static uint64_t g_lk_tick_last = 0;      /* g_lk_ticks at the last change seen */
static uint64_t g_lk_tick_last_tsc = 0;  /* when it changed (or the anchor was first seen) */
static uint64_t g_lk_win_tsc = 0, g_lk_win_ticks = 0; /* the 10 s window of the log */
static int g_lk_win_logged = 0;
static bool g_lk_anchor_seen = false;
static bool lk_tick_health(uint64_t now, bool *tick_in)
{
    const bool in = g_lk_shared.anchor != 0;
    *tick_in = in;
    if (!in)
        return false;
    const uint64_t t = __atomic_load_n(&g_lk_ticks, __ATOMIC_RELAXED);
    if (!g_lk_anchor_seen)
    {
        g_lk_anchor_seen = true;
        g_lk_tick_last = t, g_lk_tick_last_tsc = now;
        g_lk_win_tsc = now, g_lk_win_ticks = t;
        flog(LK_LOG, "look: the payload put the tick in (%llu ticks so far)\n", (unsigned long long)t);
    }
    if (t != g_lk_tick_last)
        g_lk_tick_last = t, g_lk_tick_last_tsc = now;
    /* the log: every 10 s for the first minute, then every 10 minutes */
    const uint64_t win_ns = g_lk_win_logged < 6 ? 10000000000ull : 600000000000ull;
    if (TSC_NS(g_lk_win_tsc, now) >= win_ns)
    {
        flog(LK_LOG, "look: %llu ticks in %llu s, %u entries\n", (unsigned long long)(t - g_lk_win_ticks),
             (unsigned long long)(TSC_NS(g_lk_win_tsc, now) / 1000000000ull), lk_published_count());
        g_lk_win_tsc = now, g_lk_win_ticks = t, g_lk_win_logged++;
    }
    return TSC_NS(g_lk_tick_last_tsc, now) < 5000000000ull;
}
