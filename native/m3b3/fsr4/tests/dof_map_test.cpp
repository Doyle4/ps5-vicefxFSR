/* dof_map_test.cpp - dofmap 1 (notes-2/dofmap/FABLE-DOFMAP-DESIGN.md 5): the gather (f4_dofg.comp) takes the lens's
 * measured bokeh map, with the REAL kernels on lavapipe in dof_edge_test.cpp's harness. The maps are made here
 * (dof_map_maps.h: a disc, a cat's eye, a star, a drop, a ring with a bright rim, a white square, an empty one), each
 * a one-lens WLD1 file through wl_mini_read, wlg_bake and wl_map_pack. The reference: the PC's dof_gather + dof_cover +
 * glass_map transcribed on the CPU over the half-float table of wlg_bake, run with the very samples the GPU took (B, M,
 * T read back after the run; D4 leaves them as D3 wrote them but M's cover bits) - independent of the packed bytes and
 * the header.
 *   A  no map: 48739e6's kernels against the tree's, Quarter and Half, dofhalf's A matrix, the flag clear with the
 *      16-byte stand-in and with a whole map bound, and the flag set with every circle at most 1 / G: the picture and
 *      every scratch word bit for bit;
 *   B  the shape (Quarter): a lamp on a black plane at one circle (8, 12, 16 behind, 12 in front) at five places, each
 *      map: every A texel against the reference, the over-half mask's IoU, the centroid, the second moments' axis and
 *      ratio; the drop's mirror in front of the focus; the white square lights nothing beyond the map;
 *   C  the light: a flat field stays flat within 1.5 % (an even map; the drop and the ring as the reference, whose own
 *      formula biases them: report()); a lamp's sum against the reference's and (the disc) against round bokeh; a 2x
 *      squeeze keeps the sum and halves the width;
 *   D  Half: B and C at G 2 with the same bounds; Half against Quarter in output pixels (the shapes the frame does not
 *      cut); sane, nothing past the scratch;
 *   E  the halves: the map in half 1 with kd.w 384 gives half 0's picture bit for bit; noise in the other half nothing;
 *   F  the stop: opening 0.5 against 1, the corner lamp's radial / tangential spread against the reference's change,
 *      the middle lamp's shape unchanged (its light moves as the reference's: test_f).
 * With WL_DIR set, the lens numbers after the two folders are read from WL_DIR/windylens.wld where it is (B at two
 * places; nothing printed but the numbers).
 * usage: dof_map_test <48739e6 spv dir> <tree spv dir> [lens ...] */
#define DOF_EDGE_NO_MAIN
#include "dof_edge_test.cpp"
#include "dof_map_maps.h"

/* ---------------------------------------------------------------- the block's constants */
static const float COCS_M = 64.0f, COCMAX_M = 20.0f, LAMP = 400.0f;
struct MapK
{
    bool on = false;      /* WD_F_MAP */
    uint32_t base = 0u;   /* kd.w */
    float cocs = 0.0f;    /* > 0: e[2] */
    float cocmax = 0.0f;  /* > 0: e[3] */
    float squeeze = 0.0f; /* > 0: h[1] */
};
static MapK g_mk;
static wd_k g_lastk;
static void map_kfix(wd_k *k)
{
    if (g_mk.on)
        k->c[1] |= WD_F_MAP, k->d[3] = g_mk.base;
    if (g_mk.cocs > 0.0f)
        k->e[2] = g_mk.cocs;
    if (g_mk.cocmax > 0.0f)
        k->e[3] = g_mk.cocmax;
    if (g_mk.squeeze > 0.0f)
        k->h[1] = g_mk.squeeze;
    g_lastk = *k;
}
/* the depth whose circle (quarter px) is c, the focus at Z_SUBJ */
static float z_circ(float c) { return 1.0f / (1.0f / Z_SUBJ - c / COCS_M); }

/* ---------------------------------------------------------------- the scenes */
/* the lamp places, Quarter texels of the 96 x 54 grid (the middle at 48, 27): the middle, 6 texels off it (the turn's
 * hard place), mid right, near the top-left corner, straight below */
static const int NPL = 5;
static const int PL[NPL][2] = {{47, 26}, {53, 26}, {78, 26}, {10, 9}, {47, 42}};
/* a black plane at circle c, a lamp at place pl: 4 x 4 px over the Quarter texel; at Half 2 x 2 px on the same middle
 * (it straddles four Half texels: Half and Quarter then see the lamp at one field place - near the middle the turn
 * moves 3 degrees for a pixel); pl < 0: none. flat > 0: the plane that bright, no lamp */
static void make_lamp(Scene &s, float c, int pl, float flat = 0.0f)
{
    s.kind = K_FARFLAT;
    s.rgb.assign((size_t)W * H * 3u, flat);
    s.cov.assign((size_t)W * H, 0.0f);
    s.covn.assign((size_t)W * H, 0.0f);
    s.depth.assign((size_t)RW * RH, depth_of(z_circ(c)));
    if (flat > 0.0f || pl < 0)
        return;
    const uint32_t side = g_ds == 4u ? 4u : 2u, at = g_ds == 4u ? 0u : 1u;
    const uint32_t x0 = 4u * (uint32_t)PL[pl][0] + at, y0 = 4u * (uint32_t)PL[pl][1] + at;
    for (uint32_t y = y0; y < y0 + side; y++)
        for (uint32_t x = x0; x < x0 + side; x++)
            for (int k = 0; k < 3; k++)
                s.rgb[((size_t)y * W + x) * 3u + (size_t)k] = LAMP;
}
/* the lamp's middle in DOF texels */
static void lamp_mid(int pl, float *x, float *y)
{
    const float f = g_ds == 4u ? 1.0f : 2.0f;
    *x = ((float)PL[pl][0] + 0.5f) * f, *y = ((float)PL[pl][1] + 0.5f) * f;
}

