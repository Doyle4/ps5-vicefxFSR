/* codemem_mode.h - VI-Patch step 2: code memory's mode for a launch, the state file that carries it from launch to
 * launch, and the payload's answer to the first stage (ps5-fsr4-lite THIET-KE-VIPATCH-STEP2.md 4.1 - 4.3, with the
 * owner's choices of section 12: TRIAL first, a suspect launch in TRIAL counts as bad, two bad in a row -> OFF).
 * Pure: no process access and no file access. The payload (codemem.inc) reads and writes the file and talks to the
 * game; the host test (tests/codemem_mode_test.c) runs every rule from the file's text.
 *
 * A launch, in order:
 *   1. When the game process appears: cm_parse() of CM_STATE_PATH (a missing file is n 0), codemem_start() with this
 *      firmware and the first stage's source hash, the file written back (cm_format), codemem_mode_pick() with the off
 *      switch, codemem_mode_line() into the log. The mode is fixed for the launch.
 *   2. TRIAL / PROVEN, when the stage asks (stage_shared.state 2): codemem_answer() with exec NULL. CM_CK_EXEC = the
 *      first checks pass: kernel_mprotect(base, CM_REGION_BYTES, 7), up to CM_EXEC_TRIES x CM_EXEC_WAIT_MS with a
 *      read-back, then codemem_answer() again with the result. CM_CK_USE: hook2_addr = base + REG_HOOK2_OFF, answer =
 *      base, then codemem_readback() of the stage's target; taken = codemem_inflight() and the file written. Any
 *      failing check: codemem_fallback() for the answer, codemem_bad(why), the file written.
 *   3. At the world, after the module load: codemem_loader_ran() -> codemem_good() or codemem_bad(); the file written.
 *
 * The state file, one "key value" per line (cm_format writes it so; under 400 bytes):
 *     firmware 0x10400007      kernel_get_fw_version() of the launches counted
 *     stage 5f3a9c21e0b4d7a6   the first stage's source hash (stage_blob.h) of the launches counted
 *     good 4                   good launches since the last bad one
 *     bad 0                    bad launches in a row (since the last good one)
 *     inflight 0               1 = a launch used code memory and has not reached the game's world yet
 *     reason ...               the last bad launch's reason (kept after good launches; may be empty)
 * Blank lines and lines starting with '#' are skipped, so is a key this build does not know (a later build may add
 * one); '\r' line ends and a UTF-8 BOM are taken. Damaged = no state = TRIAL as on a new console: a file longer than
 * CM_FILE_MAX or holding a NUL; firmware, stage, good or bad missing; a key given twice; a number that does not read
 * or is out of range (good / bad up to CM_COUNT_MAX, inflight 0 or 1); a stage hash with a space or longer than
 * CM_HASH_MAX. A reason is kept on one line (control characters as spaces, none at its ends), cut to CM_REASON_MAX - 1.
 *
 * Beyond the design's text: a launch that used the block, reached the world and whose module loader did NOT run from
 * the block (codemem_loader_ran 0) is bad - otherwise a console where only the loader fails there would stay in TRIAL
 * without frame generation at every launch. codemem_world() is there for a launch that is neither (the module load
 * stopped before the loader for a reason of its own). */
#pragma once
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define CM_STATE_PATH "/data/viceFx/ps5-fg/codemem.txt"
#define CM_OFF_SWITCH "/data/viceFx/ps5-fg-codemem-off"
#define CM_ON_SWITCH "/data/viceFx/ps5-fg-codemem-on" /* 12-14: code memory is opt-in (codemem.inc) */
#define CM_IMAGE_PATH "/data/viceFx/ps5-fg/stage.img"

#define CM_FILE_MAX 1024u     /* a longer state file is damaged */
#define CM_HASH_MAX 32u       /* the stage's source hash (m2r/build.sh writes 16 hex digits) */
#define CM_REASON_MAX 160u    /* with its NUL */
#define CM_COUNT_MAX 1000000u /* good and bad stop counting here */

