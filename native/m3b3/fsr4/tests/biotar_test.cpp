/* biotar_test.cpp - biotar (notes-2/biotar/FABLE-BIOTAR-DESIGN.md 6): a swirl lens (the Biotar's: the bokeh squeezed
 * along the field radius, more toward the corners) is a measured-rule bokeh map with a thin box, nothing new in the
 * kernels - the gather turns the map along the sample's field radius and scales it by 1 + (sides - 1) min(l, 1). The REAL
 * kernels on lavapipe in dof_map_test.cpp's harness (a one-lens WLD1 through wl_mini_read, wlg_bake, wl_map_pack), on a
 * frame twice the other tests' (768 x 432, the same 16:9) so that a lamp near the corner keeps its bokeh in the frame.
 * No lens data: the map is made here (dof_map_maps.h bio_map: an ellipse of half sides a x 60 and 60 texels, its -x side
 * brighter, a haze round it); a and the PC preset's numbers come from BIO_NUMS ("a,focal,f,petzval,falloff,box,box
 * radius,outer,outer width,barrel radius,barrel length"; run_biotar_test.sh reads them from the private notes when
 * BIO_NOTES is given), else made-up ones (a 0.25; focal 70, f/1.6, Petzval 2.0, falloff 1.0, box 0.1 radius 0.5, outer
 * 0.4 width 0.08, barrel 3.0 / 4.0).
 *   S  the swirl: a lamp at the middle, x 0.5, the right edge, the top edge and near the corner, circles 6, 8, 12 behind
 *      and 8 in front, Quarter and Half: against dofmap's reference (the PC's glass_map path with the GPU's samples) by
 *      dofmap's B bounds; the long axis across the field radius; radial over tangential falling with the field distance;
 *      the middle as the unsqueezed twin's (a 0.726);
 *   D  end to end against the PC's preset branch (a CPU dof_pre + dof_gather with dof_petzval, the barrel and the rim at
 *      the PC's half-size grid, spiral 320, 192 reads): radial over tangential at the corner and the right edge, circles 8
 *      and 12, bound at Quarter with the notes' numbers; the top edge printed;
 *   E  a flat field stays flat; a lamp's sum near the corner against round bokeh's and the twin's;
 *   F  the stop: opening 0.536 (f/2.8 on the lens's f/1.5) moves the corner toward round by the reference's amount;
 *   J  the lamp at five sub-texel places near the corner: the peak's spread, beside the twin's and round bokeh's;
 *   P2 the thinnest map (one texel column) on the GPU: sane, nothing past the scratch;
 *   T  (BIO_XFILE, the private tool's extra.wld read where it is; TRIO_XFILE the trioplan's) lens 146 bakes and packs,
 *      its sides the notes' corner within 0.02, own f/1.5, the lens's own view 75 mm; record 1 and map 0 the trioplan's;
 *      T2 with BIO_WLD (the owner's windylens.wld where it is) the middle lamp against its source record, printed.
 * usage: biotar_test <tree spv dir> */
#define DOF_EDGE_W 768u
#define DOF_EDGE_H 432u
#define DOF_MAP_NO_MAIN
#include "dof_map_test.cpp"
#include "../wl_view.h"

/* ---------------------------------------------------------------- the numbers */
struct PcLens
{
    float focal, own, pz, fo, bx, br, outer, ow, barrel_r, barrel_l;
};
static float g_a = 0.25f;
static PcLens g_pc = {70.0f, 1.6f, 2.0f, 1.0f, 0.1f, 0.5f, 0.4f, 0.08f, 3.0f, 4.0f};
static bool g_notes = false;
static bool nums_parse(const char *s)
{
    float v[11];
    if (!s || !s[0] || sscanf(s, "%f,%f,%f,%f,%f,%f,%f,%f,%f,%f,%f", &v[0], &v[1], &v[2], &v[3], &v[4], &v[5], &v[6], &v[7],
                              &v[8], &v[9], &v[10]) != 11)
        return false;
    if (!(v[0] >= 0.1f && v[0] <= 1.0f && v[1] > 0.0f && v[2] > 0.0f && v[8] > 0.0f))
        return false;
    g_a = v[0];
    g_pc = {v[1], v[2], v[3], v[4], v[5], v[6], v[7], v[8], v[9], v[10]};
    return true;
}

/* ---------------------------------------------------------------- the maps */
struct BioMap
{
    uint8_t bytes[WL_MAP_BYTES];
    MapBaked bk, stop; /* wide open; f/2.8 on the lens's f/1.5 (opening 0.536) */
};
static BioMap g_bio, g_twin;
static void bio_make(BioMap &m, float a)
{
    bio_map(a, m.bytes);
    m.bk = map_bake(map_wld(m.bytes, 1.5f), 1, 0);
    m.stop = map_bake(map_wld(m.bytes, 1.5f), 1, 280);
}
static void bio_on(const MapBaked &b)
{
    std::vector<uint32_t> w(2u * WM_HALF_WORDS, 0u);
    std::copy(b.half.begin(), b.half.end(), w.begin());
    map_set(w.data(), w.size());
    g_mk = MapK{};
    g_mk.on = true, g_mk.cocs = COCS_M, g_mk.cocmax = COCMAX_M;
}
static void bio_off(void)
{
    map_off();
    g_mk = MapK{};
    g_mk.cocs = COCS_M, g_mk.cocmax = COCMAX_M;
}

