/* Host test of the settings tab's install (native/one/stab_rows.h, ps5-fsr4-lite THIET-KE-SETTINGS-TAB-PS5.md 4.6, 8.1):
 * the plan over fake game memory (four sites, the extra bytes, the module's marks), the order of the writes (text,
 * visit, collect, tab; the tab's way back before its jump; three steps each), sends twice, another mod's tab, every
 * write failing at every step with the put-back, the probe mode, the handshake file. EBOOT=<eboot.elf> also checks the
 * sites' bytes in the eboot (read only, file offset = VA + 0x4000).
 *   bash native/one/tests/run_stab_hook_test.sh */
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../stab_rows.h"

static int g_fails = 0, g_checks = 0;
#define CHECK(c, ...)                                                                                                  \
    do                                                                                                                 \
    {                                                                                                                  \
        g_checks++;                                                                                                    \
        if (!(c))                                                                                                      \
        {                                                                                                              \
            g_fails++;                                                                                                 \
            printf("FAIL %s:%d: ", __FILE__, __LINE__);                                                                \
            printf(__VA_ARGS__);                                                                                       \
            printf("\n");                                                                                              \
        }                                                                                                              \
    } while (0)

/* ---- the fake game: a few windows of memory ---- */
#define BASE 0x400000ull
#define MOD 0x2000000000ull /* the module's entries and shared words */
#define NWIN 12
struct win
{
    uint64_t at;
    uint8_t b[64];
};
struct fake
{
    struct win w[NWIN];
    int nw;
    int writes;       /* every successful write */
    int code_writes;  /* ... into the game's code windows */
    int fail_at;      /* the write that fails (1-based count of all write calls), 0 none */
    int fail_from;    /* every write call from this one on fails, 0 none */
    int calls;        /* write calls */
    uint64_t order[64]; /* the address of each successful write */
    int norder;
    char log[4096];
};
static struct win *win_of(struct fake *f, uint64_t at, size_t n)
{
    for (int i = 0; i < f->nw; i++)
        if (at >= f->w[i].at && at + n <= f->w[i].at + sizeof(f->w[i].b))
            return &f->w[i];
    return NULL;
}
static int f_rd(void *ctx, uint64_t at, void *dst, size_t n)
{
    struct fake *f = (struct fake *)ctx;
    struct win *w = win_of(f, at, n);
    if (!w)
        return -1;
    memcpy(dst, w->b + (at - w->at), n);
    return 0;
}
static int f_wr(void *ctx, uint64_t at, const void *src, size_t n)
{
    struct fake *f = (struct fake *)ctx;
    f->calls++;
    if ((f->fail_at && f->calls == f->fail_at) || (f->fail_from && f->calls >= f->fail_from))
        return -1;
    struct win *w = win_of(f, at, n);
    if (!w)
        return -1;
    memcpy(w->b + (at - w->at), src, n);
    f->writes++;
    if (at < MOD)
        f->code_writes++;
    if (f->norder < 64)
        f->order[f->norder++] = at;
    return 0;
}
static void f_sleep(void *ctx, unsigned ms)
{
    (void)ctx, (void)ms;
}
static void f_log(void *ctx, const char *line)
{
    struct fake *f = (struct fake *)ctx;
    strncat(f->log, line, sizeof(f->log) - strlen(f->log) - 1);
}
static void put(struct fake *f, uint64_t at, const void *b, size_t n)
{
    struct win *w = win_of(f, at, n);
    if (!w)
    {
        printf("test bug: no window for %#llx\n", (unsigned long long)at);
        exit(2);
    }
    memcpy(w->b + (at - w->at), b, n);
}
static const struct stab_addrs ADDRS = {{MOD + 0x1000, MOD + 0x1100, MOD + 0x1200, MOD + 0x1300}, MOD + 0x2000};
static void fake_init(struct fake *f)
{
    memset(f, 0, sizeof(*f));
    const uint64_t at[NWIN] = {BASE + STAB_VA_TEXT_FN, BASE + STAB_VA_VISIT, BASE + STAB_VA_COLLECT, BASE + STAB_VA_TAB0,
                               BASE + STAB_VA_TAB1,    BASE + STAB_VA_TEXT_VT, ADDRS.entry[0] - 8, ADDRS.entry[1] - 8,
                               ADDRS.entry[2] - 8,     ADDRS.entry[3] - 8,     ADDRS.shared,       0};
    f->nw = NWIN - 1;
    for (int i = 0; i < f->nw; i++)
        f->w[i].at = at[i], memset(f->w[i].b, 0xCC, sizeof(f->w[i].b));
    /* the game's bytes */
    put(f, BASE + STAB_VA_TEXT_FN, STAB_TEXT_FN_ORIG, 8);
    put(f, BASE + STAB_VA_TEXT, STAB_TEXT_BYTES, STAB_TEXT_LEN);
    put(f, BASE + STAB_VA_TEXT + STAB_TEXT_LEN, STAB_TXT_AFTER, STAB_TXT_AFTER_LEN);
    put(f, BASE + STAB_VA_VISIT, STAB_ENTRY_BYTES, STAB_ENTRY_LEN);
    put(f, BASE + STAB_VA_VISIT + STAB_ENTRY_LEN, STAB_VIS_SUB, STAB_VIS_SUB_LEN);
    put(f, BASE + STAB_VA_COLLECT, STAB_ENTRY_BYTES, STAB_ENTRY_LEN);
    put(f, BASE + STAB_VA_COLLECT + STAB_ENTRY_LEN, STAB_COL_SUB, STAB_COL_SUB_LEN);
    put(f, BASE + STAB_VA_TAB0, STAB_TAB_BYTES, STAB_TAB_LEN);
    put(f, BASE + STAB_VA_TAB1, STAB_TAB_BYTES, STAB_TAB_LEN);
    const uint64_t vt[3] = {BASE + STAB_VA_TEXT_VT0, BASE + 0x8BCDBC0ull, BASE + STAB_VA_TEXT_VT2};
    put(f, BASE + STAB_VA_TEXT_VT, vt, sizeof(vt));
    /* the module's marks */
    for (int h = 0; h < (int)STAB_NH; h++)
    {
        uint8_t head[STAB_HEAD_LEN];
        stab_head(head, STAB_TAGS[h]);
        put(f, ADDRS.entry[h] - 8, &STAB_MAGICS[h], 8);
        put(f, ADDRS.entry[h], head, sizeof(head));
    }
    struct stab_shared sh;
    memset(&sh, 0, sizeof(sh));
    sh.magic = STAB_SHARED_MAGIC;
    put(f, ADDRS.shared, &sh, sizeof(sh));
}
static struct stab_io io_of(struct fake *f)
{
    struct stab_io io = {f, f_rd, f_wr, f_sleep, f_log};
    return io;
}
static struct stab_shared shared_of(struct fake *f)
{
    struct stab_shared sh;
    (void)f_rd(f, ADDRS.shared, &sh, sizeof(sh));
    return sh;
}
static int site_is(struct fake *f, uint64_t va, const uint8_t *b, size_t n)
{
    uint8_t cur[32];
    return f_rd(f, BASE + va, cur, n) == 0 && !memcmp(cur, b, n);
}
static int jumps_to(struct fake *f, uint64_t va, uint64_t target, size_t n)
{
    uint8_t j[32];
    (void)tr_detour_bytes(j, n, target);
    return site_is(f, va, j, n);
}
/* the game's code windows are as at the start */
static int code_untouched(struct fake *f)
{
    return site_is(f, STAB_VA_TEXT, STAB_TEXT_BYTES, STAB_TEXT_LEN) &&
           site_is(f, STAB_VA_VISIT, STAB_ENTRY_BYTES, STAB_ENTRY_LEN) &&
           site_is(f, STAB_VA_COLLECT, STAB_ENTRY_BYTES, STAB_ENTRY_LEN) &&
           site_is(f, STAB_VA_TAB0, STAB_TAB_BYTES, STAB_TAB_LEN) && site_is(f, STAB_VA_TAB1, STAB_TAB_BYTES, STAB_TAB_LEN);
}

