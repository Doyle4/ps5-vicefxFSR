/* Host test of vp_room.h, the room check the payload's gate (user_patches.inc up_room_ok) and the menu's Code room row
 * share: with VI-Patch v1.9.5's code ranges in the padding (addresses and lengths only - the file is the player's), it
 * counts the combinations of the nine cave entries that leave room for frame generation's needed pieces, as
 * THIET-KE-VIPATCH-MENU.md section 3 measured them for step 1 (120 with no built-in code, 80 with Story Mode Weather
 * Fix, 32 of 256 with Story fix + Field of view + FPS counter) and THIET-KE-VIPATCH-STEP2.md section 5 for step 2's
 * modes (TRIAL: step 1's counts with a first stage of up to 768 bytes; PROVEN: all 512 / 512 / 256, with all four
 * optional pieces, the stage never leaving its usual place), and checks that the menu's way (an empty padding and the
 * ranges) gives the payload's answer (the padding as the game holds it, filled where the code is) in every mode.
 *   bash native/one/tests/run_vp_room_test.sh */
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "../game_patches.h"
#include "../vp_room.h"
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#include "../gfxprobe_build.h" /* the optional pieces' usual places and sizes */
#include "../gfxtab_build.h"
#include "../seriess_build.h"
#include "../ssk_build.h"
#pragma GCC diagnostic pop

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

/* our pieces at this build, in the #pieces order: the launch hook (one_reghook_len), the module loader
 * (one_threadblob_len), both world-wait counters (CL_STUBS_LEN = 0x20 + 21), the four optional ones, the first stage
 * (its budget until its blob is built) */
static const uint32_t FULL[VP_NPIECES] = {3877u, 2068u, 53u, GT_LEN, GPB_LEN, SS_LEN, SSK_LEN, VP_STAGE_LEN_DEFAULT};
/* the sizes in mode `mode` with a first stage of `stage` bytes, as cave.inc's one_cave_sizes gives them */
static void sizes(int mode, uint32_t stage, uint32_t *s) {
    memcpy(s, FULL, sizeof(FULL));
    s[VP_P_STAGE] = stage;
    vp_mode_sizes(mode, s);
}
static uint32_t PIECES[VP_NPIECES]; /* mode OFF's: step 1 */

/* VI-Patch v1.9.5's nine cave entries: their lines in the padding (VA = the XML address - 0x400000). Mandy and Vicky
 * use the same ranges, so do both Ultrawide and the three Dismemberment entries: one of each. */
enum { E_FP, E_NC, E_CH, E_UW, E_FC, E_GY, E_NB, E_DM, E_NCP, E_N };
static const char *const E_NAME[E_N] = {"First person", "No clothing",  "Mandy / Vicky", "Ultrawide",          "Freecam",
                                        "Gyro aim",     "No Bloom",     "Dismemberment", "No criminal profile"};
static const struct cl_range E_RANGES[E_N][6] = {
    [E_FP] = {{0x8f692e0u, 156u}},
    [E_NC] = {{0x8f69580u, 378u}, {0x8f69800u, 893u}, {0x8f6a000u, 501u}, {0x8f6a39eu, 88u}, {0x8f6ae00u, 109u}},
    [E_CH] = {{0x8f69700u, 233u}, {0x8f6ac00u, 286u}, {0x8f69b80u, 1127u}},
    [E_UW] = {{0x8f6a220u, 76u}},
    [E_FC] = {{0x8f6b000u, 945u}},
    [E_GY] = {{0x8f6a600u, 512u}, {0x8f6a800u, 308u}, {0x8f6bc00u, 458u}},
    [E_NB] = {{0x8f6bf00u, 90u}},
    [E_DM] = {{0x8f6ab60u, 59u}},
    [E_NCP] = {{0x8f6aba0u, 26u}},
};
static int e_ranges(int e, struct cl_range *out, int n) {
    for (int i = 0; i < 6 && E_RANGES[e][i].len; i++)
        out[n++] = E_RANGES[e][i];
    return n;
}
/* the built-in rows' code that is on and VI-Patch's Unlock hidden settings piece (baked into some game packages):
 * B_STORY Story Mode Weather Fix, B_FOV Field of view, B_FPS the FPS counter, B_HIDDEN Unlock hidden settings */
