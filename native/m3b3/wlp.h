/* wlp.h - the lens picture card (#37, THIET-KE-PCTAB-1217 4.2-4.7): the private picture pack's reader, its BC1 decode
 * and the card's compose into the menu's canvas. No console code: the glue (wlp_menu.h, menu.inc) reads the file and
 * draws the card; here only bytes in and pixels out. Host-tested: tests/run_wlp_test.sh (made-up pictures only).
 *
 * PRIVATE: pictures.wlp (photos and drawings of the owner's lenses) is read from /data/viceFx/ps5-fg-lens/ at run time. Never
 * compiled in, committed or released; no lens name, number or picture of the pack is in this code or its test.
 *
 * The pack (little endian; made by a private tool from the PC's own picture code, baked at each lens's defaults):
 *   0x00 "WLP1"  0x04 u32 version 1  0x08 u16 photo_w, photo_h  0x0C u16 draw_w, draw_h (all four: the card, 512 x 384)
 *   0x10 u32 n_lens (list.tsv's highest number)  0x14 u32 n_named  0x18 u32 codec 1 (BC1)  0x1C .. 0x3F 0
 *   0x40 (n_lens + 1) x {u32 photo_off, u32 draw_off}, 0 = none; entry 0 = no lens (its drawing: plain round bokeh)
 *        n_named x u32 named_off, in the order of enum wlp_named (the PC's named photographs, lens_picture.rs named())
 *   then the pictures: BC1, WLP_BLOB bytes each, at the offsets the index gives
 * A photo fills the card (the 16:9 photograph letterboxed, black bars above and below); a drawing is the PC's painted
 * picture at the card's size. The card: the big picture, the lens's drawing at 2/5 in the lower right corner (as the
 * PC's draw()), a pink rim round both; with no photo the drawing alone, full size (the PC's enlarged()). */
#pragma once
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define WLP_DIR "/data/viceFx/ps5-fg-lens"
#define WLP_FILE WLP_DIR "/pictures.wlp"
#define WLP_W 512u /* the card: 4 x 3 of the display's tiles (Q7 (a)) */
#define WLP_H 384u
#define WLP_BLOB (WLP_W * WLP_H / 2u) /* one picture, BC1: 98 304 bytes */
#define WLP_HEAD 64u
#define WLP_LENS_MAX 1000u
#define WLP_NAMED_MAX 32u
#define WLP_INDEX_MAX (WLP_HEAD + (WLP_LENS_MAX + 1u) * 8u + WLP_NAMED_MAX * 4u) /* 8 200 bytes */
#define WLP_CW (WLP_W * 2u / 5u) /* the corner's drawing, as the PC's w * 2 / 5 x h * 2 / 5: 204 x 153 */
#define WLP_CH (WLP_H * 2u / 5u)
#define WLP_RIM 2u   /* the rims, px */
#define WLP_CAP_H 40u /* the caption's dark strip at the top (a photo's own black bar is 48 rows) */
#define WLP_TMP_BYTES (WLP_W * WLP_H * 3u) /* wlp_compose's room for the drawing before it is made small */

/* the PC's named photographs (lens_picture.rs Shot::named; no studio: #27 dropped, no row has it) */
enum wlp_named
{
    WLP_ROUND,
    WLP_SHARP,
    WLP_FLARE,
    WLP_STREAK,
    WLP_STREAK_WARM,
    WLP_APERTURE,
    WLP_ANA133,
    WLP_ANA150,
    WLP_ANA200,
    WLP_NAMED
};

static inline uint32_t wlp_u32(const uint8_t *p)
{
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}
static inline uint32_t wlp_u16(const uint8_t *p)
{
    return (uint32_t)p[0] | (uint32_t)p[1] << 8;
}

/* a pack whose header and index were read and checked: ix = the file's first index_bytes bytes */
struct wlp_pack
{
    uint32_t n_lens, n_named, index_bytes;
    uint64_t size;
    const uint8_t *ix;
};

/* the header (WLP_HEAD bytes) of a file of `size` bytes: null, *index_bytes how much of the file's start the index
 * takes; else why not */
