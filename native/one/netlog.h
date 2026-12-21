/* netlog.h - the network log (12-18). When the whole console hangs (all36 G8: off the network about 1.5 min into
 * play; after the power-cycle the /data logs held only what had reached the disk, the rest stale blocks), the last log
 * lines must already be on another machine.
 *
 * The loader payload (ps5fg.c) tails the log files in /data/viceFx/ps5-framegen-logs and streams their new bytes over TCP to a
 * collector that connects to it (native/tools/netlog_collect.py). A write() by the game is in the page cache at once,
 * so another process reads it whether or not it ever reaches the disk. So the module is not changed (its region stays
 * as it is), the game holds no buffer for it and no game thread waits on it: the reads and sends run on this payload's
 * own two threads, from memory it allocates at start.
 *
 * On only with NL_SWITCH. Its text, when not empty, is the one collector address let in ("192.168.1.x"). With no
 * collector connected the thread only looks for one (a non-blocking accept): no file is read and nothing is sent.
 *
 * The stream is one record after another: "NL1 <tag> <gen> <off> <len>\n", then <len> bytes.
 *   tag  a log file's name without ".txt" (then the bytes are the file's, from offset off), or hello / hb / bye
 *   gen  the file's generation: 0 at the start, +1 each time it is truncated, replaced or rewritten
 * A new connection gets every file again from its session start (the files are the backlog). The collector keeps
 * the bytes it has per (session, tag, gen) and drops the overlap.
 * The payload's own notes (a file truncated, a connection, the tclight write window) are lines in NL_NOTES, which is
 * tailed like the others; hb (1 a second, from its own thread) says the payload is alive and when its file thread last
 * finished a pass, so "console dead" and "the file thread stuck" read differently.
 *
 * Pure POSIX (files, sockets, pthreads): the host test (tests/netlog_test.c) runs it on temp files over loopback. */
#pragma once
#include <errno.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <pthread.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#define NL_SWITCH "/data/viceFx/ps5-fg-netlog" /* on; its text: the collector address let in (empty: any) */
#define NL_PORT 9970                    /* free of 744 (ps5debug), 2121, 6969, 8084, 9021 */
#define NL_MAXF 24
#define NL_CHUNK (64u * 1024u)     /* the most of one file per pass */
#define NL_BEHIND_MAX (8u << 20)   /* further behind: skip to the last NL_CHUNK, counted and noted */
#define NL_TAILB 32u               /* the bytes before the offset, checked again when the file grows */
#define NL_WHOLE_MAX 4096u         /* NL_F_WHOLE files: rewritten in place (a step marker) */
#define NL_POLL_MS 25              /* a pass while a collector is connected */
#define NL_IDLE_MS 200             /* the wait for one otherwise */
#define NL_HB_MS 1000
#define NL_SNDTIMEO_S 2            /* a send that waits longer drops the collector (the files keep the bytes) */

enum
{
    NL_F_FRESH = 1, /* this session's from byte 0 (the loader's own log, rotated just before) */
    NL_F_WHOLE = 2, /* small and rewritten in place: sent whole when its bytes change */
};

struct nl_file
{
    char path[160];
    char tag[40];
    int flags;
    int seen;             /* there at the last pass */
    int ino_known;
    unsigned gen;
    uint64_t base;        /* this gen's first byte for a new connection: the session start's size, or 0 */
    uint64_t off;         /* the next byte to send */
    uint64_t dev, ino;
    uint8_t tail[NL_TAILB]; /* the bytes just before off */
    unsigned tail_n;
    uint8_t btail[NL_TAILB]; /* the bytes just before base */
    unsigned btail_n;
    uint64_t skipped;     /* bytes never sent: more than NL_BEHIND_MAX behind */
};

struct nl_win /* the tclight write window: its guard is there from right before a write to 5 s after the last one */
{
    char path[160];
    int state; /* -1 not looked at yet, 0 absent, 1 present */
    int stale; /* present at the start: left by an earlier launch */
    unsigned n;
    uint64_t t_open;
};

