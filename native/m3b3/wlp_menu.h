/* wlp_menu.h - the lens picture card's glue (#37, THIET-KE-PCTAB-1217 4.4-4.6): which rows have it, the 150 ms rest,
 * the pack's file, the card drawn into the menu's canvas. menu.inc holds its memory, its menu-thread step and its layer
 * (all payload-only); everything here is host-tested in tests/menu_test.cpp (made-up pictures only).
 *
 * PRIVATE pack (wlp.h): a build has the card only where setup.sh stages this file - never a public cut (TESTER=1);
 * wf_menu.h then leaves WF_CAP_LENSPIC out of WF_CAPS (WF_HAVE_LENSPIC 0) and menu.inc compiles none of it.
 * Needs menu_draw.h (and with it wf_menu.h) before it. */
#pragma once
#include "wlp.h"
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

/* where (display tiles, 30 x 17 of 128 px): the ViceFX menu's card left of the panel (MD_TX0 20, MD_TY0 4), its top
 * two tiles below the panel's top; the game's Settings tab's (L3) lower right */
#define WLP_TW (WLP_W / 128u)
#define WLP_TH (WLP_H / 128u)
#define WLP_TX0 (MD_TX0 - WLP_TW) /* 16 */
#define WLP_TY0 6u
static_assert(WLP_TW == 4u && WLP_TH == 3u && WLP_TX0 == 16u, "the card: 4 x 3 tiles at (16, 6), Q7 (a)");
/* L3: over the game's Settings tab, while the ViceFX menu is closed - tiles (22, 11), the lower right. AN ASSUMPTION
 * (THIET-KE-PCTAB-1217 4.6 [A]): probe K5 (a 4K screenshot of each tab) was not run, so the game's own rows or text
 * may lie under it. It overlaps the menu's tiles: menu.inc never shows it with the menu open */
#define WLP_TAB_TX0 22u
#define WLP_TAB_TY0 11u
static_assert(WLP_TAB_TX0 + WLP_TW <= MD_BUF_TPR && WLP_TAB_TY0 + WLP_TH <= 17u, "the tab's card in the display buffer");

/* memory, in menu.inc's one block (MENU_MEM_BYTES): the card's two pictures in the display format, as the menu's own
 * (two, so the present thread blends one while the menu thread converts the other), and the pack's index
 * (WLP_INDEX_MAX at most; the rest of the 64 KiB is 4.4's room for the file's bytes, unused) - 1 984 KiB, 4.4's figure
 * for 512 x 384 */
#define WLP_COL_BYTES ((size_t)WLP_TW * WLP_TH * MD_TILE_TEXELS * 4u)
#define WLP_ALPHA_BYTES ((size_t)WLP_TW * WLP_TH * MD_TILE_TEXELS)
#define WLP_IX_BYTES 65536u
#define WLP_MEM_BYTES (2u * WLP_COL_BYTES + 2u * WLP_ALPHA_BYTES + WLP_IX_BYTES)
static_assert(WLP_MEM_BYTES == 1984u * 1024u, "the card's memory: 1 984 KiB (THIET-KE-PCTAB-1217 4.4, Q7 (a))");
static_assert(WLP_IX_BYTES >= WLP_INDEX_MAX && WLP_COL_BYTES % 64u == 0 && WLP_ALPHA_BYTES % 64u == 0,
              "the index fits; every part a multiple of 64 bytes");
#define WLP_MENU_MEM_BEFORE 25165888u /* menu.inc's MENU_MEM_BYTES without the card (24 576 KiB + 64) */
/* the card's bytes in the menu's one canvas, used on the menu thread between the other pictures (as the stats
 * pictures share it): the card, its two pictures as read, the drawing before it is made small */
#define WLP_CV_BIG ((size_t)WLP_W * WLP_H * 8u)
#define WLP_CV_CORNER (WLP_CV_BIG + WLP_BLOB)
#define WLP_CV_TMP (WLP_CV_CORNER + WLP_BLOB)
#define WLP_CV_NEED (WLP_CV_TMP + WLP_TMP_BYTES)
static_assert(WLP_CV_NEED <= (size_t)MD_W * MD_H * 8u, "the card's room fits the menu's canvas");

