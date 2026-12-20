/* dof_half_test.cpp - dofhalf 12-19 (notes-2/dofhalf/FABLE-DOFHALF-DESIGN.md 7): the DOF quality, with the REAL kernels
 * on lavapipe, in dof_edge_test.cpp's harness (the same scenes, the same measures):
 *   A  Quarter identical: the tree's kernels at ds 4 against dofedge's (021df13), every scene kind, two jitters, two
 *      focus distances, boost off / on, lens off / on: the output AND every scratch word (A, B, M, T) bit for bit;
 *   B  Half sane: no NaN / Inf, alpha kept, nothing written past the scratch, all in focus comes back as it went in, M's
 *      circles at each texel equal to the one at its own depth;
 *   C  the edge at Half: dofedge's table (4a-4d, 2a-2e, 1a-1c, the near bar) with the same bounds, the relative ones
 *      against Quarter (the tree's kernels);
 *   D  the blur's width in output pixels: a straight edge wholly at one circle, Half against the disk's own 10-90 %
 *      width (1.374 R) and against Quarter; a 2 x 2 px lamp's disc: diameter, energy, the plateau's ripple.
 * usage: dof_half_test <021df13 spv dir> <tree spv dir> */
#define DOF_EDGE_NO_MAIN
#include "dof_edge_test.cpp"

/* ---------------------------------------------------------------- A */
static void make_plain(Scene &s, float z, bool lamp, float lo, float hi)
{
    /* the far plane at one depth: lo left of x 192, hi right of it (lamp: a dark plane lo, a 2 x 2 px lamp hi at its
     * middle) */
    s.kind = K_FARFLAT;
    s.rgb.assign((size_t)W * H * 3u, lo);
    s.cov.assign((size_t)W * H, 0.0f);
    s.covn.assign((size_t)W * H, 0.0f);
    s.depth.assign((size_t)RW * RH, depth_of(z));
    for (uint32_t y = 0; y < H; y++)
        for (uint32_t x = 0; x < W; x++)
        {
            const bool on = lamp ? (x == 192u || x == 193u) && (y == 108u || y == 109u) : x >= 192u;
            if (on)
                for (int k = 0; k < 3; k++)
                    s.rgb[((size_t)y * W + x) * 3u + (size_t)k] = hi;
        }
}
/* the depth whose circle (quarter px) is c, the focus at Z_SUBJ (+ behind, - in front) */
static float z_of_circle(float c) { return 1.0f / (1.0f / Z_SUBJ - c / COCS); }