struct nl
{
    int on;
    int lfd, cfd;
    pthread_mutex_t mu; /* cfd and the sends */
    uint32_t allow;     /* the collector address let in (host order), 0 = any */
    int port;
    struct nl_file f[NL_MAXF];
    int nf;
    struct nl_win win;
    char notes[160];
    char session[48];
    uint64_t t0;
    uint8_t *buf; /* NL_TAILB + NL_CHUNK, allocated at start */
    int mode;     /* 0 run; 1 end once the game is gone; 2 end now */
    int done;
    int (*game_alive)(void); /* set once the game is known; returns 0 when it is gone */
    int game_gone;
    uint64_t polls, last_pass, sendfail, conns, refused, skipped;
    pthread_t th, hb;
    int th_on, hb_on;
};

static uint64_t nl_ms(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (uint64_t)t.tv_sec * 1000u + (uint64_t)t.tv_nsec / 1000000u;
}
static void nl_sleep_ms(unsigned ms)
{
    struct timespec t = {(time_t)(ms / 1000u), (long)(ms % 1000u) * 1000000L};
    nanosleep(&t, NULL);
}
/* a line into the notes file, "+s.mmm " first */
static void nl_note(struct nl *n, const char *fmt, ...) __attribute__((format(printf, 2, 3)));
static void nl_note(struct nl *n, const char *fmt, ...)
{
    char line[400];
    const uint64_t t = nl_ms() - n->t0;
    int k = snprintf(line, sizeof(line), "+%llu.%03llu s ", (unsigned long long)(t / 1000u),
                     (unsigned long long)(t % 1000u));
    const size_t room = sizeof(line) - (size_t)k - 1u; /* one kept for the line end */
    va_list ap;
    va_start(ap, fmt);
    int m = vsnprintf(line + k, room, fmt, ap);
    va_end(ap);
    if (m < 0)
        m = 0;
    if ((size_t)m >= room)
        m = (int)room - 1;
    k += m;
    line[k++] = '\n';
    const int fd = open(n->notes, O_WRONLY | O_CREAT | O_APPEND, 0666);
    if (fd >= 0)
    {
        (void)!write(fd, line, (size_t)k);
        close(fd);
    }
}
/* "a.b.c.d" (spaces and a line end around it) -> host order; 0 for none or not an address */
static uint32_t nl_parse_ip(const char *s)
{
    unsigned a, b, c, d;
    char extra;
    while (*s == ' ' || *s == '\t' || *s == '\r' || *s == '\n')
        s++;
    const int k = sscanf(s, "%u.%u.%u.%u%c", &a, &b, &c, &d, &extra);
    if (k < 4 || (k == 5 && extra != ' ' && extra != '\t' && extra != '\r' && extra != '\n') || a > 255 || b > 255 ||
        c > 255 || d > 255)
        return 0;
    return (a << 24) | (b << 16) | (c << 8) | d;
}
static void nl_ip_text(uint32_t ip, char *out, size_t cap)
{
    snprintf(out, cap, "%u.%u.%u.%u", ip >> 24, (ip >> 16) & 255u, (ip >> 8) & 255u, ip & 255u);
}
/* the last bytes of a file before at (up to NL_TAILB) */
static unsigned nl_read_tail(const char *path, uint64_t at, uint8_t *out)
{
    const unsigned want = at < NL_TAILB ? (unsigned)at : NL_TAILB;
    if (want == 0)
        return 0;
    const int fd = open(path, O_RDONLY);
    if (fd < 0)
        return 0;
    ssize_t r = -1;
    if (lseek(fd, (off_t)(at - want), SEEK_SET) >= 0)
        r = read(fd, out, want);
    close(fd);
    return r == (ssize_t)want ? want : 0;
}