#define CM_REGION_BYTES UINT64_C(0x20000) /* the block: 128 KiB of direct memory, aligned to its size (2.1) */
#define CM_PROT_RWX 7
#define CM_EXEC_TRIES 50   /* kernel_mprotect can miss while the game maps memory (m3b3c F2b: 1 in 11 loads) */
#define CM_EXEC_WAIT_MS 20
#define CM_ANSWER_MAX_MS 3000 /* the payload stops trying to answer after this; the stage itself waits 5,000 ms */

/* the reason a suspect launch counts as bad (TRIAL only), and the bad launch whose stage did not take the answer */
#define CM_WHY_SUSPECT "the last launch used code memory and never reached the game's world"
#define CM_WHY_TIMEOUT "the game stopped waiting for the answer"
/* said after CM_CK_OPEN, as the module load says it (m3b3c.c, v0.5 testers on base 13.60 and 12.40) */
#define CM_HINT_OPEN                                                                                                   \
    "the game process cannot reach /data on this console. Start ShadowMount+ (or reinstall it from the payload "      \
    "manager), then launch the game again."

enum cm_mode { CM_TRIAL = 0, CM_PROVEN = 1, CM_OFF = 2 };

struct cm_state {
    int valid;                   /* 0 = no state (no file, or a damaged one) */
    uint32_t fw;                 /* firmware of the launches counted */
    char stage[CM_HASH_MAX + 1]; /* stage source hash of the launches counted */
    uint32_t good;               /* good launches since the last bad one */
    uint32_t bad;                /* bad launches in a row */
    int inflight;                /* a launch used code memory and has not reached the world yet */
    char reason[CM_REASON_MAX];  /* the last bad launch's reason */
};

static inline const char *cm_mode_name(enum cm_mode m) {
    return m == CM_PROVEN ? "PROVEN" : m == CM_OFF ? "OFF" : "TRIAL";
}

/* a reason as the file keeps it (and reads it back): one line, control characters as spaces, no space at either
 * end, cut to CM_REASON_MAX - 1 bytes. src: at most n bytes, or up to its NUL */
static inline void cm_reason_copy(char *dst, const char *src, size_t n) {
    size_t i = 0, o = 0;
    while (src && i < n && src[i] && ((unsigned char)src[i] <= 0x20 || src[i] == 0x7f))
        i++;
    for (; src && i < n && src[i] && o < CM_REASON_MAX - 1; i++) {
        const unsigned char c = (unsigned char)src[i];
        dst[o++] = c < 0x20 || c == 0x7f ? ' ' : (char)c;
    }
    while (o && dst[o - 1] == ' ')
        o--;
    dst[o] = 0;
}
/* a stage hash as the file keeps it: at most CM_HASH_MAX printable characters, none a space (others become '_');
 * no hash at all is "-" */
static inline void cm_stage_copy(char *dst, const char *src) {
    size_t i = 0;
    for (; src && src[i] && i < CM_HASH_MAX; i++) {
        const unsigned char c = (unsigned char)src[i];
        dst[i] = c > 0x20 && c < 0x7f ? (char)c : '_';
    }
    if (!i)
        dst[i++] = '-';
    dst[i] = 0;
}

/* a fresh state for this firmware and stage: nothing counted yet */
static inline void cm_state_new(struct cm_state *st, uint32_t fw, const char *stage_hash) {
    memset(st, 0, sizeof(*st));
    st->valid = 1;
    st->fw = fw;
    cm_stage_copy(st->stage, stage_hash);
}

/* ---- the file's text <-> the struct ---- */

/* [p, p + n) as a number no larger than max: decimal, or hex after "0x" */
static inline int cm_number(const char *p, size_t n, uint64_t max, uint64_t *out) {
    const int hex = n > 2 && p[0] == '0' && (p[1] == 'x' || p[1] == 'X');
    const uint64_t radix = hex ? 16 : 10;
    size_t i = hex ? 2 : 0;
    uint64_t v = 0;
    if (i >= n)
        return 0;
    for (; i < n; i++) {
        const char c = p[i];
        uint64_t d;
        if (c >= '0' && c <= '9')
            d = (uint64_t)(c - '0');
        else if (hex && c >= 'a' && c <= 'f')
            d = (uint64_t)(c - 'a' + 10);
        else if (hex && c >= 'A' && c <= 'F')
            d = (uint64_t)(c - 'A' + 10);
        else
            return 0;
        if (d > max || v > (max - d) / radix)
            return 0;
        v = v * radix + d;
    }
    *out = v;
    return 1;
}
static inline int cm_key_is(const char *k, size_t kn, const char *name) {
    return kn == strlen(name) && memcmp(k, name, kn) == 0;
}

