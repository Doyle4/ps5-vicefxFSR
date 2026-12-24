/* Host test of the players' XML patches: the parser (xml_patches.h) on patches/PPSA38500.xml and on edge cases, then
 * the payload's load / check / apply / list (user_patches.inc) on fake game memory, with temporary files for /data.
 *   bash native/one/tests/run_user_patches_test.sh */
#define _GNU_SOURCE
#include <dirent.h>
#include <fcntl.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>

/* what ps5fg.c gives user_patches.inc */
#define TITLE_ID "PPSA38500"
#define VA_EBOOT_END 0xe7c8000u
#define VA_APPLY_SLOT (0xa34c4e0u + 13u * 8u)
#define VA_APPLY_SLOT_PSSR (0xa34c440u + 13u * 8u)
#define GP_BASE 0x400000u
static char g_out[1 << 16];
static void out(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
static void out(const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    char line[1024];
    vsnprintf(line, sizeof(line), fmt, ap);
    va_end(ap);
    fputs(line, stdout);
    if (strlen(g_out) + strlen(line) < sizeof(g_out))
        strcat(g_out, line);
}
static uint8_t *g_mem; /* the fake eboot image: VA 0 .. VA_EBOOT_END */
static int rd(pid_t pid, uintptr_t addr, void *dst, size_t n) {
    (void)pid;
    const uintptr_t b = (uintptr_t)g_mem;
    if (addr < b || addr + n > b + VA_EBOOT_END)
        return -1;
    memcpy(dst, (const void *)addr, n);
    return 0;
}
/* as ps5fg.c's wr(): at most 64 bytes a call (its read-back buffer) - v0.5 sent longer lines whole and they failed.
 * g_fail_va (an offset into the image) makes the next write that covers it fail once: a write error mid-entry. */
static uintptr_t g_fail_va;
static int wr(pid_t pid, uintptr_t addr, const void *src, size_t n) {
    (void)pid;
    const uintptr_t b = (uintptr_t)g_mem;
    if (n > 64 || addr < b || addr + n > b + VA_EBOOT_END)
        return -1;
    if (g_fail_va && addr <= b + g_fail_va && b + g_fail_va < addr + n) {
        g_fail_va = 0;
        return -1;
    }
    memcpy((void *)addr, src, n);
    return 0;
}

#define UP_HOST_TEST 1
static char g_dir[256], g_psp[300], g_ours[300], g_list[300], g_flag[300], g_allow[300], g_allow_res[300];
static char g_pspset[300] = "/nonexistent/!_settings.xml";
#define UP_ALLOW_WEATHER g_allow
#define UP_ALLOW_RES g_allow_res
#define UP_PSP_XML g_psp
#define UP_PSP_SETTINGS g_pspset
#define UP_DIR g_ours
#define UP_LIST g_list
#define UP_FLAG_PREFIX g_flag
/* VI-Patch's page: its list, the picks, the untested switch, the trial file, the record, the cave test switch */
static char g_vp_list[300], g_vp_prefix[300], g_vp_untested[300], g_vp_trying[300], g_vp_ids[300], g_cavemove[300];
#define UP_VP_LIST g_vp_list
#define UP_VP_PREFIX g_vp_prefix
#define UP_VP_UNTESTED g_vp_untested
#define UP_VP_TRYING g_vp_trying
#define UP_VP_IDS g_vp_ids
#define UP_CAVEMOVE g_cavemove
#include "../fingerprint.h"
#include "../game_patches.h"
#include "../user_patches.inc"
/* cave.inc's, with the sizes of this build (cave_psp_test checks cave.inc's own against them). T_PIECES: mode OFF's
 * (no first stage); the stage's size is its budget until its blob is built (cave.inc ONE_STAGE_LEN). */
#define T_HOOK_LEN 3877u
#define T_LOADER_LEN 2068u
#define T_STAGE_LEN VP_STAGE_LEN_DEFAULT
static const uint32_t T_PIECES[VP_NPIECES] = {T_HOOK_LEN, T_LOADER_LEN, 53u, 303u, 36u, 181u, 51u, 0u};
/* code memory's mode at this launch and its reason (cave.inc's g_codemem_mode, g_codemem_why) */
static int g_cm_mode = VP_CM_OFF;
static char g_cm_why[160];
/* the sizes in mode `mode`, as cave.inc gives them */
static void t_sizes(int mode, uint32_t *len) {
    memcpy(len, T_PIECES, sizeof(T_PIECES));
    len[VP_P_STAGE] = T_STAGE_LEN;
    vp_mode_sizes(mode, len);
}
static void one_cave_sizes(uint32_t *len) {
    t_sizes(g_cm_mode, len);
}
static int one_codemem_mode(void) {
    return g_cm_mode;
}
static const char *one_codemem_why(void) {
    return g_cm_why;
}
/* the paths of VI-Patch's files in a test's folder */
static void vp_paths(const char *dir) {
    snprintf(g_vp_list, sizeof(g_vp_list), "%s/vp-list.txt", dir);
    snprintf(g_vp_prefix, sizeof(g_vp_prefix), "%s/vp-", dir);
    snprintf(g_vp_untested, sizeof(g_vp_untested), "%s/vp-untested", dir);
    snprintf(g_vp_trying, sizeof(g_vp_trying), "%s/vp-trying", dir);
    snprintf(g_vp_ids, sizeof(g_vp_ids), "%s/vp-ids.txt", dir);
    snprintf(g_cavemove, sizeof(g_cavemove), "%s/test-cavemove", dir);
}

static int g_fail;
#define CHECK(c, ...)                                                                                                   \
    do {                                                                                                                \
        if (!(c)) {                                                                                                     \
            g_fail++;                                                                                                   \
            printf("FAIL %s:%d: ", __FILE__, __LINE__);                                                                 \
            printf(__VA_ARGS__);                                                                                        \
            printf("\n");                                                                                               \
        }                                                                                                               \
    } while (0)

static char *slurp(const char *path, size_t *len) {
    FILE *f = fopen(path, "rb");
    if (!f)
        return NULL;
    fseek(f, 0, SEEK_END);
    const long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    char *b = malloc((size_t)n + 1);
    *len = fread(b, 1, (size_t)n, f);
    b[*len] = 0;
    fclose(f);
    return b;
}
static void put(const char *path, const char *text) {
    FILE *f = fopen(path, "wb");
    fputs(text, f);
    fclose(f);
}

/* ---- the parser ---- */
static void test_repo_xml(const char *path) {
    size_t len = 0;
    char *b = slurp(path, &len);
    CHECK(b != NULL, "cannot read %s", path);
    if (!b)
        return;
    CHECK(xp_title_ok(b, len, "PPSA38500") == 1, "title PPSA38500");
    CHECK(xp_title_ok(b, len, "PPSA99999") == 0, "an unlisted title");
    struct xp_entry e;
    static struct xp_line l;
    size_t pos = 0;
    int n = 0;
    uint32_t ids[32];
    while (xp_next_entry(b, len, &pos, &e) && n < 32) {
        CHECK(strcmp(e.appver, "01.002.001") == 0, "entry %d AppVer %s", n, e.appver);
        CHECK(strcmp(e.appelf, "eboot.bin") == 0, "entry %d AppElf %s", n, e.appelf);
        CHECK(!e.bad && !e.unsupported && e.nlines > 0, "entry %d \"%s\": bad %d unsupported %d lines %d (%s)", n,
              e.name, e.bad, e.unsupported, e.nlines, e.why);
        for (int k = 0; k < n; k++)
            CHECK(ids[k] != e.id, "entries %d and %d share an id", k, n);
        ids[n] = e.id;
        if (n == 0) {
            CHECK(strcmp(e.name, "60 FPS") == 0, "first name \"%s\"", e.name);
            CHECK(e.nlines == 3, "60 FPS lines %d", e.nlines);
            size_t lp = e.body;
            char why[XP_WHY_MAX];
            CHECK(xp_next_line(b, e.body_end, &lp, &l, why, sizeof(why)) == XP_LINE_OK, "line 1");
            CHECK(l.addr == 0x045ec831u && l.len == 8 && l.bytes[0] == 0x90 && l.bytes[7] == 0x90, "line 1 %#x+%u",
                  l.addr, l.len);
            CHECK(xp_next_line(b, e.body_end, &lp, &l, why, sizeof(why)) == XP_LINE_OK, "line 2");
            CHECK(xp_next_line(b, e.body_end, &lp, &l, why, sizeof(why)) == XP_LINE_OK, "line 3");
            CHECK(l.addr == 0x0afab4a0u && l.len == 4 && l.bytes[0] == 0x3e && l.bytes[3] == 0x39, "line 3");
            CHECK(xp_next_line(b, e.body_end, &lp, &l, why, sizeof(why)) == XP_LINE_NONE, "only 3 lines");
        }
        n++;
    }
    /* 29 since the ViceTuner port's V1 (Field of view 70 / 80 / 90 %), 31 with V2 (Quality lock, LOD lock): one entry for
     * each of game_patches.h's, as make_xml.py writes both - but fov-100, the lens's own view's (C table only) */
    CHECK(n == GP_XML_COUNT && GP_XML_COUNT == GP_COUNT - 1, "%d entries in the repo's XML (%d expected: with pssr-35, its jitter and texture bias, both ps5-presets, fx-lifetime, both weather patches, the seven Field of view, Lighter shadows, No vignette, No dark edges, No depth of field and No lens flare)", n, GP_XML_COUNT);
    /* every built-in patch is one of the repo XML's entries, line for line (make_xml.py made both) */
    free(b);
    printf("repo XML: %d entries\n", n);
}

static int one_entry(const char *xml, struct xp_entry *e) {
    size_t pos = 0;
    return xp_next_entry(xml, strlen(xml), &pos, e);
}
static int first_line(const char *xml, struct xp_line *l, char *why) {
    struct xp_entry e;
    if (!one_entry(xml, &e))
        return -1;
    size_t lp = e.body;
    return xp_next_line(xml, e.body_end, &lp, l, why, XP_WHY_MAX);
}
static int first_entry_line(const char *xml, struct xp_entry *e, struct xp_line *l, char *why) {
    if (!one_entry(xml, e))
        return -1;
    size_t lp = e->body;
    return xp_entry_line(e, xml, &lp, l, why, XP_WHY_MAX);
}
#define ENTRY(attrs, lines) "<Patch><Metadata " attrs "><PatchList>" lines "</PatchList></Metadata></Patch>"
static void test_edges(void) {
    struct xp_entry e;
    static struct xp_line l;
    char why[XP_WHY_MAX];
    CHECK(one_entry(ENTRY("Name=\"A &amp; B &lt;1&gt; &quot;q&quot; &#65;&#x42; &bogus;\" Note=\"x > y\"",
                          "<Line Type=\"bytes\" Address=\"0x500000\" Value=\"90\"/>"),
                    &e) == 1,
          "entities: parsed");
    CHECK(strcmp(e.name, "A & B <1> \"q\" AB &bogus;") == 0, "entities: \"%s\"", e.name);
    CHECK(strcmp(e.note, "x > y") == 0, "'>' inside a value: \"%s\"", e.note);
    CHECK(e.nlines == 1 && !e.bad, "entities: lines %d bad %d", e.nlines, e.bad);
    CHECK(one_entry("<Patch><Metadata Name=\"empty\" AppVer=\"01.002.001\"/></Patch>", &e) == 1 && e.nlines == 0,
          "self-closed entry");
    CHECK(first_line(ENTRY("Name=\"s\"", "<Line Type=\"bytes\" Address=\"0x500000\" Value=\"90 9 0 91\"/>"), &l,
                     why) == XP_LINE_OK && l.len == 3 && l.bytes[2] == 0x91,
          "bytes with spaces: len %u", l.len);
    CHECK(first_line(ENTRY("Name=\"s\"", "<Line Type=\"bytes\" Address=\"0x500000\" Value=\"0x9091\"/>"), &l, why) ==
                  XP_LINE_OK &&
              l.len == 2 && l.bytes[1] == 0x91,
          "bytes with 0x");
    CHECK(first_line(ENTRY("Name=\"s\"", "<Line Type=\"bytes\" Address=\"0x500000\" Value=\"909\"/>"), &l, why) ==
              XP_LINE_BAD,
          "odd hex");
    CHECK(first_line(ENTRY("Name=\"s\"", "<Line Type=\"bytes\" Address=\"0x500000\" Value=\"90zz\"/>"), &l, why) ==
              XP_LINE_BAD,
          "non-hex");
    CHECK(first_line(ENTRY("Name=\"s\"", "<Line Type=\"bytes32\" Address=\"0x500000\" Value=\"0x12345678\"/>"), &l,
                     why) == XP_LINE_OK &&
              l.len == 4 && l.bytes[0] == 0x78 && l.bytes[3] == 0x12,
          "bytes32 little-endian");
    CHECK(first_line(ENTRY("Name=\"s\"", "<Line Type=\"bytes16\" Address=\"0x500000\" Value=\"-1\"/>"), &l, why) ==
                  XP_LINE_OK &&
              l.len == 2 && l.bytes[0] == 0xff && l.bytes[1] == 0xff,
          "bytes16 -1");
    CHECK(first_line(ENTRY("Name=\"s\"", "<Line Type=\"bytes64\" Address=\"0x500000\" Value=\"258\"/>"), &l, why) ==
                  XP_LINE_OK &&
              l.len == 8 && l.bytes[0] == 2 && l.bytes[1] == 1 && l.bytes[7] == 0,
          "bytes64 decimal");
    CHECK(first_line(ENTRY("Name=\"s\"", "<Line Type=\"float32\" Address=\"0x500000\" Value=\"1.5\"/>"), &l, why) ==
                  XP_LINE_OK &&
              l.len == 4 && l.bytes[3] == 0x3f && l.bytes[2] == 0xc0,
          "float32 1.5");
    CHECK(first_line(ENTRY("Name=\"s\"", "<Line Type=\"float64\" Address=\"0x500000\" Value=\"0.5\"/>"), &l, why) ==
                  XP_LINE_OK &&
              l.len == 8 && l.bytes[7] == 0x3f && l.bytes[6] == 0xe0,
          "float64 0.5");
    CHECK(first_line(ENTRY("Name=\"s\"", "<Line Type=\"utf8\" Address=\"0x500000\" Value=\"Hi&amp;\"/>"), &l, why) ==
                  XP_LINE_OK &&
              l.len == 3 && l.bytes[2] == '&',
          "utf8");
    CHECK(first_line(ENTRY("Name=\"s\"", "<Line Type=\"mask\" Address=\"0x500000\" Value=\"90\"/>"), &l, why) ==
                  XP_LINE_UNSUPPORTED &&
              strstr(why, "mask"),
          "mask unsupported: %s", why);
    CHECK(first_line(ENTRY("Name=\"s\"", "<Line Type=\"bytes\" Value=\"90\"/>"), &l, why) == XP_LINE_BAD,
          "no address");
    CHECK(one_entry(ENTRY("Name=\"m\"", "<Line Type=\"mask\" Address=\"0x500000\" Value=\"90\"/>"
                                        "<Line Type=\"bytes\" Address=\"0x500010\" Value=\"90\"/>"),
                    &e) == 1 &&
              e.unsupported == 1 && e.nlines == 2,
          "an entry with one unsupported line");
    struct xp_entry a, c;
    one_entry(ENTRY("Name=\"x\" Note=\"one\"", "<Line Type=\"bytes\" Address=\"0x500000\" Value=\"90\"/>"), &a);
    one_entry(ENTRY("Name=\"x\" Note=\"two\"", "<Line Type=\"bytes\" Address=\"0x500000\" Value=\"90\"/>"), &c);
    CHECK(a.id == c.id, "the note does not change the id");
    one_entry(ENTRY("Name=\"x\"", "<Line Type=\"bytes\" Address=\"0x500000\" Value=\"91\"/>"), &c);
    CHECK(a.id != c.id, "a changed value changes the id");
    /* ImageBase (PS Patch System files that give addresses relative to 0): moved to the usual base 0x400000 */
    CHECK(first_entry_line(ENTRY("Name=\"ib\" ImageBase=\"0x00000000\"",
                                 "<Line Type=\"bytes\" Address=\"0x00a724cd\" Value=\"90\"/>"),
                           &e, &l, why) == XP_LINE_OK &&
              e.imagebase == 0 && l.addr == 0x00e724cdu && !e.bad,
          "ImageBase 0: %#x (imagebase %#x)", l.addr, e.imagebase);
    CHECK(first_line(ENTRY("Name=\"ib\" ImageBase=\"0x00000000\"",
                           "<Line Type=\"bytes\" Address=\"0x00a724cd\" Value=\"90\"/>"),
                     &l, why) == XP_LINE_OK &&
              l.addr == 0x00a724cdu,
          "xp_next_line still gives the address as written");
    one_entry(ENTRY("Name=\"ib\" ImageBase=\"0x0\"", "<Line Type=\"bytes\" Address=\"0x00a724cd\" Value=\"90\"/>"), &a);
    one_entry(ENTRY("Name=\"ib\"", "<Line Type=\"bytes\" Address=\"0x00e724cd\" Value=\"90\"/>"), &c);
    CHECK(a.id == c.id, "the same patch with ImageBase 0 has the id of the one at the usual base");
    one_entry(ENTRY("Name=\"x\" ImageBase=\"0x400000\"", "<Line Type=\"bytes\" Address=\"0x500000\" Value=\"90\"/>"),
              &c);
    one_entry(ENTRY("Name=\"x\"", "<Line Type=\"bytes\" Address=\"0x500000\" Value=\"90\"/>"), &a);
    CHECK(a.id == c.id && c.imagebase == XP_BASE && a.imagebase == XP_BASE,
          "ImageBase 0x400000 is the same as none (ids %08x %08x)", a.id, c.id);
    CHECK(first_entry_line(ENTRY("Name=\"ib\" ImageBase=\"0x800000\"",
                                 "<Line Type=\"bytes\" Address=\"0x00500000\" Value=\"90\"/>"),
                           &e, &l, why) == XP_LINE_BAD &&
              strstr(why, "below its ImageBase") && e.bad,
          "an address below its ImageBase: %s", why);
    CHECK(first_entry_line(ENTRY("Name=\"ib\" ImageBase=\"0x0\"",
                                 "<Line Type=\"bytes\" Address=\"0xfffff000\" Value=\"90\"/>"),
                           &e, &l, why) == XP_LINE_BAD &&
              e.bad,
          "an address moved past 4 GiB");
    CHECK(one_entry(ENTRY("Name=\"ib\" ImageBase=\"zz\"", "<Line Type=\"bytes\" Address=\"0x500000\" Value=\"90\"/>"),
                    &e) == 1 &&
              e.bad && strstr(e.why, "ImageBase"),
          "ImageBase that is not a number: %s", e.why);
    CHECK(one_entry("<Patch><Metadata Name=\"u\"><PatchList><Line Type=\"bytes\" Address=\"0x500000\" Value=\"90\"/>",
                    &e) == 1 &&
              e.bad,
          "no </Metadata>");
    printf("edge cases done\n");
}

/* ---- the payload's load / check / apply / list ---- */
static struct up_ent *find(const char *name) {
    for (int k = 0; k < up_n; k++)
        if (strcmp(up_ents[k].e.name, name) == 0)
            return &up_ents[k];
    return NULL;
}
static void switch_on(const char *name) {
    struct up_ent *u = find(name);
    CHECK(u != NULL, "no entry \"%s\"", name);
    if (!u)
        return;
    char p[400];
    snprintf(p, sizeof(p), "%s%08x", g_flag, u->e.id);
    mkdir(p, 0777);
}
static int gp_index(const char *id) {
    for (int i = 0; i < GP_COUNT; i++)
        if (strcmp(GP_PATCHES[i].id, id) == 0)
            return i;
    return -1;
}

static void test_apply(const char *repo_xml) {
    snprintf(g_dir, sizeof(g_dir), "/tmp/up-test-XXXXXX");
    if (!mkdtemp(g_dir)) {
        CHECK(0, "mkdtemp");
        return;
    }
    snprintf(g_psp, sizeof(g_psp), "%s/PPSA38500.xml", g_dir);
    snprintf(g_ours, sizeof(g_ours), "%s/patches", g_dir);
    snprintf(g_list, sizeof(g_list), "%s/list.txt", g_dir);
    snprintf(g_flag, sizeof(g_flag), "%s/xml-", g_dir);
    snprintf(g_allow, sizeof(g_allow), "%s/allow-weather-fix", g_dir);
    snprintf(g_allow_res, sizeof(g_allow_res), "%s/allow-res-patches", g_dir);
    mkdir(g_ours, 0777);
    vp_paths(g_dir);
    size_t len;
    char *x = slurp(repo_xml, &len);
    put(g_psp, x);
    free(x);
    const int nb = gp_index("noblur");
    char blur[160];
    snprintf(blur, sizeof(blur), "<Line Type=\"bytes\" Address=\"%#x\" Value=\"ffff\"/>", GP_PATCHES[nb].lines[0].addr);
    char blur0[160]; /* the same line at ImageBase 0 */
    snprintf(blur0, sizeof(blur0), "<Line Type=\"bytes\" Address=\"%#x\" Value=\"ffff\"/>",
             GP_PATCHES[nb].lines[0].addr - GP_BASE);
    char cave[160];
    snprintf(cave, sizeof(cave), "<Line Type=\"bytes\" Address=\"%#x\" Value=\"cc\"/>", FP_CAVE_VA + GP_BASE + 0x10);
    /* long lines (v0.5.1): a 200-byte code line plus a jump, and an entry whose 100-byte line fails mid-write */
    char hex200[401], hex100[201];
    for (int i = 0; i < 200; i++)
        snprintf(hex200 + 2 * i, 3, "%02x", (i * 7 + 1) & 0xff);
    for (int i = 0; i < 100; i++)
        snprintf(hex100 + 2 * i, 3, "%02x", 0xc0 | (i & 0x3f));
    char longs[1200];
    snprintf(longs, sizeof(longs),
             "<Metadata Name=\"Long\" AppVer=\"01.002.001\"><PatchList>"
             "<Line Type=\"bytes\" Address=\"0x00800000\" Value=\"%s\"/>"
             "<Line Type=\"bytes\" Address=\"0x00800400\" Value=\"e9\"/></PatchList></Metadata>\n"
             "<Metadata Name=\"Fails\" AppVer=\"01.002.001\"><PatchList>"
             "<Line Type=\"bytes\" Address=\"0x00900000\" Value=\"aa\"/>"
             "<Line Type=\"bytes\" Address=\"0x00900100\" Value=\"%s\"/></PatchList></Metadata>\n",
             hex200, hex100);
    char a[8192];
    snprintf(a, sizeof(a),
             "<Patch><TitleID><ID>PPSA38500</ID></TitleID>\n"
             "<Metadata Name=\"Good\" AppVer=\"01.002.001\" AppElf=\"eboot.bin\"><PatchList>"
             "<Line Type=\"bytes\" Address=\"0x00500000\" Value=\"11223344\"/></PatchList></Metadata>\n"
             "<Metadata Name=\"Cave\" AppVer=\"01.002.001\"><PatchList>%s</PatchList></Metadata>\n"
             "<Metadata Name=\"Blur clash\" AppVer=\"01.002.001\"><PatchList>%s</PatchList></Metadata>\n"
             "<Metadata Name=\"Overlap good\" AppVer=\"01.002.001\"><PatchList>"
             "<Line Type=\"bytes\" Address=\"0x00500002\" Value=\"aabb\"/></PatchList></Metadata>\n"
             "<Metadata Name=\"Old version\" AppVer=\"01.000.000\"><PatchList>"
             "<Line Type=\"bytes\" Address=\"0x00700000\" Value=\"55\"/></PatchList></Metadata>\n"
             "<Metadata Name=\"Mask\" AppVer=\"01.002.001\"><PatchList>"
             "<Line Type=\"mask\" Address=\"0x00700000\" Value=\"55\"/></PatchList></Metadata>\n"
             "<Metadata Name=\"Outside\" AppVer=\"01.002.001\"><PatchList>"
             "<Line Type=\"bytes\" Address=\"0x20000000\" Value=\"55\"/></PatchList></Metadata>\n"
             "<Metadata Name=\"Noop\" AppVer=\"01.002.001\"><PatchList>"
             "<Line Type=\"bytes\" Address=\"0x00600000\" Value=\"00000000\"/></PatchList></Metadata>\n"
             "<Metadata Name=\"60 FPS\" Note=\"the same as the PS Patch System's\" AppVer=\"01.002.001\"><PatchList>"
             "<Line Type=\"bytes\" Address=\"0x045ec831\" Value=\"9090909090909090\" />"
             "<Line Type=\"bytes\" Address=\"0x04373ef3\" Value=\"9090909090909090\" />"
             "<Line Type=\"bytes\" Address=\"0x0afab4a0\" Value=\"3ec3ae39\" /></PatchList></Metadata>\n"
             /* ImageBase 0 (addresses relative to 0): written 0x400000 higher than written, and checked there */
             "<Metadata Name=\"Base zero\" AppVer=\"01.002.001\" ImageBase=\"0x00000000\"><PatchList>"
             "<Line Type=\"bytes\" Address=\"0x00a80000\" Value=\"77\"/></PatchList></Metadata>\n"
             "<Metadata Name=\"Base zero blur\" AppVer=\"01.002.001\" ImageBase=\"0x0\"><PatchList>%s</PatchList></Metadata>\n"
             "<Metadata Name=\"Other elf\" AppVer=\"01.002.001\" AppElf=\"libfoo.prx\"><PatchList>"
             "<Line Type=\"bytes\" Address=\"0x00700000\" Value=\"55\"/></PatchList></Metadata>\n"
             "%s"
             /* v0.6 TEST 3: a Weather fix (its code in the padding, its hook at 0x0191bf25) */
             "<Metadata Name=\"Weather\" AppVer=\"01.002.001\"><PatchList>"
             "<Line Type=\"bytes\" Address=\"0x0936a400\" Value=\"803d49c9820400\"/>"
             "<Line Type=\"bytes\" Address=\"0x0191bf25\" Value=\"e9d6e4a407cccc\"/></PatchList></Metadata>\n"
             "</Patch>\n",
             cave, blur, blur0, longs);
    char p[400];
    snprintf(p, sizeof(p), "%s/a.xml", g_ours);
    put(p, a);
    snprintf(p, sizeof(p), "%s/other-game.xml", g_ours);
    put(p, "<Patch><TitleID><ID>PPSA00001</ID></TitleID><Metadata Name=\"Not ours\"><PatchList>"
           "<Line Type=\"bytes\" Address=\"0x00500000\" Value=\"99\"/></PatchList></Metadata></Patch>");

    up_load();
    CHECK(up_nfiles == 2, "files read %d (the other game's is skipped)", up_nfiles);
    CHECK(up_n == GP_XML_COUNT + 14, "entries %d (%d + 14: the duplicate once, Weather and the two ImageBase 0 included)", up_n,
          GP_XML_COUNT);
    /* V0.10 TEST 2: the repo's own Story Mode Weather Fix entry hooks 0x0191bf25 too - on this page it points to the
     * built-in row like any XML Weather fix */
    CHECK(find("Story Mode Weather Fix") && find("Story Mode Weather Fix")->state == UP_NA &&
              strcmp(find("Story Mode Weather Fix")->why, UP_CRASH_WHY) == 0,
          "Story Mode Weather Fix (repo XML): unavailable here, the built-in row named (%d \"%s\")",
          find("Story Mode Weather Fix") ? find("Story Mode Weather Fix")->state : -1,
          find("Story Mode Weather Fix") ? find("Story Mode Weather Fix")->why : "");
    /* v0.6 TEST 3: the Weather fix (its hook at 0x0191bf25) is unavailable by default, with the reason */
    CHECK(find("Weather") && find("Weather")->state == UP_NA && strcmp(find("Weather")->why, UP_CRASH_WHY) == 0,
          "Weather: unavailable by default (%d \"%s\")", find("Weather") ? find("Weather")->state : -1,
          find("Weather") ? find("Weather")->why : "");
    CHECK(find("Not ours") == NULL, "another game's entry listed");
    CHECK(find("Old version") && find("Old version")->state == UP_NA, "old version is unavailable");
    CHECK(find("Mask") && find("Mask")->state == UP_NA && strstr(find("Mask")->why, "not supported"), "mask");
    CHECK(find("Other elf") && find("Other elf")->state == UP_NA, "another elf is unavailable");
    CHECK(up_want == 0, "nothing switched on yet");
    const char *on[] = {"Good", "Cave", "Blur clash", "Overlap good", "Old version", "Mask", "Outside", "Noop", "60 FPS",
                        "Long", "Fails", "Weather", "Base zero", "Base zero blur"};
    for (size_t i = 0; i < sizeof(on) / sizeof(on[0]); i++)
        switch_on(on[i]);
    up_load();
    CHECK(up_want == 10, "switched on and usable: %d (10 expected: \"60 FPS\" is a frame-rate entry)", up_want);
    /* the allow switch makes the Weather fix usable again (it is switched on above), and gone again without it */
    mkdir(g_allow, 0777);
    up_load();
    CHECK(find("Weather") && find("Weather")->state == UP_WANT && up_want == 11, "Weather: usable with the allow switch (%d, want %d)",
          find("Weather") ? find("Weather")->state : -1, up_want);
    rmdir(g_allow);
    up_load();
    CHECK(find("Weather") && find("Weather")->state == UP_NA && up_want == 10, "Weather: unavailable again (want %d)", up_want);
    /* V0.9 TEST 7: entries that set the frame rate, the output size or the render share are unavailable - the mod sets
     * these (the PS Patch System file here is the repo's XML: its frame-rate and PSSR scale entries are such entries) */
    static const char *const RES[] = {"60 FPS", "Full refresh (60 Hz: 60 cap, 120 Hz: uncapped)", "Locked 40 FPS (120 Hz)",
                                      "PSSR scale 35 % (1344x756 at 4K)"};
    for (size_t i = 0; i < sizeof(RES) / sizeof(RES[0]); i++) {
        const struct up_ent *r = find(RES[i]);
        CHECK(r && r->state == UP_NA && strcmp(r->why, UP_RES_WHY) == 0, "%s: unavailable (%d \"%s\")", RES[i],
              r ? r->state : -1, r ? r->why : "");
    }
    static const char *const NOT_RES[] = {"Motion blur off (cleaner generated frames)", "PSSR off (frame generation on backports that keep PSSR)",
                                          "PSSR jitter 128 phases (for PSSR 35 %)", "PS5 preset on PS5 Pro with TAA", "Good"};
    for (size_t i = 0; i < sizeof(NOT_RES) / sizeof(NOT_RES[0]); i++) {
        const struct up_ent *r = find(NOT_RES[i]);
        CHECK(r && strcmp(r->why, UP_RES_WHY) != 0, "%s: not a resolution / frame-rate entry (%d \"%s\")", NOT_RES[i],
              r ? r->state : -1, r ? r->why : "");
    }
    /* so no player entry writes the game's frame step, and "40 LOCK" goes on by itself with 120 Hz FORCED (patches.inc) */
    CHECK(up_wants_site(0x0afab4a0u, 4) == 0, "the frame step is not written by a player entry (no allow switch)");
    /* the allow switch makes them usable again; it stays for the rest of this test (the apply checks write "60 FPS") */
    mkdir(g_allow_res, 0777);
    up_load();
    CHECK(find("60 FPS") && find("60 FPS")->state == UP_WANT && up_want == 11, "60 FPS: usable with the allow switch (%d, want %d)",
          find("60 FPS") ? find("60 FPS")->state : -1, up_want);
    /* 0.6: a switched-on frame-rate entry ("60 FPS" writes the game's frame step) keeps "40 LOCK" from going on by
     * itself with 120 Hz FORCED (patches.inc) */
    CHECK(up_wants_site(0x0afab4a0u, 4) == 1, "the frame step is written by a switched-on entry");
    CHECK(up_wants_site(0x0afab4a4u, 4) == 0, "nothing switched on writes just past the frame step");

    g_mem = mmap(NULL, VA_EBOOT_END, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
    CHECK(g_mem != MAP_FAILED, "mmap");
    if (g_mem == MAP_FAILED)
        return;
    const uintptr_t base = (uintptr_t)g_mem;
    int want[GP_COUNT] = {0};
    want[nb] = 1; /* motion blur off is on at this launch */
    g_fail_va = 0x500100 + 70; /* "Fails": its 100-byte line's second piece cannot be written (once) */
    up_apply(1, base, want);
    struct up_ent *u;
    u = find("Good");
    CHECK(u->state == UP_APPLIED && memcmp(g_mem + 0x100000, "\x11\x22\x33\x44", 4) == 0, "Good: state %d", u->state);
    /* v0.6: the text padding is open to the players' entries - frame generation's own code goes around them (cave.inc) */
    u = find("Cave");
    CHECK(u->state == UP_APPLIED && g_mem[FP_CAVE_VA + 0x10] == 0xcc, "Cave: %d %s", u->state, u->why);
    { /* and its line is among the ranges frame generation keeps clear of (up_written_ranges, cave.inc) */
        uint32_t va[64], len[64];
        const int n = up_written_ranges(va, len, 64, 0x8f69300u, 0x8f6c000u); /* cave_layout.h's CL_LO / CL_HI */
        int seen = 0, outside = 0;
        for (int i = 0; i < n; i++) {
            seen |= va[i] == FP_CAVE_VA + 0x10 && len[i] == 1;
            outside += va[i] + len[i] <= 0x8f69300u || va[i] >= 0x8f6c000u;
        }
        CHECK(seen, "the written ranges hold the Cave entry's line (%d ranges)", n);
        CHECK(outside == 0, "only lines in the padding are listed (%d outside)", outside);
        CHECK(up_written_ranges(va, len, 64, 0, 0xffffffffu) > n, "lines elsewhere (Good at 0x100000) are left out");
    }
    u = find("Blur clash");
    CHECK(u->state == UP_SKIPPED && strstr(u->why, "built-in"), "Blur clash: %d %s", u->state, u->why);
    /* ImageBase 0: written at its real place (0x400000 above the number in the file), not 4 MiB below it, and its
     * lines meet the same checks there (the built-in motion-blur patch is on) */
    u = find("Base zero");
    CHECK(u->state == UP_APPLIED && g_mem[0xa80000] == 0x77 && g_mem[0x680000] == 0, "Base zero: %d %s (at %02x, 4 MiB below %02x)",
          u->state, u->why, g_mem[0xa80000], g_mem[0x680000]);
    CHECK(strstr(g_out, "its ImageBase is 0: the addresses below are moved to the usual base 0x400000"),
          "the log says the addresses were moved");
    u = find("Base zero blur");
    CHECK(u->state == UP_SKIPPED && strstr(u->why, "built-in"), "Base zero blur: %d %s", u->state, u->why);
    u = find("Overlap good");
    CHECK(u->state == UP_SKIPPED && strstr(u->why, "overlaps your \"Good\"") && g_mem[0x100002] == 0x33,
          "Overlap good: %d %s", u->state, u->why);
    u = find("Outside");
    CHECK(u->state == UP_SKIPPED && strstr(u->why, "outside"), "Outside: %d %s", u->state, u->why);
    u = find("Noop");
    CHECK(u->state == UP_ALREADY, "Noop: %d", u->state);
    u = find("60 FPS");
    CHECK(u->state == UP_APPLIED && g_mem[0x045ec831 - GP_BASE] == 0x90 && g_mem[0x0afab4a0 - GP_BASE] == 0x3e,
          "60 FPS: %d %s", u->state, u->why);
    CHECK(find("Old version")->state == UP_NA && g_mem[0x300000] == 0, "an unavailable entry stays unwritten");
    /* v0.5.1: a line over 64 bytes goes in (in pieces), and a failed write leaves nothing of its entry behind */
    u = find("Long");
    int long_ok = u && u->state == UP_APPLIED && g_mem[0x400400] == 0xe9;
    for (int i = 0; long_ok && i < 200; i++)
        long_ok = g_mem[0x400000 + i] == ((i * 7 + 1) & 0xff);
    CHECK(long_ok, "Long: a 200-byte line written whole (state %d %s)", u ? u->state : -1, u ? u->why : "");
    u = find("Fails");
    int clean = g_mem[0x500000] == 0;
    for (int i = 0; clean && i < 100; i++)
        clean = g_mem[0x500100 + i] == 0;
    CHECK(u && u->state == UP_SKIPPED && strstr(u->why, "nothing of it was kept") && clean,
          "Fails: rolled back (state %d, %s, memory clean %d)", u ? u->state : -1, u ? u->why : "", clean);
    CHECK(g_fail_va == 0, "the injected write failure was hit");

    up_write_list();
    size_t ll = 0;
    char *list = slurp(g_list, &ll);
    int lines = 0;
    for (size_t i = 0; list && i < ll; i++)
        lines += list[i] == '\n';
    CHECK(lines == 1 + up_n, "list lines %d", lines);
    CHECK(list && strstr(list, "\tapplied\tps5-fg-patches/a.xml\tGood\t"), "list: Good applied");
    CHECK(list && strstr(list, "\tapplied\tps5-fg-patches/a.xml\tCave\t"), "list: Cave applied (v0.6)");
    CHECK(list && strstr(list, "\tna\tps5-fg-patches/a.xml\tOld version\t"), "list: Old version na");
    CHECK(list && strstr(list, "\tapplied\txml_prospero/PPSA38500.xml\t60 FPS\t"), "list: 60 FPS from the PS file");
    free(list);

    /* the game's code is not this build's: nothing is written */
    memset(g_mem, 0, 0x200000);
    up_test_gate = 0;
    up_load();
    up_apply(1, base, want);
    u = find("Good");
    CHECK(u->state == UP_SKIPPED && strstr(u->why, "not 01.002.001") && g_mem[0x100000] == 0, "gate: %d %s",
          u->state, u->why);
    up_test_gate = 1;
    munmap(g_mem, VA_EBOOT_END);
    char cmd[400];
    snprintf(cmd, sizeof(cmd), "rm -rf '%s'", g_dir);
    if (system(cmd) != 0)
        printf("note: could not remove %s\n", g_dir);
}

/* up_psp_padding_ranges (cave.inc keeps clear of them): the padding lines of the PS Patch System's own file, switched
 * on here or not, for this build only; lines outside [lo, hi) and the entries of our own folder are not in it */
static void test_psp_padding(void) {
    snprintf(g_dir, sizeof(g_dir), "/tmp/up-psp-XXXXXX");
    if (!mkdtemp(g_dir)) {
        CHECK(0, "mkdtemp");
        return;
    }
    snprintf(g_psp, sizeof(g_psp), "%s/PPSA38500.xml", g_dir);
    snprintf(g_ours, sizeof(g_ours), "%s/patches", g_dir);
    snprintf(g_list, sizeof(g_list), "%s/list.txt", g_dir);
    snprintf(g_flag, sizeof(g_flag), "%s/xml-", g_dir);
    snprintf(g_allow, sizeof(g_allow), "%s/allow-weather-fix", g_dir);
    vp_paths(g_dir);
    mkdir(g_ours, 0777);
#define PE(name, attrs, addr, value)                                                                                    \
    "<Metadata Name=\"" name "\" AppVer=\"01.002.001\"" attrs "><PatchList><Line Type=\"bytes\" Address=\"" addr        \
    "\" Value=\"" value "\"/></PatchList></Metadata>\n"
    put(g_psp, "<Patch><TitleID><ID>PPSA38500</ID></TitleID>\n" /* */
               PE("Weather", "", "0x0936a400", "803d49c9820400")
               PE("Straddles the code end", "", "0x093692f0", "cccccccccccccccccccccccccccccccccccccccc")
               PE("Not in the padding", "", "0x00500000", "90")
               PE("Base zero", " ImageBase=\"0x0\"", "0x08f6b100", "cc")
               PE("Other elf", " AppElf=\"libfoo.prx\"", "0x0936b200", "cc")
               "<Metadata Name=\"Old version\" AppVer=\"01.000.000\"><PatchList>"
               "<Line Type=\"bytes\" Address=\"0x0936b300\" Value=\"cc\"/></PatchList></Metadata>\n"
               /* the key's decoding: &#233; as UTF-8, &amp;, a raw tab as a space, the AppVer list's "mask" */
               "<Metadata Title=\"GTA\tVI\" Name=\"Caf&#233; &amp; view\" AppVer=\" mask , 01.000.000\"><PatchList>"
               "<Line Type=\"bytes\" Address=\"0x0936b500\" Value=\"cc\"/></PatchList></Metadata>\n"
               "</Patch>\n");
    char p[400];
    snprintf(p, sizeof(p), "%s/ours.xml", g_ours);
    put(p, "<Patch><TitleID><ID>PPSA38500</ID></TitleID>\n" PE("Ours in the padding", "", "0x0936b400", "cc") "</Patch>\n");
#undef PE
    /* no settings file: the PS Patch System writes none of its entries */
    snprintf(g_pspset, sizeof(g_pspset), "%s/!_settings.xml", g_dir);
    up_load();
    CHECK(up_nfiles == 2 && up_n == 8, "files %d entries %d (2 and 8 expected)", up_nfiles, up_n);
    CHECK(up_psp_set == -1, "no settings file: up_psp_set %d (-1 expected)", up_psp_set);
    uint32_t va[16], len[16];
    const int n = up_psp_padding_ranges(va, len, 16, 0x8f69300u, 0x8f6c000u, 0);
    CHECK(n == 4, "padding lines %d (4 expected)", n);
    const uint32_t want_va[4] = {0x8f6a400u, 0x8f692f0u, 0x8f6b100u, 0x8f6b500u}, want_len[4] = {7, 20, 1, 1};
    for (int i = 0; i < 4 && i < n; i++)
        CHECK(va[i] == want_va[i] && len[i] == want_len[i], "padding line %d: %#x+%u (%#x+%u expected)", i, va[i],
              len[i], want_va[i], want_len[i]);
    CHECK(up_psp_padding_ranges(va, len, 1, 0x8f69300u, 0x8f6c000u, 0) == 1, "at most cap lines");
    CHECK(up_psp_padding_ranges(va, len, 16, 0x8f69300u, 0x8f6c000u, 1) == 0, "no settings file: none switched on");
    CHECK(strstr(g_out, "has no settings file") != NULL, "the log says there is no settings file");
    for (int k = 0; k < up_n; k++) /* seriess-rt: a PS Patch System entry with no settings file is not in the game */
        CHECK(!up_is_psp_file(up_ents[k].file) || !up_ent_in_game(&up_ents[k]), "no settings file: %s not in the game",
              up_ents[k].e.name);

    /* its settings: keys from tests/psp_key.py (the PS Patch System's stringid_l and
     * calc_hash re-done in Python): Weather eae596d9 on, Straddles 57989dd8 off, Base zero 80cf54c0 "1", the decoded
     * one 95570c3f "yes"; another game's key on; an upper-case key (it compares the text) does not count */
    put(g_pspset, "<?xml version=\"1.0\"?>\n<Settings apply_120hz=\"true\">\n"
                  "  <Patch hash=\"eae596d9\" enabled=\"true\"/>\n"
                  "  <Patch hash=\"57989dd8\" enabled=\"false\"/>\n"
                  "  <Patch hash=\"80cf54c0\" enabled=\"1\"/>\n"
                  "  <Patch hash=\"95570c3f\" enabled=\"yes\"/>\n"
                  "  <Patch hash=\"deadbeef\" enabled=\"true\"/>\n"
                  "  <Patch hash=\"EAE596D9\" enabled=\"true\"/>\n"
                  "</Settings>\n");
    g_out[0] = 0;
    up_load();
    CHECK(up_psp_set == 4, "settings: up_psp_set %d (4 expected)", up_psp_set);
    for (int k = 0; k < up_n; k++)
        if (strcmp(up_ents[k].e.name, "Weather") == 0)
            CHECK(up_psp_key(&up_ents[k].e) == 0xeae596d9u, "Weather's key %08x (eae596d9 expected)",
                  up_psp_key(&up_ents[k].e));
        else if (strncmp(up_ents[k].e.name, "Caf", 3) == 0)
            CHECK(up_psp_key(&up_ents[k].e) == 0x95570c3fu, "the decoded entry's key %08x (95570c3f expected)",
                  up_psp_key(&up_ents[k].e));
    const int non = up_psp_padding_ranges(va, len, 16, 0x8f69300u, 0x8f6c000u, 1);
    const uint32_t on_va[3] = {0x8f6a400u, 0x8f6b100u, 0x8f6b500u};
    CHECK(non == 3, "switched-on padding lines %d (3 expected)", non);
    for (int i = 0; i < 3 && i < non; i++)
        CHECK(va[i] == on_va[i], "switched-on line %d at %#x (%#x expected)", i, va[i], on_va[i]);
    char names[256];
    up_psp_on_names(names, sizeof(names), 0x8f69300u, 0x8f6c000u);
    CHECK(strcmp(names, "\"Weather\", \"Base zero\", \"Caf? & view\"") == 0, "names: %s", names);
    CHECK(strstr(g_out, "writes 3 of its file's entries itself at launch") != NULL, "the log counts 3 switched on");
    for (int k = 0; k < up_n; k++) { /* seriess-rt: in the game = switched on there (or written by us) */
        const char *nm = up_ents[k].e.name;
        const int want = strcmp(nm, "Weather") == 0 || strcmp(nm, "Base zero") == 0 || strncmp(nm, "Caf", 3) == 0;
        if (up_is_psp_file(up_ents[k].file))
            CHECK(up_ent_in_game(&up_ents[k]) == want, "settings: %s in the game %d (%d expected)", nm,
                  up_ent_in_game(&up_ents[k]), want);
    }

    /* a settings path it cannot read (a directory): every entry counts as switched on */
    unlink(g_pspset);
    mkdir(g_pspset, 0777);
    up_load();
    CHECK(up_psp_set == -2, "unreadable settings: up_psp_set %d (-2 expected)", up_psp_set);
    CHECK(up_psp_padding_ranges(va, len, 16, 0x8f69300u, 0x8f6c000u, 1) == 4, "unreadable settings: all 4 count");
    for (int k = 0; k < up_n; k++) /* seriess-rt: unreadable settings: every entry of its file for this build counts */
        if (up_is_psp_file(up_ents[k].file) && up_psp_writes(&up_ents[k].e))
            CHECK(up_ent_in_game(&up_ents[k]), "unreadable settings: %s in the game", up_ents[k].e.name);
    rmdir(g_pspset);
    snprintf(g_pspset, sizeof(g_pspset), "/nonexistent/!_settings.xml");
    char cmd[400];
    snprintf(cmd, sizeof(cmd), "rm -rf '%s'", g_dir);
    if (system(cmd) != 0)
        printf("note: could not remove %s\n", g_dir);
    printf("PS Patch System padding lines done\n");
}

/* ---- VI-Patch's page (vipatch_rows.h, vp_room.h; THIET-KE-VIPATCH-MENU.md step 1) ----
 * VI-Patch's file is the player's own and has no licence: none of its bytes are here. The fixture is built from its
 * v1.9.5 entry names with the real addresses and lengths; the bytes are filler, except that the entries vipatch_rows.h
 * names as a built-in patch get that built-in's bytes (game_patches.h), No Bloom's line shared with our No lens flare
 * gets that line's bytes, and the entries whose code refers to the bss words VI-Patch uses get a rel32 there. */
static const struct {
    const char *name, *lines; /* "xml-address:length ..." (hex:decimal) */
} FX[] = {
    {"Unlock FPS", "45ec831:8 4373ef3:8 afab4a0:4 4373e51:6 44d2be1:7"},
    {"60 FPS", "45ec831:8 4373ef3:8 afab4a0:4"},
    {"40 FPS", "4373e51:6 44d2be1:7 45ec831:8 4373ef3:8 afab4a0:4 4373e57:7 44d2bc8:7"},
    {"1080p", "66eadc0:21"},
    {"720p", "66eadc0:21"},
    {"No Motion Blur", "3cec0ef:5 3cec232:5"},
    {"No Bloom", "936bf00:90 e727e9:23 e732ba:5"},
    {"No Camera Shake", "12c6c40:4 4a7bfa1:6 4a7c614:5"},
    {"No Vignette", "e724cd:6 e722af:6"},
    {"No Dark Edges", "68b7466:8 68b7481:8 68b748f:9 68b754b:8 68b7559:9"},
    {"No depth of field", "44252bb:1"},
    {"No lens flare", "e727e9:23 e72ff4:4 e7300e:4"},
    {"Skip intro logos", "4877f43:9 4877f50:16"},
    {"Close game fix", "69743b2:1"},
    {"Weather fix", "936a400:506 191bf25:7"},
    {"Weather fix Classic", "18e7421:9 18e742c:6 18e7435:4 18e7439:5 18e7445:4 18e744d:3 18e749f:4"},
    {"First person", "93692e0:156 4fbe045:19"},
    {"No clothing", "9369580:378 9369800:893 936a000:501 936a39e:88 936ae00:109 6038f5f:5 707c1fb:5"},
    {"Mandy replaces Lucia", "9369700:233 153c28c:5 936ac00:286 9369b80:1127 707c29b:5"},
    {"Vicky replaces Lucia", "9369700:233 153c28c:5 936ac00:286 9369b80:1127 707c29b:5"},
    {"PS5 preset on PS5 Pro with PSSR",
     "1471014:4 2096653:4 3909c44:4 3ce6abd:4 420fb6b:4 4371ee0:4 45c5882:4 48a46e3:4 499bcad:4 499d560:4 67ef6b0:4 "
     "7356c17:4 8828de8:4 8828e05:4 8828ec5:4 8828ee2:4 882a875:4 882a892:4 882a956:4 882a973:4 891ca7b:4 8f6eab8:4"},
    {"PS5 Preset on PS5 Pro with TAA",
     "4f3447:4 4f348a:4 4f6e24:4 4f6e73:4 4f7014:4 4f7055:4 4fb9c9:4 756285:4 1471014:4 18960f2:4 18997a6:4 2096653:4 "
     "2d93532:4 2efc167:4 3909c44:4 3c5824a:4 3c5829e:4 3c583dc:4 3ce6abd:4 420fb6b:4 4371ee0:4 45c5882:4 48a46e3:4 "
     "499bcad:4 499d560:4 66e5ef5:4 66e5f8d:4 66e676a:4 66e6c98:4 67ef6b0:4 682b77c:4 68b09cc:4 68b1040:4 7356c17:4 "
     "8828de8:4 8828e05:4 8828ec5:4 8828ee2:4 882a875:4 882a892:4 882a956:4 882a973:4 891ca7b:4 8f6eab8:4"},
    {"Uncensored", "887b8a4:8"},
    {"Ultrawide 21:9", "936a220:76 1d6c03c:8 e7a30c:8"},
    {"Ultrawide 32:9", "936a220:76 1d6c03c:8 e7a30c:8"},
    {"Freecam", "936b000:945 880f873:7 e79b4c:7"},
    {"Gyro aim", "936a600:512 936a800:308 936bc00:458 8812402:7"},
    {"Gore dead bodies", "643702e:4"},
    {"Dismemberment 25%", "936ab60:59 54f3bb8:4 54f36d2:8"},
    {"Dismemberment 50%", "936ab60:59 54f3bb8:4 54f36d2:8"},
    {"Dismemberment 100%", "936ab60:59 54f3bb8:4 54f36d2:8"},
    {"No criminal profile", "936aba0:26 6229b10:9 1a42672:6 70b1aba:7"},
    {"Explosion dismemberment", "617a657:1"},
};
#define NFX ((int)(sizeof(FX) / sizeof(FX[0])))
/* the words VI-Patch's code uses (THIET-KE-VIPATCH-MENU.md 0.3): a rel32 at offset 3 of the line */
static const struct {
    const char *name;
    uint32_t addr, to;
} FX_REFS[] = {
    {"Freecam", 0x0936b000u, 0xe7c7e00u},
    {"Gyro aim", 0x0936a600u, 0xe7c6b00u}, /* just past the launch hook's data (UP_OUR_REG_LEN) */
    {"Gyro aim", 0x0936a800u, 0xe7c7e00u},
    {"Mandy replaces Lucia", 0x09369700u, 0xe7c7ec0u},
    {"Vicky replaces Lucia", 0x09369700u, 0xe7c7ec0u},
};
/* the bytes of one fixture line (fill: the filler byte; a different filler makes different ids) */
static void fx_bytes(const char *name, uint32_t addr, uint32_t len, uint8_t fill, uint8_t *b) {
    memset(b, fill, len);
    const struct vp_row *r = vp_row_by_name(name);
    const int gi = gp_index(r && r->builtin ? r->builtin : "nolensflare");
    for (uint32_t j = 0; gi >= 0 && j < GP_PATCHES[gi].nlines; j++) {
        const struct gp_line *g = &GP_PATCHES[gi].lines[j];
        if (addr >= g->addr && addr + len <= g->addr + g->len) {
            memcpy(b, g->patch + (addr - g->addr), len);
            return;
        }
    }
    for (size_t k = 0; k < sizeof(FX_REFS) / sizeof(FX_REFS[0]); k++)
        if (strcmp(FX_REFS[k].name, name) == 0 && FX_REFS[k].addr == addr && len >= 7) {
            const int32_t rel = (int32_t)(FX_REFS[k].to - (addr - GP_BASE + 3u + 4u));
            b[0] = 0x48, b[1] = 0x8b, b[2] = 0x05; /* mov rax, [rip + rel] */
            memcpy(b + 3, &rel, 4);
        }
}
/* the fixture file: the entries named in only[] (NULL: all 33), skip[] left out; odd: the entry whose first byte is
 * changed (identity proof) */
static char *fx_xml(uint8_t fill, const char *const *only, int nonly, const char *odd) {
    const size_t cap = 1u << 20;
    char *x = malloc(cap);
    size_t o = (size_t)snprintf(x, cap, "<?xml version=\"1.0\"?>\n<Patch>\n<TitleID><ID>PPSA38500</ID></TitleID>\n");
    static uint8_t b[2048];
    for (int i = 0; i < NFX; i++) {
        int in = !only;
        for (int k = 0; k < nonly && !in; k++)
            in = strcmp(only[k], FX[i].name) == 0;
        if (!in)
            continue;
        o += (size_t)snprintf(x + o, cap - o,
                              "<Metadata Title=\"Grand Theft Auto VI\" Name=\"%s\" Note=\"\" Author=\"A. Tester\" "
                              "PatchVer=\"1.%d\" AppVer=\"01.002.001\" AppElf=\"eboot.bin\">\n<PatchList>\n",
                              FX[i].name, i);
        const char *s = FX[i].lines;
        int first = 1;
        while (*s) {
            char *e;
            const uint32_t addr = (uint32_t)strtoul(s, &e, 16);
            const uint32_t len = (uint32_t)strtoul(e + 1, &e, 10);
            s = *e ? e + 1 : e;
            fx_bytes(FX[i].name, addr, len, fill, b);
            if (first && odd && strcmp(odd, FX[i].name) == 0)
                b[0] ^= 0x01;
            first = 0;
            o += (size_t)snprintf(x + o, cap - o, "<Line Type=\"bytes\" Address=\"0x%08x\" Value=\"", addr);
            for (uint32_t k = 0; k < len; k++)
                o += (size_t)snprintf(x + o, cap - o, "%02X", b[k]);
            o += (size_t)snprintf(x + o, cap - o, "\"/>\n");
        }
        o += (size_t)snprintf(x + o, cap - o, "</PatchList>\n</Metadata>\n");
    }
    snprintf(x + o, cap - o, "</Patch>\n");
    return x;
}
static struct up_ent *find_slot(const char *slot) {
    for (int k = 0; k < up_n; k++)
        if (strcmp(up_ents[k].slot, slot) == 0)
            return &up_ents[k];
    return NULL;
}
static void vp_pick(const char *slot, int on) {
    char p[400];
    snprintf(p, sizeof(p), "%s%s", g_vp_prefix, slot);
    if (on)
        mkdir(p, 0777);
    else
        rmdir(p);
}
static int exists(const char *p) {
    struct stat st;
    return stat(p, &st) == 0;
}
/* a fresh fake game (a new game process: nothing written yet); its base, 0 on failure */
static uintptr_t fresh_mem(void) {
    if (g_mem && g_mem != MAP_FAILED)
        munmap(g_mem, VA_EBOOT_END);
    g_mem = mmap(NULL, VA_EBOOT_END, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
    CHECK(g_mem != MAP_FAILED, "mmap");
    return g_mem == MAP_FAILED ? 0 : (uintptr_t)g_mem;
}
/* a built-in patch written into the fake game, as patches.inc does before up_apply */
static void gp_to_mem(const char *id, int *want) {
    const int i = gp_index(id);
    for (uint32_t j = 0; i >= 0 && j < GP_PATCHES[i].nlines; j++)
        memcpy(g_mem + GP_PATCHES[i].lines[j].addr - GP_BASE, GP_PATCHES[i].lines[j].patch, GP_PATCHES[i].lines[j].len);
    if (i >= 0)
        want[i] = 1;
}
/* the VI-Patch list's line of a slot ("" when there is none); its columns in f[] (7 at most) */
static int list_row(const char *list, const char *slot, char *row, size_t cap, char f[7][256]) {
    row[0] = 0;
    for (const char *p = list; p && *p;) {
        const char *nl = strchr(p, '\n');
        const size_t n = nl ? (size_t)(nl - p) : strlen(p);
        const size_t sl = strlen(slot);
        if (n > sl && strncmp(p, slot, sl) == 0 && p[sl] == '\t') {
            snprintf(row, cap, "%.*s", (int)n, p);
            int c = 0;
            for (const char *q = row; c < 7;) {
                const char *t = strchr(q, '\t');
                const size_t k = t ? (size_t)(t - q) : strlen(q);
                snprintf(f[c++], 256, "%.*s", (int)k, q);
                if (!t)
                    break;
                q = t + 1;
            }
            for (int k = c; k < 7; k++)
                f[k][0] = 0;
            return c;
        }
        p = nl ? nl + 1 : p + n;
    }
    return 0;
}
static void vp_setup(const char *tmpl) {
    snprintf(g_dir, sizeof(g_dir), "%s", tmpl);
    if (!mkdtemp(g_dir))
        CHECK(0, "mkdtemp");
    snprintf(g_psp, sizeof(g_psp), "%s/PPSA38500.xml", g_dir); /* not there unless a test puts it */
    snprintf(g_ours, sizeof(g_ours), "%s/patches", g_dir);
    snprintf(g_list, sizeof(g_list), "%s/list.txt", g_dir);
    snprintf(g_flag, sizeof(g_flag), "%s/xml-", g_dir);
    snprintf(g_allow, sizeof(g_allow), "%s/allow-weather-fix", g_dir);
    snprintf(g_allow_res, sizeof(g_allow_res), "%s/allow-res-patches", g_dir);
    vp_paths(g_dir);
    mkdir(g_ours, 0777);
}
static void vp_teardown(void) {
    char cmd[400];
    snprintf(cmd, sizeof(cmd), "rm -rf '%s'", g_dir);
    if (system(cmd) != 0)
        printf("note: could not remove %s\n", g_dir);
}

#if GB_HAVE_0103
/* the other build known (game_build.h): the same file on 01.003.001 - its entries go in at the addresses they give, the
 * ones for 01.002.001 do not, and our own sites, words and padding are looked for where they are on that build */
static void test_other_build(void) {
    snprintf(g_dir, sizeof(g_dir), "/tmp/up-gb-XXXXXX");
    if (!mkdtemp(g_dir)) {
        CHECK(0, "mkdtemp");
        return;
    }
    snprintf(g_psp, sizeof(g_psp), "%s/none.xml", g_dir);
    snprintf(g_ours, sizeof(g_ours), "%s/patches", g_dir);
    snprintf(g_list, sizeof(g_list), "%s/list.txt", g_dir);
    snprintf(g_flag, sizeof(g_flag), "%s/xml-", g_dir);
    snprintf(g_allow, sizeof(g_allow), "%s/allow-weather-fix", g_dir);
    snprintf(g_allow_res, sizeof(g_allow_res), "%s/allow-res-patches", g_dir);
    vp_paths(g_dir);
    mkdir(g_ours, 0777);
    g_gb = GB_0103, g_gb_title = 1;
    CHECK(strstr(up_title_file("x/"), "x/PPSA01547.xml") != NULL, "the running title's file: %s", up_title_file("x/"));
    static char x[8192];
    size_t n = (size_t)snprintf(x, sizeof(x), "<Patch><TitleID><ID>PPSA38500</ID><ID>PPSA01547</ID></TitleID>\n");
#define OB(name, ver, va, val)                                                                                         \
    n += (size_t)snprintf(x + n, sizeof(x) - n, "<Metadata Name=\"%s\" AppVer=\"%s\"><PatchList><Line Type=\"bytes\" "     \
                          "Address=\"%#x\" Value=\"%s\"/></PatchList></Metadata>\n", name, ver, (va) + GP_BASE, val)
    char ref[32]; /* mov rax, [rip + d32] at 0x100200 that reads the launch hook's data */
    const uint32_t d = GB(UP_OUR_REG) - (0x100200u + 7u);
    snprintf(ref, sizeof(ref), "488b05%02x%02x%02x%02x", d & 0xffu, d >> 8 & 0xffu, d >> 16 & 0xffu, d >> 24);
    OB("New", "01.003.001", 0x100100u, "9192");
    OB("Old", "01.002.001", 0x100110u, "9192");
    OB("Any", "mask", 0x100120u, "9192");
    OB("Our hook", "01.003.001", GB(0xa34c548u), "90");
    OB("Its old place", "01.003.001", 0xa34c548u, "93");
    OB("Our words", "01.003.001", 0x100200u, ref);
    OB("Frame step", "01.003.001", GB(0xabab4a0u), "00000000");
    OB("Padding", "01.003.001", GB(0x8f6a400u), "cc");
#undef OB
    snprintf(x + n, sizeof(x) - n, "</Patch>\n");
    char p[400];
    snprintf(p, sizeof(p), "%s/both.xml", g_ours);
    put(p, x);
    static const char *const ALL[] = {"New", "Old", "Our hook", "Its old place", "Our words", "Frame step", "Padding"};
    int want[GP_COUNT] = {0};
    up_load();
    for (size_t i = 0; i < sizeof(ALL) / sizeof(ALL[0]); i++)
        switch_on(ALL[i]);
    up_load();
    uintptr_t base = fresh_mem();
    up_apply(1, base, want);
#define ST(name) (find(name) ? find(name)->state : -1)
#define WHY(name) (find(name) ? find(name)->why : "")
    CHECK(ST("New") == UP_APPLIED && g_mem[0x100100] == 0x91, "its own entry: %d \"%s\"", ST("New"), WHY("New"));
    CHECK(ST("Old") == UP_NA && strcmp(WHY("Old"), "made for version 01.002.001 (this is 01.003.001)") == 0 &&
              !g_mem[0x100110], "01.002.001's entry: %d \"%s\"", ST("Old"), WHY("Old"));
    CHECK(ST("Our hook") != UP_APPLIED && strstr(WHY("Our hook"), "the upscaler hook") && !g_mem[GB(0xa34c548u)],
          "our hook's place: %d \"%s\"", ST("Our hook"), WHY("Our hook"));
    CHECK(ST("Its old place") == UP_APPLIED && g_mem[0xa34c548u] == 0x93, "where it was on 01.002.001: %d \"%s\"",
          ST("Its old place"), WHY("Its old place"));
    CHECK(ST("Our words") == UP_NA && strstr(WHY("Our words"), UP_OURS_WHY), "reads our data: %d \"%s\"", ST("Our words"),
          WHY("Our words"));
    CHECK(ST("Frame step") == UP_NA && strcmp(WHY("Frame step"), UP_RES_WHY) == 0, "a frame-rate entry: %d \"%s\"",
          ST("Frame step"), WHY("Frame step"));
    uint32_t va[4], len[4];
    CHECK(ST("Padding") == UP_APPLIED && g_mem[GB(0x8f6a400u)] == 0xcc && up_written_ranges(va, len, 4, CL_LO, CL_HI) == 1 &&
              va[0] == 0x8f6a400u && len[0] == 1, "in the code padding: %d \"%s\", kept clear of at %#x", ST("Padding"),
          WHY("Padding"), va[0]);
    munmap(g_mem, VA_EBOOT_END);
    /* the same file on 01.002.001 */
    g_gb = GB_0102, g_gb_title = 0;
    up_load();
    base = fresh_mem();
    up_apply(1, base, want);
    CHECK(ST("New") == UP_NA && strstr(WHY("New"), "made for version 01.003.001") && !g_mem[0x100100], "on 01.002.001: %d \"%s\"",
          ST("New"), WHY("New"));
    CHECK(ST("Old") == UP_APPLIED && g_mem[0x100110] == 0x91, "on 01.002.001, its own: %d \"%s\"", ST("Old"), WHY("Old"));
    munmap(g_mem, VA_EBOOT_END);
#undef ST
#undef WHY
    char cmd[400];
    snprintf(cmd, sizeof(cmd), "rm -rf '%s'", g_dir);
    if (system(cmd) != 0)
        printf("note: could not remove %s\n", g_dir);
    printf("the other game build done\n");
}
#endif

#if GB_HAVE_0103
/* VI-Patch files for two builds on one console: the page is the running build's file's, whatever its name */
static char *fx_for(const char *ver, uint8_t fill) {
    char *x = fx_xml(fill, NULL, 0, NULL);
    for (char *s = x; (s = strstr(s, "AppVer=\"01.002.001\"")) != NULL; s += 8)
        memcpy(s + 8, ver, 10);
    char *t = strstr(x, "<ID>PPSA38500</ID>");
    if (g_gb_title && t)
        memcpy(t + 4, gb_title(), 9);
    return x;
}
static void test_vipatch_two_builds(void) {
    static const char *const VER[2] = {"01.002.001", "01.003.001"};
    static const char *const FILES[2] = {"patches/a-two.xml", "patches/b-three.xml"};
    for (int gb = 0; gb < 2; gb++) {
        vp_setup("/tmp/up-vb-XXXXXX");
        g_gb = gb ? GB_0103 : GB_0102, g_gb_title = gb;
        char p[400], one[400];
        for (int f = 0; f < 2; f++) {
            char *x = fx_for(VER[f], 0xcc);
            snprintf(p, sizeof(p), "%s/%s", g_dir, FILES[f]);
            put(p, x);
            free(x);
        }
        up_load();
        CHECK(up_vp_file >= 0 && strstr(up_files[up_vp_file].name, gb ? "b-three" : "a-two") != NULL, "%s: its page is %s's",
              VER[gb], up_vp_file < 0 ? "no file" : up_files[up_vp_file].name);
        CHECK(up_vp_entries == NFX, "%s: %d entries of its own", VER[gb], up_vp_entries);
        const struct up_ent *u = find_slot("nocamerashake");
        CHECK(u && u->state == UP_OFF && strcmp(u->e.appver, VER[gb]) == 0, "%s: a row to pick: %d", VER[gb], u ? u->state : -1);
        /* only the other build's file: its page still comes, every row says what it is made for */
        snprintf(one, sizeof(one), "%s/%s", g_dir, FILES[gb]);
        unlink(one);
        up_load();
        u = find_slot("nocamerashake");
        CHECK(up_vp_file >= 0 && u && u->state == UP_NA && strstr(u->why, "made for version"), "%s: only the other's file: %s",
              VER[gb], u ? u->why : "no row");
        /* one file with the entries of both: the running build's have the rows */
        char *a = fx_for(VER[!gb], 0xcc), *b = fx_for(VER[gb], 0xcc);
        char *end = strstr(a, "</Patch>"), *from = strstr(b, "<Metadata");
        char *both = malloc(strlen(a) + strlen(b) + 1);
        CHECK(end && from && both, "a file with both");
        if (end && from && both) {
            *end = 0;
            strcpy(both, a), strcat(both, from);
            snprintf(p, sizeof(p), "%s/%s", g_dir, FILES[!gb]);
            put(p, both);
            up_load();
            u = find_slot("nocamerashake");
            CHECK(up_vp_entries == NFX && u && u->state == UP_OFF && strcmp(u->e.appver, VER[gb]) == 0,
                  "%s: a file with both: %d entries, %s", VER[gb], up_vp_entries, u ? u->e.appver : "no row");
        }
        free(a), free(b), free(both);
        vp_teardown();
    }
    g_gb = GB_0102, g_gb_title = 0;
    printf("VI-Patch files for two builds done\n");
}
#endif

static void test_vipatch(void) {
    vp_setup("/tmp/up-vp-XXXXXX");
    g_mem = NULL; /* test_apply unmapped its own */
    char p[400];
    char *x = fx_xml(0xcc, NULL, 0, NULL);
    snprintf(p, sizeof(p), "%s/VI-Patch.xml", g_ours);
    put(p, x);
    free(x);
    x = fx_xml(0xcd, NULL, 0, NULL); /* a second VI-Patch file, later in name order: it stays on the generic page */
    snprintf(p, sizeof(p), "%s/zz-VI-Patch-copy.xml", g_ours);
    put(p, x);
    free(x);
    /* another file: R10 (a rel32 to the launch hook's data, and one just past it), and an entry in the padding */
    char other[3072];
    const int32_t hit = (int32_t)(0xe7c6a00u - (0x100000u + 3u + 4u)), miss = (int32_t)(0xe7c6b00u - (0x100100u + 3u + 4u));
    /* VI-Patch step 2: the first stage's data (0xe7c6c40, 248 bytes), and the word just past it */
    const int32_t st_hit = (int32_t)(0xe7c6c40u + 100u - (0x100200u + 3u + 4u)),
                  st_miss = (int32_t)(0xe7c6c40u + 248u - (0x100300u + 3u + 4u));
    snprintf(other, sizeof(other),
             "<Patch><TitleID><ID>PPSA38500</ID></TitleID>\n"
             "<Metadata Name=\"Uses our data\" AppVer=\"01.002.001\"><PatchList>"
             "<Line Type=\"bytes\" Address=\"0x00500000\" Value=\"488b05%02x%02x%02x%02x90\"/></PatchList></Metadata>\n"
             "<Metadata Name=\"Next to our data\" AppVer=\"01.002.001\"><PatchList>"
             "<Line Type=\"bytes\" Address=\"0x00500100\" Value=\"488b05%02x%02x%02x%02x90\"/></PatchList></Metadata>\n"
             "<Metadata Name=\"Uses the stage's data\" AppVer=\"01.002.001\"><PatchList>"
             "<Line Type=\"bytes\" Address=\"0x00500200\" Value=\"488b05%02x%02x%02x%02x90\"/></PatchList></Metadata>\n"
             "<Metadata Name=\"Next to the stage's data\" AppVer=\"01.002.001\"><PatchList>"
             "<Line Type=\"bytes\" Address=\"0x00500300\" Value=\"488b05%02x%02x%02x%02x90\"/></PatchList></Metadata>\n"
             "<Metadata Name=\"Generic cave\" AppVer=\"01.002.001\"><PatchList>"
             "<Line Type=\"bytes\" Address=\"0x0936bb00\" Value=\"c3c3c3c3c3c3c3c3c3c3c3c3c3c3c3c3\"/></PatchList></Metadata>\n"
             "</Patch>\n",
             hit & 0xff, (hit >> 8) & 0xff, (hit >> 16) & 0xff, (hit >> 24) & 0xff, miss & 0xff, (miss >> 8) & 0xff,
             (miss >> 16) & 0xff, (miss >> 24) & 0xff, st_hit & 0xff, (st_hit >> 8) & 0xff, (st_hit >> 16) & 0xff,
             (st_hit >> 24) & 0xff, st_miss & 0xff, (st_miss >> 8) & 0xff, (st_miss >> 16) & 0xff, (st_miss >> 24) & 0xff);
    snprintf(p, sizeof(p), "%s/other.xml", g_ours);
    put(p, other);

    g_out[0] = 0;
    up_load();
    CHECK(up_vp_file >= 0 && strcmp(up_files[up_vp_file].name, "ps5-fg-patches/VI-Patch.xml") == 0, "VI-Patch's file: %s",
          up_vp_file >= 0 ? up_files[up_vp_file].name : "none");
    CHECK(up_vp_entries == 33 && up_vp_known == 33, "entries %d known %d (33, 33)", up_vp_entries, up_vp_known);
    CHECK(strstr(g_out, "zz-VI-Patch-copy.xml looks like VI-Patch's file too") != NULL, "the second file is named");
    int b = 0, xx = 0, uu = 0, s = 0, off = 0;
    for (int k = 0; k < up_n; k++) {
        const struct up_ent *u = &up_ents[k];
        if (u->file != up_vp_file) {
            CHECK(!u->slot[0], "%s (%s) has a slot", u->e.name, up_files[u->file].name);
            continue;
        }
        const struct vp_row *r = vp_row_by_name(u->e.name);
        CHECK(r && strcmp(u->slot, r->slot) == 0, "%s: slot %s", u->e.name, u->slot);
        if (!r)
            continue;
        CHECK(!r->builtin || (u->bi == gp_index(r->builtin) && (u->vpf & UP_VP_B)), "%s: proven %s", u->e.name,
              r->builtin ? r->builtin : "");
        CHECK(!!(u->vpf & UP_VP_U) == !!(r->flags & VP_F_U), "%s: U", u->e.name);
        CHECK(!!(u->vpf & UP_VP_X) == !!(r->flags & VP_F_X), "%s: X %#x", u->e.name, u->vpf);
        CHECK(strcmp(u->e.author, "A. Tester") == 0 && strncmp(u->e.patchver, "1.", 2) == 0, "%s: author / version",
              u->e.name);
        b += !!(u->vpf & UP_VP_B), xx += !!(u->vpf & UP_VP_X), uu += !!(u->vpf & UP_VP_U), s += !!(u->vpf & UP_VP_S);
        off += u->state == UP_OFF;
        CHECK(u->state == (r->builtin || (r->flags & VP_F_X) ? UP_NA : UP_OFF), "%s: state %d", u->e.name, u->state);
    }
    /* S: Freecam and Gyro aim (0xe7c7e00: the Series S words). Mandy / Vicky's 0xe7c7ec0 is past the 45-row list's OLD
     * words (0xe7c7e00..0xe7c7eb4), so seriess.inc's rule (ss_words_taken) does not see them as a user */
    CHECK(b == 11 && xx == 5 && uu == 12 && s == 2 && off == 17, "B %d X %d U %d S %d off %d (11 5 12 2 17)", b, xx, uu, s,
          off);
    CHECK((find_slot("freecam")->vpf & UP_VP_S) && !(find_slot("char-mandy")->vpf & UP_VP_S), "S: Freecam, not Mandy");
    CHECK(strcmp(find_slot("fps60")->why, UP_RES_WHY) == 0, "60 FPS: %s", find_slot("fps60")->why);
    CHECK(strcmp(find_slot("weatherfix")->why, UP_CRASH_WHY) == 0, "Weather fix: %s", find_slot("weatherfix")->why);
    /* R10 */
    struct up_ent *u = find("Uses our data");
    CHECK(u && u->state == UP_NA && strncmp(u->why, UP_OURS_WHY, strlen(UP_OURS_WHY)) == 0 && strstr(u->why, "0xe7c6000"),
          "R10 hit: %d %s", u ? u->state : -1, u ? u->why : "");
    u = find("Next to our data");
    CHECK(u && u->state == UP_OFF, "R10: a word just past the launch hook's data is not ours (%d %s)", u ? u->state : -1,
          u ? u->why : "");
    u = find("Uses the stage's data");
    CHECK(u && u->state == UP_NA && strstr(u->why, UP_OURS_WHY " (0xe7c6c40, the first stage's data)"),
          "R10 hit on the first stage's data: %d %s", u ? u->state : -1, u ? u->why : "");
    u = find("Next to the stage's data");
    CHECK(u && u->state == UP_OFF, "R10: a word just past the first stage's data is not ours (%d %s)",
          u ? u->state : -1, u ? u->why : "");
    /* the lists: no VI-Patch entry with a slot on the generic page; every one of its entries on its own */
    up_write_list();
    up_write_vp_list(T_PIECES);
    size_t ll;
    char *list = slurp(g_list, &ll);
    CHECK(list && !strstr(list, "ps5-fg-patches/VI-Patch.xml") && strstr(list, "zz-VI-Patch-copy.xml\tFirst person"),
          "generic list: VI-Patch's file left out, its copy in");
    free(list);
    char *vl = slurp(g_vp_list, &ll);
    CHECK(vl != NULL, "no VI-Patch list");
    if (!vl)
        return;
    /* mode OFF: the first stage's size 0 */
    CHECK(strstr(vl, "\n#file\tps5-fg-patches/VI-Patch.xml\t33\t33\n") &&
              strstr(vl, "\n#pieces\t3877\t2068\t53\t303\t36\t181\t51\t0\n#codemem\toff\t-\n#taken\t-\n"),
          "list head:\n%.300s", vl);
    int rows = 0;
    for (const char *q = vl; (q = strchr(q, '\n')) != NULL && q[1]; q++)
        rows += q[1] != '#';
    CHECK(rows == 33, "list rows %d", rows);
    char row[2048], f[7][256];
    CHECK(list_row(vl, "nomotionblur", row, sizeof(row), f) == 6 && !strcmp(f[1], "na") && !strcmp(f[3], "B:noblur") &&
              !strcmp(f[4], "-") && !strcmp(f[5], "No Motion Blur"),
          "row: %s", row);
    CHECK(list_row(vl, "fps60", row, sizeof(row), f) == 7 && !strcmp(f[1], "na") && !strcmp(f[3], "X") &&
              !strcmp(f[6], UP_RES_WHY),
          "row: %s", row);
    CHECK(list_row(vl, "weatherfix", row, sizeof(row), f) == 7 && !strcmp(f[3], "B:weather-story") &&
              !strcmp(f[4], "8f6a400:506") && !strcmp(f[6], UP_CRASH_WHY),
          "row: %s", row);
    CHECK(list_row(vl, "firstperson", row, sizeof(row), f) == 6 && !strcmp(f[1], "off") && !strcmp(f[3], "U") &&
              !strcmp(f[4], "8f692e0:156") && strlen(f[2]) == 8,
          "row: %s", row);
    CHECK(list_row(vl, "noclothing", row, sizeof(row), f) == 6 &&
              !strcmp(f[4], "8f69580:378,8f69800:893,8f6a000:501,8f6a39e:88,8f6ae00:109"),
          "row: %s", row);
    CHECK(list_row(vl, "gyroaim", row, sizeof(row), f) == 6 && !strcmp(f[3], "U,S"), "row: %s", row);
    CHECK(list_row(vl, "nocamerashake", row, sizeof(row), f) == 6 && !strcmp(f[3], "-"), "row: %s", row);
    printf("VI-Patch list (fixture):\n%.900s...\n", vl);
    free(vl);

    /* picks: by slot; an untested one waits for Untested entries SHOW; an old Your XML patches switch counts */
    vp_pick("firstperson", 1), vp_pick("nobloom", 1), vp_pick("nocamerashake", 1), vp_pick("noclothing", 1);
    vp_pick("skipintro", 1); /* a built-in one, picked by hand: "already in place" with the built-in on */
    switch_on("Uncensored");
    up_load();
    CHECK(find_slot("firstperson")->state == UP_SKIPPED && !strcmp(find_slot("firstperson")->why, UP_UNTESTED_WHY),
          "untested: %d %s", find_slot("firstperson")->state, find_slot("firstperson")->why);
    CHECK(find_slot("nocamerashake")->state == UP_WANT && find_slot("uncensored")->state == UP_WANT &&
              find_slot("skipintro")->state == UP_WANT,
          "picks wanted");
    mkdir(g_vp_untested, 0777);
    g_out[0] = 0;
    up_load();
    CHECK(find_slot("firstperson")->state == UP_WANT && find_slot("nobloom")->state == UP_WANT &&
              find_slot("noclothing")->state == UP_WANT && find_slot("firstperson")->vp_new,
          "untested entries with SHOW");
    CHECK(strstr(g_out, "VI-Patch \"Uncensored\" (uncensored, by A. Tester, version 1.22): picked (by its old Your XML "
                        "patches switch) - new: on trial at this launch"),
          "log: %s", g_out);

    /* apply: the padding as the game had it (a baked-in byte run), then the built-ins this launch writes, then ours */
    switch_on("Generic cave");
    up_load();
    uintptr_t base = fresh_mem();
    if (!base)
        return;
    memset(g_mem + 0x8f69400u, 0xab, 8);
    up_snapshot_padding(1, base);
    int want[GP_COUNT] = {0};
    static const char *const ON[] = {"noblur", "novignette", "nodarkedges", "nodof",        "nolensflare",
                                     "skipintro", "closefix", "weather",     "weather-story", "ps5-preset"};
    for (size_t i = 0; i < sizeof(ON) / sizeof(ON[0]); i++)
        gp_to_mem(ON[i], want);
    up_apply(1, base, want);
    u = find_slot("firstperson");
    CHECK(u->state == UP_APPLIED && g_mem[0x8f692e0u] == 0xcc, "First person: %d %s", u->state, u->why);
    u = find_slot("nobloom");
    CHECK(u->state == UP_APPLIED, "No Bloom applies beside No lens flare (its shared line a no-op): %d %s", u->state,
          u->why);
    u = find_slot("noclothing");
    CHECK(u->state == UP_SKIPPED && !strcmp(u->why, "no room beside frame generation's code (module loader 2068 bytes)") &&
              g_mem[0x8f69580u] == 0,
          "No clothing with the Story fix: %d %s", u->state, u->why);
    CHECK(find_slot("skipintro")->state == UP_ALREADY, "Skip intro (built in, on): %d", find_slot("skipintro")->state);
    CHECK(find_slot("uncensored")->state == UP_APPLIED && find_slot("nocamerashake")->state == UP_APPLIED, "byte patches");
    CHECK(find("Generic cave")->state == UP_APPLIED, "Generic cave: %s", find("Generic cave")->why);
    /* frame generation's pieces still have a place around everything written (what cave.inc will do next) */
    {
        static uint8_t area[CL_HI - CL_LO];
        memcpy(area, g_mem + CL_LO, sizeof(area));
        struct cl_range ex[CL_MAX_EXTRA];
        const int n = up_room_extra(area, cl_pad_byte(area), ex, CL_MAX_EXTRA);
        CHECK(vp_room_place(area, ex, n, T_PIECES, NULL) < 0, "the pieces are placed after the gate");
    }
    /* the trial file holds the picks written at this launch */
    size_t tl;
    char *tr = slurp(g_vp_trying, &tl);
    CHECK(tr && !strcmp(tr, "nobloom\nnocamerashake\nfirstperson\nuncensored\n"), "trial file: %s", tr ? tr : "(none)");
    free(tr);
    up_write_vp_list(T_PIECES);
    vl = slurp(g_vp_list, &ll);
    CHECK(vl && strstr(vl, "\n#taken\t8f69400:8,8f6bb00:16\n"), "taken: %.400s", vl ? vl : "");
    CHECK(list_row(vl, "noclothing", row, sizeof(row), f) == 7 && !strcmp(f[1], "skipped") && strstr(f[6], "no room"),
          "row: %s", row);
    CHECK(list_row(vl, "firstperson", row, sizeof(row), f) == 6 && !strcmp(f[1], "applied"), "row: %s", row);
    free(vl);

    /* the game never reached its world: the next launch holds the picks on trial */
    g_out[0] = 0;
    up_load();
    CHECK(!exists(g_vp_trying), "the trial file is gone");
    snprintf(p, sizeof(p), "%sfirstperson", g_vp_prefix);
    CHECK(!exists(p), "the held pick is switched off");
    snprintf(p, sizeof(p), "%s%08x", g_flag, find_slot("uncensored")->e.id);
    CHECK(!exists(p), "its old Your XML patches switch too");
    u = find_slot("firstperson");
    CHECK(u->state == UP_OFF && (u->vpf & UP_VP_H) && !strcmp(u->why, UP_HELD_WHY), "held: %d %#x %s", u->state, u->vpf,
          u->why);
    CHECK(find_slot("uncensored")->state == UP_OFF && (find_slot("uncensored")->vpf & UP_VP_H), "Uncensored held");
    CHECK(find_slot("skipintro")->state == UP_WANT && !(find_slot("skipintro")->vpf & UP_VP_H), "not on trial: kept");
    CHECK(strstr(g_out, "\"firstperson\" HELD"), "the log says it");
    up_write_vp_list(T_PIECES);
    vl = slurp(g_vp_list, &ll);
    CHECK(list_row(vl, "firstperson", row, sizeof(row), f) == 7 && !strcmp(f[1], "off") && !strcmp(f[3], "U,H"),
          "row: %s", row);
    free(vl);

    /* picked again, a fresh game: applied on trial, then the world is reached - the trial ends, the ids are kept */
    vp_pick("firstperson", 1), vp_pick("nobloom", 1);
    up_load();
    base = fresh_mem();
    memset(want, 0, sizeof(want));
    for (size_t i = 0; i < sizeof(ON) / sizeof(ON[0]); i++)
        gp_to_mem(ON[i], want);
    up_apply(1, base, want);
    CHECK(find_slot("firstperson")->state == UP_APPLIED && exists(g_vp_trying), "applied on trial");
    up_vp_world_reached();
    CHECK(!exists(g_vp_trying), "the world: no trial file");
    char *ids = slurp(g_vp_ids, &tl);
    char want_ids[256];
    snprintf(want_ids, sizeof(want_ids), "nobloom\t%08x\nskipintro\t%08x\nfirstperson\t%08x\n",
             find_slot("nobloom")->e.id, find_slot("skipintro")->e.id, find_slot("firstperson")->e.id);
    CHECK(ids && !strcmp(ids, want_ids), "ids:\n%s\nexpected:\n%s", ids ? ids : "(none)", want_ids);
    free(ids);
    /* the next launch: the same ids, nothing on trial */
    up_load();
    CHECK(find_slot("firstperson")->state == UP_WANT && !find_slot("firstperson")->vp_new &&
              !(find_slot("firstperson")->vpf & UP_VP_N),
          "same id: not on trial");
    base = fresh_mem();
    for (size_t i = 0; i < sizeof(ON) / sizeof(ON[0]); i++)
        gp_to_mem(ON[i], want);
    up_apply(1, base, want);
    CHECK(find_slot("firstperson")->state == UP_APPLIED && !exists(g_vp_trying), "applied, no trial file");
    /* a newer file (its id changed): the pick stays, N, on trial */
    snprintf(p, sizeof(p), "firstperson\t12345678\nnobloom\t%08x\n", find_slot("nobloom")->e.id);
    put(g_vp_ids, p);
    up_load();
    u = find_slot("firstperson");
    CHECK(u->state == UP_WANT && (u->vpf & UP_VP_N) && u->vp_new && u->vp_was == 0x12345678u, "changed id: %d %#x %d",
          u->state, u->vpf, u->vp_new);
    CHECK(!(find_slot("nobloom")->vpf & UP_VP_N) && !find_slot("nobloom")->vp_new, "No Bloom: same id");

    /* the 11 built-in ones, picked by hand with their built-ins on: all already in place (the Weather fix with its
     * allow switch). Both PS5 Pro presets write the same sites: the TAA one is a round of its own. */
    for (int i = 0; i < VP_NROWS; i++)
        if (VP_ROWS[i].builtin)
            vp_pick(VP_ROWS[i].slot, 1);
    mkdir(g_allow, 0777);
    up_load();
    base = fresh_mem();
    memset(want, 0, sizeof(want));
    for (size_t i = 0; i < sizeof(ON) / sizeof(ON[0]); i++)
        gp_to_mem(ON[i], want);
    up_apply(1, base, want);
    int already = 0;
    for (int i = 0; i < VP_NROWS; i++)
        if (VP_ROWS[i].builtin && strcmp(VP_ROWS[i].slot, "ps5pro-taa") != 0) {
            u = find_slot(VP_ROWS[i].slot);
            already += u->state == UP_ALREADY;
            CHECK(u->state == UP_ALREADY, "%s: %d %s", u->e.name, u->state, u->why);
        }
    up_vp_world_reached(); /* that game reached its world (the TAA entry went in, on trial, beside the PSSR one) */
    up_load();
    base = fresh_mem();
    memset(want, 0, sizeof(want));
    gp_to_mem("ps5-preset-taa", want);
    up_apply(1, base, want);
    already += find_slot("ps5pro-taa")->state == UP_ALREADY;
    CHECK(find_slot("ps5pro-taa")->state == UP_ALREADY, "ps5pro-taa: %d %s", find_slot("ps5pro-taa")->state,
          find_slot("ps5pro-taa")->why);
    CHECK(already == 11, "built-in entries already in place: %d of 11", already);
    rmdir(g_allow);
    munmap(g_mem, VA_EBOOT_END);
    g_mem = NULL;

    /* an entry that is no longer byte for byte its built-in: a new entry, on the generic page */
    x = fx_xml(0xcc, NULL, 0, "No Vignette");
    snprintf(p, sizeof(p), "%s/VI-Patch.xml", g_ours);
    put(p, x);
    free(x);
    g_out[0] = 0;
    up_load();
    CHECK(up_vp_known == 32 && find("No Vignette") && !find("No Vignette")->slot[0] && !find_slot("novignette"),
          "not proven: known %d", up_vp_known);
    CHECK(strstr(g_out, "\"No Vignette\" is not byte for byte the built-in \"No vignette\" any more"), "the log says it");
    up_write_list();
    up_write_vp_list(T_PIECES);
    list = slurp(g_list, &ll);
    CHECK(list && strstr(list, "ps5-fg-patches/VI-Patch.xml\tNo Vignette"), "generic list: the unproven entry");
    free(list);
    vl = slurp(g_vp_list, &ll);
    CHECK(list_row(vl, "-", row, sizeof(row), f) == 6 && !strcmp(f[5], "No Vignette") && !strcmp(f[1], "off"),
          "row: %s", row);
    CHECK(vl && strstr(vl, "\n#file\tps5-fg-patches/VI-Patch.xml\t33\t32\n"), "file line");
    free(vl);
    vp_teardown();
    printf("VI-Patch fixture done\n");
}

/* VI-Patch step 2 (THIET-KE-VIPATCH-STEP2.md 4.1): the room gate by code memory's mode. No clothing with the Story
 * Mode Weather Fix on: no room in mode OFF (the module loader) and TRIAL (the same, the trial text: mode PROVEN would
 * take it), applied in mode PROVEN (the launch hook and the module loader are not in the padding). The list's #pieces
 * and #codemem lines follow the mode. */
static void test_vp_modes(void) {
    static const struct {
        int mode;
        const char *why; /* cave.inc's g_codemem_why */
        int applied;
        const char *skip, *pieces, *codemem;
    } M[] = {
        {VP_CM_OFF, "", 0, "no room beside frame generation's code (module loader 2068 bytes)",
         "\n#pieces\t3877\t2068\t53\t303\t36\t181\t51\t0\n", "\n#codemem\toff\t-\n"},
        {VP_CM_TRIAL, "", 0, UP_TRIAL_ROOM_WHY, "\n#pieces\t3877\t2068\t53\t303\t36\t181\t51\t768\n",
         "\n#codemem\ttrial\t-\n"},
        {VP_CM_PROVEN, "", 1, NULL, "\n#pieces\t0\t0\t53\t303\t36\t181\t51\t768\n", "\n#codemem\tproven\t-\n"},
        /* lowered by cave.inc at the placement (no room for the stage): the list says why */
        {VP_CM_OFF, "no room for the first stage (768 bytes) in the code padding at this launch", 0,
         "no room beside frame generation's code (module loader 2068 bytes)",
         "\n#pieces\t3877\t2068\t53\t303\t36\t181\t51\t0\n",
         "\n#codemem\toff\tno room for the first stage (768 bytes) in the code padding at this launch\n"},
    };
    CHECK(!strcmp(UP_TRIAL_ROOM_WHY,
                  "no room beside frame generation's code (code memory is on trial on this console: one launch)"),
          "the trial text");
    for (size_t m = 0; m < sizeof(M) / sizeof(M[0]); m++) {
        vp_setup("/tmp/up-vpm-XXXXXX");
        char p[400];
        char *x = fx_xml(0xcc, NULL, 0, NULL);
        snprintf(p, sizeof(p), "%s/VI-Patch.xml", g_ours);
        put(p, x);
        free(x);
        mkdir(g_vp_untested, 0777);
        vp_pick("noclothing", 1), vp_pick("nobloom", 1);
        g_cm_mode = M[m].mode;
        snprintf(g_cm_why, sizeof(g_cm_why), "%s", M[m].why);
        up_load();
        const uintptr_t base = fresh_mem();
        if (!base)
            return;
        int want[GP_COUNT] = {0};
        gp_to_mem("weather-story", want);
        up_apply(1, base, want);
        const struct up_ent *u = find_slot("noclothing");
        if (M[m].applied)
            CHECK(u->state == UP_APPLIED && g_mem[0x8f69580u] == 0xcc, "mode %s: No clothing applied (%d %s)",
                  VP_CM_NAME[M[m].mode], u->state, u->why);
        else
            CHECK(u->state == UP_SKIPPED && !strcmp(u->why, M[m].skip) && g_mem[0x8f69580u] == 0,
                  "mode %s: No clothing skipped (%d %s)", VP_CM_NAME[M[m].mode], u->state, u->why);
        CHECK(find_slot("nobloom")->state == UP_APPLIED, "mode %s: No Bloom applied", VP_CM_NAME[M[m].mode]);
        uint32_t sz[VP_NPIECES];
        one_cave_sizes(sz);
        up_write_vp_list(sz);
        size_t ll;
        char *vl = slurp(g_vp_list, &ll);
        CHECK(vl && strstr(vl, M[m].pieces) && strstr(vl, M[m].codemem), "mode %s: list head:\n%.300s",
              VP_CM_NAME[M[m].mode], vl ? vl : "");
        char row[2048], f[7][256];
        CHECK(list_row(vl, "noclothing", row, sizeof(row), f) == (M[m].applied ? 6 : 7) &&
                  !strcmp(f[1], M[m].applied ? "applied" : "skipped") && (M[m].applied || !strcmp(f[6], M[m].skip)),
              "mode %s: row: %s", VP_CM_NAME[M[m].mode], row);
        free(vl);
        munmap(g_mem, VA_EBOOT_END);
        g_mem = NULL;
        vp_teardown();
    }
    g_cm_mode = VP_CM_OFF, g_cm_why[0] = 0;
}

/* the detection: 4 of VI-Patch's own rows are not enough, 5 are (VI-Patch's 12-01 file has 7); our own XML is never
 * VI-Patch's file */
static void test_vp_detect(const char *repo_xml) {
    vp_setup("/tmp/up-vpd-XXXXXX");
    char p[400];
    size_t len;
    char *x = slurp(repo_xml, &len);
    put(g_psp, x);
    free(x);
    up_load();
    CHECK(up_vp_file == -1, "our own XML taken for VI-Patch's");
    static const char *const OWN[] = {"No Bloom", "No Camera Shake", "First person", "No clothing", "Uncensored",
                                      "Freecam",  "Gyro aim",        "Gore dead bodies"};
    x = fx_xml(0xcc, OWN, 4, NULL);
    snprintf(p, sizeof(p), "%s/seven.xml", g_ours);
    put(p, x);
    free(x);
    up_load();
    CHECK(up_vp_file == -1, "4 rows taken for VI-Patch's file");
    up_write_vp_list(T_PIECES);
    char *vl = slurp(g_vp_list, &len);
    CHECK(vl && strstr(vl, "\n#file\t-\t0\t0\n") && strstr(vl, "\n#taken\t-\n"), "no file: %.200s", vl ? vl : "");
    free(vl);
    x = fx_xml(0xcc, OWN, 5, NULL);
    put(p, x);
    free(x);
    up_load();
    CHECK(up_vp_file >= 0 && up_vp_known == 5, "5 rows: file %d known %d", up_vp_file, up_vp_known);
    vp_teardown();
}

/* VIPATCH_XML=<the player's PPSA38500.xml>: the same load on the real file (never in the repository), with the numbers
 * THIET-KE-VIPATCH-MENU.md gives for v1.9.5: 33 entries, 33 known, the 11 built-in ones proven, 5 blocked, nothing
 * hitting our data, and 120 / 80 / 32 combinations of its nine cave entries that leave room */
static int test_vp_real(const char *path) {
    vp_setup("/tmp/up-vpr-XXXXXX");
    size_t len;
    char *x = slurp(path, &len);
    if (!x) {
        printf("VIPATCH_XML=%s: cannot read it\n", path);
        g_fail++;
        return 0;
    }
    char p[400];
    snprintf(p, sizeof(p), "%s/PPSA38500.xml", g_ours);
    put(p, x);
    free(x);
    mkdir(g_vp_untested, 0777);
    up_load();
    int b = 0, xx = 0, s = 0, u = 0, r10 = 0, cave = 0;
    for (int k = 0; k < up_n; k++) {
        const struct up_ent *e = &up_ents[k];
        b += !!(e->vpf & UP_VP_B), xx += !!(e->vpf & UP_VP_X), s += !!(e->vpf & UP_VP_S), u += !!(e->vpf & UP_VP_U);
        r10 += strncmp(e->why, UP_OURS_WHY, strlen(UP_OURS_WHY)) == 0;
    }
    /* the nine cave entries (one of each family), from the file's own lines */
    static const char *const NINE[] = {"firstperson", "noclothing", "char-mandy", "uw-219", "freecam",
                                       "gyroaim",     "nobloom",    "dism-25",    "nocriminalprofile"};
    struct cl_range er[9][16];
    int en[9] = {0};
    for (int i = 0; i < 9; i++) {
        const struct up_ent *e = find_slot(NINE[i]);
        char t[1100];
        if (e) {
            up_cave_text(e, t, sizeof(t));
            en[i] = vp_parse_ranges(t, er[i], 0, 16);
            cave += en[i] > 0;
        }
    }
    /* mode OFF (step 1), then step 2's TRIAL and PROVEN (the needed pieces: 120 / 80 / 32, and all) */
    int fit[3] = {0}, total[3] = {0}, fit_t[3] = {0}, fit_p[3] = {0};
    uint32_t trial[VP_NPIECES], proven[VP_NPIECES];
    t_sizes(VP_CM_TRIAL, trial), t_sizes(VP_CM_PROVEN, proven);
    for (int config = 0; config < 3; config++)
        for (unsigned set = 0; set < 512u; set++) {
            if (config == 2 && (set & (1u << 3)))
                continue; /* Ultrawide and Field of view: not both */
            struct cl_range r[96];
            int n = 0;
            for (int k = 0; k < VP_NBUILTIN_CODE; k++)
                if ((config >= 1 && !strcmp(VP_BUILTIN_CODE[k].id, "weather-story")) || config >= 2)
                    r[n].va = VP_BUILTIN_CODE[k].va, r[n].len = VP_BUILTIN_CODE[k].len, n++;
            for (int i = 0; i < 9; i++)
                for (int j = 0; (set & (1u << i)) && j < en[i]; j++)
                    r[n++] = er[i][j];
            total[config]++;
            fit[config] += vp_room_fits(r, n, T_PIECES);
            fit_t[config] += vp_room_fits(r, n, trial);
            fit_p[config] += vp_room_fits(r, n, proven);
        }
    printf("VIPATCH_XML %s:\n  %d entries, %d known, %d built-in proven, %d blocked, %d untested, %d using the Series S "
           "words, %d using our data (R10); %d cave entries found\n  room: %d of %d / %d of %d / %d of %d\n",
           path, up_vp_entries, up_vp_known, b, xx, u, s, r10, cave, fit[0], total[0], fit[1], total[1], fit[2],
           total[2]);
    CHECK(up_vp_file >= 0 && up_vp_entries == 33 && up_vp_known == 33 && b == 11 && xx == 5 && r10 == 0 && cave == 9,
          "the real file's numbers differ from v1.9.5's");
    printf("  room in mode TRIAL: %d / %d / %d; in mode PROVEN: %d / %d / %d\n", fit_t[0], fit_t[1], fit_t[2], fit_p[0],
           fit_p[1], fit_p[2]);
    CHECK(fit[0] == 120 && fit[1] == 80 && fit[2] == 32, "room %d / %d / %d (120 / 80 / 32 expected)", fit[0], fit[1],
          fit[2]);
    CHECK(fit_t[0] == 120 && fit_t[1] == 80 && fit_t[2] == 32, "TRIAL: room %d / %d / %d (120 / 80 / 32 expected)",
          fit_t[0], fit_t[1], fit_t[2]);
    CHECK(fit_p[0] == total[0] && fit_p[1] == total[1] && fit_p[2] == total[2], "PROVEN: room %d / %d / %d (all)",
          fit_p[0], fit_p[1], fit_p[2]);
    up_write_vp_list(T_PIECES);
    char *vl = slurp(g_vp_list, &len);
    printf("--- its ps5-fg-vp-list.txt (Untested entries SHOW, nothing picked) ---\n%s---\n", vl ? vl : "(none)");
    free(vl);
    vp_teardown();
    return 1;
}

#if GB_HAVE_0103
/* VIPATCH_XML_DIR=<folder>: vipatch-0102.xml and vipatch-0103.xml (tools/vipatch_gen.py) of it side by side in the
 * mod's folder, as on a console that has both builds of the game: each build gets its own file's rows, the built-in
 * ones proven against that build's own table, nothing on our data, and every entry of its own code whole */
static void test_vp_two_real(const char *dir) {
    static const char *const FILES[2] = {"vipatch-0102.xml", "vipatch-0103.xml"};
    for (int b = 0; b < 2; b++) {
        vp_setup("/tmp/up-vp2-XXXXXX");
        for (int f = 0; f < 2; f++) {
            char p[600];
            size_t len;
            snprintf(p, sizeof(p), "%s/%s", dir, FILES[f]);
            char *x = slurp(p, &len);
            CHECK(x != NULL, "%s: cannot read it", p);
            if (!x)
                continue;
            snprintf(p, sizeof(p), "%s/%s", g_ours, FILES[f]);
            put(p, x);
            free(x);
        }
        mkdir(g_vp_untested, 0777);
        g_gb = b ? GB_0103 : GB_0102, g_gb_title = b;
        up_load();
        int n = 0, bi = 0, x = 0, u = 0, r10 = 0, plain = 0;
        for (int k = 0; k < up_n; k++) {
            const struct up_ent *e = &up_ents[k];
            if (!e->slot[0])
                continue;
            n++, bi += !!(e->vpf & UP_VP_B), x += !!(e->vpf & UP_VP_X), u += !!(e->vpf & UP_VP_U);
            r10 += strncmp(e->why, UP_OURS_WHY, strlen(UP_OURS_WHY)) == 0;
            plain += !(e->vpf & (UP_VP_B | UP_VP_X | UP_VP_U)) && !e->why[0];
            printf("  %s %-32.32s%s%s%s %s\n", b ? "01.003" : "01.002", e->e.name, e->vpf & UP_VP_B ? " built-in" : "",
                   e->vpf & UP_VP_X ? " blocked" : "", e->vpf & UP_VP_U ? " untested" : "", e->why);
        }
        printf("two real files, %s: file %s, %d rows, %d built-in, %d blocked, %d untested, %d free, %d on our data\n",
               b ? "01.003.001" : "01.002.001", up_vp_file >= 0 ? up_files[up_vp_file].name : "-", n, bi, x, u, plain, r10);
        CHECK(up_vp_file >= 0 && strstr(up_files[up_vp_file].name, FILES[b]), "the running build's file is the one taken");
        CHECK(n == (b ? 30 : 31) && r10 == 0, "%d rows, %d on our data", n, r10);
        vp_teardown();
    }
#if VT_HAVE_0103
    /* VI-Patch's own file (vipatch-1.9.5-0102.xml, made for PPSA38500 01.002.001) alone, on 01.003.001 with either title
     * id: the same rows with the same ids as the file vipatch_gen.py made on the PC */
    static uint32_t ids[UP_MAX];
    int nids = 0;
    for (int r = 0; r < 3; r++) {
        vp_setup("/tmp/up-vp3-XXXXXX");
        char p[600];
        size_t len;
        snprintf(p, sizeof(p), "%s/%s", dir, r ? "vipatch-1.9.5-0102.xml" : "vipatch-0103.xml");
        char *x = slurp(p, &len);
        CHECK(x != NULL, "%s: cannot read it", p);
        snprintf(p, sizeof(p), "%s/VI-Patch.xml", g_ours);
        if (x)
            put(p, x);
        free(x);
        mkdir(g_vp_untested, 0777);
        g_gb = GB_0103, g_gb_title = r == 2 ? 0 : 1;
        up_load();
        int same = 0, rows = 0, bi = 0, off = 0;
        for (int k = 0; k < up_n; k++) {
            const struct up_ent *e = &up_ents[k];
            if (!e->slot[0] || !up_vp_here(e))
                continue;
            rows++, bi += !!(e->vpf & UP_VP_B), off += e->state == UP_OFF;
            if (!r)
                ids[nids++] = e->e.id;
            for (int j = 0; j < nids; j++)
                same += ids[j] == e->e.id;
        }
        printf("VI-Patch's file on 01.003.001, %s: %d rows, %d built-in, %d to pick, %d the same as the PC's\n",
               !r ? "moved on the PC" : r == 1 ? "PPSA01547" : "PPSA38500", rows, bi, off, same);
        CHECK(rows == 30 && same == 30, "%d rows, %d the same", rows, same);
        vp_teardown();
    }
#endif
    g_gb = GB_0102, g_gb_title = 0;
}
#endif

int main(int argc, char **argv) {
    const char *repo_xml = argc > 1 ? argv[1] : "patches/PPSA38500.xml";
    test_repo_xml(repo_xml);
    test_edges();
    test_apply(repo_xml);
    test_psp_padding();
#if GB_HAVE_0103
    test_other_build();
    test_vipatch_two_builds();
#endif
    test_vipatch();
    test_vp_modes();
    test_vp_detect(repo_xml);
    const char *real = getenv("VIPATCH_XML");
    if (real && real[0])
        test_vp_real(real);
    else
        printf("VIPATCH_XML not set: the check on the real VI-Patch file is left out\n");
#if GB_HAVE_0103
    const char *two = getenv("VIPATCH_XML_DIR");
    if (two && two[0])
        test_vp_two_real(two);
#endif
    printf("%s (%d failure%s)\n", g_fail ? "FAIL" : "PASS", g_fail, g_fail == 1 ? "" : "s");
    return g_fail ? 1 : 0;
}
