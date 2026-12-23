/* menu_lang.h - the menu in another language (issue / PR 25: Simplified Chinese). English stays the default and nothing
 * here runs without the player's pick (/data/viceFx/ps5-fg-lang-zh, the main page's Language row).
 *
 * The words and their glyphs are NOT in the module: its load region has about 100 KiB to spare. They are one file, a
 * language pack (lang/zh-Hans.json -> lang/gen_lang_pack.py -> lang/zh-Hans.bin), which the payload carries and writes
 * to /data/viceFx/ps5-fg-lang/zh-Hans.bin (native/one/langpack.inc); menu.inc's menu thread reads it at the first pick.
 *
 * All of the menu's text is drawn by md_text and measured by md_text_w, so the words are looked up there: the English
 * text is the key (its case does not matter: labels are drawn in capitals), and a text the pack does not know is drawn as
 * it is. A pattern covers a text put together at run time: "{}" takes any text (looked up itself), "{d}" digits only.
 * Pure (tests/lang_test.cpp); menu_font.h's mf_glyph is the glyphs' format in the file too. */
#pragma once
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define LANG_MAGIC "VFXLANG1"
#define LANG_LINE 256      /* a line put together from a pattern, with its NUL */
/* the module's malloc gives a block of 256 KiB and more out of direct memory, where a new chunk is 64 MiB - on a base PS5
 * that is what frame generation or Output 4K then lacks (heap.cpp). So the glyphs' coverage is read in pieces under that,
 * and the generator lets no glyph cross from one piece into the next */
#define LANG_PIECE (128u << 10)
#define LANG_MAX_PIECES 16
#define LANG_MAX_TABLES (240u << 10)
#define LANG_FACES 3
#define LANG_SLOTS 6
#ifndef LANG_DRAWN /* a test: each line drawn, as it is written and as it is drawn */
#define LANG_DRAWN(from, to) ((void)0)
#endif

struct lang_head
{
    char magic[8];
    uint32_t bytes, sum; /* the file's size; fnv1a-32 of everything after this head */
    uint32_t nfaces, nglyphs, nindex, npat;
    uint32_t o_faces, o_glyphs, o_index, o_pat, o_text, text_bytes, o_bits, bits_bytes;
};
struct lang_face
{
    uint32_t px, first, count; /* the menu font's size it stands beside; its glyphs, by code point */
};
struct lang_index
{
    uint64_t hash; /* fnv1a-64 of the English text, A-Z as a-z; by hash */
    uint32_t len, text;
};
struct lang_pat
{
    uint32_t en, to; /* into the text */
};
static_assert(sizeof(lang_head) == 64 && sizeof(lang_face) == 12 && sizeof(lang_index) == 16 && sizeof(lang_pat) == 8 &&
                  sizeof(mf_glyph) == 20,
              "the language pack's layout (lang/gen_lang_pack.py)");

struct lang_pack
{
    const lang_head *h;
    const lang_face *faces;
    const mf_glyph *glyphs;
    const lang_index *index;
    const lang_pat *pat;
    const char *text;
    const uint8_t *bits[LANG_MAX_PIECES];
};
static lang_pack g_lang = {};
static int g_lang_on = 0;  /* set last, read first */
static int g_lang_bad = 0; /* CHINESE is picked, but its file is missing or damaged (menu.inc): the row's help says so */
static const char *const MD_LANG_HELP[2] = {
    "The menu and the stats bar in English or in\nSimplified Chinese. At once.",
    "The Chinese file is missing or damaged: the menu stays\nEnglish. Load ViceFX again; it writes the file."};
static inline bool lang_on()
{
    return __atomic_load_n(&g_lang_on, __ATOMIC_ACQUIRE) != 0;
}

static inline char lang_low(char c)
{
    return c >= 'A' && c <= 'Z' ? (char)(c + 32) : c;
}
static inline uint64_t lang_hash(const char *s, size_t n)
{
    uint64_t h = 14695981039346656037ull;
    for (size_t i = 0; i < n; i++)
        h = (h ^ (uint8_t)lang_low(s[i])) * 1099511628211ull;
    return h;
}
static inline bool lang_part(uint32_t off, uint64_t n, uint32_t each, uint32_t align, uint32_t bytes)
{
    return off >= sizeof(lang_head) && off % align == 0 && (uint64_t)off + n * each <= bytes;
}


static inline uint32_t lang_sum(uint32_t sum, const uint8_t *b, size_t n)
{
    for (size_t i = 0; i < n; i++)
        sum = (sum ^ b[i]) * 16777619u;
    return sum;
}
/* the tables (everything before the coverage; b 8-byte aligned) -> q. nullptr = good, else what is wrong with them: a
 * damaged file must never be read past its end, so every offset in it is checked here once */