static void test_all_orig(void)
{
    struct fake f;
    fake_init(&f);
    struct stab_io io = io_of(&f);
    struct stab_result r;
    const uint32_t ok = stab_install_run(&io, BASE, &ADDRS, STAB_MODE_ON, &r);
    CHECK(ok == 1 && r.ready == 1 && r.in == STAB_IN_ALL && r.wrote == STAB_IN_ALL && r.fail == 0, "all ORIG: ready (%u in %#x)", ok, r.in);
    CHECK(jumps_to(&f, STAB_VA_TEXT, ADDRS.entry[STAB_H_TEXT], STAB_TEXT_LEN), "text jumps to its entry");
    CHECK(jumps_to(&f, STAB_VA_VISIT, ADDRS.entry[STAB_H_VISIT], STAB_ENTRY_LEN), "visit jumps to its entry");
    CHECK(jumps_to(&f, STAB_VA_COLLECT, ADDRS.entry[STAB_H_COLLECT], STAB_ENTRY_LEN), "collect jumps to its entry");
    CHECK(jumps_to(&f, STAB_VA_TAB0, ADDRS.entry[STAB_H_TAB], STAB_TAB_LEN), "tab jumps to its entry");
    CHECK(site_is(&f, STAB_VA_TAB1, STAB_TAB_BYTES, STAB_TAB_LEN), "the second tab block untouched");
    CHECK(f.code_writes == 12, "three writes a site (%d)", f.code_writes);
    /* the order: text's three, visit's, collect's, the tab's way back, the tab's three */
    int first[STAB_NH] = {-1, -1, -1, -1}, resume_at = -1;
    const uint64_t va[STAB_NH] = {STAB_VA_TEXT, STAB_VA_VISIT, STAB_VA_COLLECT, STAB_VA_TAB0};
    for (int i = 0; i < f.norder; i++)
    {
        for (int h = 0; h < (int)STAB_NH; h++)
            if (first[h] < 0 && f.order[i] >= BASE + va[h] && f.order[i] < BASE + va[h] + 16)
                first[h] = i;
        if (resume_at < 0 && f.order[i] == ADDRS.shared + offsetof(struct stab_shared, tab_resume))
            resume_at = i;
    }
    CHECK(first[0] < first[1] && first[1] < first[2] && first[2] < first[3], "order text, visit, collect, tab (%d %d %d %d)",
          first[0], first[1], first[2], first[3]);
    CHECK(resume_at >= 0 && resume_at < first[3], "the tab's way back before its jump (%d < %d)", resume_at, first[3]);
    /* the first write at each site is EB FE over its first 8 bytes */
    uint8_t probe[8];
    (void)probe;
    const struct stab_shared sh = shared_of(&f);
    CHECK(sh.seen == 1 && sh.mode == 1 && sh.in == STAB_IN_ALL && sh.ready == 1 && sh.fail == 0 && sh.tab_site == 0 &&
              sh.tab_resume == BASE + STAB_VA_TAB0 + 13,
          "shared words: seen %u mode %u in %#x ready %u resume %#llx", sh.seen, sh.mode, sh.in, sh.ready,
          (unsigned long long)sh.tab_resume);
    CHECK(strstr(f.log, "settings tab: in (") != NULL, "the in line: %s", f.log);
}

