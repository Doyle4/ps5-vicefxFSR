/* Host test of codemem_mode.h (VI-Patch step 2, ps5-fsr4-lite THIET-KE-VIPATCH-STEP2.md 4.1 - 4.3 and 6): every mode
 * transition of 4.1 run from the state file's text, each launch reading the file and writing it back as the payload
 * will (new console, firmware change, stage hash change, good, bad, suspect in TRIAL and in PROVEN, the off switch,
 * damaged files); the answer of 4.2 as a table, each failing check with its reason text; the fallback fitting or not;
 * the read-back of the stage's target; the good-launch verdict; and the console rounds C1 / C3c / C5 on paper.
 *   bash native/one/tests/run_codemem_mode_test.sh */
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "../codemem_mode.h"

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
#define CHECK_STR(got, want) CHECK(strcmp((got), (want)) == 0, "\n  got  \"%s\"\n  want \"%s\"", (got), (want))

#define FW_A 0x10400007u /* the owner's base PS5, 10.40 */
#define FW_B 0x11600000u
#define HASH_A "5f3a9c21e0b4d7a6"
#define HASH_B "0123456789abcdef"
#define FILE_CAP 1024

/* the state file as the payload keeps it between launches ("" = no file) */
static char g_file[FILE_CAP];
static char g_line[512];

static const char *mode_s(enum cm_mode m) {
    return cm_mode_name(m);
}
static int same_state(const struct cm_state *a, const struct cm_state *b) {
    return a->valid == b->valid && a->fw == b->fw && strcmp(a->stage, b->stage) == 0 && a->good == b->good &&
           a->bad == b->bad && a->inflight == b->inflight && strcmp(a->reason, b->reason) == 0;
}
static struct cm_state read_file(void) {
    struct cm_state st;
    (void)cm_parse(g_file, strlen(g_file), &st);
    return st;
}
static void write_file(const struct cm_state *st) {
    const size_t n = cm_format(st, g_file, sizeof(g_file));
    CHECK(n > 0 && n == strlen(g_file), "the state file was not written (%zu)", n);
    struct cm_state back;
    CHECK(cm_parse(g_file, n, &back) == 1 && same_state(&back, st), "the written file does not read back:\n%s", g_file);
}

/* the start of a launch, as the payload does it: the file read, codemem_start, the file written, the mode picked and
 * its line. Checks that the pick is the same before and after codemem_start, and that a second start changes nothing */
static enum cm_mode launch(uint32_t fw, const char *hash, int off_switch, int *ev) {
    struct cm_state st = read_file();
    const enum cm_mode before = codemem_mode_pick(&st, fw, hash, off_switch);
    *ev = codemem_start(&st, fw, hash);
    const enum cm_mode m = codemem_mode_pick(&st, fw, hash, off_switch);
    CHECK(m == before, "the pick changed with codemem_start: %s before, %s after", mode_s(before), mode_s(m));
    struct cm_state again = st;
    CHECK(codemem_start(&again, fw, hash) == CM_START_SAME && same_state(&again, &st), "a second start changed it");
    CHECK(st.valid && st.fw == fw && !st.inflight, "after the start: valid %d fw %#x inflight %d", st.valid,
          (unsigned)st.fw, st.inflight);
    write_file(&st);
    codemem_mode_line(&st, m, off_switch, g_line, sizeof(g_line));
    return m;
}
/* the end of a launch: what the payload marks in the file */
enum { R_INUSE_CRASH, R_GOOD, R_BAD, R_WORLD_NEUTRAL };
static void result(int r, const char *why) {
    struct cm_state st = read_file();
    CHECK(st.valid, "no state at the end of a launch");
    if (r == R_INUSE_CRASH) { /* the block taken, then the game never reaches the world: only the mark stays */
        codemem_inflight(&st);
    } else if (r == R_GOOD) {
        codemem_inflight(&st);
        write_file(&st); /* the mark is in the file while the game loads */
        codemem_good(&st);
    } else if (r == R_WORLD_NEUTRAL) {
        codemem_inflight(&st);
        write_file(&st);
        codemem_world(&st);
    } else {
        codemem_bad(&st, why);
    }
    write_file(&st);
}

static const char *const LINE_TRIAL_NEW_A =
    "code memory: mode TRIAL (firmware 0x10400007, stage " HASH_A ": not proven on this console yet) - patches get step "
    "1's room at this launch";
static const char *const LINE_OFF_SWITCH =
    "code memory: mode OFF (/data/viceFx/ps5-fg-codemem-off is there) - everything goes into the code padding as before";
#define WHY_EXEC "it could not be made executable (50 tries, read back 3)"

