/* user_patches.inc (included by patches.inc) - the players' own patches, in the PS Patch System's XML format
 * (xml_patches.h), applied by this payload at launch together with the built-in ones, so the PS Patch System is not
 * needed for them either.
 *   Where:   /data/user/patches/xml_prospero/PPSA38500.xml (the PS Patch System's own file, so patches people already
 *            have show up) and every *.xml in /data/viceFx/ps5-fg-patches/.
 *   Menu:    this payload lists every entry it found in /data/viceFx/ps5-framegen-logs/ps5-fg-xml-list.txt; the in-game menu's
 *            "Overlay & patches" > "Your XML patches" page shows that list and switches an entry on with
 *            /data/viceFx/ps5-fg-xml-<id> (applied at the next launch). The id is a hash of the entry's name and lines, so
 *            an edited entry is a new one and starts switched off.
 *   Safety:  an XML line carries no original bytes, so nothing here can tell a wrong address from a right one. So:
 *            - only entries for the running build (AppVer 01.002.001 or 01.003.001, AppElf eboot.bin), and only when the game's code is
 *              that build's (the fingerprint regions other than the PSSR check match);
 *            - an entry is written whole or not at all: every line is checked first - inside the eboot, readable,
 *              not on one of frame generation's own sites (hook stubs, GOT and vtable slots, the code cave, the
 *              upscaler code the motion vectors come from, the shared data), not on a built-in patch applied at this
 *              launch, not on another of the player's entries - unless it writes the bytes already there;
 *            - every line is logged with the bytes it replaced;
 *            - an entry whose code points at memory frame generation keeps its live data in is not usable (R10,
 *              up_ours_hit), and one with lines in the game's code padding is written only when frame generation's
 *              own code still has a place beside it (the room gate, vp_room.h): no place = SKIPPED, so frame generation
 *              always starts.
 *   VI-Patch (ps5-fsr4-lite THIET-KE-VIPATCH-MENU.md, step 1): the first file whose entries are VI-Patch's
 *            (vipatch_rows.h: at least 8 of VI-Patch's own rows) gets the menu's VI-Patch page. Its known entries are
 *            picked by slot, /data/viceFx/ps5-fg-vp-<slot>, whatever their id (a newer VI-Patch file keeps the picks; an old
 *            /data/viceFx/ps5-fg-xml-<id> counts too), listed in /data/viceFx/ps5-framegen-logs/ps5-fg-vp-list.txt (up_write_vp_list)
 *            and no longer in ps5-fg-xml-list.txt. An entry claimed to be a built-in patch is shown as one only when
 *            every line of it is inside that built-in's lines with the same bytes. Entries not tested with frame
 *            generation yet (VP_F_U) apply only with /data/viceFx/ps5-fg-vp-untested. A new pick (or one whose entry changed)
 *            is on trial for one launch: its slot goes into /data/viceFx/ps5-fg-vp-trying before it is written, the file goes
 *            when the game reaches its world (up_vp_world_reached), and a launch that finds it takes those picks away
 *            ("held") - an entry that crashes the game while it loads costs one launch, not a loop. */
#include <dirent.h>

#include "game_build.h" /* the running build: an entry's lines are ITS addresses, the lists below keep 01.002.001's */
#include "gp_now.h"     /* GP_NOW: the built-in patches of the running build */
#define UP_APPVER gb_version()  /* the running build (gb_pick, before up_load) */
#define XP_PSP_APPVER UP_APPVER /* xml_patches.h: the AppVer item the PS Patch System matches on this build */
#include "xml_patches.h"
#include "vp_translate.h" /* VI-Patch's file for 01.002.001 moved to the running build */
#include "seriess_build.h" /* the Series S words (SS_RNG_V2 / V3) and ss_words_hit_rng (up_words_hit) */
#include "ssk_build.h"     /* SSK_KEYHIT */
#include "vipatch_rows.h"  /* VI-Patch's entries: slots, names, families, flags */
#include "vp_room.h"       /* the room gate: cave_layout.h's cl_place for our three needed pieces */

#define UP_PSP_SUBDIR "xml_prospero"
/* "<title id>.xml" and what goes before it: the PS Patch System's file for the running title. 4 texts at a time */
static const char *up_title_file(const char *before) {
    static char s[4][64];
    static unsigned n;
    char *p = s[n++ & 3u];
    snprintf(p, sizeof(s[0]), "%s%s.xml", before, gb_title());
    return p;
}
/* the paths: overridable for the host test (tests/user_patches_test.c) */
#ifndef UP_PSP_XML
#define UP_PSP_XML up_title_file("/data/user/patches/" UP_PSP_SUBDIR "/")
#endif
#ifndef UP_DIR
#define UP_DIR "/data/viceFx/ps5-fg-patches"
#endif
#ifndef UP_LIST
#define UP_LIST "/data/viceFx/ps5-framegen-logs/ps5-fg-xml-list.txt"
#endif
#ifndef UP_FLAG_PREFIX
#define UP_FLAG_PREFIX "/data/viceFx/ps5-fg-xml-" /* + the entry's id: switched on (the menu writes it) */
#endif
/* which of its file's entries the PS Patch System itself writes at launch: its settings, by entry key (xml_patches.h,
 * xp_sid). Its server reads this file at every launch and writes nothing when it is not there. */
#ifndef UP_PSP_SETTINGS
#define UP_PSP_SETTINGS "/data/user/patches/xml_prospero/!_settings.xml"
#endif
#define UP_PSP_FILE up_title_file("")
/* VI-Patch's page (vipatch_rows.h): its list, the picks by slot, the untested switch, the trial file and the ids the
 * picks were last tried with (the payload's own record: the menu's switches are folders, they hold no text) */
#ifndef UP_VP_LIST
#define UP_VP_LIST "/data/viceFx/ps5-framegen-logs/ps5-fg-vp-list.txt"
#endif
#ifndef UP_VP_PREFIX
#define UP_VP_PREFIX "/data/viceFx/ps5-fg-vp-" /* + the entry's slot: picked (the menu writes it) */
#endif
#ifndef UP_VP_UNTESTED
#define UP_VP_UNTESTED "/data/viceFx/ps5-fg-vp-untested" /* the VI-Patch page's "Untested entries: SHOW" */
#endif
#ifndef UP_VP_TRYING
#define UP_VP_TRYING "/data/viceFx/ps5-fg-vp-trying" /* the slots on trial at this launch, one a line */
#endif
#ifndef UP_VP_IDS
#define UP_VP_IDS "/data/viceFx/ps5-fg-vp-ids.txt" /* "slot<TAB>id": the id each pick last reached the world with */
#endif
#ifndef UP_CAVEMOVE
#define UP_CAVEMOVE "/data/viceFx/ps5-fg-test-cavemove" /* cave.inc's test switch: the launch hook's usual place is taken */
#endif
#define UP_MAX_FILES 16
#define UP_MAX_BYTES (1u << 20) /* one file */
#define UP_MAX 96               /* entries kept (VI-Patch v1.9.5 alone has 33) */
#define UP_MAX_RANGES 512       /* lines of the player's entries written at one launch */

enum { UP_NA, UP_OFF, UP_WANT, UP_APPLIED, UP_ALREADY, UP_SKIPPED };
/* the VI-Patch list's flags (ps5-fg-vp-list.txt) */
#define UP_VP_B 1u  /* byte for byte the built-in patch up_ent.bi (proven) */
#define UP_VP_X 2u  /* not usable here (the detail says why) */
#define UP_VP_U 4u  /* not tested with frame generation yet */
#define UP_VP_S 8u  /* its code uses the Series S words: the Series S / Game graphics settings step aside */
#define UP_VP_N 16u /* picked, and the entry changed since (a newer file): applied, on trial */
#define UP_VP_H 32u /* held: the game did not reach its world with it on trial; its pick was taken away */
struct up_ent {
    struct xp_entry e;
    int file, state;
    char why[XP_WHY_MAX + 48];
    /* VI-Patch's file only: the slot ("" = none - the generic rule, /data/viceFx/ps5-fg-xml-<id>), the list's flags, the
     * built-in it is (GP_NOW index, -1), 1 = picked and new or changed since its last launch (on trial now), and the
     * id it last reached the world with (0 = never) */
    char slot[VP_SLOT_MAX];
    unsigned vpf;
    int bi, vp_new;
    uint32_t vp_was;
};
static struct {
    char name[96];
    char *buf;
    size_t len;
} up_files[UP_MAX_FILES];
static int up_nfiles, up_n, up_want;
static struct up_ent up_ents[UP_MAX];
#define UP_PSP_SHOWN up_title_file(UP_PSP_SUBDIR "/") /* the PS Patch System's own file, as up_load names it */
static int up_is_psp_file(int f) {
    return strcmp(up_files[f].name, UP_PSP_SHOWN) == 0;
}

/* the PS Patch System's settings (UP_PSP_SETTINGS), read once a launch by up_load:
 *   up_psp_set -1: no such file - its server then writes none of its file's entries;
 *              -2: there but unreadable, too big or too many entries switched on to keep - every entry of its file
 *                  counts as switched on (the safe guess);
 *            >= 0: how many entries (of every game) it has switched on; their keys are in up_psp_on[]. */