/* --- sends: under mu; a failure drops the collector --- */
static int nl_send_all(int fd, const void *p, size_t len)
{
    const uint8_t *b = (const uint8_t *)p;
    while (len > 0)
    {
        const ssize_t r = send(fd, b, len, 0);
        if (r < 0 && errno == EINTR)
            continue;
        if (r <= 0)
            return -1;
        b += r;
        len -= (size_t)r;
    }
    return 0;
}
static void nl_drop_locked(struct nl *n, const char *why)
{
    if (n->cfd < 0)
        return;
    const int e = errno;
    close(n->cfd);
    n->cfd = -1;
    __atomic_add_fetch(&n->sendfail, 1, __ATOMIC_RELAXED);
    nl_note(n, "netlog: the collector dropped (%s, errno %d) - the files keep the bytes for the next one", why, e);
}
static int nl_send(struct nl *n, const char *tag, unsigned gen, uint64_t off, const void *data, size_t len)
{
    char h[96];
    const int hl = snprintf(h, sizeof(h), "NL1 %s %u %llu %zu\n", tag, gen, (unsigned long long)off, len);
    pthread_mutex_lock(&n->mu);
    int rc = -1;
    if (n->cfd >= 0)
    {
        rc = nl_send_all(n->cfd, h, (size_t)hl) == 0 && (len == 0 || nl_send_all(n->cfd, data, len) == 0) ? 0 : -1;
        if (rc != 0)
            nl_drop_locked(n, tag);
    }
    pthread_mutex_unlock(&n->mu);
    return rc;
}
static int nl_connected(struct nl *n)
{
    pthread_mutex_lock(&n->mu);
    const int c = n->cfd >= 0;
    pthread_mutex_unlock(&n->mu);
    return c;
}

/* --- the files --- */
static void nl_restart(struct nl *n, struct nl_file *f, const char *why)
{
    f->gen++;
    f->base = f->off = 0;
    f->tail_n = f->btail_n = 0;
    nl_note(n, "%s: %s - from byte 0 again (gen %u)", f->tag, why, f->gen);
}
/* one file, one pass: what is new since off goes to the collector. -1 = the collector dropped. */
static int nl_pass_file(struct nl *n, struct nl_file *f)
{
    struct stat st;
    if (stat(f->path, &st) != 0)
    {
        if (f->seen)
            nl_note(n, "%s: gone", f->tag);
        f->seen = 0;
        return 0;
    }
    const uint64_t size = (uint64_t)st.st_size;
    if (f->ino_known && ((uint64_t)st.st_ino != f->ino || (uint64_t)st.st_dev != f->dev))
        nl_restart(n, f, f->seen ? "replaced by another file" : "made again");
    f->seen = 1;
    f->ino_known = 1;
    f->ino = (uint64_t)st.st_ino;
    f->dev = (uint64_t)st.st_dev;
    if (f->flags & NL_F_WHOLE)
    {
        /* a step marker: its bytes, when they differ from the last ones sent */
        const int fd = open(f->path, O_RDONLY);
        if (fd < 0)
            return 0;
        const ssize_t r = read(fd, n->buf, NL_WHOLE_MAX);
        close(fd);
        if (r < 0)
            return 0;
        const unsigned k = (unsigned)r < NL_TAILB ? (unsigned)r : NL_TAILB;
        /* the same as the last sent: its size and its last bytes (or still empty) */
        if (r == 0 ? f->off == 0 : f->off == (uint64_t)r && f->tail_n == k && memcmp(f->tail, n->buf + r - k, k) == 0)
            return 0;
        f->gen++;
        f->off = (uint64_t)r;
        f->tail_n = k;
        memcpy(f->tail, n->buf + r - k, k);
        return nl_send(n, f->tag, f->gen, 0, n->buf, (size_t)r);
    }
    if (size < f->off)
        nl_restart(n, f, "truncated");
    if (size == f->off)
        return 0;
    uint64_t behind = size - f->off;
    if (behind > NL_BEHIND_MAX)
    {
        const uint64_t to = size - NL_CHUNK;
        f->skipped += to - f->off;
        __atomic_add_fetch(&n->skipped, to - f->off, __ATOMIC_RELAXED);
        nl_note(n, "%s: %llu bytes behind - skipped %llu bytes (bytes %llu..%llu not sent)", f->tag,
                (unsigned long long)behind, (unsigned long long)(to - f->off), (unsigned long long)f->off,
                (unsigned long long)to);
        f->off = to;
        f->tail_n = 0;
        behind = size - f->off;
    }
    /* the tail before off read again with the new bytes: different = the file was rewritten under the same size */
    const unsigned tn = f->tail_n;
    const size_t want = (size_t)tn + (size_t)(behind < NL_CHUNK ? behind : NL_CHUNK);
    const int fd = open(f->path, O_RDONLY);
    if (fd < 0)
        return 0;
    ssize_t r = -1;
    if (lseek(fd, (off_t)(f->off - tn), SEEK_SET) >= 0)
        r = read(fd, n->buf, want);
    close(fd);
    if (r < 0)
        return 0; /* the next pass tries again */
    if (r < (ssize_t)tn || (tn && memcmp(n->buf, f->tail, tn) != 0))
    {
        nl_restart(n, f, r < (ssize_t)tn ? "truncated" : "rewritten");
        return 0; /* the next pass sends it from 0 */
    }
    const size_t got = (size_t)r - tn;
    if (got == 0)
        return 0;
    const int rc = nl_send(n, f->tag, f->gen, f->off, n->buf + tn, got);
    f->off += got;
    const size_t all = (size_t)r;
    const unsigned k = all < NL_TAILB ? (unsigned)all : NL_TAILB;
    memcpy(f->tail, n->buf + all - k, k);
    f->tail_n = k;
    return rc;
}

