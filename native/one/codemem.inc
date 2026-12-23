/* codemem.inc (included by ps5fg.c, after cave.inc) - VI-Patch step 2: code memory. The launch hook and the module
 * loader run from a 128 KiB block the first stage maps inside the game at its display registration, instead of from the
 * game's small code padding, so every combination of VI-Patch entries fits beside frame generation
 * (ps5-fsr4-lite/THIET-KE-VIPATCH-STEP2.md).
 *
 * The pure rules are codemem_mode.h (the state file and the modes, 4.1; the answer to the stage, 4.2) and
 * stage_image.h (the image the stage reads, 2.6); the stage itself is native/m2r/stage.c. This file is the payload's
 * side on the console:
 *   - one_codemem_pick(): before m2inj, the mode for this launch (the state file + the off switch), the mode line, the
 *     test switch (4.4). It sets g_codemem_mode (cave.inc), which the room gate and the placement follow.
 *   - one_stage_setup() = M2INJ_STAGE (part_m2inj.c): in m2inj's try_install, when code memory may be used, writes the
 *     image file and stage_shared, and returns the stage's place in the padding (one_cave_stage); 0 = step 1. m2inj then
 *     arms reg_shared with hook2_addr = 0, writes the stage on the GOT slot and watches the stage.
 *   - one_stage_poll() = M2INJ_STAGE_POLL (part_m2inj.c): in m2inj's registration wait, the handshake - the checks of
 *     4.2, kernel_mprotect with retries and a read-back (as m3b3c does for the module region), reg_shared.hook2_addr,
 *     the answer, the read-back of the stage's target; the fallback writes the launch hook into the padding. Returns
 *     1 = answered (go on), 0 = still waiting, < 0 = no frame generation this launch (the stage went to the game's own
 *     function); m2inj then returns 5.
 *   - one_codemem_preloaded() = M3B3C_PRELOADED (part_m3b3c.c): code memory is in use, so the module loader is already
 *     in the block (the image) - m3b3c writes nothing into the game's code.
 *   - one_codemem_world(): at the world, after the module load, a good or a bad launch (4.1), the file written.
 * Mode OFF (the default, and the off switch) is step 1 exactly: this file does nothing to the game then. */
#ifndef ONE_CODEMEM_INC
#define ONE_CODEMEM_INC
#include <time.h>

#include "stage_shared.h" /* -I m2r: struct stage_shared, STAGE_*, struct m2inj_stage_in */
#include "codemem_mode.h" /* the state file and the modes, the answer table (native/one) */
#include "stage_image.h"  /* stg_img_build, the image offsets (native/one) */

/* the launch hook and the module loader blobs, and the first stage's source hash, from the m2r / m3b3 sides
 * (part_m2inj.c, part_m3b3c.c): one copy of each blob lives there. one_reghook_len / one_threadblob_len are declared in
 * cave.inc already. */
const uint8_t *one_reghook_bytes(void);
uint64_t one_reghook_placeholder(void);
const uint8_t *one_threadblob_bytes(void);
uint64_t one_threadblob_placeholder(void);
const char *one_stage_hash(void);
int64_t sceKernelGetDirectMemorySize(void);

#define CM_TEST_SWITCH "/data/viceFx/ps5-fg-test-codemem-fail"
enum { CM_T_NONE = 0, CM_T_ALLOC, CM_T_OPEN, CM_T_SUM, CM_T_EXEC, CM_T_SILENT };

/* fix (a) (THIET-KE-VIPATCH-STEP2.md crash follow-up): the first stage only allocates and maps the block (skip_load
 * STAGE_LOAD_MAP) and the payload writes the image into it from outside, so the game's open / read / close never run on
 * its thread. Opt-in while the real cause is not yet confirmed on the console. */
#define CM_LOAD_PAYLOAD_SWITCH "/data/viceFx/ps5-fg-codemem-load-payload"

/* fix (b): pass the game's first display registration (the boot screen) straight to its own function and take over at
 * the next one, so the stage never holds the display thread during boot. The launch hook does not need the first
 * registration (reghook.c installs hook2 and appends buffers on whatever registration it is on). */
#define CM_PASS_BOOT_SWITCH "/data/viceFx/ps5-fg-codemem-pass-boot"
#define CM_PASS_BOOT_CALLS 1u /* how many first registrations to pass through when the switch is set */