#define WLP_REST_NS 150000000ull    /* a card is read once its pick has rested this long (a held Left: 14 lenses a second) */
#define WLP_RECHECK_NS 2000000000ull /* the pack's size and time looked at again, at most this often, while a card is asked */

/* ---- which rows: the PC's ten pictured rows less the studio (#27 dropped), and All lenses (PS5 only, a lens list as
 * Lens is) ---- */
static inline int wlp_row_kind(int id)
{
    switch (id)
    {
    case WF_R_LENS:
    case WF_R_LENSALL:
        return WLP_K_LENS;
    case WF_R_AMT:
        return WLP_K_AMOUNT;
    case WF_R_ANA:
        return WLP_K_ANA;
    case WF_R_STREAK:
    case WF_R_SSTR:
    case WF_R_SCOL:
        return WLP_K_STREAK;
    case WF_R_DOF:
        return WLP_K_BLUR;
    case WF_R_DSTOP:
    case WF_R_DSCALE:
        return WLP_K_APERTURE;
    default:
        return -1;
    }
}
/* the shot of row id as the page now holds it (the PC's lens_shot, settings_tab.rs): false, the row has no card. The
 * streak's strength is never 0 here (its least is 0.25), the depth of field's amount never 0 (0.5 at least) */
static inline bool wlp_shot_of_kind(int k, const wf_page &g, wlp_shot &s)
{
    if (k < WLP_K_LENS || k > WLP_K_APERTURE)
        return false;
    s = wlp_shot{};
    s.kind = k;
    s.lens = wfl_live(g);
    s.squeeze_x100 = WFL_ANA_X100[g.ana >= 0 && g.ana < WFL_NANA ? g.ana : 0];
    s.streak = g.streak > 0;
    s.flare = g.streak == WL_STREAK_FLARE;
    s.blue = g.scol == 0; /* BLUE; OWN (the light's) and AMBER are warm, as the PC's */
    s.blur = wfd_on(g); /* #21 D3: CINEMATICS too, as the PC's film::lens_shot (its Dof knob on) */
    return true;
}
static inline bool wlp_shot_of(int id, const wf_page &g, wlp_shot &s)
{
    return wlp_shot_of_kind(wlp_row_kind(id), g, s);
}
/* the card a row of this kind wants (L3: the game's Settings tab's rows, by stab_card.h's kind): none without the cap
 * or a pack */
static inline wlp_card wlp_want(uint32_t caps, int kind, const wf_page &g, const wlp_pack &p)
{
    wlp_shot s;
    if ((caps & WF_CAP_LENSPIC) == 0u || !p.ix || !wlp_shot_of_kind(kind, g, s))
        return wlp_card{};
    return wlp_pick(p, s);
}
/* the ViceFX menu's card: the row under the cursor (its id on page) -> the card wanted; none (big 0) without the cap,
 * with the menu closed, off the WindyFilm pages, on another row, or without a pack */
static inline wlp_card wlp_menu_want(uint32_t caps, bool open, int page, int id, const wf_page &g, const wlp_pack &p)
{
    if (!open || !wf_page_is_wf(page))
        return wlp_card{};
    return wlp_want(caps, wlp_row_kind(id), g, p);
}

/* ---- the 150 ms rest (4.5): a card is shown once it has been the one wanted for WLP_REST_NS; until then the card
 * on show stays. None wanted: hidden at once ---- */
enum
{
    WLP_HOLD, /* keep what is on show */
    WLP_HIDE,
    WLP_SHOW /* show r.want */
};
struct wlp_rest
{
    wlp_card want;
    uint64_t since;
    bool any;
};
static inline int wlp_rest_step(wlp_rest &r, const wlp_card &c, uint64_t now_ns)
{
    if (!c.big)
    {
        r.any = false;
        return WLP_HIDE;
    }
    if (!r.any || !wlp_same(r.want, c))
    {
        r.want = c, r.since = now_ns, r.any = true;
        return WLP_HOLD;
    }
    return now_ns - r.since >= WLP_REST_NS ? WLP_SHOW : WLP_HOLD;
}