static void test_new_console_and_file_format(void) {
    int ev = -1;
    g_file[0] = 0;
    CHECK(launch(FW_A, HASH_A, 0, &ev) == CM_TRIAL && ev == CM_START_NEW, "new console: %d", ev);
    CHECK_STR(g_line, LINE_TRIAL_NEW_A);
    CHECK_STR(g_file, "# ps5-fg code memory (VI-Patch step 2): the launches counted on this console. Delete this file to "
                      "start again with a trial launch.\n"
                      "firmware 0x10400007\nstage " HASH_A "\ngood 0\nbad 0\ninflight 0\nreason\n");
    /* the same console again with nothing counted: still TRIAL, nothing new */
    CHECK(launch(FW_A, HASH_A, 0, &ev) == CM_TRIAL && ev == CM_START_SAME, "second start: %d", ev);
    /* no file at all (NULL) reads as no state */
    struct cm_state st;
    CHECK(cm_parse(NULL, 0, &st) == 0 && !st.valid, "NULL file");
    CHECK(codemem_mode_pick(&st, FW_A, HASH_A, 0) == CM_TRIAL, "NULL file -> TRIAL");
    CHECK(cm_format(&st, g_line, sizeof(g_line)) == 0 && g_line[0] == 0, "no state -> nothing to write");
    char small[40];
    cm_state_new(&st, FW_A, HASH_A);
    CHECK(cm_format(&st, small, sizeof(small)) == 0 && small[0] == 0, "a buffer too small -> nothing written");
}

static void test_good_and_proven(void) {
    int ev = -1;
    g_file[0] = 0;
    CHECK(launch(FW_A, HASH_A, 0, &ev) == CM_TRIAL, "trial");
    result(R_GOOD, NULL);
    CHECK(strstr(g_file, "\ngood 1\nbad 0\ninflight 0\n") != NULL, "after a good launch:\n%s", g_file);
    CHECK(launch(FW_A, HASH_A, 0, &ev) == CM_PROVEN && ev == CM_START_SAME, "one good launch -> PROVEN");
    CHECK_STR(g_line, "code memory: mode PROVEN (firmware 0x10400007, 1 good launch) - the launch hook and the module "
                      "loader go into mapped memory");
    for (int i = 0; i < 3; i++) {
        result(R_GOOD, NULL);
        CHECK(launch(FW_A, HASH_A, 0, &ev) == CM_PROVEN, "PROVEN stays");
    }
    CHECK_STR(g_line, "code memory: mode PROVEN (firmware 0x10400007, 4 good launches) - the launch hook and the module "
                      "loader go into mapped memory");
    /* a launch that reaches the world but is neither good nor bad changes nothing */
    result(R_WORLD_NEUTRAL, NULL);
    CHECK(launch(FW_A, HASH_A, 0, &ev) == CM_PROVEN && ev == CM_START_SAME && read_file().good == 4, "neutral: %d", ev);
}

static void test_firmware_and_stage_change(void) {
    int ev = -1;
    snprintf(g_file, sizeof(g_file), "firmware 0x10400007\nstage %s\ngood 4\nbad 0\ninflight 0\nreason\n", HASH_A);
    CHECK(launch(FW_B, HASH_A, 0, &ev) == CM_TRIAL && ev == CM_START_FW, "firmware change: %d", ev);
    struct cm_state st = read_file();
    CHECK(st.fw == FW_B && st.good == 0 && st.bad == 0 && strcmp(st.stage, HASH_A) == 0, "a fresh state on FW_B");
    CHECK_STR(g_line, "code memory: mode TRIAL (firmware 0x11600000, stage " HASH_A ": not proven on this console yet) - "
                      "patches get step 1's room at this launch");

    snprintf(g_file, sizeof(g_file), "firmware 0x10400007\nstage %s\ngood 4\nbad 0\ninflight 0\nreason\n", HASH_A);
    CHECK(launch(FW_A, HASH_B, 0, &ev) == CM_TRIAL && ev == CM_START_STAGE, "stage change: %d", ev);
    st = read_file();
    CHECK(st.fw == FW_A && st.good == 0 && strcmp(st.stage, HASH_B) == 0, "a fresh state for stage B");

    /* OFF ends with the firmware, with the stage, or with the file deleted - and not by itself */
    const char *off = "firmware 0x10400007\nstage " HASH_A "\ngood 0\nbad 2\ninflight 0\nreason " WHY_EXEC "\n";
    snprintf(g_file, sizeof(g_file), "%s", off);
    CHECK(launch(FW_A, HASH_A, 0, &ev) == CM_OFF && ev == CM_START_SAME, "OFF stays");
    CHECK(launch(FW_A, HASH_A, 0, &ev) == CM_OFF, "OFF stays at the next launch too");
    snprintf(g_file, sizeof(g_file), "%s", off);
    CHECK(launch(FW_B, HASH_A, 0, &ev) == CM_TRIAL && ev == CM_START_FW, "OFF ends with a new firmware");
    snprintf(g_file, sizeof(g_file), "%s", off);
    CHECK(launch(FW_A, HASH_B, 0, &ev) == CM_TRIAL && ev == CM_START_STAGE, "OFF ends with a new stage");
    g_file[0] = 0;
    CHECK(launch(FW_A, HASH_A, 0, &ev) == CM_TRIAL && ev == CM_START_NEW, "OFF ends with the file deleted");
    /* the hash is compared as the file keeps it: an empty one is "-", a space becomes '_' */
    g_file[0] = 0;
    CHECK(launch(FW_A, "", 0, &ev) == CM_TRIAL && strcmp(read_file().stage, "-") == 0, "empty hash -> \"-\"");
    CHECK(launch(FW_A, NULL, 0, &ev) == CM_TRIAL && ev == CM_START_SAME, "NULL hash = empty hash");
    CHECK(launch(FW_A, "a b", 0, &ev) == CM_TRIAL && ev == CM_START_STAGE && strcmp(read_file().stage, "a_b") == 0,
          "\"a b\" -> \"a_b\"");
}