static const char *lang_tables(const uint8_t *b, lang_pack &q)
{
    const lang_head *const h = (const lang_head *)b;
    const uint32_t n = h->o_bits;
    if (h->nfaces != LANG_FACES || !lang_part(h->o_faces, h->nfaces, sizeof(lang_face), 4, n) ||
        !lang_part(h->o_glyphs, h->nglyphs, sizeof(mf_glyph), 4, n) ||
        !lang_part(h->o_index, h->nindex, sizeof(lang_index), 8, n) || !lang_part(h->o_pat, h->npat, sizeof(lang_pat), 4, n) ||
        !lang_part(h->o_text, h->text_bytes, 1, 1, n) || !h->text_bytes)
        return "a table lies outside it";
    q = lang_pack{h, (const lang_face *)(b + h->o_faces), (const mf_glyph *)(b + h->o_glyphs),
                  (const lang_index *)(b + h->o_index), (const lang_pat *)(b + h->o_pat), (const char *)(b + h->o_text), {}};
    if (q.text[h->text_bytes - 1] != 0)
        return "its text has no end";
    for (uint32_t i = 0; i < h->nfaces; i++)
        if ((uint64_t)q.faces[i].first + q.faces[i].count > h->nglyphs || (i && q.faces[i].px >= q.faces[i - 1].px))
            return "a font size is wrong";
    for (uint32_t i = 0; i < h->nglyphs; i++)
    {
        const mf_glyph &g = q.glyphs[i];
        if (g.w < 0 || g.h < 0 || g.w > 128 || g.h > 128 || !(g.adv >= 0.f && g.adv < 256.f))
            return "a glyph is wrong";
        const uint32_t size = ((uint32_t)(g.w * g.h) + 1u) / 2u;
        if (g.off > h->bits_bytes || size > h->bits_bytes - g.off || (size && g.off / LANG_PIECE != (g.off + size - 1u) / LANG_PIECE))
            return "a glyph lies outside it";
    }
    for (uint32_t i = 0; i < h->nindex; i++)
        if (q.index[i].text >= h->text_bytes || (i && q.index[i].hash <= q.index[i - 1].hash))
            return "its word list is wrong";
    for (uint32_t i = 0; i < h->npat; i++)
        if (q.pat[i].en >= h->text_bytes || q.pat[i].to >= h->text_bytes)
            return "a pattern is wrong";
    return nullptr;
}
static bool lang_get(int fd, uint8_t *b, size_t n)
{
    for (size_t at = 0; at < n;)
    {
        const ssize_t r = read(fd, b + at, n - at);
        if (r <= 0)
            return false;
        at += (size_t)r;
    }
    return true;
}
/* the open file -> p, in memory of its own (kept for good: a picture may be drawn from it at any time). nullptr = good */
static const char *lang_read(int fd, lang_pack &p)
{
    lang_head h;
    if (!lang_get(fd, (uint8_t *)&h, sizeof(h)) || memcmp(h.magic, LANG_MAGIC, 8) != 0)
        return "not a language pack";
    if (h.o_bits <= sizeof(h) || h.o_bits > LANG_MAX_TABLES || h.bits_bytes > LANG_PIECE * LANG_MAX_PIECES ||
        h.bytes != h.o_bits + h.bits_bytes)
        return "its sizes are wrong";
    uint8_t *const t = (uint8_t *)malloc(h.o_bits);
    if (!t)
        return "no memory";
    lang_pack q = {};
    uint8_t *got[LANG_MAX_PIECES] = {};
    memcpy(t, &h, sizeof(h));
    const char *bad = lang_get(fd, t + sizeof(h), h.o_bits - sizeof(h)) ? lang_tables(t, q) : "cut short";
    uint32_t sum = lang_sum(2166136261u, t + sizeof(h), h.o_bits - sizeof(h));
    for (uint32_t at = 0, k = 0; !bad && at < h.bits_bytes; at += LANG_PIECE, k++)
    {
        const uint32_t n = h.bits_bytes - at < LANG_PIECE ? h.bits_bytes - at : LANG_PIECE;
        got[k] = (uint8_t *)malloc(n);
        if (!got[k])
            bad = "no memory";
        else if (!lang_get(fd, got[k], n))
            bad = "cut short";
        else
            sum = lang_sum(sum, got[k], n), q.bits[k] = got[k];
    }
    if (!bad && sum != h.sum)
        bad = "its checksum does not match";
    if (!bad)
    {
        p = q;
        return nullptr;
    }
    for (uint8_t *b : got)
        free(b);
    free(t);
    return bad;
}

static const char *lang_find(const char *s, size_t n)
{
    const uint64_t hash = lang_hash(s, n);
    uint32_t lo = 0, hi = g_lang.h->nindex;
    while (lo < hi)
    {
        const uint32_t mid = lo + (hi - lo) / 2;
        if (g_lang.index[mid].hash < hash)
            lo = mid + 1;
        else
            hi = mid;
    }
    return lo < g_lang.h->nindex && g_lang.index[lo].hash == hash && g_lang.index[lo].len == n
               ? g_lang.text + g_lang.index[lo].text
               : nullptr;
}