#define UP_PSP_ON_MAX 1024
static int up_psp_set = -1;
static uint32_t up_psp_on[UP_PSP_ON_MAX];
static void up_psp_settings_load(void) {
    up_psp_set = -1;
    const int fd = open(UP_PSP_SETTINGS, O_RDONLY);
    if (fd < 0)
        return;
    up_psp_set = -2;
    const off_t size = lseek(fd, 0, SEEK_END);
    char *b = size > 0 && (uint64_t)size <= UP_MAX_BYTES && lseek(fd, 0, SEEK_SET) == 0
                  ? (char *)malloc((size_t)size + 1)
                  : NULL;
    size_t got = 0;
    while (b && got < (size_t)size) {
        const ssize_t r = read(fd, b + got, (size_t)size - got);
        if (r <= 0)
            break;
        got += (size_t)r;
    }
    close(fd);
    if (!b || got != (size_t)size) {
        free(b);
        return;
    }
    b[got] = 0;
    const char *s = b, *end = b + got;
    int n = 0;
    while ((s = xp_find_tag(s, end, "<Patch")) != NULL) {
        const char *te = xp_tag_end(s, end);
        if (!te)
            break;
        const char *hs, *he, *es, *ee;
        /* its key as it writes it ("%08x"; it compares the text) and enabled as its reader's as_bool: 1 t T y Y */
        if (xp_attr_raw(s, te, "hash", &hs, &he) && he - hs == 8 && xp_attr_raw(s, te, "enabled", &es, &ee) &&
            es < ee && strchr("1tTyY", *es)) {
            uint32_t v = 0;
            int ok = 1;
            for (const char *c = hs; c < he && ok; c++)
                if (*c >= '0' && *c <= '9')
                    v = v * 16u + (uint32_t)(*c - '0');
                else if (*c >= 'a' && *c <= 'f')
                    v = v * 16u + (uint32_t)(*c - 'a' + 10);
                else
                    ok = 0;
            if (ok) {
                if (n >= UP_PSP_ON_MAX) {
                    free(b);
                    return; /* -2: more than we keep */
                }
                up_psp_on[n++] = v;
            }
        }
        s = te;
    }
    free(b);
    up_psp_set = n;
}
/* the entry's key in the PS Patch System's settings (its patch_hash_str) */
static uint32_t up_psp_key(const struct xp_entry *e) {
    return xp_sid_str(UP_PSP_SUBDIR) ^ xp_sid_str(UP_PSP_FILE) ^ e->psp_sid ^ e->psp_ver_sid;
}
/* 1 = the PS Patch System writes this entry of its own file at launch (switched on there, for this build) */
static int up_psp_writes(const struct xp_entry *e) {
    if (e->bad || !e->psp_ver_ok || (e->appelf[0] && strcasecmp(e->appelf, "eboot.bin") != 0))
        return 0;
    if (up_psp_set == -2)
        return 1;
    const uint32_t k = up_psp_key(e);
    for (int i = 0; i < up_psp_set; i++)
        if (up_psp_on[i] == k)
            return 1;
    return 0;
}

/* 1 = this entry's lines are in the game at this launch: written by this payload, or by the PS Patch System itself
 * (switched on in ITS settings; no settings file = none, an unreadable one = all). seriess.inc's words check: an entry
 * of its file that is switched off there is never written, so it may not keep a feature out (seriess-rt: "Freecam"
 * in the file, no settings file on the console, and Series S was SKIPPED at every launch) */
__attribute__((unused)) static int up_ent_in_game(const struct up_ent *u) {
    return u->state == UP_APPLIED || u->state == UP_ALREADY || (up_is_psp_file(u->file) && up_psp_writes(&u->e));
}

/* frame generation's own sites in the game (01.002.001's VA): an XML line may not change them */
static const struct {
    uint32_t va, len;
    const char *what;
} UP_KEEP[] = {
    {0x8f678e0u, 0x10u, "frame generation's display-buffer hook (m2inj)"},
    {0xa3eaa28u, 8u, "frame generation's display-buffer hook (m2inj)"},
    {0x8f69210u, 0x10u, "frame generation's flip hook (m3b3c)"},
    {0xa3eb6c0u, 8u, "frame generation's flip hook (m3b3c)"},
    {0xa3eb480u, 8u, "the command-buffer probe's submit hook (dcbprobe.inc)"},
    {0xa3ea780u, 8u, "the menu's controller hook (menu.inc)"},
    {0x8f67550u, 0x10u, "the PSSR check (frame generation sets it)"},
    {0xa3ea860u, 8u, "the PSSR check (frame generation sets it)"},
    /* v0.6: no longer the code cave - frame generation's own code goes around the entries written here (cave.inc) */
    {0xa34c548u, 8u, "the upscaler hook (mvview)"},
    {0xa34c4a8u, 8u, "the upscaler hook (mvview)"},
    {0x2afbfc0u, 0x100u, "the upscaler the motion vectors come from"},
    {0x62e8200u, 0xe00u, "the upscaler the motion vectors come from"},
    {0x62eae60u, 0x800u, "the upscaler the motion vectors come from"},
    {0xe7c5500u, 0x100u, "frame generation's shared data"},
    {0xe7c5600u, 0xa00u, "frame generation's shared data"},
    {0xe7c6000u, VA_EBOOT_END - 0xe7c6000u, "frame generation's shared data"},
};
static int up_overlaps(uint32_t a, uint32_t alen, uint32_t b, uint32_t blen) {
    return a < b + blen && b < a + alen;
}
/* a line's place as an address of our lists: the code padding moves as one piece, so a line of the running build in it
 * (or half in it) is this far from 01.002.001's. Only for the padding, [CL_LO, CL_HI); up_place: any place that moves as
 * one piece and ends at hi (the data padding too) */
static uint32_t up_place(uint32_t addr, uint32_t hi) {
    return addr - GP_BASE - (GB(hi) - hi);
}
static uint32_t up_pad_va(uint32_t addr) {
    return up_place(addr, CL_HI);
}

/* the game's code is the build these addresses are for: every fingerprint region but the PSSR check (which the PSSR
 * switch, a backport or the PS Patch System change). The host test has no game code: it sets up_test_gate instead. */
#ifdef UP_HOST_TEST
static int up_test_gate = 1;
static int up_game_is_ours(pid_t pid, uintptr_t base, char *why, size_t cap) {
    (void)pid, (void)base;
    if (!up_test_gate)
        snprintf(why, cap, "the game's code is not %s's (host test)", UP_APPVER);
    return up_test_gate;
}
#else
static int up_game_is_ours(pid_t pid, uintptr_t base, char *why, size_t cap) {
    static uint8_t buf[0x1000];
    for (size_t r = 0; r < sizeof(FP_REGIONS) / sizeof(FP_REGIONS[0]); r++) {
        if (FP_REGIONS[r].va == 0x8f67550u)
            continue;
        const uint32_t n = FP_REGIONS[r].len, at = GB(FP_REGIONS[r].va);
        if (n > sizeof(buf) || rd(pid, base + at, buf, n) != 0) {
            snprintf(why, cap, "the game's code at %#x cannot be read", at);
            return 0;
        }
        uint64_t h = 0xcbf29ce484222325ull;
        for (uint32_t i = 0; i < n; i++)
            h = (h ^ buf[i]) * 0x100000001b3ull;
        if (h != fp_region_fnv(r)) {
            snprintf(why, cap, "the game's code is not %s's (it differs at %#x)", UP_APPVER, at);
            return 0;
        }
    }
    return 1;
}
#endif

/* v0.6 TEST 3: entries known to crash the game with frame generation are unavailable by default. The Weather fix
 * (every variant seen: the PS Patch System's 440-byte one and VI-Patch's 506-byte one at 0x0936a400, #131's moved
 * copy) hooks the game at 0x0191bf25; once frame generation stopped refusing it (TEST 2's code area), the game crashed
 * while loading on two consoles - the owner's Pro 13.00 and a base slim 13.60 - with the fault at the Weather fix's own
 * first instruction (klog rip 0x936a400). /data/viceFx/ps5-fg-allow-weather-fix lets it run anyway (for testing it).
 * V0.10 TEST 2: VI-Patch's Weather fix 3.3 is built in (game patches "Story Mode Weather Fix", patches.inc - written
 * like the Field of view's code, in 64-byte pieces before the code area is placed around it), so the reason names
 * that row. */
#ifndef UP_ALLOW_WEATHER
#define UP_ALLOW_WEATHER "/data/viceFx/ps5-fg-allow-weather-fix"
#endif
#define UP_WEATHER_HOOK 0x151bf25u /* its hook site (a 7-byte cmp turned into a jmp) */
#define UP_CRASH_WHY "built in as Story Mode Weather Fix" /* the menu: "Cannot be used: ..." fits one line */
static int up_known_crash(const char *b, const struct xp_entry *e) {
    struct stat st;
    if (stat(UP_ALLOW_WEATHER, &st) == 0)
        return 0;
    static struct xp_line l;
    size_t pos = e->body;
    char lwhy[XP_WHY_MAX];
    while (xp_entry_line(e, b, &pos, &l, lwhy, sizeof(lwhy)) == XP_LINE_OK)
        if (up_overlaps(l.addr, l.len, GP_BASE + GB(UP_WEATHER_HOOK), 7u))
            return 1;
    return 0;
}

/* V0.9 TEST 7 (owner, 2026-12-04: "have the elf dictate res and stuff"): entries that set the frame rate, the output
 * size or the render share are unavailable - the mod sets these itself (Mode / Frame rate, the Upscaling page, its own
 * PSSR and TAA patches). An "AP8 - Native 60 - PSSR 35%" preset kept the game's PSSR and its own 60 fps limit running,
 * so the Upscaling page found no live upscaler and the 40 LOCK stood aside. The sites are the ones every frame-rate,
 * "1080p" and "PSSR scale" entry seen writes (XML addresses of 01.002.001); an entry with a line on any of them goes whole.
 * /data/viceFx/ps5-fg-allow-res-patches lets them run anyway (for testing). */
