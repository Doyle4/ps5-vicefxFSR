/* vp_room.h - is there room for frame generation's code beside the patches in the game's code padding? (ps5-fsr4-lite
 * THIET-KE-VIPATCH-MENU.md, sections 1.6 and 3, step 1; THIET-KE-VIPATCH-STEP2.md 4.1 and 4.5, step 2). One function
 * for the payload and the menu, so both say the same:
 *   - the payload (user_patches.inc, up_apply): before an XML entry with lines in the padding is written, our needed
 *     pieces are placed around the padding's bytes as they are now, the entries written so far and this entry's
 *     lines; no place = the entry is SKIPPED, so frame generation always starts (step 1);
 *   - the menu (native/m3b3, the VI-Patch page's Code room row and rule R9): live, on an empty padding with the list's
 *     #taken ranges, the code of the built-in rows that are on now (VP_BUILTIN_CODE) and the picked entries' cave ranges,
 *     for the list's #pieces sizes.
 * Which pieces are needed depends on code memory's mode at that launch (step 2). The sizes say it: a needed piece of
 * length 0 is not in the padding and is skipped (vp_mode_sizes), so the menu follows the mode without knowing it.
 * The rules are cave_layout.h's cl_place (cave.inc places our pieces with it at every launch): first fit after each
 * piece's usual place, 0x40 steps, 32 bytes kept clear around anything taken. Pure C, no game access.
 * Host test: native/one/tests/vp_room_test.c (VI-Patch v1.9.5's ranges: 120 / 80 / 32 of the combinations fit in modes
 * OFF and TRIAL, 512 / 512 / 256 in mode PROVEN). */
#pragma once
#include <stdint.h>
#include <stdio.h>
#include <string.h>
/* cave_layout.h's helpers are plain static functions: a file that includes this one for vp_room_* alone uses only some */
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#include "cave_layout.h"
#pragma GCC diagnostic pop

/* our pieces, in the list's #pieces order: the three needed ones of step 1, the optional ones (no room for those =
 * that feature is left out at that launch, frame generation still starts), then step 2's first stage (the piece that
 * stays in the padding on the display registration's GOT slot while the launch hook and the module loader run from
 * code memory). The needed ones: VP_P_HOOK, VP_P_LOADER, VP_P_COUNTERS and VP_P_STAGE. */
enum { VP_P_HOOK, VP_P_LOADER, VP_P_COUNTERS, VP_P_TAB, VP_P_PROBE, VP_P_SERIESS, VP_P_KEYNET, VP_P_STAGE, VP_NPIECES };
#define VP_NEEDED 4
/* the needed pieces in the order they are placed: step 1's three first, so the first stage never moves them (in mode
 * TRIAL the launch hook's and the module loader's step 1 places stay free for the fallback) */
static const int VP_NEEDED_P[VP_NEEDED] = {VP_P_HOOK, VP_P_LOADER, VP_P_COUNTERS, VP_P_STAGE};
/* their usual places (cave.inc places them there when it can; it checks the counters' one against ps5fg.c VA_STUB).
 * The first stage's (THIET-KE-VIPATCH-STEP2.md 2.4) is clear of every VI-Patch v1.9.5 entry, of the built-in rows'
 * code, of VI-Patch's Unlock hidden settings (0x8f6b880) and of the optional pieces' usual places (0x8f6b9c0 and up).
 * The module loader's usual place covers it (0x8f6b000..0x8f6b814): in mode TRIAL the stage goes elsewhere. */
#define VP_PREF_HOOK 0x8f6a000u
#define VP_PREF_LOADER 0x8f6b000u
#define VP_PREF_COUNTERS 0x8f6af80u
#define VP_PREF_STAGE 0x8f6b400u
static const uint32_t VP_PREF[VP_NEEDED] = {VP_PREF_HOOK, VP_PREF_LOADER, VP_PREF_COUNTERS, VP_PREF_STAGE};
/* the first stage's size in the padding until its blob is built: its budget (native/m2r STAGE_MAX, the owner's
 * decision of THIET-KE-VIPATCH-STEP2.md 12.5). The payload hands the size it uses in the list's #pieces. */