/* ---------------------------------------------------------------- the scratch and the reference */
static void hunpack(uint32_t u, float c[3])
{
    c[0] = from_half((uint16_t)((u & 0x7ffu) << 4)), c[1] = from_half((uint16_t)(((u >> 11) & 0x7ffu) << 4));
    c[2] = from_half((uint16_t)((u >> 22) << 5));
}
static float lum3(const float c[3]) { return 0.30f * c[0] + 0.59f * c[1] + 0.11f * c[2]; }
/* the GPU's gathered picture (A) as luminance, W4 x H4 */
static std::vector<float> gpu_a(const Out &o)
{
    std::vector<float> L(g_L.N);
    for (uint32_t i = 0; i < g_L.N; i++)
    {
        float c[3];
        hunpack(o.hal[g_L.offA + i], c);
        L[i] = lum3(c);
    }
    return L;
}
static float mixf(float a, float b, float t) { return a + (b - a) * t; }
static float sat(float v) { return v < 0.0f ? 0.0f : v > 1.0f ? 1.0f : v; }
/* the PC's gather on the CPU over the scratch the GPU's D3 left (B, M's circles, T) with the block's constants k; the
 * map's table t (null, or k without WD_F_MAP: round bokeh); the luminance of A, W4 x H4 */
static std::vector<float> ref_a(const Out &o, const wd_k &k, const uint32_t *t)
{
    const int W4 = (int)k.a[2], H4 = (int)k.a[3], TW = (int)k.b[2], TH = (int)k.b[3];
    const float G = k.h[3], sq = k.h[1];
    const int g = (int)G, n = (int)ceilf(k.e[3] / 8.0f);
    const uint32_t offB = k.d[0], offM = k.d[1], offT = k.d[2];
    const bool gm = t && (k.c[1] & WD_F_MAP);
    float sides[4] = {1.0f, 1.0f, 1.0f, 1.0f};
    if (t)
        tab_texel(t, 2, 130, sides);
    const float aspect = (float)W4 / (float)H4 / sq, al = sqrtf(aspect * aspect + 1.0f);
    const auto M = [&](int x, int y) { return wd_mcoc(o.hal[offM + (uint32_t)(y * W4 + x)]); };
    std::vector<float> L((size_t)W4 * H4);
    for (int y = 0; y < H4; y++)
        for (int x = 0; x < W4; x++)
        {
            const uint32_t i = (uint32_t)(y * W4 + x);
            const float c0 = M(x, y), s0 = fabsf(c0);
            const int tx0 = x >> (2 + g), ty0 = y >> (2 + g);
            float R = 0.0f;
            for (int ty = -n; ty <= n; ty++)
                for (int tx = -n; tx <= n; tx++)
                {
                    const int ux = std::clamp(tx0 + tx, 0, TW - 1), uy = std::clamp(ty0 + ty, 0, TH - 1);
                    float tm;
                    memcpy(&tm, &o.hal[offT + (uint32_t)(uy * TW + ux)], 4);
                    if (tm >= (float)((std::max(abs(tx), abs(ty)) - 1) * 8))
                        R = std::max(R, tm);
                }
            R = std::min(R, k.e[3]);
            float acc[3];
            hunpack(o.hal[offB + i], acc);
            if (!(R >= 0.5f))
            {
                L[i] = lum3(acc);
                continue;
            }
            float tot = 1.0f;
            const float rs = fmaxf(fminf(fmaxf(0.03125f * R * R, 0.5f / (G * G)), 0.5f), R * R / k.f[2]);
            float r = rs * G, ang = 0.0f;
            for (uint32_t kk = 0; kk < k.c[2] && r < R + 0.5f / G; kk++)
            {
                const float atx = (float)x + cosf(ang) / sq * (r * G), aty = (float)y + sinf(ang) * (r * G);
                const float fx = floorf(atx), fy = floorf(aty), ax = atx - fx, ay = aty - fy;
                const int x0 = std::clamp((int)fx, 0, W4 - 1), x1 = std::clamp((int)fx + 1, 0, W4 - 1);
                const int y0 = std::clamp((int)fy, 0, H4 - 1), y1 = std::clamp((int)fy + 1, 0, H4 - 1);
                const float cc[4] = {M(x0, y0), M(x1, y0), M(x0, y1), M(x1, y1)};
                float b[4][3];
                hunpack(o.hal[offB + (uint32_t)(y0 * W4 + x0)], b[0]);
                hunpack(o.hal[offB + (uint32_t)(y0 * W4 + x1)], b[1]);
                hunpack(o.hal[offB + (uint32_t)(y1 * W4 + x0)], b[2]);
                hunpack(o.hal[offB + (uint32_t)(y1 * W4 + x1)], b[3]);
                const int ni = (ay >= 0.5f ? 2 : 0) + (ax >= 0.5f ? 1 : 0);
                const float sa = cc[ni];
                const float cb = mixf(mixf(cc[0], cc[1], ax), mixf(cc[2], cc[3], ax), ay);
                float sc[3];
                for (int c = 0; c < 3; c++)
                    sc[c] = fabsf(cb - sa) < 0.5f ? mixf(mixf(b[0][c], b[1][c], ax), mixf(b[2][c], b[3][c], ax), ay) : b[ni][c];
                float ss = fabsf(sa);
                if (sa > c0)
                    ss = std::min(ss, 2.0f * s0);
                float cov = sat((ss - r) * G + 0.5f);
                if (gm)
                {
                    const float big = sat(ss * G - 1.0f);
                    if (big > 0.0f)
                    {
                        /* dof_cover: o, this pixel from the sample (quarter px), squeezed back; q = (sc < 0 ? -o : o) / s;
                         * the sample's field place, glass_field of its clip */
                        const float ox = -(atx - (float)x) / G * sq, oy = -(aty - (float)y) / G, s_ = fmaxf(ss, 1e-3f);
                        const float qx = (sa < 0.0f ? -ox : ox) / s_, qy = (sa < 0.0f ? -oy : oy) / s_;
                        const float clx = (atx + 0.5f) / (float)W4 * 2.0f - 1.0f, cly = (aty + 0.5f) / (float)H4 * 2.0f - 1.0f;
                        const float m = ref_glass_map(t, qx, qy, clx * aspect / al, cly / al);
                        cov = mixf(cov, sat(m), big);
                        const float prof = mixf(1.0f, fmaxf(m, 1.0f) * sides[2], big);
                        for (int c = 0; c < 3; c++)
                            sc[c] *= prof;
                    }
                }
                for (int c = 0; c < 3; c++)
                    acc[c] += mixf(acc[c] / tot, sc[c], cov);
                tot += 1.0f;
                ang += 2.39996323f;
                r += rs / r;
            }
            for (int c = 0; c < 3; c++)
                acc[c] = acc[c] / tot > 0.0f ? std::min(acc[c] / tot, 65000.0f) : 0.0f;
            L[i] = lum3(acc);
        }
    return L;
}