#ifndef UP_ALLOW_RES
#define UP_ALLOW_RES "/data/viceFx/ps5-fg-allow-res-patches"
#endif
#define UP_RES_WHY "the mod sets resolution and frame rate" /* "Cannot be used: ..." fits one line */
static const uint32_t UP_RES_SITES[] = {
    0x04373db4u, 0x04373dc9u, 0x04373dd7u,                         /* output size target */
    0x04373e51u, 0x04373e57u, 0x04373ecdu, 0x04373ef3u,             /* frame-rate limit */
    0x044d2bc8u, 0x044d2be1u, 0x045ec831u,                          /* frame-rate limit */
    0x0afab49cu, 0x0afab4a0u,                                       /* the game's frame step (GP_STEP_SITE) */
    0x048a3300u, 0x0891c8a8u, 0x08922321u,                          /* flip interval */
    0x066eadc0u,                                                    /* the TAA upscaler's render size ("1080p") */
    0x066e6bc5u,                                                    /* PSSR's render share ("PSSR scale 35 %") */
};
static int up_res_entry(const char *b, const struct xp_entry *e) {
    struct stat st;
    if (stat(UP_ALLOW_RES, &st) == 0)
        return 0;
    static struct xp_line l;
    size_t pos = e->body;
    char lwhy[XP_WHY_MAX];
    while (xp_entry_line(e, b, &pos, &l, lwhy, sizeof(lwhy)) == XP_LINE_OK)
        for (size_t i = 0; i < sizeof(UP_RES_SITES) / sizeof(UP_RES_SITES[0]); i++)
            if (up_overlaps(l.addr, l.len, GP_BASE + GB(UP_RES_SITES[i] - GP_BASE), 1u))
                return 1;
    return 0;
}

/* does a line (its bytes at eboot va, the running build's) write into the ranges [lo, hi) of ours (01.002.001's
 * addresses, inside one of game_build.h's ranges), or point at them from its code? Every 4-byte
 * window read as a rel32, no instruction decoding (seriess_build.h ss_words_hit_rng; seriess.inc's ss_words_taken asks
 * the same function): a false hit costs an entry, a missed one a corrupted value. */
static inline int up_words_hit(uint32_t va, const uint8_t *b, uint32_t len, const uint32_t (*rng)[2], int n) {
    for (int k = 0; k < n; k++) {
        const uint32_t lo = GB(rng[k][0]), now[1][2] = {{lo, lo + (rng[k][1] - rng[k][0])}};
        if (ss_words_hit_rng(va, b, len, now, 1))
            return 1;
    }
    return 0;
}
/* R10 (THIET-KE-VIPATCH-MENU.md 4.2): the memory frame generation keeps its live data in, in the page tail after the
 * image's bss. An entry whose code points at any of it (or writes into it) is not usable here. The Series S words keep
 * their own rule: that feature steps aside (seriess.inc ss_words_taken; the list's S flag). ps5fg.c checks these
 * numbers against the structs. */
#define UP_OUR_PUB 0xe7c5500u     /* inputs_report.inc VA_PUB: the upscaler inputs the module publishes ... */
#define UP_OUR_PUB_LEN 216u       /* ... sizeof(struct pub_view) */
#define UP_OUR_REG 0xe7c6000u     /* VA_REG_DATA: the launch hook's reg_shared, up to its allocation log's end */
#define UP_OUR_REG_LEN 0xb00u     /* (m2r/reg_shared.h REG_H2_END): VI-Patch's Gyro aim keeps its state at 0xe7c6b00 */
#define UP_OUR_ALLOC 0xe7c7000u   /* VA_ALLOC_DATA: the module loader's alloc_shared ... */
#define UP_OUR_ALLOC_LEN 0x258u   /* ... sizeof(struct alloc_shared) */
#define UP_OUR_PROBE 0xe7c7f10u   /* gfxprobe_build.h GPB_SLOT_PTR, GPB_SLOT_CNT: the settings probe's two words */
/* VI-Patch step 2's first stage: its struct stage_shared, behind Gyro aim's state in the launch hook's data page
 * (THIET-KE-VIPATCH-STEP2.md 2.2; native/m2r/stage_shared.h has the struct) */
#define UP_OUR_STAGE 0xe7c6c40u
#define UP_OUR_STAGE_LEN 248u
static const struct {
    uint32_t va, len;
    const char *what;
} UP_OURS[] = {
    {UP_OUR_PUB, UP_OUR_PUB_LEN, "the upscaler inputs"},
    {UP_OUR_REG, UP_OUR_REG_LEN, "the launch hook's data"},
    {UP_OUR_STAGE, UP_OUR_STAGE_LEN, "the first stage's data"},
    {UP_OUR_ALLOC, UP_OUR_ALLOC_LEN, "the module loader's data"},
    {SSK_KEYHIT, 4u, "the Series X key test's word"},
    {UP_OUR_PROBE, 16u, "the settings probe's words"},
    {VA_EBOOT_END - 8u, 8u, "the world-wait counter"},
};
#define UP_OURS_WHY "its code uses memory frame generation uses" /* + " (0x..., what)" */
static int up_ours_hit(const char *b, const struct xp_entry *e, char *why, size_t cap) {
    static struct xp_line l;
    size_t pos = e->body;
    char lwhy[XP_WHY_MAX];
    while (xp_entry_line(e, b, &pos, &l, lwhy, sizeof(lwhy)) == XP_LINE_OK) {
        if (l.addr < GP_BASE)
            continue;
        for (size_t r = 0; r < sizeof(UP_OURS) / sizeof(UP_OURS[0]); r++) {
            const uint32_t rng[1][2] = {{UP_OURS[r].va, UP_OURS[r].va + UP_OURS[r].len}};
            if (up_words_hit(l.addr - GP_BASE, l.bytes, l.len, rng, 1)) {
                snprintf(why, cap, UP_OURS_WHY " (%#x, %s)", GB(UP_OURS[r].va), UP_OURS[r].what);
                return 1;
            }
        }
    }
    return 0;
}
/* the list's S flag: its code uses the Series S words (v2 or v3), so seriess.inc skips that feature while it is on */
static int up_ss_hit(const char *b, const struct xp_entry *e) {
    static struct xp_line l;
    size_t pos = e->body;
    char lwhy[XP_WHY_MAX];
    while (xp_entry_line(e, b, &pos, &l, lwhy, sizeof(lwhy)) == XP_LINE_OK)
        if (l.addr >= GP_BASE && (up_words_hit(l.addr - GP_BASE, l.bytes, l.len, SS_RNG_V2, 2) ||
                                  up_words_hit(l.addr - GP_BASE, l.bytes, l.len, SS_RNG_V3, 3)))
            return 1;
    return 0;
}

/* defer: a file that would have entries moved from another build (vp_translate.h) is not taken yet, 1 = come back. The
 * files made for the running build go first: where both have an entry, theirs is the one listed */
static int up_load_file(const char *path, const char *shown, int defer) {
    if (up_nfiles >= UP_MAX_FILES) {
        out("your patches: more than %d files, %s not read\n", UP_MAX_FILES, shown);
        return 0;
    }
    const int fd = open(path, O_RDONLY);
    if (fd < 0)
        return 0;
    const off_t size = lseek(fd, 0, SEEK_END);
    if (size <= 0 || (uint64_t)size > UP_MAX_BYTES || lseek(fd, 0, SEEK_SET) != 0) {
        out("your patches: %s is %s - not read\n", shown, size <= 0 ? "empty" : "over 1 MiB");
        close(fd);
        return 0;
    }
    char *b = (char *)malloc((size_t)size + 1);
    size_t got = 0;
    while (b && got < (size_t)size) {
        const ssize_t r = read(fd, b + got, (size_t)size - got);
        if (r <= 0)
            break;
        got += (size_t)r;
    }
    close(fd);
    if (!b || got != (size_t)size) {
        out("your patches: could not read %s\n", shown);
        free(b);
        return 0;
    }
    b[got] = 0;
    int t = xp_title_ok(b, got, gb_title()), moved = 0;
    /* VI-Patch's file for 01.002.001 on another build: its entries moved here (vp_translate.h). In a file for the
     * game's other title id only those count. A file that has entries for this build already is left as it is */
    const int psp = strcmp(shown, UP_PSP_SHOWN) == 0;
    int other = 0;
    for (int i = 0; i < GB_NTITLES && t == 0 && !other; i++)
        other = xp_title_ok(b, got, GB_TITLES[i]) == 1;
    if ((t != 0 || other) && !strstr(b, UP_APPVER)) {
        size_t n = 0;
        char *m = vt_file(b, got, UP_APPVER, t == 0, &n, &moved);
        if (m) {
            free(b);
            if (defer) {
                free(m);
                return 1;
            }
            b = m, got = n, t = 1;
            out("your patches: %s: %d entr%s made for " VT_FROM " moved to %s\n", shown, moved,
                moved == 1 ? "y" : "ies", UP_APPVER);
        }
    }
    if (t == 0) {
        out("your patches: %s is for other games (no %s in its TitleID list) - skipped\n", shown, gb_title());
        free(b);
        return 0;
    }
    const int f = up_nfiles++;
    snprintf(up_files[f].name, sizeof(up_files[f].name), "%s", shown);
    up_files[f].buf = b, up_files[f].len = got;
    size_t pos = 0;
    int listed = 0, dup = 0;
    struct up_ent *u;
    while (up_n < UP_MAX && (u = &up_ents[up_n], xp_next_entry(b, got, &pos, &u->e))) {
        int seen = 0;
        for (int k = 0; k < up_n && !seen; k++)
            seen = up_ents[k].e.id == u->e.id && strcmp(up_ents[k].e.appver, u->e.appver) == 0;
        if (seen) { /* the same entry in two files (the PS Patch System's and ours): once */
            dup++;
            continue;
        }
        if (moved && psp && strcmp(u->e.appver, UP_APPVER) == 0)
            u->e.psp_ver_ok = 0; /* in the file it is for the other build: the PS Patch System does not write it */
        u->file = f;
        u->slot[0] = 0, u->vpf = 0, u->bi = -1, u->vp_new = 0, u->vp_was = 0; /* up_vp_detect fills them */
        const struct xp_entry *e = &u->e;
        char why[sizeof(u->why)] = ""; /* built here, then copied: its parts are in *u too */
        u->state = UP_NA;
        if (e->bad || e->unsupported)
            snprintf(why, sizeof(why), "%s%s", e->unsupported ? "not supported here: " : "", e->why);
        else if (!e->nlines)
            snprintf(why, sizeof(why), "it has no lines");
        else if (e->appver[0] && strcmp(e->appver, UP_APPVER) != 0)
            snprintf(why, sizeof(why), "made for version %s (this is %s)", e->appver, UP_APPVER);
        else if (e->appelf[0] && strcasecmp(e->appelf, "eboot.bin") != 0)
            snprintf(why, sizeof(why), "it patches %s, not eboot.bin", e->appelf);
        else if (up_known_crash(b, e))
            snprintf(why, sizeof(why), "%s", UP_CRASH_WHY);
        else if (up_res_entry(b, e))
            snprintf(why, sizeof(why), "%s", UP_RES_WHY);
        else if (up_ours_hit(b, e, why, sizeof(why)))
            ; /* R10: why says which of our memory */
        else {
            char flag[512];
            struct stat st;
            snprintf(flag, sizeof(flag), "%s%08x", UP_FLAG_PREFIX, e->id);
            u->state = stat(flag, &st) == 0 ? UP_WANT : UP_OFF;
            up_want += u->state == UP_WANT;
        }
        memcpy(u->why, why, sizeof(why));
        up_n++;
        listed++;
    }
    out("your patches: %s: %d entr%s%s%s\n", shown, listed, listed == 1 ? "y" : "ies",
        dup ? " (some also in another file, listed once)" : "", up_n >= UP_MAX ? " (the list is full)" : "");
    return 0;
}