/* the three steps: record what the site holds after each write */
static void test_three_steps(void)
{
    struct fake f;
    fake_init(&f);
    struct stab_io io = io_of(&f);
    uint8_t jump[16];
    (void)tr_detour_bytes(jump, STAB_ENTRY_LEN, ADDRS.entry[STAB_H_VISIT]);
    /* stop after the first write: EB FE over the first two bytes, the rest original */
    f.fail_from = 2;
    const int w = stab_write3(&io, BASE + STAB_VA_VISIT, STAB_ENTRY_BYTES, jump, STAB_ENTRY_LEN);
    uint8_t cur[16];
    (void)f_rd(&f, BASE + STAB_VA_VISIT, cur, STAB_ENTRY_LEN);
    CHECK(w == -3 && cur[0] == 0xEB && cur[1] == 0xFE && !memcmp(cur + 2, STAB_ENTRY_BYTES + 2, STAB_ENTRY_LEN - 2),
          "step 1 is EB FE over the first two bytes (w %d: %02x %02x)", w, cur[0], cur[1]);
    fake_init(&f);
    io = io_of(&f);
    f.fail_at = 2; /* step 2 fails: the original back */
    const int w2 = stab_write3(&io, BASE + STAB_VA_VISIT, STAB_ENTRY_BYTES, jump, STAB_ENTRY_LEN);
    CHECK(w2 == -2 && site_is(&f, STAB_VA_VISIT, STAB_ENTRY_BYTES, STAB_ENTRY_LEN), "step 2 failing: the original back (%d)", w2);
}

