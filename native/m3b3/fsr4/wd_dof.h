/* wd_dof.h - Step B, the depth of field (THIET-KE-DOF-B-1217.md): the plain parts fsr4_f4.inc uses, host-tested by
 * tests/wd_dof_test.cpp. No console code, no game offsets (those are in the private wl_subject.h).
 *
 * B1: the FSR4 block's dispatch order as a list. f4_build_slot walks it; the barrier counts the timestamps go after come
 * from it too. With no depth of field the list is the order the block had before, step for step. */
#pragma once
#include <stddef.h>
#include <stdint.h>

/* the kinds of step a block has, in the order they can come */
enum wd_step_kind : uint8_t
{
    WD_S_EXP = 0, /* f4_exp.comp, one group */
    WD_S_HIST,    /* 2b: the history's rescale */
    WD_S_CHAIN,   /* the chain's kernel q */
    WD_S_RC1,     /* Step B: the first RCAS pass (its own UBO copy) */
    WD_S_DOF,     /* Step B: D0..D5 (q) */
    WD_S_HAL,     /* WindyFilm 5b: halation / bloom / streak pass q */
    WD_S_GTILE,   /* WindyFilm 5a: the grain template */
    WD_S_RCAS,    /* the last RCAS pass (the block's UBO) */
    WD_S_PASS,    /* FILM-TAA: f4_pass.comp, the TAA output into the mu-law copy (last: the values above keep theirs) */
};
struct wd_step
{
    uint8_t kind, q;
};
#define WD_NDOF 6 /* D0 focus, D1 circles, D2 tiles, D3 spread, D4 gather, D5 apply */
/* exposure + hist + 14 kernels + first pass + 6 + 40 halation passes + template + last pass = 65 */
#define WD_MAXSTEPS 80

/* the plan word a block is built with (s.dof): 0 = no depth of field, the block as before */
#define WD_IN 1u  /* the six DOF dispatches */
#define WD_RC1 2u /* + the first RCAS pass in front of them */
#define WD_RC2 4u /* + the last RCAS pass behind the halation and the template */

struct wd_plan_in
{
    int nk;        /* the chain's kernels (1..) */
    bool hist;     /* 2b's rescale after the exposure */
    bool rcas;     /* without DOF: the block has its (one) RCAS dispatch */
    bool gtile;    /* the grain template's dispatch (only with an RCAS dispatch) */
    int nhal;      /* the halation passes (only with an RCAS dispatch) */
    uint32_t dof;  /* WD_IN | WD_RC1 | WD_RC2, or 0 */
    int taa = 0;   /* FILM-TAA: 0 an FSR4 block; 1 a TAA-film block (no chain, no hist); 2 the same with PASS */
};

/* the steps in run order; returns their count (every dispatch ends with its barrier: the block's barrier count), or 0
 * when the plan cannot be a block (no chain, too many steps).
 * FILM-TAA (FABLE-FILM-TAA-DESIGN.md 10, step 2): with in.taa the block runs after the game's TAA with no FSR4 chain:
 * EXP, [PASS], then the FSR4 list's tail from the depth of field on, step for step; nk and hist are not read and an
 * EXP-only list (1) is a block. With in.taa == 0 every list is the one before (wd_dof_test's frozen hash) */
static inline int wd_order(const wd_plan_in &in, wd_step out[WD_MAXSTEPS])
{
    if ((!in.taa && in.nk < 1) || in.nhal < 0)
        return 0;
    int n = 0;
    const bool dof = (in.dof & WD_IN) != 0u;
    const bool last = dof ? (in.dof & WD_RC2) != 0u : in.rcas;
    const int nhal = dof || in.rcas ? in.nhal : 0;
    const bool gtile = (dof || in.rcas) && in.gtile;
    const int head = in.taa ? (in.taa == 2 ? 2 : 1) : in.nk + 2;
    if (head + (dof ? 1 + WD_NDOF : 0) + nhal + 2 > WD_MAXSTEPS)
        return 0;
    out[n++] = {WD_S_EXP, 0};
    if (in.taa)
    {
        if (in.taa == 2)
            out[n++] = {WD_S_PASS, 0};
    }
    else
    {
        if (in.hist)
            out[n++] = {WD_S_HIST, 0};
        for (int k = 0; k < in.nk; k++)
            out[n++] = {WD_S_CHAIN, (uint8_t)k};
    }
    if (dof)
    {
        if (in.dof & WD_RC1)
            out[n++] = {WD_S_RC1, 0};
        for (int q = 0; q < WD_NDOF; q++)
            out[n++] = {WD_S_DOF, (uint8_t)q};
    }
    for (int q = 0; q < nhal; q++)
        out[n++] = {WD_S_HAL, (uint8_t)q};
    if (gtile)
        out[n++] = {WD_S_GTILE, 0};
    if (last)
        out[n++] = {WD_S_RCAS, 0};
    return n;
}

