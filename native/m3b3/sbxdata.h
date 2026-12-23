/* sbxdata.h - GitHub issue 30: "the game process cannot reach /data on this console".
 *
 * The module's image, its settings and its logs are files in /data/viceFx which the GAME opens. On most consoles the
 * game sees /data (another payload took it out of its sandbox, or put /data into it). Where nothing did, the game's
 * open fails (m3b3c.c: "status 3: open-failed") and frame generation never starts, although the file is there for the
 * payload and for a file manager.
 *
 * sbx_open: before the game is asked to read the image, look whether its sandbox (/mnt/sandbox/<title>_NNN, its root
 * directory) shows /data/viceFx; only when it does not, a nullfs mount puts that ONE folder there. Never all of /data:
 * the game gets nothing it does not need, and whatever a sandbox's end does to what is inside it can only meet our own
 * folder. A console where the game already sees /data is left alone, and so is one where the answer is not clear.
 * sbx_release: takes the mount away (the payload stays until the game closes). sbx_sweep: a mount an earlier payload
 * left behind (it was ended), only with the game closed. A directory is removed only with rmdir (empty ones) and only
 * right after our own unmount of it succeeded - nothing here deletes a file.
 *
 * /data/viceFx/ps5-fg-test-sbxdata: mounts also where the game sees /data already, to try mount and unmount on such a
 * console (in the sandbox's folder /vfxtest when the sandbox shows /data/viceFx itself: never over it).
 *
 * Host-tested (tests/sbxdata_test.c): the includer gives the four system calls the test replaces (SBX_CUSTOM_SYS). */
#pragma once
#include <sys/stat.h>
#include <sys/types.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#ifndef SBX_ROOT
#define SBX_ROOT "/mnt/sandbox"
#endif
#ifndef SBX_HOST /* what stands before /data/viceFx on the payload's side ("" on the console) */
#define SBX_HOST ""
#endif
#define SBX_DATA "/data"
#define SBX_FOLDER "/data/viceFx"
#define SBX_TEST_SWITCH SBX_HOST SBX_FOLDER "/ps5-fg-test-sbxdata"
#define SBX_TEST_PLACE "/vfxtest"
#define SBX_PATH_MAX 256
#define SBX_DIR_MAX 128 /* a sandbox folder's own path: half, so a path in it always fits */
#define SBX_MODES_MAX 4000 /* files and folders sbx_modes looks at, at most */

#ifndef SBX_CUSTOM_SYS
#include <sys/mount.h>
#include <sys/uio.h>
#include <ps5/kernel.h>
static int sbx_sys_mount(const char *from, const char *on) {
    static char fstype_k[] = "fstype", fstype_v[] = "nullfs", fspath_k[] = "fspath", target_k[] = "target",
                errmsg_k[] = "errmsg";
    static char err[256];
    err[0] = 0;
    struct iovec iov[8] = {
        {fstype_k, sizeof(fstype_k)}, {fstype_v, sizeof(fstype_v)},
        {fspath_k, sizeof(fspath_k)}, {(void *)(uintptr_t)on, strlen(on) + 1},
        {target_k, sizeof(target_k)}, {(void *)(uintptr_t)from, strlen(from) + 1},
        {errmsg_k, sizeof(errmsg_k)}, {err, sizeof(err)},
    };
    return nmount(iov, 8, 0) == 0 ? 0 : -1;
}
static int sbx_sys_unmount(const char *on, int force) { return unmount(on, force ? (int)MNT_FORCE : 0); }
/* the vnode an open directory of this process stands for (struct file: f_data, its first field, is the vnode of a
 * file or a directory), and the game's root directory with the system's own */
static uint64_t sbx_sys_fd_vnode(int fd) {
    uint64_t v = 0;
    const intptr_t f = kernel_get_proc_file(getpid(), fd);
    return f && kernel_copyout(f, &v, sizeof(v)) == 0 ? v : 0;
}
static void sbx_sys_roots(int pid, uint64_t *game, uint64_t *system) {
    *game = (uint64_t)kernel_get_proc_rootdir(pid);
    *system = (uint64_t)kernel_get_root_vnode();
}
#endif

enum sbx_result {
    SBX_UNKNOWN = 0, /* a reading is missing, or no sandbox folder (or several and none is surely the game's) */
    SBX_NOT_JAILED,  /* the game's root directory is the system's: it sees /data */
    SBX_SEES,        /* its sandbox shows the folder already */
    SBX_MOUNTED,     /* it did not: mounted now */
    SBX_FAILED       /* it did not, and the mount was refused */
};

