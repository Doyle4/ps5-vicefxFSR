// wf_lab_noise.glsl - labtile (perf 12-20): the body of Lab's lattice noise, a fragment #included inside a function
// (wf_grain.glsl: wf_lab_noise for f4_grain.comp's tile, wf_grain_lab for the per-pixel form in f4_rcas.comp - inline
// there, as it was: a call would cost the last dispatch's kernel ~1 KB of SPIR-V, the compile arena).
// In scope before the include: ivec2 pos, uint frame, uvec4 gx0, gx1, float cell (gx0.x, checked), vec4 zc (the zones
// and the chroma, gx0.z's bytes / 100), vec3 n (the result: the three layers after the chroma mix). With WF_LAB_WRAP (f4_grain.comp) the cells are taken modulo the tile's period.
    // labbake (THIET-KE-LABBAKE-1219.md 3): the same sum as the PC's per-tap form (wf_grain.h wf_grain_lab_cpu), by
    // lattice cell: one axis at a time (x, then y), the three layers at once (their lattices shifted by o): the clump's
    // taps (r 0 or 1 each way) reach at most three cells from yb on (2 r <= cell: wf_grain.h wf_glab_at). A cell's
    // weight (y0..y2) is the sum over the taps of the tap x the cell's share (bilinear over the weights' root sum of
    // squares, per tap). After the first turn the x axis' are moved to x0..x2, xb. 1 tap: bit for bit the per-tap
    // form; 3 taps: the additions in another order (within one fp16 step)
    const int r = int(min(gx0.w & WF_GLAB_NT, 1u));
    vec3 x0, x1, x2, xb, y0 = vec3(0.0), y1 = y0, y2 = y0, yb = y0;
    vec2 q = (vec2(pos) + 0.5) / cell;
    vec3 o = vec3(0.0, 0.87, 0.37);
    for (int a = 0; a < 2; a++)
    {
        x0 = y0, x1 = y1, x2 = y2, xb = yb;
        y0 = y1 = y2 = vec3(0.0);
        yb = floor(vec3(q.x - float(r) / cell) - o);
        for (int k = -r; k <= r; k++)
        {
            const vec3 t = vec3(q.x - float(k) / cell) - o, c = floor(t), f = t - c, g = 1.0 - f;
            const vec3 nf = inversesqrt(g * g + f * f) * uintBitsToFloat(mix(gx1.y, gx1.x, k == 0));
            const bvec3 lo = equal(c, yb);
            y0 += mix(vec3(0.0), g * nf, lo);
            y1 += mix(g * nf, f * nf, lo);
            y2 += mix(f * nf, vec3(0.0), lo);
        }
        q = q.yx, o = vec3(0.0, 0.71, 0.81);
    }
    // the cells' values: a row's hash once, the three layers' at once
#ifdef WF_LAB_WRAP
    // labtile: the cells taken modulo the tile's period (gx0.w bits 8..23, cells; at least 4), so the tile repeats with
    // no seam; a cell inside 0 .. period - 1 is the per-pixel form's, bit for bit (the same integers into the hash)
    const int wp = int(max(gx0.w >> 8 & 0xffffu, 1u));
    const ivec3 bx = ivec3(xb) + 4 * wp, by = ivec3(yb) + 4 * wp;
    const uvec3 fs = wf_hmix(frame * 0x9E3779B1u + 0x7F4A7C15u) + uvec3(0u, 0x632BE5ABu, 0x85157AF5u);
#else
    const uvec3 sx = uvec3(ivec3(xb));
    const uvec3 sy = uvec3(ivec3(yb)) + (wf_hmix(frame * 0x9E3779B1u + 0x7F4A7C15u) + uvec3(0u, 0x632BE5ABu, 0x85157AF5u));
#endif
    n = vec3(0.0);
    for (int j = 0; j < r + 2; j++)
    {
#ifdef WF_LAB_WRAP
        const uvec3 hy = wf_hmix3(uvec3((by + j) % wp) + fs);
#else
        const uvec3 hy = wf_hmix3(sy + uint(j));
#endif
        vec3 row = vec3(0.0), w = x0, w1 = x1;
        for (int i = 0; i < r + 2; i++)
        {
#ifdef WF_LAB_WRAP
            row += w * (vec3(wf_hmix3(uvec3((bx + i) % wp) * 0x9E3779B1u ^ hy) & 0xFFFFFFu) / 8388608.0 - 1.0);
#else
            row += w * (vec3(wf_hmix3((sx + uint(i)) * 0x9E3779B1u ^ hy) & 0xFFFFFFu) / 8388608.0 - 1.0);
#endif
            w = w1, w1 = x2;
        }
        n += y0 * row;
        y0 = y1, y1 = y2;
    }
    const float mono = (n.r + n.g + n.b) / 3.0;
    n = vec3(mono) + (n - vec3(mono)) * zc.w;