/* the file's text -> *st. 1 = a state; 0 = no file or a damaged one: *st is cleared (valid 0) */
static inline int cm_parse(const char *text, size_t n, struct cm_state *st) {
    struct cm_state t;
    memset(&t, 0, sizeof(t));
    memset(st, 0, sizeof(*st));
    if (!text || !n || n > CM_FILE_MAX || memchr(text, 0, n))
        return 0;
    size_t p = 0;
    if (n >= 3 && (unsigned char)text[0] == 0xef && (unsigned char)text[1] == 0xbb && (unsigned char)text[2] == 0xbf)
        p = 3;
    unsigned seen = 0;
    while (p < n) {
        size_t e = p;
        while (e < n && text[e] != '\n')
            e++;
        size_t b = p, z = e;
        p = e < n ? e + 1 : n;
        while (z > b && (text[z - 1] == '\r' || text[z - 1] == ' ' || text[z - 1] == '\t'))
            z--;
        while (b < z && (text[b] == ' ' || text[b] == '\t'))
            b++;
        if (b == z || text[b] == '#')
            continue;
        size_t k = b;
        while (k < z && text[k] != ' ' && text[k] != '\t')
            k++;
        size_t v = k;
        while (v < z && (text[v] == ' ' || text[v] == '\t'))
            v++;
        const char *key = text + b, *val = text + v;
        const size_t kn = k - b, vn = z - v;
        uint64_t x = 0;
        unsigned bit;
        if (cm_key_is(key, kn, "firmware")) {
            bit = 1u;
            if (!cm_number(val, vn, UINT32_MAX, &x))
                return 0;
            t.fw = (uint32_t)x;
        } else if (cm_key_is(key, kn, "stage")) {
            bit = 2u;
            if (!vn || vn > CM_HASH_MAX)
                return 0;
            for (size_t i = 0; i < vn; i++)
                if ((unsigned char)val[i] <= 0x20 || (unsigned char)val[i] >= 0x7f)
                    return 0;
            memcpy(t.stage, val, vn);
            t.stage[vn] = 0;
        } else if (cm_key_is(key, kn, "good")) {
            bit = 4u;
            if (!cm_number(val, vn, CM_COUNT_MAX, &x))
                return 0;
            t.good = (uint32_t)x;
        } else if (cm_key_is(key, kn, "bad")) {
            bit = 8u;
            if (!cm_number(val, vn, CM_COUNT_MAX, &x))
                return 0;
            t.bad = (uint32_t)x;
        } else if (cm_key_is(key, kn, "inflight")) {
            bit = 16u;
            if (!cm_number(val, vn, 1, &x))
                return 0;
            t.inflight = (int)x;
        } else if (cm_key_is(key, kn, "reason")) {
            bit = 32u;
            cm_reason_copy(t.reason, val, vn);
        } else {
            continue; /* a key a later build added */
        }
        if (seen & bit)
            return 0;
        seen |= bit;
    }
    if ((seen & 15u) != 15u)
        return 0;
    t.valid = 1;
    *st = t;
    return 1;
}

/* *st -> the file's text in buf. Returns its length; 0 when there is no state or it does not fit (buf then empty) */
static inline size_t cm_format(const struct cm_state *st, char *buf, size_t cap) {
    if (!buf || !cap)
        return 0;
    buf[0] = 0;
    if (!st->valid)
        return 0;
    char stage[CM_HASH_MAX + 1], reason[CM_REASON_MAX];
    cm_stage_copy(stage, st->stage);
    cm_reason_copy(reason, st->reason, sizeof(reason));
    const int w = snprintf(buf, cap,
                           "# ps5-fg code memory (VI-Patch step 2): the launches counted on this console. Delete this "
                           "file to start again with a trial launch.\n"
                           "firmware %#x\nstage %s\ngood %u\nbad %u\ninflight %d\nreason%s%s\n",
                           (unsigned)st->fw, stage, (unsigned)st->good, (unsigned)st->bad, st->inflight ? 1 : 0,
                           reason[0] ? " " : "", reason);
    if (w < 0 || (size_t)w >= cap) {
        buf[0] = 0;
        return 0;
    }
    return (size_t)w;
}