/* ---------------------------------------------------------------- the scenes */
/* the places, Quarter texels of the 192 x 108 grid (the middle at 96, 54): the middle, x 0.5 (clip), the right edge
 * (clip x 0.9), the top edge (clip y -0.8), toward the lower right corner (clip 0.77, 0.77: the bokeh at circle 12 stays
 * in the frame); field distances about 0, 0.44, 0.78, 0.39, 0.77 */
static const int NBP = 5;
static const int BP[NBP][2] = {{95, 53}, {143, 53}, {182, 53}, {95, 10}, {169, 95}};
static const char *const BP_NAME[NBP] = {"middle", "x 0.5", "right edge", "top edge", "corner"};
enum
{
    P_MID,
    P_X5,
    P_RIGHT,
    P_TOP,
    P_CORNER
};
/* five sub-texel places of a Quarter texel, output px */
static const int SUB[5][2] = {{0, 0}, {2, 0}, {1, 3}, {2, 2}, {3, 1}};
/* a black plane at circle c, a lamp of 4 x 4 output px at place pl moved by sub; flat > 0: the plane that bright, no
 * lamp. *mx, *my: the lamp's middle in DOF texels */
static void bio_scene(Scene &s, float c, int pl, int sub, float flat, float *mx, float *my)
{
    s.kind = K_FARFLAT;
    s.rgb.assign((size_t)W * H * 3u, flat);
    s.cov.assign((size_t)W * H, 0.0f);
    s.covn.assign((size_t)W * H, 0.0f);
    s.depth.assign((size_t)RW * RH, depth_of(z_circ(c)));
    const uint32_t x0 = 4u * (uint32_t)BP[pl][0] + (uint32_t)SUB[sub][0], y0 = 4u * (uint32_t)BP[pl][1] + (uint32_t)SUB[sub][1];
    *mx = ((float)x0 + 2.0f) / (float)g_ds, *my = ((float)y0 + 2.0f) / (float)g_ds;
    if (flat > 0.0f)
        return;
    for (uint32_t y = y0; y < y0 + 4u; y++)
        for (uint32_t x = x0; x < x0 + 4u; x++)
            for (int k = 0; k < 3; k++)
                s.rgb[((size_t)y * W + x) * 3u + (size_t)k] = LAMP;
}
/* the field's distance (the corner 1) at a DOF texel place */
static float field_l(float x, float y)
{
    const float aspect = (float)g_L.W4 / (float)g_L.H4, al = sqrtf(aspect * aspect + 1.0f);
    return hypotf(((x / (float)g_L.W4) * 2.0f - 1.0f) * aspect, (y / (float)g_L.H4) * 2.0f - 1.0f) / al;
}
/* the rms size along the field radius over the one across it */
static float rad_rms(const Shape &s, float rx, float ry) { return sqrtf(radial_ratio(s, rx, ry)); }
/* the angle (degrees, 0..180) across the field radius */
static float across(float rx, float ry)
{
    float a = atan2f(rx, -ry) * 57.29577951f;
    while (a < 0.0f)
        a += 180.0f;
    while (a >= 180.0f)
        a -= 180.0f;
    return a;
}
/* the shape's narrow width (DOF texels): 4 sigma along the moments' smaller axis (an even ellipse's full width) */
static float narrow(const Shape &s)
{
    const double h = 0.5 * (s.sxx + s.syy), d = sqrt(0.25 * (s.sxx - s.syy) * (s.sxx - s.syy) + (double)s.sxy * s.sxy);
    return (float)(4.0 * sqrt(std::max(h - d, 0.0)));
}

/* ---------------------------------------------------------------- D: the PC's preset branch, end to end on the CPU */
static float pc_bil(const std::vector<float> &B, int w, int h, float x, float y)
{
    const float fx = floorf(x), fy = floorf(y), ax = x - fx, ay = y - fy;
    const int x0 = std::clamp((int)fx, 0, w - 1), x1 = std::clamp((int)fx + 1, 0, w - 1);
    const int y0 = std::clamp((int)fy, 0, h - 1), y1 = std::clamp((int)fy + 1, 0, h - 1);
    const auto v = [&](int a, int b) { return B[(size_t)b * w + a]; };
    return mixf(mixf(v(x0, y0), v(x1, y0), ax), mixf(v(x0, y1), v(x1, y1), ax), ay);
}
/* dof_petzval's stretch at clip (cx, cy): beyond a rounded box, 1 + petzval x dist^falloff */
static float pc_st(const PcLens &p, float cx, float cy)
{
    const float rad = p.br * p.bx;
    const float bx = fmaxf(fabsf(cx) - p.bx + rad, 0.0f), by = fmaxf(fabsf(cy) - p.bx + rad, 0.0f);
    const float dist = fmaxf(hypotf(bx, by) - rad, 0.0f);
    return dist > 0.0f ? 1.0f + p.pz * powf(dist, p.fo) : 1.0f;
}
/* the outer rim's norm (the disc's mean 1) */
static double pc_rim_norm(const PcLens &p)
{
    double e = 0.0;
    for (int i = 0; i < 256; i++)
    {
        const double x = ((double)i + 0.5) / 256.0, ot = (x - 1.0) / p.ow;
        e += (1.0 + p.outer * exp(-ot * ot)) * 2.0 * x / 256.0;
    }
    return 1.0 / e;
}
struct PcOut
{
    float ratio = 0.0f, sum = 0.0f;
};
/* the lamp (4 x 4 output px at place pl, sub) at the PC's half-size grid; dof_pre (25 bilinear reads over +-2 w, w =
 * sqrt(2 pi max(0.5, s^2 / 320)) / 3, s >= 2); dof_gather (spiral 320, at most 192 reads) with the preset branch: the
 * offset o = pixel - sample, its part along the gathering pixel's field radius x st (dof_petzval), the cover
 * saturate(s - |q| + 0.5), the light the outer rim of |q| / s, the barrel (the aperture's disc of 0.1 focal / (2 f) cm at
 * -t along the radius, t = |clip x (18 / focal) x length x (1, 1 / aspect)| cm, cut by the barrel's disc) */
