/* lookhook.inc - the look tick, the payload's half (ps5-fsr4-lite THIET-KE-VICETUNER-PORT.md 3.3). Included by ps5fg.c
 * after trainer.inc (its tr_hex, tr_write3 and tr_detour_bytes).
 *
 * Only with /data/ps5-fg-look, after the module started: check the module's marks (the thunk file, the mark before
 * lk_thunk, its first 10 bytes, the shared words' magic), check the 18 bytes at 0x64b3f68, then write "movabs r11,
 * lk_thunk ; jmp r11" and five nop over them in three steps (EB FE over the first 8 bytes, 50 ms, bytes 2..17, the
 * first 8 bytes), as the Trainer's tick. Any other bytes there: nothing is written. Without the switch nothing of the
 * game's code is read or written here.
 * Credits: look_rows.h (the site from ViceTuner v2.3.0 by HSgod, GPL-3.0). */
#include "look_rows.h"

static void look_install(pid_t pid, uintptr_t base) {
    struct stat st;
    if (stat("/data/ps5-fg-look", &st) != 0) {
        out("look: no /data/ps5-fg-look - no look tick, the game's code is not touched\n");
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
    uint64_t mk = 0;
    uint8_t head[LK_THUNK_HEAD_LEN], want_head[LK_THUNK_HEAD_LEN];
    struct lk_shared sh;
    memset(&sh, 0, sizeof(sh));
    lk_thunk_head(want_head, base);
    if (rd(pid, thunk - 8, &mk, sizeof(mk)) != 0 || mk != LK_THUNK_MAGIC || rd(pid, thunk, head, sizeof(head)) != 0 ||
        memcmp(head, want_head, sizeof(head)) != 0 || rd(pid, shared, &sh, sizeof(sh)) != 0 ||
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
    if (rd(pid, base + LK_VA_SITE, cur, sizeof(cur)) != 0) {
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
            const int w = tr_write3(pid, base + LK_VA_SITE, cur, patch, LK_SITE_LEN);
            uint8_t back[LK_SITE_LEN];
            if (w != 0) {
                out("look: the write at %#x failed at step %d (the original bytes put back): not installed\n",
                    LK_VA_SITE, w == -1 ? 1 : 2);
                fail = LK_FAIL_WRITE;
            } else if (rd(pid, base + LK_VA_SITE, back, sizeof(back)) != 0 || memcmp(back, patch, sizeof(back)) != 0) {
                out("look: %#x does not read back as written: not installed\n", LK_VA_SITE);
                fail = LK_FAIL_WRITE;
            } else {
                out("look: tick in at %#x (%u bytes as expected), thunk %#llx\n", LK_VA_SITE, LK_SITE_LEN,
                    (unsigned long long)thunk);
                anchor = 1;
            }
        }
    }
    (void)wr(pid, shared + offsetof(struct lk_shared, fail), &fail, 4);
    if (anchor && wr(pid, shared + offsetof(struct lk_shared, anchor), &anchor, 4) != 0)
        out("look: the tick is in but the module was not told (its State row stays NEXT LAUNCH)\n");
}