/* ---------------------------------------------------------------- the measures */
struct Shape
{
    float P = 0.0f, sum = 0.0f, cx = 0.0f, cy = 0.0f, sxx = 0.0f, syy = 0.0f, sxy = 0.0f;
    float ratio = 1.0f, axis = 0.0f; /* the moments' larger over smaller, the larger's angle (degrees, 0..180) */
};
/* the light's plateau (the median of the texels over a quarter of the peak), sum, centroid and second moments (DOF
 * texels; the plane is black) */
static Shape shape_of(const std::vector<float> &L)
{
    Shape s;
    float peak = 0.0f;
    for (float v : L)
        peak = std::max(peak, v);
    std::vector<float> top;
    double sw = 0.0, sx = 0.0, sy = 0.0;
    for (uint32_t y = 0; y < g_L.H4; y++)
        for (uint32_t x = 0; x < g_L.W4; x++)
        {
            const float v = std::max(L[(size_t)y * g_L.W4 + x], 0.0f);
            if (v > 0.25f * peak)
                top.push_back(v);
            sw += v, sx += v * ((double)x + 0.5), sy += v * ((double)y + 0.5);
        }
    std::sort(top.begin(), top.end());
    s.P = top.empty() ? 0.0f : top[top.size() / 2];
    s.sum = (float)sw;
    if (sw <= 0.0)
        return s;
    s.cx = (float)(sx / sw), s.cy = (float)(sy / sw);
    double xx = 0.0, yy = 0.0, xy = 0.0;
    for (uint32_t y = 0; y < g_L.H4; y++)
        for (uint32_t x = 0; x < g_L.W4; x++)
        {
            const double v = std::max(L[(size_t)y * g_L.W4 + x], 0.0f), dx = (double)x + 0.5 - s.cx, dy = (double)y + 0.5 - s.cy;
            xx += v * dx * dx, yy += v * dy * dy, xy += v * dx * dy;
        }
    s.sxx = (float)(xx / sw), s.syy = (float)(yy / sw), s.sxy = (float)(xy / sw);
    const double h = 0.5 * (s.sxx + s.syy), d = sqrt(0.25 * (s.sxx - s.syy) * (s.sxx - s.syy) + (double)s.sxy * s.sxy);
    s.ratio = (float)((h + d) / std::max(h - d, 1e-9));
    double a = 0.5 * atan2(2.0 * s.sxy, (double)s.sxx - s.syy) * 57.29577951;
    if (a < 0.0)
        a += 180.0;
    s.axis = (float)a;
    return s;
}
static float axis_diff(float a, float b)
{
    const float d = fabsf(a - b);
    return std::min(d, 180.0f - d);
}
/* GPU against the reference: the worst texel over the plateau, the over-half masks' IoU */
struct Cmp
{
    float worst = 0.0f, iou = 1.0f, dc = 0.0f, dax = 0.0f, drat = 0.0f, dsum = 0.0f;
};
static Cmp compare(const std::vector<float> &G, const std::vector<float> &R, const Shape &sg, const Shape &sr)
{
    Cmp c;
    size_t in = 0, un = 0;
    for (size_t i = 0; i < G.size(); i++)
    {
        c.worst = std::max(c.worst, fabsf(G[i] - R[i]) / std::max(sr.P, 1e-6f));
        const bool a = G[i] > 0.5f * sr.P, b = R[i] > 0.5f * sr.P;
        in += a && b, un += a || b;
    }
    c.iou = un ? (float)in / (float)un : 1.0f;
    c.dc = hypotf(sg.cx - sr.cx, sg.cy - sr.cy);
    c.dax = sr.ratio >= 1.1f ? axis_diff(sg.axis, sr.axis) : 0.0f; /* rounder than 1.1: no axis */
    c.drat = fabsf(sg.ratio / sr.ratio - 1.0f);
    c.dsum = fabsf(sg.sum / std::max(sr.sum, 1e-6f) - 1.0f);
    return c;
}
static void worst_of(Cmp &w, const Cmp &c)
{
    w.worst = std::max(w.worst, c.worst), w.iou = std::min(w.iou, c.iou), w.dc = std::max(w.dc, c.dc);
    w.dax = std::max(w.dax, c.dax), w.drat = std::max(w.drat, c.drat), w.dsum = std::max(w.dsum, c.dsum);
}
/* the field's direction at a DOF texel place (as glass_field) */
static void field_dir(float x, float y, float sq, float *rx, float *ry)
{
    const float aspect = (float)g_L.W4 / (float)g_L.H4 / sq, al = sqrtf(aspect * aspect + 1.0f);
    const float dx = ((x / (float)g_L.W4) * 2.0f - 1.0f) * aspect / al, dy = ((y / (float)g_L.H4) * 2.0f - 1.0f) / al;
    const float l = std::max(hypotf(dx, dy), 1e-6f);
    *rx = dx / l, *ry = dy / l;
}

