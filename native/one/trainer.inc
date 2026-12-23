/* trainer.inc - the Trainer's script tick, the payload's half (THIET-KE-TRAINER.md M2, M3). Included by ps5fg.c.
 *
 * Only with /data/viceFx/ps5-fg-trainer, after the module started: find the natives' ids in their handlers (the game's code
 * is execute-only inside the game, so the module cannot look), tell the module which were found, check the tick
 * point's bytes, then write the jump to the module's thunk over them in three steps. Without the switch nothing of
 * the game's code is read or written here. With /data/viceFx/ps5-fg-tr-anchor-b the jump goes over GET_GAME_TIMER instead.
 * Credits: trainer_rows.h. */
#include "trainer_rows.h"

static uint64_t tr_mono_ms(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000ull + (uint64_t)ts.tv_nsec / 1000000ull;
}
/* F8.5: the jump waits for the launch to settle (trainer_rows.h tr_quiet_decide): what trainer_install read */
static struct {
    int pending, anchor_b;
    pid_t pid;
    uintptr_t base;
    uint64_t thunk, ggt, shared, t0, next_log;
} g_trp;
static unsigned g_tr_spin_ms; /* F8.5: the last write's EB FE window, step 1 to step 3 */

static void tr_hex(char *s, size_t cap, const uint8_t *b, size_t n) {
    size_t k = 0;
    for (size_t i = 0; i < n && k + 4 < cap; i++)
        k += (size_t)snprintf(s + k, cap - k, "%s%02x", i ? " " : "", b[i]);
    s[k < cap ? k : cap - 1] = 0;
}

/* the three writes (trainer_rows.h tr_detour_steps); on a failed one, the original bytes go back */
static int tr_write3(pid_t pid, uintptr_t at, const uint8_t *orig, const uint8_t *patch, size_t len) {
    struct tr_wstep st[3];
    if (tr_detour_steps(orig, patch, len, st) != 0)
        return -1;
    const uint64_t t0 = tr_mono_ms();
    if (wr(pid, at + st[0].off, st[0].b, st[0].len) != 0)
        return -1; /* nothing changed (the read-back did not match) */
    sleep_ms(50);  /* every thread inside the first bytes has left them; new ones wait at +0 */
    if (wr(pid, at + st[1].off, st[1].b, st[1].len) != 0 || wr(pid, at + st[2].off, st[2].b, st[2].len) != 0) {
        (void)wr(pid, at + 2, orig + 2, len - 2);
        (void)wr(pid, at, orig, 8);
        return -2;
    }
    g_tr_spin_ms = (unsigned)(tr_mono_ms() - t0);
    return 0;
}

/* the jump over one tick point: 1 in, 0 not */
static int tr_anchor(pid_t pid, uintptr_t base, uint32_t va, const uint8_t *want, size_t len, uint64_t target,
                     const char *name, uint32_t *fail) {
    uint8_t cur[32], patch[32];
    char hex[128];
    if (rd(pid, base + GB(va), cur, len) != 0) {
        out("trainer: %s at %#x could not be read: no script tick\n", name, va);
        *fail = TR_FAIL_BYTES;
        return 0;
    }
    (void)tr_detour_bytes(patch, len, target);
    if (!memcmp(cur, patch, len)) {
        out("trainer: %s already jumps to this module's tick (loaded before): left as it is\n", name);
        return 1;
    }
    if (!gb_same(cur, va, want, (uint32_t)len)) {
        tr_hex(hex, sizeof(hex), cur, len);
        const int ours = cur[0] == 0x49 && cur[1] == 0xBB;
        out("trainer: %s entry is %s (%s): no script tick\n", name,
            ours ? "a jump to another place (an earlier module, or another tool)" : "not the expected bytes", hex);
        *fail = ours ? TR_FAIL_ELSEWHERE : TR_FAIL_BYTES;
        return 0;
    }
    out("trainer: %s entry matches (%u bytes)\n", name, (unsigned)len);
    const int w = tr_write3(pid, base + GB(va), cur, patch, len);
    if (w != 0) {
        out("trainer: the write into %s failed at step %d (the original bytes put back): no script tick\n", name,
            w == -1 ? 1 : 2);
        *fail = TR_FAIL_WRITE;
        return 0;
    }
    uint8_t back[32];
    if (rd(pid, base + GB(va), back, len) == 0 && !memcmp(back, patch, len)) {
        out("trainer: detour in (3 steps; the entry spun %u ms)\n", g_tr_spin_ms);
        return 1;
    }
    out("trainer: %s does not read back as written: no script tick\n", name);
    *fail = TR_FAIL_WRITE;
    return 0;
}