struct sbx_state {
    char on[SBX_PATH_MAX];   /* where our mount is ("" = none) */
    char dir[SBX_DIR_MAX];   /* the sandbox folder it is in */
    char note[640];          /* one line for the log */
};

/* "<title>_NNN": a sandbox folder of the title */
static int sbx_is_slot(const char *name, const char *title) {
    const size_t n = strlen(title);
    if (strncmp(name, title, n) != 0 || name[n] != '_' || !name[n + 1])
        return 0;
    for (const char *p = name + n + 1; *p; p++)
        if (*p < '0' || *p > '9')
            return 0;
    return 1;
}

/* the title's sandbox folder whose directory is the game's root (vnode), else the only one there is. 1 = in out;
 * *n: how many folders, *sure: 1 = by the vnode */
static int sbx_find(const char *title, uint64_t game_root, char *out, size_t cap, int *n, int *sure) {
    *n = 0, *sure = 0;
    DIR *d = opendir(SBX_ROOT);
    if (!d)
        return 0;
    char only[SBX_DIR_MAX] = "";
    for (struct dirent *e; !*sure && (e = readdir(d)) != NULL;) {
        char p[SBX_DIR_MAX];
        if (!sbx_is_slot(e->d_name, title) || snprintf(p, sizeof(p), "%s/%s", SBX_ROOT, e->d_name) >= (int)sizeof(p))
            continue;
        const int fd = open(p, O_RDONLY | O_DIRECTORY);
        if (fd < 0)
            continue;
        (*n)++;
        *sure = game_root && sbx_sys_fd_vnode(fd) == game_root;
        close(fd);
        snprintf(only, sizeof(only), "%s", p);
    }
    closedir(d);
    if (!*sure && *n != 1)
        return 0;
    return snprintf(out, cap, "%s", only) < (int)cap;
}

/* the game does not run as root: the folders and files in /data/viceFx get the mode bits it needs to read and write
 * them (the payload made them as root). Two levels are what the mod uses; links are left alone */
static void sbx_modes(const char *path, int depth, int *left) {
    struct stat st;
    if (*left <= 0 || lstat(path, &st) != 0)
        return;
    (*left)--;
    if (S_ISREG(st.st_mode)) {
        if ((st.st_mode & 0666) != 0666)
            (void)chmod(path, (st.st_mode & 07777) | 0666);
        return;
    }
    if (!S_ISDIR(st.st_mode))
        return;
    if ((st.st_mode & 0777) != 0777)
        (void)chmod(path, (st.st_mode & 07777) | 0777);
    DIR *const d = depth > 0 ? opendir(path) : NULL;
    if (!d)
        return;
    for (struct dirent *e; *left > 0 && (e = readdir(d)) != NULL;) {
        char p[SBX_PATH_MAX];
        if (strcmp(e->d_name, ".") != 0 && strcmp(e->d_name, "..") != 0 &&
            snprintf(p, sizeof(p), "%s/%s", path, e->d_name) < (int)sizeof(p))
            sbx_modes(p, depth - 1, left);
    }
    closedir(d);
}

