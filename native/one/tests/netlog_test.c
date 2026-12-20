/* Host test of the network log (native/one/netlog.h): the file passes on a socketpair (append, truncate, rewrite under
 * a larger size, replace, gone and made again, the 8 MiB skip, the chunks, the whole-file step marker), the tclight
 * window lines, a dropped collector, the address filter, then the threads over loopback (hello, data, hb, a second
 * collector, the end after the game, bye).
 *   netlog_test            the checks
 *   netlog_test serve DIR PORT   a payload for the collector's end-to-end test (tests/run_netlog_test.sh) */
#include "../netlog.h"
#include <arpa/inet.h>
#include <signal.h>
#include <sys/wait.h>

static int g_fail, g_checks;
#define CHECK(c, ...)                                                                                                  \
    do                                                                                                                 \
    {                                                                                                                  \
        g_checks++;                                                                                                    \
        if (!(c))                                                                                                      \
        {                                                                                                              \
            g_fail++;                                                                                                  \
            printf("FAIL %s:%d: ", __FILE__, __LINE__);                                                                \
            printf(__VA_ARGS__);                                                                                       \
            printf("\n");                                                                                              \
        }                                                                                                              \
    } while (0)

/* --- a reader of the stream --- */
struct rec
{
    char tag[40];
    unsigned gen;
    unsigned long long off;
    size_t len;
    char *data;
};
struct rd
{
    int fd;
    char *b;
    size_t n, cap;
    int eof;
};
static void rd_fill(struct rd *r, int wait_ms)
{
    if (r->cap - r->n < 65536)
    {
        r->cap = r->cap * 2 + 65536;
        r->b = (char *)realloc(r->b, r->cap);
    }
    fd_set s;
    FD_ZERO(&s);
    FD_SET(r->fd, &s);
    struct timeval tv = {wait_ms / 1000, (wait_ms % 1000) * 1000};
    if (select(r->fd + 1, &s, NULL, NULL, &tv) <= 0)
        return;
    const ssize_t k = recv(r->fd, r->b + r->n, r->cap - r->n, 0);
    if (k <= 0)
        r->eof = 1;
    else
        r->n += (size_t)k;
}
/* the next whole record, or 0 (none within wait_ms) */
static int rd_next(struct rd *r, struct rec *out, int wait_ms)
{
    const uint64_t until = nl_ms() + (uint64_t)wait_ms;
    free(out->data); /* the record before it, if any */
    out->data = NULL;
    for (;;)
    {
        char *nlp = r->n ? (char *)memchr(r->b, '\n', r->n) : NULL;
        if (nlp)
        {
            char tag[40];
            unsigned gen;
            unsigned long long off;
            size_t len;
            *nlp = 0;
            const int ok = sscanf(r->b, "NL1 %39s %u %llu %zu", tag, &gen, &off, &len) == 4;
            *nlp = '\n';
            if (!ok)
            {
                printf("bad header: %.60s\n", r->b);
                exit(2);
            }
            const size_t hl = (size_t)(nlp - r->b) + 1u;
            if (r->n >= hl + len)
            {
                snprintf(out->tag, sizeof(out->tag), "%s", tag);
                out->gen = gen;
                out->off = off;
                out->len = len;
                out->data = (char *)malloc(len + 1);
                memcpy(out->data, r->b + hl, len);
                out->data[len] = 0;
                memmove(r->b, r->b + hl + len, r->n - hl - len);
                r->n -= hl + len;
                return 1;
            }
        }
        if (r->eof || nl_ms() >= until)
            return 0;
        rd_fill(r, 20);
    }
}
/* records until one with this tag (others skipped, hb counted), or 0 */
static int g_hb;
static int rd_until(struct rd *r, const char *tag, struct rec *out, int wait_ms)
{
    const uint64_t until = nl_ms() + (uint64_t)wait_ms;
    while (nl_ms() < until)
    {
        if (!rd_next(r, out, 50))
            continue;
        if (strcmp(out->tag, "hb") == 0)
            g_hb++;
        if (strcmp(out->tag, tag) == 0)
            return 1;
    }
    return 0;
}

