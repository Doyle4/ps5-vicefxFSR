/* Host test for cave_layout.h (v0.6): where frame generation's three pieces go in the game's text padding; and for
 * cave.inc by code memory's mode (VI-Patch step 2, test_step2): OFF as step 1, TRIAL, PROVEN, the fallback.
 *   bash native/one/tests/run_cave_layout_test.sh */
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>

#include "../cave_layout.h"
#include "../seriess_build.h" /* SS_PREF, SS_LEN */
#include "../ssk_build.h"     /* F4z3: SSK_PREF, SSK_LEN */

static int g_fail;
#define CHECK(c, ...)                                                                                                   \
    do {                                                                                                               \
        if (!(c)) {                                                                                                    \
            g_fail++;                                                                                                  \
            printf("FAIL %s:%d: ", __FILE__, __LINE__);                                                                \
            printf(__VA_ARGS__);                                                                                       \
            printf("\n");                                                                                              \
        }                                                                                                              \
    } while (0)

static uint8_t area[CL_HI - CL_LO];
#define REGHOOK_LEN 3877u
#define THREAD_LEN 2068u
#define STUBS_LEN 53u

static void fill(uint32_t va, uint32_t len, uint8_t v) {
    for (uint32_t x = va; x < va + len; x++)
        if (x >= CL_LO && x < CL_HI) /* "First person" starts at 0x8f692e0, below the area */
            area[x - CL_LO] = v;
}
static void pieces(struct cl_piece *p) {
    p[0] = (struct cl_piece){"reghook", 0x8f6a000u, REGHOOK_LEN, 0};
    p[1] = (struct cl_piece){"threadblob", 0x8f6b000u, THREAD_LEN, 0};
    p[2] = (struct cl_piece){"stubs", 0x8f6af80u, STUBS_LEN, 0};
}
static int overlaps(uint32_t a, uint32_t al, uint32_t b, uint32_t bl) { return a < b + bl && b < a + al; }
/* every piece inside the area, clear of the others, clear of [va, va+len) by the margin */
static void check_clear(const struct cl_piece *p, uint32_t va, uint32_t len, const char *what) {
    for (int k = 0; k < 3; k++) {
        CHECK(p[k].va >= CL_LO && p[k].va + p[k].len <= CL_HI, "%s inside the area (%#x)", p[k].name, p[k].va);
        CHECK(!overlaps(p[k].va, p[k].len, va - CL_MARGIN, len + 2 * CL_MARGIN), "%s at %#x clear of %s",
              p[k].name, p[k].va, what);
        for (int q = 0; q < k; q++)
            CHECK(!overlaps(p[k].va, p[k].len, p[q].va, p[q].len), "%s and %s do not overlap", p[k].name, p[q].name);
    }
}
/* VI-Patch's five pieces with their bytes (non-zero, with a zero-data tail in the Weather fix) */
static void vipatch_all(void) {
    for (size_t k = 0; k < CL_NKNOWN; k++)
        fill(CL_KNOWN[k].va, CL_KNOWN[k].len, 0x90);
    fill(0x8f6a400u + 440u, 506u - 440u, 0); /* its data at the end reads zero until the game writes it */
}

/* ---- VI-Patch step 2 (THIET-KE-VIPATCH-STEP2.md 4.1): cave.inc itself, by code memory's mode, on a fake padding ----
 * What ps5fg.c and user_patches.inc give cave.inc, as stubs: the written ranges, the PS Patch System's lines (all of
 * its file's, and the ones it writes at this launch), the optional pieces' switches and our blobs' sizes. */