/* ---------------------------------------------------------------- the suite at one quality (B, C; D is it at Half) */
static const float CIRC[4] = {8.0f, 12.0f, 16.0f, -12.0f};
static MapBaked g_bk[MAP_N];
struct QRes
{
    Cmp b[MAP_N];          /* B, the worst over circles and places */
    Cmp self;              /* the reference itself against the GPU with no map (round) */
    Shape sh[MAP_N][4][NPL]; /* the GPU's shapes */
    float drop_off[2][2];  /* the drop at mid right, circle +12 / -12: its centroid along the radius, GPU / reference */
    int sq_lit = 0, sq_ring = 0; /* the white square: texels lit where the reference has nothing, such texels within the
                                  * reach (where light up to the map's edge would leak without the bounds test) */
    float flat[MAP_N] = {}, flat_ref[MAP_N] = {}; /* C1: the flat field's worst |A - 1| */
    float lsum[MAP_N] = {}, disc_round = 0.0f; /* C2: |sum / reference's - 1|; the disc against round */
    float sq_sum = 0.0f, sq_wx = 0.0f, sq_wy = 0.0f; /* C3: 2x squeeze: sum ratio - 1, width ratios x / y */
    bool sane = true, guard = true;
};
static void map_on(int kind, uint32_t base = 0u)
{
    g_mk.on = true, g_mk.base = base;
    std::vector<uint32_t> w(2u * WM_HALF_WORDS, 0u);
    std::copy(g_bk[kind].half.begin(), g_bk[kind].half.end(), w.begin() + (base ? WM_HALF_WORDS : 0u));
    map_set(w.data(), w.size());
}
static void map_off(void)
{
    g_mk.on = false, g_mk.base = 0u;
    map_set(nullptr, 0);
}
static void suite(const Kern &k, QRes &q)
{
    Out o;
    Scene s;
    g_mk.cocs = COCS_M, g_mk.cocmax = COCMAX_M, g_mk.squeeze = 0.0f;
    /* the reference itself: no map, the GPU's round bokeh (every circle and place) */
    std::vector<float> round12; /* the mid right lamp at circle 12, round: C2 */
    map_off();
    for (int ci = 0; ci < 4; ci++)
        for (int pl = 0; pl < NPL; pl++)
        {
            make_lamp(s, CIRC[ci], pl);
            run(k, s, Z_SUBJ, o);
            const std::vector<float> G = gpu_a(o), R = ref_a(o, g_lastk, nullptr);
            worst_of(q.self, compare(G, R, shape_of(G), shape_of(R)));
            if (ci == 1 && pl == 2)
                round12 = G;
        }
    for (int kind = 0; kind < MAP_N; kind++)
    {
        if (kind == MAP_EMPTY)
            continue;
        map_on(kind);
        const uint32_t *t = g_bk[kind].table.data();
        for (int ci = 0; ci < 4; ci++)
            for (int pl = 0; pl < NPL; pl++)
            {
                make_lamp(s, CIRC[ci], pl);
                run(k, s, Z_SUBJ, o);
                q.sane = q.sane && sane(o), q.guard = q.guard && guard_ok(o);
                const std::vector<float> G = gpu_a(o), R = ref_a(o, g_lastk, t);
                const Shape sg = shape_of(G), sr = shape_of(R);
                const Cmp c = compare(G, R, sg, sr);
                worst_of(q.b[kind], c);
                q.sh[kind][ci][pl] = sg;
                float lx, ly, rx, ry;
                lamp_mid(pl, &lx, &ly);
                field_dir(lx, ly, 1.0f, &rx, &ry);
                if (kind == MAP_DROP && pl == 2 && (ci == 1 || ci == 3))
                {
                    q.drop_off[ci == 3][0] = (sg.cx - lx) * rx + (sg.cy - ly) * ry;
                    q.drop_off[ci == 3][1] = (sr.cx - lx) * rx + (sr.cy - ly) * ry;
                }
                if (kind == MAP_SQUARE)
                {
                    /* nothing lit where the PC's formula has nothing (the square's light stops at the map's edge): the
                     * texels dark in the reference within the reach's disc are the test (the square's corners reach
                     * 1.425 radii; without the bounds test the edge texels' 255 would light all of that disc) */
                    const float ss = fabsf(CIRC[ci]) * g_lastk.h[3], reach = 1.4251f;
                    for (uint32_t y = 0; y < g_L.H4; y++)
                        for (uint32_t x = 0; x < g_L.W4; x++)
                        {
                            const size_t i = (size_t)y * g_L.W4 + x;
                            const float dx = (float)x + 0.5f - lx, dy = (float)y + 0.5f - ly;
                            if (R[i] < 0.002f * sr.P)
                            {
                                q.sq_ring += hypotf(dx, dy) <= reach * ss;
                                q.sq_lit += G[i] > 0.02f * sr.P;
                            }
                        }
                }
                if (ci == 1 && pl == 2)
                {
                    q.lsum[kind] = fabsf(sg.sum / sr.sum - 1.0f);
                    if (kind == MAP_DISC)
                    {
                        const Shape s0 = shape_of(round12);
                        q.disc_round = fabsf(sg.sum / s0.sum - 1.0f);
                        /* C3: a 2x squeeze, the same lamp */
                        g_mk.squeeze = 2.0f;
                        run(k, s, Z_SUBJ, o);
                        g_mk.squeeze = 0.0f;
                        q.sane = q.sane && sane(o), q.guard = q.guard && guard_ok(o);
                        const Shape s2 = shape_of(gpu_a(o));
                        q.sq_sum = fabsf(s2.sum / sg.sum - 1.0f);
                        q.sq_wx = sqrtf(s2.sxx / sg.sxx), q.sq_wy = sqrtf(s2.syy / sg.syy);
                    }
                }
            }
        /* C1: a flat field at circle 12: the picture stays as it went in, at the middle, mid right and the corner */
        make_lamp(s, 12.0f, -1, 1.0f);
        run(k, s, Z_SUBJ, o);
        q.sane = q.sane && sane(o), q.guard = q.guard && guard_ok(o);
        const std::vector<float> G = gpu_a(o), R = ref_a(o, g_lastk, t);
        for (int pl : {0, 2, 3})
        {
            float lx, ly;
            lamp_mid(pl, &lx, &ly);
            for (int dy = -2; dy <= 2; dy++)
                for (int dx = -2; dx <= 2; dx++)
                {
                    const size_t i = (size_t)((int)ly + dy) * g_L.W4 + (size_t)((int)lx + dx);
                    q.flat[kind] = std::max(q.flat[kind], fabsf(G[i] - 1.0f));
                    q.flat_ref[kind] = std::max(q.flat_ref[kind], fabsf(R[i] - 1.0f));
                }
        }
    }
    map_off();
}

