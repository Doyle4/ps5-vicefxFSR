/* look_rows.h - the look tick's fixed facts for PPSA38500 01.002.001 (ps5-fsr4-lite THIET-KE-VICETUNER-PORT.md 3.3):
 * the site in the function that builds the game's post-effect constants, its 18 expected bytes, the two timecycle
 * arrays, the entry table, the module <-> payload handshake and the pure helpers both sides and the host test use.
 * Shared by the payload (native/one/lookhook.inc), the module (native/m3b3/lookfx.inc, menu_lk.h) and the host test
 * (native/m3b3/tests/lookfx_test.cpp). No console code.
 *
 * Taken from ViceTuner v2.3.0 (github.com/HSgod/ViceTuner, commit 3bc7287, GPL-3.0; HSgod and contributors),
 * src/vt/vt_timecycle.h / .c: the hook site 0x64b3f68, the two arrays 0xd799580 and 0xd79ac40 (+0x16c0), the 1407
 * variables, the 64-entry table {index, mode, value} with SET / MUL / ADD, and what its cave does with an entry
 * (lk_apply_entries below: the value from the first array, stored to both). Not taken: their 5-byte call into a cave
 * in the code padding and their table in the game's .bss - here a jump to the module's thunk replaces the site's three
 * whole instructions (18 bytes, measured on the eboot: no branch into them, the flags dead after them) and the table
 * lives in the module. */
#pragma once
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "tc_layout.h"  /* a variable's number and the arrays' distance in the running build */
#include "game_build.h" /* the addresses below are 01.002.001's: GB(x) is x in the running build */

#define LK_VA_SITE 0x64B3F68u   /* the first instruction after the function's prologue (eboot base 0) */
#define LK_SITE_LEN 18u         /* three whole instructions */
#define LK_VA_RESUME (LK_VA_SITE + LK_SITE_LEN) /* 0x64b3f7a: cmp byte [rip + ...], 1 (sets the flags anew) */
#define LK_VA_GUARD 0xA3E9FA8u  /* the qword the first instruction loads: the stack guard's address */
#define LK_GUARD_SLOT 0x9AC0u   /* where the third stores it: [rsp + 0x9ac0] */
#define LK_VA_UPD 0xD799580u    /* the timecycle's first float array (PostFX / update) */
#define LK_REN_OFF 0x16C0u      /* the second (render) array: the same index, 0x16c0 bytes on */
#define LK_VAR_COUNT 1407u      /* indices 0..1406 */
#define LK_MAX_ENTRIES 64u
/* the 18 bytes at the site: mov rax, [rip + 0x3f36039] ; mov rax, [rax] ; mov [rsp + 0x9ac0], rax */
static const uint8_t LK_SITE_BYTES[LK_SITE_LEN] = {0x48, 0x8B, 0x05, 0x39, 0x60, 0xF3, 0x03, 0x48, 0x8B,
                                                   0x00, 0x48, 0x89, 0x84, 0x24, 0xC0, 0x9A, 0x00, 0x00};
/* the three instructions: offsets and lengths (the thunk replays them in this order) */
#define LK_I1_OFF 0u
#define LK_I1_LEN 7u
#define LK_I2_OFF 7u
#define LK_I2_LEN 3u
#define LK_I3_OFF 10u
#define LK_I3_LEN 8u

/* ---- the table (ViceTuner's struct vt_shm_entry, 8 bytes) ---- */
enum
{
    LK_MODE_SET = 0,
    LK_MODE_MUL = 1,
    LK_MODE_ADD = 2
};
struct lk_entry
{
    uint16_t idx;
    uint16_t mode;
    float val;
};
struct lk_table
{
    uint32_t count;
    uint32_t pad;
    struct lk_entry e[LK_MAX_ENTRIES];
};
/* what ViceTuner's cave does with the table, each frame, just before the game loads the arrays into its constant
 * buffers: at most 64 entries; an index past the arrays is skipped; MUL and ADD take the first array's value; the
 * result goes to both arrays (any other mode stores the value: SET). Returns the entries applied. */
static inline uint32_t lk_apply_entries(float *upd, const struct lk_entry *e, uint32_t n)
{
    if (n > LK_MAX_ENTRIES)
        n = LK_MAX_ENTRIES;
    if (!tc_lay_known())
        return 0; /* the numbers would name other variables there */
    const uint32_t ren = tc_lay_now()->ren_off / 4u;
    uint32_t done = 0;
    for (uint32_t i = 0; i < n; i++)
    {
        if (e[i].idx >= LK_VAR_COUNT)
            continue;
        const uint32_t k = tc_var_now(e[i].idx);
        float v = e[i].val;
        if (e[i].mode == LK_MODE_MUL)
            v *= upd[k];
        else if (e[i].mode == LK_MODE_ADD)
            v += upd[k];
        upd[k] = v;
        upd[k + ren] = v;
        done++;
    }
    return done;
}