enum { B_STORY = 1, B_FOV = 2, B_FPS = 4, B_HIDDEN = 8 };
/* section 3's three columns: no built-in code; Story fix; Story fix + Field of view + FPS counter (of 256) */
static const unsigned CONFIG[3] = {0, B_STORY, B_STORY | B_FOV | B_FPS};
static int b_ranges(unsigned bi, struct cl_range *out, int n) {
    for (int k = 0; k < VP_NBUILTIN_CODE; k++)
        if (((bi & B_STORY) && vp_builtin_code_of("weather-story", k)) || ((bi & B_FOV) && vp_builtin_code_of("fov-110", k)) ||
            ((bi & B_FPS) && vp_builtin_code_of("fpscounter", k)))
            out[n].va = VP_BUILTIN_CODE[k].va, out[n].len = VP_BUILTIN_CODE[k].len, n++;
    if (bi & B_HIDDEN)
        out[n].va = CL_KNOWN[3].va, out[n].len = CL_KNOWN[3].len, n++;
    return n;
}
static int set_ranges(unsigned set, unsigned bi, struct cl_range *r) {
    int n = b_ranges(bi, r, 0);
    for (int e = 0; e < E_N; e++)
        if (set & (1u << e))
            n = e_ranges(e, r, n);
    return n;
}

/* the menu's way: an empty padding, every range given */
static int fits_menu(unsigned set, unsigned bi, const uint32_t *len, uint32_t *where) {
    struct cl_range r[64];
    const int n = set_ranges(set, bi, r);
    return vp_room_place(NULL, r, n, len, where) < 0;
}
/* the payload's way: the padding as the game holds it at the gate (the built-in code and the entries written, filler
 * bytes where their code is), and the ranges up_room_extra gives - the known VI-Patch pieces present, taken whole, and
 * the entries' lines */
static uint8_t g_area[CL_HI - CL_LO];
static int fits_payload(unsigned set, unsigned bi, const uint32_t *len, uint32_t *where) {
    struct cl_range code[64], x[CL_MAX_EXTRA];
    const int nc = set_ranges(set, bi, code);
    memset(g_area, 0, sizeof(g_area));
    for (int i = 0; i < nc; i++)
        for (uint32_t v = code[i].va; v < code[i].va + code[i].len; v++)
            if (v >= CL_LO && v < CL_HI)
                g_area[v - CL_LO] = (uint8_t)(0xc0 | (v & 0x3f)); /* filler: never the padding byte */
    int nx = cl_known_present(g_area, cl_pad_byte(g_area), x, (int)CL_NKNOWN, NULL);
    for (int e = 0; e < E_N; e++)
        if (set & (1u << e))
            nx = e_ranges(e, x, nx);
    return vp_room_place(g_area, x, nx, len, where) < 0;
}
/* the four optional pieces as cave.inc places them when all are wanted: each after the others and around them (their
 * places taken, with the margin), on the menu's empty padding. 1 = all four have a place. */