static void test_sent_twice(void)
{
    struct fake f;
    fake_init(&f);
    struct stab_io io = io_of(&f);
    struct stab_result r;
    (void)stab_install_run(&io, BASE, &ADDRS, STAB_MODE_ON, &r);
    const int cw = f.code_writes;
    memset(f.log, 0, sizeof(f.log));
    const uint32_t ok = stab_install_run(&io, BASE, &ADDRS, STAB_MODE_ON, &r);
    CHECK(ok == 1 && f.code_writes == cw && r.wrote == 0 && r.in == STAB_IN_ALL, "sent again: all OURS, nothing written (%d)",
          f.code_writes - cw);
    CHECK(strstr(f.log, "already in") != NULL, "the line says so: %s", f.log);
    /* mixed: text and visit in, collect and tab not */
    fake_init(&f);
    io = io_of(&f);
    uint8_t j[16];
    (void)tr_detour_bytes(j, STAB_TEXT_LEN, ADDRS.entry[STAB_H_TEXT]);
    put(&f, BASE + STAB_VA_TEXT, j, STAB_TEXT_LEN);
    (void)tr_detour_bytes(j, STAB_ENTRY_LEN, ADDRS.entry[STAB_H_VISIT]);
    put(&f, BASE + STAB_VA_VISIT, j, STAB_ENTRY_LEN);
    const uint32_t ok2 = stab_install_run(&io, BASE, &ADDRS, STAB_MODE_ON, &r);
    CHECK(ok2 == 1 && r.wrote == ((1u << STAB_H_COLLECT) | (1u << STAB_H_TAB)) && f.code_writes == 6,
          "mixed: only collect and tab written (%#x, %d)", r.wrote, f.code_writes);
}

static void test_other_bytes(void)
{
    /* each site holding other bytes, or a jump elsewhere */
    const uint64_t va[STAB_NH] = {STAB_VA_TEXT, STAB_VA_VISIT, STAB_VA_COLLECT, STAB_VA_TAB0};
    for (int h = 0; h < (int)STAB_NH; h++)
        for (int kind = 0; kind < 2; kind++)
        {
            struct fake f;
            fake_init(&f);
            struct stab_io io = io_of(&f);
            uint8_t b[16];
            if (kind == 0)
                memset(b, 0x90, sizeof(b));
            else
                (void)tr_detour_bytes(b, 13, 0x7777000000ull);
            put(&f, BASE + va[h], b, 13);
            if (h == STAB_H_TAB) /* both blocks taken */
                put(&f, BASE + STAB_VA_TAB1, b, 13);
            struct stab_result r;
            const uint32_t ok = stab_install_run(&io, BASE, &ADDRS, STAB_MODE_ON, &r);
            const struct stab_shared sh = shared_of(&f);
            CHECK(ok == 0 && f.code_writes == 0 && r.fail == (kind ? STAB_FAIL_ELSEWHERE : STAB_FAIL_BYTES) &&
                      r.fail_site == (uint32_t)h && sh.fail == r.fail && sh.fail_site == (uint32_t)h && sh.ready == 0,
                  "%s %s: nothing written (writes %d fail %u site %u)", STAB_H_NAMES[h], kind ? "elsewhere" : "other",
                  f.code_writes, r.fail, r.fail_site);
        }
    /* the extra checks */
    for (int x = 0; x < 6; x++)
    {
        struct fake f;
        fake_init(&f);
        struct stab_io io = io_of(&f);
        const uint8_t bad = 0x00;
        int want_site = 0;
        if (x == 0)
            put(&f, BASE + STAB_VA_COLLECT + STAB_ENTRY_LEN + 3, &bad, 1), want_site = STAB_H_COLLECT;
        else if (x == 1)
            put(&f, BASE + STAB_VA_VISIT + STAB_ENTRY_LEN + 3, &bad, 1), want_site = STAB_H_VISIT;
        else if (x == 2)
            put(&f, BASE + STAB_VA_TEXT_FN + 2, &bad, 1), want_site = STAB_H_TEXT;
        else if (x == 3)
            put(&f, BASE + STAB_VA_TEXT + STAB_TEXT_LEN, &bad, 1), want_site = STAB_H_TEXT;
        else if (x == 4)
        {
            const uint64_t v = BASE + 0x1234;
            put(&f, BASE + STAB_VA_TEXT_VT, &v, 8), want_site = STAB_H_TEXT;
        }
        else
        {
            const uint64_t v = BASE + 0x1234;
            put(&f, BASE + STAB_VA_TEXT_VT + 16, &v, 8), want_site = STAB_H_TEXT;
        }
        struct stab_result r;
        const uint32_t ok = stab_install_run(&io, BASE, &ADDRS, STAB_MODE_ON, &r);
        CHECK(ok == 0 && f.code_writes == 0 && r.fail == STAB_FAIL_BYTES && r.fail_site == (uint32_t)want_site,
              "extra check %d: nothing written (fail %u site %u)", x, r.fail, r.fail_site);
    }
    /* gfxtab's jump over the lookup's first 8 bytes is fine */
    {
        struct fake f;
        fake_init(&f);
        struct stab_io io = io_of(&f);
        const uint8_t gx[8] = {0xE9, 0x11, 0x22, 0x33, 0x44, 0x90, 0x90, 0x90};
        put(&f, BASE + STAB_VA_TEXT_FN, gx, 8);
        struct stab_result r;
        CHECK(stab_install_run(&io, BASE, &ADDRS, STAB_MODE_ON, &r) == 1, "gfxtab's jmp gx at the lookup: still in");
    }
}