/* the barrier count right after the last step of `kind` (a timestamp put there runs once that step is done); 0 when the
 * list has no such step */
static inline uint32_t wd_after(const wd_step *s, int n, uint8_t kind)
{
    uint32_t at = 0;
    for (int d = 0; d < n; d++)
        if (s[d].kind == kind)
            at = (uint32_t)d + 1u;
    return at;
}

/* FILM-TAA: where the "last passes" stamp goes - after the chain's last kernel (FSR4), else after PASS, else after the
 * exposure (a TAA-film block) */
static inline uint32_t wd_chain_end(const wd_step *s, int n)
{
    const uint32_t c = wd_after(s, n, WD_S_CHAIN);
    if (c)
        return c;
    const uint32_t p = wd_after(s, n, WD_S_PASS);
    return p ? p : wd_after(s, n, WD_S_EXP);
}
/* FILM-TAA 8.2: is a TAA-film block wanted - a film or the colour grade on, or the Depth of field row not OFF with the
 * depth of field made, a lens or a lens effect (those follow the row: wd_lens_gate). With the row CINEMATICS ONLY and
 * nothing else on, the blocks are EXP-only: the cinematic test runs once an inserted block, so one must go in */
static inline bool wd_taa_want(bool film, bool color, int dof_row, bool dof_made, bool lens, bool geo, bool vig)
{
    return film || color || (dof_row != 0 && (dof_made || lens || geo || vig));
}
/* FILM-TAA 2.2: does a TAA-film block need PASS - only for a bent read (the lens, barrel / aberration / radial blur);
 * film, grain, halation and vignettes work on the TAA output in place */
static inline bool wd_taa_pass(bool rcas_ok, bool lens, bool geo)
{
    return rcas_ok && (lens || geo);
}

/* ---- B2: the layout, the constants, the easing, the plan (THIET-KE-DOF-B-1217.md 4.1, 5.1, 6.1) ---- */
#include <math.h>
#include <string.h>

/* wf_h at a quarter of the output: A (the quarter picture, later the gathered), B (the spread), M (the circle as a half
 * float in bits 0-15, the cover x 255 in bits 16-23, dofedge's SPLIT bit 24 and EDGE bit 25), T (each 8 x 8 tile's
 * largest circle, a float's bits). One word a
 * pixel in every region: no two threads write one word */
struct wd_layout
{
    uint32_t W4, H4, TW, TH, N, T; /* W4 x H4: the DOF grid (a quarter, or a half with ds 2) */
    uint32_t offA, offB, offM, offT, words;
    uint32_t ds; /* output pixels a DOF texel: 4 Quarter, 2 Half (dofhalf, FABLE-DOFHALF-DESIGN.md 1) */
};
#define WD_TILE 8u /* quarter pixels: a tile is 32 output pixels in both qualities (8 x 4, 16 x 2) */
/* false: no output, a `ds` other than 4 or 2, or the regions do not fit `room_words` (then no DOF at this output) */
static inline bool wd_layout_at(uint32_t W, uint32_t H, uint32_t room_words, wd_layout *o, uint32_t ds = 4u)
{
    if (W == 0u || H == 0u || W > 16384u || H > 16384u || (ds != 4u && ds != 2u))
        return false;
    wd_layout l;
    const uint32_t tile = WD_TILE * 4u / ds;
    l.W4 = (W + ds - 1u) / ds, l.H4 = (H + ds - 1u) / ds;
    l.TW = (l.W4 + tile - 1u) / tile, l.TH = (l.H4 + tile - 1u) / tile;
    l.N = l.W4 * l.H4, l.T = l.TW * l.TH;
    l.offA = 0u, l.offB = l.N, l.offM = 2u * l.N, l.offT = 3u * l.N;
    l.words = 3u * l.N + l.T;
    l.ds = ds;
    if (l.words > room_words)
        return false;
    *o = l;
    return true;
}

