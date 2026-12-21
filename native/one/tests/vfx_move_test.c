/* vfx_move_test.c - host test of vfx_move.inc (every ViceFX file moved from /data into /data/viceFx), in a temporary
 * folder shaped like a console's /data (DATADIR-DESIGN-1218 9, H2): switches, value files, the settings folder, the
 * DLL folder, the logs folder, stray logs, a live lock, the testpad and other homebrew's entries that must stay. */
#include <dirent.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#define T "/tmp/vfx_move_test"
#define VFX_OLD_DIR T "/data"
#define VFX_DIR T "/data/viceFx"
#include "../vfx_move.inc"

static int g_fail = 0;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); g_fail++; } } while (0)

static void put(const char *p, const char *s)
{
    FILE *f = fopen(p, "w");
    if (f) { fputs(s, f); fclose(f); }
}
static int has(const char *p)
{
    struct stat st;
    return lstat(p, &st) == 0;
}
static int same(const char *p, const char *s)
{
    char b[128] = "";
    FILE *f = fopen(p, "r");
    if (!f) return 0;
    const size_t n = fread(b, 1, sizeof(b) - 1, f);
    fclose(f);
    b[n] = 0;
    return !strcmp(b, s);
}
#define D VFX_OLD_DIR
#define V VFX_DIR
#define L VFX_LOGS_DIR