/* ---------------------------------------------------------------- A */
static int g_a_runs = 0, g_a_same = 0;
static void a_matrix(const Kern &ko, const Kern &kn, const char *what)
{
    const Kind kinds[] = {K_FAR, K_FARFLAT, K_WEDGE, K_FLAT, K_STRAW, K_NEAR, K_PLANE, K_NEARIN};
    const float G = g_ds == 4u ? 1.0f : 2.0f;
    int runs = 0, same = 0;
    Out oo, on;
    for (const Kind kd : kinds)
        for (int f = 0; f < 2; f++)
        {
            Scene s;
            make_scene(kd, f ? halton(3, 2) - 0.5f : 0.0f, f ? halton(3, 3) - 0.5f : 0.0f, s);
            for (int v = 0; v < 5; v++)
                for (int mode = 0; mode < 3; mode++) /* the stand-in, a whole map bound, the flag set at 1 / G */
                {
                    g_boost = (v & 1) ? 150u : 0u, g_lenson = (v & 2) != 0;
                    const float focus = v == 4 ? 6.0f : Z_SUBJ;
                    if (mode == 0)
                        map_off();
                    else
                    {
                        std::vector<uint32_t> w(2u * WM_HALF_WORDS);
                        std::copy(g_bk[MAP_STAR].half.begin(), g_bk[MAP_STAR].half.end(), w.begin());
                        std::copy(g_bk[MAP_RING].half.begin(), g_bk[MAP_RING].half.end(), w.begin() + WM_HALF_WORDS);
                        map_set(w.data(), w.size());
                    }
                    g_mk = MapK{};
                    if (mode == 2)
                        g_mk.on = true, g_mk.base = (v & 1) ? 384u : 0u, g_mk.cocmax = 0.9f / G;
                    run(ko, s, focus, oo);
                    run(kn, s, focus, on);
                    runs++;
                    const bool eq = oo.px == on.px && oo.hal == on.hal;
                    same += eq;
                    CHECK(eq, "A %s: scene %d frame %d variant %d mode %d: picture %s (half %zu), scratch %s", what, (int)kd, f,
                          v, mode, oo.px == on.px ? "equal" : "DIFFERS", first_diff(oo.px, on.px),
                          oo.hal == on.hal ? "equal" : "DIFFERS");
                }
        }
    g_boost = 0u, g_lenson = false, g_mk = MapK{};
    map_off();
    g_a_runs += runs, g_a_same += same;
    printf("  A %s against 48739e6: %d of %d runs bit for bit (picture and every scratch word; 80 scenes x stand-in / "
           "whole map / flag set at circles <= %.2f)\n", what, same, runs, 0.9 / G);
}