static int optional_fit(unsigned set, unsigned bi, const uint32_t *len, const uint32_t *where) {
    static struct cl_range x[64 + VP_NEEDED + 4];
    static const uint8_t empty[CL_HI - CL_LO];
    const int n = set_ranges(set, bi, x);
    struct cl_piece placed[VP_NEEDED + 4];
    int np = 0;
    for (int k = 0; k < VP_NEEDED; k++)
        if (len[VP_NEEDED_P[k]])
            placed[np++] = (struct cl_piece){VP_PIECE_NAME[VP_NEEDED_P[k]], where[VP_NEEDED_P[k]], len[VP_NEEDED_P[k]],
                                             where[VP_NEEDED_P[k]]};
    static const uint32_t PREF[4] = {GT_PREF, GPB_PREF, SS_PREF, SSK_PREF};
    for (int o = 0; o < 4; o++) {
        struct cl_piece q = {VP_PIECE_NAME[VP_P_TAB + o], PREF[o], len[VP_P_TAB + o], 0};
        if (!cl_place_one_more(empty, 0, x, n, placed, np, &q))
            return 0;
        placed[np++] = q;
    }
    return 1;
}

/* the 512 combinations of the nine entries (256 with Field of view on: Ultrawide writes its site, R2) with the
 * built-in code bi: how many leave room for the needed pieces of len[] (all: with the optional ones too); the stage's
 * places other than its usual one counted in *moved */
static int count_fits(unsigned bi, const uint32_t *len, int all, int *total, int *moved) {
    int fit = 0;
    for (unsigned set = 0; set < (1u << E_N); set++) {
        if ((bi & B_FOV) && (set & (1u << E_UW)))
            continue;
        uint32_t w[VP_NPIECES] = {0};
        (*total)++;
        const int ok = fits_menu(set, bi, len, w) && (!all || optional_fit(set, bi, len, w));
        fit += ok;
        if (ok && moved && len[VP_P_STAGE] && w[VP_P_STAGE] != VP_PREF_STAGE)
            (*moved)++;
    }
    return fit;
}

/* step 1 (mode OFF): THIET-KE-VIPATCH-MENU.md section 3 */
static void test_counts(void) {
    int fit[3] = {0}, total[3] = {0}, same = 0, compared = 0;
    for (int c = 0; c < 3; c++)
        for (unsigned set = 0; set < (1u << E_N); set++) {
            if ((CONFIG[c] & B_FOV) && (set & (1u << E_UW)))
                continue; /* Ultrawide writes the Field of view's site: not both (R2) */
            uint32_t wm[VP_NPIECES], wp[VP_NPIECES];
            const int m = fits_menu(set, CONFIG[c], PIECES, wm), p = fits_payload(set, CONFIG[c], PIECES, wp);
            total[c]++;
            fit[c] += m;
            compared++;
            same += m == p && (!m || memcmp(wm, wp, sizeof(wm)) == 0);
        }
    printf("mode OFF (step 1): combinations that leave room: %d of %d (no built-in code), %d of %d (Story Mode Weather "
           "Fix), %d of %d (Story fix + Field of view + FPS counter)\n",
           fit[0], total[0], fit[1], total[1], fit[2], total[2]);
    CHECK(total[0] == 512 && total[1] == 512 && total[2] == 256, "totals %d %d %d", total[0], total[1], total[2]);
    CHECK(fit[0] == 120 && fit[1] == 80 && fit[2] == 32, "fit %d / %d / %d (120 / 80 / 32 expected)", fit[0], fit[1],
          fit[2]);
    CHECK(same == compared, "the menu's way and the payload's agree on %d of %d (answer and places)", same, compared);
    /* every entry fits alone (no built-in code); all nine never fit */
    for (int e = 0; e < E_N; e++) {
        uint32_t w[VP_NPIECES];
        CHECK(fits_menu(1u << e, 0, PIECES, w), "%s alone does not fit", E_NAME[e]);
    }
    CHECK(!fits_menu((1u << E_N) - 1u, 0, PIECES, NULL), "all nine fit");
    /* the smallest sets that fail with Story Mode Weather Fix on (section 3's table) */
    static const unsigned FAIL_STORY[] = {1u << E_NC, 1u << E_CH, (1u << E_UW) | (1u << E_FC), (1u << E_FC) | (1u << E_GY)};
    for (size_t i = 0; i < sizeof(FAIL_STORY) / sizeof(FAIL_STORY[0]); i++)
        CHECK(!fits_menu(FAIL_STORY[i], B_STORY, PIECES, NULL), "set %#x fits with the Story fix on", FAIL_STORY[i]);
    CHECK(fits_menu((1u << E_FP) | (1u << E_NB) | (1u << E_DM) | (1u << E_NCP), B_STORY, PIECES, NULL),
          "the four small ones with the Story fix on");
    /* which piece is named: No clothing with the Story fix leaves the module loader no place (the launch hook moves
     * to 0x8f6aec0, the only hole it fits) */
    struct cl_range r[16];
    const int n = set_ranges(1u << E_NC, B_STORY, r);
    uint32_t w[VP_NPIECES];
    const int bad = vp_room_place(NULL, r, n, PIECES, w);
    CHECK(bad == VP_P_LOADER && w[VP_P_HOOK] == 0x8f6aec0u, "No clothing + Story fix: piece %d (%s), hook at %#x", bad,
          bad >= 0 ? VP_PIECE_NAME[bad] : "-", w[VP_P_HOOK]);
    /* nothing in the padding: our pieces at their usual places, no first stage */
    CHECK(vp_room_place(NULL, r, 0, PIECES, w) < 0 && w[VP_P_HOOK] == VP_PREF_HOOK && w[VP_P_LOADER] == VP_PREF_LOADER &&
              w[VP_P_COUNTERS] == VP_PREF_COUNTERS && w[VP_P_STAGE] == 0,
          "empty padding: %#x %#x %#x %#x", w[VP_P_HOOK], w[VP_P_LOADER], w[VP_P_COUNTERS], w[VP_P_STAGE]);
    CHECK(vp_room_fits(r, 0, PIECES), "vp_room_fits on nothing");
}

