/* stab_rows.h - the settings tab's fixed facts for PPSA38500 01.002.001 (ps5-fsr4-lite THIET-KE-SETTINGS-TAB-PS5.md 4):
 * the four sites (the tab list, collect, visit, the text lookup), their expected bytes and the extra bytes that pin the
 * build, the module's marks, the shared words, the module <-> payload handshake, and the install itself over an I/O
 * table (read, write, sleep, log), so the host test drives it with fake memory. Shared by the payload
 * (native/one/stabhook.inc), the module (native/m3b3/stab.inc) and the host tests. No console code.
 *
 * The way is .3's (larp, settings_tab.rs: add_tab / collect / visit / text), found again in the PS5 eboot (the RE notes
 * stab-re-ps5-1217.md). The install order is text, visit, collect, tab: each alone is harmless, only the tab makes
 * anything visible, and it goes in last. A site that holds other bytes means nothing is written at all. */
#pragma once
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "game_build.h" /* the addresses below are 01.002.001's: GB(x) is x in the running build */
#include "trainer_rows.h" /* tr_detour_bytes, tr_detour_steps: the jump and its three writes */

/* ---- the sites (eboot addresses, base 0) ---- */
#define STAB_VA_TAB0 0x51D207Eu    /* the tab list builder: Control scheme's block (VI-Patch's site too) */
#define STAB_VA_TAB1 0x51D210Fu    /* ... the next block: ours after Control scheme when the first is taken */
#define STAB_VA_COLLECT 0x52BEE60u /* collect(menu, page): the page BY VALUE */
#define STAB_VA_VISIT 0x52C0010u   /* visit(visitor, member *) -> u8 */
#define STAB_VA_TEXT_FN 0x1F6B340u /* the text lookup's entry (gfxtab's gx jumps from here when it is on) */
#define STAB_VA_TEXT 0x1F6B348u    /* our site: after its first 8 bytes, so it chains after gfxtab */
#define STAB_TAB_LEN 13u
#define STAB_ENTRY_LEN 13u /* collect, visit: push rbp .. push rbx */
#define STAB_TEXT_LEN 15u
#define STAB_COL_SUB_LEN 7u /* sub rsp, 0x218 after collect's 13 */
#define STAB_VIS_SUB_LEN 4u /* sub rsp, 0x18 after visit's 13 */
#define STAB_TXT_AFTER_LEN 3u
#define STAB_VA_TEXT_VT 0xA3B7D20u    /* the text class's table (gfxtab's GX_VT) */
#define STAB_VA_TEXT_VT0 0x8BCDBA0u   /* its first slot (GX_VT_FIRST) */
#define STAB_VA_TEXT_VT2 0x8BCDBE0u   /* its third, the text (GX_VT_TEXT) */

/* mov rax, [r13] ; mov rdi, r13 ; call [rax + 0x80] - every tab block starts so */
static const uint8_t STAB_TAB_BYTES[STAB_TAB_LEN] = {0x49, 0x8B, 0x45, 0x00, 0x4C, 0x89, 0xEF,
                                                     0xFF, 0x90, 0x80, 0x00, 0x00, 0x00};
/* push rbp ; mov rbp, rsp ; push r15 ; push r14 ; push r13 ; push r12 ; push rbx */
static const uint8_t STAB_ENTRY_BYTES[STAB_ENTRY_LEN] = {0x55, 0x48, 0x89, 0xE5, 0x41, 0x57, 0x41,
                                                         0x56, 0x41, 0x55, 0x41, 0x54, 0x53};
static const uint8_t STAB_COL_SUB[STAB_COL_SUB_LEN] = {0x48, 0x81, 0xEC, 0x18, 0x02, 0x00, 0x00};
static const uint8_t STAB_VIS_SUB[STAB_VIS_SUB_LEN] = {0x48, 0x83, 0xEC, 0x18};
/* push r13 ; push r12 ; push rbx ; sub rsp, 0x48 ; mov r15, rcx ; mov r14, rdi */
static const uint8_t STAB_TEXT_BYTES[STAB_TEXT_LEN] = {0x41, 0x55, 0x41, 0x54, 0x53, 0x48, 0x83, 0xEC,
                                                       0x48, 0x49, 0x89, 0xCF, 0x49, 0x89, 0xFE};
