/* Host test of the generated game patch table (native/one/game_patches.h, from patches/make_xml.py) for the ViceTuner
 * port (ps5-fsr4-lite THIET-KE-VICETUNER-PORT.md 3.1, 3.2):
 *   - the Field of view entries: fov-70 / 80 / 90 beside fov-110 .. 140, and fov-100 (the lens's own view's, C table
 *     only), seven lines each, every line the same as fov-110's but the last, the launch word 0x0a2c9f08 holding the
 *     percent;
 *   - every line's original and new bytes the same length; no two entries but the Field of view group share a byte
 *     (the group shares its view code, one entry at a time);
 *   - with EBOOT=<path to the 01.002.001 eboot.bin> (read only): every line's original bytes against the file, as
 *     make_xml.py checks them before it writes the table.
 *   - on every other build this tree knows (gp_now.h): an operand that names one of our own words names the same word
 *     there, and the distance the view code keeps between its two words is that build's.
 *   bash native/one/tests/run_game_patches_test.sh */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../gp_now.h"
#include "../trainer_rows.h"
#include "../look_rows.h"

static int g_fail = 0, g_checks = 0;
#define CHECK(c, ...)                                                                                                  \
    do {                                                                                                               \
        g_checks++;                                                                                                    \
        if (!(c)) {                                                                                                    \
            g_fail++;                                                                                                  \
            printf("FAIL (line %d): ", __LINE__);                                                                      \
            printf(__VA_ARGS__);                                                                                       \
            printf("\n");                                                                                              \
        }                                                                                                              \
    } while (0)

static const struct gp_patch *by_id(const char *id) {
    for (int i = 0; i < GP_COUNT; i++)
        if (!strcmp(GP_PATCHES[i].id, id))
            return &GP_PATCHES[i];
    return NULL;
}
static int is_fov(const char *id) { return !strncmp(id, "fov-", 4); }
static int overlap(uint32_t a, uint32_t al, uint32_t b, uint32_t bl) { return a < b + bl && b < a + al; }

static void test_fov(void) {
    static const int PCT[8] = {70, 80, 90, 100, 110, 120, 130, 140};
    const struct gp_patch *ref = by_id("fov-110");
    CHECK(ref && ref->nlines == 7, "fov-110: 7 lines");
    if (!ref)
        return;
    int n = 0;
    for (int i = 0; i < GP_COUNT; i++)
        n += is_fov(GP_PATCHES[i].id);
    CHECK(n == 8, "%d Field of view entries, want 8", n);
    CHECK(!strcmp(GP_PATCHES[GP_COUNT - 1].id, "fov-100"), "fov-100 last (the entries before it keep their places)");
    for (int k = 0; k < 8; k++) {
        char id[16];
        snprintf(id, sizeof(id), "fov-%d", PCT[k]);
        const struct gp_patch *p = by_id(id);
        CHECK(p != NULL, "%s is in the table", id);
        if (!p)
            continue;
        CHECK(p->nlines == 7, "%s: %u lines", id, p->nlines);
        for (uint32_t l = 0; l + 1 < p->nlines && l + 1 < ref->nlines; l++)
            CHECK(p->lines[l].addr == ref->lines[l].addr && p->lines[l].len == ref->lines[l].len &&
                      !memcmp(p->lines[l].patch, ref->lines[l].patch, p->lines[l].len) &&
                      !memcmp(p->lines[l].orig, ref->lines[l].orig, p->lines[l].len),
                  "%s line %u is fov-110's", id, l);
        const struct gp_line *w = &p->lines[p->nlines - 1];
        uint32_t v = 0;
        if (w->len == 4)
            memcpy(&v, w->patch, 4);
        CHECK(w->addr == 0x0a2c9f08u && w->len == 4 && v == (uint32_t)PCT[k], "%s: the launch word 0x0a2c9f08 = %u (%u)",
              id, PCT[k], v);
        static const uint8_t z[4] = {0};
        CHECK(!memcmp(w->orig, z, 4), "%s: the launch word's original is 0", id);
    }
}

/* V2: ViceTuner's two tables (vt_antidowngrade.c at 3bc7287), at their addresses + 0x400000: 23 and 13 lines of 7-10
 * bytes, each only re-pointing one rip-relative operand - the original and new bytes differ in at most 4 bytes in a
 * row (the displacement) */