/* the four needed pieces and the 0-length rule: one cl_place in VP_NEEDED_P's order, a piece of length 0 skipped */
static void test_needed(void) {
    CHECK(VP_NEEDED == 4 && VP_NEEDED_P[0] == VP_P_HOOK && VP_NEEDED_P[1] == VP_P_LOADER &&
              VP_NEEDED_P[2] == VP_P_COUNTERS && VP_NEEDED_P[3] == VP_P_STAGE && VP_PREF[3] == VP_PREF_STAGE,
          "the needed pieces and their order");
    CHECK(VP_P_STAGE == 7 && VP_NPIECES == 8 && !strcmp(VP_PIECE_NAME[VP_P_STAGE], "first stage"),
          "the first stage is the list's eighth number");
    /* the sizes by mode */
    uint32_t s[VP_NPIECES];
    sizes(VP_CM_OFF, 768u, s);
    CHECK(s[VP_P_HOOK] == 3877u && s[VP_P_LOADER] == 2068u && s[VP_P_STAGE] == 0 && s[VP_P_TAB] == GT_LEN, "OFF sizes");
    sizes(VP_CM_TRIAL, 768u, s);
    CHECK(s[VP_P_HOOK] == 3877u && s[VP_P_LOADER] == 2068u && s[VP_P_COUNTERS] == 53u && s[VP_P_STAGE] == 768u, "TRIAL sizes");
    sizes(VP_CM_PROVEN, 768u, s);
    CHECK(s[VP_P_HOOK] == 0 && s[VP_P_LOADER] == 0 && s[VP_P_COUNTERS] == 53u && s[VP_P_STAGE] == 768u &&
              s[VP_P_KEYNET] == SSK_LEN,
          "PROVEN sizes");
    CHECK(!strcmp(VP_CM_NAME[VP_CM_OFF], "off") && !strcmp(VP_CM_NAME[VP_CM_TRIAL], "trial") &&
              !strcmp(VP_CM_NAME[VP_CM_PROVEN], "proven"),
          "the modes' names");
    /* an empty padding in each mode */
    uint32_t w[VP_NPIECES];
    sizes(VP_CM_TRIAL, 768u, s);
    CHECK(vp_room_place(NULL, NULL, 0, s, w) < 0 && w[VP_P_HOOK] == VP_PREF_HOOK && w[VP_P_LOADER] == VP_PREF_LOADER &&
              w[VP_P_COUNTERS] == VP_PREF_COUNTERS && w[VP_P_STAGE] == CL_LO,
          "TRIAL, empty: step 1's places, the stage after them at the bottom (%#x %#x %#x %#x)", w[VP_P_HOOK],
          w[VP_P_LOADER], w[VP_P_COUNTERS], w[VP_P_STAGE]);
    sizes(VP_CM_PROVEN, 768u, s);
    CHECK(vp_room_place(NULL, NULL, 0, s, w) < 0 && w[VP_P_HOOK] == 0 && w[VP_P_LOADER] == 0 &&
              w[VP_P_COUNTERS] == VP_PREF_COUNTERS && w[VP_P_STAGE] == VP_PREF_STAGE,
          "PROVEN, empty: the counters and the stage at their usual places (%#x %#x %#x %#x)", w[VP_P_HOOK],
          w[VP_P_LOADER], w[VP_P_COUNTERS], w[VP_P_STAGE]);
    /* a piece of length 0 is skipped: no place, and the others placed as without it */
    uint32_t a[VP_NPIECES], b[VP_NPIECES];
    struct cl_range r[64];
    const int n = set_ranges((1u << E_GY) | (1u << E_DM), B_STORY, r);
    sizes(VP_CM_TRIAL, 0u, s); /* a TRIAL with no stage is mode OFF */
    const int ra = vp_room_place(NULL, r, n, s, a), rb = vp_room_place(NULL, r, n, PIECES, b);
    CHECK(ra == rb && !memcmp(a, b, sizeof(a)) && a[VP_P_STAGE] == 0, "a stage of length 0 changes nothing");
    memcpy(s, PIECES, sizeof(s));
    s[VP_P_LOADER] = 0;
    CHECK(vp_room_place(NULL, r, n, s, a) < 0 && a[VP_P_LOADER] == 0 && a[VP_P_HOOK] == b[VP_P_HOOK] &&
              a[VP_P_COUNTERS] == b[VP_P_COUNTERS],
          "no module loader: skipped (%#x), the rest as before", a[VP_P_LOADER]);
    struct cl_piece none[VP_NEEDED] = {{"a", 1, 0, 9}, {"b", 2, 0, 9}, {"c", 3, 0, 9}, {"d", 4, 0, 9}};
    static const uint8_t empty[CL_HI - CL_LO];
    CHECK(vp_place_needed(empty, 0, NULL, 0, none) == -1 && !none[0].va && !none[1].va && !none[2].va && !none[3].va,
          "all of length 0: nothing placed, all fit");
    /* the first piece with no place is named by its VP_P_* index, the stage included: a stage of 4 KiB in a padding
     * that has step 1's room only */
    sizes(VP_CM_TRIAL, 4096u, s);
    CHECK(vp_room_place(NULL, r, n, s, a) == VP_P_STAGE && a[VP_P_HOOK] == b[VP_P_HOOK], "the stage named");
    sizes(VP_CM_PROVEN, 768u, s);
    s[VP_P_COUNTERS] = CL_HI - CL_LO + 1u; /* counters larger than the padding: named before the stage */
    CHECK(vp_room_place(NULL, NULL, 0, s, a) == VP_P_COUNTERS, "the counters named");
}