static void trainer_install(pid_t pid, uintptr_t base) {
    struct stat st;
    if (stat("/data/viceFx/ps5-fg-trainer", &st) != 0) {
        out("trainer: no /data/viceFx/ps5-fg-trainer - no script tick, the game's code is not touched (Hour and Freeze time "
            "work without it)\n");
        return;
    }
    const int anchor_b = stat("/data/viceFx/ps5-fg-tr-anchor-b", &st) == 0;
    if (base != 0x400000u) {
        out("trainer: the game is at %#lx, not 0x400000: no script tick\n", (unsigned long)base);
        return;
    }
    /* the module's addresses (it writes them when its worker starts) */
    char line[256];
    uint64_t thunk = 0, ggt = 0, shared = 0;
    int ok = 0;
    for (int i = 0; i < 40 && !ok && proc_stopped(pid) >= 0; i++) {
        const int fd = open(TR_THUNK_FILE, O_RDONLY);
        if (fd >= 0) {
            const ssize_t n = read(fd, line, sizeof(line) - 1);
            close(fd);
            line[n > 0 ? n : 0] = 0;
            ok = tr_thunk_parse(line, &thunk, &ggt, &shared);
        }
        if (!ok)
            sleep_ms(500);
    }
    if (!ok) {
        out("trainer: the module did not write %s within 20 s: no script tick\n", TR_THUNK_FILE);
        return;
    }
    /* the module's marks: the file is this module's */
    uint64_t mk[2] = {0, 0}, mg[2] = {0, 0};
    struct tr_shared sh;
    memset(&sh, 0, sizeof(sh));
    if (rd(pid, thunk - 8, mk, sizeof(mk)) != 0 || mk[0] != TR_THUNK_MAGIC || (uint32_t)mk[1] != TR_THUNK_HEAD ||
        rd(pid, ggt - 8, mg, sizeof(mg)) != 0 || mg[0] != TR_GGT_MAGIC || rd(pid, shared, &sh, sizeof(sh)) != 0 ||
        sh.magic != TR_SHARED_MAGIC) {
        out("trainer: %s names addresses without the module's marks (thunk %#llx ggt %#llx shared %#llx): no script "
            "tick\n",
            TR_THUNK_FILE, (unsigned long long)thunk, (unsigned long long)ggt, (unsigned long long)shared);
        return;
    }
    /* the natives: each handler must carry its id (TR_ID_WINDOW bytes from its start). One that does not greys only
     * the rows that call it (each feature has its own need mask); the tick goes in on the round 1 gate alone */
    static uint8_t win[TR_ID_WINDOW];
    static uint8_t count[TR_N_COUNT];
    uint64_t bound = 0;
    int found = 0;
    for (int k = 0; k < TR_N_COUNT; k++) {
        const struct tr_native *n = &TR_NATIVES[k];
        int at = -1, c = 0;
        if (rd(pid, base + GB(n->va), win, sizeof(win)) == 0)
            c = tr_find_id(win, sizeof(win), n->id, &at);
        count[k] = (uint8_t)(c > 2 ? 2 : c);
        if (c == 1) {
            bound |= TR_BIT(k), found++;
            if (at != (int)n->id_off)
                out("trainer: %s's id at +%#x (expected +%#x)\n", n->name, (unsigned)at, (unsigned)n->id_off);
        }
    }
    out("trainer: natives %d known, %d found, %d missing\n", TR_N_COUNT, found, TR_N_COUNT - found);
    for (int k = 0; k < TR_N_COUNT; k++)
        if (!(bound & TR_BIT(k)))
            out("trainer: %s not found at %#x: its id %s - its rows stay greyed\n", TR_NATIVES[k].name,
                (unsigned)TR_NATIVES[k].va, count[k] ? "is there more than once" : "is not there");
    /* the Season row (ViceTuner port V6): the setter and the lock's two calls must hold the bytes ViceTuner's call
     * was made against; only read here (the game's code is execute-only inside the game, so the module cannot look) */
    {
        static const struct {
            uint32_t va, len;
            const uint8_t *want;
            const char *name;
        } S[3] = {{TR_VA_SEASON_SET, sizeof(TR_SEASON_SET_BYTES), TR_SEASON_SET_BYTES, "the season setter"},
                  {TR_VA_LOCK_FN, sizeof(TR_LOCK_BYTES), TR_LOCK_BYTES, "its lock"},
                  {TR_VA_UNLOCK_FN, sizeof(TR_UNLOCK_BYTES), TR_UNLOCK_BYTES, "its unlock"}};
        uint32_t season_ok = 1;
        for (int k = 0; k < 3; k++) {
            uint8_t b[32];
            char hex[128];
            memset(b, 0, sizeof(b));
            if (rd(pid, base + GB(S[k].va), b, S[k].len) != 0 || !gb_same(b, S[k].va, S[k].want, S[k].len)) {
                tr_hex(hex, sizeof(hex), b, S[k].len);
                out("trainer: %s at %#x is not the expected bytes (%s): the Season row stays greyed\n", S[k].name,
                    S[k].va, hex);
                season_ok = 0;
            }
        }
        if (season_ok)
            out("trainer: the season setter 0x53bacd0 and its lock 0x1050 / unlock 0x1000 hold the expected bytes\n");
        if (wr(pid, shared + offsetof(struct tr_shared, season_ok), &season_ok, 4) != 0)
            out("trainer: could not tell the module about the season setter (the Season row stays greyed)\n");
    }
    /* the Spawn row (T9, THIET-KE-TRAINER2.md 2.7 point 3): the game's vehicle cheat function and the two instructions
     * that use its handle word must hold the bytes measured in our copy; otherwise the module never calls it */
    {
        static const struct {
            uint32_t va, len;
            const uint8_t *want;
            const char *name;
        } S[3] = {{TR_VA_SPAWN_FN, sizeof(TR_SPAWN_FN_BYTES), TR_SPAWN_FN_BYTES, "the vehicle cheat function"},
                  {TR_VA_SPAWN_RD, sizeof(TR_SPAWN_RD_BYTES), TR_SPAWN_RD_BYTES, "its handle word's read"},
                  {TR_VA_SPAWN_WR, sizeof(TR_SPAWN_WR_BYTES), TR_SPAWN_WR_BYTES, "its handle word's write"}};
        uint32_t spawn_ok = 1;
        for (int k = 0; k < 3; k++) {
            uint8_t b[32];
            char hex[128];
            memset(b, 0, sizeof(b));
            if (rd(pid, base + GB(S[k].va), b, S[k].len) != 0 || !gb_same(b, S[k].va, S[k].want, S[k].len)) {
                tr_hex(hex, sizeof(hex), b, S[k].len);
                out("trainer: %s at %#x is not the expected bytes (%s): the Spawn row stays greyed\n", S[k].name,
                    S[k].va, hex);
                spawn_ok = 0;
            }
        }
        if (spawn_ok)
            out("trainer: spawn function 0x5378380 and its handle word 0xa753e4c hold the expected bytes\n");
        if (wr(pid, shared + offsetof(struct tr_shared, spawn_ok), &spawn_ok, 4) != 0)
            out("trainer: could not tell the module about the spawn function (the Spawn row stays greyed)\n");
    }
    {
        const uint64_t seen = 1;
        if (wr(pid, shared + offsetof(struct tr_shared, bound), &bound, 8) != 0 ||
            wr(pid, shared + offsetof(struct tr_shared, seen), &seen, 8) != 0) {
            out("trainer: could not tell the module which natives were found: no script tick\n");
            return;
        }
    }
    if ((bound & TR_NEED_GATE) != TR_NEED_GATE) {
        out("trainer: PLAYER_PED_ID / IS_SCREEN_FADED_IN not found: a tick could do nothing - no script tick\n");
        const uint32_t fail = TR_FAIL_GATE;
        (void)wr(pid, shared + offsetof(struct tr_shared, fail), &fail, 4);
        return;
    }
    /* F8.5: the jump goes in from trainer_install_poll, once the module says the launch has settled */
    g_trp.pid = pid, g_trp.base = base, g_trp.thunk = thunk, g_trp.ggt = ggt, g_trp.shared = shared;
    g_trp.anchor_b = anchor_b, g_trp.t0 = tr_mono_ms(), g_trp.next_log = 0, g_trp.pending = 1;
    out("trainer: the script tick goes in once the launch has settled (F8.5: the module up 20 s, no compile or build "
        "for 10 s, the game's reset closed, no LSFG build to come; at most %d s)\n",
        TR_QUIET_WAIT_S);
}