/* ---- launch results (4.1) ---- */

/* the mode the counters alone give: two bad in a row OFF; one good or more and none bad since PROVEN; else TRIAL */
static inline enum cm_mode cm_counts_mode(const struct cm_state *st) {
    if (st->bad >= 2)
        return CM_OFF;
    if (st->good >= 1 && st->bad == 0)
        return CM_PROVEN;
    return CM_TRIAL;
}
/* a good launch: the block was used and the module loader's thread ran from it. PROVEN from the next launch */
static inline void codemem_good(struct cm_state *st) {
    if (st->good < CM_COUNT_MAX)
        st->good++;
    st->bad = 0;
    st->inflight = 0;
}
/* a bad launch, with its reason: the answer was not the block, or the stage did not take it, or (codemem_start) a
 * suspect launch in TRIAL. PROVEN + one bad = TRIAL; two in a row = OFF */
static inline void codemem_bad(struct cm_state *st, const char *why) {
    if (st->bad < CM_COUNT_MAX)
        st->bad++;
    st->good = 0;
    st->inflight = 0;
    cm_reason_copy(st->reason, why, CM_REASON_MAX);
}
/* the block is in use at this launch (the stage took the answer): the mark a launch that never reaches the world
 * leaves behind */
static inline void codemem_inflight(struct cm_state *st) {
    st->inflight = 1;
}
/* the world was reached and the launch is neither good nor bad (the module load stopped for a reason of its own) */
static inline void codemem_world(struct cm_state *st) {
    st->inflight = 0;
}

enum {
    CM_START_SAME = 0, /* the state goes on as it was */
    CM_START_NEW,      /* no state (no file, or a damaged one): a fresh one */
    CM_START_FW,       /* counted on another firmware: a fresh one */
    CM_START_STAGE,    /* counted with another first stage: a fresh one */
    CM_START_SUSPECT,  /* the last launch left its in-flight mark in TRIAL: counted as bad (CM_WHY_SUSPECT) */
    CM_START_DROPPED   /* the last launch left its in-flight mark in PROVEN: dropped (the player closed the game) */
};
/* at the start of a launch, before the mode is picked: a state of another firmware or first stage (or none) starts
 * afresh; an in-flight mark the last launch left is a suspect launch. Returns CM_START_*. Calling it twice changes
 * nothing more. */
static inline int codemem_start(struct cm_state *st, uint32_t fw, const char *stage_hash) {
    char h[CM_HASH_MAX + 1];
    cm_stage_copy(h, stage_hash);
    int ev = CM_START_SAME;
    if (!st->valid)
        ev = CM_START_NEW;
    else if (st->fw != fw)
        ev = CM_START_FW;
    else if (strcmp(st->stage, h) != 0)
        ev = CM_START_STAGE;
    if (ev != CM_START_SAME) {
        cm_state_new(st, fw, h);
        return ev;
    }
    if (st->inflight) {
        if (cm_counts_mode(st) == CM_TRIAL) {
            codemem_bad(st, CM_WHY_SUSPECT);
            return CM_START_SUSPECT;
        }
        st->inflight = 0;
        return CM_START_DROPPED;
    }
    return CM_START_SAME;
}
/* this launch's mode, from the state as read (or after codemem_start: the same answer), this firmware, the first
 * stage's source hash and whether CM_OFF_SWITCH is there. The state is not changed. */