static struct cm_state g_cm_st;    /* the state file, carried through the launch and written at each step */
static int g_cm_test;              /* this launch's test switch (4.4), CM_T_* */
static int g_cm_use;               /* 1 = code memory is set up this launch (mode TRIAL / PROVEN and the image written) */
static uint64_t g_cm_image_bytes;  /* the stage.img size the stage must read */
static uint64_t g_cm_image_sum;    /* the sum the payload expects (the "sum" test corrupts it) */
static uintptr_t g_cm_eboot;       /* the game's image base (codemem_answer's "outside the eboot" test) */
static int g_cm_stage_pid = -1;    /* M2INJ_STAGE is idempotent per game process */
static uintptr_t g_cm_stage_at;    /* the stage's place it returned */
/* the handshake */
static uint64_t g_cm_answer;       /* the answer written to the stage (0 = not written yet) */
static int g_cm_fb_kind;           /* 0 = in use; CM_FB_PADDING; CM_FB_GAME */
static char g_cm_ans_why[CM_REASON_MAX]; /* the fallback's reason */
static int64_t g_cm_ask_ms = -1;   /* when the stage first asked (for the "the game waited N ms" line) */
static int g_cm_settled;           /* the handshake's result once read back (1 = go on, -1 = no frame generation), 0 =
                                    * not yet. Later polls return it again: the launch is counted and logged once */
static int64_t g_cm_hook_ms;       /* when the GOT was pointed at the stage (base for the per-poll "+Nms" timestamps) */
static int64_t g_cm_last_calls = -1; /* last stage_shared.calls logged per poll (-1 = none yet) */
static int64_t g_cm_last_state = -1; /* last stage_shared.state logged per poll */
static int g_cm_seen_shared;       /* stage_shared was read at least once (so a later unreadable read means it died) */
static int g_cm_lost_shared;       /* the "no longer readable" line was logged once */
static int g_cm_load_payload;      /* fix (a): the payload writes the image into the block (CM_LOAD_PAYLOAD_SWITCH) */
static int g_cm_pass_boot;         /* fix (b): pass the first registration(s) through the stage (CM_PASS_BOOT_SWITCH) */
static uint8_t g_cm_img[STG_IMG_MAX]; /* fix (a): the image kept for the payload to write into the block at the answer */

static int64_t cm_now_ms(void) {
    struct timespec t;
    if (clock_gettime(CLOCK_MONOTONIC, &t) != 0)
        return 0;
    return (int64_t)t.tv_sec * 1000 + t.tv_nsec / 1000000;
}

/* write into the game at any size (reg_shared, stage_shared, the fallback launch hook), page by page with a read-back,
 * as m2inj's wr; ps5fg.c's own wr is 8 bytes only (the GOT / counter slots) */
static int cm_wr(pid_t pid, uintptr_t addr, const void *src, size_t n) {
    static uint8_t back[0x2000];
    if (n > sizeof(back))
        return -1;
    if (proc_copyin_paged(kernel_proc_copyin, pid, src, addr, n) == 0 && rd(pid, addr, back, n) == 0 &&
        memcmp(back, src, n) == 0)
        return 0;
    if (proc_copyin_paged(mdbg_copyin, pid, src, addr, n) == 0 && rd(pid, addr, back, n) == 0 &&
        memcmp(back, src, n) == 0)
        return 0;
    return -1;
}

/* the state file -> /data (small; a half-written file reads back as damaged = TRIAL, the safe default) */
static void one_codemem_write(void) {
    char buf[CM_FILE_MAX];
    const size_t n = cm_format(&g_cm_st, buf, sizeof(buf));
    if (!n)
        return;
    const int fd = open(CM_STATE_PATH, O_WRONLY | O_CREAT | O_TRUNC, 0666);
    if (fd < 0) {
        out("code memory: could not write %s (errno %d)\n", CM_STATE_PATH, errno);
        return;
    }
    (void)!write(fd, buf, n);
    close(fd);
}