/* F8.5: the anchor's checks, the jump, the module told (was the end of trainer_install) */
static void tr_put_jump(void) {
    const pid_t pid = g_trp.pid;
    const uintptr_t base = g_trp.base;
    const uint64_t shared = g_trp.shared;
    uint32_t fail = TR_FAIL_NONE, anchor = 0;
    if (g_trp.anchor_b) {
        /* anchor B: GET_GAME_TIMER replaced whole; its own id must be where it was measured */
        uint8_t w[0x40];
        int at = -1;
        const int c = rd(pid, base + GB(TR_VA_GGT), w, sizeof(w)) == 0 ? tr_find_id(w, sizeof(w), TR_GGT_ID, &at) : 0;
        if (c != 1 || at != 0x1a) {
            out("trainer: GET_GAME_TIMER at %#x does not carry its id at +0x1a: no script tick\n", TR_VA_GGT);
            fail = TR_FAIL_BYTES;
        } else if (tr_anchor(pid, base, TR_VA_GGT, TR_GGT_BYTES, TR_GGT_LEN, g_trp.ggt, "GET_GAME_TIMER", &fail))
            anchor = 2;
    } else if (tr_anchor(pid, base, TR_VA_SCRIPT_CALL, TR_SC_BYTES, TR_SC_LEN, g_trp.thunk, "script_call", &fail))
        anchor = 1;
    (void)wr(pid, shared + offsetof(struct tr_shared, fail), &fail, 4);
    if (anchor && wr(pid, shared + offsetof(struct tr_shared, anchor), &anchor, 4) != 0)
        out("trainer: the tick is in but the module was not told (its State row says CLOCK ONLY)\n");
    if (anchor)
        out("trainer: script tick in (%s)\n", anchor == 2 ? "anchor B, GET_GAME_TIMER" : "anchor A, script_call");
}

