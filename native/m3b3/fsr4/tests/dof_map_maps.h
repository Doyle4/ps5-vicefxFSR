/* dof_map_maps.h - dofmap 1 (notes-2/dofmap/FABLE-DOFMAP-DESIGN.md 5): made-up bokeh maps (no lens data), each as a
 * one-lens WLD1 file fed through the real loader (wl_mini_read, wlg_bake, wl_map_pack), and the PC's glass_map read
 * from the half-float table wlg_bake makes (rows 0-127 bilinear, row 130's texels 1 and 2) - the reference, independent
 * of the packed bytes and the header. Shared by dof_map_test.cpp and wl_lens_test.cpp (test G). */
#pragma once
#include "../wl_lens.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <vector>

enum MapKind
{
    MAP_DISC,   /* a round disc */
    MAP_CAT,    /* a cat's eye: two discs' overlap, its box about 0.7 wide */
    MAP_STAR,   /* a five-point star, a point up */
    MAP_DROP,   /* an egg heavier toward +x: tells the direction and the mirror */
    MAP_RING,   /* a disc with a bright rim (texels over 1: the light path) */
    MAP_SQUARE, /* white to the map's edge */
    MAP_EMPTY,  /* nothing: no map */
    MAP_N
};
static const char *const MAP_NAME[MAP_N] = {"disc", "cat's eye", "star", "drop", "ring", "square", "empty"};

/* the value (0..255) at a map place (texel units, 0..128) */
static inline float map_value(int kind, float x, float y)
{
    const float dx = x - 64.0f, dy = y - 64.0f, r = sqrtf(dx * dx + dy * dy);
    switch (kind)
    {
    case MAP_DISC:
        return r < 50.0f ? 200.0f : 0.0f;
    case MAP_CAT:
    {
        const float a = (dx - 18.8f) * (dx - 18.8f) + dy * dy, b = (dx + 18.8f) * (dx + 18.8f) + dy * dy;
        return a < 55.0f * 55.0f && b < 55.0f * 55.0f ? 200.0f : 0.0f;
    }
    case MAP_STAR:
    {
        /* the star polygon: 10 corners, outer 56, inner 24, even-odd */
        float vx[10], vy[10];
        for (int i = 0; i < 10; i++)
        {
            const float t = -1.5707963f + 3.14159265f * (float)i / 5.0f, rr = (i & 1) ? 24.0f : 56.0f;
            vx[i] = rr * cosf(t), vy[i] = rr * sinf(t);
        }
        bool in = false;
        for (int i = 0, j = 9; i < 10; j = i++)
            if ((vy[i] > dy) != (vy[j] > dy) && dx < (vx[j] - vx[i]) * (dy - vy[i]) / (vy[j] - vy[i]) + vx[i])
                in = !in;
        return in ? 200.0f : 0.0f;
    }
    case MAP_DROP:
    {
        const float ex = x - 60.0f, er = sqrtf(ex * ex + dy * dy), c = er > 0.0f ? ex / er : 1.0f;
        if (er >= 42.0f * (1.0f + 0.3f * c))
            return 0.0f;
        const float v = 60.0f + 170.0f * (x - 30.0f) / 85.0f;
        return v < 60.0f ? 60.0f : v > 230.0f ? 230.0f : v;
    }
    case MAP_RING:
        return r < 44.0f ? 90.0f : r < 50.0f ? 240.0f : 0.0f;
    case MAP_SQUARE:
        return 255.0f;
    default:
        return 0.0f;
    }
}
/* the map's bytes, each texel the mean of 4 x 4 points (anti-aliased edges) */
static inline void map_make(int kind, uint8_t m[WL_MAP_BYTES])
{
    for (int y = 0; y < (int)WLG_SIDE; y++)
        for (int x = 0; x < (int)WLG_SIDE; x++)
        {
            float s = 0.0f;
            for (int j = 0; j < 4; j++)
                for (int i = 0; i < 4; i++)
                    s += map_value(kind, (float)x + ((float)i + 0.5f) / 4.0f, (float)y + ((float)j + 0.5f) / 4.0f);
            m[y * WLG_SIDE + x] = (uint8_t)lroundf(s / 16.0f);
        }
}
/* biotar (notes-2/biotar FABLE-BIOTAR-DESIGN.md 6): a made-up swirl map (no lens data) - an ellipse of half sides a x 60
 * (along x, the field radius once turned) and 60 texels at (64, 64), level 190 rising to 250 at its -x side, a haze of 6
 * out to 1.15 of it; each texel the mean of 4 x 4 points (its edge anti-aliased). a 0.726 is an unsqueezed twin */