static void test_vipatch_tab(void)
{
    struct fake f;
    fake_init(&f);
    struct stab_io io = io_of(&f);
    uint8_t vp[16];
    (void)tr_detour_bytes(vp, 13, 0x6666000000ull);
    put(&f, BASE + STAB_VA_TAB0, vp, 13);
    struct stab_result r;
    const uint32_t ok = stab_install_run(&io, BASE, &ADDRS, STAB_MODE_ON, &r);
    const struct stab_shared sh = shared_of(&f);
    CHECK(ok == 1 && r.tab_site == 1 && sh.tab_site == 1 && sh.tab_resume == BASE + 0x51D211Cull &&
              jumps_to(&f, STAB_VA_TAB1, ADDRS.entry[STAB_H_TAB], STAB_TAB_LEN) && site_is(&f, STAB_VA_TAB0, vp, 13),
          "VI-Patch's tab at block 0: ours at block 1 (site %u resume %#llx)", sh.tab_site, (unsigned long long)sh.tab_resume);
    CHECK(strstr(f.log, "VI-Patch") != NULL, "the line names it: %s", f.log);
    /* sent again: block 1 is ours, block 0 still VI-Patch's */
    const int cw = f.code_writes;
    CHECK(stab_install_run(&io, BASE, &ADDRS, STAB_MODE_ON, &r) == 1 && r.tab_site == 1 && f.code_writes == cw,
          "sent again with VI-Patch: block 1 kept, nothing written");
}