/* ---------------------------------------------------------------- C */
struct Suite
{
    EdgeStat ew = {}, ef = {};
    BandStat bw, bs;
    double tsd = 0.0, brms = 0.0, se[NSTRAW] = {}, sb[NSTRAW] = {};
    float side = 0.0f, near = 99.0f;
    bool sane = true, guard = true;
};
static void suite(const Kern &k, Suite &u)
{
    Scene far, farflat, subj;
    make_scene(K_FAR, 0.0f, 0.0f, far);
    make_scene(K_FARFLAT, 0.0f, 0.0f, farflat);
    Out ref, refflat, o;
    run(k, far, Z_SUBJ, ref);
    run(k, farflat, Z_SUBJ, refflat);
    make_scene(K_WEDGE, 0.0f, 0.0f, subj);
    const std::vector<float> dw = edge_dist(subj);
    std::vector<size_t> bandw;
    for (size_t i = 0; i < (size_t)W * H; i++)
        if (dw[i] <= 6.0f)
            bandw.push_back(i);
    make_scene(K_STRAW, 0.0f, 0.0f, subj);
    const std::vector<float> ds = edge_dist(subj);
    std::vector<float> temporal(bandw.size() * NJIT, 0.0f);
    StrawAcc sa[NSTRAW];
    auto worst = [](EdgeStat &w, const EdgeStat &a) {
        w.bias = std::max(w.bias, fabsf(a.bias)), w.dev = std::max(w.dev, a.dev), w.rms = std::max(w.rms, a.rms),
        w.jump = std::max(w.jump, a.jump);
    };
    for (int f = 0; f < NJIT; f++)
    {
        const float jx = halton(f + 1, 2) - 0.5f, jy = halton(f + 1, 3) - 0.5f;
        make_scene(K_WEDGE, jx, jy, subj);
        run(k, subj, Z_SUBJ, o);
        u.sane = u.sane && sane(o), u.guard = u.guard && guard_ok(o);
        worst(u.ew, edge_stat(subj, o, ref, true, true)), worst(u.ew, edge_stat(subj, o, ref, false, true));
        band_stat(subj, dw, o, ref, u.bw);
        for (size_t j = 0; j < bandw.size(); j++)
            temporal[j * NJIT + (size_t)f] = lum_at(o, bandw[j]);
        make_scene(K_FLAT, jx, jy, subj);
        run(k, subj, Z_SUBJ, o);
        u.sane = u.sane && sane(o), u.guard = u.guard && guard_ok(o);
        worst(u.ef, edge_stat(subj, o, refflat, true, false)), worst(u.ef, edge_stat(subj, o, refflat, false, false));
        make_scene(K_STRAW, jx, jy, subj);
        run(k, subj, Z_SUBJ, o);
        u.sane = u.sane && sane(o), u.guard = u.guard && guard_ok(o);
        for (int s = 0; s < NSTRAW; s++)
            straw_stat(subj, o, ref, s, sa[s]);
        u.side = std::max(u.side, side_stat(subj, ds, o, ref));
        band_stat(subj, ds, o, ref, u.bs);
        make_scene(K_NEAR, jx, jy, subj);
        run(k, subj, Z_SUBJ, o);
        u.sane = u.sane && sane(o), u.guard = u.guard && guard_ok(o);
        float sp, dummy;
        near_stat(subj, o, o, &sp, &dummy);
        u.near = std::min(u.near, sp);
    }
    for (size_t j = 0; j < bandw.size(); j++)
    {
        double m = 0.0, m2 = 0.0;
        for (int f = 0; f < NJIT; f++)
            m += temporal[j * NJIT + (size_t)f];
        m /= NJIT;
        for (int f = 0; f < NJIT; f++)
        {
            const double e = temporal[j * NJIT + (size_t)f] - m;
            m2 += e * e;
        }
        u.tsd += sqrt(m2 / NJIT) / contrast(ref, bandw[j]);
    }
    u.tsd /= (double)bandw.size();
    u.brms = sqrt(u.bw.e2 / (double)u.bw.n);
    for (int s = 0; s < NSTRAW; s++)
        u.se[s] = sa[s].err / (double)sa[s].ncore, u.sb[s] = (double)sa[s].broken / (double)sa[s].rows;
}

/* ---------------------------------------------------------------- D */
/* the 10-90 % width of the edge at x 192, the mean over rows 60..155 (output px) */
static float edge_width(const Out &o, float lo, float hi)
{
    double sum = 0.0;
    int n = 0;
    const float l0 = 0.30f * lo + 0.59f * lo + 0.11f * lo, l1 = 0.30f * hi + 0.59f * hi + 0.11f * hi;
    for (uint32_t y = 60; y < 156; y++)
    {
        float at[2] = {-1.0f, -1.0f};
        const float lv[2] = {l0 + 0.1f * (l1 - l0), l0 + 0.9f * (l1 - l0)};
        for (int t = 0; t < 2; t++)
            for (uint32_t x = 100; x < 290; x++)
            {
                const float a = lum_out(o, x - 1u, y), b = lum_out(o, x, y);
                if (a < lv[t] && b >= lv[t])
                {
                    at[t] = (float)x - 1.0f + (lv[t] - a) / (b - a);
                    break;
                }
            }
        if (at[0] >= 0.0f && at[1] >= 0.0f)
            sum += at[1] - at[0], n++;
    }
    return n ? (float)(sum / n) : -1.0f;
}
struct LampStat
{
    float diam, energy, ripple;
};
/* the lamp's disc around (193, 109): its diameter at half its plateau along the row and the column, the energy over
 * the plane, the plateau's max / min within 0.5 R */
static LampStat lamp_disc(const Out &o, float bg, float Rpx)
{
    LampStat s = {};
    const float lb = bg;
    double e = 0.0;
    for (uint32_t y = 0; y < H; y++)
        for (uint32_t x = 0; x < W; x++)
            e += lum_out(o, x, y) - lb;
    s.energy = (float)e;
    float mx = 0.0f, mn = 1e30f;
    for (int dy = -(int)(0.5f * Rpx); dy <= (int)(0.5f * Rpx); dy++)
        for (int dx = -(int)(0.5f * Rpx); dx <= (int)(0.5f * Rpx); dx++)
            if (dx * dx + dy * dy <= 0.25f * Rpx * Rpx)
            {
                const float v = lum_out(o, (uint32_t)(193 + dx), (uint32_t)(109 + dy)) - lb;
                mx = std::max(mx, v), mn = std::min(mn, v);
            }
    s.ripple = mn > 0.0f ? mx / mn : 99.0f;
    const float half = 0.5f * (mx + mn) * 0.5f;
    float d = 0.0f;
    for (int axis = 0; axis < 2; axis++)
    {
        int a = 0, b = 0;
        for (int t = 0; t < 120; t++)
        {
            const uint32_t x = axis ? 193u : (uint32_t)(193 + t), y = axis ? (uint32_t)(109 + t) : 109u;
            if (x >= W || y >= H || lum_out(o, x, y) - lb < half)
                break;
            b = t;
        }
        for (int t = 0; t < 120; t++)
        {
            const int xx = axis ? 192 : 192 - t, yy = axis ? 108 - t : 108;
            if (xx < 0 || yy < 0 || lum_out(o, (uint32_t)xx, (uint32_t)yy) - lb < half)
                break;
            a = t;
        }
        d += (float)(a + b + 2);
    }
    s.diam = 0.5f * d;
    return s;
}