static void test_locks(void) {
    static const struct {
        const char *id;
        uint32_t n, lo, hi, first, last;
    } L[2] = {{"qualitylock", 23, 7, 8, 0x0661d92eu, 0x023a9522u}, {"lodlock", 13, 8, 10, 0x0663a11bu, 0x0663a367u}};
    for (int k = 0; k < 2; k++) {
        const struct gp_patch *p = by_id(L[k].id);
        CHECK(p != NULL, "%s is in the table", L[k].id);
        if (!p)
            continue;
        CHECK(p->nlines == L[k].n, "%s: %u lines, want %u", L[k].id, p->nlines, L[k].n);
        CHECK(p->lines[0].addr == L[k].first && p->lines[p->nlines - 1].addr == L[k].last,
              "%s: first line %#x, last %#x (ViceTuner's + 0x400000)", L[k].id, p->lines[0].addr,
              p->lines[p->nlines - 1].addr);
        for (uint32_t l = 0; l < p->nlines; l++) {
            const struct gp_line *ln = &p->lines[l];
            CHECK(ln->len >= L[k].lo && ln->len <= L[k].hi, "%s line %u: %u bytes", L[k].id, l, ln->len);
            int first = -1, last = -1;
            for (uint32_t b = 0; b < ln->len; b++)
                if (ln->orig[b] != ln->patch[b])
                    last = (int)b, first = first < 0 ? (int)b : first;
            CHECK(first >= 2 && last - first < 4, "%s line %u: only the operand's displacement changes (%d..%d)", L[k].id,
                  l, first, last);
        }
    }
}

static void test_lines(void) {
    for (int i = 0; i < GP_COUNT; i++) {
        const struct gp_patch *p = &GP_PATCHES[i];
        CHECK(p->nlines >= 1 && p->nlines <= GP_NLINES_MAX, "%s: %u lines", p->id, p->nlines);
        for (uint32_t l = 0; l < p->nlines; l++)
            CHECK(p->lines[l].len >= 1 && p->lines[l].len <= GP_LINE_MAX, "%s line %u: %u bytes", p->id, l,
                  p->lines[l].len);
    }
    /* no byte of one entry is another's - except where entries do the same job one at a time (patches.inc applies
     * one of each): the Field of view group (one view code), the frame-rate group, the two PS5 presets */
    static const char *const SAME[][2] = {{"fps-unlock", "fps-full"}, {"fps-unlock", "fps-40"}, {"fps-full", "fps-40"},
                                          {"ps5-preset", "ps5-preset-taa"}};
    for (int i = 0; i < GP_COUNT; i++)
        for (int j = i + 1; j < GP_COUNT; j++) {
            const struct gp_patch *a = &GP_PATCHES[i], *b = &GP_PATCHES[j];
            int same = is_fov(a->id) && is_fov(b->id);
            for (size_t g = 0; g < sizeof(SAME) / sizeof(SAME[0]) && !same; g++)
                same = (!strcmp(SAME[g][0], a->id) && !strcmp(SAME[g][1], b->id)) ||
                       (!strcmp(SAME[g][1], a->id) && !strcmp(SAME[g][0], b->id));
            if (same)
                continue;
            int hit = 0;
            for (uint32_t x = 0; x < a->nlines && !hit; x++)
                for (uint32_t y = 0; y < b->nlines && !hit; y++)
                    hit = overlap(a->lines[x].addr, a->lines[x].len, b->lines[y].addr, b->lines[y].len);
            CHECK(!hit, "%s and %s share bytes", a->id, b->id);
        }
}

/* no line of the table is on a place our code jumps from at run time (eboot base 0; the table's addresses + 0x400000):
 * the Trainer's two tick points and the look tick's site (ViceTuner port V3), with 8 bytes around each */
static void test_detours(void) {
    static const struct {
        const char *what;
        uint32_t va, len;
    } D[] = {{"the Trainer's script_call", TR_VA_SCRIPT_CALL - 8u, TR_SC_LEN + 16u},
             {"the Trainer's GET_GAME_TIMER", TR_VA_GGT - 8u, TR_GGT_LEN + 16u},
             {"the look tick's site", LK_VA_SITE - 8u, LK_SITE_LEN + 16u}};
    for (size_t d = 0; d < sizeof(D) / sizeof(D[0]); d++)
        for (int i = 0; i < GP_COUNT; i++)
            for (uint32_t l = 0; l < GP_PATCHES[i].nlines; l++)
                CHECK(!overlap(GP_PATCHES[i].lines[l].addr - 0x400000u, GP_PATCHES[i].lines[l].len, D[d].va, D[d].len),
                      "%s line %u is on %s", GP_PATCHES[i].id, l, D[d].what);
}

