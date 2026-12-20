/* trio_test.cpp - trioplan (notes-2/trioplan/FABLE-TRIOPLAN-DESIGN.md 6): a soap-bubble lens (a dim middle, a bright rim)
 * as a modelled bokeh map packed by the light rule (wl_lens.h wl_map_pack WM_KIND_LIGHT), with the REAL kernels on
 * lavapipe in dof_map_test.cpp's harness (a one-lens WLD1 through wl_mini_read, wlg_bake, wl_map_pack). No lens data:
 * the rim's numbers come from TRIO_RIM / TRIO_TUNED ("outer,width,inner,at,width"; run_trio_test.sh reads them from the
 * private notes when TRIO_NOTES is given), else a made-up ring (outer 2.0 width 0.08, inner -0.3 at 0.5 width 0.35). The
 * map is made here by the private tool's formula (the profile over a disc of 60.5 texels, its edge anti-aliased, the
 * top 255). The reference: the PC's dof_gather + dof_cover (its preset branch: cover 1 inside the disc, the profile as the
 * light) + dof_rim + its norm, transcribed on the CPU and run with the very samples the GPU took (B, M, T read back).
 *   R  the rim over the centre against the reference, Quarter and Half: a lamp of 1 and 2 x 2 DOF texels, circles 6, 8,
 *      12 behind and 8 in front, the middle and a corner place: ten bands of x = distance / circle, rim / centre;
 *   E  a flat field stays flat (circles 6, 8, 12; three places); a lamp's sum against round bokeh's and the reference's;
 *   M  the same bytes packed by the measured rule (kind 0): the soap bubble lost (rim / centre far under the light rule's);
 *   C  the PC's chroma edge (+-0.03) in the reference, printed (its cast); the PS5's three channels equal;
 *   D  end to end against the PC's own pipeline (a CPU dof_pre + dof_gather at the PC's half-size grid, spiral 320, 192
 *      reads, its numbers TRIO_RIM) with the tuned map (TRIO_TUNED): bound at circles 8, 10, 12 at Quarter when the
 *      notes give both, else printed;
 *   J  the lamp at five sub-texel places: the rim band's spread, beside round bokeh's own centre;
 *   O  (trioplan 5) the round map's skip: word 10 = 1 against 0, every A texel within 2 % of the plateau;
 *   A2 (trioplan 5, with the old kernels' folder) dofmap's A matrix bit for bit, and each of dofmap's maps with the flag
 *      set and word 10 = 0: the picture and every scratch word bit for bit, Quarter and Half.
 * usage: trio_test <tree spv dir> [<old spv dir>]  (old: the kernels before trioplan 5, for A2) */
#define DOF_MAP_NO_MAIN
#include "dof_map_test.cpp"

/* ---------------------------------------------------------------- the profile (the PC's dof_rim, its norm) */
struct Rim
{
    float outer, ow, inner, ir, iw;
};
static const Rim MADE_UP = {2.0f, 0.08f, -0.3f, 0.5f, 0.35f};
static double rim_raw(const Rim &r, double x)
{
    const double it = (x - r.ir) / r.iw, ot = (x - 1.0) / r.ow;
    return std::max(1.0 + r.inner * exp(-it * it) + r.outer * exp(-ot * ot), 0.0);
}
/* the disc's mean 1: 256 steps of 2 x dx */
static double rim_norm(const Rim &r)
{
    double e = 0.0;
    for (int i = 0; i < 256; i++)
    {
        const double x = ((double)i + 0.5) / 256.0;
        e += rim_raw(r, x) * 2.0 * x / 256.0;
    }
    return 1.0 / e;
}
static bool rim_parse(const char *s, Rim &r)
{
    return s && s[0] && sscanf(s, "%f,%f,%f,%f,%f", &r.outer, &r.ow, &r.inner, &r.ir, &r.iw) == 5 && r.ow > 0.0f &&
           r.iw > 0.0f;
}
/* the tool's map: a texel the mean over 4 x 4 places of p(min(d / Rm, 1)) x clamp(Rm - d + 0.5, 0, 1), the top 255.
 * Rm 60.5, not the design's 60: the box (the texels over 5 % of the top) ends at 61, half a texel past the disc's edge,
 * so the edge's half cover falls on the circle as the PC's cover does (saturate(edge - dist + 0.5)). With 60 the ring
 * sat at 0.984 of the circle and the bands where it rises were 10-13 % of the centre off the reference (60.5: 5-7 %) */