/* ---------------------------------------------------------------- the report and the bounds of B, C (and D) */
static void report(const char *what, const QRes &q)
{
    printf("  %s reference check (no map, round): worst texel %.4f of the plateau, IoU %.3f, centroid %.3f, ratio %.4f, "
           "sum %.4f\n", what, q.self.worst, q.self.iou, q.self.dc, q.self.drat, q.self.dsum);
    printf("  %s B  map        worst/P   IoU    centroid  axis deg  ratio   | C1 flat |A-1| (ref)  | C2 sum vs ref\n", what);
    for (int kind = 0; kind < MAP_N; kind++)
    {
        if (kind == MAP_EMPTY)
            continue;
        const Cmp &c = q.b[kind];
        printf("     %-10s  %.4f   %.4f  %.3f     %.2f      %.4f  |  %.4f (%.4f)        | %.4f\n", MAP_NAME[kind], c.worst,
               c.iou, c.dc, c.dax, c.drat, q.flat[kind], q.flat_ref[kind], q.lsum[kind]);
    }
    printf("  %s drop at mid right, centroid along the radius (texels): behind %+.3f (ref %+.3f), in front %+.3f (ref "
           "%+.3f)\n", what, q.drop_off[0][0], q.drop_off[0][1], q.drop_off[1][0], q.drop_off[1][1]);
    printf("  %s white square: %d texels lit (over 2 %% of the plateau) where the reference is dark (%d such within the "
           "reach)\n", what, q.sq_lit, q.sq_ring);
    printf("  %s C2 disc against round bokeh: sum %.4f off; C3 2x squeeze: sum %.4f off, width x %.3f, y %.3f\n", what,
           q.disc_round, q.sq_sum, q.sq_wx, q.sq_wy);
    CHECK(q.self.worst <= 0.03f && q.self.iou >= 0.97f, "%s: the reference is not the GPU's round gather (worst %.4f, IoU %.3f)",
          what, q.self.worst, q.self.iou);
    for (int kind = 0; kind < MAP_N; kind++)
    {
        if (kind == MAP_EMPTY)
            continue;
        const Cmp &c = q.b[kind];
        CHECK(c.worst <= 0.03f, "%s B %s: a texel %.4f of the plateau off the reference", what, MAP_NAME[kind], c.worst);
        CHECK(c.iou >= 0.97f, "%s B %s: IoU %.4f", what, MAP_NAME[kind], c.iou);
        CHECK(c.dc <= 0.25f, "%s B %s: centroid %.3f texels off", what, MAP_NAME[kind], c.dc);
        CHECK(c.dax <= 2.0f, "%s B %s: axis %.2f degrees off", what, MAP_NAME[kind], c.dax);
        CHECK(c.drat <= 0.03f, "%s B %s: moments' ratio %.4f off", what, MAP_NAME[kind], c.drat);
        /* C1: a map whose light is even (disc, cat's eye, star, square) keeps a flat field within 1.5 %. The drop and
         * the ring do not, in the PC's formula itself: a sample not wholly covering adds the running mean (acc / tot),
         * and the spiral runs from the middle out, so a map whose light changes with the radius (the ring's rim) or the
         * side (the drop) biases the mean the way the earlier samples went (12 % and 4-5 %, the reference the same:
         * the gain is the map's mean, not the spiral's order). There the bound is the reference's own error + 1.5 % */
        const bool even = kind != MAP_DROP && kind != MAP_RING;
        CHECK(q.flat[kind] <= (even ? 0.015f : q.flat_ref[kind] + 0.015f) && fabsf(q.flat[kind] - q.flat_ref[kind]) <= 0.015f,
              "%s C1 %s: the flat field %.4f off (reference %.4f)", what, MAP_NAME[kind], q.flat[kind], q.flat_ref[kind]);
        CHECK(q.lsum[kind] <= 0.03f, "%s C2 %s: the lamp's sum %.4f off the reference's", what, MAP_NAME[kind], q.lsum[kind]);
    }
    CHECK(q.drop_off[0][0] * q.drop_off[1][0] < 0.0f && fabsf(q.drop_off[0][0]) >= 0.25f && fabsf(q.drop_off[1][0]) >= 0.25f &&
              q.drop_off[0][0] * q.drop_off[0][1] > 0.0f && q.drop_off[1][0] * q.drop_off[1][1] > 0.0f,
          "%s B drop: the mirror (behind %+.3f, in front %+.3f; ref %+.3f, %+.3f)", what, q.drop_off[0][0], q.drop_off[1][0],
          q.drop_off[0][1], q.drop_off[1][1]);
    CHECK(q.sq_ring >= 200 && q.sq_lit == 0, "%s B square: %d lit where the reference is dark (%d)", what, q.sq_lit,
          q.sq_ring);
    CHECK(q.disc_round <= 0.03f, "%s C2 disc: its sum %.4f off round bokeh's", what, q.disc_round);
    CHECK(q.sq_sum <= 0.03f && fabsf(q.sq_wx - 0.5f) <= 0.05f && fabsf(q.sq_wy - 1.0f) <= 0.05f,
          "%s C3 squeeze: sum %.4f off, width x %.3f y %.3f", what, q.sq_sum, q.sq_wx, q.sq_wy);
    CHECK(q.sane, "%s: a NaN / Inf or a changed alpha", what);
    CHECK(q.guard, "%s: a word past the scratch was written", what);
}