static inline const char *wlp_head_check(const uint8_t *h, uint64_t size, uint32_t *index_bytes)
{
    *index_bytes = 0;
    if (size < WLP_HEAD)
        return "shorter than its header";
    if (memcmp(h, "WLP1", 4) != 0)
        return "not a picture pack (no WLP1)";
    if (wlp_u32(h + 4) != 1u)
        return "a version this build does not read";
    if (wlp_u16(h + 8) != WLP_W || wlp_u16(h + 10) != WLP_H || wlp_u16(h + 12) != WLP_W || wlp_u16(h + 14) != WLP_H)
        return "its pictures are not 512 x 384";
    const uint32_t n = wlp_u32(h + 16), named = wlp_u32(h + 20);
    if (n < 1u || n > WLP_LENS_MAX)
        return "its lens count is not 1 .. 1000";
    if (named > WLP_NAMED_MAX)
        return "more than 32 named photographs";
    if (wlp_u32(h + 24) != 1u)
        return "its pictures are not BC1";
    const uint32_t ib = WLP_HEAD + (n + 1u) * 8u + named * 4u;
    if (ib > size)
        return "shorter than its index";
    *index_bytes = ib;
    return nullptr;
}
/* the pack from its first `have` bytes (at least the index) and its size: null, p ready; else why not. Every picture
 * the index names must lie after the index and inside the file. */
static inline const char *wlp_open(wlp_pack &p, const uint8_t *buf, size_t have, uint64_t size)
{
    p = wlp_pack{};
    uint32_t ib = 0;
    if (have < WLP_HEAD)
        return "shorter than its header";
    if (const char *bad = wlp_head_check(buf, size, &ib))
        return bad;
    if (have < ib)
        return "shorter than its index";
    const uint32_t n = wlp_u32(buf + 16), named = wlp_u32(buf + 20), offs = (n + 1u) * 2u + named;
    for (uint32_t i = 0; i < offs; i++)
    {
        const uint32_t o = wlp_u32(buf + WLP_HEAD + 4u * i);
        if (o != 0u && (o < ib || (uint64_t)o + WLP_BLOB > size))
            return "a picture outside the file";
    }
    p.n_lens = n, p.n_named = named, p.index_bytes = ib, p.size = size, p.ix = buf;
    return nullptr;
}
/* the index's offsets, 0 for none (a lens past the pack's: none) */
static inline uint32_t wlp_photo(const wlp_pack &p, int lens)
{
    return p.ix && lens > 0 && (uint32_t)lens <= p.n_lens ? wlp_u32(p.ix + WLP_HEAD + 8u * (uint32_t)lens) : 0u;
}
static inline uint32_t wlp_draw(const wlp_pack &p, int lens)
{
    const uint32_t l = lens > 0 ? (uint32_t)lens : 0u;
    return p.ix && l <= p.n_lens ? wlp_u32(p.ix + WLP_HEAD + 8u * l + 4u) : 0u;
}
static inline uint32_t wlp_named_off(const wlp_pack &p, int k)
{
    return p.ix && k >= 0 && (uint32_t)k < p.n_named ? wlp_u32(p.ix + WLP_HEAD + 8u * (p.n_lens + 1u) + 4u * (uint32_t)k)
                                                     : 0u;
}

/* ---- which pictures: the row's kind (the PC's Photo, settings_tab_rows.rs) and what the rows hold ---- */
enum wlp_kind
{
    WLP_K_LENS,     /* Lens, All lenses: the lens's own photo */
    WLP_K_AMOUNT,   /* Lens amount: no photo (the PC's None), the drawing full size */
    WLP_K_ANA,      /* Anamorphic */
    WLP_K_STREAK,   /* Anamorphic streak, Streak strength, Streak colour */
    WLP_K_BLUR,     /* Depth of field */
    WLP_K_APERTURE, /* Aperture, Amount of blur */
};
struct wlp_shot
{
    int kind;
    int lens;          /* the lens picked, its number in list.tsv; <= 0 none */
    int squeeze_x100;  /* the anamorphic over it, x 100 (100 none) */
    bool streak;       /* a streak is drawn (a streak picked and its strength above 0) */
    bool flare;        /* ... and it is the flare */
    bool blue;         /* ... and its colour is blue (the others are warm, as the PC's light's own is) */
    bool blur;         /* the depth of field blurs (on, and its amount above 0) */
};
/* the PC's Shot::named for a kind that has a named photograph; -1 none */
static inline int wlp_named_of(const wlp_shot &s)
{
    switch (s.kind)
    {
    case WLP_K_LENS:
        return WLP_ROUND; /* no lens: one that is like none in particular */
    case WLP_K_ANA:
        return s.squeeze_x100 < 110 ? WLP_ROUND : s.squeeze_x100 < 142 ? WLP_ANA133 : s.squeeze_x100 < 165 ? WLP_ANA150
                                                                                                         : WLP_ANA200;
    case WLP_K_STREAK:
        return !s.streak ? WLP_ROUND : s.flare ? WLP_FLARE : s.blue ? WLP_STREAK : WLP_STREAK_WARM;
    case WLP_K_BLUR:
        return s.blur ? WLP_ROUND : WLP_SHARP;
    case WLP_K_APERTURE:
        return WLP_APERTURE;
    default:
        return -1;
    }
}
/* the card: the big picture (0: no card), the corner's drawing (0: none), the lens named in the caption (0: none) */
struct wlp_card
{
    uint32_t big, corner;
    int lens;
};
static inline bool wlp_same(const wlp_card &a, const wlp_card &b)
{
    return a.big == b.big && a.corner == b.corner && a.lens == b.lens;
}
/* the PC's draw(): the photo with the drawing in its corner, or with no photo (none taken with that lens, or the named
 * one not in the pack: the PC's file() is None) the drawing alone, full size. v1: the drawing at the lens's defaults. */