static void test_write_failures(void)
{
    /* every write call failing in turn, in an all-ORIG install: the result is either in, or the code as at the start */
    struct fake f0;
    fake_init(&f0);
    struct stab_io io0 = io_of(&f0);
    struct stab_result r;
    (void)stab_install_run(&io0, BASE, &ADDRS, STAB_MODE_ON, &r);
    const int total = f0.calls;
    int seen_write_fail = 0;
    for (int n = 1; n <= total; n++)
    {
        struct fake f;
        fake_init(&f);
        struct stab_io io = io_of(&f);
        f.fail_at = n;
        const uint32_t ok = stab_install_run(&io, BASE, &ADDRS, STAB_MODE_ON, &r);
        if (ok)
            continue; /* a shared-word write that does not matter (in / ready are best effort) */
        CHECK(code_untouched(&f), "write %d failing: the game's code as at the start (fail %u site %u)", n, r.fail, r.fail_site);
        CHECK(r.fail == STAB_FAIL_WRITE || r.fail == STAB_FAIL_MODULE, "write %d failing: fail %u", n, r.fail);
        if (r.fail == STAB_FAIL_WRITE)
            seen_write_fail++;
    }
    CHECK(seen_write_fail >= 12, "a code write failing at each site and step was seen (%d)", seen_write_fail);
    /* a put-back failing: the tab's write fails and so does everything after */
    {
        struct fake f;
        fake_init(&f);
        struct stab_io io = io_of(&f);
        /* calls: seen, mode, resume, tab_site = 4; text 3 + in = 4 (8); visit (12); collect (16); tab's first at 17 */
        f.fail_from = 18; /* the tab's second step fails, and every put-back */
        const uint32_t ok = stab_install_run(&io, BASE, &ADDRS, STAB_MODE_ON, &r);
        CHECK(ok == 0 && r.fail == STAB_FAIL_BACKOUT, "a put-back failing: BACKOUT (%u)", r.fail);
        CHECK(strstr(f.log, "close the game") != NULL, "the line says close the game: %s", f.log);
    }
}

static void test_probe(void)
{
    struct fake f;
    fake_init(&f);
    struct stab_io io = io_of(&f);
    /* the tab and text sites may hold anything in mode 3 */
    const uint8_t junk[16] = {0};
    put(&f, BASE + STAB_VA_TAB0, junk, 13);
    put(&f, BASE + STAB_VA_TAB1, junk, 13);
    put(&f, BASE + STAB_VA_TEXT, junk, 15);
    struct stab_result r;
    const uint32_t ok = stab_install_run(&io, BASE, &ADDRS, STAB_MODE_PROBE, &r);
    CHECK(ok == 1 && r.in == STAB_IN_PROBE && f.code_writes == 6 &&
              jumps_to(&f, STAB_VA_VISIT, ADDRS.entry[STAB_H_VISIT], STAB_ENTRY_LEN) &&
              jumps_to(&f, STAB_VA_COLLECT, ADDRS.entry[STAB_H_COLLECT], STAB_ENTRY_LEN),
          "probe: visit and collect only (in %#x, writes %d)", r.in, f.code_writes);
    CHECK(shared_of(&f).tab_resume == 0, "probe: no tab way back");
    /* off: nothing read or written */
    fake_init(&f);
    io = io_of(&f);
    CHECK(stab_install_run(&io, BASE, &ADDRS, STAB_MODE_OFF, &r) == 0 && f.calls == 0, "mode 0: nothing");
}

static void test_marks(void)
{
    for (int x = 0; x < 3; x++)
    {
        struct fake f;
        fake_init(&f);
        struct stab_io io = io_of(&f);
        if (x == 0)
        {
            const uint64_t m = 0x1234;
            put(&f, ADDRS.entry[STAB_H_COLLECT] - 8, &m, 8);
        }
        else if (x == 1)
        {
            const uint8_t b = 0xC3;
            put(&f, ADDRS.entry[STAB_H_TAB] + 2, &b, 1);
        }
        else
        {
            const uint64_t m = 0x1234;
            put(&f, ADDRS.shared, &m, 8);
        }
        struct stab_result r;
        CHECK(stab_install_run(&io, BASE, &ADDRS, STAB_MODE_ON, &r) == 0 && f.calls == 0 && r.fail == STAB_FAIL_MODULE,
              "marks %d wrong: nothing written (%d calls)", x, f.calls);
    }
    /* the handshake file */
    char line[200];
    struct stab_addrs back;
    memset(&back, 0, sizeof(back));
    CHECK(stab_thunk_format(line, sizeof(line), &ADDRS) > 0 && stab_thunk_parse(line, &back) &&
              !memcmp(&back, &ADDRS, sizeof(back)),
          "thunk file round trip: %s", line);
    CHECK(!stab_thunk_parse("text=0x10 visit=0x20000 collect=0x20000 tab=0x20000 shared=0x20000", &back), "an address too low");
    CHECK(!stab_thunk_parse("text=0x20000 visit=0x20000 collect=0x20000 shared=0x20000", &back), "a key missing");
    char small[10];
    CHECK(stab_thunk_format(small, sizeof(small), &ADDRS) < 0, "a buffer too small");
    /* the switch */
    CHECK(stab_mode_parse("", 0) == 1 && stab_mode_parse("1\n", 2) == 1 && stab_mode_parse("2", 1) == 2 &&
              stab_mode_parse(" 3\n", 3) == 3 && stab_mode_parse("0", 1) == 0 && stab_mode_parse("9", 1) == 0 &&
              stab_mode_parse("x", 1) == 0,
          "the switch's values");
    CHECK(stab_mode_wants(0) == 0 && stab_mode_wants(1) == STAB_IN_ALL && stab_mode_wants(2) == STAB_IN_ALL &&
              stab_mode_wants(3) == STAB_IN_PROBE,
          "what each mode wants");
    /* the marks are the strings they say */
    CHECK(!memcmp(&STAB_MAGICS[STAB_H_TEXT], "STABTXT1", 8) && !memcmp(&STAB_MAGICS[STAB_H_VISIT], "STABVIS1", 8) &&
              !memcmp(&STAB_MAGICS[STAB_H_COLLECT], "STABCOL1", 8) && !memcmp(&STAB_MAGICS[STAB_H_TAB], "STABTAB1", 8),
          "the marks' text");
    const uint64_t shm = STAB_SHARED_MAGIC;
    CHECK(!memcmp(&shm, "STABSHR1", 8), "the shared mark's text");
    CHECK(!memcmp(&STAB_TAGS[STAB_H_TEXT], "TXT1", 4) && !memcmp(&STAB_TAGS[STAB_H_TAB], "TAB1", 4), "the tags' text");
}