/* step 2's modes: THIET-KE-VIPATCH-STEP2.md section 5 */
static void test_modes(void) {
    uint32_t s[VP_NPIECES];
    /* TRIAL: step 1's counts with a first stage of up to 768 bytes (needed pieces only, as the gate) */
    static const uint32_t TRIAL_STAGES[] = {192u, 256u, 512u, 704u, 768u};
    for (size_t i = 0; i < sizeof(TRIAL_STAGES) / sizeof(TRIAL_STAGES[0]); i++) {
        sizes(VP_CM_TRIAL, TRIAL_STAGES[i], s);
        int fit[3], total[3] = {0};
        for (int c = 0; c < 3; c++)
            fit[c] = count_fits(CONFIG[c], s, 0, &total[c], NULL);
        if (TRIAL_STAGES[i] == 768u)
            printf("mode TRIAL, a first stage of 768 bytes: %d of %d, %d of %d, %d of %d\n", fit[0], total[0], fit[1],
                   total[1], fit[2], total[2]);
        CHECK(fit[0] == 120 && fit[1] == 80 && fit[2] == 32, "TRIAL, stage %u: %d / %d / %d (120 / 80 / 32 expected)",
              TRIAL_STAGES[i], fit[0], fit[1], fit[2]);
    }
    /* past the budget the trial launch would cost room (section 12.5: 76 / 68 / 32 at 1,024) */
    sizes(VP_CM_TRIAL, 1024u, s);
    {
        int total[3] = {0};
        const int f0 = count_fits(CONFIG[0], s, 0, &total[0], NULL), f1 = count_fits(CONFIG[1], s, 0, &total[1], NULL),
                  f2 = count_fits(CONFIG[2], s, 0, &total[2], NULL);
        CHECK(f0 == 76 && f1 == 68 && f2 == 32, "TRIAL, stage 1024: %d / %d / %d (76 / 68 / 32 expected)", f0, f1, f2);
    }
    /* PROVEN with the budget's stage, all four optional pieces required: every combination */
    sizes(VP_CM_PROVEN, VP_STAGE_LEN_DEFAULT, s);
    {
        int fit[3], total[3] = {0}, moved = 0;
        for (int c = 0; c < 3; c++)
            fit[c] = count_fits(CONFIG[c], s, 1, &total[c], &moved);
        printf("mode PROVEN, a first stage of %u bytes, all four optional pieces in: %d of %d, %d of %d, %d of %d\n",
               VP_STAGE_LEN_DEFAULT, fit[0], total[0], fit[1], total[1], fit[2], total[2]);
        CHECK(fit[0] == 512 && fit[1] == 512 && fit[2] == 256, "PROVEN: %d / %d / %d (512 / 512 / 256 expected)", fit[0],
              fit[1], fit[2]);
    }
    /* the stage never moves for v1.9.5: all 8 built-in sets, with and without Unlock hidden settings (6,144 cases),
     * up to 1,088 bytes; at 1,152 the first sets fail (section 5) */
    static const uint32_t PROVEN_STAGES[] = {VP_STAGE_LEN_DEFAULT, 1088u, 1152u};
    for (size_t i = 0; i < sizeof(PROVEN_STAGES) / sizeof(PROVEN_STAGES[0]); i++) {
        sizes(VP_CM_PROVEN, PROVEN_STAGES[i], s);
        int fit = 0, total = 0, moved = 0;
        for (unsigned bi = 0; bi < 8; bi++)
            for (unsigned hid = 0; hid < 2; hid++)
                fit += count_fits(bi | (hid ? B_HIDDEN : 0u), s, 1, &total, &moved);
        printf("mode PROVEN, a first stage of %u bytes: %d of %d fit with all optional pieces, the stage moved in %d\n",
               PROVEN_STAGES[i], fit, total, moved);
        if (PROVEN_STAGES[i] <= 1088u)
            CHECK(total == 6144 && fit == 6144 && moved == 0, "PROVEN, stage %u: %d of %d, moved %d", PROVEN_STAGES[i],
                  fit, total, moved);
        else
            CHECK(total == 6144 && fit < 6144, "PROVEN, stage %u: %d of %d fit (some should not)", PROVEN_STAGES[i], fit,
                  total);
    }
    /* No clothing with the Story fix: no room in TRIAL (the module loader), room in PROVEN (section 4.1's trial text) */
    {
        uint32_t w[VP_NPIECES];
        sizes(VP_CM_TRIAL, VP_STAGE_LEN_DEFAULT, s);
        struct cl_range r[16];
        const int n = set_ranges(1u << E_NC, B_STORY, r);
        CHECK(vp_room_place(NULL, r, n, s, w) == VP_P_LOADER, "No clothing + Story fix in TRIAL");
        sizes(VP_CM_PROVEN, VP_STAGE_LEN_DEFAULT, s);
        CHECK(vp_room_place(NULL, r, n, s, w) < 0 && w[VP_P_STAGE] == VP_PREF_STAGE, "No clothing + Story fix in PROVEN");
    }
    /* all nine + Story fix in PROVEN: section 5's places (stage, counters, tab, probe at their usual places) */
    {
        uint32_t w[VP_NPIECES];
        sizes(VP_CM_PROVEN, 704u, s);
        CHECK(fits_menu((1u << E_N) - 1u, B_STORY, s, w) && optional_fit((1u << E_N) - 1u, B_STORY, s, w) &&
                  w[VP_P_STAGE] == 0x8f6b400u && w[VP_P_COUNTERS] == 0x8f6af80u,
              "all nine + Story fix in PROVEN: stage %#x counters %#x", w[VP_P_STAGE], w[VP_P_COUNTERS]);
    }
    /* the menu's way and the payload's give the same answers and places in every mode */
    for (int mode = 0; mode < VP_CM_N; mode++) {
        sizes(mode, VP_STAGE_LEN_DEFAULT, s);
        int same = 0, compared = 0;
        for (unsigned bi = 0; bi < 8; bi++)
            for (unsigned set = 0; set < (1u << E_N); set++) {
                if ((bi & B_FOV) && (set & (1u << E_UW)))
                    continue;
                uint32_t wm[VP_NPIECES], wp[VP_NPIECES];
                const int m = fits_menu(set, bi, s, wm), p = fits_payload(set, bi, s, wp);
                compared++;
                same += m == p && (!m || memcmp(wm, wp, sizeof(wm)) == 0);
            }
        CHECK(same == compared && compared == 3072, "mode %s: the menu's way and the payload's agree on %d of %d",
              VP_CM_NAME[mode], same, compared);
    }
}