#if !ONE_CONTROL /* one_codemem_pick / _world run the launch; the control build takes no memory and loads no module */
/* the test switch (4.4): its content picks which fallback path is forced this launch */
static void one_codemem_read_test(void) {
    g_cm_test = CM_T_NONE;
    const int fd = open(CM_TEST_SWITCH, O_RDONLY);
    if (fd < 0)
        return;
    char b[32];
    memset(b, 0, sizeof(b));
    (void)!read(fd, b, sizeof(b) - 1);
    close(fd);
    char w[16];
    int o = 0;
    for (int i = 0; b[i] && o + 1 < (int)sizeof(w); i++) {
        const unsigned char c = (unsigned char)b[i];
        if (c > 0x20 && c < 0x7f)
            w[o++] = (char)c;
        else if (o)
            break;
    }
    w[o] = 0;
    if (!strcmp(w, "alloc"))
        g_cm_test = CM_T_ALLOC;
    else if (!strcmp(w, "open"))
        g_cm_test = CM_T_OPEN;
    else if (!strcmp(w, "sum"))
        g_cm_test = CM_T_SUM;
    else if (!strcmp(w, "exec"))
        g_cm_test = CM_T_EXEC;
    else if (!strcmp(w, "silent"))
        g_cm_test = CM_T_SILENT;
    if (g_cm_test)
        out("code memory: TEST " CM_TEST_SWITCH " = %s - one fallback path is forced this launch\n", w);
    else
        out("code memory: " CM_TEST_SWITCH " holds \"%s\" (not alloc / open / sum / exec / silent) - ignored\n", w);
}

/* the mode for this launch (4.1), decided before any patch is written and fixed for the launch. Reads the state file,
 * applies codemem_start (a suspect launch from before counts, a firmware or stage change starts afresh), writes it back,
 * picks the mode and sets g_codemem_mode (cave.inc), logs the mode line and reads the test switch. */
static void one_codemem_pick(void) {
    const uint32_t fw = kernel_get_fw_version();
    const char *hash = one_stage_hash();
    char txt[CM_FILE_MAX];
    size_t tn = 0;
    const int fd = open(CM_STATE_PATH, O_RDONLY);
    if (fd >= 0) {
        ssize_t k;
        while (tn < sizeof(txt) && (k = read(fd, txt + tn, sizeof(txt) - tn)) > 0)
            tn += (size_t)k;
        close(fd);
    }
    cm_parse(fd >= 0 ? txt : NULL, tn, &g_cm_st);
    const int ev = codemem_start(&g_cm_st, fw, hash);
    if (ev == CM_START_SUSPECT)
        out("code memory: the last launch used the block and never reached the game's world - it counts as a failed "
            "launch (%s)\n", CM_WHY_SUSPECT);
    one_codemem_write();
    one_codemem_read_test();
    struct stat lpst;
    g_cm_load_payload = stat(CM_LOAD_PAYLOAD_SWITCH, &lpst) == 0;
    if (g_cm_load_payload)
        out("code memory: " CM_LOAD_PAYLOAD_SWITCH " - the payload loads the image into the block (fix a: the game's "
            "open / read / close are not used on its thread)\n");
    g_cm_pass_boot = stat(CM_PASS_BOOT_SWITCH, &lpst) == 0;
    if (g_cm_pass_boot)
        out("code memory: " CM_PASS_BOOT_SWITCH " - the stage passes the first %u registration(s) to the game's own "
            "function and takes over at the next one (fix b: the display thread is not held during boot)\n",
            CM_PASS_BOOT_CALLS);
    struct stat sb;
    /* 12-14: OFF unless CM_ON_SWITCH is there. all10's first TRIAL launch crashed the game on a base PS5 (the stage's
     * bytes read back changed before the game's first call, then the GOT could not be put back) and a crash there is
     * not counted yet; until that is understood, code memory is opt-in. */
    const int opt_in = stat(CM_ON_SWITCH, &sb) == 0;
    const int off_switch = stat(CM_OFF_SWITCH, &sb) == 0;
    const enum cm_mode m = opt_in ? codemem_mode_pick(&g_cm_st, fw, hash, off_switch) : CM_OFF;
    g_codemem_mode = m == CM_OFF ? VP_CM_OFF : m == CM_PROVEN ? VP_CM_PROVEN : VP_CM_TRIAL;
    char line[320];
    if (opt_in)
        codemem_mode_line(&g_cm_st, m, off_switch, line, sizeof(line));
    else
        snprintf(line, sizeof(line),
                 "code memory: mode OFF (off by default since 12-14; " CM_ON_SWITCH " turns it on) - everything goes "
                 "into the code padding as before");
    out("%s\n", line);
}
#endif /* !ONE_CONTROL */

/* M2INJ_STAGE: set up the first stage for this launch, or 0 = step 1 (mode OFF, no room, or /data not writable). Writes
 * the image file and stage_shared before m2inj points the GOT slot at the stage. Idempotent per game process. */