/* the lookup's first 8 bytes: the original, or gfxtab's jmp gx + three nops */
static const uint8_t STAB_TEXT_FN_ORIG[8] = {0x55, 0x48, 0x89, 0xE5, 0x41, 0x57, 0x41, 0x56};
static const uint8_t STAB_TXT_AFTER[STAB_TXT_AFTER_LEN] = {0x89, 0x75, 0xD0}; /* mov [rbp - 0x30], esi */

/* ---- the hooks, in install order ---- */
enum
{
    STAB_H_TEXT,
    STAB_H_VISIT,
    STAB_H_COLLECT,
    STAB_H_TAB,
    STAB_NH
};
static const char *const STAB_H_NAMES[STAB_NH] = {"text", "visit", "collect", "tab"};
#define STAB_IN_ALL 0xFu
#define STAB_IN_PROBE ((1u << STAB_H_VISIT) | (1u << STAB_H_COLLECT)) /* mode 3 */

/* ---- the module's marks: 8 bytes right before each entry, and its first 6 bytes mov r11d, tag ---- */
#define STAB_MAGIC_TXT 0x3154585442415453ull /* "STABTXT1" */
#define STAB_MAGIC_VIS 0x3153495642415453ull /* "STABVIS1" */
#define STAB_MAGIC_COL 0x314C4F4342415453ull /* "STABCOL1" */
#define STAB_MAGIC_TAB 0x3142415442415453ull /* "STABTAB1" */
#define STAB_SHARED_MAGIC 0x3152485342415453ull /* "STABSHR1" */
#define STAB_TAG_TXT 0x31545854u /* "TXT1" */
#define STAB_TAG_VIS 0x31534956u /* "VIS1" */
#define STAB_TAG_COL 0x314C4F43u /* "COL1" */
#define STAB_TAG_TAB 0x31424154u /* "TAB1" */
#define STAB_HEAD_LEN 6u
static const uint64_t STAB_MAGICS[STAB_NH] = {STAB_MAGIC_TXT, STAB_MAGIC_VIS, STAB_MAGIC_COL, STAB_MAGIC_TAB};
static const uint32_t STAB_TAGS[STAB_NH] = {STAB_TAG_TXT, STAB_TAG_VIS, STAB_TAG_COL, STAB_TAG_TAB};
static inline void stab_head(uint8_t out[STAB_HEAD_LEN], uint32_t tag)
{
    out[0] = 0x41, out[1] = 0xBB;
    memcpy(out + 2, &tag, 4);
}

/* ---- the shared words: in the module's data (aligned 64); the payload writes all but magic ---- */
struct stab_shared
{
    uint64_t magic;      /* STAB_SHARED_MAGIC */
    uint64_t tab_resume; /* base + the chosen tab site + 13: written and read back before the tab's jump */
    uint32_t seen;       /* 1: the payload looked this launch */
    uint32_t mode;       /* the switch as the payload read it (1, 2, 3) */
    uint32_t in;         /* bits 1 << STAB_H_*: the jumps that are in */
    uint32_t ready;      /* 1: everything this mode wants is in (written last) */
    uint32_t fail;       /* STAB_FAIL_* */
    uint32_t fail_site;  /* STAB_H_* */
    uint32_t tab_site;   /* 0: STAB_VA_TAB0, 1: STAB_VA_TAB1 */
    uint32_t pad;
};
enum
{
    STAB_FAIL_NONE,
    STAB_FAIL_MODULE,    /* the module's file or marks were not found */
    STAB_FAIL_BYTES,     /* a site's bytes, or an extra check, are not the expected ones */
    STAB_FAIL_ELSEWHERE, /* a site already jumps to another place */
    STAB_FAIL_WRITE,     /* a write failed: what this call wrote is put back */
    STAB_FAIL_BACKOUT    /* ... and a put-back failed too */
};
static const char *const STAB_FAIL_NAMES[] = {"none", "module", "bytes", "elsewhere", "write", "back-out"};