/* ---- the file ---- */
struct wlp_file
{
    wlp_pack p = {};          /* p.ix null: no pack */
    int64_t size = -2, mtime = 0; /* as last looked at: -2 never, -1 no file */
    uint64_t looked = 0;
    bool ever = false;
    const char *why = nullptr; /* why there is no pack (null: there is one) */
};
/* looks at the pack at most every WLP_RECHECK_NS; its header and index into ix (WLP_IX_BYTES) when its size or time
 * changed. true: the pack came or went just now (the caller says so once, f.why or the pack's numbers) */
static inline bool wlp_file_poll(wlp_file &f, const char *path, uint8_t *ix, uint64_t now_ns)
{
    if (f.ever && now_ns - f.looked < WLP_RECHECK_NS)
        return false;
    f.ever = true, f.looked = now_ns;
    struct stat st;
    if (stat(path, &st) != 0)
    {
        const bool said = f.size == -1;
        f.p = wlp_pack{}, f.size = -1, f.mtime = 0, f.why = "no file: no card";
        return !said;
    }
    if ((int64_t)st.st_size == f.size && (int64_t)st.st_mtime == f.mtime)
        return false;
    f.size = (int64_t)st.st_size, f.mtime = (int64_t)st.st_mtime, f.p = wlp_pack{};
    const int fd = open(path, O_RDONLY);
    if (fd < 0)
    {
        f.why = "could not be opened";
        return true;
    }
    const size_t want = (uint64_t)st.st_size < WLP_IX_BYTES ? (size_t)st.st_size : (size_t)WLP_IX_BYTES;
    size_t got = 0;
    while (got < want)
    {
        const ssize_t r = pread(fd, ix + got, want - got, (off_t)got);
        if (r <= 0)
            break;
        got += (size_t)r;
    }
    close(fd);
    f.why = got < want ? "could not be read" : wlp_open(f.p, ix, got, (uint64_t)st.st_size);
    return true;
}
/* a card's pictures out of the file (big and corner: WLP_BLOB bytes each); false: a read failed */
static inline bool wlp_file_card(const char *path, const wlp_card &c, uint8_t *big, uint8_t *corner)
{
    const int fd = open(path, O_RDONLY);
    if (fd < 0)
        return false;
    const auto rd = [fd](void *dst, size_t n, uint64_t off) {
        size_t got = 0;
        while (got < n)
        {
            const ssize_t r = pread(fd, (uint8_t *)dst + got, n - got, (off_t)(off + got));
            if (r <= 0)
                return false;
            got += (size_t)r;
        }
        return true;
    };
    const bool ok = wlp_read_card(rd, c, big, corner);
    close(fd);
    return ok;
}

/* ---- the drawing (the menu thread): the card's pictures as read sit in the canvas at WLP_CV_BIG / WLP_CV_CORNER ---- */
#define WLP_CAP_X 12.f
#define WLP_CAP_Y 6.f
/* the caption of lens `lens` (none: ""): its number and its list.tsv name, plain ASCII, within the strip */
static inline void wlp_caption_of(char *out, size_t cap, const wf_page &g, int lens)
{
    out[0] = 0;
    if (lens <= 0)
        return;
    const int at = wfl_index(g, lens);
    wlp_caption(out, cap, lens, at >= 0 ? g.l[at].name : "", (float)WLP_W - 2.f * WLP_CAP_X,
                [](const char *s) { return md_text_w(MF_HELP, s, 0.f); });
}
/* the card into the canvas's first WLP_W x WLP_H texels: big, the strip and caption (none: ""), the corner's drawing */
static inline void wlp_draw_card(uint16_t *cv, bool corner, const char *caption)
{
    uint8_t *const b = (uint8_t *)cv;
    const bool cap = caption && *caption;
    g_md_cw = (int)WLP_W, g_md_ch = (int)WLP_H;
    wlp_compose(cv, b + WLP_CV_BIG, corner ? b + WLP_CV_CORNER : nullptr, cap, b + WLP_CV_TMP);
    if (cap)
        md_text(cv, MF_HELP, WLP_CAP_X, WLP_CAP_Y, caption, MD_WHITE, 0.f);
}