#define VA_STUB 0x8f6af80u
#define VA_STUB_PSSR 0x8f6afa0u
#define STUB_LEN 21u
static char g_log[1 << 14];
static void out(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
static void out(const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    const size_t n = strlen(g_log);
    vsnprintf(g_log + n, sizeof(g_log) - n, fmt, ap);
    va_end(ap);
}
static uint8_t g_pad[CL_HI - CL_LO]; /* the game's padding; base: where the game's VA 0 would be */
#define BASE ((uintptr_t)0x10000000u)
static int rd(pid_t pid, uintptr_t addr, void *dst, size_t n) {
    (void)pid;
    if (addr < BASE + CL_LO || addr + n > BASE + CL_HI)
        return -1;
    memcpy(dst, g_pad + (addr - BASE - CL_LO), n);
    return 0;
}
static struct cl_range g_w[64], g_p[64], g_o[64]; /* written; the PS Patch System's file; the ones it writes now */
static int g_nw, g_np, g_no;
static int t_ranges(const struct cl_range *r, int nr, uint32_t *va, uint32_t *len, int cap) {
    int n = 0;
    for (int i = 0; i < nr && n < cap; i++)
        va[n] = r[i].va, len[n] = r[i].len, n++;
    return n;
}
static int up_written_ranges(uint32_t *va, uint32_t *len, int cap, uint32_t lo, uint32_t hi) {
    (void)lo, (void)hi;
    return t_ranges(g_w, g_nw, va, len, cap);
}
static int up_psp_padding_ranges(uint32_t *va, uint32_t *len, int cap, uint32_t lo, uint32_t hi, int only_on) {
    (void)lo, (void)hi;
    return only_on ? t_ranges(g_o, g_no, va, len, cap) : t_ranges(g_p, g_np, va, len, cap);
}
static void up_psp_on_names(char *o, size_t cap, uint32_t lo, uint32_t hi) {
    (void)lo, (void)hi;
    snprintf(o, cap, "the switched-on ones");
}
static int g_want; /* the Graphics tab, the probe and the Series X key test switched on */
static int gt_wanted(void) { return g_want; }
static int gpb_wanted(void) { return g_want; }
static int gp_model(int64_t *mib) { *mib = 12800; return 1; }
static int ss_keyx_wanted(int model) { (void)model; return g_want; }
unsigned one_reghook_len(void);
unsigned one_reghook_len(void) { return REGHOOK_LEN; }
unsigned one_threadblob_len(void);
unsigned one_threadblob_len(void) { return THREAD_LEN; }
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function" /* cave.inc's helpers the payload's other parts call */
#include "../cave.inc"
#pragma GCC diagnostic pop

/* step 1's rule (cave.inc before step 2), written out: the three pieces around the padding's bytes, the written
 * ranges and the PS Patch System's lines (all of them, else the switched-on ones, else refused), then the optional
 * pieces each around all the others. The places, 0 = none. */
struct s1 {
    int ok;
    uint32_t va[3], gt, gpb, ss, ssk;
};
static struct s1 step1(void) {
    struct s1 r = {0};
    static struct cl_range x[CL_MAX_EXTRA];
    static uint8_t a[CL_HI - CL_LO];
    memcpy(a, g_pad, sizeof(a));
    const uint8_t pad = cl_pad_byte(a);
    int ne = cl_known_present(a, pad, x, (int)CL_NKNOWN, NULL);
    for (int i = 0; i < g_nw; i++)
        x[ne++] = g_w[i];
    struct cl_piece p[3] = {{"hook", 0x8f6a000u, REGHOOK_LEN, 0}, {"loader", 0x8f6b000u, THREAD_LEN, 0},
                            {"counters", VA_STUB, CL_STUBS_LEN, 0}};
    for (int i = 0; i < g_np; i++)
        x[ne + i] = g_p[i];
    int bad = cl_place(a, pad, x, ne + g_np, p, 3), clear = g_np > 0;
    if (bad >= 0 && g_np) {
        clear = 0;
        for (int i = 0; i < g_no; i++)
            x[ne + i] = g_o[i];
        bad = cl_place(a, pad, x, ne + g_no, p, 3);
    }
    if (bad >= 0)
        return r;
    r.ok = 1;
    for (int k = 0; k < 3; k++)
        r.va[k] = p[k].va;
    const int n2 = ne + (clear ? g_np : g_no);
    struct cl_piece q[6] = {p[0], p[1], p[2]};
    struct cl_piece gt = {"tab", GT_PREF, GT_LEN, 0}, gp = {"probe", GPB_PREF, GPB_LEN, 0}, ss = {"ss", SS_PREF, SS_LEN, 0},
                    kp = {"ssk", SSK_PREF, SSK_LEN, 0};
    if (cl_place_one_more(a, pad, x, n2, q, 3, &gt))
        r.gt = gt.va;
    int nq = 3;
    if (r.gt)
        q[nq++] = gt;
    if (cl_place_one_more(a, pad, x, n2, q, nq, &gp))
        r.gpb = gp.va;
    nq = 3;
    if (r.gt && g_want)
        q[nq++] = gt;
    if (r.gpb && g_want)
        q[nq++] = gp;
    if (cl_place_one_more(a, pad, x, n2, q, nq, &ss))
        r.ss = ss.va;
    else if (clear && g_no < g_np) {
        for (int i = 0; i < g_no; i++)
            x[ne + i] = g_o[i];
        ss.va = 0;
        if (cl_place_one_more(a, pad, x, ne + g_no, q, nq, &ss))
            r.ss = ss.va;
    }
    if (r.ss && g_want) {
        q[nq++] = (struct cl_piece){"ss", r.ss, SS_LEN, r.ss};
        for (int pass = 0; pass < 2 && !r.ssk; pass++) {
            const int nl = pass ? g_no : g_np;
            if (pass && g_no >= g_np)
                break;
            for (int i = 0; i < nl; i++)
                x[ne + i] = pass ? g_o[i] : g_p[i];
            kp.va = 0;
            if (cl_place_one_more(a, pad, x, ne + nl, q, nq, &kp))
                r.ssk = kp.va;
        }
    }
    return r;
}

/* VI-Patch v1.9.5's nine cave entries (vp_room_test.c) and three built-in rows' code (the Story Mode Weather Fix,
 * Field of view, the FPS counter) */
static const struct cl_range E2[9][6] = {
    {{0x8f692e0u, 156u}},
    {{0x8f69580u, 378u}, {0x8f69800u, 893u}, {0x8f6a000u, 501u}, {0x8f6a39eu, 88u}, {0x8f6ae00u, 109u}},
    {{0x8f69700u, 233u}, {0x8f6ac00u, 286u}, {0x8f69b80u, 1127u}},
    {{0x8f6a220u, 76u}},
    {{0x8f6b000u, 945u}},
    {{0x8f6a600u, 512u}, {0x8f6a800u, 308u}, {0x8f6bc00u, 458u}},
    {{0x8f6bf00u, 90u}},
    {{0x8f6ab60u, 59u}},
    {{0x8f6aba0u, 26u}},
};
static const struct cl_range B2[3] = {{0x8f6a400u, 440u}, {0x8f6a270u, 302u}, {0x8f6bfa8u, 80u}};
static void put(struct cl_range r, uint8_t v) {
    for (uint32_t x = r.va; x < r.va + r.len; x++)
        if (x >= CL_LO && x < CL_HI)
            g_pad[x - CL_LO] = (uint8_t)(v ^ (x & 7)); /* never all one byte: no run reads as padding */
}
/* scenario s: the built-in rows bi, the entries in set written; the others' lines in the PS Patch System's file
 * (psp 1: none switched on; 2: the odd entries' switched on) */
static void scenario(int want, unsigned bi, unsigned set, int psp) {
    g_want = want;
    memset(g_pad, 0, sizeof(g_pad));
    g_nw = g_np = g_no = 0;
    for (int b = 0; b < 3; b++)
        if (bi & (1u << b))
            put(B2[b], 0x90), g_w[g_nw++] = B2[b];
    for (int e = 0; e < 9; e++)
        for (int i = 0; i < 6 && E2[e][i].len; i++)
            if (set & (1u << e))
                put(E2[e][i], 0x48), g_w[g_nw++] = E2[e][i];
            else if (psp) {
                g_p[g_np++] = E2[e][i];
                if (psp == 2 && (e & 1))
                    g_o[g_no++] = E2[e][i];
            }
}
static int g_pid2 = 1000;
static int compute(int mode) {
    g_codemem_mode = mode;
    g_codemem_why[0] = 0;
    g_log[0] = 0;
    return one_cave_compute(++g_pid2, BASE);
}
static int clear_of(uint32_t va, uint32_t len, const struct cl_range *r, int n) {
    for (int i = 0; i < n; i++)
        if (overlaps(va, len, r[i].va - CL_MARGIN, r[i].len + 2 * CL_MARGIN))
            return 0;
    return 1;
}
/* the optional pieces cave.inc placed, written into the padding (as gfxtab.inc, gfxprobe.inc and seriess.inc do
 * before frame generation's code goes in), with the first stage's bytes */
static void write_ours(void) {
    if (g_gt_va && gt_wanted())
        put((struct cl_range){g_gt_va, GT_LEN}, 0x31);
    if (g_gpb_va && gpb_wanted())
        put((struct cl_range){g_gpb_va, GPB_LEN}, 0x32);
    if (g_ss_va && g_want) /* the Series S settings: written on the models that want them (seriess.inc) */
        put((struct cl_range){g_ss_va, SS_LEN}, 0x33);
    if (g_ssk_va && g_want)
        put((struct cl_range){g_ssk_va, SSK_LEN}, 0x34);
    if (g_cl[3].va)
        put((struct cl_range){g_cl[3].va, g_cl[3].len}, 0x35);
}
/* a place clear of everything written, of what the placement kept clear and of our other pieces */
static int fb_clear(uint32_t va, uint32_t len) {
    if (va < CL_LO || va + len > CL_HI)
        return 0;
    for (uint32_t x = va; x < va + len; x++)
        if (g_pad[x - CL_LO] != g_cl_pad)
            return 0;
    return clear_of(va, len, g_cl_x, g_cl_nx) && !overlaps(va, len, g_cl[2].va, g_cl[2].len) &&
           !overlaps(va, len, g_cl[3].va, g_cl[3].len);
}

static void test_step2(void) {
    /* 1. mode OFF is step 1, place for place, over 24,576 layouts: the nine entries, the built-in rows' code, the PS
     * Patch System's lines (none, all off, some on), the optional pieces' switches off and on */
    int same = 0, n = 0, placed = 0;
    for (int want = 0; want < 2; want++)
        for (unsigned bi = 0; bi < 8; bi++)
            for (unsigned set = 0; set < 512u; set++)
                for (int psp = 0; psp < 3; psp++) {
                    scenario(want, bi, set, psp);
                    const struct s1 r = step1();
                    const int ok = compute(VP_CM_OFF);
                    n++;
                    placed += ok;
                    same += ok == r.ok && g_codemem_mode == VP_CM_OFF && g_cl[3].va == 0 && g_cl[3].len == 0 &&
                            (!ok || (g_cl[0].va == r.va[0] && g_cl[1].va == r.va[1] && g_cl[2].va == r.va[2] &&
                                     g_gt_va == r.gt && g_gpb_va == r.gpb && g_ss_va == r.ss && g_ssk_va == r.ssk &&
                                     !strstr(g_log, "first stage")));
                }
    printf("step 2, mode OFF: %d of %d layouts as step 1 (%d placed)\n", same, n, placed);
    CHECK(same == n && placed > 2000, "mode OFF differs from step 1 in %d of %d layouts", n - same, n);

    /* 2. mode TRIAL: step 1's three where step 1 puts them, the first stage around them, clear of the PS Patch
     * System's lines kept clear; the fallback puts the launch hook and the module loader back at those places once
     * the optional pieces and the stage are written. With no room for the stage, code memory is off at this launch. */
    int kept = 0, down = 0, none = 0, bad2 = 0, fb_same = 0;
    for (unsigned bi = 0; bi < 8; bi++)
        for (unsigned set = 0; set < 512u; set++)
            for (int psp = 0; psp < 3; psp++) {
                scenario(1, bi, set, psp);
                const struct s1 r = step1();
                const int ok = compute(VP_CM_TRIAL);
                if (!ok) {
                    none++;
                    bad2 += r.ok; /* step 1 would have started: never */
                    continue;
                }
                if (g_codemem_mode == VP_CM_OFF) {
                    down++;
                    bad2 += !r.ok || g_cl[0].va != r.va[0] || g_cl[1].va != r.va[1] || g_cl[3].va || !g_codemem_why[0];
                    continue;
                }
                kept++;
                int good = r.ok && g_cl[0].va == r.va[0] && g_cl[1].va == r.va[1] && g_cl[2].va == r.va[2] &&
                           g_cl[3].va >= CL_LO && g_cl[3].va + g_cl[3].len <= CL_HI && g_cl[3].len == ONE_STAGE_LEN &&
                           clear_of(g_cl[3].va, g_cl[3].len, g_w, g_nw) && clear_of(g_cl[3].va, g_cl[3].len, g_o, g_no);
                for (int k = 0; k < 3; k++)
                    good &= !overlaps(g_cl[3].va, g_cl[3].len, g_cl[k].va, g_cl[k].len);
                bad2 += !good;
                write_ours();
                const uintptr_t h = one_cave_fallback(g_pid2, BASE);
                fb_same += h == BASE + r.va[0] && g_cl[0].va == r.va[0] && g_cl[1].va == r.va[1] &&
                           one_cave_reghook(g_pid2, BASE) == BASE + r.va[0] &&
                           one_cave_thread(g_pid2, BASE) == BASE + r.va[1] && one_cave_fallback(g_pid2, BASE) == h;
            }
    printf("step 2, mode TRIAL: %d layouts keep the trial, %d without code memory (no room for the stage), %d no room "
           "(as step 1); the fallback at step 1's places in %d\n",
           kept, down, none, fb_same);
    CHECK(bad2 == 0, "mode TRIAL: %d layouts wrong", bad2);
    CHECK(kept > 1000 && fb_same == kept, "mode TRIAL: the fallback at step 1's places in %d of %d", fb_same, kept);

    /* 3. mode PROVEN: the counters and the stage only (never fewer launches than step 1); code memory's block gives
     * the module loader; the fallback goes around everything written, the stage included */
    int pk = 0, pnone = 0, pbad = 0, fb_ok = 0, fb_tried = 0;
    for (unsigned bi = 0; bi < 8; bi++)
        for (unsigned set = 0; set < 512u; set++)
            for (int psp = 0; psp < 3; psp++) {
                scenario(1, bi, set, psp);
                const struct s1 r = step1();
                const int ok = compute(VP_CM_PROVEN);
                if (!ok) {
                    pnone++;
                    pbad += r.ok;
                    continue;
                }
                if (g_codemem_mode != VP_CM_PROVEN) {
                    pbad++; /* the counters and the stage always fit where step 1's three do */
                    continue;
                }
                pk++;
                pbad += g_cl[0].va || g_cl[1].va || g_cl[0].len || g_cl[1].len || !g_cl[3].va ||
                        !clear_of(g_cl[3].va, g_cl[3].len, g_w, g_nw) || !clear_of(g_cl[3].va, g_cl[3].len, g_o, g_no) ||
                        overlaps(g_cl[3].va, g_cl[3].len, g_cl[2].va, g_cl[2].len) ||
                        one_cave_reghook(g_pid2, BASE) != 0 || one_cave_stage(g_pid2, BASE) != BASE + g_cl[3].va;
                g_codemem_block = 0x20000000u;
                pbad += one_cave_thread(g_pid2, BASE) != 0x20000000u + 0x1000u;
                g_codemem_block = 0;
                pbad += one_cave_thread(g_pid2, BASE) != 0; /* no place for the module loader in the padding */
                write_ours();
                fb_tried++;
                const uintptr_t h = one_cave_fallback(g_pid2, BASE);
                if (h) {
                    fb_ok++;
                    pbad += h != BASE + g_cl[0].va || !fb_clear(g_cl[0].va, g_cl[0].len) ||
                            !fb_clear(g_cl[1].va, g_cl[1].len) ||
                            overlaps(g_cl[0].va, g_cl[0].len, g_cl[1].va, g_cl[1].len) ||
                            g_cl[0].len != REGHOOK_LEN || g_cl[1].len != THREAD_LEN ||
                            one_cave_thread(g_pid2, BASE) != BASE + g_cl[1].va;
                } else
                    pbad += g_cl[0].va || g_cl[1].va || !strstr(g_log, "NO ROOM");
            }
    printf("step 2, mode PROVEN: %d layouts placed, %d no room; the fallback found room in %d of %d\n", pk, pnone, fb_ok,
           fb_tried);
    CHECK(pbad == 0, "mode PROVEN: %d layouts wrong", pbad);
    CHECK(pk > kept, "mode PROVEN places more layouts than TRIAL (%d, %d)", pk, kept);

    /* 4. a fresh game: TRIAL keeps step 1's places and puts the stage at the bottom; PROVEN puts the stage at its
     * usual place; its fallback keeps the launch hook's usual place and moves the module loader off the stage */
    scenario(0, 0, 0, 0);
    CHECK(compute(VP_CM_TRIAL) && g_codemem_mode == VP_CM_TRIAL && g_cl[0].va == 0x8f6a000u && g_cl[1].va == 0x8f6b000u &&
              g_cl[2].va == VA_STUB && g_cl[3].va == CL_LO && one_cave_stage(g_pid2, BASE) == BASE + CL_LO &&
              strstr(g_log, "code area: the first stage at 0x8f69300..0x8f69600 (moved: its usual place is taken)\n"),
          "fresh, TRIAL: %#x %#x %#x %#x\n%s", g_cl[0].va, g_cl[1].va, g_cl[2].va, g_cl[3].va, g_log);
    scenario(0, 0, 0, 0);
    CHECK(compute(VP_CM_PROVEN) && g_cl[3].va == VP_PREF_STAGE && g_cl[2].va == VA_STUB && !g_cl[0].va && !g_cl[1].va &&
              strstr(g_log, "code area: the first stage at 0x8f6b400..0x8f6b700 (its usual place)\n"),
          "fresh, PROVEN: stage %#x\n%s", g_cl[3].va, g_log);
    write_ours();
    g_log[0] = 0;
    const uintptr_t h = one_cave_fallback(g_pid2, BASE);
    printf("step 2, fresh game, PROVEN, the fallback: launch hook %#x, module loader %#x\n", g_cl[0].va, g_cl[1].va);
    CHECK(h == BASE + 0x8f6a000u && g_cl[1].va && fb_clear(g_cl[1].va, THREAD_LEN) &&
              strstr(g_log, "code area: the launch hook (m2inj) at 0x8f6a000..0x8f6af25 (its usual place), code memory "
                            "not used at this launch\n"),
          "fresh, PROVEN, the fallback: %#lx %#x\n%s", (unsigned long)h, g_cl[1].va, g_log);
    /* mode OFF: no stage, so no fallback */
    scenario(0, 0, 0, 0);
    CHECK(compute(VP_CM_OFF) && one_cave_stage(g_pid2, BASE) == 0 && one_cave_fallback(g_pid2, BASE) == 0 &&
              one_cave_reghook(g_pid2, BASE) == BASE + 0x8f6a000u,
          "OFF: no stage, no fallback");

    /* 5. room for step 1's three exactly: no room for the stage, so TRIAL runs as step 1 (code memory off at this
     * launch, the reason given); PROVEN places the counters and the stage, and its fallback finds no room for the
     * module loader (the stage is on its place) */
    {
        const struct cl_range lo = {CL_LO, 0x8f6a000u - CL_MARGIN - CL_LO},
                              hi = {0x8f6b000u + THREAD_LEN + CL_MARGIN, CL_HI - (0x8f6b000u + THREAD_LEN + CL_MARGIN)};
        scenario(0, 0, 0, 0);
        put(lo, 0x48), put(hi, 0x48);
        g_w[0] = lo, g_w[1] = hi, g_nw = 2;
        CHECK(compute(VP_CM_TRIAL) && g_codemem_mode == VP_CM_OFF && g_cl[0].va == 0x8f6a000u && g_cl[1].va == 0x8f6b000u &&
                  g_cl[3].va == 0 && !strcmp(one_codemem_why(), "no room for the first stage (768 bytes) in the code "
                                                                 "padding at this launch") &&
                  strstr(g_log, "code area: no room for frame generation's first stage (768 bytes) between the other "
                                "patches in the game's code padding: code memory is not used at this launch"),
              "step 1's room only, TRIAL: mode %d why '%s'\n%s", g_codemem_mode, one_codemem_why(), g_log);
        scenario(0, 0, 0, 0);
        put(lo, 0x48), put(hi, 0x48);
        g_w[0] = lo, g_w[1] = hi, g_nw = 2;
        CHECK(compute(VP_CM_PROVEN) && g_codemem_mode == VP_CM_PROVEN && g_cl[3].va == VP_PREF_STAGE,
              "step 1's room only, PROVEN: stage %#x", g_cl[3].va);
        write_ours();
        g_log[0] = 0;
        CHECK(one_cave_fallback(g_pid2, BASE) == 0 && !g_cl[0].va && !g_cl[1].va &&
                  strstr(g_log, "code area: NO ROOM for frame generation's module loader (2068 bytes) beside the patches "
                                "and the first stage"),
              "step 1's room only, PROVEN, the fallback: no room\n%s", g_log);
        CHECK(one_cave_reghook(g_pid2, BASE) == 0 && one_cave_thread(g_pid2, BASE) == 0, "no places after it");
    }

    /* 6. the first stage clear of the PS Patch System's lines: a line on the stage's usual place moves it; switched
     * on and with no room around all lines, it still stays clear of that one */
    {
        scenario(0, 0, 0, 0);
        g_p[0] = (struct cl_range){0x8f6b480u, 64u}, g_np = 1;
        CHECK(compute(VP_CM_PROVEN) && g_cl[3].va && g_cl[3].va != VP_PREF_STAGE &&
                  clear_of(g_cl[3].va, g_cl[3].len, g_p, g_np),
              "a line on the stage's place: stage at %#x", g_cl[3].va);
        /* every line of the file: only a hole of 1,000 bytes outside them, one switched-on line in the hole */
        scenario(0, 0, 0, 0);
        const struct cl_range a = {CL_LO, 0x8f6b000u - CL_LO}, b = {0x8f6b000u + 1000u, CL_HI - 0x8f6b000u - 1000u};
        g_p[0] = a, g_p[1] = b, g_p[2] = (struct cl_range){0x8f6b200u, 16u}, g_np = 3;
        g_o[0] = g_p[2], g_no = 1;
        CHECK(compute(VP_CM_PROVEN) && g_cl[3].va && clear_of(g_cl[3].va, g_cl[3].len, g_o, g_no) &&
                  clear_of(g_cl[2].va, g_cl[2].len, g_o, g_no),
              "the switched-on line kept clear: stage at %#x, counters at %#x\n%s", g_cl[3].va, g_cl[2].va, g_log);
    }
}

int main(void) {
    struct cl_piece p[3];
    struct cl_range extra[CL_MAX_EXTRA];
    const char *who[CL_NKNOWN];

    /* 1. a fresh game: everything at its usual place */
    memset(area, 0, sizeof(area));
    pieces(p);
    CHECK(cl_pad_byte(area) == 0, "fresh padding is zero");
    CHECK(cl_place(area, 0, extra, 0, p, 3) < 0, "fresh: all placed");
    CHECK(p[0].va == 0x8f6a000u && p[1].va == 0x8f6b000u && p[2].va == 0x8f6af80u, "fresh: usual places %#x %#x %#x",
          p[0].va, p[1].va, p[2].va);

    /* 2. Blossy's 13.60 Pro: the Weather fix baked in at 0x8f6a400..0x8f6a5b8 - the launch hook moves, the rest stays */
    memset(area, 0, sizeof(area));
    fill(0x8f6a400u, 440u, 0x48);
    int nk = cl_known_present(area, 0, extra, (int)CL_NKNOWN, who);
    CHECK(nk == 1 && extra[0].va == 0x8f6a400u && extra[0].len == 506u, "the Weather fix is known (%d)", nk);
    pieces(p);
    CHECK(cl_place(area, 0, extra, nk, p, 3) < 0, "Weather fix: all placed");
    CHECK(p[0].va != 0x8f6a000u && (p[0].va % CL_ALIGN) == 0, "the launch hook moved to an aligned place (%#x)",
          p[0].va);
    CHECK(p[1].va == 0x8f6b000u && p[2].va == 0x8f6af80u, "loader and counters stay (%#x %#x)", p[1].va, p[2].va);
    check_clear(p, 0x8f6a400u, 506u, "the Weather fix");

    /* 3. every VI-Patch piece (its zero tail included through the known table), no XML: still room */
    memset(area, 0, sizeof(area));
    vipatch_all();
    nk = cl_known_present(area, 0, extra, (int)CL_NKNOWN, who);
    CHECK(nk == (int)CL_NKNOWN, "all VI-Patch pieces known (%d)", nk);
    pieces(p);
    CHECK(cl_place(area, 0, extra, nk, p, 3) < 0, "all VI-Patch: all placed");
    for (size_t k = 0; k < CL_NKNOWN; k++)
        check_clear(p, CL_KNOWN[k].va, CL_KNOWN[k].len, CL_KNOWN[k].who);

    /* 4. the same plus the owner's community XML code patches below the cave, all on: written ranges given as extra */
    {
        static const struct cl_range xml[] = {{0x8f692e0u, 156u}, {0x8f69380u, 126u}, {0x8f69580u, 378u},
                                              {0x8f69700u, 233u}, {0x8f69800u, 893u}, {0x8f69b80u, 1127u}};
        for (size_t i = 0; i < sizeof(xml) / sizeof(xml[0]); i++) {
            fill(xml[i].va, xml[i].len, 0x55);
            extra[nk + (int)i] = xml[i];
        }
        pieces(p);
        const int bad = cl_place(area, 0, extra, nk + 6, p, 3);
        /* free stretches left: ~416 B, ~4640 B (between the Weather fix and Unlock hidden settings) and ~1688 B - the
         * launch hook (3877 B) takes the big one, and the module loader (2068 B) fits nowhere: told, not forced */
        CHECK(bad == 1 && p[1].va == 0 && p[0].va >= 0x8f6a600u, "all VI-Patch + all XML code: no room for the module "
              "loader (bad %d, launch hook at %#x)", bad, p[0].va);
    }

    /* 5. a full area: the first piece has no room */
    memset(area, 0x77, sizeof(area));
    fill(CL_LO, 64, 0); /* a little padding, so 0x77 is not mistaken for it */
    memset(area + 64, 0x77, sizeof(area) - 64);
    pieces(p);
    CHECK(cl_place(area, 0, extra, 0, p, 3) == 0, "full: no room for the first piece");

    /* 6. a repack padded with 0xcc: the padding byte is found, everything at its usual place */
    memset(area, 0xcc, sizeof(area));
    pieces(p);
    CHECK(cl_pad_byte(area) == 0xcc, "0xcc padding found");
    CHECK(cl_place(area, 0xcc, extra, 0, p, 3) < 0 && p[0].va == 0x8f6a000u, "0xcc padding: usual places");

    /* 7. zero data inside a written XML entry: kept clear through its line range, not just its non-zero bytes */
    memset(area, 0, sizeof(area));
    fill(0x8f6a000u, 16u, 0x11); /* an entry at the usual place of the launch hook: 16 code bytes ... */
    struct cl_range one = {0x8f6a000u, 400u}; /* ... and a 384-byte zero table after them, all one line */
    pieces(p);
    CHECK(cl_place(area, 0, &one, 1, p, 3) < 0, "XML with zero data: all placed");
    check_clear(p, one.va, one.len, "the XML entry's whole line");

    /* 8. the Graphics settings tab's code (gfxtab.inc, 303 bytes: the tab copy, the label lookup, the title fallback, usual place 0x8f6b9c0), placed after ours */
    {
        struct cl_piece gt = {"gfxtab", 0x8f6b9c0u, 303u, 0};
        memset(area, 0, sizeof(area)); /* a fresh game: its usual place, ours at theirs */
        pieces(p);
        CHECK(cl_place(area, 0, extra, 0, p, 3) < 0 && cl_place_one_more(area, 0, extra, 0, p, 3, &gt) &&
              gt.va == 0x8f6b9c0u && p[0].va == 0x8f6a000u && p[1].va == 0x8f6b000u, "gfxtab: usual places (%#x)", gt.va);
        /* the owner's Pro: Field of view + the Weather fix written, the PS Patch System file's ranges kept clear -
         * ours move, the tab's code goes where room is left, clear of everything */
        static const struct cl_range pro[] = {{0x8f6a270u, 302u}, {0x8f6a400u, 506u}, {0x8f6bfa8u, 80u},  {0x8f692e0u, 156u},
                                              {0x8f69380u, 126u}, {0x8f69580u, 378u}, {0x8f69700u, 233u}, {0x8f69800u, 893u},
                                              {0x8f69b80u, 1127u}};
        const int npro = (int)(sizeof(pro) / sizeof(pro[0]));
        for (int i = 0; i < 3; i++)
            fill(pro[i].va, pro[i].len, 0x90);
        for (int i = 0; i < npro; i++)
            extra[i] = pro[i];
        pieces(p);
        gt.va = 0;
        const int bad = cl_place(area, 0, extra, npro, p, 3);
        const int ok = bad < 0 && cl_place_one_more(area, 0, extra, npro, p, 3, &gt);
        CHECK(ok, "gfxtab on the Pro's layout: placed (bad %d)", bad);
        CHECK(p[0].va == 0x8f6a640u && p[1].va == 0x8f6b580u && p[2].va == 0x8f69440u,
              "ours where they are without the tab (%#x %#x %#x)", p[0].va, p[1].va, p[2].va);
        for (int i = 0; ok && i < npro; i++)
            CHECK(!overlaps(gt.va, gt.len, pro[i].va - CL_MARGIN, pro[i].len + 2 * CL_MARGIN), "gfxtab at %#x clear of %#x",
                  gt.va, pro[i].va);
        for (int k = 0; ok && k < 3; k++)
            CHECK(!overlaps(gt.va, gt.len, p[k].va - CL_MARGIN, p[k].len + 2 * CL_MARGIN), "gfxtab at %#x clear of %s",
                  gt.va, p[k].name);
        printf("gfxtab on the Pro's layout: %#x..%#x\n", gt.va, gt.va + gt.len);
        /* no room: the tab is left out, ours are placed as before */
        memset(area, 0, sizeof(area));
        fill(CL_LO, 0x8f6a000u - 32u - CL_LO, 0x55);
        fill(0x8f6b000u + THREAD_LEN + 32u, CL_HI - (0x8f6b000u + THREAD_LEN + 32u), 0x55);
        pieces(p);
        gt.va = 0;
        CHECK(cl_place(area, 0, extra, 0, p, 3) < 0 && !cl_place_one_more(area, 0, extra, 0, p, 3, &gt) && gt.va == 0,
              "gfxtab: no room, ours placed");
        /* 8b. the fork owner's base PS5 (2026-12-07 loader log): the Weather fix written, the PS Patch System file's
         * ranges kept clear - ours where that log put them, the tab in the room left */
        static const struct cl_range base27[] = {{0x8f6a400u, 506u}, {0x8f692e0u, 156u}, {0x8f69580u, 378u},
                                                 {0x8f69800u, 893u}, {0x8f6a000u, 501u}, {0x8f6a39eu, 88u},
                                                 {0x8f69700u, 233u}, {0x8f69b80u, 1127u}, {0x8f6a220u, 76u}};
        const int nb = (int)(sizeof(base27) / sizeof(base27[0]));
        memset(area, 0, sizeof(area));
        fill(base27[0].va, base27[0].len, 0x90); /* only the Weather fix is in the area yet */
        for (int i = 0; i < nb; i++)
            extra[i] = base27[i];
        pieces(p);
        gt.va = 0;
        const int bad2 = cl_place(area, 0, extra, nb, p, 3);
        const int ok2 = bad2 < 0 && cl_place_one_more(area, 0, extra, nb, p, 3, &gt);
        CHECK(bad2 < 0 && p[0].va == 0x8f6a640u && p[1].va == 0x8f6b580u && p[2].va == 0x8f693c0u,
              "the base's layout: ours as its log (%#x %#x %#x)", p[0].va, p[1].va, p[2].va);
        CHECK(ok2, "gfxtab on the base's layout: placed");
        for (int i = 0; ok2 && i < nb; i++)
            CHECK(!overlaps(gt.va, gt.len, base27[i].va - CL_MARGIN, base27[i].len + 2 * CL_MARGIN),
                  "gfxtab at %#x clear of %#x", gt.va, base27[i].va);
        for (int k = 0; ok2 && k < 3; k++)
            CHECK(!overlaps(gt.va, gt.len, p[k].va - CL_MARGIN, p[k].len + 2 * CL_MARGIN), "gfxtab at %#x clear of %s",
                  gt.va, p[k].name);
        printf("gfxtab on the base's layout: %#x..%#x\n", gt.va, gt.va + gt.len);
        /* 8c. F4z: the graphics settings probe (36 bytes, usual place 0x8f6bb20), placed after ours and the tab's */
        {
            struct cl_piece placed[4] = {p[0], p[1], p[2], gt};
            struct cl_piece gp = {"gfxprobe", 0x8f6bb20u, 36u, 0};
            const int okp = ok2 && cl_place_one_more(area, 0, extra, nb, placed, 4, &gp);
            CHECK(okp, "gfxprobe on the base's layout: placed");
            for (int i = 0; okp && i < nb; i++)
                CHECK(!overlaps(gp.va, gp.len, base27[i].va - CL_MARGIN, base27[i].len + 2 * CL_MARGIN),
                      "gfxprobe at %#x clear of %#x", gp.va, base27[i].va);
            for (int k = 0; okp && k < 4; k++)
                CHECK(!overlaps(gp.va, gp.len, placed[k].va - CL_MARGIN, placed[k].len + 2 * CL_MARGIN),
                      "gfxprobe at %#x clear of %s", gp.va, placed[k].name);
            printf("gfxprobe on the base's layout: %#x..%#x\n", gp.va, gp.va + gp.len);
            /* a fresh game: its usual place */
            memset(area, 0, sizeof(area));
            pieces(p);
            struct cl_piece gt0 = {"gfxtab", 0x8f6b9c0u, 303u, 0};
            CHECK(cl_place(area, 0, extra, 0, p, 3) < 0 && cl_place_one_more(area, 0, extra, 0, p, 3, &gt0),
                  "fresh: tab placed");
            struct cl_piece placed0[4] = {p[0], p[1], p[2], gt0};
            gp.va = 0;
            CHECK(cl_place_one_more(area, 0, extra, 0, placed0, 4, &gp) && gp.va == 0x8f6bb20u,
                  "gfxprobe: its usual place on a fresh game (%#x)", gp.va);
            /* 8d. F4z2: the Series S settings (SS_LEN 181, usual place SS_PREF), after the probe */
            struct cl_piece placed1[5] = {p[0], p[1], p[2], gt0, gp};
            struct cl_piece ss = {"seriess", SS_PREF, SS_LEN, 0};
            CHECK(cl_place_one_more(area, 0, extra, 0, placed1, 5, &ss) && ss.va == SS_PREF,
                  "seriess: its usual place on a fresh game (%#x)", ss.va);
            /* the base's layout again, with the tab and the probe where they went */
            memset(area, 0, sizeof(area));
            fill(base27[0].va, base27[0].len, 0x90);
            for (int i = 0; i < nb; i++)
                extra[i] = base27[i];
            pieces(p);
            struct cl_piece gt1 = {"gfxtab", 0x8f6b9c0u, 303u, 0}, gp1 = {"gfxprobe", 0x8f6bb20u, 36u, 0};
            CHECK(cl_place(area, 0, extra, nb, p, 3) < 0 && cl_place_one_more(area, 0, extra, nb, p, 3, &gt1),
                  "base again: tab placed");
            struct cl_piece placed2[4] = {p[0], p[1], p[2], gt1};
            CHECK(cl_place_one_more(area, 0, extra, nb, placed2, 4, &gp1), "base again: probe placed");
            struct cl_piece placed3[5] = {p[0], p[1], p[2], gt1, gp1};
            ss.va = 0;
            const int oks = cl_place_one_more(area, 0, extra, nb, placed3, 5, &ss);
            CHECK(oks, "seriess on the base's layout: placed");
            for (int i = 0; oks && i < nb; i++)
                CHECK(!overlaps(ss.va, ss.len, base27[i].va - CL_MARGIN, base27[i].len + 2 * CL_MARGIN),
                      "seriess at %#x clear of %#x", ss.va, base27[i].va);
            for (int k = 0; oks && k < 5; k++)
                CHECK(!overlaps(ss.va, ss.len, placed3[k].va - CL_MARGIN, placed3[k].len + 2 * CL_MARGIN),
                      "seriess at %#x clear of %s", ss.va, placed3[k].name);
            CHECK(ss.va >= CL_LO && ss.va + ss.len <= CL_HI, "seriess inside the padding");
            printf("seriess on the base's layout: %#x..%#x\n", ss.va, ss.va + ss.len);
            /* F4z2 critique 2 M3: (b) tab + probe on -> 0x8f6a2c0, 190 bytes of room for 181 */
            CHECK(ss.va == 0x8f6a2c0u, "seriess with the tab and the probe on: %#x (want 0x8f6a2c0)", ss.va);
            /* F4z3 T7: the Series X key's net (SSK_LEN 51) after the Series S piece, around every piece */
            {
                struct cl_piece placed4[6] = {p[0], p[1], p[2], gt1, gp1, ss};
                struct cl_piece kp = {"ssk", SSK_PREF, SSK_LEN, 0};
                const int okk = cl_place_one_more(area, 0, extra, nb, placed4, 6, &kp);
                printf("the Series X key's net on the base's layout (tab, probe, Series S on): %s %#x\n",
                       okk ? "at" : "no room", kp.va);
                CHECK(okk, "ssk placed on the base's layout");
                for (int i = 0; okk && i < nb; i++)
                    CHECK(!overlaps(kp.va, kp.len, base27[i].va - CL_MARGIN, base27[i].len + 2 * CL_MARGIN),
                          "ssk at %#x clear of %#x", kp.va, base27[i].va);
                for (int k = 0; okk && k < 6; k++)
                    CHECK(!overlaps(kp.va, kp.len, placed4[k].va - CL_MARGIN, placed4[k].len + 2 * CL_MARGIN),
                          "ssk at %#x clear of %s", kp.va, placed4[k].name);
                CHECK(!okk || (kp.va >= CL_LO && kp.va + kp.len <= CL_HI), "ssk inside the padding");
            }
            /* (a) tab + probe off: their places do not count */
            ss.va = 0;
            CHECK(cl_place_one_more(area, 0, extra, nb, p, 3, &ss) && ss.va == 0x8f69440u,
                  "seriess with the tab and the probe off: %#x (want 0x8f69440)", ss.va);
            /* (c) (b) + Field of view's fixed place (0x8f6a270, 302 bytes): no room beside the tab and the probe */
            extra[nb] = (struct cl_range){0x8f6a270u, 302u};
            ss.va = 0;
            const int okf = cl_place_one_more(area, 0, extra, nb + 1, placed3, 5, &ss);
            printf("seriess with the tab, the probe and Field of view: %s %#x\n", okf ? "at" : "no room", ss.va);
            CHECK(okf && ss.va == 0x8f6bf40u, "seriess + FOV: after the tab, up against .rodata (%#x)", ss.va);
            for (int i = 0; okf && i <= nb; i++)
                CHECK(!overlaps(ss.va, ss.len, extra[i].va - CL_MARGIN, extra[i].len + 2 * CL_MARGIN),
                      "seriess + FOV at %#x clear of %#x", ss.va, extra[i].va);
            /* ... and with the tab and the probe off it goes back to 0x8f69440 */
            ss.va = 0;
            CHECK(cl_place_one_more(area, 0, extra, nb + 1, p, 3, &ss) && ss.va == 0x8f69440u,
                  "seriess + FOV, tab and probe off: %#x", ss.va);
        }
    }

    test_step2();

    printf("%s (%d failures)\n", g_fail ? "FAIL" : "PASS", g_fail);
    return g_fail ? 1 : 0;
}