/* ---- the switch /data/viceFx/ps5-fg-stab: absent / 0 off, 1 on, 2 on + dump logs, 3 probe (visit, collect; no tab) ---- */
#define STAB_SWITCH_FILE "/data/viceFx/ps5-fg-stab"
enum
{
    STAB_MODE_OFF,
    STAB_MODE_ON,
    STAB_MODE_DUMP,
    STAB_MODE_PROBE
};
/* the switch file's text -> its mode (an empty file is 1, as the other switches; a value we do not know is off) */
static inline uint32_t stab_mode_parse(const char *t, size_t n)
{
    size_t i = 0;
    while (i < n && (t[i] == ' ' || t[i] == '\t' || t[i] == '\r' || t[i] == '\n'))
        i++;
    if (i == n)
        return STAB_MODE_ON;
    const char c = t[i];
    return c >= '1' && c <= '3' ? (uint32_t)(c - '0') : (uint32_t)STAB_MODE_OFF;
}
static inline uint32_t stab_mode_wants(uint32_t mode)
{
    return mode == STAB_MODE_PROBE ? STAB_IN_PROBE : mode == STAB_MODE_ON || mode == STAB_MODE_DUMP ? STAB_IN_ALL : 0u;
}

/* ---- the handshake file: the module writes it at its first poll ---- */
#define STAB_THUNK_FILE "/data/viceFx/ps5-framegen-logs/ps5-stab-thunk.txt"
struct stab_addrs
{
    uint64_t entry[STAB_NH]; /* in STAB_H_* order */
    uint64_t shared;
};
static inline int stab_thunk_format(char *buf, size_t cap, const struct stab_addrs *a)
{
    const int n = snprintf(buf, cap, "text=%#llx visit=%#llx collect=%#llx tab=%#llx shared=%#llx\n",
                           (unsigned long long)a->entry[STAB_H_TEXT], (unsigned long long)a->entry[STAB_H_VISIT],
                           (unsigned long long)a->entry[STAB_H_COLLECT], (unsigned long long)a->entry[STAB_H_TAB],
                           (unsigned long long)a->shared);
    return n > 0 && (size_t)n < cap ? n : -1;
}
static inline int stab_hex_after(const char *s, const char *key, uint64_t *v)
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
        const int d = c >= '0' && c <= '9'   ? c - '0'
                      : c >= 'a' && c <= 'f' ? c - 'a' + 10
                      : c >= 'A' && c <= 'F' ? c - 'A' + 10
                                             : -1;
        if (d < 0)
            break;
        x = (x << 4) | (uint64_t)d;
    }
    *v = x;
    return n > 0;
}
static inline int stab_thunk_parse(const char *s, struct stab_addrs *a)
{
    static const char *const KEYS[STAB_NH] = {"text=", "visit=", "collect=", "tab="};
    if (!s)
        return 0;
    const uint64_t lo = 0x10000ull, hi = 0x0000800000000000ull;
    for (int i = 0; i < (int)STAB_NH; i++)
        if (!stab_hex_after(s, KEYS[i], &a->entry[i]) || a->entry[i] < lo || a->entry[i] >= hi)
            return 0;
    return stab_hex_after(s, "shared=", &a->shared) && a->shared >= lo && a->shared < hi;
}