static void test_bad_launches(void) {
    int ev = -1;
    /* TRIAL: one bad -> TRIAL with the reason; the second -> OFF */
    g_file[0] = 0;
    CHECK(launch(FW_A, HASH_A, 0, &ev) == CM_TRIAL, "trial");
    result(R_BAD, WHY_EXEC);
    CHECK(launch(FW_A, HASH_A, 0, &ev) == CM_TRIAL && ev == CM_START_SAME, "one bad -> TRIAL");
    CHECK_STR(g_line, "code memory: mode TRIAL (firmware 0x10400007, stage " HASH_A ": the last launch failed: " WHY_EXEC
                      ") - patches get step 1's room at this launch");
    result(R_BAD, WHY_EXEC);
    CHECK(launch(FW_A, HASH_A, 0, &ev) == CM_OFF, "two bad in a row -> OFF");
    CHECK_STR(g_line, "code memory: mode OFF (2 launches failed: " WHY_EXEC ") - everything goes into the code padding as "
                      "before. Delete /data/viceFx/ps5-fg/codemem.txt to try again");

    /* TRIAL: bad, then good -> PROVEN; the bad count is gone, the reason kept */
    g_file[0] = 0;
    launch(FW_A, HASH_A, 0, &ev);
    result(R_BAD, "the bytes differ");
    CHECK(launch(FW_A, HASH_A, 0, &ev) == CM_TRIAL, "one bad");
    result(R_GOOD, NULL);
    CHECK(launch(FW_A, HASH_A, 0, &ev) == CM_PROVEN, "bad then good -> PROVEN");
    struct cm_state st = read_file();
    CHECK(st.good == 1 && st.bad == 0 && strcmp(st.reason, "the bytes differ") == 0, "good %u bad %u reason \"%s\"",
          (unsigned)st.good, (unsigned)st.bad, st.reason);

    /* PROVEN + one bad -> TRIAL; another -> OFF */
    result(R_GOOD, NULL);
    CHECK(launch(FW_A, HASH_A, 0, &ev) == CM_PROVEN, "PROVEN, 2 good");
    result(R_BAD, "the game could not open " CM_IMAGE_PATH);
    CHECK(launch(FW_A, HASH_A, 0, &ev) == CM_TRIAL, "PROVEN + one bad -> TRIAL");
    st = read_file();
    CHECK(st.good == 0 && st.bad == 1, "PROVEN + bad: good %u bad %u", (unsigned)st.good, (unsigned)st.bad);
    result(R_BAD, CM_WHY_TIMEOUT);
    CHECK(launch(FW_A, HASH_A, 0, &ev) == CM_OFF, "PROVEN, bad, bad -> OFF");
    CHECK_STR(g_line, "code memory: mode OFF (2 launches failed: " CM_WHY_TIMEOUT ") - everything goes into the code "
                      "padding as before. Delete /data/viceFx/ps5-fg/codemem.txt to try again");

    /* a reason over several lines is kept on one; a long one is cut */
    g_file[0] = 0;
    launch(FW_A, HASH_A, 0, &ev);
    result(R_BAD, " line one\nline two\r");
    CHECK(strcmp(read_file().reason, "line one line two") == 0, "reason \"%s\"", read_file().reason);
    char longwhy[400];
    memset(longwhy, 'x', sizeof(longwhy) - 1);
    longwhy[sizeof(longwhy) - 1] = 0;
    g_file[0] = 0;
    launch(FW_A, HASH_A, 0, &ev);
    result(R_BAD, longwhy);
    CHECK(strlen(read_file().reason) == CM_REASON_MAX - 1, "reason cut to %u: %zu", CM_REASON_MAX - 1,
          strlen(read_file().reason));
    /* the counters stop at CM_COUNT_MAX */
    snprintf(g_file, sizeof(g_file), "firmware 0x10400007\nstage %s\ngood %u\nbad 0\n", HASH_A, CM_COUNT_MAX);
    result(R_GOOD, NULL);
    CHECK(read_file().good == CM_COUNT_MAX, "good stops at CM_COUNT_MAX");
    snprintf(g_file, sizeof(g_file), "firmware 0x10400007\nstage %s\ngood 0\nbad %u\n", HASH_A, CM_COUNT_MAX);
    result(R_BAD, "x");
    CHECK(read_file().bad == CM_COUNT_MAX, "bad stops at CM_COUNT_MAX");
}