static int trainer_install_pending(void) {
    return g_trp.pending;
}

/* F8.5: from the payload's watch loop (ps5fg.c), every 0.5 s while the jump waits */
static void trainer_install_poll(void) {
    if (!g_trp.pending)
        return;
    if (proc_stopped(g_trp.pid) < 0) {
        g_trp.pending = 0;
        out("trainer: the game closed before the launch settled: no script tick\n");
        return;
    }
    struct tr_shared sh;
    memset(&sh, 0, sizeof(sh));
    if (rd(g_trp.pid, g_trp.shared, &sh, sizeof(sh)) != 0 || sh.magic != TR_SHARED_MAGIC) {
        g_trp.pending = 0;
        out("trainer: the module's shared words could not be read again: no script tick\n");
        return;
    }
    const uint64_t now = tr_mono_ms();
    const double waited = (double)(now - g_trp.t0) / 1000.0;
    const char *why = sh.quiet_why < TR_Q_COUNT ? TR_Q_NAMES[sh.quiet_why] : "(not a known reason)";
    if (sh.quiet) {
        g_trp.pending = 0;
        out("trainer: the launch settled (%.1f s of waiting) - the tick's jump goes in now\n", waited);
        tr_put_jump();
        return;
    }
    if (now - g_trp.t0 >= (uint64_t)TR_QUIET_WAIT_S * 1000ull) {
        g_trp.pending = 0;
        const uint32_t fail = TR_FAIL_BUSY;
        (void)wr(g_trp.pid, g_trp.shared + offsetof(struct tr_shared, fail), &fail, 4);
        out("trainer: the launch did not settle within %d s (last: %s): no script tick this launch (Hour and Freeze "
            "time work without it)\n",
            TR_QUIET_WAIT_S, why);
        return;
    }
    if (now >= g_trp.next_log) {
        g_trp.next_log = now + 15000u;
        out("trainer: the tick's jump waits: %s (%.0f s)\n", why, waited);
    }
}