/* the eboot's bytes at an XML address, as make_xml.py orig() maps it; 0: done, -1: not in the file (*zero: padding) */
static int eboot_at(const uint8_t *e, size_t n, uint32_t addr, uint32_t len, uint8_t *out) {
    const uint32_t va = addr - 0x400000u;
    if (va < 0x8f692dcu) {
        if ((size_t)va + 0x4000u + len > n)
            return -1;
        memcpy(out, e + va + 0x4000u, len);
        return 0;
    }
    if (va >= 0xa3f0000u && va < 0xa3f0000u + 0x7ee4b6u) {
        const size_t off = (size_t)(va - 0xa3f0000u) + 0xa3f4000u;
        if (off + len > n)
            return -1;
        memcpy(out, e + off, len);
        return 0;
    }
    if ((va >= 0x8f692dcu && va + len <= 0x8f6c000u) || (va >= 0x9ec8ec0u && va + len <= 0x9ecc000u)) {
        memset(out, 0, len);
        return 0;
    }
    return -1;
}
static void test_eboot(const char *path) {
    FILE *f = fopen(path, "rb");
    CHECK(f != NULL, "EBOOT %s opens", path);
    if (!f)
        return;
    fseek(f, 0, SEEK_END);
    const long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    uint8_t *e = malloc((size_t)n);
    CHECK(e && fread(e, 1, (size_t)n, f) == (size_t)n, "EBOOT read");
    fclose(f);
    if (!e)
        return;
    int lines = 0;
    for (int i = 0; i < GP_COUNT; i++)
        for (uint32_t l = 0; l < GP_PATCHES[i].nlines; l++) {
            const struct gp_line *ln = &GP_PATCHES[i].lines[l];
            uint8_t b[512];
            const int r = ln->len <= sizeof(b) ? eboot_at(e, (size_t)n, ln->addr, ln->len, b) : -1;
            /* the PSSR stub: a backport's eboot already holds it (make_xml.py's one exception) */
            const int ok = r == 0 && (!memcmp(b, ln->orig, ln->len) ||
                                      (!strcmp(GP_PATCHES[i].id, "pssr-off") && !memcmp(b, ln->patch, ln->len)));
            CHECK(ok, "%s line %u at %#x: the eboot's bytes are not the table's original", GP_PATCHES[i].id, l, ln->addr);
            lines++;
        }
    printf("eboot: %d lines of %d entries checked against %s\n", lines, GP_COUNT, path);
    free(e);
}

#if GB_HAVE_0103
/* our own words (the shared page, the values after relro, the published inputs) are found by their place, never by what
 * the game's file holds there: the file's bytes behind the bss are the linker's tables, not loaded. 12/23: one string
 * of them that looked alike sent the view's live word and the Weather fix's to another place on 01.003.001 */
static uint32_t own_word(uint32_t va) {
    for (size_t i = 0; i < sizeof(GB_0103_RANGES) / sizeof(GB_0103_RANGES[0]); i++)
        if (va >= GB_0103_RANGES[i].lo && va < GB_0103_RANGES[i].hi)
            return GB_0103_RANGES[i].now + (va - GB_0103_RANGES[i].lo);
    return 0;
}
static uint32_t rel(const uint8_t *b, uint32_t va, uint32_t i) {
    int32_t d;
    memcpy(&d, b + i, 4);
    return va + i + 4u + (uint32_t)d;
}
static void test_other_build(void) {
    enum { LIVE = 0xe7c7f80, LAUNCH = 0x9ec9f08 };
    int words = 0, views = 0;
    for (int i = 0; i < GP_COUNT; i++) {
        const struct gp_patch *a = &GP_PATCHES[i], *b = &GP_PATCHES_0103[i];
        CHECK(!strcmp(a->id, b->id), "entry %d: %s / %s", i, a->id, b->id);
        for (uint32_t l = 0; l < a->nlines && l < b->nlines && a->nlines == b->nlines; l++) {
            const struct gp_line *x = &a->lines[l], *y = &b->lines[l];
            if (x->len != y->len)
                continue;
            const uint32_t xv = x->addr - 0x400000u, yv = y->addr - 0x400000u;
            for (uint32_t k = 0; k + 4u <= x->len; k++) {
                const uint32_t t = rel(x->patch, xv, k), w = own_word(t);
                if (w && !(t >= xv && t < xv + x->len)) {
                    words++;
                    CHECK(rel(y->patch, yv, k) == w, "%s line %u +%u: names %#x, its word is at %#x", a->id, l, k,
                          rel(y->patch, yv, k), w);
                }
                /* lea rax, live word ... mov ecx, [rax + (launch word - live word)] */
                int32_t d;
                memcpy(&d, x->patch + k, 4);
                if (is_fov(a->id) && k >= 2 && x->patch[k - 2] == 0x8b && x->patch[k - 1] == 0x88 && d == LAUNCH - LIVE) {
                    int32_t e;
                    memcpy(&e, y->patch + k, 4);
                    views++;
                    CHECK(own_word(LIVE) + (uint32_t)e == own_word(LAUNCH), "%s: from the live word %d bytes to %#x, want %#x",
                          a->id, e, own_word(LIVE) + (uint32_t)e, own_word(LAUNCH));
                }
            }
        }
    }
    CHECK(words >= 20, "%d operands name our own words", words);
    CHECK(views == 8, "%d Field of view entries go from the live word to the launch word, want 8", views);
}
#endif

int main(void) {
    test_fov();
#if GB_HAVE_0103
    test_other_build();
#endif
    test_locks();
    test_lines();
    test_detours();
    const char *eb = getenv("EBOOT");
    if (eb && *eb)
        test_eboot(eb);
    else
        printf("eboot: not given (EBOOT=<eboot.bin> also checks every line's original bytes)\n");
    printf("game_patches_test: %s (%d checks, %d failed)\n", g_fail ? "FAIL" : "PASS", g_checks, g_fail);
    return g_fail ? 1 : 0;
}