static void test_suspect(void) {
    int ev = -1;
    /* TRIAL: the block taken, the game never reaches the world -> the next start counts it as bad */
    g_file[0] = 0;
    CHECK(launch(FW_A, HASH_A, 0, &ev) == CM_TRIAL, "trial");
    result(R_INUSE_CRASH, NULL);
    CHECK(strstr(g_file, "\ninflight 1\n") != NULL, "the in-flight mark is in the file:\n%s", g_file);
    CHECK(launch(FW_A, HASH_A, 0, &ev) == CM_TRIAL && ev == CM_START_SUSPECT, "suspect in TRIAL: %d", ev);
    struct cm_state st = read_file();
    CHECK(st.bad == 1 && st.good == 0 && !st.inflight && strcmp(st.reason, CM_WHY_SUSPECT) == 0,
          "suspect counted as bad: bad %u inflight %d reason \"%s\"", (unsigned)st.bad, st.inflight, st.reason);
    CHECK_STR(g_line, "code memory: mode TRIAL (firmware 0x10400007, stage " HASH_A ": the last launch failed: "
                      CM_WHY_SUSPECT ") - patches get step 1's room at this launch");
    /* a second crash: two launches, not a loop -> OFF */
    result(R_INUSE_CRASH, NULL);
    CHECK(launch(FW_A, HASH_A, 0, &ev) == CM_OFF && ev == CM_START_SUSPECT, "two suspects -> OFF");
    /* the same from the file's text alone: the pick sees it before the start */
    struct cm_state t;
    const char *crash2 = "firmware 0x10400007\nstage " HASH_A "\ngood 0\nbad 1\ninflight 1\n";
    cm_parse(crash2, strlen(crash2), &t);
    CHECK(t.valid && t.inflight, "the text reads");
    CHECK(codemem_mode_pick(&t, FW_A, HASH_A, 0) == CM_OFF, "bad 1 + in flight in TRIAL -> OFF");

    /* PROVEN: the mark is dropped (the player closed the game in its menu) */
    snprintf(g_file, sizeof(g_file), "firmware 0x10400007\nstage %s\ngood 3\nbad 0\ninflight 1\nreason\n", HASH_A);
    CHECK(launch(FW_A, HASH_A, 0, &ev) == CM_PROVEN && ev == CM_START_DROPPED, "suspect in PROVEN: %d", ev);
    st = read_file();
    CHECK(st.good == 3 && st.bad == 0 && !st.inflight, "PROVEN kept: good %u bad %u", (unsigned)st.good,
          (unsigned)st.bad);
    /* a good launch clears the mark too */
    g_file[0] = 0;
    launch(FW_A, HASH_A, 0, &ev);
    result(R_GOOD, NULL);
    CHECK(!read_file().inflight, "good clears the mark");
    /* a mark left on another firmware or stage counts for nothing */
    snprintf(g_file, sizeof(g_file), "firmware 0x10400007\nstage %s\ngood 0\nbad 1\ninflight 1\n", HASH_A);
    CHECK(launch(FW_B, HASH_A, 0, &ev) == CM_TRIAL && ev == CM_START_FW && read_file().bad == 0, "mark on another fw");
    snprintf(g_file, sizeof(g_file), "firmware 0x10400007\nstage %s\ngood 0\nbad 1\ninflight 1\n", HASH_A);
    CHECK(launch(FW_A, HASH_B, 0, &ev) == CM_TRIAL && ev == CM_START_STAGE && read_file().bad == 0, "another stage");
}

static void test_off_switch(void) {
    int ev = -1;
    snprintf(g_file, sizeof(g_file), "firmware 0x10400007\nstage %s\ngood 4\nbad 0\ninflight 0\nreason\n", HASH_A);
    CHECK(launch(FW_A, HASH_A, 1, &ev) == CM_OFF && ev == CM_START_SAME, "switch on a PROVEN console -> OFF");
    CHECK_STR(g_line, LINE_OFF_SWITCH);
    CHECK(read_file().good == 4, "the switch does not touch the counts");
    CHECK(launch(FW_A, HASH_A, 0, &ev) == CM_PROVEN, "switch removed -> PROVEN again");
    g_file[0] = 0;
    CHECK(launch(FW_A, HASH_A, 1, &ev) == CM_OFF && ev == CM_START_NEW, "switch on a new console -> OFF");
    CHECK_STR(g_line, LINE_OFF_SWITCH);
    snprintf(g_file, sizeof(g_file), "firmware 0x10400007\nstage %s\ngood 0\nbad 2\nreason x\n", HASH_A);
    CHECK(launch(FW_A, HASH_A, 1, &ev) == CM_OFF, "switch and two bad -> OFF");
    CHECK_STR(g_line, LINE_OFF_SWITCH);
    /* the last launch's mark is still counted under the switch: that launch was a TRIAL */
    snprintf(g_file, sizeof(g_file), "firmware 0x10400007\nstage %s\ngood 0\nbad 0\ninflight 1\n", HASH_A);
    CHECK(launch(FW_A, HASH_A, 1, &ev) == CM_OFF && ev == CM_START_SUSPECT && read_file().bad == 1, "suspect + switch");
}

