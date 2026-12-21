/* vfx_move.inc - every ViceFX file in one folder, /data/viceFx (owner 12-18: "gom hết config của vicefx thành
 * data/viceFx/ps5-xxxxx"; 12-21: logs first, then "gom cả switch"). notes-2 DATADIR-DESIGN-1218 sections 2, 4, 5.
 *
 * The rule: new path = /data/viceFx/ + the old name. Nothing is renamed, no new subfolders; the logs and the packs keep
 * their own folders. Builds before this one used /data directly, so at each start the loader (ps5fg.c), the
 * auto-launcher (ps5fg_auto.c) and, every 2 s while the game runs, the module (loop_label_inline.inc: an old PC tool
 * that still makes a ps5-fg-<x> switch directly in /data) move what is ours into the new folder:
 *   ps5-fg, ps5-fg-*      the settings folder, every switch, value file, guard, lock and data folder (lens, film, ...)
 *   ps5-lsfg              the player's Lossless.dll (and the LSFG 3.3 cache)
 *   ps5-framegen-logs     the logs folder (whole, or merged into the new one)
 *   a few exact names     dev switches read straight from /data (VFX_EXACT)
 *   stray logs            log files old builds, the driver, fwprobe and uimocap wrote directly in /data: into the logs
 *                         folder, not the root (VFX_STRAY)
 * Never moved: ps5-fg-testpad (owner rule: left alone in /data), anything else in /data (ps5-* as a whole is not ours:
 * another homebrew could use the prefix), links, a lock whose process still runs.
 * When the new place is taken: both empty (an empty folder or a 0-byte file: the same switch, on) -> the old one is
 * removed; two folders -> merged one level; anything else -> the copy already in viceFx stays and the old one goes to
 * <logs>/datadir-old/<name>[.N]. Nothing with content is deleted. Each step is one rename, so a power cut leaves some
 * entries at the old place and the next start finishes; a second start finds nothing ("moved 0"). While the game runs
 * the start sweep moves nothing (a module from an older build may be using the old paths). */
#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#ifndef VFX_DIR /* host tests (tests/vfx_move_test.c) point these at a temporary folder */
#define VFX_DIR "/data/viceFx"
#define VFX_OLD_DIR "/data"
#endif
#define VFX_LOGS_DIR VFX_DIR "/ps5-framegen-logs"
#define VFX_ASIDE_DIR VFX_LOGS_DIR "/datadir-old"

struct vfx_move_stats
{
    int moved, merged, removed, aside, skipped, failed;
};

static int vfx_starts(const char *s, const char *p)
{
    return strncmp(s, p, strlen(p)) == 0;
}
static int vfx_ends(const char *s, const char *p)
{
    const size_t a = strlen(s), b = strlen(p);
    return a >= b && strcmp(s + a - b, p) == 0;
}

/* where an entry of /data goes: 0 not ours, 1 the viceFx root, 2 the logs folder, 3 it is the old logs folder */
static int vfx_move_class(const char *n)
{
    static const char *const VFX_EXACT[] = {"ps5-mv-calib",  "ps5-mv-capture", "ps5-ui-capture",
                                            "ps5-ui-motion", "ps5-fsr4-nots",  "ps5-pssroff-gpumem"};
    if (!strcmp(n, "ps5-fg-testpad"))
        return 0;
    if (!strcmp(n, "ps5-framegen-logs"))
        return 3;
    /* VFX_STRAY: logs written straight into /data by old builds, the driver, fwprobe, uimocap, the captures */
    if ((vfx_starts(n, "ps5-lsfg-") && vfx_ends(n, ".txt")) || !strcmp(n, "ps5-heap.txt") ||
        (vfx_starts(n, "ps5-isa") && vfx_ends(n, ".txt")) || !strcmp(n, "ps5-devmem.txt") || vfx_starts(n, "ps5-fwprobe") ||
        vfx_starts(n, "ps5-cap-") || vfx_starts(n, "ps5-cal-") || vfx_starts(n, "ps5-uimo-") || vfx_starts(n, "ps5-hang.") ||
        !strcmp(n, "ps5-worker.txt") || (vfx_starts(n, "ps5-fg-loader") && vfx_ends(n, ".txt")) ||
        (vfx_starts(n, "ps5-fg-early") && vfx_ends(n, ".txt")) || !strcmp(n, "ps5-fg-auto.txt"))
        return 2;
    if (!strcmp(n, "ps5-fg") || vfx_starts(n, "ps5-fg-") || !strcmp(n, "ps5-lsfg"))
        return 1;
    for (size_t i = 0; i < sizeof(VFX_EXACT) / sizeof(VFX_EXACT[0]); i++)
        if (!strcmp(n, VFX_EXACT[i]))
            return 1;
    return 0;
}

/* a lock file whose process still runs (the auto-launcher's, an armed payload's): left where it is this time */
static int vfx_live_lock(const char *path, const char *n)
{
    if (strcmp(n, "ps5-fg-auto.pid") != 0 && strcmp(n, "ps5-fg-armed.pid") != 0)
        return 0;
    FILE *f = fopen(path, "r");
    if (!f)
        return 0;
    long pid = 0;
    const int got = fscanf(f, "%ld", &pid);
    fclose(f);
    return got == 1 && pid > 1 && pid != (long)getpid() && kill((pid_t)pid, 0) == 0;
}

static int vfx_empty(const char *path, const struct stat *st)
{
    if (S_ISREG(st->st_mode))
        return st->st_size == 0;
    if (!S_ISDIR(st->st_mode))
        return 0;
    DIR *d = opendir(path);
    if (!d)
        return 0;
    int empty = 1;
    for (struct dirent *e; empty && (e = readdir(d)) != NULL;)
        if (strcmp(e->d_name, ".") && strcmp(e->d_name, ".."))
            empty = 0;
    closedir(d);
    return empty;
}