static char g_dir[256];
static void put(const char *name, const char *text, int trunc)
{
    char p[400];
    snprintf(p, sizeof(p), "%s/%s.txt", g_dir, name);
    const int fd = open(p, O_WRONLY | O_CREAT | (trunc ? O_TRUNC : O_APPEND), 0666);
    if (fd < 0 || write(fd, text, strlen(text)) != (ssize_t)strlen(text))
        printf("write %s failed\n", p);
    close(fd);
}
static void put_n(const char *name, size_t n, char c)
{
    char p[400];
    snprintf(p, sizeof(p), "%s/%s.txt", g_dir, name);
    char *b = (char *)malloc(n);
    for (size_t i = 0; i < n; i++)
        b[i] = (char)(i % 61 == 60 ? '\n' : c + (char)(i % 7));
    const int fd = open(p, O_WRONLY | O_CREAT | O_APPEND, 0666);
    if (fd < 0 || write(fd, b, n) != (ssize_t)n)
        printf("write %s failed\n", p);
    close(fd);
    free(b);
}
static int notes_have(const char *what)
{
    char p[400], b[65536];
    snprintf(p, sizeof(p), "%s/ps5-netlog.txt", g_dir);
    const int fd = open(p, O_RDONLY);
    if (fd < 0)
        return 0;
    const ssize_t k = read(fd, b, sizeof(b) - 1);
    close(fd);
    b[k < 0 ? 0 : k] = 0;
    return strstr(b, what) != NULL;
}

/* an nl wired to one end of a socketpair, no threads: the passes are called by hand */
static void manual(struct nl *n, int *peer)
{
    int sv[2];
    if (socketpair(AF_UNIX, SOCK_STREAM, 0, sv) != 0)
        exit(2);
    n->cfd = sv[0];
    n->lfd = -1;
    *peer = sv[1];
    n->t0 = nl_ms();
    n->buf = (uint8_t *)malloc(NL_TAILB + NL_CHUNK + NL_WHOLE_MAX);
    pthread_mutex_init(&n->mu, NULL);
    snprintf(n->notes, sizeof(n->notes), "%s/ps5-netlog.txt", g_dir);
}
static void session_start(struct nl *n) /* nl_start's per-file part */
{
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
}
static int one(struct rd *r, struct rec *x) /* exactly one record now */
{
    return rd_next(r, x, 300);
}
static int none(struct rd *r)
{
    struct rec x = {0};
    const int got = rd_next(r, &x, 60);
    if (got)
        printf("  unexpected record %s gen %u off %llu len %zu\n", x.tag, x.gen, x.off, x.len);
    free(x.data);
    return !got;
}