/* a damaged file is no state: TRIAL as on a new console, whatever its counts said */
static void test_damaged(void) {
    static const char *const bad[] = {
        "garbage\n",
        "stage " HASH_A "\ngood 0\nbad 2\n",                               /* no firmware */
        "firmware 0x10400007\ngood 0\nbad 2\n",                            /* no stage */
        "firmware 0x10400007\nstage " HASH_A "\nbad 2\n",                  /* no good */
        "firmware 0x10400007\nstage " HASH_A "\ngood 0\n",                 /* no bad */
        "firmware 0x10400007\nstage " HASH_A "\ngood 0\nbad 2\nbad 2\n",   /* a key twice */
        "firmware 0x10400007\nstage " HASH_A "\ngood x\nbad 2\n",
        "firmware 0x10400007\nstage " HASH_A "\ngood -1\nbad 2\n",
        "firmware 0x10400007\nstage " HASH_A "\ngood 1000001\nbad 2\n",
        "firmware 0x10400007\nstage " HASH_A "\ngood 0\nbad 99999999999999999999999\n",
        "firmware 0x10400007\nstage " HASH_A "\ngood 0\nbad\n",
        "firmware 0xZZ\nstage " HASH_A "\ngood 0\nbad 2\n",
        "firmware 0x\nstage " HASH_A "\ngood 0\nbad 2\n",
        "firmware 0x100000000\nstage " HASH_A "\ngood 0\nbad 2\n",
        "firmware 0x10400007\nstage " HASH_A "\ngood 0\nbad 2\ninflight 2\n",
        "firmware 0x10400007\nstage " HASH_A "\ngood 0\nbad 2\ninflight\n",
        "firmware 0x10400007\nstage a b\ngood 0\nbad 2\n",
        "firmware 0x10400007\nstage\ngood 0\nbad 2\n",
        "firmware 0x10400007\nstage 0123456789abcdef0123456789abcdefX\ngood 0\nbad 2\n", /* 33 characters */
        "firmware 0x10400007\nstage " HASH_A "\ngood 0 1\nbad 2\n",
        "\n\n# only comments\n",
    };
    for (size_t i = 0; i < sizeof(bad) / sizeof(bad[0]); i++) {
        struct cm_state st;
        CHECK(cm_parse(bad[i], strlen(bad[i]), &st) == 0 && !st.valid, "damaged file %zu read as a state", i);
        CHECK(codemem_mode_pick(&st, FW_A, HASH_A, 0) == CM_TRIAL, "damaged file %zu -> TRIAL", i);
        snprintf(g_file, sizeof(g_file), "%s", bad[i]);
        int ev = -1;
        CHECK(launch(FW_A, HASH_A, 0, &ev) == CM_TRIAL && ev == CM_START_NEW, "damaged file %zu: start %d", i, ev);
        CHECK_STR(g_line, LINE_TRIAL_NEW_A);
    }
    /* a NUL inside, and a file longer than CM_FILE_MAX */
    static const char nul[] = "firmware 0x10400007\nstage " HASH_A "\ngood 1\nbad 0\n\0\n";
    struct cm_state st;
    CHECK(cm_parse(nul, sizeof(nul) - 1, &st) == 0, "a NUL inside");
    char big[CM_FILE_MAX + 64];
    int w = snprintf(big, sizeof(big), "firmware 0x10400007\nstage %s\ngood 1\nbad 0\n", HASH_A);
    CHECK(cm_parse(big, (size_t)w, &st) == 1 && st.good == 1, "the short file reads");
    while (w < (int)CM_FILE_MAX + 1)
        big[w++] = '#';
    CHECK(cm_parse(big, (size_t)w, &st) == 0 && !st.valid, "a file over CM_FILE_MAX");
    CHECK(cm_parse(big, CM_FILE_MAX, &st) == 1, "a file of exactly CM_FILE_MAX bytes");
}

/* what is read, not refused: CRLF, a BOM, comments, spaces, unknown keys, no last '\n', decimal or upper-case hex */
static void test_tolerated(void) {
    struct cm_state st;
    const char *crlf = "\xef\xbb\xbf# hand-edited\r\n\r\n  firmware   0X1040000A  \r\nstage\t" HASH_A "\r\nlater_key 7"
                       "\r\ngood 2\r\nbad 0\r\ninflight 0\r\nreason  two  words \tand a tab";
    CHECK(cm_parse(crlf, strlen(crlf), &st) == 1, "CRLF + BOM + comments");
    CHECK(st.fw == 0x1040000Au && strcmp(st.stage, HASH_A) == 0 && st.good == 2 && st.bad == 0 && !st.inflight,
          "values: fw %#x good %u", (unsigned)st.fw, (unsigned)st.good);
    CHECK_STR(st.reason, "two  words  and a tab");
    const char *dec = "firmware 272629767\nstage " HASH_A "\ngood 1\nbad 0";
    CHECK(cm_parse(dec, strlen(dec), &st) == 1 && st.fw == FW_A && !st.inflight && st.reason[0] == 0,
          "decimal firmware, no inflight / reason lines");
    CHECK(codemem_mode_pick(&st, FW_A, HASH_A, 0) == CM_PROVEN, "that file is PROVEN");
    char longr[300];
    int w = snprintf(longr, sizeof(longr), "firmware 0x10400007\nstage %s\ngood 0\nbad 1\nreason ", HASH_A);
    while (w < (int)sizeof(longr) - 2)
        longr[w++] = 'r';
    longr[w] = 0;
    CHECK(cm_parse(longr, (size_t)w, &st) == 1 && strlen(st.reason) == CM_REASON_MAX - 1, "a long reason is cut");
}

/* ---- 4.2: the answer ---- */

