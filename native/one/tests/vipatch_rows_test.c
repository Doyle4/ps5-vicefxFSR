/* Host test of vipatch_rows.h, the table of VI-Patch's entries the payload and the menu share: every v1.9.5 name is
 * known once, slots are stable keys, the names compare normalised, families take new members by their stem, the
 * built-in rows name real built-in patches, the menu's texts fit (label 20, help 54), and our own patches/PPSA38500.xml
 * is never taken for VI-Patch's file.
 *   bash native/one/tests/run_vipatch_rows_test.sh
 * Only entry NAMES appear here: VI-Patch's file is the player's own and none of its bytes are in this repository. */
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "../game_patches.h"
#include "../vipatch_rows.h"

static int g_fail, g_checks;
#define CHECK(c, ...)                                                                                                   \
    do {                                                                                                                \
        g_checks++;                                                                                                     \
        if (!(c)) {                                                                                                     \
            g_fail++;                                                                                                   \
            printf("FAIL %s:%d: ", __FILE__, __LINE__);                                                                 \
            printf(__VA_ARGS__);                                                                                        \
            printf("\n");                                                                                               \
        }                                                                                                               \
    } while (0)

/* VI-Patch v1.9.5's 33 entry names, in its file's order */
static const char *const V195[] = {
    "Unlock FPS",           "60 FPS",
    "40 FPS",               "1080p",
    "720p",                 "No Motion Blur",
    "No Bloom",             "No Camera Shake",
    "No Vignette",          "No Dark Edges",
    "No depth of field",    "No lens flare",
    "Skip intro logos",     "Close game fix",
    "Weather fix",          "Weather fix Classic",
    "First person",         "No clothing",
    "Mandy replaces Lucia", "Vicky replaces Lucia",
    "PS5 preset on PS5 Pro with PSSR", "PS5 Preset on PS5 Pro with TAA",
    "Uncensored",           "Ultrawide 21:9",
    "Ultrawide 32:9",       "Freecam",
    "Gyro aim",             "Gore dead bodies",
    "Dismemberment 25%",    "Dismemberment 50%",
    "Dismemberment 100%",   "No criminal profile",
    "Explosion dismemberment",
};
#define NV195 ((int)(sizeof(V195) / sizeof(V195[0])))

static int slot_ok(const char *s) {
    size_t n = strlen(s);
    for (size_t i = 0; i < n; i++)
        if (!((s[i] >= 'a' && s[i] <= 'z') || (s[i] >= '0' && s[i] <= '9') || s[i] == '-'))
            return 0;
    return n > 0 && n < VP_SLOT_MAX && s[0] != '-' && s[n - 1] != '-';
}
static int gp_has(const char *id) {
    for (int i = 0; i < GP_COUNT; i++)
        if (strcmp(GP_PATCHES[i].id, id) == 0)
            return 1;
    return 0;
}