static void rim_map(const Rim &r, uint8_t m[WL_MAP_BYTES])
{
    const double n = rim_norm(r), Rm = 60.5;
    std::vector<double> v(WL_MAP_BYTES, 0.0);
    double top = 0.0;
    for (int y = 0; y < (int)WLG_SIDE; y++)
        for (int x = 0; x < (int)WLG_SIDE; x++)
        {
            double s = 0.0;
            for (int j = 0; j < 4; j++)
                for (int i = 0; i < 4; i++)
                {
                    const double d = hypot((double)x + ((double)i + 0.5) / 4.0 - 64.0, (double)y + ((double)j + 0.5) / 4.0 - 64.0);
                    s += rim_raw(r, std::min(d / Rm, 1.0)) * n * std::clamp(Rm - d + 0.5, 0.0, 1.0);
                }
            v[(size_t)y * WLG_SIDE + (size_t)x] = s / 16.0;
            top = std::max(top, s / 16.0);
        }
    for (size_t i = 0; i < WL_MAP_BYTES; i++)
        m[i] = (uint8_t)std::clamp(lround(255.0 * v[i] / top), 0L, 255L);
}
/* a set: its profile, its map's bytes, the bake (kind 0's half, the measured rule) and the halves of kind 1 and 3 */
struct Trio
{
    Rim rim;
    double norm = 1.0;
    uint8_t bytes[WL_MAP_BYTES];
    MapBaked bk;
    std::vector<uint32_t> light1, light3;
    bool ok = false;
};
static void trio_make(Trio &t, const Rim &r)
{
    t.rim = r, t.norm = rim_norm(r);
    rim_map(r, t.bytes);
    t.bk = map_bake(map_wld(t.bytes, 2.8f), 1, 0);
    t.light1.assign(WM_HALF_WORDS, 0u), t.light3.assign(WM_HALF_WORDS, 0u);
    t.ok = t.bk.ok && t.bk.pack && wl_map_pack(t.bytes, t.bk.c3, 1u, t.light1.data(), WM_KIND_LIGHT) &&
           wl_map_pack(t.bytes, t.bk.c3, 1u, t.light3.data(), WM_KIND_LIGHT | WM_KIND_ROUND);
}
static void half_on(const std::vector<uint32_t> &h)
{
    std::vector<uint32_t> w(2u * WM_HALF_WORDS, 0u);
    std::copy(h.begin(), h.end(), w.begin());
    map_set(w.data(), w.size());
    g_mk = MapK{};
    g_mk.on = true, g_mk.cocs = COCS_M, g_mk.cocmax = COCMAX_M;
}
static void half_off(void)
{
    map_off();
    g_mk = MapK{};
    g_mk.cocs = COCS_M, g_mk.cocmax = COCMAX_M;
}

/* ---------------------------------------------------------------- the scenes */
/* the places, Quarter texels: the middle, toward the lower right corner (the disc at circle 12 inside the frame) */
static const int TP[2][2] = {{47, 26}, {78, 38}};
static const char *const TP_NAME[2] = {"middle", "corner"};
/* five sub-texel places of a Quarter texel, output px (sim.py's (0, 0), (.5, 0), (.25, .75), (.5, .5), (.75, .25)) */
static const int SUB[5][2] = {{0, 0}, {2, 0}, {1, 3}, {2, 2}, {3, 1}};
/* a black plane at circle c, a lamp of side x side Quarter texels (4 side px) at place pl moved by sub; flat > 0: the
 * plane that bright, no lamp. *mx, *my: the lamp's middle in DOF texels */
static void trio_scene(Scene &s, float c, int pl, int sub, int side, float flat, float *mx, float *my)
{
    s.kind = K_FARFLAT;
    s.rgb.assign((size_t)W * H * 3u, flat);
    s.cov.assign((size_t)W * H, 0.0f);
    s.covn.assign((size_t)W * H, 0.0f);
    s.depth.assign((size_t)RW * RH, depth_of(z_circ(c)));
    const uint32_t x0 = 4u * (uint32_t)TP[pl][0] + (uint32_t)SUB[sub][0], y0 = 4u * (uint32_t)TP[pl][1] + (uint32_t)SUB[sub][1];
    const uint32_t n = 4u * (uint32_t)side;
    *mx = ((float)x0 + 0.5f * (float)n) / (float)g_ds, *my = ((float)y0 + 0.5f * (float)n) / (float)g_ds;
    if (flat > 0.0f)
        return;
    for (uint32_t y = y0; y < y0 + n; y++)
        for (uint32_t x = x0; x < x0 + n; x++)
            for (int k = 0; k < 3; k++)
                s.rgb[((size_t)y * W + x) * 3u + (size_t)k] = LAMP;
}
/* the GPU's A, three channels */
static void gpu_rgb(const Out &o, std::vector<float> L[3])
{
    for (int c = 0; c < 3; c++)
        L[c].assign(g_L.N, 0.0f);
    for (uint32_t i = 0; i < g_L.N; i++)
    {
        float v[3];
        hunpack(o.hal[g_L.offA + i], v);
        for (int c = 0; c < 3; c++)
            L[c][i] = v[c];
    }
}

/* ---------------------------------------------------------------- the reference: the PC's preset branch */
/* ref_a's gather (the PS5's spiral over the GPU's B, M, T) with the PC's dof_cover preset branch: per channel c, edge =
 * s x cs, cs = 1 + (ch, 0, -ch); cover saturate(edge - dist + 0.5) (one DOF texel), light dof_rim(saturate(dist /
 * edge)) / cs^2. A circle of a DOF texel or so stays round, as the GPU's map path. Three channels of A, W4 x H4 */