#define EB_BASE UINT64_C(0x7ff000000)
#define EB_SIZE UINT64_C(0xe7c8000) /* the eboot's span (reg_shared.h REG_VA_EBOOT_END) */
#define IMG_BYTES 6164u
#define IMG_SUM UINT64_C(0x5ab1e5e9c0ffee17)
static const struct cm_expect X = {IMG_BYTES, IMG_SUM, EB_BASE, EB_SIZE};
static struct cm_asked asked_ok(void) {
    struct cm_asked a = {0, 0, 7, UINT64_C(0x182800000), UINT64_C(0x200000000), IMG_BYTES, IMG_SUM};
    return a;
}

static void check_fails(const struct cm_asked *a, const struct cm_exec *e, enum cm_check want, const char *why) {
    char got[CM_REASON_MAX];
    const enum cm_check c = codemem_answer(a, &X, e, got, sizeof(got));
    CHECK(c == want && codemem_check_failed(c), "check %d, want %d (%s)", (int)c, (int)want, got);
    CHECK_STR(got, why);
}

static void test_answer(void) {
    char why[CM_REASON_MAX];
    struct cm_asked a = asked_ok();
    const struct cm_exec ok1 = {0, 7, 1}, ok_more = {0, 0x37, 3};
    CHECK(codemem_answer(&a, &X, NULL, why, sizeof(why)) == CM_CK_EXEC && why[0] == 0, "all pass, not executable yet");
    CHECK(!codemem_check_failed(CM_CK_EXEC) && !codemem_check_failed(CM_CK_USE), "EXEC / USE are not failures");
    CHECK(codemem_answer(&a, &X, &ok1, why, sizeof(why)) == CM_CK_USE && why[0] == 0, "all pass -> use the block");
    CHECK(codemem_answer(&a, &X, &ok_more, why, sizeof(why)) == CM_CK_USE, "read back 0x37 has 7");

    /* the table, check by check */
    a = asked_ok(), a.alloc_rc = (int32_t)0x80020023u, a.base = 0, a.phys = 0;
    check_fails(&a, NULL, CM_CK_MAP, "the game could not map it (alloc rc 0x80020023, map rc 0)");
    a = asked_ok(), a.map_rc = (int32_t)0x80020016u, a.base = 0;
    check_fails(&a, NULL, CM_CK_MAP, "the game could not map it (alloc rc 0, map rc 0x80020016)");
    a = asked_ok(), a.map_rc = -1;
    check_fails(&a, NULL, CM_CK_MAP, "the game could not map it (alloc rc 0, map rc 0xffffffff)");
    struct cm_asked none; /* skip_load (the "alloc" test switch): the stage reports nothing */
    memset(&none, 0, sizeof(none));
    check_fails(&none, NULL, CM_CK_MAP, "the game could not map it (alloc rc 0, map rc 0, block at 0)");
    a = asked_ok(), a.base = UINT64_C(0x200010000);
    check_fails(&a, NULL, CM_CK_MAP, "the game could not map it (alloc rc 0, map rc 0, block at 0x200010000)");
    a = asked_ok(), a.base = EB_BASE + 0x20000;
    check_fails(&a, NULL, CM_CK_MAP, "the game could not map it (alloc rc 0, map rc 0, block at 0x7ff020000)");
    a = asked_ok(), a.base = UINT64_C(0x80d7c0000); /* aligned, over the eboot's last 0x8000 bytes */
    check_fails(&a, NULL, CM_CK_MAP, "the game could not map it (alloc rc 0, map rc 0, block at 0x80d7c0000)");
    a = asked_ok(), a.base = UINT64_C(0xfffffffffffe0000); /* its end wraps */
    check_fails(&a, NULL, CM_CK_MAP, "the game could not map it (alloc rc 0, map rc 0, block at 0xfffffffffffe0000)");
    a = asked_ok(), a.base = EB_BASE - 0x20000; /* ends where the eboot starts */
    CHECK(codemem_answer(&a, &X, NULL, why, sizeof(why)) == CM_CK_EXEC, "a block right below the eboot: %s", why);
    a = asked_ok(), a.base = UINT64_C(0x80d7e0000); /* the first aligned place past the eboot's end */
    CHECK(codemem_answer(&a, &X, NULL, why, sizeof(why)) == CM_CK_EXEC, "a block right past the eboot: %s", why);

    a = asked_ok(), a.open_rc = -1, a.got = 0, a.sum = UINT64_C(1469598103934665603);
    check_fails(&a, NULL, CM_CK_OPEN, "the game could not open /data/viceFx/ps5-fg/stage.img");
    CHECK(strstr(codemem_hint(CM_CK_OPEN), "ShadowMount+") != NULL, "the open hint names ShadowMount+");
    CHECK(codemem_hint(CM_CK_MAP)[0] == 0 && codemem_hint(CM_CK_NOEXEC)[0] == 0, "no hint for the other checks");
    a = asked_ok(), a.open_rc = 0; /* fd 0 is a file */
    CHECK(codemem_answer(&a, &X, NULL, why, sizeof(why)) == CM_CK_EXEC, "fd 0 passes");
    a = asked_ok(), a.got = 4096;
    check_fails(&a, NULL, CM_CK_SHORT, "the game read 4096 of 6164 bytes");
    a = asked_ok(), a.got = 0;
    check_fails(&a, NULL, CM_CK_SHORT, "the game read 0 of 6164 bytes");
    a = asked_ok(), a.sum ^= 1;
    check_fails(&a, NULL, CM_CK_SUM, "the bytes differ");

    a = asked_ok();
    const struct cm_exec e_miss = {-1, 3, 50}, e_rw = {0, 3, 1}, e_none = {0, -1, 2}, e_skip = {-1, -1, 0},
                         e_rx = {0, 5, 1}, e_rc = {-1, 7, 50};
    check_fails(&a, &e_miss, CM_CK_NOEXEC, WHY_EXEC);
    check_fails(&a, &e_rw, CM_CK_NOEXEC, "it could not be made executable (1 try, read back 3)");
    check_fails(&a, &e_none, CM_CK_NOEXEC, "it could not be made executable (2 tries, read back -1)");
    check_fails(&a, &e_skip, CM_CK_NOEXEC, "it could not be made executable (0 tries, read back -1)");
    check_fails(&a, &e_rx, CM_CK_NOEXEC, "it could not be made executable (1 try, read back 5)");
    check_fails(&a, &e_rc, CM_CK_NOEXEC, "it could not be made executable (50 tries, read back 7)");

    /* in order: the first failing check gives the reason */
    a = asked_ok(), a.alloc_rc = -1, a.open_rc = -1, a.got = 1, a.sum = 2;
    check_fails(&a, &e_miss, CM_CK_MAP, "the game could not map it (alloc rc 0xffffffff, map rc 0)");
    a = asked_ok(), a.open_rc = -1, a.got = 1, a.sum = 2;
    check_fails(&a, &e_miss, CM_CK_OPEN, "the game could not open /data/viceFx/ps5-fg/stage.img");
    a = asked_ok(), a.got = 1, a.sum = 2;
    check_fails(&a, &e_miss, CM_CK_SHORT, "the game read 1 of 6164 bytes");
    a = asked_ok(), a.sum = 2;
    check_fails(&a, &ok1, CM_CK_SUM, "the bytes differ");

    /* a short reason buffer is cut and ended; none at all is allowed */
    a = asked_ok(), a.got = 4096;
    char tiny[10];
    CHECK(codemem_answer(&a, &X, NULL, tiny, sizeof(tiny)) == CM_CK_SHORT && strcmp(tiny, "the game ") == 0,
          "cut: \"%s\"", tiny);
    CHECK(codemem_answer(&a, &X, NULL, NULL, 0) == CM_CK_SHORT, "no reason buffer");
}