static void test_table(void) {
    CHECK(VP_NROWS == 33, "%d rows (33: VI-Patch v1.9.5)", VP_NROWS);
    int own = 0, b = 0, x = 0, u = 0;
    for (int i = 0; i < VP_NROWS; i++) {
        const struct vp_row *r = &VP_ROWS[i];
        CHECK(slot_ok(r->slot), "row %d: slot \"%s\" ([a-z0-9-], 1..%d)", i, r->slot, VP_SLOT_MAX - 1);
        for (int j = 0; j < i; j++) {
            CHECK(strcmp(VP_ROWS[j].slot, r->slot) != 0, "rows %d and %d share the slot %s", j, i, r->slot);
            CHECK(!vp_name_eq(VP_ROWS[j].name, r->name), "rows %d and %d share a name", j, i);
        }
        CHECK(r->label && strlen(r->label) <= VP_LABEL_MAX - 1, "%s: label \"%s\" over %d", r->slot,
              r->label ? r->label : "", VP_LABEL_MAX - 1);
        CHECK(r->group > VP_G_NONE && r->group < VP_G_N, "%s: group %d", r->slot, r->group);
        const int other = r->builtin || (r->flags & VP_F_X);
        CHECK((r->group == VP_G_OTHER) == other, "%s: in \"Built in or not usable\" exactly when built in or blocked",
              r->slot);
        CHECK(!r->builtin || !(r->flags & (VP_F_X | VP_F_U)), "%s: a built-in row is neither blocked nor untested",
              r->slot);
        CHECK(!r->builtin || gp_has(r->builtin), "%s: built-in \"%s\" is not in game_patches.h", r->slot,
              r->builtin ? r->builtin : "");
        CHECK((r->help == NULL) == other, "%s: help line only on the rows the page switches", r->slot);
        CHECK(!r->help || strlen(r->help) <= VP_HELP_MAX, "%s: help \"%s\" over %d", r->slot, r->help ? r->help : "",
              VP_HELP_MAX);
        if (r->family != VP_FAM_NONE) {
            const struct vp_family *f = &VP_FAMILIES[r->family];
            CHECK(strncmp(r->slot, f->id, strlen(f->id)) == 0 && r->slot[strlen(f->id)] == '-',
                  "%s: a %s member's slot starts with \"%s-\"", r->slot, f->label, f->id);
            CHECK(r->group == f->group, "%s: in its family's group", r->slot);
            CHECK(r->flags == f->flags, "%s: its family's flags", r->slot);
            /* the stem rule gives a member the slot and value it has in the table: a new member and a known one are
             * the same kind of value on the selector */
            char slot[VP_SLOT_MAX], label[VP_LABEL_MAX];
            CHECK(vp_family_join(r->name, slot, sizeof(slot), label, sizeof(label)) == r->family &&
                      strcmp(slot, r->slot) == 0 && strcmp(label, r->label) == 0,
                  "%s: by its stem it would be %s \"%s\"", r->slot, slot, label);
        }
        own += vp_detect_hit(r->name);
        b += r->builtin != NULL;
        x += (r->flags & VP_F_X) != 0;
        u += (r->flags & VP_F_U) != 0;
    }
    CHECK(b == 11 && x == 5 && own == 17, "built in %d (11), blocked %d (5), VI-Patch's own %d (17)", b, x, own);
    /* 4.3: every entry with code in the padding is untested until its console round */
    CHECK(u == 12, "untested rows %d (12: First person, Mandy, Vicky, No criminal profile, the three Dismemberment, "
                   "both Ultrawide, No Bloom, Freecam, Gyro aim; No clothing passed on the console 12-14)", u);
    CHECK(VP_DETECT_MIN >= 2 && VP_DETECT_MIN <= own, "the detection needs %d of %d", VP_DETECT_MIN, own);
    for (int f = 0; f < VP_FAM_N; f++) {
        const struct vp_family *fa = &VP_FAMILIES[f];
        CHECK(strlen(fa->label) <= VP_LABEL_MAX - 1 && strlen(fa->none) <= VP_LABEL_MAX - 1, "family %s texts", fa->id);
        CHECK(fa->help && strlen(fa->help) <= VP_HELP_MAX, "family %s help", fa->id);
        CHECK((fa->stem_pre == NULL) != (fa->stem_post == NULL), "family %s: one stem", fa->id);
        int members = 0;
        for (int i = 0; i < VP_NROWS; i++)
            members += VP_ROWS[i].family == f;
        CHECK(members >= 2, "family %s has %d members", fa->id, members);
    }
    for (int g = 1; g < VP_G_N; g++)
        CHECK(strlen(VP_GROUPS[g].row) <= 24 && VP_GROUPS[g].title[0], "group %d texts", g);
}

static void test_names(void) {
    /* every v1.9.5 name is known, once */
    int seen[64] = {0};
    for (int i = 0; i < NV195; i++) {
        struct vp_hit h;
        CHECK(vp_lookup(V195[i], &h) == 1 && h.row, "\"%s\" is not known", V195[i]);
        if (h.row) {
            const int k = (int)(h.row - VP_ROWS);
            CHECK(!seen[k]++, "\"%s\": row %s twice", V195[i], h.row->slot);
            CHECK(strcmp(h.slot, h.row->slot) == 0 && strcmp(h.label, h.row->label) == 0, "\"%s\": hit fields", V195[i]);
        }
    }
    for (int k = 0; k < VP_NROWS; k++)
        CHECK(seen[k] == 1, "row %s: matched %d times by v1.9.5's names", VP_ROWS[k].slot, seen[k]);
    /* normalised: case, spaces and punctuation do not matter */
    char n[64];
    CHECK(vp_norm("No Camera Shake", n, sizeof(n)) == 13 && strcmp(n, "nocamerashake") == 0, "norm: %s", n);
    CHECK(vp_norm("Ultrawide 21:9", n, sizeof(n)) == 12 && strcmp(n, "ultrawide219") == 0, "norm: %s", n);
    CHECK(vp_norm("ABCDEFGH", n, 4) == 3 && strcmp(n, "abc") == 0, "norm cut to its buffer: %s", n);
    static const struct {
        const char *name, *slot;
    } SPELL[] = {
        {"No camera-shake", "nocamerashake"},
        {"no  CAMERA shake!", "nocamerashake"},
        {"PS5 Preset on PS5 Pro with PSSR", "ps5pro-pssr"},
        {"ps5 preset on ps5 pro with taa", "ps5pro-taa"},
        {"No Depth Of Field", "nodof"},
        {"Weather Fix (classic)", "weatherclassic"},
        {"Gyro-Aim", "gyroaim"},
    };
    for (size_t i = 0; i < sizeof(SPELL) / sizeof(SPELL[0]); i++) {
        const struct vp_row *r = vp_row_by_name(SPELL[i].name);
        CHECK(r && strcmp(r->slot, SPELL[i].slot) == 0, "\"%s\" -> %s (%s expected)", SPELL[i].name, r ? r->slot : "none",
              SPELL[i].slot);
    }
    CHECK(vp_row_by_slot("freecam") && strcmp(vp_row_by_slot("freecam")->name, "Freecam") == 0, "by slot");
    CHECK(vp_row_by_slot("nothing") == NULL && vp_row_by_slot(NULL) == NULL, "an unknown slot");
}