int main(int argc, char **argv)
{
    if (argc < 3)
    {
        fprintf(stderr, "usage: dof_half_test <021df13 spv dir> <tree spv dir>\n");
        return 2;
    }
    setvbuf(stdout, nullptr, _IOLBF, 0);
    gpu_init();
    layouts_init();
    const Kern ko = kern_make("021df13", argv[1]), kn = kern_make("tree", argv[2]);
    printf("  SPIR-V bytes   dofa    dofp    dofg    dofz\n");
    for (const Kern *k : {&ko, &kn})
        printf("  %-12s %6zu  %6zu  %6zu  %6zu\n", k->name, k->bytes[0], k->bytes[1], k->bytes[2], k->bytes[3]);

    /* A: Quarter identical */
    g_ds = 4u;
    res_init();
    {
        const Kind kinds[] = {K_FAR, K_FARFLAT, K_WEDGE, K_FLAT, K_STRAW, K_NEAR, K_PLANE, K_NEARIN};
        int runs = 0, same = 0;
        Out oo, on;
        for (const Kind kd : kinds)
            for (int f = 0; f < 2; f++)
                for (int v = 0; v < 5; v++)
                {
                    Scene s;
                    make_scene(kd, f ? halton(3, 2) - 0.5f : 0.0f, f ? halton(3, 3) - 0.5f : 0.0f, s);
                    g_boost = (v & 1) ? 150u : 0u, g_lenson = (v & 2) != 0;
                    const float focus = v == 4 ? 6.0f : Z_SUBJ;
                    run(ko, s, focus, oo);
                    run(kn, s, focus, on);
                    runs++;
                    const bool eq = oo.px == on.px && oo.hal == on.hal;
                    same += eq;
                    CHECK(eq, "A Quarter: scene %d frame %d variant %d: picture %s (half %zu), scratch %s", (int)kd, f, v,
                          oo.px == on.px ? "equal" : "DIFFERS", first_diff(oo.px, on.px),
                          oo.hal == on.hal ? "equal" : "DIFFERS");
                }
        g_boost = 0u, g_lenson = false;
        printf("  A Quarter against 021df13: %d of %d runs bit for bit (picture and every scratch word)\n", same, runs);
    }
    /* the Quarter references for C and D, the tree's kernels */
    Suite uq;
    suite(kn, uq);
    const float CIRC[4] = {1.5f, 3.0f, 6.0f, -8.0f};
    float wq[4], wh[4];
    LampStat lq[2], lh[2];
    Out o;
    for (int i = 0; i < 4; i++)
    {
        Scene s;
        make_plain(s, z_of_circle(CIRC[i]), false, 0.1f, 1.0f);
        run(kn, s, Z_SUBJ, o);
        wq[i] = edge_width(o, 0.1f, 1.0f);
    }
    for (int i = 0; i < 2; i++)
    {
        Scene s;
        make_plain(s, z_of_circle(i ? -8.0f : 3.0f), true, 0.05f, 50.0f);
        run(kn, s, Z_SUBJ, o);
        lq[i] = lamp_disc(o, 0.05f, 4.0f * (i ? 8.0f : 3.0f));
    }

    /* B, C, D at Half */
    g_ds = 2u;
    res_init();
    printf("  Half: DOF grid %ux%u, tiles %ux%u, scratch %u words\n", g_L.W4, g_L.H4, g_L.TW, g_L.TH, g_L.words);
    {
        Scene far;
        make_scene(K_FAR, 0.0f, 0.0f, far);
        run(kn, far, Z_FAR, o);
        std::vector<uint16_t> in((size_t)W * H * 4u);
        for (size_t i = 0; i < (size_t)W * H; i++)
        {
            for (int c = 0; c < 3; c++)
                in[4 * i + (size_t)c] = to_half(far.rgb[3 * i + (size_t)c]);
            in[4 * i + 3] = to_half(1.0f);
        }
        CHECK(o.px == in, "B Half, all in focus: the picture changed at half %zu", first_diff(o.px, in));
        CHECK(sane(o) && guard_ok(o), "B Half, all in focus: sane %d guard %d", (int)sane(o), (int)guard_ok(o));
        /* M's circle at each texel: the one at its own depth (the wedge, focus at the subject) */
        Scene w;
        make_scene(K_WEDGE, 0.0f, 0.0f, w);
        run(kn, w, Z_SUBJ, o);
        const float cf = COCS * (1.0f / Z_SUBJ - 1.0f / Z_FAR);
        uint32_t bad = 0, nfar = 0;
        for (uint32_t y = 0; y < g_L.H4; y++)
            for (uint32_t x = 0; x < g_L.W4; x++)
            {
                const uint32_t m = o.hal[g_L.offM + y * g_L.W4 + x];
                const float c = from_half((uint16_t)(m & 0xffffu));
                const int l = layer_at(K_WEDGE, ((float)x + 0.5f) * 2.0f, ((float)y + 0.5f) * 2.0f);
                const float want = l ? 0.0f : cf;
                nfar += l == 0;
                bad += fabsf(c - want) > 0.01f;
            }
        CHECK(nfar > 10000u && bad == 0u, "B Half: %u of %u texels' circles not their own depth's", bad, g_L.N);
        printf("  B Half: in focus %s, circles %u of %u off their depth's\n", o.px.size() ? "ok" : "-", bad, g_L.N);
    }
    Suite uh;
    suite(kn, uh);
    for (int i = 0; i < 4; i++)
    {
        Scene s;
        make_plain(s, z_of_circle(CIRC[i]), false, 0.1f, 1.0f);
        run(kn, s, Z_SUBJ, o);
        wh[i] = edge_width(o, 0.1f, 1.0f);
    }
    for (int i = 0; i < 2; i++)
    {
        Scene s;
        make_plain(s, z_of_circle(i ? -8.0f : 3.0f), true, 0.05f, 50.0f);
        run(kn, s, Z_SUBJ, o);
        lh[i] = lamp_disc(o, 0.05f, 4.0f * (i ? 8.0f : 3.0f));
    }

    printf("  worst of %d frames     4a dev  4b rms  4c jump |bias| | 4d dev  rms  jump | 2a halo  2b fr3-10  2c fr1.5-3  "
           "2d band  2e flicker\n", NJIT);
    for (int sd = 0; sd < 2; sd++)
    {
        const Suite &u = sd ? uh : uq;
        printf("  %-7s               %.2f    %.2f    %.2f    %.2f  |  %.2f   %.2f  %.2f |  %.3f    %.3f     %.3f     "
               "%.3f    %.4f\n",
               sd ? "Half" : "Quarter", u.ew.dev, u.ew.rms, u.ew.jump, u.ew.bias, u.ef.dev, u.ef.rms, u.ef.jump, u.bw.halo,
               u.bw.fr_far, u.bw.fr_near, u.brms, u.tsd);
    }
    printf("  straws (1/2/3/2h px)    core |err|                  rows broken              | 1c beside 4-8 | near spread\n");
    for (int sd = 0; sd < 2; sd++)
    {
        const Suite &u = sd ? uh : uq;
        printf("  %-7s               %.3f %.3f %.3f %.3f   %4.1f%% %4.1f%% %4.1f%% %4.1f%%  |    %.3f      | %.3f\n",
               sd ? "Half" : "Quarter", u.se[0], u.se[1], u.se[2], u.se[3], 100.0 * u.sb[0], 100.0 * u.sb[1],
               100.0 * u.sb[2], 100.0 * u.sb[3], u.side, u.near);
    }
    printf("  D edge 10-90 %% width (output px): circle  disk 1.374R  Quarter  Half\n");
    for (int i = 0; i < 4; i++)
        printf("                                     %+5.1f   %6.2f     %6.2f  %6.2f\n", CIRC[i],
               1.374f * 4.0f * fabsf(CIRC[i]), wq[i], wh[i]);
    printf("  D lamp disc (circle, mode): diameter  energy  plateau max/min\n");
    for (int i = 0; i < 2; i++)
        for (int sd = 0; sd < 2; sd++)
        {
            const LampStat &l = sd ? lh[i] : lq[i];
            printf("    %+5.1f %-7s               %6.1f  %8.1f  %.3f\n", i ? -8.0f : 3.0f, sd ? "Half" : "Quarter", l.diam,
                   l.energy, l.ripple);
        }

    /* B */
    CHECK(uh.sane, "B Half: a NaN / Inf or a changed alpha");
    CHECK(uh.guard, "B Half: a word past the scratch was written");
    /* C: dofedge's bounds (FABLE-DOFEDGE-DESIGN.md 10, 12), the relative ones against Quarter + 20 % */
    CHECK(uh.ew.dev <= 0.60f, "C 4a Half: edge deviation %.2f px (Quarter %.2f)", uh.ew.dev, uq.ew.dev);
    CHECK(uh.ew.rms <= 0.20f, "C 4b Half: edge RMS %.2f px (Quarter %.2f)", uh.ew.rms, uq.ew.rms);
    CHECK(uh.ew.jump <= 0.70f, "C 4c Half: column jump %.2f px (Quarter %.2f)", uh.ew.jump, uq.ew.jump);
    CHECK(uh.ef.dev <= 0.45f && uh.ef.rms <= 0.15f && uh.ef.jump <= 0.45f, "C 4d Half, flat: dev %.2f rms %.2f jump %.2f",
          uh.ef.dev, uh.ef.rms, uh.ef.jump);
    CHECK(uh.bw.halo <= 0.012f, "C 2a Half: halo %.3f (Quarter %.3f)", uh.bw.halo, uq.bw.halo);
    CHECK(uh.bw.fr_far <= uq.bw.fr_far + 0.01f, "C 2b Half: fringe 3-10 px %.3f (Quarter %.3f)", uh.bw.fr_far,
          uq.bw.fr_far);
    CHECK(uh.bw.fr_near <= 0.26f, "C 2c Half: fringe 1.5-3 px %.3f (Quarter %.3f)", uh.bw.fr_near, uq.bw.fr_near);
    CHECK(uh.brms <= 1.2 * uq.brms, "C 2d Half: band error RMS %.3f (Quarter %.3f)", uh.brms, uq.brms);
    CHECK(uh.tsd <= 1.2 * uq.tsd, "C 2e Half: band flicker %.4f (Quarter %.4f)", uh.tsd, uq.tsd);
    for (int s = 1; s < 3; s++)
        CHECK(uh.se[s] <= 0.08 && uh.sb[s] <= 0.12, "C 1a Half: straw %d px core |err| %.3f, rows broken %.1f%%", s + 1,
              uh.se[s], 100.0 * uh.sb[s]);
    CHECK(uh.se[0] <= uq.se[0] * 1.2 && uh.sb[0] <= uq.sb[0] * 1.2 + 0.01, "C 1b Half: 1 px straw |err| %.3f (Quarter %.3f), "
          "broken %.1f%% (Quarter %.1f%%)", uh.se[0], uq.se[0], 100.0 * uh.sb[0], 100.0 * uq.sb[0]);
    CHECK(uh.side <= 0.15f, "C 1c Half: beside the straws %.3f (Quarter %.3f)", uh.side, uq.side);
    CHECK(uh.near >= 0.8f * uq.near, "C near bar Half: spread %.3f (Quarter %.3f)", uh.near, uq.near);
    /* D: the width in output px */
    for (int i = 0; i < 4; i++)
    {
        const float disk = 1.374f * 4.0f * fabsf(CIRC[i]);
        const float eh = fabsf(wh[i] - disk), eq = fabsf(wq[i] - disk);
        CHECK(wh[i] > 0.0f && (eh <= 1.5f || eh <= 0.10f * disk || eh <= eq + 0.5f) && fabsf(wh[i] - wq[i]) <= 4.0f,
              "D edge at circle %+.1f: Half %.2f, Quarter %.2f, disk %.2f px", CIRC[i], wh[i], wq[i], disk);
    }
    for (int i = 0; i < 2; i++)
        CHECK(fabsf(lh[i].diam - lq[i].diam) <= 2.0f && fabsf(lh[i].energy - lq[i].energy) <= 0.05f * lq[i].energy &&
                  lh[i].ripple <= 1.25f * lq[i].ripple,
              "D lamp at circle %+.1f: diameter %.1f (Quarter %.1f), energy %.1f (Quarter %.1f), ripple %.3f (Quarter %.3f)",
              i ? -8.0f : 3.0f, lh[i].diam, lq[i].diam, lh[i].energy, lq[i].energy, lh[i].ripple, lq[i].ripple);
    printf("dof_half_test: %d checks, %d failed\n", g_checks, g_fail);
    return g_fail ? 1 : 0;
}