static void test_fallback_and_readback(void) {
    char line[512];
    const uint64_t base = UINT64_C(0x8a8800000), orig = UINT64_C(0x81234a0c0), place = base + 0x8f6a000u;
    uint64_t ans = 0;
    CHECK(codemem_fallback(1, place, orig, &ans) == CM_FB_PADDING && ans == place, "fits -> the padding place");
    codemem_fallback_line(CM_FB_PADDING, "the bytes differ", 0x8f6a000u, line, sizeof(line));
    CHECK_STR(line, "code memory: NOT USED at this launch: the bytes differ. The launch hook went into the code padding "
                    "at 0x8f6a000 as before; frame generation starts normally");
    CHECK(codemem_fallback(0, place, orig, &ans) == CM_FB_GAME && ans == orig, "does not fit -> the game's function");
    codemem_fallback_line(CM_FB_GAME, WHY_EXEC, 0, line, sizeof(line));
    CHECK_STR(line, "code memory: NOT USED at this launch: " WHY_EXEC ", and the code padding has no room for the launch "
                    "hook beside your patches: the game runs WITHOUT frame generation at this launch. The next launch "
                    "uses the old placement and skips the patches that do not fit");
    CHECK(codemem_fallback(1, 0, orig, &ans) == CM_FB_GAME && ans == orig, "no padding place -> the game's function");
    char small[16];
    CHECK(codemem_fallback_line(CM_FB_PADDING, "x", 0x8f6a000u, small, sizeof(small)) == sizeof(small) - 1 &&
              strlen(small) == sizeof(small) - 1,
          "a cut line is ended");

    /* the read-back of the stage's target */
    CHECK(codemem_readback(base, 0) == CM_RB_WAIT, "target 0: not taken yet");
    CHECK(codemem_readback(UINT64_C(0x200000000), UINT64_C(0x200000000)) == CM_RB_TAKEN, "target = answer: in use");
    CHECK(codemem_readback(UINT64_C(0x200000000), orig) == CM_RB_OTHER, "target = the game's function: timed out");
    CHECK(codemem_readback(place, place) == CM_RB_TAKEN, "the fallback answer taken");

    /* the good-launch verdict at the world */
    char why[CM_REASON_MAX];
    CHECK(codemem_loader_ran(1, 0, 1, why, sizeof(why)) == 1 && why[0] == 0, "created, rc 0, alloc done -> good");
    CHECK(codemem_loader_ran(0, 0, 1, why, sizeof(why)) == 0, "not created -> bad");
    CHECK_STR(why, "the module loader did not run from code memory (created 0, rc 0, alloc done 1)");
    CHECK(codemem_loader_ran(1, (int32_t)0x80020023u, 1, why, sizeof(why)) == 0, "create rc -> bad");
    CHECK_STR(why, "the module loader did not run from code memory (created 1, rc 0x80020023, alloc done 1)");
    CHECK(codemem_loader_ran(1, 0, 0, why, sizeof(why)) == 0, "alloc not done -> bad");
}