/* a pattern's literal text up to its next slot (or its end); *slot: 0 = none, 1 = "{}", 2 = "{d}" */
static size_t lang_literal(const char *p, int *slot)
{
    size_t n = 0;
    for (; p[n]; n++)
        if (p[n] == '{' && (p[n + 1] == '}' || (p[n + 1] == 'd' && p[n + 2] == '}')))
        {
            *slot = p[n + 1] == '}' ? 1 : 2;
            return n;
        }
    *slot = 0;
    return n;
}
static bool lang_same(const char *a, const char *b, size_t n)
{
    for (size_t i = 0; i < n; i++)
        if (lang_low(a[i]) != lang_low(b[i]))
            return false;
    return true;
}
/* s[0..n) against the pattern en, whose first k slots are filled; the slots' texts in at / len, how many in *count. A
 * slot takes the shortest text that lets the rest fit (a name with ", " in it stays whole) */
static bool lang_match(const char *en, const char *s, size_t n, const char *at[LANG_SLOTS], size_t len[LANG_SLOTS], int k,
                       int *count)
{
    int slot = 0;
    const size_t lit = lang_literal(en, &slot);
    if (lit > n || !lang_same(en, s, lit))
        return false;
    s += lit, n -= lit, en += lit;
    if (!slot)
    {
        *count = k;
        return n == 0;
    }
    if (k == LANG_SLOTS)
        return false;
    en += slot == 2 ? 3 : 2;
    at[k] = s;
    for (size_t e = 0; e <= n; e++)
    {
        len[k] = e;
        if ((slot == 1 || e) && lang_match(en, s + e, n - e, at, len, k + 1, count))
            return true;
        if (slot == 2 && (e == n || s[e] < '0' || s[e] > '9'))
            return false;
    }
    return false;
}

/* one line of the menu's text (up to its '\n' or its end) in the picked language: the pack's own text, buf when it was
 * put together there, or s itself (English, or a text the pack does not know) */
static const char *md_tr(const char *s, char *buf, size_t cap)
{
    if (!lang_on())
        return s;
    size_t n = 0;
    while (s[n] && s[n] != '\n')
        n++;
    if (!n || n >= LANG_LINE)
        return s;
    if (const char *t = lang_find(s, n))
        return t;
    for (uint32_t k = 0; k < g_lang.h->npat; k++)
    {
        const char *at[LANG_SLOTS];
        size_t len[LANG_SLOTS], o = 0;
        int count = 0, used = 0, slot = 0;
        if (!lang_match(g_lang.text + g_lang.pat[k].en, s, n, at, len, 0, &count))
            continue;
        const char *p = g_lang.text + g_lang.pat[k].to;
        bool ok = true;
        for (;;)
        {
            const size_t lit = lang_literal(p, &slot);
            const char *v = nullptr;
            size_t vn = 0;
            if (slot && used < count)
            {
                v = lang_find(at[used], len[used]);
                vn = v ? strlen(v) : len[used];
                v = v ? v : at[used];
                used++;
            }
            if (o + lit + vn >= cap)
            {
                ok = false;
                break;
            }
            memcpy(buf + o, p, lit);
            o += lit;
            if (vn)
                memcpy(buf + o, v, vn);
            o += vn;
            if (!slot)
                break;
            p += lit + (slot == 2 ? 3 : 2);
        }
        if (ok)
        {
            buf[o] = 0;
            return buf;
        }
    }
    return s;
}
/* a row's whole help (its two lines are one text in the pack), else the text itself: then each line on its own */
static const char *md_tr_help(const char *h)
{
    const size_t n = lang_on() ? strlen(h) : 0;
    const char *const t = n ? lang_find(h, n) : nullptr;
    return t ? t : h;
}

static const mf_glyph *lang_face_glyph(const lang_face &f, uint32_t cp)
{
    uint32_t lo = f.first, hi = f.first + f.count;
    while (lo < hi)
    {
        const uint32_t mid = lo + (hi - lo) / 2;
        if (g_lang.glyphs[mid].cp < cp)
            lo = mid + 1;
        else
            hi = mid;
    }
    return lo < f.first + f.count && g_lang.glyphs[lo].cp == cp ? &g_lang.glyphs[lo] : nullptr;
}
/* a character the menu's own font of px has not got, *fpx: the size it is drawn at; nullptr = not in the pack either, or
 * English. The largest size at or under px, else the smallest; the characters only the helps use are there at the
 * smallest only */
static const mf_glyph *lang_glyph(int px, uint32_t cp, int *fpx)
{
    if (!lang_on())
        return nullptr;
    int at = LANG_FACES - 1;
    while (at > 0 && (int)g_lang.faces[at - 1].px <= px)
        at--;
    for (int i = at; i < LANG_FACES; i++)
        if (const mf_glyph *const g = lang_face_glyph(g_lang.faces[i], cp))
        {
            *fpx = (int)g_lang.faces[i].px;
            return g;
        }
    return nullptr;
}
/* a glyph's coverage: in the pack's pieces for the pack's glyphs, else in own */
static inline const uint8_t *lang_bits(const mf_glyph *g, const uint8_t *own)
{
    return g_lang.h && g >= g_lang.glyphs && g < g_lang.glyphs + g_lang.h->nglyphs
               ? g_lang.bits[g->off / LANG_PIECE] + g->off % LANG_PIECE
               : own + g->off;
}