static inline void bio_map(float a, uint8_t m[WL_MAP_BYTES])
{
    const float hx = a * 60.0f;
    for (int y = 0; y < (int)WLG_SIDE; y++)
        for (int x = 0; x < (int)WLG_SIDE; x++)
        {
            float s = 0.0f;
            for (int j = 0; j < 4; j++)
                for (int i = 0; i < 4; i++)
                {
                    const float u = ((float)x + ((float)i + 0.5f) / 4.0f - 64.0f) / hx;
                    const float v = ((float)y + ((float)j + 0.5f) / 4.0f - 64.0f) / 60.0f, d = sqrtf(u * u + v * v);
                    s += d < 1.0f ? 190.0f + 60.0f * fmaxf(-u, 0.0f) : d < 1.15f ? 6.0f : 0.0f;
                }
            m[y * WLG_SIDE + x] = (uint8_t)lroundf(s / 16.0f);
        }
}
/* a one-lens WLD1 file around a map: no fall-off, no blur, no fringe, no distortion; its own stop `own` */
static inline std::vector<uint8_t> map_wld(const uint8_t map[WL_MAP_BYTES], float own)
{
    const uint32_t L = 1, M = 1, n = 2;
    const size_t each = 88 + 24 * (size_t)n;
    std::vector<uint8_t> b(16 + each + WL_MAP_BYTES, 0);
    memcpy(b.data(), "WLD1", 4);
    memcpy(b.data() + 4, &L, 4);
    memcpy(b.data() + 8, &M, 4);
    memcpy(b.data() + 12, &n, 4);
    const auto put = [&](size_t at, float v) { memcpy(b.data() + at, &v, 4); };
    snprintf((char *)b.data() + 16, 40, "MADE-UP MAP");
    put(16 + 40, own), put(16 + 44, 1.0f); /* the stop, the crop; the rest 0 */
    for (uint32_t j = 0; j < n; j++)
    {
        put(16 + 88 + 4 * (0 * n + j), 1.0f); /* the light */
        for (int c = 0; c < 3; c++)
            put(16 + 88 + 4 * ((3 + c) * n + j), 1.0f); /* the tint */
    }
    memcpy(b.data() + 16 + each, map, WL_MAP_BYTES);
    return b;
}
/* a forward reader over a file in memory */
struct MapRd
{
    const std::vector<uint8_t> *f;
    size_t at = 0;
    bool operator()(void *p, size_t n)
    {
        if (at + n > f->size())
            return false;
        if (p)
            memcpy(p, f->data() + at, n);
        at += n;
        return true;
    }
};
/* a lens through the loader: the whole table (wlg_bake), its rows 128-130, the map's half (wl_map_pack) */
struct MapBaked
{
    std::vector<uint32_t> table, half;
    uint32_t c3[WL_HALF_WORDS];
    bool ok = false; /* the bake went; pack: wl_map_pack's answer */
    bool pack = false;
};
static uint8_t g_map_mini[WL_MINI_MAX];
static inline MapBaked map_bake(const std::vector<uint8_t> &file, uint32_t lens, int stop, int ana = 100)
{
    MapBaked o;
    o.table.assign(WLG_WORDS, 0u), o.half.assign(WM_HALF_WORDS, 0u);
    uint64_t bytes = 0;
    MapRd rd{&file};
    if (wl_mini_read(rd, file.size(), lens, g_map_mini, &bytes))
        return o;
    const wl_key k{(int)lens, 100, ana, 1777u, stop};
    if (wl_bake_curves(g_map_mini, bytes, 1, k, o.table.data(), o.c3))
        return o;
    o.ok = true;
    const uint32_t n = wlg_u(g_map_mini + 12);
    o.pack = wl_map_pack(g_map_mini + 16 + 88 + 24ull * n, o.c3, lens, o.half.data());
    return o;
}