/* ---- VI-Patch's page (vipatch_rows.h; THIET-KE-VIPATCH-MENU.md 1.4, 4.3, 4.4) ---- */
static int up_vp_file = -1;  /* VI-Patch's file (up_files index), -1 none */
static int up_vp_entries;    /* its entries */
static int up_vp_known;      /* of them, the ones with a slot */
static int up_vp_untested;   /* /data/viceFx/ps5-fg-vp-untested: the untested entries apply */
#define UP_VP_HELD_MAX 48
static char up_vp_held[UP_VP_HELD_MAX][VP_SLOT_MAX]; /* the slots the trial rule took away at this launch */
static int up_vp_nheld;
static uint8_t up_pad_snap[CL_HI - CL_LO]; /* up_snapshot_padding */
static int up_pad_snap_ok;
#define UP_HELD_WHY "held: the game did not reach its world with it at the last launch"
#define UP_UNTESTED_WHY "not tested with frame generation yet (VI-Patch page: Untested entries SHOW)"

static int up_vp_slot_ok(const char *s) {
    size_t n = 0;
    for (; s[n]; n++)
        if (!((s[n] >= 'a' && s[n] <= 'z') || (s[n] >= '0' && s[n] <= '9') || s[n] == '-'))
            return 0;
    return n > 0 && n < VP_SLOT_MAX;
}
/* a switch off as the menu does it: a folder (its sw_set makes one) or a file */
static void up_vp_unswitch(const char *path) {
    (void)rmdir(path);
    (void)unlink(path);
}
/* a small text file of "slot" or "slot<TAB>id" lines: slots[] and ids[] (0 when there is no id); how many */
static int up_vp_read_slots(const char *path, char (*slots)[VP_SLOT_MAX], uint32_t *ids, int cap) {
    char buf[4096];
    const int fd = open(path, O_RDONLY);
    if (fd < 0)
        return 0;
    ssize_t got = 0;
    for (ssize_t r; got < (ssize_t)sizeof(buf) - 1 && (r = read(fd, buf + got, sizeof(buf) - 1 - (size_t)got)) > 0;)
        got += r;
    close(fd);
    buf[got > 0 ? got : 0] = 0;
    int n = 0;
    for (char *s = buf, *nl; *s && n < cap; s = nl) {
        nl = strchr(s, '\n');
        nl = nl ? (*nl = 0, nl + 1) : s + strlen(s);
        char *cr = strchr(s, '\r');
        if (cr)
            *cr = 0;
        char *tab = strchr(s, '\t');
        uint32_t id = 0;
        if (tab) {
            *tab = 0;
            id = (uint32_t)strtoul(tab + 1, NULL, 16);
        }
        if (!up_vp_slot_ok(s))
            continue;
        memcpy(slots[n], s, strlen(s) + 1); /* up_vp_slot_ok: shorter than VP_SLOT_MAX */
        if (ids)
            ids[n] = id;
        n++;
    }
    return n;
}
/* 1 = every line of the entry lies inside a line of the built-in patch gi with the same bytes (GP_NOW's new bytes;
 * no game memory needed): the entry is that built-in patch, or part of it */
static int up_vp_proven(const struct up_ent *u, int gi) {
    static struct xp_line l;
    size_t pos = u->e.body;
    char lwhy[XP_WHY_MAX];
    int r, n = 0;
    while ((r = xp_entry_line(&u->e, up_files[u->file].buf, &pos, &l, lwhy, sizeof(lwhy))) != XP_LINE_NONE) {
        if (r != XP_LINE_OK)
            return 0;
        int in = 0;
        for (uint32_t j = 0; j < GP_NOW[gi].nlines && !in; j++) {
            const struct gp_line *g = &GP_NOW[gi].lines[j];
            in = l.addr >= g->addr && (uint64_t)l.addr + l.len <= (uint64_t)g->addr + g->len &&
                 memcmp(l.bytes, g->patch + (l.addr - g->addr), l.len) == 0;
        }
        if (!in)
            return 0;
        n++;
    }
    return n > 0;
}
static const char *up_vp_or(const char *s, const char *none) {
    return s && s[0] ? s : none;
}

/* after every file is read: which one is VI-Patch's, its entries' slots and flags, the picks, the trial rule */
static int up_vp_here(const struct up_ent *u) { /* an entry of the running build (or of any) */
    return !u->e.appver[0] || strcmp(u->e.appver, UP_APPVER) == 0;
}
static void up_vp_detect(void) {
    struct stat st;
    up_vp_file = -1, up_vp_entries = up_vp_known = up_vp_nheld = 0;
    up_vp_untested = stat(UP_VP_UNTESTED, &st) == 0;
    /* a console can hold a VI-Patch file for each game version (or one with both): the first that has the running
     * build's entries is it; with none, the first of another build - its page then says what it is made for */
    int here = 1;
    for (int f = 0; f < up_nfiles || (here && up_vp_file < 0); f++) { /* the PS Patch System's first, then ours by name */
        if (f >= up_nfiles) {
            here = 0, f = -1;
            continue;
        }
        int hits = 0;
        for (int k = 0; k < up_n; k++)
            hits += up_ents[k].file == f && vp_detect_hit(up_ents[k].e.name) && (!here || up_vp_here(&up_ents[k]));
        if (hits < VP_DETECT_MIN)
            continue;
        if (up_vp_file < 0)
            up_vp_file = f;
        else
            out("VI-Patch: %s looks like VI-Patch's file too (%d of its entries): it stays on the Your XML patches "
                "page - the VI-Patch page shows %s\n", up_files[f].name, hits, up_files[up_vp_file].name);
    }
    /* the trial rule (4.4): the slots tried at the last launch whose game never reached its world lose their pick */
    up_vp_nheld = up_vp_read_slots(UP_VP_TRYING, up_vp_held, NULL, UP_VP_HELD_MAX);
    if (stat(UP_VP_TRYING, &st) == 0) {
        for (int i = 0; i < up_vp_nheld; i++) {
            char p[512];
            snprintf(p, sizeof(p), "%s%s", UP_VP_PREFIX, up_vp_held[i]);
            up_vp_unswitch(p);
            out("VI-Patch: \"%s\" HELD - the game did not reach its world with it at the last launch, so it is switched "
                "off (pick it again to retry)\n", up_vp_held[i]);
        }
        up_vp_unswitch(UP_VP_TRYING);
    }
    if (up_vp_file < 0) {
        up_want = 0;
        for (int k = 0; k < up_n; k++)
            up_want += up_ents[k].state == UP_WANT;
        return;
    }
    static char rec_slot[UP_MAX][VP_SLOT_MAX];
    static uint32_t rec_id[UP_MAX];
    const int nrec = up_vp_read_slots(UP_VP_IDS, rec_slot, rec_id, UP_MAX);
    int picked = 0;
    for (int k = 0; k < up_n; k++) {
        struct up_ent *u = &up_ents[k];
        if (u->file != up_vp_file || (here && !up_vp_here(u)))
            continue;
        up_vp_entries++;
        struct vp_hit h;
        if (!vp_lookup(u->e.name, &h))
            continue; /* not in the table: the generic rule (Your XML patches, /data/viceFx/ps5-fg-xml-<id>) */
        int taken = 0;
        for (int j = 0; j < k && !taken; j++)
            taken = up_ents[j].file == up_vp_file && strcmp(up_ents[j].slot, h.slot) == 0;
        if (taken) {
            out("VI-Patch: a second \"%s\" in %s: it is listed as a new entry\n", u->e.name, up_files[u->file].name);
            continue;
        }
        int bi = -1;
        if (h.builtin) {
            for (int i = 0; i < GP_COUNT && bi < 0; i++)
                if (strcmp(GP_NOW[i].id, h.builtin) == 0)
                    bi = i;
            if (bi < 0 || !up_vp_proven(u, bi)) {
                out("VI-Patch: \"%s\" is not byte for byte the built-in \"%s\" any more: it is listed as a new entry\n",
                    u->e.name, bi < 0 ? h.builtin : GP_NOW[bi].name);
                continue;
            }
        }
        snprintf(u->slot, sizeof(u->slot), "%s", h.slot);
        u->bi = bi;
        up_vp_known++;
        u->vpf = (bi >= 0 ? UP_VP_B : 0u) | (h.flags & VP_F_U ? UP_VP_U : 0u) | (h.flags & VP_F_X ? UP_VP_X : 0u);
        if (up_ss_hit(up_files[u->file].buf, &u->e))
            u->vpf |= UP_VP_S;
        if (u->state == UP_NA && bi < 0)
            u->vpf |= UP_VP_X; /* a rule refuses it (the detail says which) */
        char p[512], xflag[512];
        snprintf(p, sizeof(p), "%s%s", UP_VP_PREFIX, u->slot);
        snprintf(xflag, sizeof(xflag), "%s%08x", UP_FLAG_PREFIX, u->e.id);
        int held = 0;
        for (int i = 0; i < up_vp_nheld && !held; i++)
            held = strcmp(up_vp_held[i], u->slot) == 0;
        if (held) {
            u->vpf |= UP_VP_H;
            up_vp_unswitch(xflag); /* its old Your XML patches switch too */
            if (u->state == UP_WANT || u->state == UP_OFF) {
                u->state = UP_OFF;
                snprintf(u->why, sizeof(u->why), "%s", UP_HELD_WHY);
            }
            continue;
        }
        if (u->state != UP_OFF && u->state != UP_WANT)
            continue; /* not usable here: the reason stays */
        const int by_xml = u->state == UP_WANT; /* an old /data/viceFx/ps5-fg-xml-<id> counts as a pick */
        const int want = stat(p, &st) == 0 || by_xml;
        if (!want) {
            u->state = bi >= 0 ? UP_NA : UP_OFF; /* a built-in one is switched where the built-in is */
            continue;
        }
        if ((u->vpf & UP_VP_U) && !up_vp_untested) {
            u->state = UP_SKIPPED;
            snprintf(u->why, sizeof(u->why), "%s", UP_UNTESTED_WHY);
            out("VI-Patch \"%s\" (%s): picked, SKIPPED - %s\n", u->e.name, u->slot, UP_UNTESTED_WHY);
            continue;
        }
        uint32_t was = 0;
        for (int i = 0; i < nrec && !was; i++)
            if (strcmp(rec_slot[i], u->slot) == 0)
                was = rec_id[i];
        u->vp_was = was;
        u->vp_new = was != u->e.id;
        if (was && was != u->e.id)
            u->vpf |= UP_VP_N;
        u->state = UP_WANT;
        picked++;
        out("VI-Patch \"%s\" (%s, by %s, version %s): picked%s%s\n", u->e.name, u->slot, up_vp_or(u->e.author, "?"),
            up_vp_or(u->e.patchver, "?"), by_xml && stat(p, &st) != 0 ? " (by its old Your XML patches switch)" : "",
            was && was != u->e.id ? " - updated since it was last applied: on trial at this launch"
                                  : !was ? " - new: on trial at this launch" : "");
    }
    up_want = 0;
    for (int k = 0; k < up_n; k++)
        up_want += up_ents[k].state == UP_WANT;
    out("VI-Patch: %s is VI-Patch's file (github.com/ZiZc3/VI-Patch, by ZiZc3 and its contributors): %d entr%s, %d "
        "known, %d picked%s%s\n", up_files[up_vp_file].name, up_vp_entries, up_vp_entries == 1 ? "y" : "ies",
        up_vp_known, picked, up_vp_untested ? ", untested entries allowed" : "",
        up_vp_nheld ? ", some held (above)" : "");
}