/* ---------------------------------------------------------------- E, F */
static void test_e(const Kern &k)
{
    std::vector<uint32_t> noise(WM_HALF_WORDS);
    uint32_t h = 0x9e3779b9u;
    for (auto &w : noise)
        h ^= h << 13, h ^= h >> 17, h ^= h << 5, w = h;
    Scene s;
    make_lamp(s, 12.0f, 2);
    Out o[3];
    for (int v = 0; v < 3; v++)
    {
        /* 0: the map in half 0, half 1 zeros; 1: half 1 noise; 2: noise in half 0, the map in half 1, kd.w 384 */
        std::vector<uint32_t> w(2u * WM_HALF_WORDS, 0u);
        std::copy(g_bk[MAP_STAR].half.begin(), g_bk[MAP_STAR].half.end(), w.begin() + (v == 2 ? WM_HALF_WORDS : 0u));
        if (v)
            std::copy(noise.begin(), noise.end(), w.begin() + (v == 2 ? 0u : WM_HALF_WORDS));
        map_set(w.data(), w.size());
        g_mk = MapK{};
        g_mk.on = true, g_mk.base = v == 2 ? 384u : 0u, g_mk.cocs = COCS_M, g_mk.cocmax = COCMAX_M;
        run(k, s, Z_SUBJ, o[v]);
    }
    g_mk = MapK{};
    map_off();
    const bool e1 = o[1].px == o[0].px && o[1].hal == o[0].hal, e2 = o[2].px == o[0].px && o[2].hal == o[0].hal;
    float lit = 0.0f;
    for (float v : gpu_a(o[0]))
        lit = std::max(lit, v);
    printf("  E halves (%s, %ux%u): noise in half 1 %s, the map in half 1 at kd.w 384 %s (the lamp's peak %.3f)\n",
           g_ds == 4u ? "Quarter" : "Half", g_L.W4, g_L.H4, e1 ? "bit for bit" : "DIFFERS", e2 ? "bit for bit" : "DIFFERS", lit);
    CHECK(e1 && e2 && lit > 0.05f, "E halves: noise %d, half 1 %d, peak %.3f", (int)e1, (int)e2, lit);
}
/* the spread along the field's radius over the spread across it (from the second moments) */
static float radial_ratio(const Shape &s, float rx, float ry)
{
    const float rr = s.sxx * rx * rx + 2.0f * s.sxy * rx * ry + s.syy * ry * ry;
    const float tt = s.sxx * ry * ry - 2.0f * s.sxy * rx * ry + s.syy * rx * rx;
    return rr / std::max(tt, 1e-9f);
}
static void test_f(const Kern &k, const MapBaked &b1, const MapBaked &b5)
{
    Scene s;
    Out o;
    float rad[2][2]; /* [open 1, 0.5][GPU, reference] at the corner */
    std::vector<float> mid[2], midr[2]; /* the middle lamp, GPU and reference */
    for (int v = 0; v < 2; v++)
    {
        const MapBaked &b = v ? b5 : b1;
        std::vector<uint32_t> w(2u * WM_HALF_WORDS, 0u);
        std::copy(b.half.begin(), b.half.end(), w.begin());
        map_set(w.data(), w.size());
        g_mk = MapK{};
        g_mk.on = true, g_mk.cocs = COCS_M, g_mk.cocmax = COCMAX_M;
        make_lamp(s, 12.0f, 3);
        run(k, s, Z_SUBJ, o);
        const std::vector<float> G = gpu_a(o), R = ref_a(o, g_lastk, b.table.data());
        float lx, ly, rx, ry;
        lamp_mid(3, &lx, &ly);
        field_dir(lx, ly, 1.0f, &rx, &ry);
        rad[v][0] = radial_ratio(shape_of(G), rx, ry), rad[v][1] = radial_ratio(shape_of(R), rx, ry);
        make_lamp(s, 12.0f, 0);
        run(k, s, Z_SUBJ, o);
        mid[v] = gpu_a(o), midr[v] = ref_a(o, g_lastk, b.table.data());
    }
    g_mk = MapK{};
    map_off();
    /* the middle lamp: its shape (the moments' ratio) unchanged. Its light is not, in the PC's formula itself: a black
     * sample not wholly covering keeps the running mean (acc / tot), and the black samples' own field places reach 0.4
     * from the middle, where the stop does turn their cover; so its sum and texels move as the reference's do */
    const Shape m0 = shape_of(mid[0]), m1 = shape_of(mid[1]), r0 = shape_of(midr[0]), r1 = shape_of(midr[1]);
    float dmid = 0.0f, dmr = 0.0f;
    for (size_t i = 0; i < mid[0].size(); i++)
        dmid = std::max(dmid, fabsf(mid[0][i] - mid[1][i]) / m0.P),
        dmr = std::max(dmr, fabsf((mid[1][i] - mid[0][i]) - (midr[1][i] - midr[0][i])) / m0.P);
    const float drat = fabsf(m1.ratio / m0.ratio - 1.0f), dsum = m1.sum / m0.sum - 1.0f, rsum = r1.sum / r0.sum - 1.0f;
    const float dg = rad[1][0] - rad[0][0], dr = rad[1][1] - rad[0][1];
    printf("  F the stop (cat's eye, circle 12): the corner's radial / tangential spread %.4f -> %.4f at opening 0.5 "
           "(reference %.4f -> %.4f); the middle lamp: moments' ratio %.4f off, sum %+.4f (reference %+.4f), largest texel "
           "change %.4f of its plateau (%.4f off the reference's change)\n",
           rad[0][0], rad[1][0], rad[0][1], rad[1][1], drat, dsum, rsum, dmid, dmr);
    CHECK(dr >= 0.03f && dg > 0.0f && fabsf(dg - dr) <= 0.03f * rad[0][1],
          "F the corner: change %.4f against the reference's %.4f", dg, dr);
    CHECK(drat <= 0.01f && fabsf(dsum - rsum) <= 0.005f && dmr <= 0.03f, "F the middle lamp: ratio %.4f, sum %+.4f "
          "(reference %+.4f), texels %.4f off the reference's change", drat, dsum, rsum, dmr);
}

/* ---------------------------------------------------------------- the owner's lenses (WL_DIR) */
static void test_owner(const Kern &k, const char *dir, int nl, char **lenses)
{
    std::vector<uint8_t> f;
    FILE *fp = fopen((std::string(dir) + "/windylens.wld").c_str(), "rb");
    if (!fp)
    {
        CHECK(false, "WL_DIR: no windylens.wld there");
        return;
    }
    fseek(fp, 0, SEEK_END);
    f.resize((size_t)ftell(fp));
    rewind(fp);
    const bool ok = fread(f.data(), 1, f.size(), fp) == f.size();
    fclose(fp);
    CHECK(ok, "WL_DIR: the file could not be read");
    for (int i = 0; i < nl && ok; i++)
    {
        const uint32_t l = (uint32_t)atoi(lenses[i]);
        const MapBaked b = map_bake(f, l, 0);
        if (!b.ok || !b.pack)
        {
            printf("  owner's lens %u: %s\n", l, b.ok ? "no map" : "not read");
            continue;
        }
        std::vector<uint32_t> w(2u * WM_HALF_WORDS, 0u);
        std::copy(b.half.begin(), b.half.end(), w.begin());
        map_set(w.data(), w.size());
        g_mk = MapK{};
        g_mk.on = true, g_mk.cocs = COCS_M, g_mk.cocmax = COCMAX_M;
        Cmp wc;
        for (int pl : {2, 3})
        {
            Scene s;
            Out o;
            make_lamp(s, 12.0f, pl);
            run(k, s, Z_SUBJ, o);
            const std::vector<float> G = gpu_a(o), R = ref_a(o, g_lastk, b.table.data());
            worst_of(wc, compare(G, R, shape_of(G), shape_of(R)));
        }
        printf("  owner's lens %u: worst %.4f, IoU %.4f, centroid %.3f, axis %.2f, ratio %.4f, sum %.4f\n", l, wc.worst,
               wc.iou, wc.dc, wc.dax, wc.drat, wc.dsum);
        CHECK(wc.worst <= 0.03f && wc.iou >= 0.97f && wc.dc <= 0.25f && wc.dax <= 2.0f && wc.drat <= 0.03f,
              "owner's lens %u against the reference", l);
    }
    g_mk = MapK{};
    map_off();
}

