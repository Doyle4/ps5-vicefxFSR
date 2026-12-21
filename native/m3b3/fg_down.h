/* fg_down.h - frame generation at a render above MOTION's ring (option C, THIET-KE-FGC-1440-1217.md): the size gate
 * and the snapshot's downsample math, kept apart so the host test (tests/fg_down_test.cpp) builds them without the
 * payload. mvfg.inc's fg_render_size uses fg_size_pick; mvfg.comp's PASS 0 (MVFG_DOWNSNAP) does what fg_down_lo /
 * fg_down_hi / fg_down_win / fg_down_mv do, texel for texel (tests/fg_down_gpu_test.cpp compares the two).
 *
 * Beside FSR4 MOTION's passes are compiled for a 1920x1080 ring (mvfg_spv_f4i.h). A 2560x1440 render (the game's own
 * QUALITY 1440P launch) used to be refused (real frames only, option A's "ON: NEEDS 1080P"). Now pass 0 takes such a
 * source down to the ring as it snapshots it: each ring texel takes the nearest depth of the source texels its area
 * touches (2x2 at most up to 2x) and that same texel's motion, rescaled to ring pixels. Every later pass then sees an
 * ordinary 1920x1080 render. No memory is added: the ring, its buffers and its pool are the ones a 1080p render uses.
 *
 * fg_size_pick: sw x sh = the game's motion image; ring = the ring's size; down = this build's pass 0 can take a
 * larger source down (and the live kill switch /data/viceFx/ps5-fg-nodown is not set). Out: *w x *h = what the snapshot holds
 * and every pass runs at; *src = pass 0's pc.half_ ((sw << 16) | sh when taken down, 0 = the source is w x h).
 *   1. below 256x144: SMALL (refused, as always);
 *   2. within the ring: OK, the source as it is (the accepted range before C, unchanged);
 *   3. down, above the ring in both axes, at most FG_DOWN_MAXW x FG_DOWN_MAXH and 2x the ring, the ring's aspect: DOWN;
 *   4. anything else: BIG (refused: the menu's Frame gen row says ON: NEEDS 1080P). */
#pragma once
#include <stdint.h>
#include <string.h>

#define FG_DOWN_MAXW 2560u /* the game's own QUALITY launch; the game never renders above its launch size */
#define FG_DOWN_MAXH 1440u
enum
{
    FG_SZ_OK = 0,
    FG_SZ_DOWN = 1,
    FG_SZ_SMALL = 2,
    FG_SZ_BIG = 3
};

static inline int fg_size_pick(uint32_t sw, uint32_t sh, uint32_t ring_w, uint32_t ring_h, bool down, uint32_t *w,
                               uint32_t *h, uint32_t *src)
{
    *w = sw;
    *h = sh;
    *src = 0u;
    if (sw < 256u || sh < 144u)
        return FG_SZ_SMALL;
    if (sw <= ring_w && sh <= ring_h)
        return FG_SZ_OK;
    if (down && sw > ring_w && sh > ring_h && sw <= FG_DOWN_MAXW && sh <= FG_DOWN_MAXH && sw <= 2u * ring_w &&
        sh <= 2u * ring_h && (uint64_t)sw * ring_h == (uint64_t)sh * ring_w)
    {
        *w = ring_w;
        *h = ring_h;
        *src = (sw << 16) | sh;
        return FG_SZ_DOWN;
    }
    return FG_SZ_BIG;
}

/* the source texels ring texel o's area [o * s / d, (o + 1) * s / d) touches, s = source size, d = ring size (s >= d):
 * lo .. hi, two texels at most while s <= 2d (at 4:3: {0,1} {1,2} {2,3} {4,5}, period 3 -> 4); every source texel is in
 * some footprint. uint32 is enough: 1920 * 2560 < 2^23 */
static inline uint32_t fg_down_lo(uint32_t o, uint32_t s, uint32_t d)
{
    return (o * s) / d;
}
static inline uint32_t fg_down_hi(uint32_t o, uint32_t s, uint32_t d)
{
    const uint32_t v = ((o + 1u) * s - 1u) / d;
    return v < s - 1u ? v : s - 1u;
}

/* NaN or Inf (mvfg.comp bad_float) */
static inline bool fg_down_bad(float x)
{
    uint32_t u;
    memcpy(&u, &x, 4);
    return (u & 0x7f800000u) == 0x7f800000u;
}

/* which of the four taps (c0 = (lo x, lo y), c1 = (hi x, lo y), c2 = (lo x, hi y), c3 = (hi x, hi y)) wins: the nearest
 * depth (reversed Z: the largest), the first on a tie; a NaN / Inf depth never beats a finite one. Motion AND depth are
 * both taken from the winner - never mixed across texels */
static inline int fg_down_win(const float d[4])
{
    int win = 0;
    float bd = d[0];
    for (int i = 1; i < 4; i++)
        if (d[i] > bd || (fg_down_bad(bd) && !fg_down_bad(d[i])))
        {
            win = i;
            bd = d[i];
        }
    return win;
}

/* the winner's motion (render pixels of the sw-wide source) into ring pixels (dw wide): NaN / Inf -> the game's
 * no-motion value (-10000, -10000), *bad = 1; longer than the source is wide (the sky's -10000 marker among them):
 * left exactly as the game wrote it, *lng = 1 ("long" at the source stays "long" at the ring); else x dw / sw. With
 * sw == dw the vector is returned bit for bit (x 1.0) */
static inline void fg_down_mv(float mv[2], uint32_t sw, uint32_t dw, int *bad, int *lng)
{
    *bad = 0;
    *lng = 0;
    if (fg_down_bad(mv[0]) || fg_down_bad(mv[1]))
    {
        mv[0] = -10000.0f;
        mv[1] = -10000.0f;
        *bad = 1;
        return;
    }
    if (mv[0] * mv[0] + mv[1] * mv[1] > (float)sw * (float)sw)
    {
        *lng = 1;
        return;
    }
    const float k = (float)dw / (float)sw;
    mv[0] *= k;
    mv[1] *= k;
}
