/* early_mark.h - fsync'd early marks of the one payload (THIET-KE-EARLYMARK-1219.md, a diagnostic for the all38b
 * second-load death: the console went off the network ~8 s after a load, before any klog or netlog line, and a panic
 * loses whatever was not synced).
 *
 * One append-only file, /data/viceFx/ps5-framegen-logs/ps5-fg-early.txt: a head line per run ("early: run ..."), then one
 * "> step +N ms" line written BEFORE each early step (the last line names the step that was running), "alive +N ms"
 * once a second for the first EM_ALIVE_S seconds (the time of death when no step is running), and "exit +N ms" on a
 * clean exit. Each line is open + write + fsync + close; the folder is fsync'd once after the file is made. Above
 * EM_ROTATE bytes the file moves to ps5-fg-early-prev.txt first, so many runs stay readable. Every failure is ignored:
 * nothing here may stop a launch. No stdio, no malloc, no klog.
 *
 * Host test: tests/run_early_mark_test.sh (EM_DIR / EM_PATH / EM_PREV point at a temporary folder). */
#ifndef EARLY_MARK_H
#define EARLY_MARK_H
#include <fcntl.h>
#include <pthread.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#ifndef EM_DIR
#define EM_DIR "/data/viceFx/ps5-framegen-logs"
#endif
#ifndef EM_PATH
#define EM_PATH EM_DIR "/ps5-fg-early.txt"
#endif
#ifndef EM_PREV
#define EM_PREV EM_DIR "/ps5-fg-early-prev.txt"
#endif
#define EM_ROTATE (64 << 10) /* bytes: past this the file becomes -prev at the next run's start */
#ifndef EM_ALIVE_S
#define EM_ALIVE_S 20 /* seconds of "alive" lines after the start */
#endif

static int64_t em_t0_ms = -1;

static int64_t em_mono_ms(void) {
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0)
        return 0;
    return (int64_t)ts.tv_sec * 1000 + ts.tv_nsec / 1000000;
}

/* one synced line; nothing reports a failure */
static void em_write(const char *line) {
    const int fd = open(EM_PATH, O_WRONLY | O_CREAT | O_APPEND, 0777);
    if (fd < 0)
        return;
    (void)!write(fd, line, strlen(line));
    (void)fsync(fd);
    close(fd);
}

static void em_linef(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
static void em_linef(const char *fmt, ...) {
    char line[192];
    va_list ap;
    va_start(ap, fmt);
    const int n = vsnprintf(line, sizeof(line) - 1, fmt, ap);
    va_end(ap);
    if (n < 0)
        return;
    size_t l = strlen(line);
    if (l == 0 || line[l - 1] != '\n') {
        line[l++] = '\n';
        line[l] = 0;
    }
    em_write(line);
}

static int64_t em_since(void) { return em_t0_ms < 0 ? 0 : em_mono_ms() - em_t0_ms; }

/* before each early step: the last line in the file names the one that was running */
static void em_mark(const char *step) { em_linef("> %s +%lld ms", step, (long long)em_since()); }
/* a mark with a number (a count, a return code) */
static void em_markn(const char *step, long long v) { em_linef("> %s %lld +%lld ms", step, v, (long long)em_since()); }

static void *em_alive(void *arg) {
    (void)arg;
    for (int s = 1; s <= EM_ALIVE_S; s++) {
        struct timespec ts = {1, 0};
        nanosleep(&ts, NULL);
        em_linef("alive +%lld ms", (long long)em_since());
    }
    return NULL;
}

static void em_exit(void) { em_linef("exit +%lld ms", (long long)em_since()); }

/* the first statement of main(): the folder, the rotation, the head line, the exit mark, the "alive" thread.
 * build: a short tag of this build (its compile time) */
static void em_begin(const char *build, int alive) {
    em_t0_ms = em_mono_ms();
#ifndef EM_PARENT
#define EM_PARENT "/data/viceFx"
#endif
    (void)mkdir(EM_PARENT, 0777); /* EM_DIR's parent (12-21: the logs live in /data/viceFx) */
    (void)mkdir(EM_DIR, 0777);
    struct stat st;
    const int had = stat(EM_PATH, &st) == 0;
    if (had && st.st_size > EM_ROTATE)
        (void)rename(EM_PATH, EM_PREV);
    em_linef("early: run pid %d, since boot %lld.%03lld s, realtime %lld, build %s", (int)getpid(),
             (long long)(em_t0_ms / 1000), (long long)(em_t0_ms % 1000), (long long)time(NULL), build);
    if (!had || st.st_size > EM_ROTATE) {
        /* the file is new: its name in the folder needs the folder synced too */
        const int dfd = open(EM_DIR, O_RDONLY);
        if (dfd >= 0) {
            (void)fsync(dfd);
            close(dfd);
        }
    }
    (void)atexit(em_exit);
    if (alive) {
        pthread_t th;
        if (pthread_create(&th, NULL, em_alive, NULL) == 0)
            pthread_detach(th);
    }
}
#endif