static int vfx_aside(const char *src, const char *name)
{
    char dst[512];
    (void)mkdir(VFX_LOGS_DIR, 0777);
    (void)mkdir(VFX_ASIDE_DIR, 0777);
    for (int k = 0; k < 100; k++)
    {
        struct stat st;
        if (k == 0)
            snprintf(dst, sizeof(dst), VFX_ASIDE_DIR "/%s", name);
        else
            snprintf(dst, sizeof(dst), VFX_ASIDE_DIR "/%s.%d", name, k);
        if (lstat(dst, &st) != 0)
            return rename(src, dst) == 0;
    }
    return 0;
}

/* one entry `src` (named `name`) to `dst`, by the rules above; `depth` 0 may merge one level, 1 may not */
static void vfx_move_one(const char *src, const char *dst, const char *name, int depth, struct vfx_move_stats *s)
{
    struct stat so, sd;
    if (lstat(src, &so) != 0)
        return;
    if (!S_ISREG(so.st_mode) && !S_ISDIR(so.st_mode))
    {
        s->skipped++; /* a link or anything else: not ours to touch */
        return;
    }
    if (lstat(dst, &sd) != 0)
    {
        if (rename(src, dst) == 0)
            s->moved++;
        else
            s->failed++;
        return;
    }
    if (vfx_empty(src, &so) && vfx_empty(dst, &sd) && S_ISDIR(so.st_mode) == S_ISDIR(sd.st_mode))
    {
        if ((S_ISDIR(so.st_mode) ? rmdir(src) : unlink(src)) == 0)
            s->removed++; /* the same switch, on at both places */
        else
            s->failed++;
        return;
    }
    if (depth == 0 && S_ISDIR(so.st_mode) && S_ISDIR(sd.st_mode))
    {
        DIR *d = opendir(src);
        if (!d)
        {
            s->failed++;
            return;
        }
        for (struct dirent *e; (e = readdir(d)) != NULL;)
        {
            if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, ".."))
                continue;
            char cs[512], cd[512], cn[512];
            snprintf(cs, sizeof(cs), "%s/%s", src, e->d_name);
            snprintf(cd, sizeof(cd), "%s/%s", dst, e->d_name);
            snprintf(cn, sizeof(cn), "%s-%s", name, e->d_name);
            vfx_move_one(cs, cd, cn, 1, s);
        }
        closedir(d);
        if (rmdir(src) == 0)
            s->merged++;
        return;
    }
    if (vfx_aside(src, name))
        s->aside++;
    else
        s->failed++;
}

/* The sweep. `game_running`: move nothing (the start sweeps). `switches_only`: the module's late sweep, which takes
 * only the top-level ps5-fg-* entries an old tool made while the game runs. Returns the entries handled. */
static int vfx_move_all(int game_running, int switches_only, struct vfx_move_stats *s)
{
    memset(s, 0, sizeof(*s));
    (void)mkdir(VFX_DIR, 0777);
    DIR *d = opendir(VFX_OLD_DIR);
    if (!d)
        return 0;
    int seen = 0;
    for (struct dirent *e; (e = readdir(d)) != NULL;)
    {
        const char *n = e->d_name;
        const int c = vfx_move_class(n);
        if (c == 0 || (switches_only && (c != 1 || !vfx_starts(n, "ps5-fg-"))))
            continue;
        seen++;
        char src[512], dst[512];
        snprintf(src, sizeof(src), VFX_OLD_DIR "/%s", n);
        if (game_running || vfx_live_lock(src, n))
        {
            s->skipped++;
            continue;
        }
        if (c == 2)
        {
            (void)mkdir(VFX_LOGS_DIR, 0777);
            snprintf(dst, sizeof(dst), VFX_LOGS_DIR "/%s", n);
        }
        else
            snprintf(dst, sizeof(dst), VFX_DIR "/%s", n);
        vfx_move_one(src, dst, n, 0, s);
    }
    closedir(d);
    return seen;
}

#ifndef VFX_MOVE_LATE_ONLY /* the module (loop_label_inline.inc) has only the late sweep */
static char g_vfx_move_note[384]; /* the summary, for the loader log once it is open */

/* The start sweep (loader, auto-launcher): the summary in g_vfx_move_note, and one line in <logs>/ps5-fg-datadir.txt. */
static void vfx_move_start(int game_running, const char *who)
{
    struct vfx_move_stats s;
    g_vfx_move_note[0] = 0;
    if (vfx_move_all(game_running, 0, &s) == 0)
        return;
    if (game_running)
        snprintf(g_vfx_move_note, sizeof(g_vfx_move_note),
                 "datadir: %d old ViceFX entries left in /data while the game runs; the next start moves them into "
                 VFX_DIR, s.skipped);
    else
        snprintf(g_vfx_move_note, sizeof(g_vfx_move_note),
                 "datadir: old ViceFX files moved from /data into " VFX_DIR ": moved %d, merged %d, duplicates removed %d, "
                 "kept aside in datadir-old/ %d, skipped %d, failed %d%s",
                 s.moved, s.merged, s.removed, s.aside, s.skipped, s.failed,
                 s.failed ? " (the next start tries again)" : "");
    (void)mkdir(VFX_LOGS_DIR, 0777);
    FILE *f = fopen(VFX_LOGS_DIR "/ps5-fg-datadir.txt", "a");
    if (f)
    {
        fprintf(f, "%s: %s\n", who, g_vfx_move_note);
        fclose(f);
    }
}
#endif