#ifndef DOF_MAP_NO_MAIN /* trio_test.cpp includes this file for its harness and reference */
int main(int argc, char **argv)
{
    if (argc < 3)
    {
        fprintf(stderr, "usage: dof_map_test <48739e6 spv dir> <tree spv dir> [lens ...]\n");
        return 2;
    }
    setvbuf(stdout, nullptr, _IOLBF, 0);
    gpu_init();
    layouts_init();
    const Kern ko = kern_make("48739e6", argv[1]), kn = kern_make("tree", argv[2]);
    printf("  SPIR-V bytes   dofa    dofp    dofg    dofz\n");
    for (const Kern *k : {&ko, &kn})
        printf("  %-12s %6zu  %6zu  %6zu  %6zu\n", k->name, k->bytes[0], k->bytes[1], k->bytes[2], k->bytes[3]);
    g_kfix = map_kfix;
    /* the made-up maps through the loader (own f/2, AS THE LENS); the empty one has no map */
    uint8_t map[WL_MAP_BYTES];
    for (int kind = 0; kind < MAP_N; kind++)
    {
        map_make(kind, map);
        g_bk[kind] = map_bake(map_wld(map, 2.0f), 1, 0);
        float box[4], sides[4];
        tab_texel(g_bk[kind].table.data(), 1, 130, box);
        tab_texel(g_bk[kind].table.data(), 2, 130, sides);
        float reach;
        memcpy(&reach, &g_bk[kind].half[WM_W_REACH], 4);
        printf("  map %-10s box %5.1f %5.1f half %5.1f %5.1f, sides %.3f %.3f, gain %.3f, reach %.3f, packed %s\n",
               MAP_NAME[kind], box[0], box[1], box[2], box[3], sides[0], sides[1], sides[2], reach,
               g_bk[kind].pack ? "yes" : "no");
        CHECK(g_bk[kind].ok && g_bk[kind].pack == (kind != MAP_EMPTY), "map %s: bake %d pack %d", MAP_NAME[kind],
              (int)g_bk[kind].ok, (int)g_bk[kind].pack);
    }
    map_make(MAP_CAT, map);
    const MapBaked cat5 = map_bake(map_wld(map, 2.0f), 1, 400); /* f/4 under the lens's own f/2: opening 0.5 */

    /* Quarter: A, B, C, E, F */
    g_ds = 4u;
    res_init();
    a_matrix(ko, kn, "Quarter");
    QRes rq;
    suite(kn, rq);
    report("Quarter", rq);
    test_e(kn);
    test_f(kn, g_bk[MAP_CAT], cat5);
    const char *wl = getenv("WL_DIR");
    if (wl && wl[0] && argc > 3)
        test_owner(kn, wl, argc - 3, argv + 3);

    /* Half: A, D (B and C at G 2), E; Half against Quarter in output pixels */
    g_ds = 2u;
    res_init();
    a_matrix(ko, kn, "Half");
    QRes rh;
    suite(kn, rh);
    report("Half", rh);
    test_e(kn);
    /* the shapes the frame cuts are left out: their centroid and axis are the cut's, and Quarter's lamp (4 x 4 px, spread in
     * 4 px texels) is a little wider than Half's, so the cut takes a different share of it (each is held against the
     * reference at its own quality in B) */
    float dcen = 0.0f, dax = 0.0f;
    int nd = 0;
    for (int kind = 0; kind < MAP_N; kind++)
        for (int ci = 0; ci < 4 && kind != MAP_EMPTY; ci++)
            for (int pl = 0; pl < NPL; pl++)
            {
                float reach;
                memcpy(&reach, &g_bk[kind].half[WM_W_REACH], 4);
                const float lx = 4.0f * ((float)PL[pl][0] + 0.5f), ly = 4.0f * ((float)PL[pl][1] + 0.5f);
                if (std::min(std::min(lx, (float)W - lx), std::min(ly, (float)H - ly)) < 4.0f * fabsf(CIRC[ci]) * reach + 4.0f)
                    continue;
                nd++;
                /* the centroid from each lamp's own middle, in output px (a Quarter texel 4 px, a Half texel 2) */
                const Shape &a = rq.sh[kind][ci][pl], &b = rh.sh[kind][ci][pl];
                const float qx = (a.cx - ((float)PL[pl][0] + 0.5f)) * 4.0f, qy = (a.cy - ((float)PL[pl][1] + 0.5f)) * 4.0f;
                const float hx = (b.cx - 2.0f * ((float)PL[pl][0] + 0.5f)) * 2.0f, hy = (b.cy - 2.0f * ((float)PL[pl][1] + 0.5f)) * 2.0f;
                dcen = std::max(dcen, hypotf(hx - qx, hy - qy));
                if (a.ratio >= 1.1f && b.ratio >= 1.1f)
                    dax = std::max(dax, axis_diff(a.axis, b.axis));
            }
    printf("  D Half against Quarter: centroid %.3f output px, axis %.2f degrees (the worst of %d shapes the frame does not "
           "cut, of %d)\n", dcen, dax, nd, (MAP_N - 1) * 4 * NPL);
    CHECK(nd >= 40 && dcen <= 1.0f && dax <= 3.0f, "D Half against Quarter: centroid %.3f px, axis %.2f degrees", dcen, dax);
    printf("  A in all: %d of %d runs bit for bit\n", g_a_same, g_a_runs);
    printf("dof_map_test: %d checks, %d failed\n", g_checks, g_fail);
    return g_fail ? 1 : 0;
}
#endif
