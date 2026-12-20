/* Host test of native/one/early_mark.h (earlymark-1219): the head line, marks in order with non-decreasing times,
 * many runs kept in one file, the rotation to -prev past EM_ROTATE, the exit mark (a child process), and an unwritable
 * folder (no crash, no file). argv[1]: an empty temporary folder. */
#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>
static char g_dir[512], g_path[600], g_prev[600];
#define EM_DIR g_dir
#define EM_PATH g_path
#define EM_PREV g_prev
#define EM_ALIVE_S 2
#include "../early_mark.h"

static int fails;
#define CHECK(c, ...) do { if (!(c)) { printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); fails++; } } while (0)

static int read_lines(const char *p, char lines[][200], int max) {
    FILE *f = fopen(p, "r");
    if (!f)
        return -1;
    int n = 0;
    while (n < max && fgets(lines[n], 200, f))
        n++;
    fclose(f);
    return n;
}
static void set_dir(const char *base, const char *sub) {
    snprintf(g_dir, sizeof(g_dir), "%s/%s", base, sub);
    snprintf(g_path, sizeof(g_path), "%s/ps5-fg-early.txt", g_dir);
    snprintf(g_prev, sizeof(g_prev), "%s/ps5-fg-early-prev.txt", g_dir);
}

int main(int argc, char **argv) {
    if (argc != 2)
        return 2;
    static char L[4096][200];
    /* 1: one run in a child (the exit mark comes from atexit) */
    set_dir(argv[1], "a");
    pid_t c = fork();
    if (c == 0) {
        em_begin("test-build", 0);
        em_mark("step one");
        em_markn("killed", 3);
        em_mark("step two");
        exit(0);
    }
    int st = 0;
    waitpid(c, &st, 0);
    int n = read_lines(g_path, L, 4096);
    CHECK(n == 5, "run 1: %d lines, want 5", n);
    if (n == 5) {
        CHECK(!strncmp(L[0], "early: run pid ", 15) && strstr(L[0], "since boot ") && strstr(L[0], "build test-build\n"),
              "head: %s", L[0]);
        CHECK(!strncmp(L[1], "> step one +", 12) && strstr(L[1], " ms\n"), "mark 1: %s", L[1]);
        CHECK(!strncmp(L[2], "> killed 3 +", 12), "markn: %s", L[2]);
        CHECK(!strncmp(L[3], "> step two +", 12), "mark 2: %s", L[3]);
        CHECK(!strncmp(L[4], "exit +", 6), "exit: %s", L[4]);
        long long a = -1, b = -1;
        CHECK(sscanf(L[1], "> step one +%lld", &a) == 1 && sscanf(L[3], "> step two +%lld", &b) == 1 && 0 <= a && a <= b,
              "times %lld %lld", a, b);
    }
    /* 2: a second run appends (the dead run's marks stay), no -prev yet */
    c = fork();
    if (c == 0) {
        em_begin("test-build", 0);
        em_mark("again");
        _exit(0); /* a death: no exit mark */
    }
    waitpid(c, &st, 0);
    n = read_lines(g_path, L, 4096);
    CHECK(n == 7, "run 2: %d lines, want 7", n);
    if (n == 7) {
        CHECK(!strncmp(L[5], "early: run pid ", 15), "run 2 head: %s", L[5]);
        CHECK(!strncmp(L[6], "> again +", 9), "run 2 mark: %s", L[6]);
    }
    struct stat sb;
    CHECK(stat(g_prev, &sb) != 0, "no -prev below the size");
    /* 3: past EM_ROTATE the next run starts a new file, the old one is -prev */
    {
        FILE *f = fopen(g_path, "a");
        for (int i = 0; i < 1000; i++)
            fprintf(f, "filler line %04d .........................................................................\n", i);
        fclose(f);
    }
    c = fork();
    if (c == 0) {
        em_begin("test-build", 0);
        _exit(0);
    }
    waitpid(c, &st, 0);
    n = read_lines(g_path, L, 4096);
    CHECK(n == 1 && !strncmp(L[0], "early: run pid ", 15), "after rotation: %d lines", n);
    CHECK(stat(g_prev, &sb) == 0 && sb.st_size > EM_ROTATE, "-prev holds the old file");
    /* 4: the alive thread writes EM_ALIVE_S lines */
    set_dir(argv[1], "b");
    c = fork();
    if (c == 0) {
        em_begin("test-build", 1);
        sleep(EM_ALIVE_S + 1);
        _exit(0);
    }
    waitpid(c, &st, 0);
    n = read_lines(g_path, L, 4096);
    int alive = 0;
    for (int i = 0; i < n; i++)
        alive += !strncmp(L[i], "alive +", 7);
    CHECK(alive == EM_ALIVE_S, "alive lines %d, want %d", alive, EM_ALIVE_S);
    /* 5: a folder that cannot be made: no crash, no file */
    snprintf(g_dir, sizeof(g_dir), "%s/a/ps5-fg-early.txt/sub", argv[1]); /* a file in the way */
    snprintf(g_path, sizeof(g_path), "%s/x.txt", g_dir);
    snprintf(g_prev, sizeof(g_prev), "%s/y.txt", g_dir);
    c = fork();
    if (c == 0) {
        em_begin("test-build", 0);
        em_mark("nowhere");
        exit(0);
    }
    waitpid(c, &st, 0);
    CHECK(WIFEXITED(st) && WEXITSTATUS(st) == 0, "unwritable folder: the run still exits 0");
    CHECK(stat(g_path, &sb) != 0, "unwritable folder: no file");
    printf("early_mark: %d failed\n", fails);
    return fails ? 1 : 0;
}