static PcOut pc_swirl(float c, int pl, int sub, const PcLens &p)
{
    const int w = (int)W / 2, h = (int)H / 2;
    const float s = 2.0f * fabsf(c), spiral = 320.0f, aspect = (float)w / (float)h;
    std::vector<float> A((size_t)w * h, 0.0f), B((size_t)w * h, 0.0f);
    const int x0 = 4 * BP[pl][0] + SUB[sub][0], y0 = 4 * BP[pl][1] + SUB[sub][1];
    for (int y = y0; y < y0 + 4; y++)
        for (int x = x0; x < x0 + 4; x++)
            A[(size_t)(y / 2) * w + (size_t)(x / 2)] += LAMP * 0.25f;
    const float mx = ((float)x0 + 2.0f) / 2.0f, my = ((float)y0 + 2.0f) / 2.0f, win = 1.4f * s + 8.0f;
    const float sp = sqrtf(6.28318531f * fmaxf(0.5f, s * s / spiral)) / 3.0f;
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++)
        {
            if (fabsf((float)x + 0.5f - mx) > win + 6.0f * sp || fabsf((float)y + 0.5f - my) > win + 6.0f * sp)
                continue;
            float a = 0.0f;
            for (int j = -2; j <= 2; j++)
                for (int i = -2; i <= 2; i++)
                    a += s < 2.0f ? (i == 0 && j == 0 ? 25.0f * A[(size_t)y * w + x] : 0.0f)
                                  : pc_bil(A, w, h, (float)x + (float)i * sp, (float)y + (float)j * sp);
            B[(size_t)y * w + x] = a / 25.0f;
        }
    const double norm = pc_rim_norm(p);
    const float rs = fmaxf(0.5f, s * s / spiral), ap = 0.1f * p.focal / (2.0f * p.own), fac = ap / s;
    const float vx = 18.0f / p.focal * p.barrel_l;
    std::vector<float> O((size_t)w * h, 0.0f);
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++)
        {
            if (hypotf((float)x + 0.5f - mx, (float)y + 0.5f - my) > win)
                continue; /* the plane is black there: nothing reaches */
            const float cx = ((float)x + 0.5f) / (float)w * 2.0f - 1.0f, cy = ((float)y + 0.5f) / (float)h * 2.0f - 1.0f;
            const float st = pc_st(p, cx, cy), t = hypotf(cx * vx, cy * vx / aspect);
            const float ul = hypotf(cx * aspect, cy), ux = ul > 1e-6f ? cx * aspect / ul : 1.0f, uy = ul > 1e-6f ? cy / ul : 0.0f;
            float acc = B[(size_t)y * w + x], tot = 1.0f, r = rs, ang = 0.0f;
            for (int k = 0; k < 192 && r < s + 0.5f; k++)
            {
                const float ox = cosf(ang) * r, oy = sinf(ang) * r;
                const float smp = pc_bil(B, w, h, (float)x + ox, (float)y + oy);
                const float qr = (-ox * ux - oy * uy) * st, qt = -ox * -uy + -oy * ux, dist = hypotf(qr, qt);
                float cov = sat(s - dist + 0.5f);
                const float xr = sat(dist / s), ot = (xr - 1.0f) / p.ow;
                const float prof = (float)((1.0 + p.outer * exp(-(double)ot * ot)) * norm);
                cov *= sat((p.barrel_r - hypotf(-t - qr * fac, -qt * fac)) / fac + 0.5f);
                acc += mixf(acc / tot, smp * prof, cov);
                tot += 1.0f;
                ang += 2.39996323f;
                r += rs / r;
            }
            O[(size_t)y * w + x] = acc / tot;
        }
    /* the moments along the lamp's field radius */
    const float lcx = mx / (float)w * 2.0f - 1.0f, lcy = my / (float)h * 2.0f - 1.0f, ll = hypotf(lcx * aspect, lcy);
    const float rx = ll > 1e-6f ? lcx * aspect / ll : 1.0f, ry = ll > 1e-6f ? lcy / ll : 0.0f;
    double sw = 0.0, sx = 0.0, sy = 0.0;
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++)
        {
            const double v = std::max(O[(size_t)y * w + x], 0.0f);
            sw += v, sx += v * ((double)x + 0.5), sy += v * ((double)y + 0.5);
        }
    PcOut o;
    o.sum = (float)sw;
    if (sw <= 0.0)
        return o;
    const double cxm = sx / sw, cym = sy / sw;
    double rr = 0.0, tt = 0.0;
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++)
        {
            const double v = std::max(O[(size_t)y * w + x], 0.0f), dx = (double)x + 0.5 - cxm, dy = (double)y + 0.5 - cym;
            const double a = dx * rx + dy * ry, b = -dx * ry + dy * rx;
            rr += v * a * a, tt += v * b * b;
        }
    o.ratio = (float)sqrt(rr / std::max(tt, 1e-12));
    return o;
}