/* --- the tclight window: its guard made / gone, with a number --- */
static void nl_win_pass(struct nl *n, struct nl_win *w)
{
    if (!w->path[0])
        return;
    struct stat st;
    const int p = stat(w->path, &st) == 0;
    const uint64_t now = nl_ms();
    if (w->state < 0)
    {
        w->state = p;
        w->stale = p;
        if (p)
            nl_note(n, "tclight window: the guard is there at the start (left by an earlier launch, not a window)");
        return;
    }
    if (p == w->state)
        return;
    w->state = p;
    if (p)
    {
        w->n++;
        w->stale = 0;
        w->t_open = now;
        nl_note(n, "tclight window %u OPEN: the guard made, the light writes start", w->n);
    }
    else if (w->stale)
    {
        w->stale = 0;
        nl_note(n, "tclight window: the guard left from before is gone");
    }
    else
        nl_note(n, "tclight window %u closed: the guard gone after %.3f s (it goes 5 s after the last write)", w->n,
                (double)(now - w->t_open) / 1000.0);
}

/* --- connections --- */
static void nl_accept(struct nl *n)
{
    struct sockaddr_in a;
    socklen_t al = sizeof(a);
    const int c = accept(n->lfd, (struct sockaddr *)&a, &al);
    if (c < 0)
        return;
    const uint32_t peer = ntohl(a.sin_addr.s_addr);
    char ps[20], as[20];
    nl_ip_text(peer, ps, sizeof(ps));
    if (n->allow && peer != n->allow)
    {
        close(c);
        nl_ip_text(n->allow, as, sizeof(as));
        if (__atomic_add_fetch(&n->refused, 1, __ATOMIC_RELAXED) <= 5)
            nl_note(n, "netlog: refused a connection from %s (only %s is let in)", ps, as);
        return;
    }
    const int fl = fcntl(c, F_GETFL, 0);
    if (fl >= 0)
        (void)fcntl(c, F_SETFL, fl & ~O_NONBLOCK); /* BSD: the listener's O_NONBLOCK is inherited */
    const int one = 1;
    (void)setsockopt(c, IPPROTO_TCP, TCP_NODELAY, &one, sizeof(one)); /* the last small records leave at once */
#ifdef SO_NOSIGPIPE
    (void)setsockopt(c, SOL_SOCKET, SO_NOSIGPIPE, &one, sizeof(one));
#endif
    struct timeval tv = {NL_SNDTIMEO_S, 0};
    (void)setsockopt(c, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));
    pthread_mutex_lock(&n->mu);
    const int had = n->cfd >= 0;
    if (had)
        close(n->cfd);
    n->cfd = c;
    pthread_mutex_unlock(&n->mu);
    const uint64_t k = __atomic_add_fetch(&n->conns, 1, __ATOMIC_RELAXED);
    nl_note(n, "netlog: collector %llu connected from %s%s - every file again from this session's start",
            (unsigned long long)k, ps, had ? " (the one before dropped)" : "");
    for (int i = 0; i < n->nf; i++)
    {
        struct nl_file *f = &n->f[i];
        f->off = f->base;
        f->tail_n = f->btail_n;
        memcpy(f->tail, f->btail, f->btail_n);
        if (f->flags & NL_F_WHOLE)
            f->off = f->tail_n = 0;
    }
    char hello[1600];
    int o = snprintf(hello, sizeof(hello), "session %s port %d files", n->session, n->port);
    for (int i = 0; i < n->nf && o > 0 && o < (int)sizeof(hello) - 48; i++)
        o += snprintf(hello + o, sizeof(hello) - (size_t)o, " %s", n->f[i].tag);
    if (o > 0 && o < (int)sizeof(hello) - 1)
        hello[o++] = '\n';
    (void)nl_send(n, "hello", 0, 0, hello, (size_t)o);
}