int main(void)
{
    if (system("rm -rf " T " && mkdir -p " T "/data") != 0) return 2;
    /* the console before: switches (folders), a value file, settings, the DLL, logs, strays, foreign entries */
    mkdir(D "/ps5-fg-lens", 0777); put(D "/ps5-fg-lens/windylens.wld", "lens pack");
    mkdir(D "/ps5-fg-upscaler-fsr4", 0777);
    put(D "/ps5-fg-tr-slots.txt", "slots");
    mkdir(D "/ps5-fg", 0777); put(D "/ps5-fg/settings.txt", "settings");
    mkdir(D "/ps5-lsfg", 0777); put(D "/ps5-lsfg/Lossless.dll", "dll");
    mkdir(D "/ps5-framegen-logs", 0777); put(D "/ps5-framegen-logs/ps5-worker.txt", "worker");
    put(D "/ps5-heap.txt", "stray heap"); put(D "/ps5-uimo-0-1.bin", "uimo"); put(D "/ps5-fwprobe-20261130-034904.txt", "fw");
    put(D "/ps5-lsfg-agc.txt", "agc");
    mkdir(D "/ps5-fg-testpad", 0777);                     /* owner rule: stays */
    put(D "/ps5-other", "another homebrew");              /* ps5-* is not ours as a whole */
    mkdir(D "/pldmgr", 0777); put(D "/ohmod-x", "never touched"); put(D "/onion-overlay-shot", "onion");
    mkdir(D "/logs", 0777); put(D "/logs/arsenal-x.log", "arsenal");
    symlink(D "/ps5-other", D "/ps5-fg-link");            /* a link: skipped */
    char pid[32]; snprintf(pid, sizeof(pid), "%d", (int)getppid());
    put(D "/ps5-fg-auto.pid", pid);                       /* a live lock: not moved */
    put(D "/ps5-fg-armed.pid", "999999");                 /* a dead one: moved */

    /* 1. the game running: nothing moves */
    vfx_move_start(1, "test");
    CHECK(has(D "/ps5-fg-lens") && strstr(g_vfx_move_note, "while the game runs"));
    /* 2. the start sweep */
    vfx_move_start(0, "test");
    CHECK(same(V "/ps5-fg-lens/windylens.wld", "lens pack") && !has(D "/ps5-fg-lens"));
    CHECK(has(V "/ps5-fg-upscaler-fsr4") && !has(D "/ps5-fg-upscaler-fsr4"));
    CHECK(same(V "/ps5-fg-tr-slots.txt", "slots"));
    CHECK(same(V "/ps5-fg/settings.txt", "settings"));
    CHECK(same(V "/ps5-lsfg/Lossless.dll", "dll"));
    CHECK(same(L "/ps5-worker.txt", "worker") && !has(D "/ps5-framegen-logs"));
    CHECK(same(L "/ps5-heap.txt", "stray heap") && same(L "/ps5-uimo-0-1.bin", "uimo"));
    CHECK(same(L "/ps5-fwprobe-20261130-034904.txt", "fw") && same(L "/ps5-lsfg-agc.txt", "agc"));
    CHECK(!has(V "/ps5-heap.txt"));
    CHECK(has(D "/ps5-fg-testpad") && !has(V "/ps5-fg-testpad"));
    CHECK(same(D "/ps5-other", "another homebrew") && same(D "/ohmod-x", "never touched"));
    CHECK(has(D "/pldmgr") && same(D "/onion-overlay-shot", "onion") && same(D "/logs/arsenal-x.log", "arsenal"));
    CHECK(has(D "/ps5-fg-link") && !has(V "/ps5-fg-link"));
    CHECK(has(D "/ps5-fg-auto.pid") && !has(V "/ps5-fg-auto.pid"));
    CHECK(has(V "/ps5-fg-armed.pid") && !has(D "/ps5-fg-armed.pid"));
    CHECK(strstr(g_vfx_move_note, "failed 0") != NULL);
    CHECK(has(L "/ps5-fg-datadir.txt"));
    printf("note: %s\n", g_vfx_move_note);
    /* 3. a second start: only what must stay is left (the live lock, the link: skipped again) */
    struct vfx_move_stats s;
    vfx_move_all(0, 0, &s);
    CHECK(s.moved == 0 && s.merged == 0 && s.aside == 0 && s.failed == 0);
    /* 4. conflicts: an old build wrote the old places again */
    mkdir(D "/ps5-fg-upscaler-fsr4", 0777);                /* empty on both sides: the duplicate goes */
    put(D "/ps5-fg-tr-slots.txt", "older slots");          /* content on both: viceFx wins, old aside */
    mkdir(D "/ps5-fg", 0777); put(D "/ps5-fg/settings.txt", "older settings"); put(D "/ps5-fg/codemem.txt", "cm");
    mkdir(D "/ps5-framegen-logs", 0777); put(D "/ps5-framegen-logs/ps5-worker.txt", "older worker");
    put(D "/ps5-framegen-logs/ps5-new.txt", "new log");
    vfx_move_all(0, 0, &s);
    CHECK(!has(D "/ps5-fg-upscaler-fsr4") && has(V "/ps5-fg-upscaler-fsr4") && s.removed == 1);
    CHECK(same(V "/ps5-fg-tr-slots.txt", "slots") && same(VFX_ASIDE_DIR "/ps5-fg-tr-slots.txt", "older slots"));
    CHECK(same(V "/ps5-fg/settings.txt", "settings") && same(VFX_ASIDE_DIR "/ps5-fg-settings.txt", "older settings"));
    CHECK(same(V "/ps5-fg/codemem.txt", "cm") && !has(D "/ps5-fg"));
    CHECK(same(L "/ps5-worker.txt", "worker") && same(L "/ps5-new.txt", "new log") && !has(D "/ps5-framegen-logs"));
    CHECK(same(VFX_ASIDE_DIR "/ps5-framegen-logs-ps5-worker.txt", "older worker"));
    CHECK(s.failed == 0);
    /* 5. the module's late sweep: switches only, a stray log stays for the next start */
    mkdir(D "/ps5-fg-trainer", 0777);
    put(D "/ps5-heap.txt", "later heap");
    vfx_move_all(0, 1, &s);
    CHECK(has(V "/ps5-fg-trainer") && !has(D "/ps5-fg-trainer"));
    CHECK(same(D "/ps5-heap.txt", "later heap"));
    CHECK(has(D "/ps5-fg-testpad"));
    (void)system("rm -rf " T);
    printf("vfx_move_test: %s (%d failed)\n", g_fail ? "FAIL" : "PASS", g_fail);
    return g_fail != 0;
}