/* ---------------------------------------------------------------- the suite at one quality */
static const float CS[4] = {6.0f, 8.0f, 12.0f, -8.0f};
struct QBio
{
    float rad[NBP][4] = {}; /* S: radial over tangential (rms), the GPU */
    float dq[NBP][2] = {};  /* D: the five sub places' mean at circles 8, 12 (the corner, right and top edges) */
};
static void suite(const Kern &k, const char *q, QBio &qb)
{
    const bool quarter = g_ds == 4u;
    const float G = quarter ? 1.0f : 2.0f;
    Scene s;
    Out o;
    float mx, my;
    /* S: the shape against the reference, the axis, the ratio */
    Cmp wc;
    float wiou_thin = 1.0f, wax = 0.0f, wax_round = 0.0f, mid_tw = 0.0f, mid_in = 0.0f, mid_sum = 0.0f, mid_round = 0.0f;
    float mid_dd = 0.0f, mid_dsum = 0.0f;
    int thin = 0;
    bool sane_all = true;
    for (int pl = 0; pl < NBP; pl++)
        for (int ci = 0; ci < 4; ci++)
        {
            bio_on(g_bio.bk);
            bio_scene(s, CS[ci], pl, 0, 0.0f, &mx, &my);
            run(k, s, Z_SUBJ, o);
            sane_all = sane_all && sane(o) && guard_ok(o);
            const std::vector<float> Gp = gpu_a(o), R = ref_a(o, g_lastk, g_bio.bk.table.data());
            const Shape sg = shape_of(Gp), sr = shape_of(R);
            Cmp c = compare(Gp, R, sg, sr);
            float rx, ry;
            field_dir(mx, my, 1.0f, &rx, &ry);
            const float ax = pl != P_MID ? axis_diff(sg.axis, across(rx, ry)) : 0.0f;
            qb.rad[pl][ci] = rad_rms(sg, rx, ry);
            /* the over-half mask's IoU on a shape under 3 texels wide: its edge texels are most of it (a texel's step of
             * the threshold moves a tenth of the mask); there 0.93 */
            const bool is_thin = narrow(sr) < 3.0f;
            const float iou = c.iou;
            if (is_thin)
                thin++, wiou_thin = std::min(wiou_thin, c.iou), c.iou = 1.0f;
            worst_of(wc, c);
            /* the moments' axis is held to 3 degrees where the shape is clearly long (rms radial / tangential <= 0.71: its
             * moments' ratio >= 2); a rounder one (x 0.5 and the top edge, about 0.75) tilts with the spiral's own pattern
             * (the reference, on the same samples, tilts alike): 8 there */
            if (qb.rad[pl][ci] <= 0.71f)
                wax = std::max(wax, ax);
            else
                wax_round = std::max(wax_round, ax);
            printf("    S %-7s %-10s circle %+5.1f (l %.2f): radial / tangential %.3f (ref %.3f), axis %.1f deg off across "
                   "the radius, worst %.4f, IoU %.3f%s, centroid %.3f, ratio %.4f\n",
                   q, BP_NAME[pl], CS[ci], field_l(mx, my), qb.rad[pl][ci], rad_rms(sr, rx, ry), ax, c.worst,
                   iou, is_thin ? " (thin)" : "", c.dc, c.drat);
            /* the middle: the twin's picture (the squeeze must not show where l = 0) */
            if (pl == P_MID)
            {
                bio_on(g_twin.bk);
                Out ot;
                run(k, s, Z_SUBJ, ot);
                const std::vector<float> T = gpu_a(ot), RT = ref_a(ot, g_lastk, g_twin.bk.table.data());
                const Shape stw = shape_of(T), srt = shape_of(RT);
                for (size_t i = 0; i < T.size(); i++)
                {
                    mid_tw = std::max(mid_tw, fabsf(Gp[i] - T[i]) / stw.P);
                    if (T[i] >= 0.9f * stw.P && Gp[i] >= 0.9f * stw.P)
                        mid_in = std::max(mid_in, fabsf(Gp[i] - T[i]) / stw.P);
                    mid_dd = std::max(mid_dd, fabsf((Gp[i] - T[i]) - (R[i] - RT[i])) / stw.P);
                }
                mid_sum = std::max(mid_sum, fabsf(sg.sum / stw.sum - 1.0f));
                mid_dsum = std::max(mid_dsum, fabsf(sg.sum / stw.sum - sr.sum / srt.sum));
                mid_round = std::max(mid_round, fabsf(qb.rad[pl][ci] - 1.0f));
            }
        }
    bio_off();
    printf("  %s S: against the reference worst %.4f of the plateau, IoU %.3f (%d thin shapes: %.3f), centroid %.3f, axis "
           "%.2f, ratio %.4f; the long axis %.1f deg off across the radius at worst (%.1f where rounder)\n",
           q, wc.worst, wc.iou, thin, wiou_thin, wc.dc, wc.dax, wc.drat, wax, wax_round);
    printf("  %s S the middle: round (radial / tangential %.3f off 1); against the twin's picture inside %.4f of the plateau "
           "(any texel %.4f), sum %.4f - the reference's own difference the same within %.4f of the plateau, sum %.4f\n",
           q, mid_round, mid_in, mid_tw, mid_sum, mid_dd, mid_dsum);
    CHECK(sane_all, "%s S: a NaN / Inf, alpha or a word past the scratch", q);
    CHECK(wc.worst <= 0.03f && wc.iou >= 0.97f && wiou_thin >= 0.93f && wc.dc <= 0.25f && wc.dax <= 2.0f && wc.drat <= 0.03f,
          "%s S: against the reference (worst %.4f, IoU %.3f / %.3f, centroid %.3f, axis %.2f, ratio %.4f)", q, wc.worst, wc.iou,
          wiou_thin, wc.dc, wc.dax, wc.drat);
    CHECK(wax <= 3.0f && wax_round <= 8.0f, "%s S: the long axis %.1f / %.1f deg off across the radius", q, wax, wax_round);
    /* the design's "every texel within 3 % of the twin's" does not hold: a byte map squeezed 2.9 x has its anti-aliased
     * edge and its haze over 2.9 x more of the circle, and its `one` (the mean over the texels past 5 %) takes more edge
     * texels - at l = 0 the PC's own formula (the reference, the same samples) differs between the two maps alike. So held:
     * the middle stays round, and the GPU's difference from the twin is the reference's (FABLE-BIOTAR-DESIGN.md 2.3, H1) */
    CHECK(mid_round <= 0.03f && mid_dd <= 0.03f && mid_dsum <= 0.01f, "%s S the middle: round %.4f, the twin's difference "
          "%.4f off the reference's, sum %.4f", q, mid_round, mid_dd, mid_dsum);
    for (int ci : {1, 2})
    {
        const float m = qb.rad[P_MID][ci], x5 = qb.rad[P_X5][ci], re = qb.rad[P_RIGHT][ci], co = qb.rad[P_CORNER][ci];
        CHECK(m > x5 && x5 > re && x5 > co && co <= 0.75f * m,
              "%s S circle %.0f: middle %.3f, x 0.5 %.3f, right edge %.3f, corner %.3f", q, CS[ci], m, x5, re, co);
    }

    /* E: the flat field (circles 6, 8, 12; the middle, x 0.5, the corner); the lamp's sum near the corner */
    float flat = 0.0f, flat_ref = 0.0f, flat_gr = 0.0f, sum_round = 0.0f, sum_twin = 0.0f, sum_ref = 0.0f;
    for (float c : {6.0f, 8.0f, 12.0f})
    {
        bio_on(g_bio.bk);
        bio_scene(s, c, P_MID, 0, 1.0f, &mx, &my);
        run(k, s, Z_SUBJ, o);
        const std::vector<float> Gp = gpu_a(o), R = ref_a(o, g_lastk, g_bio.bk.table.data());
        float fp[3][2] = {};
        int pi = 0;
        for (int pl : {P_MID, P_X5, P_CORNER})
        {
            for (int dy = -2; dy <= 2; dy++)
                for (int dx = -2; dx <= 2; dx++)
                {
                    const size_t i = (size_t)((int)(((float)BP[pl][1] + 0.5f) * G) + dy) * g_L.W4 +
                                     (size_t)((int)(((float)BP[pl][0] + 0.5f) * G) + dx);
                    flat = std::max(flat, fabsf(Gp[i] - 1.0f)), flat_ref = std::max(flat_ref, fabsf(R[i] - 1.0f));
                    flat_gr = std::max(flat_gr, fabsf(Gp[i] - R[i]));
                    fp[pi][0] += (Gp[i] - 1.0f) / 25.0f, fp[pi][1] += (R[i] - 1.0f) / 25.0f;
                }
            pi++;
        }
        printf("    E %s circle %.0f: a flat field's mean off at the middle %+.4f (ref %+.4f), x 0.5 %+.4f (%+.4f), the corner "
               "%+.4f (%+.4f)\n",
               q, c, fp[0][0], fp[0][1], fp[1][0], fp[1][1], fp[2][0], fp[2][1]);
        float sm[3];
        bio_scene(s, c, P_CORNER, 0, 0.0f, &mx, &my);
        for (int v = 0; v < 3; v++)
        {
            if (v == 0)
                bio_on(g_bio.bk);
            else if (v == 1)
                bio_on(g_twin.bk);
            else
                bio_off();
            run(k, s, Z_SUBJ, o);
            sm[v] = shape_of(gpu_a(o)).sum;
            if (v == 0)
                sum_ref = std::max(sum_ref, fabsf(sm[0] / shape_of(ref_a(o, g_lastk, g_bio.bk.table.data())).sum - 1.0f));
        }
        printf("    E %s circle %.0f: the lamp near the corner, its sum over round bokeh's %.4f, over the twin's %.4f\n", q, c,
               sm[0] / sm[2], sm[0] / sm[1]);
        sum_round = std::max(sum_round, fabsf(sm[0] / sm[2] - 1.0f)), sum_twin = std::max(sum_twin, fabsf(sm[0] / sm[1] - 1.0f));
    }
    bio_off();
    printf("  %s E: a flat field %.4f off (the reference %.4f, the two %.4f apart); the lamp near the corner: its sum %.4f off round bokeh's, "
           "%.4f off the twin's, %.4f off the reference's (circles 6, 8, 12)\n",
           q, flat, flat_ref, flat_gr, sum_round, sum_twin, sum_ref);
    /* the flat field: off 1 by up to 11 % at the middle, the reference alike - a map whose light changes with the side (its
     * -x side brighter) seen from the very middle: every sample's own turn points
     * that side at the pixel. dofmap's C1 for such maps (its drop): the reference's error + 1.5 %, and the reference's
     * within 1.5 %. The lamp's sum: the reference's within 3 % (dofmap C2); round bokeh's and the twin's within 8 % (the
     * design's 4 % is its model's; the PC's formula with these samples moves alike, 3-7 %) */
    CHECK(flat <= flat_ref + 0.015f && flat_gr <= 0.015f, "%s E: the flat field %.4f off (the reference %.4f, %.4f apart)", q,
          flat, flat_ref, flat_gr);
    CHECK(sum_ref <= 0.03f && sum_round <= 0.08f && sum_twin <= 0.08f, "%s E: the lamp's sum %.4f off the reference, %.4f "
          "off round, %.4f off the twin", q, sum_ref, sum_round, sum_twin);

    /* F: the stop (opening 0.536), the corner and the middle at circle 12 */
    {
        float rad[2][2];
        std::vector<float> mid[2], midr[2];
        for (int v = 0; v < 2; v++)
        {
            const MapBaked &b = v ? g_bio.stop : g_bio.bk;
            bio_on(b);
            bio_scene(s, 12.0f, P_CORNER, 0, 0.0f, &mx, &my);
            run(k, s, Z_SUBJ, o);
            const std::vector<float> Gp = gpu_a(o), R = ref_a(o, g_lastk, b.table.data());
            float rx, ry;
            field_dir(mx, my, 1.0f, &rx, &ry);
            rad[v][0] = rad_rms(shape_of(Gp), rx, ry), rad[v][1] = rad_rms(shape_of(R), rx, ry);
            bio_scene(s, 12.0f, P_MID, 0, 0.0f, &mx, &my);
            run(k, s, Z_SUBJ, o);
            mid[v] = gpu_a(o), midr[v] = ref_a(o, g_lastk, b.table.data());
        }
        bio_off();
        const Shape m0 = shape_of(mid[0]), m1 = shape_of(mid[1]);
        float dmr = 0.0f;
        for (size_t i = 0; i < mid[0].size(); i++)
            dmr = std::max(dmr, fabsf((mid[1][i] - mid[0][i]) - (midr[1][i] - midr[0][i])) / m0.P);
        const float drat = fabsf(m1.ratio / m0.ratio - 1.0f), dg = rad[1][0] - rad[0][0], dr = rad[1][1] - rad[0][1];
        printf("  %s F the stop (opening 0.536): the corner's radial / tangential %.3f -> %.3f (reference %.3f -> %.3f); "
               "the middle: moments' ratio %.4f off, texels %.4f of its plateau off the reference's change\n",
               q, rad[0][0], rad[1][0], rad[0][1], rad[1][1], drat, dmr);
        CHECK(dr >= 0.03f && dg > 0.0f && fabsf(dg - dr) <= 0.03f * rad[0][1], "%s F the corner: change %.4f against the "
              "reference's %.4f", q, dg, dr);
        CHECK(drat <= 0.01f && dmr <= 0.03f, "%s F the middle: ratio %.4f, texels %.4f", q, drat, dmr);
    }

    /* J: five sub-texel places near the corner, circles 6, 8, 12: the mean of the top texels (4, Half 16), sd / mean */
    {
        const size_t ntop = quarter ? 4u : 16u;
        float jb[3] = {}, jt[3] = {}, j0[3] = {};
        for (int ci = 0; ci < 3; ci++)
        {
            float pk[3][5];
            for (int sb = 0; sb < 5; sb++)
            {
                bio_scene(s, CS[ci], P_CORNER, sb, 0.0f, &mx, &my);
                for (int v = 0; v < 3; v++)
                {
                    if (v == 0)
                        bio_on(g_bio.bk);
                    else if (v == 1)
                        bio_on(g_twin.bk);
                    else
                        bio_off();
                    run(k, s, Z_SUBJ, o);
                    std::vector<float> Gp = gpu_a(o);
                    std::sort(Gp.begin(), Gp.end(), std::greater<float>());
                    double t = 0.0;
                    for (size_t i = 0; i < ntop; i++)
                        t += Gp[i];
                    pk[v][sb] = (float)(t / (double)ntop);
                }
            }
            const auto sd = [](const float *v) {
                double m = 0.0, q2 = 0.0;
                for (int i = 0; i < 5; i++)
                    m += v[i] / 5.0;
                for (int i = 0; i < 5; i++)
                    q2 += (v[i] - m) * (v[i] - m) / 5.0;
                return (float)(sqrt(q2) / std::max(m, 1e-9));
            };
            jb[ci] = sd(pk[0]), jt[ci] = sd(pk[1]), j0[ci] = sd(pk[2]);
        }
        bio_off();
        printf("  %s J: the peak's sd near the corner at circles 6 / 8 / 12: %.1f / %.1f / %.1f %% (the twin %.1f / %.1f / "
               "%.1f %%, round bokeh %.1f / %.1f / %.1f %%)\n",
               q, 100.0f * jb[0], 100.0f * jb[1], 100.0f * jb[2], 100.0f * jt[0], 100.0f * jt[1], 100.0f * jt[2],
               100.0f * j0[0], 100.0f * j0[1], 100.0f * j0[2]);
        for (int ci = 0; ci < 3; ci++)
            CHECK(jb[ci] <= (quarter ? 0.08f : 0.04f), "%s J: the peak's sd %.1f %% at circle %.0f", q, 100.0f * jb[ci], CS[ci]);
    }

    /* D's GPU half: the five sub places' mean at circles 8, 12 */
    for (int pl : {P_RIGHT, P_TOP, P_CORNER})
        for (int ci = 0; ci < 2; ci++)
        {
            float m = 0.0f;
            for (int sb = 0; sb < 5; sb++)
            {
                bio_on(g_bio.bk);
                bio_scene(s, ci ? 12.0f : 8.0f, pl, sb, 0.0f, &mx, &my);
                run(k, s, Z_SUBJ, o);
                float rx, ry;
                field_dir(mx, my, 1.0f, &rx, &ry);
                m += rad_rms(shape_of(gpu_a(o)), rx, ry) / 5.0f;
            }
            qb.dq[pl][ci] = m;
        }
    bio_off();

    /* P2: the thinnest map (one texel column) at the corner, circle 12: it runs */
    {
        uint8_t col[WL_MAP_BYTES] = {};
        for (int y = 4; y < 124; y++)
            col[y * WLG_SIDE + 64] = 200;
        const MapBaked b1 = map_bake(map_wld(col, 1.5f), 1, 0);
        bio_on(b1);
        bio_scene(s, 12.0f, P_CORNER, 0, 0.0f, &mx, &my);
        run(k, s, Z_SUBJ, o);
        const Shape sh = shape_of(gpu_a(o));
        bio_off();
        printf("  %s P2: a one-texel-column map at the corner: packed %s, sane %s, the lamp's sum %.3g\n", q,
               b1.pack ? "yes" : "no", sane(o) && guard_ok(o) ? "yes" : "NO", sh.sum);
        CHECK(b1.pack && sane(o) && guard_ok(o) && sh.sum > 0.0f, "%s P2: the one-texel-column map", q);
    }
}