static int nl_pass(struct nl *n)
{
    int rc = 0;
    for (int i = 0; i < n->nf && rc == 0; i++)
        rc = nl_pass_file(n, &n->f[i]);
    __atomic_add_fetch(&n->polls, 1, __ATOMIC_RELAXED);
    __atomic_store_n(&n->last_pass, nl_ms(), __ATOMIC_RELAXED);
    return rc;
}

static void *nl_hb_thread(void *arg)
{
    struct nl *n = (struct nl *)arg;
    while (!__atomic_load_n(&n->done, __ATOMIC_ACQUIRE))
    {
        const uint64_t now = nl_ms();
        const uint64_t lp = __atomic_load_n(&n->last_pass, __ATOMIC_RELAXED);
        char m[240];
        const int k = snprintf(m, sizeof(m),
                               "t %llu ms | file pass %llu ms ago (%llu passes) | game %s | skipped %llu B | "
                               "drops %llu | connections %llu\n",
                               (unsigned long long)(now - n->t0), (unsigned long long)(lp ? now - lp : 0),
                               (unsigned long long)__atomic_load_n(&n->polls, __ATOMIC_RELAXED),
                               !__atomic_load_n(&n->game_alive, __ATOMIC_ACQUIRE) ? "not yet" : __atomic_load_n(&n->game_gone, __ATOMIC_RELAXED) ? "gone" : "alive",
                               (unsigned long long)__atomic_load_n(&n->skipped, __ATOMIC_RELAXED),
                               (unsigned long long)__atomic_load_n(&n->sendfail, __ATOMIC_RELAXED),
                               (unsigned long long)__atomic_load_n(&n->conns, __ATOMIC_RELAXED));
        if (nl_connected(n))
            (void)nl_send(n, "hb", 0, 0, m, (size_t)k);
        for (int i = 0; i < NL_HB_MS / 50 && !__atomic_load_n(&n->done, __ATOMIC_ACQUIRE); i++)
            nl_sleep_ms(50);
    }
    return NULL;
}