/* the constants of one DOF dispatch (std140, 128 bytes: the kernels' `K` block) */
struct wd_k
{
    uint32_t a[4]; /* W, H, W4, H4 */
    uint32_t b[4]; /* RW, RH, TW, TH */
    uint32_t c[4]; /* mode (f4_dofa: 0 focus, 1 circles, 2 tiles), flags, the gather's loop cap, offA */
    uint32_t d[4]; /* offB, offM, offT, the lens curves' base (0 or 384) */
    float e[4];    /* ZA, ZB, COCS, COCMAX */
    float f[4];    /* FOCM (metres, 0 auto), FRATE, SPIRAL, EDGE (W4 with a lens, else 0) */
    float g[4];    /* BOOST, BOOST_AT, SUBJ_M (metres, 0 none), film_k */
    float h[4];    /* aspect, squeeze, preExposure, G (DOF texels a quarter pixel: 1 Quarter, 2 Half) */
};
static_assert(sizeof(wd_k) == 128, "the kernels' K block: 8 x 16 bytes");
static_assert(offsetof(wd_k, e) == 64 && offsetof(wd_k, f) == 80 && offsetof(wd_k, g) == 96 && offsetof(wd_k, h) == 112,
              "std140: each vec4 / uvec4 on its own 16 bytes");
/* flags (c[1]) */
#define WD_F_LENS 1u    /* a lens is on: depth read bent (wl_warp), the lens's edge blur added */
#define WD_F_TINT 2u    /* the debug tint (green in focus, red in front, blue behind) */
#define WD_F_NOTINV 4u  /* the depth is NOT inverted (1 far) */
#define WD_F_RESTART 8u /* the focus starts over (no easing from the last) */
#define WD_F_MAP 16u    /* dofmap: the lens's measured bokeh in D4 (only with WD_F_LENS: wd_k_make) */
#define WD_F_SUBJ 32u   /* THE CHARACTER is picked (log only) */
/* dofmap: the bokeh map's table as f4_dofg.comp reads it (wd_dof.glsl WM_HEAD / WM_HALF_WORDS; wl_lens.h's WM_* made
 * by wl_map_pack - each header checks the other's when both are in) */
#define WD_WM_HEAD 16u
#define WD_WM_HALF_WORDS 16400u
#ifdef WM_HALF_WORDS
static_assert(WD_WM_HEAD == WM_HEAD && WD_WM_HALF_WORDS == WM_HALF_WORDS, "wd_dof.h's map sizes are wl_lens.h's");
#endif
/* the modes of f4_dofa.comp (c[0]) */
#define WD_M_FOCUS 0u
#define WD_M_CIRCLES 1u
#define WD_M_TILES 2u
/* the six slices of a block (0-5 the dispatches D0..D5) and the first RCAS pass's UBO copy (6), 256 bytes each */
#define WD_NSLICE 7u
#define WD_SLICE 256u
#define WD_SLICE_RC1 6u

/* the rows and switches the constants come from */
struct wd_k_in
{
    uint32_t W, H, RW, RH;  /* output, render */
    uint32_t scale_pct;     /* Amount of blur x 100 (50 .. 600; 0: the edge blur only) */
    uint32_t stop_row;      /* Aperture: 0 as the lens, else the f-number x 100 */
    bool lens;              /* a lens is on */
    float lens_own;         /* its own widest stop (wl_glass.h, at least 0.5), when on */
    uint32_t lens_base;     /* the curves' half: 0 or 384 (the bokeh map's: the same half) */
    bool map;               /* dofmap: that half holds the lens's bokeh map (read only with `lens`) */
    float squeeze;          /* the anamorphic's (1 none) */
    float tan_y;            /* the field of view's tan (half, vertical); 0: 0.577 */
    float znear, zfar;      /* the depth's planes, metres; 0: 0.05 / 10000 */
    bool not_inverted;      /* the depth is 1 far */
    uint32_t reads;         /* the gather's reads at the largest circle (32 .. 160; 0: 64) */
    uint32_t boost_pct;     /* Bokeh boost x 100 (0 off) */
    uint32_t boostat_pct;   /* Boost threshold x 100 */
    int32_t focus_cm;       /* Focus: 0 AUTO, -1 THE CHARACTER, else centimetres */
    bool tint;              /* the debug tint */
};
#define WD_TAN_Y 0.577f
#define WD_ZNEAR 0.05f /* the game's near plane (the console probe 12-17, the camera frame's planes); 0.15 put every
                        * distance at 3 x */