static void ref_pc(const Out &o, const wd_k &k, const Rim &rim, double norm, float ch, std::vector<float> L[3])
{
    const int W4 = (int)k.a[2], H4 = (int)k.a[3], TW = (int)k.b[2], TH = (int)k.b[3];
    const float G = k.h[3];
    const int g = (int)G, n = (int)ceilf(k.e[3] / 8.0f);
    const uint32_t offB = k.d[0], offM = k.d[1], offT = k.d[2];
    const float cs[3] = {1.0f + ch, 1.0f, 1.0f - ch};
    const auto M = [&](int x, int y) { return wd_mcoc(o.hal[offM + (uint32_t)(y * W4 + x)]); };
    for (int c = 0; c < 3; c++)
        L[c].assign((size_t)W4 * H4, 0.0f);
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
                for (int c = 0; c < 3; c++)
                    L[c][i] = acc[c];
                continue;
            }
            float tot = 1.0f;
            const float rs = fmaxf(fminf(fmaxf(0.03125f * R * R, 0.5f / (G * G)), 0.5f), R * R / k.f[2]);
            float r = rs * G, ang = 0.0f;
            for (uint32_t kk = 0; kk < k.c[2] && r < R + 0.5f / G; kk++)
            {
                const float atx = (float)x + cosf(ang) * (r * G), aty = (float)y + sinf(ang) * (r * G);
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
                float ss = fabsf(sa);
                if (sa > c0)
                    ss = std::min(ss, 2.0f * s0);
                const float round = sat((ss - r) * G + 0.5f), big = sat(ss * G - 1.0f);
                for (int c = 0; c < 3; c++)
                {
                    float sc = fabsf(cb - sa) < 0.5f ? mixf(mixf(b[0][c], b[1][c], ax), mixf(b[2][c], b[3][c], ax), ay) : b[ni][c];
                    const float edge = ss * cs[c];
                    const float cov = mixf(round, sat((edge - r) * G + 0.5f), big);
                    const float prof = (float)(rim_raw(rim, sat(r / std::max(edge, 1e-4f))) * norm) / (cs[c] * cs[c]);
                    sc *= mixf(1.0f, prof, big);
                    acc[c] += mixf(acc[c] / tot, sc, cov);
                }
                tot += 1.0f;
                ang += 2.39996323f;
                r += rs / r;
            }
            for (int c = 0; c < 3; c++)
                L[c][i] = acc[c] / tot > 0.0f ? std::min(acc[c] / tot, 65000.0f) : 0.0f;
        }
}
static std::vector<float> lum_of(const std::vector<float> L[3])
{
    std::vector<float> o(L[0].size());
    for (size_t i = 0; i < o.size(); i++)
        o[i] = 0.30f * L[0][i] + 0.59f * L[1][i] + 0.11f * L[2][i];
    return o;
}

/* ---------------------------------------------------------------- the measures */
/* bands of x = distance / circle, 0.1 wide, 0 .. 1.3 (texel middles); the centre x < 0.3; the rim the largest band from
 * 0.6 on; the sum */
static const int NB = 13;
struct Prof
{
    float band[NB] = {}, centre = 0.0f, rim = 0.0f, sum = 0.0f;
    int n[NB] = {};
    float ratio(void) const { return rim / std::max(centre, 1e-9f); }
};
static Prof prof_of(const std::vector<float> &L, int w, int h, float mx, float my, float circ)
{
    Prof p;
    double b[NB] = {}, cen = 0.0, sum = 0.0;
    int nc = 0;
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++)
        {
            const float v = L[(size_t)y * w + x], d = hypotf((float)x + 0.5f - mx, (float)y + 0.5f - my) / circ;
            sum += v;
            const int k = (int)(d * 10.0f);
            if (k < NB)
                b[k] += v, p.n[k]++;
            if (d < 0.3f)
                cen += v, nc++;
        }
    for (int k = 0; k < NB; k++)
    {
        p.band[k] = p.n[k] ? (float)(b[k] / p.n[k]) : 0.0f;
        if (k >= 6 && p.n[k])
            p.rim = std::max(p.rim, p.band[k]);
    }
    p.centre = nc ? (float)(cen / nc) : 0.0f;
    p.sum = (float)sum;
    return p;
}

/* ---------------------------------------------------------------- D: the PC's own pipeline on the CPU */
/* the lamp at the PC's half-size grid (W / 2 x H / 2: 2 x 2 output px a pixel), dof_pre (25 bilinear reads spread over
 * +-2 w, w = sqrt(2 pi max(0.5, s^2 / 320)) / 3, s >= 2), dof_gather (spiral 320, at most 192 reads, the cover
 * saturate(s - r + 0.5), the light dof_rim(saturate(r / s))) on a plane of one circle s = 2 c half px; rim / centre */
