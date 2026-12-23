/* Host test of native/m3b3/sbxdata.h (issue 30): when /data/viceFx is mounted into the game's sandbox, when it is left
 * alone, and that taking it away removes nothing but our own empty folders. A real folder tree stands for the console;
 * a mount is a symbolic link in the place of the (empty) mount point.
 *   bash native/m3b3/tests/run_sbxdata_test.sh */
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static int sbx_sys_mount(const char *from, const char *on);
static int sbx_sys_unmount(const char *on, int force);
static uint64_t sbx_sys_fd_vnode(int fd);
static void sbx_sys_roots(int pid, uint64_t *game, uint64_t *system);
#define SBX_CUSTOM_SYS 1
#include "../sbxdata.h"

static int g_fail, g_checks;
#define CHECK(c)                                                                                                       \
    do {                                                                                                               \
        g_checks++;                                                                                                    \
        if (!(c)) {                                                                                                    \
            fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #c);                                               \
            g_fail = 1;                                                                                                \
        }                                                                                                              \
    } while (0)

#define T "PPSA38500"
#define IMG "/data/viceFx/ps5-lsfg/module.img"
#define SB0 SBX_ROOT "/" T "_000"
#define SB1 SBX_ROOT "/" T "_001"
#define SYSROOT 1u

static uint64_t g_game_root, g_sys_root = SYSROOT;
static int g_mount_errno, g_busy, g_mounts, g_unmounts, g_forced, g_waits;

static int sbx_sys_mount(const char *from, const char *on) {
    if (g_mount_errno) {
        errno = g_mount_errno;
        return -1;
    }
    CHECK(strcmp(from, SBX_HOST "/data/viceFx") == 0); /* our one folder, never all of /data */
    CHECK(rmdir(on) == 0);                             /* an empty mount point: it hides nothing */
    CHECK(symlink(from, on) == 0);
    g_mounts++;
    return 0;
}
static int sbx_sys_unmount(const char *on, int force) {
    struct stat st;
    if (lstat(on, &st) != 0) {
        errno = ENOENT;
        return -1;
    }
    if (!S_ISLNK(st.st_mode)) {
        errno = EINVAL;
        return -1;
    }
    if (g_busy > 0 && !force) {
        g_busy--;
        errno = EBUSY;
        return -1;
    }
    g_unmounts++, g_forced += force;
    CHECK(unlink(on) == 0 && mkdir(on, 0777) == 0);
    return 0;
}
static uint64_t sbx_sys_fd_vnode(int fd) {
    struct stat st;
    return fstat(fd, &st) == 0 ? (uint64_t)st.st_ino : 0;
}
static void sbx_sys_roots(int pid, uint64_t *game, uint64_t *system) {
    CHECK(pid == 77);
    *game = g_game_root, *system = g_sys_root;
}
static void wait_ms(long ms) {
    CHECK(ms == 200);
    g_waits++;
}

static uint64_t ino(const char *p) {
    struct stat st;
    return stat(p, &st) == 0 ? (uint64_t)st.st_ino : 0;
}
static int there(const char *p) {
    struct stat st;
    return lstat(p, &st) == 0;
}
static unsigned mode(const char *p) {
    struct stat st;
    return stat(p, &st) == 0 ? (unsigned)st.st_mode & 0777u : 0;
}
static void put(const char *p, size_t n) {
    FILE *f = fopen(p, "wb");
    CHECK(f != NULL);
    for (size_t i = 0; f && i < n; i++)
        fputc('x', f);
    if (f)
        fclose(f);
    CHECK(chmod(p, 0644) == 0);
}
static void sh(const char *cmd) { CHECK(system(cmd) == 0); }
/* a fresh console: /data/viceFx with the image (100 bytes) and a player's file beside it, one sandbox folder */
static void fresh(void) {
    sh("chmod -R u+rwx '" SBX_ROOT "' '" SBX_HOST "' 2>/dev/null; rm -rf '" SBX_ROOT "' '" SBX_HOST "'; "
       "mkdir -p '" SB0 "/app0' '" SBX_ROOT "/NPXS40000_000' '" SBX_HOST "/data/viceFx/ps5-lsfg' '" SBX_HOST "/data/other'");
    put(SBX_HOST IMG, 100);
    put(SBX_HOST "/data/other/game.bin", 5);
    put(SBX_HOST "/data/viceFx/ps5-fg-gens1", 0);
    CHECK(chmod(SBX_HOST "/data/viceFx", 0755) == 0);
    g_game_root = ino(SB0), g_sys_root = SYSROOT;
    g_mount_errno = g_busy = g_mounts = g_unmounts = g_forced = g_waits = 0;
}
static int host_whole(void) {
    return ino(SBX_HOST IMG) && ino(SBX_HOST "/data/other/game.bin") && ino(SBX_HOST "/data/viceFx/ps5-fg-gens1");
}