/* ---------------------------------------------------------------- T: the private tool's file */
static bool read_file(const char *p, std::vector<uint8_t> &f)
{
    f.clear();
    FILE *fp = fopen(p, "rb");
    if (!fp)
        return false;
    fseek(fp, 0, SEEK_END);
    f.resize((size_t)ftell(fp));
    rewind(fp);
    const bool ok = fread(f.data(), 1, f.size(), fp) == f.size();
    fclose(fp);
    return ok;
}
static void test_t(const char *xf, const char *tf)
{
    std::vector<uint8_t> f, t;
    const bool rf = read_file(xf, f), rt = tf && tf[0] && read_file(tf, t);
    uint64_t bytes = 0;
    MapRd rd{&f};
    const char *why = rf ? wl_mini_read(rd, f.size(), wl_x_rec(WL_X_BASE + 1, true), g_map_mini, &bytes) : "not read";
    const bool ok = why == nullptr;
    const uint32_t n = ok ? wlg_u(g_map_mini + 12) : 0u;
    const size_t each = 88 + 24 * (size_t)n;
    std::vector<uint32_t> half(WM_HALF_WORDS);
    uint32_t c3[WL_HALF_WORDS];
    static uint32_t tab[WLG_WORDS];
    const bool baked = ok && !wl_bake_curves(g_map_mini, bytes, 1u, wl_key{WL_X_BASE + 1, 100, 100, 1777u, 0}, tab, c3);
    const bool packed = baked && wl_map_pack(g_map_mini + 16 + each, c3, WL_X_BASE + 1, half.data(), wl_x_kind(g_map_mini + 16));
    const float sides = baked ? wl_cv(c3, 2, 130, 0) : 0.0f, own = ok ? wlg_f(g_map_mini + 16 + 40) : 0.0f;
    const float focal = ok ? wlv_focal_mm((const char *)g_map_mini + 16, 40) : 0.0f;
    /* record 1 and map 0: the trioplan's file (header 16, one record, one map) */
    const bool same1 = ok && rt && t.size() == 16 + each + WL_MAP_BYTES && f.size() >= 16 + 2 * each + WL_MAP_BYTES &&
                       wlg_u(t.data() + 12) == n && memcmp(f.data() + 16, t.data() + 16, each) == 0 &&
                       memcmp(f.data() + 16 + 2 * each, t.data() + 16 + each, WL_MAP_BYTES) == 0;
    printf("  T the tool's extra.wld: lens 146 %s (%s), kind %u, boost %.1f, curves %s, packed %s, sides %.3f (the notes' "
           "corner %.3f), own f/%.2f, its own view %.0f mm; record 1 and map 0 %s the trioplan's\n",
           ok ? "read" : "NOT read", why ? why : "ok", ok ? wl_x_kind(g_map_mini + 16) : 0u,
           ok ? (double)wl_x_boost(g_map_mini + 16) : 0.0, baked && !wl_curves_flat(c3) ? "not flat" : "FLAT or not baked",
           packed ? "yes" : "no", sides, g_a, own, focal, same1 ? "byte for byte" : "NOT");
    CHECK(ok && baked && packed && wl_x_kind(g_map_mini + 16) == 0u && wl_x_boost(g_map_mini + 16) == 0.0f &&
              !wl_curves_flat(c3) && half[WM_W_ROUND] == 0u,
          "T: lens 146 of the tool's file");
    CHECK(fabsf(sides - g_a) <= 0.02f && fabsf(own - 1.5f) <= 1e-6f && focal == 75.0f, "T: sides %.3f, own %.2f, focal %.0f",
          sides, own, focal);
    CHECK(same1, "T: record 1 and map 0 are not the trioplan's");
}