#define VP_STAGE_LEN_DEFAULT 768u
static const char *const VP_PIECE_NAME[VP_NPIECES] = {"launch hook",      "module loader",  "world-wait counters",
                                                      "Graphics tab",     "settings probe", "Series S settings",
                                                      "Series X key net", "first stage"};

/* code memory's mode at a launch (THIET-KE-VIPATCH-STEP2.md 4.1), as the list's #codemem line names it */
enum { VP_CM_OFF, VP_CM_TRIAL, VP_CM_PROVEN, VP_CM_N };
static const char *const VP_CM_NAME[VP_CM_N] = {"off", "trial", "proven"};
/* the pieces' sizes in mode `mode`, from every piece's own size in len[] (VP_NPIECES): OFF is step 1 (no first stage),
 * TRIAL step 1's three and the stage, PROVEN the counters and the stage (the launch hook and the module loader are in
 * code memory: 0) */
static inline void vp_mode_sizes(int mode, uint32_t *len) {
    if (mode == VP_CM_PROVEN)
        len[VP_P_HOOK] = len[VP_P_LOADER] = 0;
    else if (mode != VP_CM_TRIAL)
        len[VP_P_STAGE] = 0;
}

/* the built-in rows' code in the padding (game_patches.h): written when the row is on, so the menu counts it live.
 * id: the game patch's id, or a prefix ending in '-' for a row of several patches (Field of view 110..140 %). */
static const struct {
    const char *id;
    uint32_t va, len;
} VP_BUILTIN_CODE[] = {
    {"weather-story", 0x8f6a400u, 506u}, /* Story Mode Weather Fix */
    {"fov-", 0x8f6a270u, 302u},          /* Field of view */
    {"fov-", 0x8f6bfa8u, 80u},
    {"fpscounter", 0x8f69480u, 36u},     /* the Overlay row's game FPS counter */
};
#define VP_NBUILTIN_CODE ((int)(sizeof(VP_BUILTIN_CODE) / sizeof(VP_BUILTIN_CODE[0])))
/* 1 = the game patch gp_id writes VP_BUILTIN_CODE[k] */
static inline int vp_builtin_code_of(const char *gp_id, int k) {
    const char *id = VP_BUILTIN_CODE[k].id;
    const size_t n = strlen(id);
    return n && id[n - 1] == '-' ? strncmp(gp_id, id, n) == 0 : strcmp(gp_id, id) == 0;
}

/* cl_place for the needed pieces p[0..VP_NEEDED) (VP_NEEDED_P's order; name, pref and len set): one of length 0 is
 * not in the padding at this launch and is skipped (its place 0), the others are placed in that order, our own pieces
 * next to each other without a margin. Returns -1 when all have a place, else the index into p[] of the first that has
 * none. cave.inc places with it too. */
static inline int vp_place_needed(const uint8_t *area, uint8_t pad, const struct cl_range *taken, int n,
                                  struct cl_piece *p) {
    struct cl_piece q[VP_NEEDED];
    int at[VP_NEEDED], m = 0;
    for (int k = 0; k < VP_NEEDED; k++) {
        p[k].va = 0;
        if (p[k].len)
            at[m] = k, q[m++] = p[k];
    }
    const int bad = cl_place(area, pad, taken, n, q, m);
    for (int i = 0; i < m; i++)
        p[at[i]].va = q[i].va;
    return bad < 0 ? -1 : at[bad];
}
/* the needed pieces (sizes len[], VP_NPIECES of them in the #pieces order) around `taken` in the padding `area`
 * (CL_HI - CL_LO bytes, as the game has it; NULL = an empty padding: the menu). where[] (VP_NPIECES, may be NULL) gets
 * the needed pieces' places (0: not in the padding), the optional pieces' 0. Returns -1 when all have a place, else
 * the first that has none (VP_P_*: VP_PIECE_NAME, len[]). */