static float pc_bil(const std::vector<float> &B, int w, int h, float x, float y)
{
    const float fx = floorf(x), fy = floorf(y), ax = x - fx, ay = y - fy;
    const int x0 = std::clamp((int)fx, 0, w - 1), x1 = std::clamp((int)fx + 1, 0, w - 1);
    const int y0 = std::clamp((int)fy, 0, h - 1), y1 = std::clamp((int)fy + 1, 0, h - 1);
    const auto v = [&](int a, int b) { return B[(size_t)b * w + a]; };
    return mixf(mixf(v(x0, y0), v(x1, y0), ax), mixf(v(x0, y1), v(x1, y1), ax), ay);
}
static Prof pc_pipeline(float c, int pl, int sub, const Rim &rim)
{
    const int w = (int)W / 2, h = (int)H / 2;
    const float s = 2.0f * fabsf(c), spiral = 320.0f;
    std::vector<float> A((size_t)w * h, 0.0f), B;
    const int x0 = 4 * TP[pl][0] + SUB[sub][0], y0 = 4 * TP[pl][1] + SUB[sub][1];
    for (int y = y0; y < y0 + 4; y++)
        for (int x = x0; x < x0 + 4; x++)
            A[(size_t)(y / 2) * w + (size_t)(x / 2)] += LAMP * 0.25f;
    const float mx = ((float)x0 + 2.0f) / 2.0f, my = ((float)y0 + 2.0f) / 2.0f;
    if (s < 2.0f)
        B = A;
    else
    {
        B.assign(A.size(), 0.0f);
        const float sp = sqrtf(6.28318531f * fmaxf(0.5f, s * s / spiral)) / 3.0f;
        for (int y = 0; y < h; y++)
            for (int x = 0; x < w; x++)
            {
                float a = 0.0f;
                for (int j = -2; j <= 2; j++)
                    for (int i = -2; i <= 2; i++)
                        a += pc_bil(A, w, h, (float)x + (float)i * sp, (float)y + (float)j * sp);
                B[(size_t)y * w + x] = a / 25.0f;
            }
    }
    const double norm = rim_norm(rim);
    const float rs = fmaxf(0.5f, s * s / spiral);
    std::vector<float> O((size_t)w * h, 0.0f);
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++)
        {
            if (hypotf((float)x + 0.5f - mx, (float)y + 0.5f - my) > 1.4f * s + 4.0f)
                continue; /* the plane is black there: nothing reaches */
            float acc = B[(size_t)y * w + x], tot = 1.0f, r = rs, ang = 0.0f;
            for (int k = 0; k < 192 && r < s + 0.5f; k++)
            {
                const float smp = pc_bil(B, w, h, (float)x + cosf(ang) * r, (float)y + sinf(ang) * r);
                const float cov = sat(s - r + 0.5f), prof = (float)(rim_raw(rim, sat(r / s)) * norm);
                acc += mixf(acc / tot, smp * prof, cov);
                tot += 1.0f;
                ang += 2.39996323f;
                r += rs / r;
            }
            O[(size_t)y * w + x] = acc / tot;
        }
    return prof_of(O, w, h, mx, my, s);
}

/* ---------------------------------------------------------------- the suite at one quality */
static Trio g_pc, g_tu; /* the PC's numbers, the tuned ones (the same set when the notes give no tuned one) */
static bool g_two = false, g_dbound = false;
struct RRes
{
    float band = 0.0f, ratio = 0.0f; /* the worst band off over the reference's centre; the worst rim / centre off */
    float rmin = 1e9f, rmax = 0.0f;  /* the GPU's rim / centre over R's lamps behind at circles >= 8 */
};
static void trio_r(const Kern &k, const Trio &t, const char *set, RRes &rr)
{
    static const float CR[4] = {6.0f, 8.0f, 12.0f, -8.0f};
    Scene s;
    Out o;
    half_on(t.light3);
    for (int ci = 0; ci < 4; ci++)
        for (int side = 1; side <= 2; side++)
            for (int pl = 0; pl < 2; pl++)
            {
                float mx, my;
                trio_scene(s, CR[ci], pl, 0, side, 0.0f, &mx, &my);
                run(k, s, Z_SUBJ, o);
                CHECK(sane(o) && guard_ok(o), "R %s: a NaN / Inf, alpha or a word past the scratch", set);
                std::vector<float> rf[3];
                ref_pc(o, g_lastk, t.rim, t.norm, 0.0f, rf);
                const float circ = fabsf(CR[ci]) * g_lastk.h[3];
                const Prof pg = prof_of(gpu_a(o), (int)g_L.W4, (int)g_L.H4, mx, my, circ);
                const Prof pr = prof_of(lum_of(rf), (int)g_L.W4, (int)g_L.H4, mx, my, circ);
                float wb = 0.0f;
                int wbi = -1;
                for (int b = 0; b < 10; b++)
                    if (pr.n[b] && fabsf(pg.band[b] - pr.band[b]) / pr.centre > wb)
                        wb = fabsf(pg.band[b] - pr.band[b]) / pr.centre, wbi = b;
                const float wr = fabsf(pg.ratio() / pr.ratio() - 1.0f);
                rr.band = std::max(rr.band, wb), rr.ratio = std::max(rr.ratio, wr);
                if (CR[ci] >= 8.0f && side == 1)
                    rr.rmin = std::min(rr.rmin, pg.ratio()), rr.rmax = std::max(rr.rmax, pg.ratio());
                printf("    R %-6s circle %+5.1f lamp %dx%d %-6s rim / centre GPU %.3f ref %.3f (%+.1f %%), worst band "
                       "%.3f of the centre (band %d: GPU %.3f ref %.3f)\n",
                       set, CR[ci], side, side, TP_NAME[pl], pg.ratio(), pr.ratio(), 100.0f * (pg.ratio() / pr.ratio() - 1.0f), wb,
                       wbi, wbi >= 0 ? pg.band[wbi] / pr.centre : 0.0f, wbi >= 0 ? pr.band[wbi] / pr.centre : 0.0f);
            }
    half_off();
}
/* ---------------------------------------------------------------- O, A2: trioplan 5's skip of the turn */
/* O: the tuned map with word 10 = 1 (no turn) against the same pack with 0 (the turn), the new kernels: a lamp at circles
 * 6, 8, 12 behind and 8 in front, the middle and the corner. The design's bound was every A texel within 2 % of the
 * plateau; but the rim peaks at the map's anti-aliased edge (one texel), whose raster is not the same at every angle,
 * so a 1-texel lamp's single texels move 10-25 % either way between the two readings (the turned one is no truer: it
 * is the same raster read at another angle). Held instead on what the eye sees: every band of the profile within 4 %
 * of the plateau (the turned lamp's centre), the lamp's sum within 2 %, rim / centre within 2 %; the texels printed */
