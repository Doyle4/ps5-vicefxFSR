/* vp_translate_test.c - host test of vp_translate.h: a patch file for one build moved to another, with a table that
 * vipatch_recipe.py made of two small made-up files (run_vp_translate_test.sh).
 *   vp_translate_test IN.xml OUT.xml */
#define _GNU_SOURCE
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#define XP_PSP_APPVER "01.003.001"
#include "../xml_patches.h"
#include "../vp_translate.h"

static int g_n, g_fail;
#define CHECK(c, ...) do { g_n++; if (!(c)) { g_fail++; printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

static char *slurp(const char *p, size_t *len) {
    FILE *f = fopen(p, "rb");
    if (!f)
        exit((printf("cannot open %s\n", p), 2));
    fseek(f, 0, SEEK_END);
    *len = (size_t)ftell(f);
    rewind(f);
    char *b = malloc(*len + 1);
    if (!b || fread(b, 1, *len, f) != *len)
        exit(2);
    b[*len] = 0;
    fclose(f);
    return b;
}
/* the entry called name (0 = none) */
static int find(const char *b, size_t len, const char *name, struct xp_entry *e) {
    size_t pos = 0;
    while (xp_next_entry(b, len, &pos, e))
        if (strcmp(e->name, name) == 0)
            return 1;
    return 0;
}
static int count(const char *b, size_t len) {
    static struct xp_entry e;
    size_t pos = 0;
    int n = 0;
    while (xp_next_entry(b, len, &pos, &e))
        n++;
    return n;
}

int main(int argc, char **argv) {
    if (argc < 3)
        return 2;
    static struct xp_entry a, w;
    size_t li, lo, lm = 0;
    int moved = -1;
    char *in = slurp(argv[1], &li), *want = slurp(argv[2], &lo);

    /* the moved text: every entry of OUT.xml, line for line (the id covers the name and all lines) */
    char *m = vt_file(in, li, "01.003.001", 0, &lm, &moved);
    CHECK(m && strlen(m) == lm && moved == count(want, lo), "%d moved", moved);
    if (m) {
        size_t pos = 0;
        while (xp_next_entry(want, lo, &pos, &w)) {
            CHECK(find(m, lm, w.name, &a), "%s is there", w.name);
            CHECK(a.id == w.id && a.nlines == w.nlines && !a.bad && strcmp(a.appver, "01.003.001") == 0,
                  "%s: %08x %d lines for %s, not %08x %d", w.name, a.id, a.nlines, a.appver, w.id, w.nlines);
            CHECK(strcmp(a.note, "n < 1") == 0 && strcmp(a.author, "me") == 0, "%s: its other attributes stay", w.name);
        }
        CHECK(count(m, lm) == count(in, li), "every entry is still there: %d of %d", count(m, lm), count(in, li));
        /* one the table does not know: its text as it was */
        CHECK(find(m, lm, "Not known", &a) && strcmp(a.appver, "01.002.001") == 0 && find(in, li, "Not known", &w) &&
                  a.id == w.id, "an entry the table does not know stays");
        CHECK(strncmp(m, in, 40) == 0 && strcmp(m + lm - 9, "</Patch>\n") == 0, "the file's start and end stay");
        /* what was moved is not moved again */
        size_t l2;
        int m2;
        CHECK(!vt_file(m, lm, "01.003.001", 0, &l2, &m2) && m2 == 0, "moved twice");
    }
    free(m);

    /* a file for the game's other title id: the moved entries alone */
    m = vt_file(in, li, "01.003.001", 1, &lm, &moved);
    CHECK(m && moved == count(want, lo) && count(m, lm) == moved, "only the moved: %d", m ? count(m, lm) : -1);
    free(m);

    /* the table's own build: nothing to do */
    CHECK(!vt_file(in, li, "01.002.001", 0, &lm, &moved) && moved == 0, "the build it is made for");

    /* one digit of a value, an address or the name changed: that entry is another one, the rest still moves */
    static const char *const CH[][2] = {{"488b0511223344", "488b0511223345"}, {"0x00500100", "0x00500101"}, {"\"First\"", "\"Firs2\""}};
    for (int i = 0; i < 3; i++) {
        char *c = strdup(in), *at = strstr(c, CH[i][0]);
        CHECK(at != NULL, "%s is in the file", CH[i][0]);
        if (at)
            memcpy(at, CH[i][1], strlen(CH[i][1]));
        m = vt_file(c, li, "01.003.001", 0, &lm, &moved);
        CHECK(m && moved == count(want, lo) - 1, "%s changed: %d moved", CH[i][0], moved);
        free(m), free(c);
    }

    /* no entry of the table, no entry at all, an entry for another ImageBase or another file */
    static const char *const NONE[] = {"", "<Patch></Patch>", "<Metadata", "<Metadata Name=\"First\" AppVer=\"01.002.001\">",
        "<Patch><Metadata Name=\"x\" AppVer=\"01.002.001\"><PatchList><Line Type=\"bytes\" Address=\"0x500000\" Value=\"90\"/>"
        "</PatchList></Metadata></Patch>"};
    for (size_t i = 0; i < sizeof(NONE) / sizeof(NONE[0]); i++)
        for (int only = 0; only < 2; only++)
            CHECK(!vt_file(NONE[i], strlen(NONE[i]), "01.003.001", only, &lm, &moved) && moved == 0, "nothing in %zu", i);

    /* the file cut at every byte (the sanitizers look) */
    for (size_t n = 0; n < li; n++) {
        char *c = malloc(n + 1);
        memcpy(c, in, n), c[n] = 0;
        for (int only = 0; only < 2; only++) {
            m = vt_file(c, n, "01.003.001", only, &lm, &moved);
            CHECK((m != NULL) == (moved > 0) && moved <= count(want, lo), "cut at %zu: %d", n, moved);
            free(m);
        }
        free(c);
    }
    free(in), free(want);
    printf("vp_translate_test: %s (%d checks, %d failed)\n", g_fail ? "FAIL" : "PASS", g_n, g_fail);
    return g_fail != 0;
}