static void *nl_thread(void *arg)
{
    struct nl *n = (struct nl *)arg;
    uint64_t next_alive = 0;
    for (;;)
    {
        const int mode = __atomic_load_n(&n->mode, __ATOMIC_ACQUIRE);
        nl_accept(n);
        nl_win_pass(n, &n->win);
        if (nl_connected(n))
            (void)nl_pass(n);
        else
            __atomic_store_n(&n->last_pass, nl_ms(), __ATOMIC_RELAXED);
        int end = mode == 2;
        const uint64_t now = nl_ms();
        int (*const alive)(void) = __atomic_load_n(&n->game_alive, __ATOMIC_ACQUIRE);
        if (alive && now >= next_alive)
        {
            next_alive = now + 1000u;
            if (!__atomic_load_n(&n->game_gone, __ATOMIC_RELAXED) && !alive())
            {
                __atomic_store_n(&n->game_gone, 1, __ATOMIC_RELAXED);
                nl_note(n, "netlog: the game closed");
            }
        }
        if (mode == 1 && (!alive || __atomic_load_n(&n->game_gone, __ATOMIC_RELAXED)))
            end = 1;
        if (end)
            break;
        nl_sleep_ms(nl_connected(n) ? NL_POLL_MS : NL_IDLE_MS);
    }
    nl_note(n, "netlog: the end (%s)", __atomic_load_n(&n->game_gone, __ATOMIC_RELAXED) ? "the game closed" : "the payload exits");
    nl_win_pass(n, &n->win);
    if (nl_connected(n))
        (void)nl_pass(n); /* what is left, the end note with it */
    (void)nl_send(n, "bye", 0, 0, "bye\n", 4);
    __atomic_store_n(&n->done, 1, __ATOMIC_RELEASE);
    if (n->hb_on)
        pthread_join(n->hb, NULL);
    pthread_mutex_lock(&n->mu);
    if (n->cfd >= 0)
    {
        shutdown(n->cfd, SHUT_WR);
        close(n->cfd);
        n->cfd = -1;
    }
    pthread_mutex_unlock(&n->mu);
    close(n->lfd);
    n->lfd = -1;
    return NULL;
}

/* one log file to tail: dir/name.txt (call before nl_start) */
static void nl_add(struct nl *n, const char *dir, const char *name, int flags)
{
    if (n->nf >= NL_MAXF)
        return;
    struct nl_file *f = &n->f[n->nf++];
    memset(f, 0, sizeof(*f));
    snprintf(f->path, sizeof(f->path), "%s/%s.txt", dir, name);
    snprintf(f->tag, sizeof(f->tag), "%s", name);
    f->flags = flags;
}

/* start when switch_path is there: 1 started, 0 off (no switch), -1 could not (msg says why). notes: a file in dir,
 * truncated here and tailed too; win_path: the tclight guard ("" none); port 0: any free one (the host test) */