#define WD_ZFAR 10000.0f
#define WD_READS 64u
/* Aperture: the row's f-number, never under 0.7 nor under the lens's own; AS THE LENS (0, the default): the lens's own
 * (no lens: 1.4) */
static inline float wd_stop(uint32_t stop_row, bool lens, float lens_own)
{
    const float own = lens && lens_own > 0.0f ? lens_own : 0.0f;
    if (stop_row == 0u)
        return own > 0.0f ? fmaxf(own, 0.7f) : 1.4f;
    return fmaxf(fmaxf((float)stop_row * 0.01f, 0.7f), own);
}
static inline uint32_t wd_reads(uint32_t r)
{
    return r == 0u ? WD_READS : r < 32u ? 32u : r > 160u ? 160u : r;
}
/* trioplan 3 (notes-2/trioplan FABLE-TRIOPLAN-DESIGN.md 3.4): the Bokeh boost a block takes, x 100 - the row's, at least
 * the lens's own (the PC's d.boost[0].max(l.boost)). The lens's is 0 for every lens of the owner's file (only the extra
 * lenses' file gives one), so nothing changes for them; the Boost threshold stays the row's */
static inline uint32_t wd_boost_pct(int row_pct, int lens_pct)
{
    const int r = row_pct > 0 ? row_pct : 0, l = lens_pct > 0 ? lens_pct : 0;
    return (uint32_t)(r > l ? r : l);
}
/* a block's constants, mode 0, the live words (FRATE, SUBJ_M, film_k, the restart flag) 0: the render thread writes
 * them at the insert */
static inline void wd_k_make(const wd_k_in &in, const wd_layout &L, wd_k *k)
{
    memset(k, 0, sizeof(*k));
    k->a[0] = in.W, k->a[1] = in.H, k->a[2] = L.W4, k->a[3] = L.H4;
    const uint32_t Wq = (in.W + 3u) / 4u; /* circles stay in quarter pixels at either quality */
    k->b[0] = in.RW, k->b[1] = in.RH, k->b[2] = L.TW, k->b[3] = L.TH;
    const uint32_t reads = wd_reads(in.reads);
    const float spiral = 2.0f * (float)reads;
    k->c[0] = WD_M_FOCUS;
    k->c[1] = (in.lens ? WD_F_LENS : 0u) | (in.tint ? WD_F_TINT : 0u) | (in.not_inverted ? WD_F_NOTINV : 0u) |
              (in.focus_cm == -1 ? WD_F_SUBJ : 0u) | (in.lens && in.map ? WD_F_MAP : 0u);
    k->c[2] = reads + 16u;
    k->c[3] = L.offA;
    k->d[0] = L.offB, k->d[1] = L.offM, k->d[2] = L.offT, k->d[3] = in.lens ? in.lens_base : 0u;
    const float n = in.znear > 0.0f ? in.znear : WD_ZNEAR, f = in.zfar > n ? in.zfar : WD_ZFAR;
    k->e[0] = n / (f - n);
    k->e[1] = n * f / (f - n);
    const float ty = in.tan_y > 0.01f && in.tan_y < 50.0f ? in.tan_y : WD_TAN_Y;
    const float tx = ty * (float)in.W / (float)in.H;
    const float stop = wd_stop(in.stop_row, in.lens, in.lens_own);
    /* quarter pixels a dioptre: 0.5 f^2 / (N x 36 mm) x the quarter width, f = 18 mm / tan_x (the PC's, at a quarter) */
    k->e[2] = 0.036f * (float)Wq * ((float)in.scale_pct * 0.01f) / (8.0f * stop * tx * tx);
    k->e[3] = fmaxf(0.0125f * (float)Wq, 4.0f);
    k->f[0] = in.focus_cm > 0 ? (float)in.focus_cm * 0.01f : 0.0f;
    k->f[2] = spiral;
    k->f[3] = in.lens ? (float)Wq : 0.0f;
    k->g[0] = (float)in.boost_pct * 0.01f;
    k->g[1] = (float)in.boostat_pct * 0.01f;
    k->h[0] = (float)in.W / (float)in.H;
    k->h[1] = in.squeeze >= 1.0f ? in.squeeze : 1.0f;
    k->h[2] = 1.0f; /* WF_PRE_EXPOSURE */
    k->h[3] = L.ds == 2u ? 2.0f : 1.0f;
}
/* the dioptres of a depth value as the kernels take them (flag 4: 1 far) */
static inline float wd_dio(const wd_k &k, float d)
{
    if (k.c[1] & WD_F_NOTINV)
        d = 1.0f - d;
    const float v = (d + k.e[0]) / k.e[1];
    return v > 0.0f ? (v < 100.0f ? v : 100.0f) : 0.0f;
}