/* the built-in rows' code table is complete: every line of a built-in patch in the padding is one of its ranges */
static void test_builtin_code(void) {
    int lines = 0;
    for (int i = 0; i < GP_COUNT; i++)
        for (uint32_t j = 0; j < GP_PATCHES[i].nlines; j++) {
            const uint32_t va = GP_PATCHES[i].lines[j].addr - 0x400000u, len = GP_PATCHES[i].lines[j].len;
            if (va >= CL_HI || va + len <= CL_LO)
                continue;
            lines++;
            int in = 0;
            for (int k = 0; k < VP_NBUILTIN_CODE && !in; k++)
                in = vp_builtin_code_of(GP_PATCHES[i].id, k) && va >= VP_BUILTIN_CODE[k].va &&
                     va + len <= VP_BUILTIN_CODE[k].va + VP_BUILTIN_CODE[k].len;
            CHECK(in, "%s: its line %#x+%u in the padding is not in VP_BUILTIN_CODE", GP_PATCHES[i].id, va, len);
        }
    CHECK(lines >= 4, "built-in lines in the padding: %d", lines);
    for (int k = 0; k < VP_NBUILTIN_CODE; k++) {
        int used = 0;
        for (int i = 0; i < GP_COUNT; i++)
            used += vp_builtin_code_of(GP_PATCHES[i].id, k);
        CHECK(used >= 1, "VP_BUILTIN_CODE[%d] (%s) names no built-in patch", k, VP_BUILTIN_CODE[k].id);
    }
    CHECK(vp_builtin_code_of("fov-110", 1) && vp_builtin_code_of("fov-140", 2) && !vp_builtin_code_of("fov-110", 0),
          "the Field of view rows");
    CHECK(vp_builtin_code_of("weather-story", 0) && !vp_builtin_code_of("weather", 0), "Story fix, not Dynamic weather");
}