static inline wlp_card wlp_pick(const wlp_pack &p, const wlp_shot &s)
{
    const bool known = s.lens <= 0 || (uint32_t)s.lens <= p.n_lens; /* a lens past the pack's: nothing of its own */
    const int lens = s.lens > 0 ? s.lens : 0;
    const uint32_t draw = known ? wlp_draw(p, lens) : 0u;
    uint32_t photo = 0;
    if (s.kind == WLP_K_LENS)
        photo = lens > 0 ? wlp_photo(p, lens) : wlp_named_off(p, WLP_ROUND);
    else if (s.kind != WLP_K_AMOUNT)
        photo = wlp_named_off(p, wlp_named_of(s));
    wlp_card c = photo ? wlp_card{photo, draw, 0} : wlp_card{draw, 0u, 0};
    c.lens = c.big && known ? lens : 0;
    return c;
}
/* the card's pictures into big and corner (WLP_BLOB bytes each; corner untouched when the card has none), read by
 * rd(void *dst, size_t n, uint64_t off) -> bool. false: a read failed (no card) */
template <class R>
static inline bool wlp_read_card(R &&rd, const wlp_card &c, uint8_t *big, uint8_t *corner)
{
    return c.big && rd(big, (size_t)WLP_BLOB, (uint64_t)c.big) && (!c.corner || rd(corner, (size_t)WLP_BLOB, (uint64_t)c.corner));
}

/* ---- BC1 ---- */
static inline void wlp_565(uint32_t c, uint8_t out[3])
{
    const uint32_t r = c >> 11 & 31u, g = c >> 5 & 63u, b = c & 31u;
    out[0] = (uint8_t)(r << 3 | r >> 2), out[1] = (uint8_t)(g << 2 | g >> 4), out[2] = (uint8_t)(b << 3 | b >> 2);
}
/* one block: 16 pixels, rows of 4, RGB. c0 > c1: four colours (2/3 and 1/3 between them); else three and black */
static inline void wlp_bc1_block(const uint8_t *b, uint8_t px[16][3])
{
    const uint32_t c0 = wlp_u16(b), c1 = wlp_u16(b + 2), bits = wlp_u32(b + 4);
    uint8_t k[4][3];
    wlp_565(c0, k[0]);
    wlp_565(c1, k[1]);
    for (int i = 0; i < 3; i++)
    {
        const uint32_t e0 = k[0][i], e1 = k[1][i];
        if (c0 > c1)
            k[2][i] = (uint8_t)((2u * e0 + e1) / 3u), k[3][i] = (uint8_t)((e0 + 2u * e1) / 3u);
        else
            k[2][i] = (uint8_t)((e0 + e1) / 2u), k[3][i] = 0;
    }
    for (int j = 0; j < 16; j++)
        memcpy(px[j], k[bits >> (2 * j) & 3u], 3);
}
/* a canvas texel (premultiplied RGBA, 0..65535, as menu_draw.h's) of an opaque colour */
static inline void wlp_texel(uint16_t *t, const uint8_t c[3])
{
    t[0] = (uint16_t)(c[0] * 257u), t[1] = (uint16_t)(c[1] * 257u), t[2] = (uint16_t)(c[2] * 257u), t[3] = 65535u;
}
/* a picture into the canvas (WLP_W x WLP_H texels) */
static inline void wlp_decode(const uint8_t *blob, uint16_t *cv)
{
    uint8_t px[16][3];
    for (uint32_t by = 0; by < WLP_H / 4u; by++)
        for (uint32_t bx = 0; bx < WLP_W / 4u; bx++)
        {
            wlp_bc1_block(blob + 8u * (by * (WLP_W / 4u) + bx), px);
            for (uint32_t j = 0; j < 16; j++)
                wlp_texel(cv + 4u * ((size_t)(by * 4u + j / 4u) * WLP_W + bx * 4u + j % 4u), px[j]);
        }
}
/* a picture as RGB bytes (WLP_TMP_BYTES) */
static inline void wlp_decode_rgb(const uint8_t *blob, uint8_t *rgb)
{
    uint8_t px[16][3];
    for (uint32_t by = 0; by < WLP_H / 4u; by++)
        for (uint32_t bx = 0; bx < WLP_W / 4u; bx++)
        {
            wlp_bc1_block(blob + 8u * (by * (WLP_W / 4u) + bx), px);
            for (uint32_t j = 0; j < 16; j++)
                memcpy(rgb + 3u * ((size_t)(by * 4u + j / 4u) * WLP_W + bx * 4u + j % 4u), px[j], 3);
        }
}