/* the focus's easing at this frame time (seconds since the block before went in): 1 - 0.92^(60 dt), 0.080 at 60 fps,
 * 0.154 at 30; dt held in 1/240 .. 0.5 s. A longer gap (or none known) starts the focus over */
static inline float wd_frate(double dt, bool *restart)
{
    *restart = !(dt > 0.0) || dt > 0.5;
    const double t = dt < 1.0 / 240.0 ? 1.0 / 240.0 : dt > 0.5 ? 0.5 : dt;
    return (float)(1.0 - pow(0.92, 60.0 * t));
}

/* the Depth of field row: 0 OFF, 1 CINEMATICS ONLY (while the cinematic test says so: wd_cine.h, the render thread's
 * state), 2 WHOLE GAME */
static inline bool wd_now(int dof_row, bool in_cutscene)
{
    return dof_row == 2 || (dof_row == 1 && in_cutscene);
}
/* lens 12-18 (the owner: "ca CA, software, vinagate nua may cai day luc chon cinematic only, off dof cung phai work luon
 * theo preset chu"; the PC's film.rs plan of 12-18): the lens's own look follows the Depth of field row as the blur does.
 * While wd_now says no, a block gets none of it - the measured lens (lens Step A's word: its bend, colour fringes and
 * fall-off) and LENSFX's eight floats (aberration, barrel, radial blur, softlens's lens softness, the two vignettes) are
 * 0; else they are as asked.
 * The film, its halation, bloom, mist, grain and streak do not follow the row */
static inline uint32_t wd_lens_gate(int dof_row, bool in_cutscene, uint32_t lens_word, float fx[8])
{
    if (wd_now(dof_row, in_cutscene))
        return lens_word;
    for (int i = 0; i < 8; i++)
        fx[i] = 0.0f;
    return 0u;
}
/* the plan word of a block: what it gets beside the chain */
struct wd_plan_q
{
    bool want;    /* f4_dof_wanted(), the kernels, the sets, the room, the layout fits, wd_now */
    bool rcas_ok; /* the RCAS kernel and its sets */
    bool sharp, colour, lens;
    bool film; /* a film colour or one of its effects (G1: halation, bloom, mist, streak, grain) */
    bool geo, vig; /* LENSFX (wx_fx.h): the reads' geometry (barrel, aberration, radial blur), a vignette */
    bool ev = false;   /* O17 (THIET-KE-EV-1218.md): the live exposure - only the last pass (wd_split_ubo) */
    bool soft = false; /* softlens: lens softness (after the blur: the last pass) */
};
static inline uint32_t wd_plan(const wd_plan_q &q)
{
    if (!q.want)
        return 0u;
    const bool rc1 = q.rcas_ok && (q.sharp || q.colour || q.lens || q.geo); /* LENSFX: the picture bent before the blur */
    const bool rc2 = q.rcas_ok && (q.film || q.lens || q.vig || q.ev || q.soft); /* ... darkened, softened after it;
                                                                                   * O17's exposure */
    return WD_IN | (rc1 ? WD_RC1 : 0u) | (rc2 ? WD_RC2 : 0u);
}