static void test_text(void) {
    struct cl_range r[8];
    int n = vp_parse_ranges("8f692e0:156,8f69580:378", r, 0, 8);
    CHECK(n == 2 && r[0].va == 0x8f692e0u && r[0].len == 156u && r[1].va == 0x8f69580u && r[1].len == 378u, "parse: %d",
          n);
    CHECK(vp_parse_ranges("-", r, 2, 8) == 2 && vp_parse_ranges("", r, 2, 8) == 2, "none");
    CHECK(vp_parse_ranges("8F6A000:3877", r, 0, 8) == 1 && r[0].va == 0x8f6a000u, "upper-case hex");
    static const char *const BAD[] = {"8f69300", "8f69300:", ":12", "8f69300:12,", "8f69300:12;8f69400:1", "123456789:1",
                                      "8f69300:1234567", "8f69300:12 ", "x:1"};
    for (size_t i = 0; i < sizeof(BAD) / sizeof(BAD[0]); i++)
        CHECK(vp_parse_ranges(BAD[i], r, 0, 8) == -1, "\"%s\" taken", BAD[i]);
    CHECK(vp_parse_ranges("1:1,2:2,3:3", r, 0, 2) == -1, "more than cap");
    char s[64];
    struct cl_range w[2] = {{0x8f6a400u, 506u}, {0x8f6bfa8u, 80u}};
    CHECK(vp_format_ranges(s, sizeof(s), w, 2) == 0 && strcmp(s, "8f6a400:506,8f6bfa8:80") == 0, "format: %s", s);
    CHECK(vp_format_ranges(s, sizeof(s), w, 0) == 0 && strcmp(s, "-") == 0, "format none: %s", s);
    CHECK(vp_format_ranges(s, 8, w, 2) == -1, "format into too little");
    CHECK(vp_parse_ranges("8f6a400:506,8f6bfa8:80", r, 0, 8) == 2 && memcmp(r, w, sizeof(w)) == 0, "round trip");
    /* the bytes in use, each once */
    struct cl_range u[3] = {{0x8f69300u, 100u}, {0x8f69350u, 100u}, {0x8f6bff0u, 0x40u}};
    CHECK(vp_room_used(u, 3) == 180u + 16u, "used %u", vp_room_used(u, 3));
}