/* T2 (BIO_XFILE and BIO_WLD, the owner's windylens.wld where it is; printed, no bound): the middle lamp, lens 146 of the
 * tool's file against the record it was made from (BIO_LENS, its number), Quarter, circles 8 and 12 - does the squeeze
 * show where l = 0 with the real bytes (S's twin is made up)? */
static void test_t_middle(const Kern &k, const char *xf, const char *wf)
{
    std::vector<uint8_t> f, w;
    if (!read_file(xf, f) || !read_file(wf, w))
    {
        CHECK(false, "T2: a file not read");
        return;
    }
    const char *bl = getenv("BIO_LENS");
    const MapBaked b146 = map_bake(f, wl_x_rec(WL_X_BASE + 1, true), 0), bsrc = map_bake(w, (uint32_t)atoi(bl), 0);
    CHECK(b146.ok && b146.pack && bsrc.ok && bsrc.pack, "T2: the two lenses' maps");
    if (!(b146.pack && bsrc.pack))
        return;
    Scene s;
    Out o;
    float mx, my;
    for (float c : {8.0f, 12.0f})
    {
        std::vector<float> Gv[2];
        Shape sh[2];
        for (int v = 0; v < 2; v++)
        {
            bio_on(v ? bsrc : b146);
            bio_scene(s, c, P_MID, 0, 0.0f, &mx, &my);
            run(k, s, Z_SUBJ, o);
            Gv[v] = gpu_a(o), sh[v] = shape_of(Gv[v]);
        }
        float in = 0.0f, any = 0.0f;
        for (size_t i = 0; i < Gv[0].size(); i++)
        {
            any = std::max(any, fabsf(Gv[0][i] - Gv[1][i]) / sh[1].P);
            if (Gv[0][i] >= 0.9f * sh[1].P && Gv[1][i] >= 0.9f * sh[1].P)
                in = std::max(in, fabsf(Gv[0][i] - Gv[1][i]) / sh[1].P);
        }
        printf("  T2 the middle, circle %.0f: lens 146 against its source record: inside %.4f of the plateau (any texel %.4f), "
               "sum %+.4f, moments' ratio %.3f / %.3f\n",
               c, in, any, sh[0].sum / sh[1].sum - 1.0f, sh[0].ratio, sh[1].ratio);
    }
    bio_off();
}