static inline int vp_room_place(const uint8_t *area, const struct cl_range *taken, int n, const uint32_t *len,
                                uint32_t *where) {
    static const uint8_t empty[CL_HI - CL_LO] = {0};
    struct cl_piece p[VP_NEEDED];
    for (int k = 0; k < VP_NEEDED; k++)
        p[k].name = VP_PIECE_NAME[VP_NEEDED_P[k]], p[k].pref = VP_PREF[k], p[k].len = len[VP_NEEDED_P[k]], p[k].va = 0;
    const int bad = area ? vp_place_needed(area, cl_pad_byte(area), taken, n, p) : vp_place_needed(empty, 0, taken, n, p);
    for (int k = 0; where && k < VP_NPIECES; k++)
        where[k] = 0;
    for (int k = 0; where && k < VP_NEEDED; k++)
        where[VP_NEEDED_P[k]] = p[k].va;
    return bad < 0 ? -1 : VP_NEEDED_P[bad];
}
static inline int vp_room_fits(const struct cl_range *taken, int n, const uint32_t *len) {
    return vp_room_place(NULL, taken, n, len, NULL) < 0;
}

/* the used runs of a padding (cl_place's rule, as fwprobe reports them: bytes that are not the padding byte, gaps under
 * 16 merged), as ranges; returns how many were filled (at most cap) */
static inline int vp_used_runs(const uint8_t *area, uint8_t pad, struct cl_range *out, int cap) {
    const uint32_t n = CL_HI - CL_LO;
    int m = 0;
    for (uint32_t i = 0; i < n && m < cap;) {
        if (area[i] == pad) {
            i++;
            continue;
        }
        uint32_t j = i + 1, zeros = 0;
        for (uint32_t k = i; k < n && zeros < 16; k++) {
            zeros = area[k] != pad ? 0 : zeros + 1;
            if (area[k] != pad)
                j = k + 1;
        }
        out[m].va = CL_LO + i, out[m].len = j - i, m++;
        i = j;
    }
    return m;
}

/* the bytes of the padding the ranges cover (each counted once, no margin): "your picks use 2.1 of 11.5 KB" */
static inline uint32_t vp_room_used(const struct cl_range *r, int n) {
    static uint8_t mark[CL_HI - CL_LO];
    memset(mark, 0, sizeof(mark));
    uint32_t used = 0;
    for (int i = 0; i < n; i++)
        for (uint64_t x = r[i].va; x < (uint64_t)r[i].va + r[i].len; x++)
            if (x >= CL_LO && x < CL_HI && !mark[x - CL_LO])
                mark[x - CL_LO] = 1, used++;
    return used;
}

/* the list's range text: "8f692e0:156,8f69580:378" (the VA in hex, the length in decimal), "-" for none. Ranges are
 * appended to out[n..cap); returns the new count, or -1 when the text is not such a list. */
static inline int vp_parse_ranges(const char *s, struct cl_range *out, int n, int cap) {
    if (!s || !*s || (s[0] == '-' && !s[1]))
        return n;
    while (*s) {
        uint32_t va = 0, len = 0;
        int hd = 0, dd = 0;
        for (; (*s >= '0' && *s <= '9') || (*s >= 'a' && *s <= 'f') || (*s >= 'A' && *s <= 'F'); s++, hd++)
            va = va * 16u + (uint32_t)(*s <= '9' ? *s - '0' : (*s | 0x20) - 'a' + 10);
        if (!hd || hd > 8 || *s++ != ':')
            return -1;
        for (; *s >= '0' && *s <= '9'; s++, dd++)
            len = len * 10u + (uint32_t)(*s - '0');
        if (!dd || dd > 6 || (*s && *s != ','))
            return -1;
        if (n >= cap)
            return -1;
        out[n].va = va, out[n].len = len, n++;
        if (*s == ',' && !*++s)
            return -1; /* a comma at the end */
    }
    return n;
}
/* the other way: ranges as the list writes them; "-" for none. 0 = it fits in cap. */
static inline int vp_format_ranges(char *s, size_t cap, const struct cl_range *r, int n) {
    size_t o = 0;
    if (!cap)
        return -1;
    s[0] = 0;
    if (!n)
        return snprintf(s, cap, "-") < (int)cap ? 0 : -1;
    for (int i = 0; i < n; i++) {
        const int k = snprintf(s + o, cap - o, "%s%x:%u", i ? "," : "", r[i].va, r[i].len);
        if (k < 0 || (size_t)k >= cap - o)
            return -1;
        o += (size_t)k;
    }
    return 0;
}