/* ---- the reference: the PC's glass_map over the half-float table ---- */
static inline void tab_texel(const uint32_t *t, int x, int y, float v[4])
{
    const uint32_t w0 = t[2 * (y * WLG_SIDE + x)], w1 = t[2 * (y * WLG_SIDE + x) + 1];
    v[0] = wl_half_f(w0 & 0xffffu), v[1] = wl_half_f(w0 >> 16), v[2] = wl_half_f(w1 & 0xffffu), v[3] = wl_half_f(w1 >> 16);
}
/* rows 0-127's r, bilinear at a place in texels (the texture's SampleLevel at clamp(at, 0.5, 127.5) / size) */
static inline float tab_bil(const uint32_t *t, float ax, float ay)
{
    const float u = fminf(fmaxf(ax, 0.5f), 127.5f) - 0.5f, v = fminf(fmaxf(ay, 0.5f), 127.5f) - 0.5f;
    const int x0 = (int)u, y0 = (int)v, x1 = x0 < 127 ? x0 + 1 : 127, y1 = y0 < 127 ? y0 + 1 : 127;
    const float fx = u - (float)x0, fy = v - (float)y0;
    const auto r = [&](int x, int y) { return wl_half_f(t[2 * (y * WLG_SIDE + x)] & 0xffffu); };
    const float a = r(x0, y0) + (r(x1, y0) - r(x0, y0)) * fx, b = r(x0, y1) + (r(x1, y1) - r(x0, y1)) * fx;
    return a + (b - a) * fy;
}
/* glass_map(q, d, box, sides): q the place in the bokeh (its circle's radius 1), d the light's field place */
static inline float ref_glass_map(const uint32_t *t, float qx, float qy, float dx, float dy)
{
    float box[4], sides[4];
    tab_texel(t, 1, 130, box);
    tab_texel(t, 2, 130, sides);
    const float l = sqrtf(dx * dx + dy * dy);
    const float rx = l > 1e-4f ? dx / l : 1.0f, ry = l > 1e-4f ? dy / l : 0.0f;
    const float sl = fminf(fmaxf(l, 0.0f), 1.0f) * sides[3];
    const float px = (qx * rx + qy * ry) / (1.0f + (sides[0] - 1.0f) * sl);
    const float py = (qy * rx - qx * ry) / (1.0f + (sides[1] - 1.0f) * sl);
    const float ax = box[0] + px * box[2], ay = box[1] + py * box[3];
    if (!(ax >= 0.0f && ax <= 128.0f && ay >= 0.0f && ay <= 128.0f))
        return 0.0f;
    return tab_bil(t, ax, ay);
}
/* the kernel's read of the packed half (f4_dofg.comp), on the CPU: the map at a place in texels */
static inline float wm_bil(const uint32_t *h, float mx, float my)
{
    if (!(mx >= 0.0f && mx <= 128.0f && my >= 0.0f && my <= 128.0f))
        return 0.0f;
    const float cx = fminf(fmaxf(mx, 0.5f), 127.5f) - 0.5f, cy = fminf(fmaxf(my, 0.5f), 127.5f) - 0.5f;
    const int ix = (int)cx < 126 ? (int)cx : 126, iy = (int)cy < 126 ? (int)cy : 126;
    const float fx = cx - (float)ix, fy = cy - (float)iy;
    const uint32_t w = h[WM_HEAD + (uint32_t)(iy * WLG_SIDE + ix)];
    const float t0 = (float)(w & 255u), t1 = (float)(w >> 8 & 255u), t2 = (float)(w >> 16 & 255u), t3 = (float)(w >> 24);
    const float a = t0 + (t1 - t0) * fx, b = t2 + (t3 - t2) * fx;
    float ione;
    memcpy(&ione, &h[WM_W_IONE], 4);
    return (a + (b - a) * fy) * ione;
}