/* file: a file in /data/viceFx which the payload has just written, bytes long - what the game is about to open */
static int sbx_open(struct sbx_state *s, int pid, const char *title, const char *file, uint64_t bytes, int game_is_root) {
    uint64_t game = 0, sys = 0;
    struct stat st;
    char dir[SBX_DIR_MAX] = "", p[SBX_PATH_MAX];
    int n = 0, sure = 0;
    memset(s, 0, sizeof(*s));
    const int test = stat(SBX_TEST_SWITCH, &st) == 0;
    const char *const forced = test ? " (ps5-fg-test-sbxdata: mounting anyway)" : "";
    sbx_sys_roots(pid, &game, &sys);
    if (!test && (!game || !sys)) {
        snprintf(s->note, sizeof(s->note), "game sandbox: not looked at (its root directory could not be read)");
        return SBX_UNKNOWN;
    }
    if (!test && game == sys) {
        snprintf(s->note, sizeof(s->note), "game sandbox: the game's root directory is the system's - it sees /data");
        return SBX_NOT_JAILED;
    }
    if (!sbx_find(title, game, dir, sizeof(dir), &n, &sure)) {
        snprintf(s->note, sizeof(s->note), "game sandbox: %d folder(s) for %s in %s, none surely the game's - left alone", n,
                 title, SBX_ROOT);
        return SBX_UNKNOWN;
    }
    if (snprintf(p, sizeof(p), "%s%s", dir, file) >= (int)sizeof(p))
        return SBX_UNKNOWN;
    const int sees = stat(p, &st) == 0 && S_ISREG(st.st_mode) && (uint64_t)st.st_size == bytes;
    if (sees && !test) {
        snprintf(s->note, sizeof(s->note), "game sandbox: %s shows " SBX_FOLDER " already", dir);
        return SBX_SEES;
    }
    if (!sees) {
        (void)snprintf(p, sizeof(p), "%s" SBX_DATA, dir);
        (void)mkdir(p, 0777);
    }
    (void)snprintf(p, sizeof(p), "%s%s", dir, sees ? SBX_TEST_PLACE : SBX_FOLDER);
    if (mkdir(p, 0777) != 0 && errno != EEXIST) {
        snprintf(s->note, sizeof(s->note), "game sandbox: %s does not show " SBX_FOLDER "%s, and its folder could not be made "
                 "(errno %d)", dir, forced, errno);
        return SBX_FAILED;
    }
    if (sbx_sys_mount(SBX_HOST SBX_FOLDER, p) != 0) {
        const int e = errno;
        (void)rmdir(p); /* empty ones only */
        (void)snprintf(p, sizeof(p), "%s" SBX_DATA, dir);
        (void)rmdir(p);
        snprintf(s->note, sizeof(s->note), "game sandbox: %s does not show " SBX_FOLDER "%s, and the mount was refused (errno %d)",
                 dir, forced, e);
        return SBX_FAILED;
    }
    snprintf(s->on, sizeof(s->on), "%s", p);
    snprintf(s->dir, sizeof(s->dir), "%s", dir);
    int left = SBX_MODES_MAX;
    if (!game_is_root) {
        (void)umask(0); /* what this payload writes from now on, too */
        sbx_modes(SBX_HOST SBX_FOLDER, 2, &left);
    }
    (void)snprintf(p, sizeof(p), "%s%s", dir, file);
    const int now = stat(p, &st) == 0 && (uint64_t)st.st_size == bytes;
    snprintf(s->note, sizeof(s->note),
             "game sandbox: %s (%s) %s " SBX_FOLDER "%s: mounted at %s now, the image is %s; taken away when the game "
             "closes%s",
             dir, sure ? "the game's root" : "the only one", sees ? "shows" : "did not show", forced,
             s->on + strlen(dir), now ? "in sight" : "STILL NOT in sight",
             game_is_root ? "" : " (the game is not root: file modes opened)");
    return SBX_MOUNTED;
}

/* our mount off, then its two folders if they are empty. 1 = gone (also when the system took it away already) */
static int sbx_unmount_at(const char *dir, const char *on, int force) {
    char p[SBX_PATH_MAX];
    if (sbx_sys_unmount(on, force) != 0)
        return errno == EINVAL || errno == ENOENT;
    (void)rmdir(on);
    if (snprintf(p, sizeof(p), "%s" SBX_DATA, dir) < (int)sizeof(p))
        (void)rmdir(p);
    return 1;
}
/* tries: with wait_ms(200) between them; the last one by force */
static int sbx_release(struct sbx_state *s, int tries, void (*wait_ms)(long)) {
    if (!s->on[0])
        return 1;
    int ok = 0, err = 0;
    for (int i = 0; i < tries && !ok; i++) {
        if (i)
            wait_ms(200);
        ok = sbx_unmount_at(s->dir, s->on, i == tries - 1);
        err = errno;
    }
    if (ok)
        snprintf(s->note, sizeof(s->note), "game sandbox: " SBX_FOLDER " taken away from %s again", s->dir);
    else
        snprintf(s->note, sizeof(s->note), "game sandbox: the mount in %s could not be taken away (errno %d)", s->dir, err);
    if (ok)
        s->on[0] = 0;
    return ok;
}
/* mounts an ended payload left; the caller made sure the game is closed. Returns how many went */
static int sbx_sweep(const char *title) {
    DIR *d = opendir(SBX_ROOT);
    int n = 0;
    if (!d)
        return 0;
    for (struct dirent *e; (e = readdir(d)) != NULL;) {
        char dir[SBX_DIR_MAX], on[SBX_PATH_MAX];
        if (!sbx_is_slot(e->d_name, title) || snprintf(dir, sizeof(dir), "%s/%s", SBX_ROOT, e->d_name) >= (int)sizeof(dir) ||
            snprintf(on, sizeof(on), "%s" SBX_FOLDER, dir) >= (int)sizeof(on))
            continue;
        if (sbx_sys_unmount(on, 0) != 0) /* EINVAL: a plain folder - left as it is */
            continue;
        n++;
        (void)rmdir(on);
        if (snprintf(on, sizeof(on), "%s" SBX_DATA, dir) < (int)sizeof(on))
            (void)rmdir(on);
    }
    closedir(d);
    return n;
}