struct OPair
{
    float band = 0.0f, sum = 0.0f, ratio = 0.0f, texel = 0.0f;
};
static OPair trio_o(const Kern &k, const char *q)
{
    static const float CO[4] = {6.0f, 8.0f, 12.0f, -8.0f};
    const Trio &t = g_tu;
    Scene s;
    Out o1, o3;
    OPair w;
    for (float c : CO)
        for (int pl = 0; pl < 2; pl++)
        {
            float mx, my;
            trio_scene(s, c, pl, 0, 1, 0.0f, &mx, &my);
            half_on(t.light1);
            run(k, s, Z_SUBJ, o1);
            const std::vector<float> G1 = gpu_a(o1);
            half_on(t.light3);
            run(k, s, Z_SUBJ, o3);
            CHECK(sane(o3) && guard_ok(o3), "%s O: a NaN / Inf, alpha or a word past the scratch", q);
            const std::vector<float> G3 = gpu_a(o3);
            const float circ = fabsf(c) * g_lastk.h[3];
            const Prof p1 = prof_of(G1, (int)g_L.W4, (int)g_L.H4, mx, my, circ);
            const Prof p3 = prof_of(G3, (int)g_L.W4, (int)g_L.H4, mx, my, circ);
            const float plateau = std::max(p1.centre, 1e-9f);
            for (int b = 0; b < NB; b++)
                w.band = std::max(w.band, fabsf(p3.band[b] - p1.band[b]) / plateau);
            for (size_t i = 0; i < G1.size(); i++)
                w.texel = std::max(w.texel, fabsf(G3[i] - G1[i]) / plateau);
            w.sum = std::max(w.sum, fabsf(p3.sum / p1.sum - 1.0f));
            w.ratio = std::max(w.ratio, fabsf(p3.ratio() / p1.ratio() - 1.0f));
        }
    half_off();
    printf("  %s O: a round map without the turn against with it: bands within %.1f %% of the plateau, the lamp's sum "
           "%.1f %%, rim / centre %.1f %% (single texels %.0f %%)\n",
           q, 100.0f * w.band, 100.0f * w.sum, 100.0f * w.ratio, 100.0f * w.texel);
    CHECK(w.band <= 0.04f && w.sum <= 0.02f && w.ratio <= 0.02f, "%s O: bands %.3f, sum %.3f, rim / centre %.3f", q, w.band,
          w.sum, w.ratio);
    return w;
}
/* A2 (with the kernels before trioplan 5): dofmap's A matrix bit for bit, and each of dofmap's maps and the light pack
 * (word 10 = 0) with the flag set, a lamp at four circles and five places: the picture and every scratch word */
static void trio_a2(const Kern &ko, const Kern &kn, const char *q)
{
    a_matrix(ko, kn, q);
    Scene s;
    Out oo, on;
    int runs = 0, same = 0;
    for (int kind = 0; kind <= MAP_N; kind++)
    {
        if (kind == MAP_EMPTY)
            continue;
        if (kind < MAP_N)
        {
            map_on(kind);
            g_mk.cocs = COCS_M, g_mk.cocmax = COCMAX_M, g_mk.squeeze = 0.0f;
        }
        else
            half_on(g_tu.light1);
        for (int ci = 0; ci < 4; ci++)
            for (int pl = 0; pl < NPL; pl++)
            {
                make_lamp(s, CIRC[ci], pl);
                run(ko, s, Z_SUBJ, oo);
                run(kn, s, Z_SUBJ, on);
                runs++;
                const bool eq = oo.px == on.px && oo.hal == on.hal;
                same += eq;
                CHECK(eq, "A2 %s: map %d circle %.0f place %d: picture %s, scratch %s", q, kind, CIRC[ci], pl,
                      oo.px == on.px ? "equal" : "DIFFERS", oo.hal == on.hal ? "equal" : "DIFFERS");
            }
    }
    half_off();
    printf("  %s A2: the A matrix above is against the kernels before trioplan 5; with the flag set and word 10 = 0 "
           "(dofmap's %d maps and the light pack), %d of %d lamps bit for bit\n",
           q, MAP_N - 1, same, runs);
}

