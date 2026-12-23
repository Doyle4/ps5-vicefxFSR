/* lookhook.inc - the look tick, the payload's half (ps5-fsr4-lite THIET-KE-VICETUNER-PORT.md 3.3). Included by ps5fg.c
 * after trainer.inc (its tr_hex, tr_write3 and tr_detour_bytes).
 *
 * Only with /data/viceFx/ps5-fg-look, after the module started: check the module's marks (the thunk file, the mark before
 * lk_thunk, its first 10 bytes, the shared words' magic), check the 18 bytes at 0x64b3f68, then write "movabs r11,
 * lk_thunk ; jmp r11" and five nop over them in three steps (EB FE over the first 8 bytes, 50 ms, bytes 2..17, the
 * first 8 bytes), as the Trainer's tick. Any other bytes there: nothing is written. Without the switch nothing of the
 * game's code is read or written here.
 * F8.5: the write waits for the launch to settle, as the Trainer's jump (trainer.inc trainer_install_poll): the
 * module publishes the decision in the Trainer's shared words (their address is in TR_THUNK_FILE, written whether
 * the Trainer is on or not); look_install_poll writes the jump once they say settled, at most TR_QUIET_WAIT_S.
 * Credits: look_rows.h (the site from ViceTuner v2.3.0 by HSgod, GPL-3.0). */
#include "look_rows.h"

/* F8.5: what look_install checked, for the write once the launch has settled */
static struct {
    int pending;
    pid_t pid;
    uintptr_t base;
    uint64_t thunk, shared, trs, t0, next_log; /* trs: the Trainer's shared words (the settled word) */
    uint8_t cur[LK_SITE_LEN], patch[LK_SITE_LEN];
} g_lkp;

/* the Trainer's shared words, for the settled word: TR_THUNK_FILE and its mark (0 when not there) */
static uint64_t lk_tr_shared(pid_t pid) {
    char line[256];
    uint64_t t = 0, g = 0, s = 0;
    const int fd = open(TR_THUNK_FILE, O_RDONLY);
    if (fd < 0)
        return 0;
    const ssize_t n = read(fd, line, sizeof(line) - 1);
    close(fd);
    line[n > 0 ? n : 0] = 0;
    struct tr_shared sh;
    memset(&sh, 0, sizeof(sh));
    if (!tr_thunk_parse(line, &t, &g, &s) || rd(pid, s, &sh, sizeof(sh)) != 0 || sh.magic != TR_SHARED_MAGIC)
        return 0;
    return s;
}

/* F8.5: the write (was the end of look_install), the module told */
static void lk_put_jump(void) {
    const pid_t pid = g_lkp.pid;
    const uintptr_t base = g_lkp.base;
    uint32_t fail = LK_FAIL_NONE, anchor = 0;
    uint8_t now[LK_SITE_LEN];
    if (rd(pid, base + GB(LK_VA_SITE), now, sizeof(now)) != 0 || memcmp(now, g_lkp.cur, sizeof(now)) != 0) {
        out("look: %#x changed while the launch settled: not installed\n", LK_VA_SITE);
        fail = LK_FAIL_BYTES;
    } else {
        const int w = tr_write3(pid, base + GB(LK_VA_SITE), g_lkp.cur, g_lkp.patch, LK_SITE_LEN);
        uint8_t back[LK_SITE_LEN];
        if (w != 0) {
            out("look: the write at %#x failed at step %d (the original bytes put back): not installed\n", LK_VA_SITE,
                w == -1 ? 1 : 2);
            fail = LK_FAIL_WRITE;
        } else if (rd(pid, base + GB(LK_VA_SITE), back, sizeof(back)) != 0 || memcmp(back, g_lkp.patch, sizeof(back)) != 0) {
            out("look: %#x does not read back as written: not installed\n", LK_VA_SITE);
            fail = LK_FAIL_WRITE;
        } else {
            out("look: tick in at %#x (%u bytes as expected; the entry spun %u ms), thunk %#llx\n", LK_VA_SITE,
                LK_SITE_LEN, g_tr_spin_ms, (unsigned long long)g_lkp.thunk);
            anchor = 1;
        }
    }
    (void)wr(pid, g_lkp.shared + offsetof(struct lk_shared, fail), &fail, 4);
    if (anchor && wr(pid, g_lkp.shared + offsetof(struct lk_shared, anchor), &anchor, 4) != 0)
        out("look: the tick is in but the module was not told (its State row stays NEXT LAUNCH)\n");
}

static int look_install_pending(void) {
    return g_lkp.pending;
}

/* F8.5: from the payload's watch loop (ps5fg.c), every 0.5 s while the look jump waits */
static void look_install_poll(void) {
    if (!g_lkp.pending)
        return;
    if (proc_stopped(g_lkp.pid) < 0) {
        g_lkp.pending = 0;
        out("look: the game closed before the launch settled: no look tick\n");
        return;
    }
    struct tr_shared sh;
    memset(&sh, 0, sizeof(sh));
    if (rd(g_lkp.pid, g_lkp.trs, &sh, sizeof(sh)) != 0 || sh.magic != TR_SHARED_MAGIC) {
        g_lkp.pending = 0;
        const uint32_t fail = LK_FAIL_MODULE;
        (void)wr(g_lkp.pid, g_lkp.shared + offsetof(struct lk_shared, fail), &fail, 4);
        out("look: the module's settled word could not be read again: no look tick\n");
        return;
    }
    const uint64_t now = tr_mono_ms();
    const double waited = (double)(now - g_lkp.t0) / 1000.0;
    const char *why = sh.quiet_why < TR_Q_COUNT ? TR_Q_NAMES[sh.quiet_why] : "(not a known reason)";
    if (sh.quiet) {
        g_lkp.pending = 0;
        out("look: the launch settled (%.1f s of waiting) - the look tick's jump goes in now\n", waited);
        lk_put_jump();
        return;
    }
    if (now - g_lkp.t0 >= (uint64_t)TR_QUIET_WAIT_S * 1000ull) {
        g_lkp.pending = 0;
        const uint32_t fail = LK_FAIL_BUSY;
        (void)wr(g_lkp.pid, g_lkp.shared + offsetof(struct lk_shared, fail), &fail, 4);
        out("look: the launch did not settle within %d s (last: %s): no look tick this launch\n", TR_QUIET_WAIT_S, why);
        return;
    }
    if (now >= g_lkp.next_log) {
        g_lkp.next_log = now + 15000u;
        out("look: the look tick's jump waits: %s (%.0f s)\n", why, waited);
    }
}