/* ---- a site: what it holds ---- */
enum
{
    STAB_SITE_ORIG,      /* the expected bytes: the jump may go in */
    STAB_SITE_OURS,      /* already the jump to this module's entry (the payload sent again in the same game) */
    STAB_SITE_ELSEWHERE, /* a movabs r11 jump to another place */
    STAB_SITE_OTHER      /* anything else */
};
static inline int stab_site_check(const uint8_t *cur, const uint8_t *orig, const uint8_t *ours, size_t len)
{
    if (!memcmp(cur, ours, len))
        return STAB_SITE_OURS;
    if (!memcmp(cur, orig, len))
        return STAB_SITE_ORIG;
    if (cur[0] == 0x49 && cur[1] == 0xBB && cur[10] == 0x41 && cur[11] == 0xFF && cur[12] == 0xE3)
        return STAB_SITE_ELSEWHERE;
    return STAB_SITE_OTHER;
}
static inline uint32_t stab_site_len(int h)
{
    return h == STAB_H_TEXT ? STAB_TEXT_LEN : h == STAB_H_TAB ? STAB_TAB_LEN : STAB_ENTRY_LEN;
}
static inline const uint8_t *stab_site_orig(int h)
{
    return h == STAB_H_TEXT ? STAB_TEXT_BYTES : h == STAB_H_TAB ? STAB_TAB_BYTES : STAB_ENTRY_BYTES;
}
static inline uint32_t stab_site_va(int h, uint32_t tab_site)
{
    return h == STAB_H_TEXT      ? STAB_VA_TEXT
           : h == STAB_H_VISIT   ? STAB_VA_VISIT
           : h == STAB_H_COLLECT ? STAB_VA_COLLECT
                                 : (tab_site ? STAB_VA_TAB1 : STAB_VA_TAB0);
}

/* ---- the install, over an I/O table ---- */
struct stab_io
{
    void *ctx;
    int (*rd)(void *ctx, uint64_t at, void *dst, size_t n);       /* 0: read */
    int (*wr)(void *ctx, uint64_t at, const void *src, size_t n); /* 0: written and read back */
    void (*sleep_ms)(void *ctx, unsigned ms);
    void (*log)(void *ctx, const char *line);
};
struct stab_result
{
    uint32_t in, ready, fail, fail_site, tab_site, wrote; /* wrote: the jumps this call put in */
};
static inline void stab_logf(const struct stab_io *io, const char *fmt, ...) __attribute__((format(printf, 2, 3)));
static inline void stab_logf(const struct stab_io *io, const char *fmt, ...)
{
    char line[320];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(line, sizeof(line), fmt, ap);
    va_end(ap);
    if (io->log)
        io->log(io->ctx, line);
}
static inline void stab_hexs(char *s, size_t cap, const uint8_t *b, size_t n)
{
    size_t k = 0;
    s[0] = 0;
    for (size_t i = 0; i < n && k + 4 < cap; i++)
        k += (size_t)snprintf(s + k, cap - k, "%s%02x", i ? " " : "", b[i]);
}
static inline int stab_wr32(const struct stab_io *io, uint64_t shared, size_t off, uint32_t v)
{
    return io->wr(io->ctx, shared + off, &v, 4);
}
/* the three writes of tr_detour_steps (EB FE over the first two bytes as the first 8; 50 ms; bytes 2..; the first 8),
 * from what the site holds now (cur) to what it should hold (want). 0 done; -1 the first failed (nothing changed);
 * -2 a later one failed (want's opposite put back: cur again, best effort; -3 when that failed too) */