static void test_names(void) {
    CHECK(sbx_is_slot("PPSA38500_000", T) && sbx_is_slot("PPSA38500_12", T));
    CHECK(!sbx_is_slot("PPSA38500", T) && !sbx_is_slot("PPSA38500_", T) && !sbx_is_slot("PPSA38500_00a", T));
    CHECK(!sbx_is_slot("PPSA38501_000", T) && !sbx_is_slot("NPXS40000_000", T) && !sbx_is_slot("..", T));
}

/* the console of issue 30: the game in its sandbox, nothing put /data there */
static void test_mounts(void) {
    struct sbx_state s;
    fresh();
    CHECK(sbx_open(&s, 77, T, IMG, 100, 1) == SBX_MOUNTED && g_mounts == 1);
    CHECK(strcmp(s.on, SB0 "/data/viceFx") == 0 && strcmp(s.dir, SB0) == 0);
    CHECK(ino(SB0 IMG) == ino(SBX_HOST IMG));  /* what the game opens now */
    CHECK(!there(SB0 "/data/other"));          /* and nothing else of /data */
    CHECK(strstr(s.note, "in sight") && !strstr(s.note, "STILL NOT") && strstr(s.note, "the game's root"));
    CHECK(mode(SBX_HOST IMG) == 0644 && mode(SBX_HOST "/data/viceFx") == 0755); /* a root game: modes untouched */
    CHECK(sbx_release(&s, 25, wait_ms) == 1 && !s.on[0] && g_unmounts == 1 && g_forced == 0 && g_waits == 0);
    CHECK(!there(SB0 "/data") && there(SB0 "/app0") && host_whole());
    CHECK(sbx_release(&s, 25, wait_ms) == 1 && g_unmounts == 1); /* nothing held: nothing done */

    /* a game that is not root gets the mode bits on our folder only */
    fresh();
    const mode_t um = umask(022);
    CHECK(sbx_open(&s, 77, T, IMG, 100, 0) == SBX_MOUNTED);
    CHECK(mode(SBX_HOST IMG) == 0666 && mode(SBX_HOST "/data/viceFx") == 0777 && mode(SBX_HOST "/data/viceFx/ps5-lsfg") == 0777);
    CHECK(mode(SBX_HOST "/data/viceFx/ps5-fg-gens1") == 0666 && mode(SBX_HOST "/data/other/game.bin") == 0644);
    CHECK(umask(um) == 0);
    CHECK(strstr(s.note, "file modes opened") != NULL);
    CHECK(sbx_release(&s, 25, wait_ms) == 1 && host_whole());
}

/* every console where the game sees /data today, or where the answer is not clear: nothing is touched */
static void test_left_alone(void) {
    struct sbx_state s;
    fresh();
    g_game_root = SYSROOT; /* the game was taken out of its sandbox */
    CHECK(sbx_open(&s, 77, T, IMG, 100, 0) == SBX_NOT_JAILED);
    fresh();
    g_game_root = 0; /* a reading failed */
    CHECK(sbx_open(&s, 77, T, IMG, 100, 0) == SBX_UNKNOWN);
    fresh();
    g_sys_root = 0;
    CHECK(sbx_open(&s, 77, T, IMG, 100, 0) == SBX_UNKNOWN);
    CHECK(!s.on[0] && s.note[0] && g_mounts == 0 && !there(SB0 "/data") && mode(SBX_HOST IMG) == 0644);

    fresh(); /* another payload put all of /data into the sandbox */
    CHECK(symlink(SBX_HOST "/data", SB0 "/data") == 0);
    CHECK(sbx_open(&s, 77, T, IMG, 100, 0) == SBX_SEES && !s.on[0] && g_mounts == 0);
    CHECK(sbx_release(&s, 25, wait_ms) == 1 && g_unmounts == 0 && there(SB0 "/data"));
    CHECK(sbx_sweep(T) == 0 && host_whole() && there(SBX_HOST "/data/viceFx"));

    fresh(); /* no sandbox folder of the title */
    sh("rm -rf '" SB0 "'");
    CHECK(sbx_open(&s, 77, T, IMG, 100, 0) == SBX_UNKNOWN && g_mounts == 0);
    fresh(); /* two, and none is the game's root */
    CHECK(mkdir(SB1, 0777) == 0);
    g_game_root = ino(SBX_ROOT "/NPXS40000_000");
    CHECK(sbx_open(&s, 77, T, IMG, 100, 0) == SBX_UNKNOWN && g_mounts == 0 && strstr(s.note, "2 folder(s)"));
}