static void test_files(void)
{
    struct nl n;
    memset(&n, 0, sizeof(n));
    int peer;
    put("a", "old\n", 1);
    put("ld", "loader line 1\n", 1);
    put("step", "3", 1);
    nl_add(&n, g_dir, "a", 0);
    nl_add(&n, g_dir, "ld", NL_F_FRESH);
    nl_add(&n, g_dir, "step", NL_F_WHOLE);
    nl_add(&n, g_dir, "big", 0);
    nl_add(&n, g_dir, "e", 0);
    manual(&n, &peer);
    session_start(&n);
    struct rd r = {peer, NULL, 0, 0, 0};
    struct rec x = {0};
    struct nl_file *a = &n.f[0], *step = &n.f[2], *big = &n.f[3], *e = &n.f[4];

    /* the first pass: the fresh loader log from 0, the step marker whole, a's old line not */
    CHECK(nl_pass(&n) == 0, "pass 1");
    CHECK(one(&r, &x) && strcmp(x.tag, "ld") == 0 && x.off == 0 && strcmp(x.data, "loader line 1\n") == 0,
          "FRESH from 0");
    CHECK(one(&r, &x) && strcmp(x.tag, "step") == 0 && x.gen == 1 && strcmp(x.data, "3") == 0, "WHOLE sent");
    CHECK(none(&r), "a's old bytes not sent");

    put("a", "x1\n", 0);
    nl_pass(&n);
    CHECK(one(&r, &x) && strcmp(x.tag, "a") == 0 && x.gen == 0 && x.off == 4 && strcmp(x.data, "x1\n") == 0,
          "append: off 4 'x1'");
    nl_pass(&n);
    CHECK(none(&r), "nothing new, nothing sent");

    /* truncated to less */
    put("a", "new\n", 1);
    nl_pass(&n);
    CHECK(a->gen == 1 && notes_have("a: truncated - from byte 0 again (gen 1)"), "truncate noted, gen %u", a->gen);
    CHECK(one(&r, &x) && x.gen == 1 && x.off == 0 && strcmp(x.data, "new\n") == 0, "truncate: from 0");

    /* rewritten under a larger size: the tail check */
    put("a", "ABCDEFGHIJKLMNOPQRST", 1);
    nl_pass(&n);
    CHECK(a->gen == 2 && notes_have("a: rewritten"), "rewrite caught, gen %u", a->gen);
    CHECK(none(&r), "the rewrite's pass sends nothing");
    nl_pass(&n);
    CHECK(one(&r, &x) && x.gen == 2 && x.off == 0 && strcmp(x.data, "ABCDEFGHIJKLMNOPQRST") == 0, "rewrite from 0");

    /* replaced by rename (another inode) */
    {
        char p1[400], p2[400];
        snprintf(p1, sizeof(p1), "%s/a.tmp", g_dir);
        snprintf(p2, sizeof(p2), "%s/a.txt", g_dir);
        const int fd = open(p1, O_WRONLY | O_CREAT | O_TRUNC, 0666);
        (void)!write(fd, "ABCDEFGHIJKLMNOPQRST and more\n", 30);
        close(fd);
        CHECK(rename(p1, p2) == 0, "rename");
    }
    nl_pass(&n);
    CHECK(a->gen == 3 && notes_have("a: replaced by another file"), "replace caught, gen %u", a->gen);
    CHECK(one(&r, &x) && x.gen == 3 && x.off == 0 && x.len == 30, "replace: all 30 from 0");

    /* gone, then made again (an inode may be reused: then the size or the tail catches it) */
    {
        char p[400];
        snprintf(p, sizeof(p), "%s/a.txt", g_dir);
        unlink(p);
    }
    nl_pass(&n);
    CHECK(notes_have("a: gone") && !a->seen, "gone noted");
    put("a", "a second life, longer than the first one was\n", 1);
    nl_pass(&n);
    nl_pass(&n); /* a reused inode is caught by the tail check, which sends on the next pass */
    CHECK(a->gen == 4, "made again: gen %u", a->gen);
    CHECK(rd_until(&r, "a", &x, 300) && x.gen == 4 && x.off == 0 && strcmp(x.data, "a second life, longer than the first one was\n") == 0,
          "made again: from 0");

    /* the step marker: a change, the same, emptied */
    put("step", "4", 1);
    nl_pass(&n);
    CHECK(rd_until(&r, "step", &x, 300) && x.gen == 2 && strcmp(x.data, "4") == 0, "WHOLE change");
    nl_pass(&n);
    CHECK(none(&r), "WHOLE same: nothing");
    put("step", "", 1);
    nl_pass(&n);
    CHECK(rd_until(&r, "step", &x, 300) && x.gen == 3 && x.len == 0, "WHOLE emptied: an empty record");
    CHECK(step->gen == 3, "step gen");

    /* chunks: 200 KiB new -> 64 + 64 + 64 + 8 KiB, contiguous */
    put_n("e", 200u * 1024u, 'a');
    unsigned long long at = 0;
    int recs = 0, okc = 1;
    for (int i = 0; i < 6; i++)
    {
        nl_pass(&n);
        while (rd_next(&r, &x, 60))
        {
            if (strcmp(x.tag, "e") == 0)
            {
                okc &= x.off == at && x.len <= NL_CHUNK;
                at += x.len;
                recs++;
            }
        }
    }
    CHECK(okc && at == 200u * 1024u && recs == 4, "chunks: %d records, %llu bytes", recs, at);
    CHECK(e->off == 200u * 1024u, "e off");

    /* 9 MiB behind: skipped to the last chunk, counted */
    put_n("big", 9u << 20, 'k');
    nl_pass(&n);
    CHECK(rd_until(&r, "big", &x, 2000) && x.off == (9u << 20) - NL_CHUNK && x.len == NL_CHUNK, "skip: the last chunk");
    CHECK(big->skipped == (9u << 20) - NL_CHUNK && n.skipped == big->skipped, "skip counted %llu",
          (unsigned long long)big->skipped);
    CHECK(notes_have("big: 9437184 bytes behind - skipped 9371648 bytes"), "skip noted");

    /* the notes file itself is not in this list; the collector dropped: the next send fails, counted, noted */
    close(peer);
    put("a", "after the drop\n", 0);
    nl_pass(&n);
    CHECK(n.cfd < 0 && n.sendfail == 1 && notes_have("netlog: the collector dropped (a, errno"), "drop: cfd %d fails %llu",
          n.cfd, (unsigned long long)n.sendfail);
    CHECK(nl_pass(&n) == 0, "a pass with no collector sends nothing");
    free(x.data);
    free(r.b);
    free(n.buf);
}