static inline int stab_write3(const struct stab_io *io, uint64_t at, const uint8_t *cur, const uint8_t *want, size_t len)
{
    struct tr_wstep st[3];
    if (tr_detour_steps(cur, want, len, st) != 0)
        return -1;
    if (io->wr(io->ctx, at + st[0].off, st[0].b, st[0].len) != 0)
        return -1;
    io->sleep_ms(io->ctx, 50);
    if (io->wr(io->ctx, at + st[1].off, st[1].b, st[1].len) != 0 || io->wr(io->ctx, at + st[2].off, st[2].b, st[2].len) != 0)
    {
        const int a = io->wr(io->ctx, at + 2, cur + 2, len - 2), b = io->wr(io->ctx, at, cur, 8);
        return a == 0 && b == 0 ? -2 : -3;
    }
    uint8_t back[32];
    if (io->rd(io->ctx, at, back, len) != 0 || memcmp(back, want, len) != 0)
    {
        const int a = io->wr(io->ctx, at + 2, cur + 2, len - 2), b = io->wr(io->ctx, at, cur, 8);
        return a == 0 && b == 0 ? -2 : -3;
    }
    return 0;
}
static inline void stab_fail(const struct stab_io *io, uint64_t shared, struct stab_result *r, uint32_t fail, int h)
{
    r->fail = fail, r->fail_site = (uint32_t)(h < 0 ? 0 : h);
    (void)stab_wr32(io, shared, offsetof(struct stab_shared, fail), r->fail);
    (void)stab_wr32(io, shared, offsetof(struct stab_shared, fail_site), r->fail_site);
}

/* The whole install for a game at base, the module's entries and shared words at a, the switch's mode. Logs one line a
 * step, as the payload's other installs ("settings tab: ..."). Returns r->ready. */