/* ---- the site, as the payload finds it ---- */
enum
{
    LK_SITE_ORIG,      /* the 18 expected bytes: the jump may go in */
    LK_SITE_OURS,      /* already this module's jump (loaded before) */
    LK_SITE_ELSEWHERE, /* a movabs r11 jump to another place (an earlier module, another tool) */
    LK_SITE_OTHER      /* anything else (another build, ViceTuner's own call): not touched */
};
static inline int lk_site_check(const uint8_t cur[LK_SITE_LEN], const uint8_t ours[LK_SITE_LEN])
{
    if (!memcmp(cur, ours, LK_SITE_LEN))
        return LK_SITE_OURS;
    if (gb_same(cur, LK_VA_SITE, LK_SITE_BYTES, LK_SITE_LEN))
        return LK_SITE_ORIG;
    if (cur[0] == 0x49 && cur[1] == 0xBB)
        return LK_SITE_ELSEWHERE;
    return LK_SITE_OTHER;
}

/* ---- the module <-> payload handshake (as the Trainer's, trainer_rows.h) ---- */
#define LK_THUNK_FILE "/data/viceFx/ps5-framegen-logs/ps5-look-thunk.txt"
#define LK_THUNK_MAGIC 0x314B4E4854544B4Cull  /* "LKTTHNK1": the 8 bytes right before lk_thunk */
#define LK_SHARED_MAGIC 0x3152485354544B4Cull /* "LKTTSHR1": the first word of the module's lk_shared */
/* lk_thunk's first 10 bytes: mov rax, [rip -> the module's word] ; mov rax, [rax]. Returns where that word is (the
 * payload reads it: it must be the game's base + GB(LK_VA_GUARD)), 0 = these are not lk_thunk's bytes */
#define LK_THUNK_HEAD_LEN 10u
static inline uint64_t lk_thunk_word(uint64_t thunk, const uint8_t head[LK_THUNK_HEAD_LEN])
{
    int32_t rel;
    memcpy(&rel, head + 3, 4);
    return head[0] == 0x48 && head[1] == 0x8B && head[2] == 0x05 && head[7] == 0x48 && head[8] == 0x8B && head[9] == 0x00
               ? thunk + 7u + (uint64_t)(int64_t)rel
               : 0;
}
/* in the module's data; the payload writes seen when it starts, then fail, or anchor once the jump is in */
struct lk_shared
{
    uint64_t magic;
    uint32_t seen;   /* the payload looked at the site this launch */
    uint32_t anchor; /* 1: the jump is in */
    uint32_t fail;   /* the payload's reason when there is none (LK_FAIL_*) */
    uint32_t pad;
};
enum
{
    LK_FAIL_NONE,
    LK_FAIL_BYTES,     /* the site's bytes are not the expected ones */
    LK_FAIL_WRITE,     /* the write into the game's code failed (put back) */
    LK_FAIL_ELSEWHERE, /* the site already jumps somewhere else */
    LK_FAIL_MODULE,    /* the module's file or marks were not found */
    LK_FAIL_BUSY       /* F8.5: the launch did not settle within TR_QUIET_WAIT_S (trainer_rows.h): no jump this launch */
};
static inline int lk_thunk_format(char *buf, size_t cap, uint64_t thunk, uint64_t shared)
{
    const int n = snprintf(buf, cap, "thunk=%#llx shared=%#llx\n", (unsigned long long)thunk, (unsigned long long)shared);
    return n > 0 && (size_t)n < cap ? n : -1;
}
/* a hex number after key ("0x..." or bare hex); 0 when not there */
static inline int lk_hex_after(const char *s, const char *key, uint64_t *v)
{
    const char *p = strstr(s, key);
    if (!p)
        return 0;
    p += strlen(key);
    if (p[0] == '0' && (p[1] == 'x' || p[1] == 'X'))
        p += 2;
    uint64_t x = 0;
    int n = 0;
    for (; n < 16; p++, n++)
    {
        const char c = *p;
        const int d = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
        if (d < 0)
            break;
        x = (x << 4) | (uint64_t)d;
    }
    *v = x;
    return n > 0;
}
static inline int lk_thunk_parse(const char *s, uint64_t *thunk, uint64_t *shared)
{
    if (!s || !lk_hex_after(s, "thunk=", thunk) || !lk_hex_after(s, "shared=", shared))
        return 0;
    const uint64_t lo = 0x10000ull, hi = 0x0000800000000000ull;
    return *thunk >= lo && *thunk < hi && *shared >= lo && *shared < hi;
}