static void test_window(void)
{
    struct nl n;
    memset(&n, 0, sizeof(n));
    int peer;
    manual(&n, &peer);
    char g[400];
    snprintf(g, sizeof(g), "%s/guard", g_dir);
    snprintf(n.win.path, sizeof(n.win.path), "%s", g);
    n.win.state = -1;
    nl_win_pass(&n, &n.win);
    CHECK(n.win.state == 0 && !notes_have("tclight window"), "absent at the start: no line");
    mkdir(g, 0777);
    nl_win_pass(&n, &n.win);
    CHECK(notes_have("tclight window 1 OPEN"), "window 1 open");
    nl_win_pass(&n, &n.win);
    rmdir(g);
    nl_win_pass(&n, &n.win);
    CHECK(notes_have("tclight window 1 closed: the guard gone after"), "window 1 closed");
    mkdir(g, 0777);
    nl_win_pass(&n, &n.win);
    CHECK(notes_have("tclight window 2 OPEN") && n.win.n == 2, "window 2 numbered");

    struct nl m; /* the guard there at the start */
    memset(&m, 0, sizeof(m));
    int peer2;
    manual(&m, &peer2);
    snprintf(m.win.path, sizeof(m.win.path), "%s", g);
    m.win.state = -1;
    nl_win_pass(&m, &m.win);
    CHECK(notes_have("the guard is there at the start (left by an earlier launch, not a window)") && m.win.n == 0,
          "stale at the start");
    rmdir(g);
    nl_win_pass(&m, &m.win);
    CHECK(notes_have("the guard left from before is gone") && m.win.n == 0, "stale gone: not a window");
    mkdir(g, 0777);
    nl_win_pass(&m, &m.win);
    CHECK(m.win.n == 1, "then window 1");
    rmdir(g);
    close(peer);
    close(peer2);
    close(n.cfd);
    close(m.cfd);
    free(n.buf);
    free(m.buf);
}

static void test_ip(void)
{
    CHECK(nl_parse_ip("192.168.1.96\n") == 0xc0a80160u, "ip with a line end");
    CHECK(nl_parse_ip("  10.0.0.1  ") == 0x0a000001u, "ip with spaces");
    CHECK(nl_parse_ip("") == 0 && nl_parse_ip("\n") == 0, "empty: any");
    CHECK(nl_parse_ip("300.1.1.1") == 0 && nl_parse_ip("1.2.3") == 0 && nl_parse_ip("1.2.3.4x") == 0, "not addresses");
    char t[20];
    nl_ip_text(0xc0a80160u, t, sizeof(t));
    CHECK(strcmp(t, "192.168.1.96") == 0, "ip text %s", t);
}

