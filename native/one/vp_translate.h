/* vp_translate.h - the player's own VI-Patch file, made for game version 01.002.001, moved to the running build in memory.
 *
 * VI-Patch (github.com/ZiZc3/VI-Patch, by ZiZc3 and its contributors) is published for 01.002.001 only. On another build
 * the file's text is written again right after it is read, and everything behind that (user_patches.inc, the menu)
 * works as with a file made for that build. The file on the console is not touched.
 *
 * Nothing of VI-Patch is in here: game_vipatch_0103.h (made by native/tools/vipatch_recipe.py, PRIVATE: the game's own
 * offsets; without it, in a public tree, nothing is moved) has a hash of each entry it knows and, for each of its lines,
 * the new address, length and the bytes that differ - the game's addresses and fields of the new build. An entry that is not
 * the one the table was made for, byte for byte, keeps its text: its row says which version it is made for.
 *
 * Pure C, host-tested (tests/vp_translate_test.c). Needs xml_patches.h. */
#pragma once
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct vt_entry { uint64_t key; uint16_t first, n; };   /* key: vt_key; its lines: VT_LINES[first .. first + n) */
struct vt_line { uint32_t addr; uint16_t len, at, nruns; }; /* the new address and length; its runs: VT_DATA from at */
#ifndef VT_HAVE_0103
#if defined(__has_include)
#if __has_include("game_vipatch_0103.h")
#define VT_HAVE_0103 1
#endif
#endif
#endif
#ifndef VT_HAVE_0103
#define VT_HAVE_0103 0
#endif
#if VT_HAVE_0103
#ifndef VT_TABLE /* the host test has its own */
#define VT_TABLE "game_vipatch_0103.h"
#endif
#include VT_TABLE
#define VT_COUNT (sizeof(VT_ENTRIES) / sizeof(VT_ENTRIES[0]))
#else
static const struct vt_entry VT_ENTRIES[1] = {{0, 0, 0}};
static const struct vt_line VT_LINES[1] = {{0, 0, 0, 0}};
static const uint8_t VT_DATA[1] = {0};
#define VT_COUNT ((size_t)0)
#endif
#define VT_FROM "01.002.001"

static uint64_t vt_fnv(uint64_t h, const void *p, size_t n) {
    for (const uint8_t *s = (const uint8_t *)p; n--; s++)
        h = (h ^ *s) * 0x100000001b3ull;
    return h;
}

/* the table's entry for e, or NULL: its name and every line are the ones the table was made for */
static const struct vt_entry *vt_find(const struct xp_entry *e, const char *buf) {
    static struct xp_line l; /* 4 KiB: not on the stack */
    char why[XP_WHY_MAX];
    if (!VT_COUNT || e->bad || e->unsupported || !e->nlines || e->imagebase != XP_BASE || strcmp(e->appver, VT_FROM) != 0 ||
        (e->appelf[0] && strcasecmp(e->appelf, "eboot.bin") != 0))
        return NULL;
    uint64_t h = vt_fnv(0xcbf29ce484222325ull, e->name, strlen(e->name) + 1);
    size_t pos = e->body;
    int n = 0;
    for (; xp_entry_line(e, buf, &pos, &l, why, sizeof(why)) == XP_LINE_OK; n++) {
        h = vt_fnv(h, &l.addr, 4);
        h = vt_fnv(h, &l.len, 4);
        h = vt_fnv(h, l.bytes, l.len);
    }
    if (n != e->nlines)
        return NULL;
    for (size_t i = VT_COUNT; i--;)
        if (VT_ENTRIES[i].key == h && VT_ENTRIES[i].n == n)
            return &VT_ENTRIES[i];
    return NULL;
}

struct vt_out {
    char *p;
    size_t n, cap;
    int bad;
};
static void vt_put(struct vt_out *o, const char *s, size_t n) {
    if (o->bad || n >= o->cap - o->n) {
        o->bad = 1;
        return;
    }
    memcpy(o->p + o->n, s, n);
    o->n += n;
}
#define vt_puts(o, s) vt_put(o, s, strlen(s))

/* one entry's tag and lines for version ver */
static void vt_entry_text(struct vt_out *o, const char *buf, const char *tag, const struct xp_entry *e,
                          const struct vt_entry *t, const char *ver) {
    static struct xp_line l;
    static const char hex[] = "0123456789abcdef";
    char why[XP_WHY_MAX], s[64];
    const char *vs, *ve, *te = buf + e->body;
    if (!xp_attr_raw(tag, te, "AppVer", &vs, &ve)) {
        o->bad = 1;
        return;
    }
    vt_put(o, tag, (size_t)(vs - tag));
    vt_puts(o, ver);
    vt_put(o, ve, (size_t)(te - ve));
    vt_puts(o, "\n    <PatchList>\n");
    size_t pos = e->body;
    for (unsigned k = 0; k < t->n && xp_entry_line(e, buf, &pos, &l, why, sizeof(why)) == XP_LINE_OK; k++) {
        const struct vt_line *v = &VT_LINES[t->first + k];
        const uint8_t *d = VT_DATA + v->at;
        if (v->len > XP_LINE_MAX) {
            o->bad = 1;
            return;
        }
        for (unsigned r = 0; r < v->nruns; r++, d += 3 + d[2]) {
            const uint32_t off = d[0] | (uint32_t)d[1] << 8;
            if (off + d[2] > v->len) {
                o->bad = 1;
                return;
            }
            memcpy(l.bytes + off, d + 3, d[2]);
        }
        snprintf(s, sizeof(s), "      <Line Type=\"bytes\" Address=\"0x%08x\" Value=\"", v->addr);
        vt_puts(o, s);
        for (uint32_t i = 0; i < v->len; i++) {
            const char c[2] = {hex[l.bytes[i] >> 4], hex[l.bytes[i] & 15]};
            vt_put(o, c, 2);
        }
        vt_puts(o, "\" />\n");
    }
    vt_puts(o, "    </PatchList>\n  </Metadata>");
}

/* the file's text (buf[len] is 0) with every entry the table knows moved to version ver. NULL: none was, or no memory -
 * use buf. The result is malloc'd and 0-terminated, *out_len its length, *moved how many. only_moved: the other
 * entries are left out (the file is for another title id of the same game: its moved entries are for this one too) */
static char *vt_file(const char *buf, size_t len, const char *ver, int only_moved, size_t *out_len, int *moved) {
    *moved = 0;
    if (!VT_COUNT || strcmp(ver, VT_FROM) == 0)
        return NULL;
    static struct xp_entry e;
    struct vt_out o = {NULL, 0, len * 2 + 8192, 0};
    const char *end = buf + len, *from = buf; /* copied up to here */
    size_t pos = 0;
    for (;;) {
        const char *tag = xp_find_tag(buf + pos, end, "<Metadata");
        if (!tag || !xp_next_entry(buf, len, &pos, &e))
            break;
        const struct vt_entry *t = vt_find(&e, buf);
        if (!t && !only_moved)
            continue; /* stays as it is */
        if (!o.p && !(o.p = (char *)malloc(o.cap)))
            return NULL;
        vt_put(&o, from, (size_t)(tag - from));
        from = buf + pos;
        if (t) {
            vt_entry_text(&o, buf, tag, &e, t, ver);
            ++*moved;
        }
    }
    if (o.p)
        vt_put(&o, from, (size_t)(end - from));
    if (!*moved || o.bad) {
        free(o.p);
        *moved = 0;
        return NULL;
    }
    o.p[o.n] = 0;
    *out_len = o.n;
    return o.p;
}