static void test_families(void) {
    static const struct {
        const char *name, *slot, *label;
        int family, group;
    } NEW[] = {
        {"Dismemberment 75%", "dism-75", "75%", VP_FAM_DISM, VP_G_GORE},
        {"dismemberment 10 %", "dism-10", "10 %", VP_FAM_DISM, VP_G_GORE},
        {"Ultrawide 43:18", "uw-4318", "43:18", VP_FAM_UW, VP_G_PICTURE},
        {"Jason replaces Lucia", "char-jason", "JASON", VP_FAM_CHAR, VP_G_CHARS},
        {"Big Mandy  replaces lucia", "char-bigmandy", "BIG MANDY", VP_FAM_CHAR, VP_G_CHARS},
    };
    for (size_t i = 0; i < sizeof(NEW) / sizeof(NEW[0]); i++) {
        struct vp_hit h;
        const int known = vp_lookup(NEW[i].name, &h);
        CHECK(known && !h.row && h.family == NEW[i].family && h.group == NEW[i].group &&
                  strcmp(h.slot, NEW[i].slot) == 0 && strcmp(h.label, NEW[i].label) == 0 && (h.flags & VP_F_U) &&
                  !h.builtin,
              "\"%s\": known %d family %d group %d slot %s label \"%s\" (%s \"%s\" expected)", NEW[i].name, known,
              h.family, h.group, h.slot, h.label, NEW[i].slot, NEW[i].label);
        CHECK(slot_ok(h.slot) && strlen(h.label) <= VP_LABEL_MAX - 1, "\"%s\": slot and label fit", NEW[i].name);
        CHECK(!vp_detect_hit(NEW[i].name), "\"%s\": a new member does not count for the detection", NEW[i].name);
    }
    /* not a member: a stem alone, a stem with only punctuation after it, a stem in the middle of a name */
    static const char *const NOT[] = {"Ultrawide", "Ultrawide ", "Dismemberment !!", "replaces Lucia",
                                      "More Ultrawide 21:9", "First Person View", "!!!", ""};
    for (size_t i = 0; i < sizeof(NOT) / sizeof(NOT[0]); i++) {
        struct vp_hit h;
        CHECK(vp_lookup(NOT[i], &h) == 0 && h.slot[0] == 0 && h.family == VP_FAM_NONE, "\"%s\" is not known (%s)",
              NOT[i], h.slot);
    }
    /* a slot that would not fit is not made */
    char slot[VP_SLOT_MAX], label[VP_LABEL_MAX];
    CHECK(vp_family_join("Dismemberment 1234567890123456789012345", slot, sizeof(slot), label, sizeof(label)) ==
              VP_FAM_NONE,
          "an over-long member is not joined");
}

/* the detection: our own patches/PPSA38500.xml (its names are game_patches.h's: make_xml.py made both) names 60 FPS,
 * both PS5 presets and the built-in ones - none of them VI-Patch's own - so it is never VI-Patch's file */
static void test_detection(void) {
    int hits = 0, rows = 0;
    for (int i = 0; i < GP_COUNT; i++) {
        hits += vp_detect_hit(GP_PATCHES[i].name);
        rows += vp_row_by_name(GP_PATCHES[i].name) != NULL;
    }
    CHECK(hits == 0, "our built-in patches' names count %d for the detection (0 expected)", hits);
    printf("our own XML: %d of its names are VI-Patch rows, %d count for the detection (needs %d)\n", rows, hits,
           VP_DETECT_MIN);
    int own = 0;
    for (int i = 0; i < NV195; i++)
        own += vp_detect_hit(V195[i]);
    CHECK(own == 17 && own >= VP_DETECT_MIN, "v1.9.5 counts %d", own);
    /* a file of only the built-in and blocked names (as many as VI-Patch has) is not VI-Patch's */
    int other = 0;
    for (int i = 0; i < NV195; i++) {
        const struct vp_row *r = vp_row_by_name(V195[i]);
        other += r && (r->builtin || (r->flags & VP_F_X)) && vp_detect_hit(V195[i]);
    }
    CHECK(other == 0, "built-in or blocked names count %d", other);
}

int main(void) {
    test_table();
    test_names();
    test_families();
    test_detection();
    printf("vipatch_rows_test: %s (%d checks, %d failed)\n", g_fail ? "FAIL" : "PASS", g_checks, g_fail);
    return g_fail ? 1 : 0;
}