uintptr_t one_stage_setup(int pid, uintptr_t base, const struct m2inj_stage_in *in);
uintptr_t one_stage_setup(int pid, uintptr_t base, const struct m2inj_stage_in *in) {
    if (g_cm_stage_pid == pid)
        return g_cm_stage_at;
    g_cm_stage_pid = pid;
    g_cm_stage_at = 0;
    g_cm_use = 0;
    const uintptr_t place = one_cave_stage(pid, base); /* 0 = mode OFF or no room this launch */
    if (!place)
        return 0;
    /* the image, built in the payload's memory for this eboot base (stage_image.h). Kept in g_cm_img so that, when the
     * payload loads it (fix a), cm_answer_now can write it into the block at the answer. */
    const struct stg_blob hk = {one_reghook_bytes(), one_reghook_len(), one_reghook_placeholder()};
    const struct stg_blob ld = {one_threadblob_bytes(), one_threadblob_len(), one_threadblob_placeholder()};
    struct stg_img_info info;
    const int irc = stg_img_build(g_cm_img, sizeof(g_cm_img), &hk, &ld, (uint64_t)base, &info);
    if (irc != STG_IMG_OK) {
        out("code memory: the stage image could not be built (%s) - code memory is not used this launch\n",
            stg_img_error(irc));
        return 0;
    }
    if (g_cm_load_payload) {
        /* fix (a): the payload writes the image into the block from outside at the answer, so no file is written and
         * the game's own open / read / close never run. */
        out("code memory: the payload will write the image into the block: %llu bytes (launch hook %u at +0, hook2 at "
            "+%#x, module loader %u at +%#x), sum %#llx (no file, fix a)\n",
            (unsigned long long)info.bytes, one_reghook_len(), (unsigned)REG_HOOK2_OFF, one_threadblob_len(),
            (unsigned)STG_IMG_LOADER_OFF, (unsigned long long)info.sum);
    } else {
        /* write it to /data via a temp name, then rename, before the GOT slot changes */
        (void)mkdir("/data/viceFx/ps5-fg", 0777);
        char tmp[64];
        snprintf(tmp, sizeof(tmp), "%s.tmp", STAGE_IMAGE_PATH);
        int ok = 0;
        const int ifd = open(tmp, O_WRONLY | O_CREAT | O_TRUNC, 0666);
        if (ifd >= 0) {
            size_t w = 0;
            ok = 1;
            while (w < info.bytes) {
                const ssize_t k = write(ifd, g_cm_img + w, info.bytes - w);
                if (k <= 0) {
                    ok = 0;
                    break;
                }
                w += (size_t)k;
            }
            if (close(ifd) != 0)
                ok = 0;
        }
        if (ok && rename(tmp, STAGE_IMAGE_PATH) != 0)
            ok = 0;
        if (!ok) {
            out("code memory: could not write %s (errno %d) - code memory is not used this launch\n", STAGE_IMAGE_PATH,
                errno);
            (void)unlink(tmp);
            return 0;
        }
        out("code memory: image " STAGE_IMAGE_PATH " written: %llu bytes (launch hook %u at +0, hook2 at +%#x, module "
            "loader %u at +%#x), sum %#llx\n",
            (unsigned long long)info.bytes, one_reghook_len(), (unsigned)REG_HOOK2_OFF, one_threadblob_len(),
            (unsigned)STG_IMG_LOADER_OFF, (unsigned long long)info.sum);
    }
    /* stage_shared: the game's own function, the resolved symbols, the block's rules and the image path */
    struct stage_shared ss;
    memset(&ss, 0, sizeof(ss));
    ss.magic = STAGE_MAGIC;
    ss.orig = in->orig;
    ss.fn_alloc = in->fn_alloc;
    ss.fn_map = in->fn_map;
    ss.fn_open = in->fn_open;
    ss.fn_read = in->fn_read;
    ss.fn_close = in->fn_close;
    ss.fn_usleep = in->fn_usleep;
    ss.region_bytes = STAGE_REGION_BYTES;
    ss.image_bytes = info.bytes;
    const int64_t dms = sceKernelGetDirectMemorySize();
    ss.search_end = dms > 0 ? dms : STAGE_SEARCH_END_FALLBACK;
    ss.mem_type = STAGE_MEM_TYPE;
    ss.wait_ms = STAGE_WAIT_MS;
    /* STAGE_LOAD_NONE (1) for the "alloc" test (the stage maps and reads nothing); STAGE_LOAD_MAP (2) when the payload
     * loads the image (fix a: alloc and map only, no file read); else STAGE_LOAD_FULL (0). */
    ss.skip_load = g_cm_test == CM_T_ALLOC ? STAGE_LOAD_NONE : (g_cm_load_payload ? STAGE_LOAD_MAP : STAGE_LOAD_FULL);
    ss.pass_calls = g_cm_pass_boot ? CM_PASS_BOOT_CALLS : 0; /* fix (b): pass the first registration(s) through */
    {
        const char *path = g_cm_test == CM_T_OPEN ? "/data/viceFx/ps5-fg/stage-missing.img" : STAGE_IMAGE_PATH;
        size_t l = strlen(path);
        if (l >= STAGE_PATH_BYTES)
            l = STAGE_PATH_BYTES - 1;
        memcpy(ss.path, path, l);
        ss.path[l] = 0;
    }
    if (cm_wr((pid_t)pid, base + GB(STAGE_VA_SHARED), &ss, sizeof(ss)) != 0) {
        out("code memory: writing stage_shared into the game failed - code memory is not used this launch\n");
        return 0;
    }
    g_cm_use = 1;
    g_cm_image_bytes = info.bytes;
    g_cm_image_sum = g_cm_test == CM_T_SUM ? ~info.sum : info.sum; /* the "sum" test: expect a different sum */
    g_cm_eboot = base;
    g_cm_answer = 0;
    g_cm_fb_kind = 0;
    g_cm_ans_why[0] = 0;
    g_cm_ask_ms = -1;
    g_cm_settled = 0;
    g_cm_hook_ms = cm_now_ms(); /* ~the moment the GOT is pointed at the stage (m2inj sets it just after this returns) */
    g_cm_last_calls = -1;
    g_cm_last_state = -1;
    g_cm_seen_shared = 0;
    g_cm_lost_shared = 0;
    g_cm_stage_at = place;
    /* mark this launch in-flight before m2inj points the GOT slot at the stage. From here the game runs our code, so a
     * crash in the first stage, or the game dying before the handshake records a result, must count: the next launch's
     * codemem_start() sees the in-flight mark and counts it as a failed launch (CM_WHY_SUSPECT) in TRIAL, so two such
     * launches in a row turn code memory OFF and the game starts with step 1. A clean run clears the mark - codemem_good
     * at the world, or codemem_bad at a fallback - so this never counts a launch that actually reached the world. */
    codemem_inflight(&g_cm_st);
    one_codemem_write();
    return place;
}