/* the console rounds of section 7, on paper: what the payload's calls do to the file */
static void test_rounds(void) {
    int ev = -1;
    char why[CM_REASON_MAX], line[512];
    uint64_t ans = 0;
    /* C1: no state, the stage asks, every check passes, the block is taken, the loader runs from it -> PROVEN */
    g_file[0] = 0;
    CHECK(launch(FW_A, HASH_A, 0, &ev) == CM_TRIAL, "C1 trial");
    struct cm_asked a = asked_ok();
    const struct cm_exec ok = {0, 7, 1};
    CHECK(codemem_answer(&a, &X, NULL, why, sizeof(why)) == CM_CK_EXEC, "C1 exec next");
    CHECK(codemem_answer(&a, &X, &ok, why, sizeof(why)) == CM_CK_USE, "C1 use");
    CHECK(codemem_readback(a.base, a.base) == CM_RB_TAKEN, "C1 taken");
    struct cm_state st = read_file();
    codemem_inflight(&st);
    write_file(&st);
    CHECK(codemem_loader_ran(1, 0, 1, why, sizeof(why)), "C1 loader ran");
    st = read_file();
    codemem_good(&st);
    write_file(&st);
    CHECK(launch(FW_A, HASH_A, 0, &ev) == CM_PROVEN, "C2 PROVEN");

    /* C3c: "exec" twice in a row -> the fallback each time (it fits: TRIAL), then OFF; the file deleted -> TRIAL */
    g_file[0] = 0;
    for (int i = 0; i < 2; i++) {
        CHECK(launch(FW_A, HASH_A, 0, &ev) == CM_TRIAL, "C3c launch %d TRIAL", i + 1);
        const struct cm_exec skip = {-1, -1, 0};
        const enum cm_check c = codemem_answer(&a, &X, &skip, why, sizeof(why));
        CHECK(c == CM_CK_NOEXEC, "C3c exec fails");
        CHECK(codemem_fallback(1, UINT64_C(0x8a8800000) + 0x8f6a000u, 1, &ans) == CM_FB_PADDING, "C3c padding");
        st = read_file();
        codemem_bad(&st, why);
        write_file(&st);
    }
    CHECK(launch(FW_A, HASH_A, 0, &ev) == CM_OFF, "C3c third launch OFF");
    CHECK_STR(g_line, "code memory: mode OFF (2 launches failed: it could not be made executable (0 tries, read back -1)) "
                      "- everything goes into the code padding as before. Delete /data/viceFx/ps5-fg/codemem.txt to try again");
    g_file[0] = 0;
    CHECK(launch(FW_A, HASH_A, 0, &ev) == CM_TRIAL, "C3c file deleted -> TRIAL");

    /* C5: PROVEN with big picks, "exec" -> no room -> the game's own function, no frame generation; next TRIAL */
    snprintf(g_file, sizeof(g_file), "firmware 0x10400007\nstage %s\ngood 6\nbad 0\n", HASH_A);
    CHECK(launch(FW_A, HASH_A, 0, &ev) == CM_PROVEN, "C5 PROVEN");
    const struct cm_exec skip = {-1, -1, 0};
    CHECK(codemem_answer(&a, &X, &skip, why, sizeof(why)) == CM_CK_NOEXEC, "C5 exec fails");
    CHECK(codemem_fallback(0, 0, UINT64_C(0x81234a0c0), &ans) == CM_FB_GAME && ans == UINT64_C(0x81234a0c0), "C5 game");
    codemem_fallback_line(CM_FB_GAME, why, 0, line, sizeof(line));
    CHECK(strstr(line, "WITHOUT frame generation") != NULL, "C5 line");
    st = read_file();
    codemem_bad(&st, why);
    write_file(&st);
    CHECK(launch(FW_A, HASH_A, 0, &ev) == CM_TRIAL, "C5 next launch TRIAL");

    /* C3b: "silent" - the stage stops waiting and takes the game's own function; the read-back says so */
    CHECK(codemem_readback(a.base, UINT64_C(0x81234a0c0)) == CM_RB_OTHER, "C3b timed out");
    st = read_file();
    codemem_bad(&st, CM_WHY_TIMEOUT);
    write_file(&st);
    CHECK(launch(FW_A, HASH_A, 0, &ev) == CM_OFF, "C5 + C3b: two bad in a row -> OFF");
}

int main(void) {
    test_new_console_and_file_format();
    test_good_and_proven();
    test_firmware_and_stage_change();
    test_bad_launches();
    test_suspect();
    test_off_switch();
    test_damaged();
    test_tolerated();
    test_answer();
    test_fallback_and_readback();
    test_rounds();
    if (g_fail) {
        printf("codemem_mode_test: %d of %d checks FAILED\n", g_fail, g_checks);
        return 1;
    }
    printf("codemem_mode_test: PASS (%d checks)\n", g_checks);
    return 0;
}
