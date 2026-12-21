/* stabhook.inc - the settings tab, the payload's half (ps5-fsr4-lite THIET-KE-SETTINGS-TAB-PS5.md 3). Included by ps5fg.c
 * after lookhook.inc (trainer.inc's tr_detour_steps through stab_rows.h).
 *
 * Only with /data/viceFx/ps5-fg-stab, after the module started: wait for the module's entries (STAB_THUNK_FILE, written at the
 * worker's first poll), then stab_install_run (stab_rows.h, host-tested with the eboot's bytes): the module's marks,
 * every site's bytes, then the jumps in the order text, visit, collect, tab (mode 3: visit and collect only), each in
 * three steps, all put back when one fails. Without the switch nothing of the game's code is read or written here. */
#include "stab_rows.h"

static int stab_io_rd(void *ctx, uint64_t at, void *dst, size_t n) {
    return rd(*(pid_t *)ctx, (uintptr_t)at, dst, n);
}
static int stab_io_wr(void *ctx, uint64_t at, const void *src, size_t n) {
    return wr(*(pid_t *)ctx, (uintptr_t)at, src, n);
}
static void stab_io_sleep(void *ctx, unsigned ms) {
    (void)ctx;
    sleep_ms((long)ms);
}
static void stab_io_log(void *ctx, const char *line) {
    (void)ctx;
    out("%s", line);
}

static void stab_install(pid_t pid, uintptr_t base) {
    char t[16];
    const int sfd = open(STAB_SWITCH_FILE, O_RDONLY);
    if (sfd < 0) {
        out("settings tab: no %s - the game's Settings menu is not touched\n", STAB_SWITCH_FILE);
        return;
    }
    const ssize_t sn = read(sfd, t, sizeof(t));
    close(sfd);
    const uint32_t mode = stab_mode_parse(t, sn > 0 ? (size_t)sn : 0u);
    if (!stab_mode_wants(mode)) {
        out("settings tab: %s says off - the game's Settings menu is not touched\n", STAB_SWITCH_FILE);
        return;
    }
    if (base != 0x400000u) {
        out("settings tab: the game is at %#lx, not 0x400000: not installed\n", (unsigned long)base);
        return;
    }
    char line[256];
    struct stab_addrs a;
    memset(&a, 0, sizeof(a));
    int ok = 0;
    for (int i = 0; i < 40 && !ok && proc_stopped(pid) >= 0; i++) {
        const int fd = open(STAB_THUNK_FILE, O_RDONLY);
        if (fd >= 0) {
            const ssize_t n = read(fd, line, sizeof(line) - 1);
            close(fd);
            line[n > 0 ? n : 0] = 0;
            ok = stab_thunk_parse(line, &a);
        }
        if (!ok)
            sleep_ms(500);
    }
    if (!ok) {
        out("settings tab: the module did not write %s within 20 s: not installed\n", STAB_THUNK_FILE);
        return;
    }
    pid_t p = pid;
    const struct stab_io io = {&p, stab_io_rd, stab_io_wr, stab_io_sleep, stab_io_log};
    struct stab_result r;
    (void)stab_install_run(&io, base, &a, mode, &r);
}