static void test_which_folder(void) {
    struct sbx_state s;
    fresh(); /* a leftover _000 beside the game's _001 */
    CHECK(mkdir(SB1, 0777) == 0);
    g_game_root = ino(SB1);
    CHECK(sbx_open(&s, 77, T, IMG, 100, 1) == SBX_MOUNTED && strcmp(s.dir, SB1) == 0 && !there(SB0 "/data"));
    CHECK(sbx_release(&s, 25, wait_ms) == 1);
    fresh(); /* the vnode does not answer: the only folder is taken */
    g_game_root = 12345678901ull;
    CHECK(sbx_open(&s, 77, T, IMG, 100, 1) == SBX_MOUNTED && strcmp(s.dir, SB0) == 0 && strstr(s.note, "the only one"));
    CHECK(sbx_release(&s, 25, wait_ms) == 1);
}

static void test_refused_and_busy(void) {
    struct sbx_state s;
    fresh();
    g_mount_errno = EPERM;
    CHECK(sbx_open(&s, 77, T, IMG, 100, 0) == SBX_FAILED && !s.on[0] && !there(SB0 "/data"));
    CHECK(strstr(s.note, "refused (errno 1)") && mode(SBX_HOST IMG) == 0644);

    fresh();
    CHECK(sbx_open(&s, 77, T, IMG, 100, 1) == SBX_MOUNTED);
    g_busy = 3;
    CHECK(sbx_release(&s, 25, wait_ms) == 1 && g_waits == 3 && g_forced == 0 && !there(SB0 "/data"));
    fresh();
    CHECK(sbx_open(&s, 77, T, IMG, 100, 1) == SBX_MOUNTED);
    g_busy = 1000;
    CHECK(sbx_release(&s, 25, wait_ms) == 1 && g_waits == 24 && g_forced == 1 && host_whole());

    fresh(); /* the system took the sandbox away with the game */
    CHECK(sbx_open(&s, 77, T, IMG, 100, 1) == SBX_MOUNTED);
    CHECK(unlink(SB0 "/data/viceFx") == 0);
    sh("rm -rf '" SB0 "'");
    CHECK(sbx_release(&s, 25, wait_ms) == 1 && !s.on[0] && host_whole());
}

/* the payload was ended while the game ran: the next start clears its mount, and only that */
static void test_sweep(void) {
    struct sbx_state s;
    fresh();
    CHECK(sbx_open(&s, 77, T, IMG, 100, 1) == SBX_MOUNTED);
    CHECK(mkdir(SB1, 0777) == 0 && mkdir(SB1 "/data", 0777) == 0 && mkdir(SB1 "/data/viceFx", 0777) == 0);
    put(SB1 "/data/viceFx/kept.txt", 3); /* a plain folder, not a mount */
    CHECK(sbx_sweep(T) == 1 && g_unmounts == 1);
    CHECK(!there(SB0 "/data") && there(SB1 "/data/viceFx/kept.txt") && host_whole());
    CHECK(sbx_sweep(T) == 0);
    sh("rm -rf '" SBX_ROOT "'");
    CHECK(sbx_sweep(T) == 0);
}

/* the test switch: mounts where it is not needed, never over a /data/viceFx that is there */
static void test_switch(void) {
    struct sbx_state s;
    fresh();
    put(SBX_TEST_SWITCH, 0);
    g_game_root = SYSROOT;
    CHECK(sbx_open(&s, 77, T, IMG, 100, 1) == SBX_MOUNTED && strcmp(s.on, SB0 "/data/viceFx") == 0);
    CHECK(strstr(s.note, "ps5-fg-test-sbxdata") != NULL);
    CHECK(sbx_release(&s, 25, wait_ms) == 1 && !there(SB0 "/data") && host_whole());
    fresh();
    put(SBX_TEST_SWITCH, 0);
    CHECK(symlink(SBX_HOST "/data", SB0 "/data") == 0);
    CHECK(sbx_open(&s, 77, T, IMG, 100, 1) == SBX_MOUNTED && strcmp(s.on, SB0 "/vfxtest") == 0);
    CHECK(ino(SB0 "/vfxtest/ps5-lsfg/module.img") == ino(SBX_HOST IMG));
    CHECK(sbx_release(&s, 25, wait_ms) == 1 && !there(SB0 "/vfxtest") && there(SB0 "/data") && host_whole());
}

int main(void) {
    test_names();
    test_mounts();
    test_left_alone();
    test_which_folder();
    test_refused_and_busy();
    test_sweep();
    test_switch();
    printf("sbxdata: %d checks, %s\n", g_checks, g_fail ? "FAILED" : "all pass");
    return g_fail;
}