/* decide the answer once the stage has asked (4.2), write hook2_addr + answer (CM_CK_USE), or fall back */
static void cm_answer_now(pid_t pid, uintptr_t base, const struct stage_shared *s) {
    if (g_cm_load_payload)
        out("code memory: the game mapped the block at its call %llu: alloc rc %#x phys %#llx, map rc %#x at %#llx (the "
            "payload loads %llu bytes into it, fix a)\n",
            (unsigned long long)s->calls, (unsigned)(uint32_t)s->alloc_rc, (unsigned long long)s->phys,
            (unsigned)(uint32_t)s->map_rc, (unsigned long long)s->base, (unsigned long long)g_cm_image_bytes);
    else
        out("code memory: the game asked at its call %llu: alloc rc %#x phys %#llx, map rc %#x at %#llx, open %lld, read "
            "%llu of %llu, sum %#llx (ours %#llx)\n",
            (unsigned long long)s->calls, (unsigned)(uint32_t)s->alloc_rc, (unsigned long long)s->phys,
            (unsigned)(uint32_t)s->map_rc, (unsigned long long)s->base, (long long)s->open_rc,
            (unsigned long long)s->got, (unsigned long long)s->image_bytes, (unsigned long long)s->sum,
            (unsigned long long)g_cm_image_sum);
    /* fix (a): the stage mapped the block but did not read the image, so open_rc / got / sum are 0. The payload writes
     * the image itself (below) and checks it by reading back, so stand in the read results that codemem_answer's file
     * checks look at - the alloc / map and the executable checks still run on the stage's real values. */
    const struct cm_asked a = g_cm_load_payload
                                  ? (struct cm_asked){s->alloc_rc, s->map_rc, 0, s->phys, s->base, g_cm_image_bytes,
                                                      g_cm_image_sum}
                                  : (struct cm_asked){s->alloc_rc, s->map_rc, s->open_rc, s->phys, s->base, s->got,
                                                      s->sum};
    const struct cm_expect x = {g_cm_image_bytes, g_cm_image_sum, (uint64_t)g_cm_eboot, (uint64_t)GB(VA_EBOOT_END)};
    char why[CM_REASON_MAX];
    enum cm_check c = codemem_answer(&a, &x, NULL, why, sizeof(why));
    if (c == CM_CK_EXEC) {
        const int want = CM_PROT_RWX;
        int mp = -1, now = -1, tries = 0, ok = 0;
        if (g_cm_test == CM_T_EXEC)
            out("code memory: TEST exec - kernel_mprotect is skipped, the block is treated as not executable\n");
        else
            for (tries = 1; tries <= CM_EXEC_TRIES && !ok; tries++) {
                mp = kernel_mprotect(pid, (intptr_t)s->base, CM_REGION_BYTES, want);
                now = kernel_get_vmem_protection(pid, (intptr_t)s->base, CM_REGION_BYTES);
                ok = mp == 0 && now >= 0 && (now & want) == want;
                if (!ok)
                    sleep_ms(CM_EXEC_WAIT_MS);
            }
        if (g_cm_test != CM_T_EXEC)
            tries--;
        const struct cm_exec e = {mp, now, tries};
        c = codemem_answer(&a, &x, &e, why, sizeof(why));
        if (c == CM_CK_USE)
            out("code memory: %#llx..%#llx executable -> %d (protection read back %d, %d tr%s)\n",
                (unsigned long long)s->base, (unsigned long long)(s->base + CM_REGION_BYTES), mp, now, tries,
                tries == 1 ? "y" : "ies");
    }
    if (g_cm_load_payload && c == CM_CK_USE) {
        /* fix (a): the block is mapped and executable; the payload writes the image into it from outside and cm_wr
         * reads it back to check. If the proc write to this direct-memory mapping does not land (or reads back wrong),
         * this fails like a bad block and the launch falls back to the code padding - the game's thread never faults in
         * a file read, and never runs code that was not verified in the block. */
        if (cm_wr(pid, (uintptr_t)s->base, g_cm_img, (size_t)g_cm_image_bytes) != 0) {
            c = CM_CK_NOEXEC;
            snprintf(why, sizeof(why),
                     "the payload could not write the image into the block and read it back (%llu bytes)",
                     (unsigned long long)g_cm_image_bytes);
        } else
            out("code memory: the payload wrote the image into the block: %llu bytes at %#llx, read back OK\n",
                (unsigned long long)g_cm_image_bytes, (unsigned long long)s->base);
    }
    if (c == CM_CK_USE) {
        const uint64_t h2 = s->base + REG_HOOK2_OFF;
        if (cm_wr(pid, base + GB(VA_REG_DATA) + __builtin_offsetof(struct reg_shared, hook2_addr), &h2, 8) != 0) {
            c = CM_CK_NOEXEC;
            snprintf(why, sizeof(why), "reg_shared.hook2_addr could not be written into the game");
        }
    }
    if (c == CM_CK_USE) {
        g_cm_answer = s->base;
        g_cm_fb_kind = 0;
        (void)cm_wr(pid, base + GB(STAGE_VA_SHARED) + __builtin_offsetof(struct stage_shared, answer), &g_cm_answer, 8);
        return;
    }
    /* a failing check (4.2): the fallback - the launch hook and the loader go into the padding (TRIAL always has the
     * room), or the game runs its own function (possible in PROVEN only) */
    cm_reason_copy(g_cm_ans_why, why, CM_REASON_MAX);
    const char *hint = codemem_hint(c);
    uintptr_t padding_place = one_cave_fallback((int)pid, base);
    uint64_t answer = 0;
    enum cm_fallback fb = codemem_fallback(padding_place != 0, (uint64_t)padding_place, s->orig, &answer);
    if (fb == CM_FB_PADDING) {
        /* write the launch hook into the padding (page by page, read back), its placeholder -> reg_shared */
        static uint8_t fbb[0x2000];
        const unsigned hl = one_reghook_len();
        const uint64_t ph = one_reghook_placeholder(), data = base + GB(VA_REG_DATA);
        const uint64_t h2 = padding_place + REG_HOOK2_OFF;
        memcpy(fbb, one_reghook_bytes(), hl);
        for (unsigned i = 0; i + 8 <= hl; i++) {
            uint64_t v;
            memcpy(&v, fbb + i, 8);
            if (v == ph)
                memcpy(fbb + i, &data, 8);
        }
        if (cm_wr(pid, padding_place, fbb, hl) != 0 ||
            cm_wr(pid, base + GB(VA_REG_DATA) + __builtin_offsetof(struct reg_shared, hook2_addr), &h2, 8) != 0) {
            out("code memory: writing the launch hook into the code padding failed - the game runs without frame "
                "generation at this launch\n");
            fb = codemem_fallback(0, 0, s->orig, &answer);
        }
    }
    char line[640];
    codemem_fallback_line(fb, g_cm_ans_why, (uint32_t)(fb == CM_FB_PADDING ? padding_place - base : 0), line,
                          sizeof(line));
    out("%s%s%s\n", line, hint[0] ? " " : "", hint);
    g_cm_answer = answer;
    g_cm_fb_kind = (int)fb;
    (void)cm_wr(pid, base + GB(STAGE_VA_SHARED) + __builtin_offsetof(struct stage_shared, answer), &answer, 8);
}