static int connect_to(int port)
{
    const int s = socket(AF_INET, SOCK_STREAM, 0);
    struct sockaddr_in a;
    memset(&a, 0, sizeof(a));
    a.sin_family = AF_INET;
    a.sin_port = htons((uint16_t)port);
    a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    if (connect(s, (struct sockaddr *)&a, sizeof(a)) != 0)
    {
        close(s);
        return -1;
    }
    return s;
}
static void sw(const char *text)
{
    char p[400];
    snprintf(p, sizeof(p), "%s/switch", g_dir);
    const int fd = open(p, O_WRONLY | O_CREAT | O_TRUNC, 0666);
    (void)!write(fd, text, strlen(text));
    close(fd);
}
static int g_alive = 1;
static int fake_alive(void)
{
    return g_alive;
}

static void test_threads(void)
{
    char swp[400], msg[200];
    snprintf(swp, sizeof(swp), "%s/switch", g_dir);
    unlink(swp);
    struct nl off;
    memset(&off, 0, sizeof(off));
    CHECK(nl_start(&off, swp, g_dir, "", 0, msg, sizeof(msg)) == 0 && !off.on, "no switch: off");

    put("wk", "before the session\n", 1);
    sw("\n");
    struct nl n;
    memset(&n, 0, sizeof(n));
    nl_add(&n, g_dir, "wk", 0);
    CHECK(nl_start(&n, swp, g_dir, "", 0, msg, sizeof(msg)) == 1 && n.port > 0, "start: %s", msg);
    CHECK(strstr(msg, "let in: any address") != NULL, "any: %s", msg);

    /* the same port again: refused, off */
    struct nl dup;
    memset(&dup, 0, sizeof(dup));
    CHECK(nl_start(&dup, swp, g_dir, "", n.port, msg, sizeof(msg)) == -1 && strstr(msg, "could not be taken"),
          "port taken: %s", msg);

    put("wk", "line 1\n", 0);
    const int c1 = connect_to(n.port);
    CHECK(c1 >= 0, "connect 1");
    struct rd r1 = {c1, NULL, 0, 0, 0};
    struct rec x = {0};
    CHECK(rd_until(&r1, "hello", &x, 1500) && strstr(x.data, "files wk ps5-netlog") != NULL, "hello: %s",
          x.data ? x.data : "");
    CHECK(rd_until(&r1, "wk", &x, 1500) && x.off == 19 && strcmp(x.data, "line 1\n") == 0, "session start offset 19");
    put("wk", "line 2\n", 0);
    CHECK(rd_until(&r1, "wk", &x, 1500) && x.off == 26 && strcmp(x.data, "line 2\n") == 0, "live line");
    g_hb = 0;
    CHECK(rd_until(&r1, "hb", &x, 2500) && strstr(x.data, "game not yet") != NULL, "hb: %s", x.data ? x.data : "");

    /* a second collector: the first dropped, the second gets the session from its start */
    const int c2 = connect_to(n.port);
    struct rd r2 = {c2, NULL, 0, 0, 0};
    CHECK(rd_until(&r2, "wk", &x, 1500) && x.off == 19 && strcmp(x.data, "line 1\nline 2\n") == 0,
          "second collector: from the session start");
    struct rec y = {0};
    int eof1 = 0;
    for (int i = 0; i < 40 && !eof1; i++)
    {
        (void)rd_next(&r1, &y, 50);
        eof1 = r1.eof;
    }
    CHECK(eof1, "the first collector closed");

    /* the game known, then gone: nl_finish(1) ends after it, with bye */
    nl_set_game(&n, fake_alive);
    CHECK(rd_until(&r2, "hb", &x, 2500) && strstr(x.data, "game alive") != NULL, "hb game alive");
    g_alive = 0;
    nl_finish(&n, 1);
    CHECK(rd_until(&r2, "bye", &x, 2500), "bye");
    CHECK(notes_have("netlog: the game closed") && notes_have("netlog: the end (the game closed)"), "end noted");
    rd_fill(&r2, 300);
    CHECK(r2.eof || rd_next(&r2, &x, 300) == 0, "closed after bye");
    free(y.data);
    close(c1);
    close(c2);
    free(r1.b);
    free(r2.b);

    /* an address filter: loopback is not 10.9.8.7 - closed with no hello */
    sw("10.9.8.7");
    struct nl f;
    memset(&f, 0, sizeof(f));
    CHECK(nl_start(&f, swp, g_dir, "", 0, msg, sizeof(msg)) == 1 && strstr(msg, "let in: 10.9.8.7"), "filter: %s", msg);
    const int c3 = connect_to(f.port);
    struct rd r3 = {c3, NULL, 0, 0, 0};
    CHECK(!rd_until(&r3, "hello", &x, 800) && r3.eof, "refused: no hello, closed");
    CHECK(notes_have("refused a connection from 127.0.0.1 (only 10.9.8.7 is let in)"), "refusal noted");
    nl_finish(&f, 0);
    close(c3);
    free(r3.b);
    free(x.data);
}