/* vp_used_runs merges gaps under 16 bytes, as cl_place does */
static void test_runs(void) {
    memset(g_area, 0, sizeof(g_area));
    g_area[0x100] = 1, g_area[0x100 + 16] = 1; /* a gap of 15 zero bytes: one run */
    g_area[0x200] = 1, g_area[0x200 + 17] = 1; /* a gap of 16: two runs */
    struct cl_range r[8];
    const int n = vp_used_runs(g_area, 0, r, 8);
    CHECK(n == 3 && r[0].va == CL_LO + 0x100 && r[0].len == 17 && r[1].va == CL_LO + 0x200 && r[1].len == 1 &&
              r[2].va == CL_LO + 0x211 && r[2].len == 1,
          "runs %d: %#x+%u %#x+%u", n, r[0].va, r[0].len, n > 1 ? r[1].va : 0, n > 1 ? r[1].len : 0);
    CHECK(vp_used_runs(g_area, 0, r, 1) == 1, "at most cap runs");
}

int main(void) {
    sizes(VP_CM_OFF, VP_STAGE_LEN_DEFAULT, PIECES);
    test_needed();
    test_counts();
    test_modes();
    test_builtin_code();
    test_text();
    test_runs();
    printf("vp_room_test: %s (%d checks, %d failed)\n", g_fail ? "FAIL" : "PASS", g_checks, g_fail);
    return g_fail ? 1 : 0;
}