static void look_install(pid_t pid, uintptr_t base) {
    struct stat st;
    if (stat("/data/viceFx/ps5-fg-look", &st) != 0) {
        out("look: no /data/viceFx/ps5-fg-look - no look tick, the game's code is not touched\n");
        return;
    }
    if (base != 0x400000u) {
        out("look: the game is at %#lx, not 0x400000: no look tick\n", (unsigned long)base);
        return;
    }
    /* the module's addresses (it writes them at its start, menu_install) */
    char line[160];
    uint64_t thunk = 0, shared = 0;
    int ok = 0;
    for (int i = 0; i < 40 && !ok && proc_stopped(pid) >= 0; i++) {
        const int fd = open(LK_THUNK_FILE, O_RDONLY);
        if (fd >= 0) {
            const ssize_t n = read(fd, line, sizeof(line) - 1);
            close(fd);
            line[n > 0 ? n : 0] = 0;
            ok = lk_thunk_parse(line, &thunk, &shared);
        }
        if (!ok)
            sleep_ms(500);
    }
    if (!ok) {
        out("look: the module did not write %s within 20 s: no look tick\n", LK_THUNK_FILE);
        return;
    }
    /* the module's marks: the file is this module's */
    uint64_t mk = 0, guard = 0;
    uint8_t head[LK_THUNK_HEAD_LEN];
    struct lk_shared sh;
    memset(&sh, 0, sizeof(sh));
    if (rd(pid, thunk - 8, &mk, sizeof(mk)) != 0 || mk != LK_THUNK_MAGIC || rd(pid, thunk, head, sizeof(head)) != 0 ||
        !lk_thunk_word(thunk, head) || rd(pid, lk_thunk_word(thunk, head), &guard, sizeof(guard)) != 0 ||
        guard != base + GB(LK_VA_GUARD) || rd(pid, shared, &sh, sizeof(sh)) != 0 ||
        sh.magic != LK_SHARED_MAGIC) {
        out("look: %s names addresses without the module's marks (thunk %#llx shared %#llx): no look tick\n",
            LK_THUNK_FILE, (unsigned long long)thunk, (unsigned long long)shared);
        return;
    }
    {
        const uint32_t seen = 1;
        if (wr(pid, shared + offsetof(struct lk_shared, seen), &seen, 4) != 0) {
            out("look: could not write the module's shared words: no look tick\n");
            return;
        }
    }
    uint8_t cur[LK_SITE_LEN], patch[LK_SITE_LEN];
    char hex[96];
    uint32_t fail = LK_FAIL_NONE, anchor = 0;
    (void)tr_detour_bytes(patch, LK_SITE_LEN, thunk);
    if (rd(pid, base + GB(LK_VA_SITE), cur, sizeof(cur)) != 0) {
        out("look: %#x could not be read: not installed\n", LK_VA_SITE);
        fail = LK_FAIL_BYTES;
    } else {
        const int c = lk_site_check(cur, patch);
        tr_hex(hex, sizeof(hex), cur, sizeof(cur));
        if (c == LK_SITE_OURS) {
            out("look: %#x already jumps to this module's thunk (loaded before): left as it is\n", LK_VA_SITE);
            anchor = 1;
        } else if (c != LK_SITE_ORIG) {
            out("look: %#x holds %s (not the expected %u bytes%s): not installed\n", LK_VA_SITE, hex, LK_SITE_LEN,
                c == LK_SITE_ELSEWHERE ? "; a jump to another place: an earlier module, or another tool" : "");
            fail = c == LK_SITE_ELSEWHERE ? LK_FAIL_ELSEWHERE : LK_FAIL_BYTES;
        } else {
            /* F8.5: the jump goes in from look_install_poll, once the module says the launch has settled */
            const uint64_t trs = lk_tr_shared(pid);
            if (!trs) {
                out("look: the module's settled word (%s) was not found: no look tick\n", TR_THUNK_FILE);
                fail = LK_FAIL_MODULE;
            } else {
                g_lkp.pid = pid, g_lkp.base = base, g_lkp.thunk = thunk, g_lkp.shared = shared, g_lkp.trs = trs;
                memcpy(g_lkp.cur, cur, sizeof(cur));
                memcpy(g_lkp.patch, patch, sizeof(patch));
                g_lkp.t0 = tr_mono_ms(), g_lkp.next_log = 0, g_lkp.pending = 1;
                out("look: the look tick goes in once the launch has settled (F8.5, as the Trainer's; at most %d s)\n",
                    TR_QUIET_WAIT_S);
                return;
            }
        }
    }
    (void)wr(pid, shared + offsetof(struct lk_shared, fail), &fail, 4);
    if (anchor && wr(pid, shared + offsetof(struct lk_shared, anchor), &anchor, 4) != 0)
        out("look: the tick is in but the module was not told (its State row stays NEXT LAUNCH)\n");
}