/* serve DIR PORT: a payload for the collector's end-to-end test. Lines into a.txt, b.txt truncated half way, the step
 * marker, the collector dropped once (it must not write any byte twice), then the game "closes". */
static int serve(const char *dir, int port)
{
    snprintf(g_dir, sizeof(g_dir), "%s", dir);
    char swp[400], msg[200];
    snprintf(swp, sizeof(swp), "%s/switch", dir);
    sw("127.0.0.1\n");
    struct nl n;
    memset(&n, 0, sizeof(n));
    nl_add(&n, dir, "ps5-a", NL_F_FRESH);
    nl_add(&n, dir, "ps5-b", 0);
    nl_add(&n, dir, "ps5-step", NL_F_WHOLE);
    put("ps5-b", "old session\n", 1);
    if (nl_start(&n, swp, dir, "", port, msg, sizeof(msg)) != 1)
    {
        printf("serve: %s\n", msg);
        return 1;
    }
    printf("serve: %s\n", msg);
    fflush(stdout);
    while (__atomic_load_n(&n.conns, __ATOMIC_RELAXED) == 0)
        nl_sleep_ms(20);
    char line[80];
    for (int i = 0; i < 300; i++)
    {
        snprintf(line, sizeof(line), "a line %03d\n", i);
        put("ps5-a", line, 0);
        if (i < 100 || i >= 200)
        {
            snprintf(line, sizeof(line), "b %03d\n", i);
            put("ps5-b", line, i == 200);
        }
        if (i % 50 == 0)
        {
            snprintf(line, sizeof(line), "%d", i / 50);
            put("ps5-step", line, 1);
        }
        if (i == 150) /* the collector dropped: it comes back and gets everything again */
        {
            nl_sleep_ms(200);
            pthread_mutex_lock(&n.mu);
            shutdown(n.cfd, SHUT_RDWR);
            pthread_mutex_unlock(&n.mu);
        }
        nl_sleep_ms(4);
    }
    nl_sleep_ms(600);
    nl_set_game(&n, fake_alive);
    g_alive = 0;
    nl_finish(&n, 1);
    printf("serve: done, %llu connections\n", (unsigned long long)n.conns);
    return 0;
}

int main(int argc, char **argv)
{
    signal(SIGPIPE, SIG_IGN);
    if (argc == 4 && strcmp(argv[1], "serve") == 0)
        return serve(argv[2], atoi(argv[3]));
    snprintf(g_dir, sizeof(g_dir), "/tmp/netlog-test-XXXXXX");
    if (!mkdtemp(g_dir))
        return 2;
    test_ip();
    test_files();
    test_window();
    test_threads();
    char cmd[400];
    snprintf(cmd, sizeof(cmd), "rm -rf '%s'", g_dir);
    (void)!system(cmd);
    printf("netlog: %d checks, %d failed\n", g_checks, g_fail);
    return g_fail ? 1 : 0;
}