static inline uint32_t stab_install_run(const struct stab_io *io, uint64_t base, const struct stab_addrs *a,
                                        uint32_t mode, struct stab_result *r)
{
    memset(r, 0, sizeof(*r));
    const uint32_t want = stab_mode_wants(mode);
    char hex[96];
    if (!want)
        return 0;
    /* 1. the module's marks */
    uint64_t mk = 0;
    for (int h = 0; h < (int)STAB_NH; h++)
    {
        uint8_t head[STAB_HEAD_LEN], wh[STAB_HEAD_LEN];
        stab_head(wh, STAB_TAGS[h]);
        if (io->rd(io->ctx, a->entry[h] - 8, &mk, 8) != 0 || mk != STAB_MAGICS[h] ||
            io->rd(io->ctx, a->entry[h], head, sizeof(head)) != 0 || memcmp(head, wh, sizeof(head)) != 0)
        {
            stab_logf(io, "settings tab: the %s entry %#llx has not the module's marks: not installed\n", STAB_H_NAMES[h],
                      (unsigned long long)a->entry[h]);
            r->fail = STAB_FAIL_MODULE, r->fail_site = (uint32_t)h;
            return 0;
        }
    }
    if (io->rd(io->ctx, a->shared, &mk, 8) != 0 || mk != STAB_SHARED_MAGIC)
    {
        stab_logf(io, "settings tab: the shared words %#llx have not the module's mark: not installed\n",
                  (unsigned long long)a->shared);
        r->fail = STAB_FAIL_MODULE;
        return 0;
    }
    if (stab_wr32(io, a->shared, offsetof(struct stab_shared, seen), 1) != 0 ||
        stab_wr32(io, a->shared, offsetof(struct stab_shared, mode), mode) != 0)
    {
        stab_logf(io, "settings tab: the module's shared words could not be written: not installed\n");
        r->fail = STAB_FAIL_MODULE;
        return 0;
    }
    /* 2. read everything first: the plan */
    uint8_t cur[STAB_NH][16], jump[STAB_NH][16];
    int st[STAB_NH];
    uint32_t tab_site = 0;
    for (int h = 0; h < (int)STAB_NH; h++)
    {
        st[h] = -1;
        if (!(want & (1u << h)))
            continue;
        const uint32_t len = stab_site_len(h);
        (void)tr_detour_bytes(jump[h], len, a->entry[h]);
        if (h == STAB_H_TAB)
        {
            uint8_t t0[16], t1[16];
            if (io->rd(io->ctx, base + GB(STAB_VA_TAB0), t0, len) != 0 || io->rd(io->ctx, base + GB(STAB_VA_TAB1), t1, len) != 0)
            {
                stab_logf(io, "settings tab: the tab blocks could not be read: not installed\n");
                stab_fail(io, a->shared, r, STAB_FAIL_BYTES, h);
                return 0;
            }
            const int c0 = stab_site_check(t0, STAB_TAB_BYTES, jump[h], len);
            const int c1 = stab_site_check(t1, STAB_TAB_BYTES, jump[h], len);
            if (c1 == STAB_SITE_OURS || ((c0 == STAB_SITE_OTHER || c0 == STAB_SITE_ELSEWHERE) && c1 == STAB_SITE_ORIG))
            {
                tab_site = 1, st[h] = c1, memcpy(cur[h], t1, len);
                if (c1 == STAB_SITE_ORIG)
                {
                    stab_hexs(hex, sizeof(hex), t0, len);
                    stab_logf(io, "settings tab: %#x holds %s (another mod's tab, VI-Patch): ours goes after Control "
                              "scheme (%#x)\n", STAB_VA_TAB0, hex, STAB_VA_TAB1);
                }
            }
            else if (c0 == STAB_SITE_ORIG || c0 == STAB_SITE_OURS)
                tab_site = 0, st[h] = c0, memcpy(cur[h], t0, len);
            else
            {
                stab_hexs(hex, sizeof(hex), t0, len);
                stab_logf(io, "settings tab: tab at %#x holds %s and %#x is taken too: not installed\n", STAB_VA_TAB0, hex,
                          STAB_VA_TAB1);
                stab_fail(io, a->shared, r, c0 == STAB_SITE_ELSEWHERE ? STAB_FAIL_ELSEWHERE : STAB_FAIL_BYTES, h);
                return 0;
            }
            continue;
        }
        const uint32_t va = stab_site_va(h, 0);
        if (io->rd(io->ctx, base + GB(va), cur[h], len) != 0)
        {
            stab_logf(io, "settings tab: %s at %#x could not be read: not installed\n", STAB_H_NAMES[h], va);
            stab_fail(io, a->shared, r, STAB_FAIL_BYTES, h);
            return 0;
        }
        st[h] = stab_site_check(cur[h], stab_site_orig(h), jump[h], len);
        if (st[h] != STAB_SITE_ORIG && st[h] != STAB_SITE_OURS)
        {
            stab_hexs(hex, sizeof(hex), cur[h], len);
            stab_logf(io, "settings tab: %s at %#x holds %s, not the expected %u bytes%s: not installed\n",
                      STAB_H_NAMES[h], va, hex, len,
                      st[h] == STAB_SITE_ELSEWHERE ? "; a jump to another place" : "");
            stab_fail(io, a->shared, r, st[h] == STAB_SITE_ELSEWHERE ? STAB_FAIL_ELSEWHERE : STAB_FAIL_BYTES, h);
            return 0;
        }
        /* the extra bytes that pin the build */
        uint8_t x[16];
        int ok = 1;
        if (h == STAB_H_COLLECT)
            ok = io->rd(io->ctx, base + GB(va) + len, x, STAB_COL_SUB_LEN) == 0 && !memcmp(x, STAB_COL_SUB, STAB_COL_SUB_LEN);
        else if (h == STAB_H_VISIT)
            ok = io->rd(io->ctx, base + GB(va) + len, x, STAB_VIS_SUB_LEN) == 0 && !memcmp(x, STAB_VIS_SUB, STAB_VIS_SUB_LEN);
        else if (h == STAB_H_TEXT)
        {
            uint64_t vt[3];
            ok = io->rd(io->ctx, base + GB(STAB_VA_TEXT_FN), x, 8) == 0 &&
                 (!memcmp(x, STAB_TEXT_FN_ORIG, 8) || (x[0] == 0xE9 && x[5] == 0x90 && x[6] == 0x90 && x[7] == 0x90)) &&
                 io->rd(io->ctx, base + GB(va) + len, x + 8, STAB_TXT_AFTER_LEN) == 0 &&
                 !memcmp(x + 8, STAB_TXT_AFTER, STAB_TXT_AFTER_LEN) &&
                 io->rd(io->ctx, base + GB(STAB_VA_TEXT_VT), vt, sizeof(vt)) == 0 && vt[0] == base + GB(STAB_VA_TEXT_VT0) &&
                 vt[2] == base + GB(STAB_VA_TEXT_VT2);
        }
        if (!ok)
        {
            stab_logf(io, "settings tab: the bytes around %s at %#x are not this game build's: not installed\n",
                      STAB_H_NAMES[h], va);
            stab_fail(io, a->shared, r, STAB_FAIL_BYTES, h);
            return 0;
        }
    }
    r->tab_site = tab_site;
    /* 3. the tab's way back, before its jump */
    if (want & (1u << STAB_H_TAB))
    {
        const uint64_t resume = base + GB(stab_site_va(STAB_H_TAB, tab_site)) + STAB_TAB_LEN;
        uint64_t back = 0;
        if (io->wr(io->ctx, a->shared + offsetof(struct stab_shared, tab_resume), &resume, 8) != 0 ||
            io->rd(io->ctx, a->shared + offsetof(struct stab_shared, tab_resume), &back, 8) != 0 || back != resume ||
            stab_wr32(io, a->shared, offsetof(struct stab_shared, tab_site), tab_site) != 0)
        {
            stab_logf(io, "settings tab: the tab's way back could not be written: not installed\n");
            stab_fail(io, a->shared, r, STAB_FAIL_WRITE, STAB_H_TAB);
            return 0;
        }
    }
    /* 4. the jumps, text, visit, collect, tab */
    uint32_t wrote = 0;
    for (int h = 0; h < (int)STAB_NH; h++)
    {
        if (!(want & (1u << h)))
            continue;
        const uint32_t len = stab_site_len(h), va = stab_site_va(h, tab_site);
        if (st[h] == STAB_SITE_ORIG)
        {
            const int w = stab_write3(io, base + GB(va), cur[h], jump[h], len);
            if (w != 0)
            {
                int back_ok = w != -3;
                for (int k = h - 1; k >= 0; k--) /* put back what this call wrote, in reverse */
                    if (wrote & (1u << k))
                    {
                        const uint32_t kl = stab_site_len(k), kva = stab_site_va(k, tab_site);
                        if (stab_write3(io, base + GB(kva), jump[k], cur[k], kl) != 0)
                            back_ok = 0;
                        else
                            r->in &= ~(1u << k);
                    }
                (void)stab_wr32(io, a->shared, offsetof(struct stab_shared, in), r->in);
                stab_logf(io, "settings tab: the write of %s at %#x failed (step %d)%s\n", STAB_H_NAMES[h], va,
                          w == -1 ? 1 : 2,
                          back_ok ? "; what this send wrote is put back: not installed"
                                  : "; a put-back failed too - close the game");
                stab_fail(io, a->shared, r, back_ok ? STAB_FAIL_WRITE : STAB_FAIL_BACKOUT, h);
                r->wrote = 0;
                return 0;
            }
            wrote |= 1u << h;
        }
        r->in |= 1u << h;
        (void)stab_wr32(io, a->shared, offsetof(struct stab_shared, in), r->in);
    }
    r->wrote = wrote;
    r->ready = (r->in & want) == want;
    if (r->ready)
        (void)stab_wr32(io, a->shared, offsetof(struct stab_shared, ready), 1);
    if (mode == STAB_MODE_PROBE)
        stab_logf(io, "settings tab: probe in (visit %#x, collect %#x), no tab, mode 3%s\n", STAB_VA_VISIT,
                  STAB_VA_COLLECT, wrote ? "" : " (already in: sent before)");
    else
        stab_logf(io, "settings tab: in (text %#x, visit %#x, collect %#x, tab %#x), mode %u%s\n", STAB_VA_TEXT,
                  STAB_VA_VISIT, STAB_VA_COLLECT, stab_site_va(STAB_H_TAB, tab_site), mode,
                  wrote ? "" : " (already in: sent before)");
    return r->ready;
}