/* the M word (the GPU packs it with packHalf2x16): the circle in quarter pixels, the cover 0..1 */
static inline uint16_t wd_half(float v)
{
    uint32_t b;
    memcpy(&b, &v, 4);
    const uint32_t s = b >> 16 & 0x8000u;
    const int32_t e = (int32_t)(b >> 23 & 255u) - 127 + 15;
    const uint32_t m = b & 0x7fffffu;
    if (e <= 0)
        return (uint16_t)s;
    if (e >= 31)
        return (uint16_t)(s | 0x7bffu);
    const uint32_t h = ((uint32_t)e << 10 | m >> 13) + (m >> 12 & 1u);
    return (uint16_t)(s | (h < 0x7bffu ? h : 0x7bffu));
}
static inline float wd_unhalf(uint16_t h)
{
    const uint32_t s = (uint32_t)(h & 0x8000u) << 16, e = h >> 10 & 31u, m = h & 1023u;
    uint32_t b;
    if (e == 0u)
    {
        const float v = (float)m * (1.0f / 16777216.0f);
        return s ? -v : v;
    }
    b = s | (e + 112u) << 23 | m << 13;
    float v;
    memcpy(&v, &b, 4);
    return v;
}
static inline uint32_t wd_mpack(float coc, float cover)
{
    const float c = cover > 0.0f ? (cover < 1.0f ? cover : 1.0f) : 0.0f;
    return (uint32_t)wd_half(coc) | (uint32_t)(c * 255.0f + 0.5f) << 16;
}
static inline float wd_mcoc(uint32_t m) { return wd_unhalf((uint16_t)(m & 0xffffu)); }
static inline float wd_mcover(uint32_t m) { return (float)(m >> 16 & 255u) * (1.0f / 255.0f); }
/* dofedge (FABLE-DOFEDGE-DESIGN.md 3): M's bit 24 (D1: the texel's own depths differ) and bit 25 (D4: bit 24 or a
 * circle step within its 3 x 3), as wd_dof.glsl */
#define WD_M_SPLIT 0x01000000u
#define WD_M_EDGE 0x02000000u

/* a CPU mirror of D0 (f4_dofa.comp mode 0): the focus state (dioptres, valid, target, 0) from the last one. dio: the
 * 16 points' dioptres (row by row, 4 a row) */
struct wd_fstate
{
    float fo, valid, target, pad;
};
static inline wd_fstate wd_focus_cpu(const wd_k &k, const float dio[16], wd_fstate last)
{
    const float m = k.f[0] > 0.0f ? k.f[0] : (k.g[2] > 0.0f ? k.g[2] : 0.0f);
    float target;
    if (m > 0.0f)
        target = 1.0f / m;
    else
    {
        /* the four nearest (largest dioptres), largest first, as f4_dofa.comp keeps them: the 4th is the target; a NaN
         * never enters (the PC's sort gives the same 4th of 16 good values) */
        float t[4] = {-1.0f, -1.0f, -1.0f, -1.0f};
        for (int i = 0; i < 16; i++)
        {
            const float v = dio[i];
            if (v > t[0])
                t[3] = t[2], t[2] = t[1], t[1] = t[0], t[0] = v;
            else if (v > t[1])
                t[3] = t[2], t[2] = t[1], t[1] = v;
            else if (v > t[2])
                t[3] = t[2], t[2] = v;
            else if (v > t[3])
                t[3] = v;
        }
        target = t[3];
    }
    if (!(target >= 0.0f) || isinf(target)) /* a bad depth (under four good points): the last focus stays */
        return last;
    const bool keep = last.valid > 0.5f && !(k.c[1] & WD_F_RESTART) && last.fo == last.fo && !isinf(last.fo);
    wd_fstate o;
    o.fo = keep ? last.fo + (target - last.fo) * k.f[1] : target;
    o.valid = 1.0f, o.target = target, o.pad = 0.0f;
    return o;
}
/* the 16 points' places (uv), as the PC's dof_focus */
static inline void wd_focus_uv(int i, float *u, float *v)
{
    *u = 0.38f + 0.06f * ((float)(i & 3) + 0.5f);
    *v = 0.30f + 0.125f * ((float)(i >> 2) + 0.5f);
}