static inline enum cm_mode codemem_mode_pick(const struct cm_state *st, uint32_t fw, const char *stage_hash,
                                             int off_switch) {
    struct cm_state t = *st;
    (void)codemem_start(&t, fw, stage_hash);
    if (off_switch)
        return CM_OFF;
    return cm_counts_mode(&t);
}
/* the log's mode line (4.3, no '\n'), from the state after codemem_start. Returns its length */
static inline size_t codemem_mode_line(const struct cm_state *st, enum cm_mode m, int off_switch, char *buf,
                                       size_t n) {
    int w;
    if (m == CM_OFF && off_switch)
        w = snprintf(buf, n,
                     "code memory: mode OFF (" CM_OFF_SWITCH " is there) - everything goes into the code padding as "
                     "before");
    else if (m == CM_OFF)
        w = snprintf(buf, n,
                     "code memory: mode OFF (%u launches failed%s%s) - everything goes into the code padding as "
                     "before. Delete " CM_STATE_PATH " to try again",
                     (unsigned)st->bad, st->reason[0] ? ": " : "", st->reason);
    else if (m == CM_PROVEN)
        w = snprintf(buf, n,
                     "code memory: mode PROVEN (firmware %#x, %u good launch%s) - the launch hook and the module "
                     "loader go into mapped memory",
                     (unsigned)st->fw, (unsigned)st->good, st->good == 1 ? "" : "es");
    else if (st->bad)
        w = snprintf(buf, n,
                     "code memory: mode TRIAL (firmware %#x, stage %s: the last launch failed: %s) - patches get step "
                     "1's room at this launch",
                     (unsigned)st->fw, st->stage, st->reason[0] ? st->reason : "no reason kept");
    else
        w = snprintf(buf, n,
                     "code memory: mode TRIAL (firmware %#x, stage %s: not proven on this console yet) - patches get "
                     "step 1's room at this launch",
                     (unsigned)st->fw, st->stage);
    if (w < 0)
        return 0;
    return (size_t)w < n ? (size_t)w : (n ? n - 1 : 0);
}

/* ---- the answer (4.2) ---- */

struct cm_asked { /* the stage's results (stage_shared), read by the payload once state is 2 */
    int64_t alloc_rc, map_rc, open_rc;
    uint64_t phys, base, got, sum;
};
struct cm_expect {             /* the payload's side */
    uint64_t image_bytes, sum; /* the image it wrote (stage_image.h) */
    uint64_t eboot_base, eboot_size;
};
struct cm_exec {  /* the payload's attempt to make the block executable */
    int rc;       /* the last kernel_mprotect(base, CM_REGION_BYTES, 7) */
    int readback; /* the last kernel_get_vmem_protection (-1 = none) */
    int tries;    /* attempts made (0: not tried, e.g. the "exec" test switch) */
};
enum cm_check {
    CM_CK_USE = 0, /* every check passed: continue in the block */
    CM_CK_EXEC,    /* the stage's results pass: make the block executable, then ask again with the result */
    CM_CK_MAP,     /* the fallback from here on */
    CM_CK_OPEN,
    CM_CK_SHORT,
    CM_CK_SUM,
    CM_CK_NOEXEC
};
static inline int codemem_check_failed(enum cm_check c) {
    return c >= CM_CK_MAP;
}
/* as m3b3c's module region: kernel_mprotect 0, and the protection read back has all of read, write and execute */
static inline int codemem_exec_ok(const struct cm_exec *e) {
    return e->rc == 0 && e->readback >= 0 && (e->readback & CM_PROT_RWX) == CM_PROT_RWX;
}
/* 4.2's checks in order. exec NULL: the block is not executable yet (CM_CK_EXEC when all else passes). A failing
 * check writes its reason into why (4.2's table) */