static int nl_start(struct nl *n, const char *switch_path, const char *dir, const char *win_path, int port, char *msg,
                    size_t cap)
{
    msg[0] = 0;
    char sw[64] = {0};
    const int sfd = open(switch_path, O_RDONLY);
    if (sfd < 0)
        return 0;
    (void)!read(sfd, sw, sizeof(sw) - 1);
    close(sfd);
    n->allow = nl_parse_ip(sw);
    n->t0 = nl_ms();
    n->cfd = n->lfd = -1;
    snprintf(n->notes, sizeof(n->notes), "%s/ps5-netlog.txt", dir);
    const int tfd = open(n->notes, O_WRONLY | O_CREAT | O_TRUNC, 0666);
    if (tfd >= 0)
        close(tfd);
    nl_add(n, dir, "ps5-netlog", NL_F_FRESH);
    snprintf(n->session, sizeof(n->session), "%lld-%d", (long long)time(NULL), (int)getpid());
    snprintf(n->win.path, sizeof(n->win.path), "%s", win_path);
    n->win.state = -1;
    n->buf = (uint8_t *)malloc(NL_TAILB + NL_CHUNK + NL_WHOLE_MAX);
    if (!n->buf)
    {
        snprintf(msg, cap, "netlog: no memory for its buffer - off");
        return -1;
    }
    /* each file's session start: its size now (FRESH: 0), with the bytes before it */
    for (int i = 0; i < n->nf; i++)
    {
        struct nl_file *f = &n->f[i];
        struct stat st;
        if (stat(f->path, &st) != 0)
            continue;
        f->seen = f->ino_known = 1;
        f->ino = (uint64_t)st.st_ino;
        f->dev = (uint64_t)st.st_dev;
        if (f->flags & (NL_F_FRESH | NL_F_WHOLE))
            continue;
        f->base = f->off = (uint64_t)st.st_size;
        f->btail_n = nl_read_tail(f->path, f->base, f->btail);
        f->tail_n = f->btail_n;
        memcpy(f->tail, f->btail, f->btail_n);
    }
    const int s = socket(AF_INET, SOCK_STREAM, 0);
    struct sockaddr_in a;
    memset(&a, 0, sizeof(a));
    a.sin_family = AF_INET;
    a.sin_port = htons((uint16_t)port);
    a.sin_addr.s_addr = htonl(INADDR_ANY);
    const int one = 1;
    if (s >= 0)
        (void)setsockopt(s, SOL_SOCKET, SO_REUSEADDR, &one, sizeof(one));
    if (s < 0 || bind(s, (const struct sockaddr *)&a, sizeof(a)) != 0 || listen(s, 2) != 0)
    {
        const int e = errno;
        if (s >= 0)
            close(s);
        free(n->buf);
        n->buf = NULL;
        snprintf(msg, cap, "netlog: port %d could not be taken (errno %d) - off at this launch", port, e);
        return -1;
    }
    socklen_t al = sizeof(a);
    if (getsockname(s, (struct sockaddr *)&a, &al) == 0)
        n->port = ntohs(a.sin_port);
    const int fl = fcntl(s, F_GETFL, 0);
    (void)fcntl(s, F_SETFL, (fl < 0 ? 0 : fl) | O_NONBLOCK);
    n->lfd = s;
    pthread_mutex_init(&n->mu, NULL);
    n->hb_on = pthread_create(&n->hb, NULL, nl_hb_thread, n) == 0;
    n->th_on = pthread_create(&n->th, NULL, nl_thread, n) == 0;
    if (!n->th_on)
    {
        __atomic_store_n(&n->done, 1, __ATOMIC_RELEASE);
        if (n->hb_on)
            pthread_join(n->hb, NULL);
        n->hb_on = 0;
        close(s);
        n->lfd = -1;
        free(n->buf);
        n->buf = NULL;
        snprintf(msg, cap, "netlog: no thread - off at this launch");
        return -1;
    }
    n->on = 1;
    char as[20] = "any address";
    if (n->allow)
        nl_ip_text(n->allow, as, sizeof(as));
    snprintf(msg, cap, "netlog: on - %d log files streamed to a collector on port %d (let in: %s), session %s", n->nf,
             n->port, as, n->session);
    nl_note(n, "%s", msg);
    return 1;
}
/* the game to watch: the thread ends after it (with nl_finish(n, 1)) */
static void nl_set_game(struct nl *n, int (*alive)(void))
{
    if (n->on)
        __atomic_store_n(&n->game_alive, alive, __ATOMIC_RELEASE);
}
/* wait_game: stay until the game is gone (the payload's normal end); otherwise end now (a final pass first) */
static void nl_finish(struct nl *n, int wait_game)
{
    if (!n->th_on)
        return;
    __atomic_store_n(&n->mode, wait_game ? 1 : 2, __ATOMIC_RELEASE);
    pthread_join(n->th, NULL);
    n->th_on = 0;
    free(n->buf);
    n->buf = NULL;
}