/* the gather's spiral (f4_dofg.comp), walked on the CPU: its places out to R (quarter pixels; the places in DOF texels,
 * g of them a quarter pixel); returns the count */
static inline int wd_spiral(float R, float spiral, uint32_t cap, float *xs, float *ys, float squeeze = 1.0f, float g = 1.0f)
{
    const float fl = fminf(fmaxf(0.03125f * R * R, 0.5f / (g * g)), 0.5f);
    const float rs = fmaxf(fl, R * R / spiral);
    float r = rs * g, ang = 0.0f;
    int n = 0;
    for (uint32_t i = 0; i < cap && r < R + 0.5f / g; i++)
    {
        if (xs)
            xs[n] = cosf(ang) / squeeze * (r * g), ys[n] = sinf(ang) * (r * g);
        n++;
        ang += 2.39996323f;
        r += rs / r;
    }
    return n;
}

/* dofhalf: the DOF quality row (FABLE-DOFHALF-DESIGN.md 2.6) */
#define WD_Q_AUTO 0
#define WD_Q_QUARTER 1
#define WD_Q_HALF 2
/* the console by its direct memory, as menu.inc: 0 not known, 1 base PS5, 2 PS5 Pro */
static inline int wd_model_of(int64_t dms)
{
    return dms < (INT64_C(8) << 30) ? 0 : dms < (INT64_C(13056) << 20) ? 1 : 2;
}
/* is Half asked? AUTO: on a Pro only */
static inline bool wd_quality_half(int row, int model)
{
    return row == WD_Q_HALF || (row == WD_Q_AUTO && model == 2);
}

/* ---- B3: the two RCAS passes' UBO words (THIET-KE-DOF-B-1217.md 5.2-5.4) ---- */
/* byte 100's lens bits, as wl_lens.h (WL_WORD_*; the test checks they are the same) */
#define WD_WORD_ON 0x00200000u
#define WD_WORD_HALF 0x00400000u
#define WD_WORD_FLAT 0x00800000u    /* the picture is bent already: the last pass */
#define WD_WORD_NOLIGHT 0x01000000u /* no light fall-off: the first pass */
#define WD_UBO_BYTES 256u /* fsr4_f4.inc F4_UBO_BYTES: LENSFX's 192..223, hdrsdr's trim at 224..239, O17's 240..255 */
static_assert(WD_UBO_BYTES <= WD_SLICE, "the first pass's UBO copy fits its slice");
/* from the block's UBO as the render thread wrote it (main), the first pass's copy (slice 6: no film, no grain, no
 * light fall-off, no vignette) and the block's own words for the last pass (no sharpening, of byte 100 only the lens's
 * bits and "bent already" with a lens, no LENSFX geometry: the picture is bent already). `first` and `last` may be
 * `main` itself (last) */
static inline void wd_split_ubo(const uint8_t *main, uint8_t *first, uint8_t *last)
{
    uint32_t gw;
    memcpy(&gw, main + 100, 4);
    if (first)
    {
        if (first != main)
            memcpy(first, main, WD_UBO_BYTES);
        const uint32_t w1 = gw | WD_WORD_NOLIGHT, zero = 0u;
        memcpy(first + 100, &w1, 4);
        memcpy(first + 112, &zero, 4); /* the film word: never a film before the blur */
        memcpy(first + 120, &zero, 4); /* the grain word (the halation's bits with it: they have not run yet) */
        memset(first + 204, 0, 4);      /* softlens: fxa.w, no softness before the blur */
        memset(first + 208, 0, 16);     /* LENSFX fxb: no vignette before the blur */
        memset(first + 240, 0, 16);     /* O17: the exposure once, in the last pass */
    }
    if (last)
    {
        if (last != main)
            memcpy(last, main, WD_UBO_BYTES);
        const float s0 = 0.0f;
        const uint32_t w2 = (gw & (WD_WORD_ON | WD_WORD_HALF)) | (gw & WD_WORD_ON ? WD_WORD_FLAT : 0u);
        memcpy(last + 96, &s0, 4);
        memcpy(last + 100, &w2, 4);
        memset(last + 192, 0, 12); /* LENSFX fxa.xyz: bent in the first pass; fxa.w (softlens) kept: after the blur */
    }
}