static inline enum cm_check codemem_answer(const struct cm_asked *a, const struct cm_expect *x, const struct cm_exec *e,
                                           char *why, size_t n) {
    if (n)
        why[0] = 0;
    const uint64_t b = a->base, end = b + CM_REGION_BYTES;
    const uint64_t eb = x->eboot_base, ee = x->eboot_base + x->eboot_size;
    const int placed = b && !(b & (CM_REGION_BYTES - 1)) && end > b && (end <= eb || b >= ee);
    if (a->alloc_rc || a->map_rc) {
        snprintf(why, n, "the game could not map it (alloc rc %#x, map rc %#x)", (unsigned)(uint32_t)a->alloc_rc,
                 (unsigned)(uint32_t)a->map_rc);
        return CM_CK_MAP;
    }
    if (!placed) {
        snprintf(why, n, "the game could not map it (alloc rc 0, map rc 0, block at %#llx)", (unsigned long long)b);
        return CM_CK_MAP;
    }
    if (a->open_rc < 0) {
        snprintf(why, n, "the game could not open " CM_IMAGE_PATH);
        return CM_CK_OPEN;
    }
    if (a->got != x->image_bytes) {
        snprintf(why, n, "the game read %llu of %llu bytes", (unsigned long long)a->got,
                 (unsigned long long)x->image_bytes);
        return CM_CK_SHORT;
    }
    if (a->sum != x->sum) {
        snprintf(why, n, "the bytes differ");
        return CM_CK_SUM;
    }
    if (!e)
        return CM_CK_EXEC;
    if (!codemem_exec_ok(e)) {
        snprintf(why, n, "it could not be made executable (%d tr%s, read back %d)", e->tries,
                 e->tries == 1 ? "y" : "ies", e->readback);
        return CM_CK_NOEXEC;
    }
    return CM_CK_USE;
}
/* what the log adds after a failing check's reason ("" when nothing) */
static inline const char *codemem_hint(enum cm_check c) {
    return c == CM_CK_OPEN ? CM_HINT_OPEN : "";
}

/* after the answer: the stage writes target itself. 0 = not yet (read again); the answer = taken; anything else = the
 * stage stopped waiting and went on (the game's own function): no frame generation at this launch, CM_WHY_TIMEOUT */
enum cm_readback { CM_RB_WAIT = 0, CM_RB_TAKEN, CM_RB_OTHER };
static inline enum cm_readback codemem_readback(uint64_t answer, uint64_t target) {
    return !target ? CM_RB_WAIT : target == answer ? CM_RB_TAKEN : CM_RB_OTHER;
}

/* the fallback: the launch hook and the module loader fit in the padding by step 1's rule (always in TRIAL) -> answer
 * the launch hook's padding place; they do not (possible in PROVEN only) -> answer the game's own function. */
enum cm_fallback { CM_FB_PADDING = 1, CM_FB_GAME = 2 };
static inline enum cm_fallback codemem_fallback(int fits, uint64_t padding_place, uint64_t orig, uint64_t *answer) {
    if (fits && padding_place) {
        *answer = padding_place;
        return CM_FB_PADDING;
    }
    *answer = orig;
    return CM_FB_GAME;
}
/* the fallback's log line (4.3, no '\n'); padding_va is the launch hook's padding place, eboot-relative */
static inline size_t codemem_fallback_line(enum cm_fallback fb, const char *why, uint32_t padding_va, char *buf,
                                           size_t n) {
    int w;
    if (fb == CM_FB_PADDING)
        w = snprintf(buf, n,
                     "code memory: NOT USED at this launch: %s. The launch hook went into the code padding at %#x as "
                     "before; frame generation starts normally",
                     why, (unsigned)padding_va);
    else
        w = snprintf(buf, n,
                     "code memory: NOT USED at this launch: %s, and the code padding has no room for the launch hook "
                     "beside your patches: the game runs WITHOUT frame generation at this launch. The next launch uses "
                     "the old placement and skips the patches that do not fit",
                     why);
    if (w < 0)
        return 0;
    return (size_t)w < n ? (size_t)w : (n ? n - 1 : 0);
}

/* a good launch (4.1): the module loader's thread ran from the block (alloc_shared created, create_rc 0,
 * alloc_done). 1 = good; 0 = bad, with its reason in why */
static inline int codemem_loader_ran(uint64_t created, int64_t create_rc, uint64_t alloc_done, char *why, size_t n) {
    if (n)
        why[0] = 0;
    if (created && create_rc == 0 && alloc_done)
        return 1;
    snprintf(why, n, "the module loader did not run from code memory (created %llu, rc %#x, alloc done %llu)",
             (unsigned long long)created, (unsigned)(uint32_t)create_rc, (unsigned long long)alloc_done);
    return 0;
}