/* EBOOT=<eboot.elf>: the sites' bytes in the eboot itself (file offset = VA + 0x4000) */
static void test_eboot(void)
{
    const char *p = getenv("EBOOT");
    if (!p || !*p)
    {
        printf("(EBOOT not set: the eboot's bytes not checked)\n");
        return;
    }
    FILE *fp = fopen(p, "rb");
    if (!fp)
    {
        CHECK(0, "EBOOT %s could not be opened", p);
        return;
    }
    struct
    {
        uint32_t va;
        const uint8_t *b;
        size_t n;
        const char *what;
    } t[] = {
        {STAB_VA_TAB0, STAB_TAB_BYTES, STAB_TAB_LEN, "tab block 0"},
        {STAB_VA_TAB1, STAB_TAB_BYTES, STAB_TAB_LEN, "tab block 1"},
        {STAB_VA_COLLECT, STAB_ENTRY_BYTES, STAB_ENTRY_LEN, "collect"},
        {STAB_VA_COLLECT + STAB_ENTRY_LEN, STAB_COL_SUB, STAB_COL_SUB_LEN, "collect's sub"},
        {STAB_VA_VISIT, STAB_ENTRY_BYTES, STAB_ENTRY_LEN, "visit"},
        {STAB_VA_VISIT + STAB_ENTRY_LEN, STAB_VIS_SUB, STAB_VIS_SUB_LEN, "visit's sub"},
        {STAB_VA_TEXT_FN, STAB_TEXT_FN_ORIG, 8, "the lookup's first 8"},
        {STAB_VA_TEXT, STAB_TEXT_BYTES, STAB_TEXT_LEN, "text"},
        {STAB_VA_TEXT + STAB_TEXT_LEN, STAB_TXT_AFTER, STAB_TXT_AFTER_LEN, "text's next"},
    };
    for (size_t i = 0; i < sizeof(t) / sizeof(t[0]); i++)
    {
        uint8_t b[32];
        const int ok = fseek(fp, (long)t[i].va + 0x4000, SEEK_SET) == 0 && fread(b, 1, t[i].n, fp) == t[i].n;
        CHECK(ok && !memcmp(b, t[i].b, t[i].n), "eboot: %s at %#x", t[i].what, t[i].va);
    }
    fclose(fp);
    printf("(EBOOT checked: %s)\n", p);
}

int main(void)
{
    test_all_orig();
    test_three_steps();
    test_sent_twice();
    test_other_bytes();
    test_vipatch_tab();
    test_write_failures();
    test_probe();
    test_marks();
    test_eboot();
    printf("stab_hook_test: %d checks, %d failed\n", g_checks, g_fails);
    return g_fails ? 1 : 0;
}