int main(int argc, char **argv)
{
    if (argc < 2)
    {
        fprintf(stderr, "usage: biotar_test <tree spv dir>\n");
        return 2;
    }
    setvbuf(stdout, nullptr, _IOLBF, 0);
    g_notes = nums_parse(getenv("BIO_NUMS"));
    printf("  the numbers: %s; frame %ux%u\n", g_notes ? "the notes' (a, the PC preset)" : "made up (no notes)", W, H);
    bio_make(g_bio, g_a);
    bio_make(g_twin, 0.726f);
    for (const BioMap *m : {&g_bio, &g_twin})
    {
        float box[4], sd[4], reach;
        tab_texel(m->bk.table.data(), 1, 130, box);
        tab_texel(m->bk.table.data(), 2, 130, sd);
        memcpy(&reach, &m->bk.half[WM_W_REACH], 4);
        printf("  map: box %.1f x %.1f texels at %.1f %.1f, sides %.3f, gain %.3f, reach %.3f, round word %u, packed %s\n",
               2.0f * box[2], 2.0f * box[3], box[0], box[1], sd[0], sd[2], reach, m->bk.half[WM_W_ROUND],
               m->bk.pack ? "yes" : "no");
        CHECK(m->bk.ok && m->bk.pack && m->stop.ok && m->stop.pack && m->bk.half[WM_W_ROUND] == 0u, "the map's packs");
    }
    const char *xf = getenv("BIO_XFILE");
    if (xf && xf[0])
        test_t(xf, getenv("TRIO_XFILE"));
    gpu_init();
    layouts_init();
    const Kern kn = kern_make("tree", argv[1]);
    g_kfix = map_kfix;

    QBio qq, qh;
    g_ds = 4u;
    res_init();
    suite(kn, "Quarter", qq);
    const char *wf = getenv("BIO_WLD"), *bl = getenv("BIO_LENS");
    if (xf && xf[0] && wf && wf[0] && bl && atoi(bl) > 0)
        test_t_middle(kn, xf, wf);
    g_ds = 2u;
    res_init();
    suite(kn, "Half", qh);

    /* D: the PC's preset branch end to end against the GPU (the five sub places' mean) */
    static const char *const DN[2] = {"8", "12"};
    for (int pl : {P_RIGHT, P_CORNER, P_TOP})
        for (int ci = 0; ci < 2; ci++)
        {
            float pc = 0.0f;
            for (int sb = 0; sb < 5; sb++)
                pc += pc_swirl(ci ? 12.0f : 8.0f, pl, sb, g_pc).ratio / 5.0f;
            const float dq = qq.dq[pl][ci];
            printf("  D %-10s circle %2s: radial / tangential the PC %.3f, Quarter %.3f (%+.3f), Half %.3f\n", BP_NAME[pl], DN[ci],
                   pc, dq, dq - pc, qh.dq[pl][ci]);
            if (g_notes && pl != P_TOP)
                CHECK(dq >= 0.9f * pc && dq <= pc + 0.20f, "D %s circle %s: Quarter %.3f against the PC's %.3f", BP_NAME[pl],
                      DN[ci], dq, pc);
        }
    if (!g_notes)
        printf("  D: no bound (the notes' numbers are not given)\n");
    printf("biotar_test: %d checks, %d failed\n", g_checks, g_fail);
    return g_fail ? 1 : 0;
}