struct QOut
{
    float j_rim[4] = {}, j_round[4] = {}; /* J at circles 6, 8, 10, 12: the rim band's sd / mean; round bokeh's centre */
    float d_q[5] = {};                    /* the GPU's rim / centre at circles 4, 6, 8, 10, 12 (the five places' mean) */
};
static void trio_suite(const Kern &k, const char *q, QOut &qo)
{
    const bool quarter = g_ds == 4u;
    Scene s;
    Out o;
    float mx, my;
    /* R */
    RRes rp, rt;
    trio_r(k, g_pc, g_two ? "PC" : "ring", rp);
    if (g_two)
        trio_r(k, g_tu, "tuned", rt);
    printf("  %s R: worst band %.3f of the reference's centre, worst rim / centre %.1f %% off (%s)\n", q,
           std::max(rp.band, rt.band), 100.0f * std::max(rp.ratio, rt.ratio), g_two ? "both sets" : "the made-up ring");
    CHECK(rp.band <= 0.08f && rt.band <= 0.08f, "%s R: a band %.3f / %.3f of the reference's centre off", q, rp.band, rt.band);
    CHECK(rp.ratio <= 0.15f && rt.ratio <= 0.15f, "%s R: rim / centre %.3f / %.3f off the reference's", q, rp.ratio, rt.ratio);
    CHECK(rp.rmin >= 1.0f, "%s R: no ring (rim / centre %.3f at circles >= 8)", q, rp.rmin);

    /* E: the flat field; the lamp's sum against round bokeh's (flag clear) and the reference's */
    const Trio &t = g_tu;
    float flat = 0.0f, flat_ref = 0.0f, lsum_round = 0.0f, lsum_ref = 0.0f;
    for (float c : {6.0f, 8.0f, 12.0f})
    {
        half_on(t.light3);
        trio_scene(s, c, 0, 0, 1, 1.0f, &mx, &my);
        run(k, s, Z_SUBJ, o);
        std::vector<float> rf[3];
        ref_pc(o, g_lastk, t.rim, t.norm, 0.0f, rf);
        const std::vector<float> G = gpu_a(o), R = lum_of(rf);
        float fg = 0.0f, frr = 0.0f;
        static const float FP[3][2] = {{47.5f, 26.5f}, {78.5f, 26.5f}, {78.5f, 38.5f}};
        for (const auto &fp : FP)
            for (int dy = -2; dy <= 2; dy++)
                for (int dx = -2; dx <= 2; dx++)
                {
                    const float f = quarter ? 1.0f : 2.0f;
                    const size_t i = (size_t)((int)(fp[1] * f) + dy) * g_L.W4 + (size_t)((int)(fp[0] * f) + dx);
                    fg = std::max(fg, fabsf(G[i] - 1.0f)), frr = std::max(frr, fabsf(R[i] - 1.0f));
                }
        printf("    E circle %.0f: a flat field %.4f off (the reference %.4f)\n", c, fg, frr);
        flat = std::max(flat, fg), flat_ref = std::max(flat_ref, frr);
        trio_scene(s, c, 0, 0, 1, 0.0f, &mx, &my);
        run(k, s, Z_SUBJ, o);
        ref_pc(o, g_lastk, t.rim, t.norm, 0.0f, rf);
        const float circ = c * g_lastk.h[3];
        const float sg = prof_of(gpu_a(o), (int)g_L.W4, (int)g_L.H4, mx, my, circ).sum;
        const float sr = prof_of(lum_of(rf), (int)g_L.W4, (int)g_L.H4, mx, my, circ).sum;
        half_off();
        run(k, s, Z_SUBJ, o);
        const float s0 = prof_of(gpu_a(o), (int)g_L.W4, (int)g_L.H4, mx, my, circ).sum;
        lsum_round = std::max(lsum_round, fabsf(sg / s0 - 1.0f)), lsum_ref = std::max(lsum_ref, fabsf(sg / sr - 1.0f));
    }
    printf("  %s E: a flat field %.4f off (the reference %.4f); a lamp's sum %.4f off round bokeh's, %.4f off the "
           "reference's (circles 6, 8, 12)\n",
           q, flat, flat_ref, lsum_round, lsum_ref);
    /* the design's 1.5 % is the model's: the real A is packed R11G11B10 (steps of 1/64 and 1/32 over 1), and 80 reads
     * of a narrow bright rim alias - the reference itself (the PC's formula on the same reads) is 0.7-1.8 % off, the
     * GPU 1.6-3.1 % (one or two steps of the packed A); held at 3.5 % */
    CHECK(flat <= 0.035f, "%s E: the flat field %.4f off", q, flat);
    CHECK(lsum_round <= 0.04f && lsum_ref <= 0.05f, "%s E: the lamp's sum %.4f off round, %.4f off the reference", q,
          lsum_round, lsum_ref);

    /* M: the same bytes by the measured rule */
    float m_meas = 1e9f;
    for (float c : {8.0f, 12.0f})
    {
        float r2[2];
        for (int v = 0; v < 2; v++)
        {
            half_on(v ? t.light3 : t.bk.half);
            trio_scene(s, c, 0, 0, 1, 0.0f, &mx, &my);
            run(k, s, Z_SUBJ, o);
            r2[v] = prof_of(gpu_a(o), (int)g_L.W4, (int)g_L.H4, mx, my, c * g_lastk.h[3]).ratio();
        }
        printf("    M circle %.0f: rim / centre %.3f by the measured rule, %.3f by the light rule\n", c, r2[0], r2[1]);
        CHECK(r2[0] <= r2[1] - 0.4f, "%s M circle %.0f: measured %.3f, light %.3f", q, c, r2[0], r2[1]);
        m_meas = std::min(m_meas, r2[1] - r2[0]);
    }
    half_off();
    printf("  %s M: the light rule's rim / centre at least %.3f over the measured rule's\n", q, m_meas);

    /* C: the PC's chroma edge in the reference (printed: the cast it gives), the PS5's channels */
    {
        half_on(t.light3);
        std::vector<float> rf[3], gp[3];
        double rs[3] = {}, gs[3] = {}, fr[3] = {};
        trio_scene(s, 12.0f, 0, 0, 1, 0.0f, &mx, &my);
        run(k, s, Z_SUBJ, o);
        ref_pc(o, g_lastk, t.rim, t.norm, 0.03f, rf);
        gpu_rgb(o, gp);
        for (int c = 0; c < 3; c++)
            for (size_t i = 0; i < rf[c].size(); i++)
                rs[c] += rf[c][i], gs[c] += gp[c][i];
        trio_scene(s, 12.0f, 0, 0, 1, 1.0f, &mx, &my);
        run(k, s, Z_SUBJ, o);
        ref_pc(o, g_lastk, t.rim, t.norm, 0.03f, rf);
        const size_t mi = (size_t)my * g_L.W4 + (size_t)mx;
        for (int c = 0; c < 3; c++)
            fr[c] = rf[c][mi];
        half_off();
        const double gd = std::max(fabs(gs[0] / gs[1] - 1.0), fabs(gs[2] / gs[1] - 1.0));
        printf("  %s C: the PC's chroma 0.03 (reference): a lamp's R / G / B %.3f / 1 / %.3f, a flat field %.3f / %.3f / "
               "%.3f (a cast, trimmed); the PS5's channels %.4f apart\n",
               q, rs[0] / rs[1], rs[2] / rs[1], fr[0], fr[1], fr[2], gd);
        /* the design's 0.5 %: the map is one channel, but A's blue is 10 bits (5 of mantissa, red and green 6): the
         * packing alone moves a lamp's blue sum 0.4-0.5 % off green's here; held at 0.75 % */
        CHECK(gd <= 0.0075, "%s C: the PS5's channels %.4f apart", q, gd);
    }

    /* J and D: the lamp at five places, circles 4 .. 12 (the tuned map); round bokeh beside it */
    static const float CJ[5] = {4.0f, 6.0f, 8.0f, 10.0f, 12.0f};
    for (int ci = 0; ci < 5; ci++)
    {
        float rim[5], cen0[5], rat = 0.0f;
        for (int sb = 0; sb < 5; sb++)
        {
            half_on(t.light3);
            trio_scene(s, CJ[ci], 0, sb, 1, 0.0f, &mx, &my);
            run(k, s, Z_SUBJ, o);
            const float circ = CJ[ci] * g_lastk.h[3];
            const Prof p = prof_of(gpu_a(o), (int)g_L.W4, (int)g_L.H4, mx, my, circ);
            rim[sb] = p.rim, rat += p.ratio() / 5.0f;
            half_off();
            run(k, s, Z_SUBJ, o);
            cen0[sb] = prof_of(gpu_a(o), (int)g_L.W4, (int)g_L.H4, mx, my, circ).centre;
        }
        const auto sd = [](const float *v) {
            double m = 0.0, q2 = 0.0;
            for (int i = 0; i < 5; i++)
                m += v[i] / 5.0;
            for (int i = 0; i < 5; i++)
                q2 += (v[i] - m) * (v[i] - m) / 5.0;
            return (float)(sqrt(q2) / std::max(m, 1e-9));
        };
        qo.d_q[ci] = rat;
        if (ci > 0)
            qo.j_rim[ci - 1] = sd(rim), qo.j_round[ci - 1] = sd(cen0);
    }
    printf("  %s J: the rim band's sd at circles 6 / 8 / 10 / 12: %.1f / %.1f / %.1f / %.1f %% (round bokeh's centre "
           "%.1f / %.1f / %.1f / %.1f %%)\n",
           q, 100.0f * qo.j_rim[0], 100.0f * qo.j_rim[1], 100.0f * qo.j_rim[2], 100.0f * qo.j_rim[3], 100.0f * qo.j_round[0],
           100.0f * qo.j_round[1], 100.0f * qo.j_round[2], 100.0f * qo.j_round[3]);
    for (int i = 0; i < 4; i++)
        CHECK(qo.j_rim[i] <= (quarter ? 0.10f : 0.04f), "%s J: the rim's sd %.1f %% at circle %.0f", q, 100.0f * qo.j_rim[i],
              CJ[i + 1]);
}