/* M2INJ_STAGE_POLL: the handshake in m2inj's registration wait. 1 = answered (go on), 0 = still waiting, < 0 = no frame
 * generation this launch (the stage went to the game's own function; m2inj returns 5). */
int one_stage_poll(int pid, uintptr_t base);
int one_stage_poll(int pid, uintptr_t base) {
    if (!g_cm_use)
        return 0;
    /* decided already: m2inj polls on while the game's registration runs (the loop, then its settle after the loop),
     * and a second pass through the cases below would count the launch again (a padding fallback twice = bad 2 = OFF) */
    if (g_cm_settled)
        return g_cm_settled;
    struct stage_shared s;
    const int rdok = rd((pid_t)pid, base + GB(STAGE_VA_SHARED), &s, sizeof(s)) == 0;
    if (!rdok || s.magic != STAGE_MAGIC) {
        /* log once. Readable with the wrong magic = something wrote over the struct after the setup (all10 to all12:
         * m2inj's own reg_shared write zeroed it). Unreadable after it was readable = the game's address space is going
         * away (crashing or exec'ing); with how far the stage had got and when. */
        if (!g_cm_lost_shared && (rdok || g_cm_seen_shared)) {
            g_cm_lost_shared = 1;
            if (rdok)
                out("code memory: +%lldms - stage_shared does not hold its magic (reads %#llx, orig %#llx, calls %llu): "
                    "it was written over after the setup\n",
                    (long long)(cm_now_ms() - g_cm_hook_ms), (unsigned long long)s.magic,
                    (unsigned long long)s.orig, (unsigned long long)s.calls);
            else
                out("code memory: +%lldms - stage_shared no longer readable (last: calls %lld state %lld); the game's "
                    "address space is going away\n",
                    (long long)(cm_now_ms() - g_cm_hook_ms), (long long)g_cm_last_calls, (long long)g_cm_last_state);
        }
        return 0;
    }
    /* per-poll trace: whenever the stage's calls or state move, so the next run shows calls 1 + state LOADING, or that
     * calls stayed 0 (the stage never ran), with the time since the GOT was pointed at it */
    g_cm_seen_shared = 1;
    if ((int64_t)s.calls != g_cm_last_calls || (int64_t)s.state != g_cm_last_state) {
        out("code memory: +%lldms - stage calls %llu state %llu (alloc rc %#x, map rc %#x, base %#llx, open %lld)\n",
            (long long)(cm_now_ms() - g_cm_hook_ms), (unsigned long long)s.calls, (unsigned long long)s.state,
            (unsigned)(uint32_t)s.alloc_rc, (unsigned)(uint32_t)s.map_rc, (unsigned long long)s.base,
            (long long)s.open_rc);
        g_cm_last_calls = (int64_t)s.calls;
        g_cm_last_state = (int64_t)s.state;
    }
    if (!g_cm_answer) {
        if (s.state != STAGE_ST_ASKED)
            return 0; /* the stage has not been called yet */
        if (g_cm_ask_ms < 0)
            g_cm_ask_ms = cm_now_ms();
        if (g_cm_test == CM_T_SILENT) { /* the payload stays silent; the stage times out on its own */
            if (s.target) {
                out("code memory: TEST silent - the stage waited and went to the game's own function; no frame "
                    "generation at this launch\n");
                codemem_bad(&g_cm_st, CM_WHY_TIMEOUT);
                one_codemem_write();
                return g_cm_settled = -1;
            }
            return 0;
        }
        cm_answer_now((pid_t)pid, base, &s);
        /* the stage looks for the answer every 1 ms, so it has often taken it before the next poll - and the launch hook
         * it jumps to bumps seen_calls, which ends m2inj's loop. m2inj then settles with one more poll (all15: no
         * second poll, no "IN USE", the module loader in the padding and the launch left in flight) */
        return 0;
    }
    switch (codemem_readback(g_cm_answer, s.target)) {
    case CM_RB_WAIT:
        return 0;
    case CM_RB_TAKEN:
        if (g_cm_fb_kind == 0) { /* in use */
            g_codemem_block = (uintptr_t)s.base;
            codemem_inflight(&g_cm_st);
            one_codemem_write();
            out("code memory: IN USE - launch hook %#llx, hook2 %#llx, module loader %#llx; the game waited %lld ms\n",
                (unsigned long long)s.base, (unsigned long long)(s.base + REG_HOOK2_OFF),
                (unsigned long long)(s.base + STG_IMG_LOADER_OFF), (long long)(cm_now_ms() - g_cm_ask_ms));
            return g_cm_settled = 1;
        }
        codemem_bad(&g_cm_st, g_cm_ans_why); /* a fallback: FG works in the padding (CM_FB_PADDING), or not at all */
        one_codemem_write();
        return g_cm_settled = g_cm_fb_kind == CM_FB_PADDING ? 1 : -1;
    case CM_RB_OTHER: /* the stage stopped waiting and took its own function while the payload decided */
        out("code memory: the stage went to the game's own function before the payload's answer was taken; no frame "
            "generation at this launch\n");
        codemem_bad(&g_cm_st, CM_WHY_TIMEOUT);
        one_codemem_write();
        return g_cm_settled = -1;
    }
    return 0;
}