/* ---- the card ---- */
static const uint8_t WLP_PINK[3] = {0xF0, 0x7C, 0xA6}; /* the Settings page's own pink (lens_picture.rs rim) */
/* a pink frame WLP_RIM wide just inside the box (x0, y0, w, h) of the canvas */
static inline void wlp_rim(uint16_t *cv, uint32_t x0, uint32_t y0, uint32_t w, uint32_t h)
{
    for (uint32_t y = y0; y < y0 + h; y++)
        for (uint32_t x = x0; x < x0 + w; x++)
            if (x < x0 + WLP_RIM || y < y0 + WLP_RIM || x >= x0 + w - WLP_RIM || y >= y0 + h - WLP_RIM)
                wlp_texel(cv + 4u * ((size_t)y * WLP_W + x), WLP_PINK);
}
/* the drawing (RGB, WLP_W x WLP_H) made small into the lower right corner: each texel the mean of the drawing's
 * texels under it */
static inline void wlp_corner(uint16_t *cv, const uint8_t *rgb)
{
    const uint32_t x0 = WLP_W - WLP_CW, y0 = WLP_H - WLP_CH;
    for (uint32_t j = 0; j < WLP_CH; j++)
    {
        const uint32_t sy0 = j * WLP_H / WLP_CH, sy1 = ((j + 1u) * WLP_H + WLP_CH - 1u) / WLP_CH;
        for (uint32_t i = 0; i < WLP_CW; i++)
        {
            const uint32_t sx0 = i * WLP_W / WLP_CW, sx1 = ((i + 1u) * WLP_W + WLP_CW - 1u) / WLP_CW;
            uint32_t sum[3] = {0, 0, 0}, n = 0;
            for (uint32_t y = sy0; y < sy1; y++)
                for (uint32_t x = sx0; x < sx1; x++, n++)
                    for (int k = 0; k < 3; k++)
                        sum[k] += rgb[3u * ((size_t)y * WLP_W + x) + (uint32_t)k];
            const uint8_t c[3] = {(uint8_t)((sum[0] + n / 2u) / n), (uint8_t)((sum[1] + n / 2u) / n),
                                  (uint8_t)((sum[2] + n / 2u) / n)};
            wlp_texel(cv + 4u * ((size_t)(y0 + j) * WLP_W + x0 + i), c);
        }
    }
    wlp_rim(cv, x0, y0, WLP_CW, WLP_CH);
}
/* the caption's strip: the top WLP_CAP_H rows a third as bright (a photo's black bar stays black) */
static inline void wlp_strip(uint16_t *cv)
{
    for (size_t i = 0; i < (size_t)WLP_CAP_H * WLP_W; i++)
        for (int k = 0; k < 3; k++)
            cv[4u * i + (size_t)k] = (uint16_t)(cv[4u * i + (size_t)k] / 3u);
}
/* the card into the canvas (WLP_W x WLP_H texels, opaque): big, the strip when it has a caption, the corner's drawing
 * (null: none; tmp: WLP_TMP_BYTES), the rim. The caption's text is the glue's (it has the font). */
static inline void wlp_compose(uint16_t *cv, const uint8_t *big, const uint8_t *corner, bool caption, uint8_t *tmp)
{
    wlp_decode(big, cv);
    if (caption)
        wlp_strip(cv);
    if (corner)
    {
        wlp_decode_rgb(corner, tmp);
        wlp_corner(cv, tmp);
    }
    wlp_rim(cv, 0, 0, WLP_W, WLP_H);
}
/* the caption: "<number> <name>", plain ASCII (others as spaces) and its name cut, its last letter a '.', until it fits
 * max_w px as text_w(const char *) measures it (as wf_menu.h wfl_line does the help's) */
template <class TW>
static inline void wlp_caption(char *out, size_t cap, int num, const char *name, float max_w, TW &&text_w)
{
    char nm[96];
    size_t k = 0;
    for (const char *q = name ? name : ""; *q && k + 1 < sizeof(nm); q++)
        nm[k++] = *q >= 0x20 && *q < 0x7f ? *q : ' ';
    nm[k] = 0;
    for (;;)
    {
        if (snprintf(out, cap, "%d %s", num, nm) < 0) /* cut to cap (gcc's truncation warning: the result is used) */
            out[0] = 0;
        if (k <= 2 || text_w(out) <= max_w) /* a letter and its '.' at least */
            break;
        nm[--k] = 0, nm[k - 1] = '.';
    }
}