/* the game reached its world (ps5fg.c, wait_for_world returned 1): the picks on trial passed. The trial file goes, and
 * the ids the picks reached the world with are kept (the next launch's N flag and trial rule). */
__attribute__((unused)) /* ps5fg.c; a host test that only loads does not call it */
static void up_vp_world_reached(void) {
    up_vp_unswitch(UP_VP_TRYING);
    if (up_vp_file < 0)
        return;
    char tmp[320];
    snprintf(tmp, sizeof(tmp), "%s.tmp", UP_VP_IDS);
    const int fd = open(tmp, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (fd < 0)
        return;
    for (int k = 0; k < up_n; k++) {
        const struct up_ent *u = &up_ents[k];
        if (u->file != up_vp_file || !u->slot[0] || (u->state != UP_APPLIED && u->state != UP_ALREADY))
            continue;
        char line[64];
        const int n = snprintf(line, sizeof(line), "%s\t%08x\n", u->slot, u->e.id);
        if (n > 0 && n < (int)sizeof(line))
            (void)!write(fd, line, (size_t)n);
    }
    close(fd);
    (void)rename(tmp, UP_VP_IDS);
}

static int up_cmp(const void *a, const void *b) {
    return strcmp((const char *)a, (const char *)b);
}
/* the files, read once a launch: the PS Patch System's, then ours in name order */
static void up_load(void) {
    for (int f = 0; f < up_nfiles; f++)
        free(up_files[f].buf);
    up_nfiles = up_n = up_want = 0;
    up_pad_snap_ok = 0; /* a new game process: its padding is read again (patches.inc) */
    up_load_file(UP_PSP_XML, UP_PSP_SHOWN, 0);
    up_psp_settings_load();
    if (up_nfiles) { /* the PS Patch System's file was read: which of its entries it writes itself at this launch */
        char names[320] = "";
        int on = 0;
        for (int k = 0; k < up_n; k++)
            if (up_is_psp_file(up_ents[k].file) && up_psp_writes(&up_ents[k].e)) {
                on++;
                const size_t l = strlen(names);
                if (l + 8 < sizeof(names))
                    snprintf(names + l, sizeof(names) - l, "%s\"%s\"", l ? ", " : "", up_ents[k].e.name);
            }
        if (up_psp_set == -1)
            out("your patches: the PS Patch System has no settings file (%s), so it writes none of its file's "
                "entries\n", UP_PSP_SETTINGS);
        else
            out("your patches: the PS Patch System writes %d of its file's entries itself at launch%s%s%s\n", on,
                up_psp_set == -2 ? " (its settings file could not be read: all of them count)" : "", on ? ": " : "",
                names);
    }
    static char names[UP_MAX_FILES][64];
    int nn = 0;
    DIR *d = opendir(UP_DIR);
    if (d) {
        struct dirent *de;
        while ((de = readdir(d)) != NULL && nn < UP_MAX_FILES) {
            const size_t l = strlen(de->d_name);
            if (l > 4 && l < sizeof(names[0]) && strcasecmp(de->d_name + l - 4, ".xml") == 0)
                memcpy(names[nn++], de->d_name, l + 1);
        }
        closedir(d);
    }
    qsort(names, (size_t)nn, sizeof(names[0]), up_cmp);
    int later[UP_MAX_FILES], nl = 0;
    for (int i = 0; i < nn + nl; i++) { /* in name order, then the ones put off */
        const char *name = names[i < nn ? i : later[i - nn]];
        char p[640], shown[96];
        snprintf(p, sizeof(p), "%s/%s", UP_DIR, name);
        snprintf(shown, sizeof(shown), "ps5-fg-patches/%s", name);
        if (up_load_file(p, shown, i < nn) && i < nn)
            later[nl++] = i;
    }
    up_vp_detect();
    if (!up_nfiles)
        out("your patches: none found (put .xml files in %s/)\n", UP_DIR);
    else
        out("your patches: %d entr%s in %d file(s), %d switched on\n", up_n, up_n == 1 ? "y" : "ies", up_nfiles,
            up_want);
}

static void up_hex(char *s, size_t cap, const uint8_t *b, uint32_t n) {
    s[0] = 0;
    for (uint32_t i = 0; i < n && i < 8 && 2 * i + 3 <= cap; i++)
        snprintf(s + 2 * i, cap - 2 * i, "%02x", b[i]);
    if (n > 8 && strlen(s) + 4 <= cap)
        strcat(s, "..");
}

/* a line into the game: in pieces of at most 64 bytes (wr() reads each piece back into a 64-byte buffer and refuses
 * anything longer - v0.5 sent whole lines, so every line over 64 bytes failed), then the whole range read back */
#define UP_PIECE 64u
static int up_write(pid_t pid, uintptr_t at, const uint8_t *src, uint32_t n) {
    static uint8_t back[XP_LINE_MAX];
    for (uint32_t off = 0; off < n; off += UP_PIECE)
        if (wr(pid, at + off, src + off, n - off < UP_PIECE ? n - off : UP_PIECE) != 0)
            return -1;
    return n <= sizeof(back) && rd(pid, at, back, n) == 0 && memcmp(back, src, n) == 0 ? 0 : -1;
}

/* what one entry overwrote, so that a failed write puts all of it back (v0.5 left a half-applied entry in place: the
 * jump into a code cave written, the cave's code not - and the game crashed) */
#define UP_UNDO_BYTES (64u * 1024u)
#define UP_UNDO_LINES 256u
static uint8_t up_undo_bytes[UP_UNDO_BYTES];
static struct {
    uint32_t va, len, off;
} up_undo[UP_UNDO_LINES];

/* the switched-on entries, with the game stopped, after the built-in patches (gp_want: the ones applied or kept at
 * this launch, whose sites a player's line may not change) */
/* does a switched-on entry write anywhere in [addr, addr + len) (XML addresses)? Read-only, before anything is applied
 * (patches.inc: a frame-rate entry of the player's own keeps "40 LOCK" from going on by itself) */
static int up_wants_site(uint32_t addr, uint32_t len) {
    static struct xp_line l;
    for (int k = 0; k < up_n; k++) {
        const struct up_ent *u = &up_ents[k];
        if (u->state != UP_WANT)
            continue;
        size_t pos = u->e.body;
        char lwhy[XP_WHY_MAX];
        while (xp_entry_line(&u->e, up_files[u->file].buf, &pos, &l, lwhy, sizeof(lwhy)) == XP_LINE_OK)
            if (up_overlaps(l.addr, l.len, addr, len))
                return 1;
    }
    return 0;
}

/* the lines in [lo, hi) (VA in one of our places, 01.002.001's) of the entries written at this launch (applied, or already in place): frame generation's
 * code keeps clear of them, zeros in their data included (cave.inc, v0.6). Lines elsewhere in the eboot are left out,
 * so a long entry cannot fill cave.inc's table. Returns how many were filled. */
static int up_written_ranges(uint32_t *va, uint32_t *len, int cap, uint32_t lo, uint32_t hi) {
    static struct xp_line l;
    int m = 0;
    for (int k = 0; k < up_n && m < cap; k++) {
        const struct up_ent *u = &up_ents[k];
        if (u->state != UP_APPLIED && u->state != UP_ALREADY)
            continue;
        size_t pos = u->e.body;
        char lwhy[XP_WHY_MAX];
        while (m < cap && xp_entry_line(&u->e, up_files[u->file].buf, &pos, &l, lwhy, sizeof(lwhy)) == XP_LINE_OK)
            if (l.addr >= GP_BASE && up_place(l.addr, hi) < hi && up_place(l.addr, hi) + l.len > lo) {
                va[m] = up_place(l.addr, hi);
                len[m] = l.len;
                m++;
            }
    }
    return m;
}

/* the lines in [lo, hi) (as above) of every entry for this build in the PS Patch System's own file, switched on in this
 * payload or not. The PS Patch System writes the entries switched on in ITS settings itself, after m2inj's launch hook
 * has placed our code (base PS5 at 11.40: its "PSSR off" was not written yet at the game check), so they are not in
 * the padding yet when cave.inc looks and up_written_ranges does not know them. The VI-Patch file has had the Weather
 * fix at 0x8f6a400..0x8f6a5b8 (on the launch hook's usual place); its newer one puts the Weather fix, First person, No
 * clothing and a character swap in 0x8f692e0..0x8f69fe7, up against it. Written over our code, the game crashes.
 * cave.inc keeps clear of these when there is room. Returns how many were filled.
 * only_on (issue #2, base PS5 13.42: 17 such lines left no room, our code went under them and the game crashed at its
 * display registration): only the entries the PS Patch System writes itself at this launch (up_psp_writes) that this
 * payload has not already written - cave.inc must keep clear of these, or refuse. */
__attribute__((unused)) /* the host tests include this file without cave.inc */
static int up_psp_padding_ranges(uint32_t *va, uint32_t *len, int cap, uint32_t lo, uint32_t hi, int only_on) {
    static struct xp_line l;
    int m = 0;
    for (int k = 0; k < up_n && m < cap; k++) {
        const struct up_ent *u = &up_ents[k];
        if (!up_is_psp_file(u->file) || u->e.bad || !u->e.psp_ver_ok ||
            (u->e.appelf[0] && strcasecmp(u->e.appelf, "eboot.bin") != 0))
            continue; /* not written to this build's eboot by the PS Patch System either */
        if (only_on && (!up_psp_writes(&u->e) || u->state == UP_APPLIED || u->state == UP_ALREADY))
            continue;
        size_t pos = u->e.body;
        char lwhy[XP_WHY_MAX];
        int r;
        while (m < cap && (r = xp_entry_line(&u->e, up_files[u->file].buf, &pos, &l, lwhy, sizeof(lwhy))) != XP_LINE_NONE)
            if (r == XP_LINE_OK && l.addr >= GP_BASE && up_place(l.addr, hi) < hi && up_place(l.addr, hi) + l.len > lo) {
                va[m] = up_place(l.addr, hi);
                len[m] = l.len;
                m++;
            }
    }
    return m;
}
/* the names of the entries up_psp_padding_ranges(.., only_on 1) takes its lines from, quoted, ", " between (cave.inc
 * names them when they leave no room) */
__attribute__((unused)) static void up_psp_on_names(char *outs, size_t cap, uint32_t lo, uint32_t hi) {
    static struct xp_line l;
    outs[0] = 0;
    for (int k = 0; k < up_n; k++) {
        const struct up_ent *u = &up_ents[k];
        if (!up_is_psp_file(u->file) || u->e.bad || !u->e.psp_ver_ok || !up_psp_writes(&u->e) ||
            u->state == UP_APPLIED || u->state == UP_ALREADY)
            continue;
        size_t pos = u->e.body;
        char lwhy[XP_WHY_MAX];
        int r, in = 0;
        while (!in && (r = xp_entry_line(&u->e, up_files[u->file].buf, &pos, &l, lwhy, sizeof(lwhy))) != XP_LINE_NONE)
            in = r == XP_LINE_OK && l.addr >= GP_BASE && up_place(l.addr, hi) < hi && up_place(l.addr, hi) + l.len > lo;
        const size_t n = strlen(outs);
        if (in && n + 8 < cap)
            snprintf(outs + n, cap - n, "%s\"%s\"", n ? ", " : "", u->e.name);
    }
}

/* frame generation's pieces' sizes in this launch's mode, in vp_room.h's order (VP_P_*): cave.inc, which places them.
 * Code memory's mode at this launch (vp_room.h VP_CM_*) and its reason for the list: cave.inc too. */
static void one_cave_sizes(uint32_t *len);
static int one_codemem_mode(void);
static const char *one_codemem_why(void);
/* an entry the room gate skips in mode TRIAL that the room of mode PROVEN would take (THIET-KE-VIPATCH-STEP2.md 4.1) */
#define UP_TRIAL_ROOM_WHY "no room beside frame generation's code (code memory is on trial on this console: one launch)"

/* the padding as the game had it before this launch wrote anything into it (patches.inc, before the built-in
 * patches): the list's #taken starts from it (a baked-in mod, say). up_pad_snap and up_pad_snap_ok: above up_load. */
__attribute__((unused)) static void up_snapshot_padding(pid_t pid, uintptr_t base) {
    up_pad_snap_ok = rd(pid, base + GB(CL_LO), up_pad_snap, sizeof(up_pad_snap)) == 0;
}

/* the ranges frame generation's code must keep clear of besides what is in the padding now (cave.inc's extra[]):
 * the known VI-Patch pieces present in area (taken whole), the lines of the entries written so far, the lines the PS
 * Patch System writes itself at this launch, the cave test switch's range. How many were filled. */
static int up_room_extra(const uint8_t *area, uint8_t pad, struct cl_range *x, int cap) {
    int n = cl_known_present(area, pad, x, cap < (int)CL_NKNOWN ? cap : (int)CL_NKNOWN, NULL);
    static uint32_t va[CL_MAX_EXTRA], len[CL_MAX_EXTRA];
    const int lim = cap - n < CL_MAX_EXTRA ? cap - n : CL_MAX_EXTRA;
    int m = up_written_ranges(va, len, lim, CL_LO, CL_HI);
    for (int i = 0; i < m && n < cap; i++)
        x[n].va = va[i], x[n].len = len[i], n++;
    m = up_psp_padding_ranges(va, len, cap - n < CL_MAX_EXTRA ? cap - n : CL_MAX_EXTRA, CL_LO, CL_HI, 1);
    for (int i = 0; i < m && n < cap; i++)
        x[n].va = va[i], x[n].len = len[i], n++;
    struct stat st;
    if (n < cap && stat(UP_CAVEMOVE, &st) == 0)
        x[n].va = 0x8f6a000u, x[n].len = 0x40u, n++;
    return n;
}
/* the room gate (THIET-KE-VIPATCH-MENU.md section 3, step 1): with this entry's lines in the padding as well, do our
 * needed pieces still have a place (cave.inc's rule, vp_room.h)? Which ones: this launch's mode's
 * (THIET-KE-VIPATCH-STEP2.md 4.1) - OFF the launch hook, the module loader and the world-wait counters; TRIAL those
 * three and the first stage; PROVEN the counters and the first stage. 1 = yes; 0 = no (why says which piece, or in
 * mode TRIAL, when the room of mode PROVEN would take it, that it waits for one good launch), so the entry is skipped
 * and frame generation still starts. */
static int up_room_ok(pid_t pid, uintptr_t base, const struct up_ent *u, char *why, size_t cap) {
    static uint8_t area[CL_HI - CL_LO];
    if (rd(pid, base + GB(CL_LO), area, sizeof(area)) != 0) {
        snprintf(why, cap, "the game's code padding cannot be read (frame generation's code needs room there)");
        return 0;
    }
    static struct cl_range x[CL_MAX_EXTRA];
    const uint8_t pad = cl_pad_byte(area);
    int n = up_room_extra(area, pad, x, CL_MAX_EXTRA);
    static struct xp_line l;
    size_t pos = u->e.body;
    char lwhy[XP_WHY_MAX];
    while (xp_entry_line(&u->e, up_files[u->file].buf, &pos, &l, lwhy, sizeof(lwhy)) == XP_LINE_OK)
        if (l.addr >= GP_BASE && up_pad_va(l.addr) < CL_HI && up_pad_va(l.addr) + l.len > CL_LO) {
            if (n >= CL_MAX_EXTRA) {
                snprintf(why, cap, "too many lines in the game's code padding to check the room for frame "
                                   "generation's code");
                return 0;
            }
            x[n].va = up_pad_va(l.addr), x[n].len = l.len, n++;
        }
    uint32_t sz[VP_NPIECES];
    one_cave_sizes(sz);
    const int bad = vp_room_place(area, x, n, sz, NULL);
    if (bad >= 0) {
        uint32_t proven[VP_NPIECES];
        memcpy(proven, sz, sizeof(proven));
        vp_mode_sizes(VP_CM_PROVEN, proven);
        if (one_codemem_mode() == VP_CM_TRIAL && vp_room_place(area, x, n, proven, NULL) < 0)
            snprintf(why, cap, "%s", UP_TRIAL_ROOM_WHY);
        else
            snprintf(why, cap, "no room beside frame generation's code (%s %u bytes)", VP_PIECE_NAME[bad], sz[bad]);
        return 0;
    }
    return 1;
}
/* a VI-Patch pick on trial (4.4): its slot goes into the trial file before anything of it is written */
static void up_vp_trying_add(const char *slot) {
    const int fd = open(UP_VP_TRYING, O_WRONLY | O_CREAT | O_APPEND, 0644);
    if (fd < 0)
        return;
    char line[VP_SLOT_MAX + 2];
    const int n = snprintf(line, sizeof(line), "%s\n", slot);
    if (n > 0 && n < (int)sizeof(line))
        (void)!write(fd, line, (size_t)n);
    (void)fsync(fd);
    close(fd);
}

static void up_apply(pid_t pid, uintptr_t base, const int *gp_want) {
    if (!up_want)
        return;
    char gate[96];
    const int ours = up_game_is_ours(pid, base, gate, sizeof(gate));
    static struct xp_line l;
    static uint8_t cur[XP_LINE_MAX];
    static struct {
        uint32_t va, len;
        int ent;
    } done[UP_MAX_RANGES];
    int ndone = 0, applied = 0;
    for (int k = 0; k < up_n; k++) {
        struct up_ent *u = &up_ents[k];
        if (u->state != UP_WANT)
            continue;
        const char *b = up_files[u->file].buf;
        if (!ours) {
            u->state = UP_SKIPPED;
            snprintf(u->why, sizeof(u->why), "%s", gate);
            out("your patch \"%s\": SKIPPED - %s\n", u->e.name, gate);
            continue;
        }
        /* pass 1: every line checked, nothing written */
        size_t pos = u->e.body;
        int line = 0, noop = 0, pad_change = 0;
        uint32_t undo_need = 0; /* bytes the lines that change something will overwrite */
        char lwhy[XP_WHY_MAX] = "";
        u->why[0] = 0;
        for (int r; !u->why[0] && (r = xp_entry_line(&u->e, b, &pos, &l, lwhy, sizeof(lwhy))) != XP_LINE_NONE;
             line++) {
            if (r != XP_LINE_OK) {
                snprintf(u->why, sizeof(u->why), "line %d: %s", line + 1, lwhy);
                break;
            }
            const uint32_t end = GB(VA_EBOOT_END);
            if (l.addr < GP_BASE || l.addr - GP_BASE >= end || l.len > end - (l.addr - GP_BASE)) {
                snprintf(u->why, sizeof(u->why), "line %d: %#x is outside the game's eboot", line + 1, l.addr);
                break;
            }
            const uint32_t va = l.addr - GP_BASE;
            if (rd(pid, base + va, cur, l.len) != 0) {
                snprintf(u->why, sizeof(u->why), "line %d: %#x cannot be read", line + 1, l.addr);
                break;
            }
            const int same = memcmp(cur, l.bytes, l.len) == 0;
            noop += same;
            if (same)
                continue; /* the bytes already there: changes nothing, whoever owns them */
            pad_change |= up_pad_va(l.addr) < CL_HI && up_pad_va(l.addr) + l.len > CL_LO;
            undo_need += l.len;
            if (undo_need > UP_UNDO_BYTES || line - noop >= (int)UP_UNDO_LINES) {
                snprintf(u->why, sizeof(u->why), "too large to apply safely (over %u bytes or %u lines)", UP_UNDO_BYTES,
                         UP_UNDO_LINES);
                break;
            }
            for (size_t s = 0; s < sizeof(UP_KEEP) / sizeof(UP_KEEP[0]) && !u->why[0]; s++)
                if (gb_has(UP_KEEP[s].va) && up_overlaps(va, l.len, GB(UP_KEEP[s].va), UP_KEEP[s].len))
                    snprintf(u->why, sizeof(u->why), "line %d (%#x) would change %s", line + 1, l.addr, UP_KEEP[s].what);
            for (int i = 0; i < GP_COUNT && !u->why[0]; i++)
                for (uint32_t j = 0; gp_want[i] && j < GP_NOW[i].nlines && !u->why[0]; j++)
                    if (up_overlaps(l.addr, l.len, GP_NOW[i].lines[j].addr, GP_NOW[i].lines[j].len))
                        snprintf(u->why, sizeof(u->why), "line %d (%#x) overlaps the built-in \"%s\" (on)", line + 1,
                                 l.addr, GP_NOW[i].name);
            for (int i = 0; i < ndone && !u->why[0]; i++)
                if (up_overlaps(va, l.len, done[i].va, done[i].len)) {
                    char w[sizeof(u->why)]; /* the other entry's name is in up_ents too */
                    snprintf(w, sizeof(w), "line %d (%#x) overlaps your \"%s\"", line + 1, l.addr,
                             up_ents[done[i].ent].e.name);
                    memcpy(u->why, w, sizeof(w));
                }
        }
        /* the room gate: an entry that changes the padding goes in only if frame generation's code still fits */
        if (!u->why[0] && pad_change)
            (void)up_room_ok(pid, base, u, u->why, sizeof(u->why));
        if (u->why[0]) {
            u->state = UP_SKIPPED;
            out("your patch \"%s\": SKIPPED - %s\n", u->e.name, u->why);
            continue;
        }
        if (noop == line) {
            u->state = UP_ALREADY;
            out("your patch \"%s\" (%d line%s): already in place\n", u->e.name, line, line == 1 ? "" : "s");
            continue;
        }
        /* pass 2: the writes, each read back; what a line overwrites is kept first, so a failure puts everything back */
        pos = u->e.body;
        int n = 0, failed = 0;
        uint32_t nundo = 0, undo_off = 0;
        if (u->slot[0] && u->vp_new)
            up_vp_trying_add(u->slot); /* on trial (4.4): before anything of it is in the game */
        out("your patch \"%s\" (%s, %d line%s):\n", u->e.name, up_files[u->file].name, line, line == 1 ? "" : "s");
        if (u->e.imagebase != XP_BASE)
            out("  (its ImageBase is %#x: the addresses below are moved to the usual base %#x)\n", u->e.imagebase,
                XP_BASE);
        while (!failed && xp_entry_line(&u->e, b, &pos, &l, lwhy, sizeof(lwhy)) == XP_LINE_OK) {
            const uint32_t va = l.addr - GP_BASE;
            char was[24], now[24];
            n++;
            if (rd(pid, base + va, cur, l.len) != 0) {
                failed = n;
                out("  %#010x +%u: cannot be read any more\n", l.addr, l.len);
                break;
            }
            if (memcmp(cur, l.bytes, l.len) == 0)
                continue; /* already these bytes */
            up_hex(was, sizeof(was), cur, l.len);
            up_hex(now, sizeof(now), l.bytes, l.len);
            if (nundo >= UP_UNDO_LINES || undo_off + l.len > UP_UNDO_BYTES) { /* pass 1 sized it; never expected */
                failed = n;
                out("  %#010x +%u: no room to keep its old bytes - not written\n", l.addr, l.len);
                break;
            }
            memcpy(up_undo_bytes + undo_off, cur, l.len);
            up_undo[nundo].va = va, up_undo[nundo].len = l.len, up_undo[nundo].off = undo_off;
            nundo++, undo_off += l.len;
            const int w = up_write(pid, base + va, l.bytes, l.len) == 0;
            out("  %#010x +%u: %s -> %s%s\n", l.addr, l.len, was, now, w ? "" : "  WRITE FAILED");
            if (!w)
                failed = n;
        }
        if (failed) {
            /* back to what the game had, newest first (the failed line too: some of its pieces may be in) */
            int back_ok = 1;
            for (uint32_t i = nundo; i-- > 0;)
                back_ok &= up_write(pid, base + up_undo[i].va, up_undo_bytes + up_undo[i].off, up_undo[i].len) == 0;
            u->state = UP_SKIPPED;
            snprintf(u->why, sizeof(u->why), back_ok ? "line %d could not be written - nothing of it was kept"
                                                     : "line %d could not be written, and putting it back FAILED",
                     failed);
            out("  -> %s%s\n", u->why, back_ok ? "" : " - close the game now, it may crash");
            continue;
        }
        for (uint32_t i = 0; i < nundo && ndone < UP_MAX_RANGES; i++) {
            done[ndone].va = up_undo[i].va, done[ndone].len = up_undo[i].len, done[ndone].ent = k;
            ndone++;
        }
        u->state = UP_APPLIED;
        applied++;
        out("  -> applied\n");
    }
    out("your patches: %d applied\n", applied);
}

/* the list the menu reads: "id<TAB>state<TAB>file<TAB>name<TAB>note<TAB>detail", ASCII, one line an entry */
static void up_clean(char *d, size_t cap, const char *s) {
    size_t o = 0;
    for (; *s && o + 1 < cap; s++) {
        const unsigned char c = (unsigned char)*s;
        if (c >= 0x80 && (c & 0xc0) == 0x80)
            continue; /* a UTF-8 continuation byte: its lead byte became one '?' */
        d[o++] = c < 0x20 ? ' ' : c >= 0x7f ? '?' : (char)c;
    }
    d[o] = 0;
}
static void up_write_list(void) {
    char tmp[320];
    snprintf(tmp, sizeof(tmp), "%s.tmp", UP_LIST);
    const int fd = open(tmp, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (fd < 0)
        return;
    static const char *const ST[] = {"na", "off", "on", "applied", "already", "skipped"};
    char line[768];
    int n = snprintf(line, sizeof(line), "# your XML patches as found at the last launch (written by the payload; the "
                                         "in-game menu reads it): id state file name note detail\n");
    (void)!write(fd, line, (size_t)n);
    for (int k = 0; k < up_n; k++) {
        const struct up_ent *u = &up_ents[k];
        if (u->slot[0])
            continue; /* a VI-Patch entry with a slot: on the VI-Patch page (up_write_vp_list) */
        char name[XP_NAME_MAX], note[XP_NOTE_MAX], why[sizeof(u->why)];
        up_clean(name, sizeof(name), u->e.name);
        up_clean(note, sizeof(note), u->e.note);
        up_clean(why, sizeof(why), u->why);
        n = snprintf(line, sizeof(line), "%08x\t%s\t%s\t%s\t%s\t%s\n", u->e.id, ST[u->state], up_files[u->file].name,
                     name, note, why);
        if (n > 0)
            (void)!write(fd, line, (size_t)(n < (int)sizeof(line) ? n : (int)sizeof(line) - 1));
    }
    close(fd);
    (void)rename(tmp, UP_LIST);
}

/* an entry's lines in the padding, as the VI-Patch list writes them ("8f692e0:156,8f69580:378", "-" for none) */
static void up_cave_text(const struct up_ent *u, char *s, size_t cap) {
    static struct xp_line l;
    struct cl_range r[64];
    int n = 0;
    size_t pos = u->e.body;
    char lwhy[XP_WHY_MAX];
    while (n < (int)(sizeof(r) / sizeof(r[0])) &&
           xp_entry_line(&u->e, up_files[u->file].buf, &pos, &l, lwhy, sizeof(lwhy)) == XP_LINE_OK)
        if (l.addr >= GP_BASE && up_pad_va(l.addr) < CL_HI && up_pad_va(l.addr) + l.len > CL_LO)
            r[n].va = up_pad_va(l.addr), r[n].len = l.len, n++;
    if (vp_format_ranges(s, cap, r, n) != 0)
        snprintf(s, cap, "-");
}
/* the list's #taken: the padding in use that is neither a VI-Patch entry with a slot nor a menu row's code
 * (vp_room.h VP_BUILTIN_CODE; the menu adds both live): what was there before this launch wrote anything (a baked-in
 * mod; the known VI-Patch pieces whole), the lines the PS Patch System writes itself at this launch, the other XML
 * entries written at this launch, the cave test switch's range. Their union, as sorted runs; how many. */
static int up_vp_taken(struct cl_range *out, int cap) {
    static uint8_t mark[CL_HI - CL_LO];
    memset(mark, 0, sizeof(mark));
    static struct cl_range r[CL_MAX_EXTRA];
    int n = 0;
    if (up_pad_snap_ok) {
        const uint8_t pad = cl_pad_byte(up_pad_snap);
        n = vp_used_runs(up_pad_snap, pad, r, CL_MAX_EXTRA);
        n += cl_known_present(up_pad_snap, pad, r + n, CL_MAX_EXTRA - n, NULL);
    }
    static uint32_t va[CL_MAX_EXTRA], len[CL_MAX_EXTRA];
    int m = up_psp_padding_ranges(va, len, CL_MAX_EXTRA - n, CL_LO, CL_HI, 1);
    for (int i = 0; i < m; i++)
        r[n].va = va[i], r[n].len = len[i], n++;
    static struct xp_line l;
    for (int k = 0; k < up_n && n < CL_MAX_EXTRA; k++) {
        const struct up_ent *u = &up_ents[k];
        if (u->slot[0] || (u->state != UP_APPLIED && u->state != UP_ALREADY))
            continue;
        size_t pos = u->e.body;
        char lwhy[XP_WHY_MAX];
        while (n < CL_MAX_EXTRA && xp_entry_line(&u->e, up_files[u->file].buf, &pos, &l, lwhy, sizeof(lwhy)) == XP_LINE_OK)
            if (l.addr >= GP_BASE && up_pad_va(l.addr) < CL_HI && up_pad_va(l.addr) + l.len > CL_LO)
                r[n].va = up_pad_va(l.addr), r[n].len = l.len, n++;
    }
    struct stat st;
    if (n < CL_MAX_EXTRA && stat(UP_CAVEMOVE, &st) == 0)
        r[n].va = 0x8f6a000u, r[n].len = 0x40u, n++;
    for (int i = 0; i < n; i++)
        for (uint64_t x = r[i].va; x < (uint64_t)r[i].va + r[i].len; x++)
            if (x >= CL_LO && x < CL_HI)
                mark[x - CL_LO] = 1;
    int o = 0;
    for (uint32_t i = 0; i < CL_HI - CL_LO && o < cap;) {
        if (!mark[i]) {
            i++;
            continue;
        }
        uint32_t j = i;
        while (j < CL_HI - CL_LO && mark[j])
            j++;
        out[o].va = CL_LO + i, out[o].len = j - i, o++;
        i = j;
    }
    return o;
}
/* the VI-Patch page's list (THIET-KE-VIPATCH-MENU.md 1.6), written at every launch beside ps5-fg-xml-list.txt, ASCII,
 * tab-separated:
 *   # ... (a comment: any line that starts with '#' and is not one of the four below)
 *   #file    <VI-Patch's file as the log names it, or -> <its entries> <of them known: with a slot>
 *   #pieces  <launch hook> <module loader> <world-wait counters> <tab> <probe> <Series S> <key net> <first stage>
 *            (bytes at this launch's mode, cave.inc one_cave_sizes: the first stage 0 in mode OFF, the launch hook and
 *            the module loader 0 in mode PROVEN - the menu's room check skips a piece of length 0)
 *   #codemem <off|trial|proven> <the reason, or ->   (code memory's mode at this launch, THIET-KE-VIPATCH-STEP2.md 4.5)
 *   #taken   <va:len,... or ->   (up_vp_taken; VA hex, length decimal)
 *   <slot or -> <na|off|on|applied|already|skipped> <id %08x> <flags, comma-separated, or -> <cave: va:len,... or ->
 *              <name> [<detail>]
 * flags: B:<built-in id> X U S N H (UP_VP_*); a row with slot "-" is not in vipatch_rows.h (or not proven to be the
 * built-in it names): it keeps the generic rule (/data/viceFx/ps5-fg-xml-<id>) and is on ps5-fg-xml-list.txt too. A held
 * pick is "off" with flag H. pieces: one_cave_sizes' VP_NPIECES numbers. */
__attribute__((unused)) static void up_write_vp_list(const uint32_t *pieces) {
    char tmp[320];
    snprintf(tmp, sizeof(tmp), "%s.tmp", UP_VP_LIST);
    const int fd = open(tmp, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (fd < 0)
        return;
    static const char *const ST[] = {"na", "off", "on", "applied", "already", "skipped"};
    static char line[2048];
    int n = snprintf(line, sizeof(line), "# VI-Patch's entries as found at the last launch (written by the payload; the "
                                         "in-game menu reads it): slot state id flags cave name detail\n");
    (void)!write(fd, line, (size_t)n);
    char fname[96];
    up_clean(fname, sizeof(fname), up_vp_file >= 0 ? up_files[up_vp_file].name : "-");
    n = snprintf(line, sizeof(line), "#file\t%s\t%d\t%d\n", fname, up_vp_file >= 0 ? up_vp_entries : 0,
                 up_vp_file >= 0 ? up_vp_known : 0);
    (void)!write(fd, line, (size_t)n);
    n = snprintf(line, sizeof(line), "#pieces");
    for (int k = 0; k < VP_NPIECES; k++)
        n += snprintf(line + n, sizeof(line) - (size_t)n, "\t%u", pieces[k]);
    n += snprintf(line + n, sizeof(line) - (size_t)n, "\n");
    (void)!write(fd, line, (size_t)n);
    {
        const int cm = one_codemem_mode();
        char why[160];
        up_clean(why, sizeof(why), one_codemem_why());
        n = snprintf(line, sizeof(line), "#codemem\t%s\t%s\n", VP_CM_NAME[cm >= 0 && cm < VP_CM_N ? cm : VP_CM_OFF],
                     why[0] ? why : "-");
        if (n > 0 && n < (int)sizeof(line))
            (void)!write(fd, line, (size_t)n);
    }
    {
        static struct cl_range t[CL_MAX_EXTRA];
        const int nt = up_vp_taken(t, CL_MAX_EXTRA);
        static char txt[1600];
        if (vp_format_ranges(txt, sizeof(txt), t, nt) != 0)
            snprintf(txt, sizeof(txt), "-");
        n = snprintf(line, sizeof(line), "#taken\t%s\n", txt);
        if (n > 0 && n < (int)sizeof(line))
            (void)!write(fd, line, (size_t)n);
    }
    for (int k = 0; up_vp_file >= 0 && k < up_n; k++) {
        const struct up_ent *u = &up_ents[k];
        if (u->file != up_vp_file)
            continue;
        char flags[64] = "", cave[1100], name[XP_NAME_MAX], why[sizeof(u->why)];
        unsigned f = u->vpf;
        if (!u->slot[0]) { /* the generic rule: only what applies to any entry */
            f = u->state == UP_NA ? UP_VP_X : 0u;
            if (up_ss_hit(up_files[u->file].buf, &u->e))
                f |= UP_VP_S;
        }
        if (f & UP_VP_B)
            snprintf(flags, sizeof(flags), "B:%s", GP_NOW[u->bi].id);
        static const struct {
            unsigned bit;
            const char *s;
        } FL[] = {{UP_VP_X, "X"}, {UP_VP_U, "U"}, {UP_VP_S, "S"}, {UP_VP_N, "N"}, {UP_VP_H, "H"}};
        for (size_t i = 0; i < sizeof(FL) / sizeof(FL[0]); i++)
            if ((f & FL[i].bit) && !(FL[i].bit == UP_VP_X && (f & UP_VP_B))) {
                const size_t l = strlen(flags);
                snprintf(flags + l, sizeof(flags) - l, "%s%s", l ? "," : "", FL[i].s);
            }
        up_cave_text(u, cave, sizeof(cave));
        up_clean(name, sizeof(name), u->e.name);
        up_clean(why, sizeof(why), u->why);
        n = snprintf(line, sizeof(line), "%s\t%s\t%08x\t%s\t%s\t%s%s%s\n", u->slot[0] ? u->slot : "-", ST[u->state],
                     u->e.id, flags[0] ? flags : "-", cave, name, why[0] ? "\t" : "", why);
        if (n > 0)
            (void)!write(fd, line, (size_t)(n < (int)sizeof(line) ? n : (int)sizeof(line) - 1));
    }
    close(fd);
    (void)rename(tmp, UP_VP_LIST);
}