/* M3B3C_PRELOADED: code memory is in use, so the module loader is already in the block (nothing is written into the
 * game's code at the world) */
int one_codemem_preloaded(void);
int one_codemem_preloaded(void) {
    return g_codemem_block != 0;
}

#if !ONE_CONTROL
/* at the world, after the module load: a good launch (the loader's thread ran from the block) or a bad one (4.1). Only
 * when code memory was in use this launch - a fallback already recorded its result at the answer. */
static void one_codemem_world(pid_t pid, uintptr_t base) {
    if (!g_cm_use)
        return;
    if (!g_codemem_block) {
        /* a fallback recorded its result at the answer. A handshake never read back to the end reached the world all
         * the same: it is not a crash, so its in-flight mark must not count against the next launch - neither good nor
         * bad, the stage's last word logged */
        if (!g_cm_settled) {
            struct stage_shared s;
            memset(&s, 0, sizeof(s));
            const int ok = rd(pid, base + GB(STAGE_VA_SHARED), &s, sizeof(s)) == 0 && s.magic == STAGE_MAGIC;
            codemem_world(&g_cm_st);
            one_codemem_write();
            out("code memory: the world was reached before the handshake was read back (answer %#llx, the stage's "
                "target %#llx%s) - the module loader ran from the padding; this launch counts neither good nor bad\n",
                (unsigned long long)g_cm_answer, (unsigned long long)s.target, ok ? "" : ", stage_shared unreadable");
        }
        return;
    }
    struct alloc_shared a;
    char why[CM_REASON_MAX];
    if (rd(pid, base + GB(VA_ALLOC_DATA), &a, sizeof(a)) != 0 || a.magic != A_MAGIC) {
        out("code memory: the module loader's shared struct could not be read at the world - this launch counts as "
            "failed\n");
        codemem_bad(&g_cm_st, "the module loader's shared struct could not be read at the world");
        one_codemem_write();
        return;
    }
    if (codemem_loader_ran(a.created, a.create_rc, a.alloc_done, why, sizeof(why))) {
        codemem_good(&g_cm_st);
        one_codemem_write();
        out("code memory: good launch (%u in a row) - PROVEN on firmware %#x\n", (unsigned)g_cm_st.good,
            (unsigned)g_cm_st.fw);
    } else {
        codemem_bad(&g_cm_st, why);
        one_codemem_write();
        out("code memory: %s - this launch counts as failed\n", why);
    }
}
#endif /* !ONE_CONTROL */
#endif /* ONE_CODEMEM_INC */