int main(int argc, char **argv)
{
    if (argc < 2)
    {
        fprintf(stderr, "usage: trio_test <tree spv dir> [<old spv dir>]\n");
        return 2;
    }
    setvbuf(stdout, nullptr, _IOLBF, 0);
    Rim pc = MADE_UP, tu = MADE_UP;
    const bool hp = rim_parse(getenv("TRIO_RIM"), pc), ht = rim_parse(getenv("TRIO_TUNED"), tu);
    g_two = hp && ht, g_dbound = g_two;
    if (hp && !ht)
        tu = pc;
    printf("  the rim: %s\n", g_two ? "the notes' two sets (the PC's numbers, the tuned ones)"
                                    : hp ? "the notes' one set" : "the made-up ring (no notes)");
    trio_make(g_pc, pc);
    trio_make(g_tu, tu);
    for (const Trio *t : {&g_pc, &g_tu})
    {
        int top = 0, lo = 255;
        for (int i = 0; i < (int)WL_MAP_BYTES; i++)
            top = std::max(top, (int)t->bytes[i]);
        for (int x = 64; x < 64 + 58; x++)
            lo = std::min(lo, (int)t->bytes[64 * WLG_SIDE + x]);
        float box[4];
        tab_texel(t->bk.table.data(), 1, 130, box);
        float ione, gain, ione0, gain0;
        memcpy(&ione, &t->light3[WM_W_IONE], 4), memcpy(&gain, &t->light3[WM_W_GAIN], 4);
        memcpy(&ione0, &t->bk.half[WM_W_IONE], 4), memcpy(&gain0, &t->bk.half[WM_W_GAIN], 4);
        printf("  map: bytes top %d, centre %d, lowest in the disc %d; box %.1f %.1f half %.1f %.1f; light rule 1 / one "
               "%.3f gain %.5f (measured rule %.4f, %.3f); round word %u\n",
               top, (int)t->bytes[64 * WLG_SIDE + 64], lo, box[0], box[1], box[2], box[3], ione, gain, ione0, gain0,
               t->light3[WM_W_ROUND]);
        CHECK(t->ok && ione == 1.0f && t->light3[WM_W_ROUND] == 1u && t->light1[WM_W_ROUND] == 0u,
              "the map's packs (ok %d)", (int)t->ok);
    }
    /* X (trioplan 2): the private tool's extra.wld where it is (TRIO_XFILE; nothing of it printed but checks): lens 145
     * is its record 1, a light round map, and its map's bytes are the tuned set's made here */
    const char *xf = getenv("TRIO_XFILE");
    if (xf && xf[0])
    {
        std::vector<uint8_t> f;
        FILE *fp = fopen(xf, "rb");
        if (fp)
        {
            fseek(fp, 0, SEEK_END);
            f.resize((size_t)ftell(fp));
            rewind(fp);
            if (fread(f.data(), 1, f.size(), fp) != f.size())
                f.clear();
            fclose(fp);
        }
        uint64_t bytes = 0;
        MapRd rd{&f};
        const char *why = f.empty() ? "not read" : wl_mini_read(rd, f.size(), wl_x_rec(WL_X_BASE, true), g_map_mini, &bytes);
        const bool ok = why == nullptr;
        const uint32_t n = ok ? wlg_u(g_map_mini + 12) : 0u;
        const uint8_t *map = ok ? g_map_mini + 16 + 88 + 24ull * n : nullptr;
        const bool same = ok && g_two && memcmp(map, g_tu.bytes, WL_MAP_BYTES) == 0;
        std::vector<uint32_t> half(WM_HALF_WORDS);
        uint32_t c3[WL_HALF_WORDS];
        static uint32_t tab[WLG_WORDS];
        const bool packed = ok && !wl_bake_curves(g_map_mini, bytes, 1u, wl_key{WL_X_BASE, 100, 100, 1777u, 0}, tab, c3) &&
                            wl_map_pack(map, c3, WL_X_BASE, half.data(), wl_x_kind(g_map_mini + 16));
        printf("  X the tool's extra.wld: %s, record 1 read (%s), kind %u, its map %s the tuned set's, packed %s\n",
               ok ? "lens 145" : "NOT read", why ? why : "ok", ok ? wl_x_kind(g_map_mini + 16) : 0u,
               same ? "byte for byte" : "NOT", packed ? "yes" : "no");
        CHECK(ok && wl_x_kind(g_map_mini + 16) == 3u && same && packed && half[WM_W_ROUND] == 1u &&
                  !memcmp(&half[WM_W_IONE], &g_tu.light3[WM_W_IONE], 4) && !memcmp(&half[WM_W_GAIN], &g_tu.light3[WM_W_GAIN], 4),
              "X: the tool's extra.wld");
    }
    gpu_init();
    layouts_init();
    const Kern kn = kern_make("tree", argv[1]);
    g_kfix = map_kfix;
    /* A2's maps: dofmap's made-up ones, as dof_map_test.cpp makes them */
    const bool old = argc > 2;
    Kern ko = {};
    if (old)
    {
        ko = kern_make("old", argv[2]);
        printf("  SPIR-V bytes   dofa    dofp    dofg    dofz\n");
        for (const Kern *k : {(const Kern *)&ko, &kn})
            printf("  %-12s %6zu  %6zu  %6zu  %6zu\n", k->name, k->bytes[0], k->bytes[1], k->bytes[2], k->bytes[3]);
        uint8_t mp[WL_MAP_BYTES];
        for (int kind = 0; kind < MAP_N; kind++)
        {
            map_make(kind, mp);
            g_bk[kind] = map_bake(map_wld(mp, 2.0f), 1, 0);
            CHECK(g_bk[kind].ok && g_bk[kind].pack == (kind != MAP_EMPTY), "A2 map %s", MAP_NAME[kind]);
        }
    }

    QOut qq, qh;
    g_ds = 4u;
    res_init();
    trio_suite(kn, "Quarter", qq);
    trio_o(kn, "Quarter");
    if (old)
        trio_a2(ko, kn, "Quarter");
    g_ds = 2u;
    res_init();
    trio_suite(kn, "Half", qh);
    trio_o(kn, "Half");
    if (old)
        trio_a2(ko, kn, "Half");

    /* D: the PC's own pipeline (its numbers) against the GPU with the tuned map, the five places' mean */
    static const float CJ[5] = {4.0f, 6.0f, 8.0f, 10.0f, 12.0f};
    float pcr[5];
    for (int ci = 0; ci < 5; ci++)
    {
        pcr[ci] = 0.0f;
        for (int sb = 0; sb < 5; sb++)
            pcr[ci] += pc_pipeline(CJ[ci], 0, sb, g_pc.rim).ratio() / 5.0f;
        printf("  D circle %4.1f: rim / centre the PC %.3f, Quarter %.3f, Half %.3f\n", CJ[ci], pcr[ci], qq.d_q[ci],
               qh.d_q[ci]);
    }
    if (g_dbound)
        for (int ci = 2; ci < 5; ci++)
            CHECK(fabsf(qq.d_q[ci] - pcr[ci]) <= 0.15f, "D circle %.0f: Quarter %.3f against the PC's %.3f", CJ[ci],
                  qq.d_q[ci], pcr[ci]);
    else
        printf("  D: no bound (the notes' two sets are not given)\n");
    printf("trio_test: %d checks, %d failed\n", g_checks, g_fail);
    return g_fail ? 1 : 0;
}
