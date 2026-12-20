// wf_grain.glsl - WindyFilm step 5a: the grain (wf_grain.h says what and why; the PC's film.rs grain_tile and its
// composite's Grain Fine / Normal / Strong). Included by f4_grain.comp (the template) and f4_rcas.comp (the add).
// WF_GTILE_BUF: the template, uvec2 a texel (r g, b 0 as halves), 512 x 512. Step 5d (Even, Lab): WF_EVEN_BUF, a
// uvec2 buffer holding Even's three tables at WF_EVEN_BASE (wf_grain.h wf_even_pack: float bits, layer c's entry i at
// c * 64 + i, two to an element); without it Even adds nothing. Lab's numbers come in two uvec4 (wf_glab).
#define WF_GTILE 512u
#include "wf_code.glsl" // the display model (5e: shared with the halation's Lab passes)

// one hash, three at a time (Lab's layers)
uvec3 wf_hmix3(uvec3 h)
{
    h ^= h >> 16;
    h *= 0x7FEB352Du;
    h ^= h >> 15;
    h *= 0x846CA68Bu;
    h ^= h >> 16;
    return h;
}
#ifdef WF_GTILE_BUF
// the composite (f4_rcas.comp): the single hash is the triple's first
uint wf_hmix(uint h)
{
    return wf_hmix3(uvec3(h)).x;
}
#else
uint wf_hmix(uint h)
{
    h ^= h >> 16;
    h *= 0x7FEB352Du;
    h ^= h >> 15;
    h *= 0x846CA68Bu;
    h ^= h >> 16;
    return h;
}
#endif
// near-Gaussian unit noise from the four bytes of a hash (Irwin-Hall)
float wf_gauss(uint h)
{
    const float s = float(h & 255u) + float((h >> 8) & 255u) + float((h >> 16) & 255u) + float(h >> 24);
    return (s / 255.0 - 2.0) * 1.7320508;
}
float wf_tile_gauss(ivec2 p, uint c, uint seed)
{
    const uvec2 q = uvec2(p) & uvec2(WF_GTILE - 1u);
    return wf_gauss(wf_hmix(q.x * 0x9E3779B1u ^ wf_hmix(q.y * 0x85EBCA77u ^ (seed + c * 0x632BE5ABu))));
}

// labtile (perf 12-20): Lab's lattice noise of pixel pos, the three layers after the chroma mix - what wf_grain_lab
// scales by the zones and the amount. It depends on the pixel and the frame only, never on the picture: f4_grain.comp
// bakes it into the 512 x 512 template once a frame where the lattice's period divides the tile (wf_grain.h
// wf_glab_period; WF_LAB_WRAP there), and the composite then reads one texel a pixel instead of running it.
// gx0.w: bits 0..7 the taps past the centre, 8..23 the tile's period in cells, bit 31 the tile holds this frame's noise
#define WF_GLAB_NT 0xffu
#define WF_GLAB_BAKED 0x80000000u
#ifdef WF_LAB_WRAP
vec3 wf_lab_noise(ivec2 pos, uint frame, uvec4 gx0, uvec4 gx1)
{
    const float cell = uintBitsToFloat(gx0.x);
    const vec4 zc = vec4((uvec4(gx0.z) >> uvec4(0u, 8u, 16u, 24u)) & uvec4(255u)) / 100.0;
    vec3 n;
#include "wf_lab_noise.glsl"
    return n;
}
#endif
#ifdef WF_GTILE_BUF
// the std of the change in display codes at 7 code rows (amount 1, 35 mm, 5184 px wide), per stock and layer
const float WF_GROWS[7] = float[7](35.5, 67.5, 115.5, 163.5, 195.5, 227.5, 251.5);
const float WF_GSTD[84] = float[84](
    2.42, 3.80, 4.42, 3.96, 3.00, 1.53, 0.18, 2.75, 4.56, 5.51, 5.02, 3.89, 2.17, 0.26, 5.05, 8.12, 9.24, 7.96, 6.08, 3.24, 0.35,
    3.49, 4.94, 5.69, 4.77, 3.61, 1.88, 0.23, 3.82, 5.91, 6.84, 5.99, 4.60, 2.52, 0.34, 6.71, 10.5, 12.0, 9.71, 7.24, 3.85, 0.46,
    1.47, 2.33, 3.17, 3.58, 3.54, 3.32, 2.63, 1.84, 2.91, 3.98, 4.50, 4.44, 4.15, 3.13, 1.75, 2.77, 3.78, 4.27, 4.24, 3.96, 2.99,
    2.49, 5.75, 8.57, 8.66, 7.15, 4.21, 0.71, 2.49, 5.75, 8.57, 8.66, 7.15, 4.21, 0.71, 2.49, 5.75, 8.57, 8.66, 7.15, 4.21, 0.71);
float wf_gstd(uint stock, uint ch, float v)
{
    const uint b = (stock * 3u + ch) * 7u;
    if (v <= WF_GROWS[0])
        return WF_GSTD[b] * clamp(v / WF_GROWS[0], 0.0, 1.0);
    if (v >= WF_GROWS[6])
        return WF_GSTD[b + 6u] * clamp((255.0 - v) / (255.0 - WF_GROWS[6]), 0.0, 1.0);
    for (uint i = 0u; i < 6u; i++)
        if (v < WF_GROWS[i + 1u])
            return mix(WF_GSTD[b + i], WF_GSTD[b + i + 1u], (v - WF_GROWS[i]) / (WF_GROWS[i + 1u] - WF_GROWS[i]));
    return 0.0;
}
// wf_gstd for a colour stock, the stock picked by a branch: every wf_gstd call then has constant indices into WF_GSTD,
// as B&W 400's call has. all26 (12-16): the first blocks with NEG 400 grain killed the game on the console; the only
// code they ran that B&W 400's (all23, fine) never had was WF_GSTD indexed by the stock read at run time, which the
// console's compiler may put in memory the payload's driver never sets up
float wf_gstd_c(uint stock, uint ch, float v)
{
    if (stock == 0u)
        return wf_gstd(0u, ch, v);
    if (stock == 1u)
        return wf_gstd(1u, ch, v);
    if (stock == 2u)
        return wf_gstd(2u, ch, v);
    return wf_gstd(3u, ch, v);
}
vec3 wf_gtexel(ivec2 p)
{
    const uvec2 q = WF_GTILE_BUF[(uint(p.y) & (WF_GTILE - 1u)) * WF_GTILE + (uint(p.x) & (WF_GTILE - 1u))];
    return vec3(unpackHalf2x16(q.x), unpackHalf2x16(q.y).x);
}
// ---- step 5d, Even (the PC's grain 4..6, K_GRAIN 2): the same in display codes at every brightness ----
#ifdef WF_EVEN_BUF
float wf_even_tab(uint ch, uint i)
{
    const uint j = ch * 64u + i;
    const uvec2 q = WF_EVEN_BUF[WF_EVEN_BASE + (j >> 1)];
    return uintBitsToFloat((j & 1u) != 0u ? q.y : q.x);
}
// a uniform u through the layer's table (its inverse distribution; below the first entry towards -tail)
float wf_even_value(uint ch, float u)
{
    const float x = u * 64.0 - 1.0;
    if (x < 0.0)
        return mix(-wf_even_tab(ch, 63u), wf_even_tab(ch, 0u), u * 64.0);
    const uint i = min(uint(x), 62u);
    return mix(wf_even_tab(ch, i), wf_even_tab(ch, i + 1u), clamp(x - float(i), 0.0, 1.0));
}
float wf_even_at(ivec2 c, uint ch, uint seed)
{
    uint h = uint(c.x) * 374761393u + uint(c.y) * 668265263u + seed * 2654435761u + ch * 2246822519u;
    h ^= h >> 13;
    h *= 1274126177u;
    h ^= h >> 16;
    return wf_even_value(ch, float(h & 0xFFFFFFu) / 16777216.0);
}
// one layer at pixel pos: per pixel (cells of 1 px), or bilinear between the 2 px cells' corners
float wf_even_px(ivec2 pos, ivec2 i0, vec2 f, bool cells, uint ch, uint seed)
{
    if (!cells)
        return wf_even_at(pos, ch, seed);
    const float a = wf_even_at(i0, ch, seed), b = wf_even_at(i0 + ivec2(1, 0), ch, seed);
    const float e = wf_even_at(i0 + ivec2(0, 1), ch, seed), g = wf_even_at(i0 + ivec2(1, 1), ch, seed);
    return mix(mix(a, b, f.x), mix(e, g, f.x), f.y);
}
#endif
// hl: film_grain_highlights' fade (float bits, UBO byte 128), read only with the word's bit 7 (wf_grain.h WF_GHL_BIT)
vec3 wf_grain_even(vec3 L, ivec2 pos, uint word, uint frame, uint hl)
{
#ifdef WF_EVEN_BUF
    const uint gauge = word >> 5 & 3u, lv = word & 3u;
    const float cell = gauge <= 1u ? 2.0 : 1.0; // 8 / 16 mm 2 px cells, 35 / 65 mm per pixel
    const float amt = (lv == 1u ? 0.6 : lv == 2u ? 1.0 : 1.5) * (gauge == 3u ? 256.0 / 474.0 : 1.0);
    const uint seed = 0x67656E31u ^ wf_hmix(frame + 1u);
    const vec2 q = vec2(pos) / cell;
    const ivec2 i0 = ivec2(floor(q));
    const bool cells = cell > 1.0;
    const vec2 f = cells ? q - floor(q) : vec2(0.0);
    const vec3 dv = vec3(wf_even_px(pos, i0, f, cells, 0u, seed), wf_even_px(pos, i0, f, cells, 1u, seed),
                         wf_even_px(pos, i0, f, cells, 2u, seed)) *
                    (amt / 256.0);
    const vec3 v = vec3(wf_to_code(L.r), wf_to_code(L.g), wf_to_code(L.b));
    vec3 d = dv;
    if ((word & 128u) != 0u) // film_grain_highlights: off the bright parts, by the largest channel (the PC's curve)
        d *= 1.0 - clamp(uintBitsToFloat(hl), 0.0, 1.0) * smoothstep(150.0, 250.0, max(v.r, max(v.g, v.b)));
    return L + wf_grain_delta(L, min(v, vec3(254.75)), d);
#else
    return L;
#endif
}
// ---- step 5d, Lab (the PC's grain 7, K_GRAIN 3: WindyFilm labfx, film-lab's lattice noise) ----
// gx0: the cell (px), the amount (float bits), the zones (bytes of percent: dark, mid, bright, chroma), the taps past
// the centre; gx1: the taps (wf_grain.h wf_glab)
vec3 wf_grain_lab(vec3 L, ivec2 pos, uint word, uint frame, uvec4 gx0, uvec4 gx1)
{
    const float cell = uintBitsToFloat(gx0.x), amount = uintBitsToFloat(gx0.y);
    if (!(cell > 0.0) || isinf(cell))
        return L;
    // labtile: this block's template holds the noise (f4_grain.comp ran in front), else per pixel as before
    const vec4 zc = vec4((uvec4(gx0.z) >> uvec4(0u, 8u, 16u, 24u)) & uvec4(255u)) / 100.0;
    vec3 n;
    if ((gx0.w & WF_GLAB_BAKED) != 0u)
        n = wf_gtexel(pos);
    else
    {
#include "wf_lab_noise.glsl"
    }
    const vec3 v = min(vec3(wf_to_code(L.r), wf_to_code(L.g), wf_to_code(L.b)), vec3(254.75));
    const vec3 w601 = vec3(0.299, 0.587, 0.114);
    const float lm = dot(v, w601) / 255.0;
    const float z = (1.0 - smoothstep(0.0, 0.35, lm)) * zc.x +
                    smoothstep(0.12, 0.45, lm) * (1.0 - smoothstep(0.55, 0.88, lm)) * zc.y + smoothstep(0.62, 1.0, lm) * zc.z;
    const vec3 dv = ((word & 16u) != 0u ? vec3(dot(n, w601)) : n) * (amount * z);
    return L + wf_grain_delta(L, v, dv);
}
// the grain on light L (0.18 grey) at pixel pos. The tone's (kind 0): the template at the frame's offset (Y per pixel,
// the colour of the pixel pair, halved: the camera's UYVY word), x the stock's std at the code, x the amount, in display
// codes, back as a change of light (light over the top code kept); Even and Lab (kinds 1, 2) above. word: wf_grain.h
// wf_gword; frame: the block's frame; gx0, gx1: Lab's numbers (UBO bytes 128..159)
vec3 wf_grain_add(vec3 L, ivec2 pos, uint word, uint frame, uvec4 gx0, uvec4 gx1)
{
    const uint kind = word >> 10 & 3u;
    if (kind == 1u)
        return wf_grain_even(L, pos, word, frame, gx0.x);
    if (kind == 2u)
        return wf_grain_lab(L, pos, word, frame, gx0, gx1);
    const float amt = (word & 3u) == 1u ? 0.6 : (word & 3u) == 2u ? 1.0 : 1.5;
    const uint stock = word >> 2 & 3u;
    const uint h = wf_hmix(frame * 0x9E3779B1u + 0x632BE5ABu);
    const ivec2 o = ivec2(h & (WF_GTILE - 1u), (h >> 12) & (WF_GTILE - 1u));
    const vec3 n0 = wf_gtexel(pos + o), n1 = wf_gtexel(ivec2(pos.x ^ 1, pos.y) + o);
    const vec3 v = vec3(wf_to_code(L.r), wf_to_code(L.g), wf_to_code(L.b));
    vec3 dv;
    if ((word & 16u) != 0u)
        dv = vec3(n0.r * wf_gstd(3u, 0u, wf_to_code(dot(L, vec3(0.30, 0.59, 0.11)))) * amt);
    else
    {
        const vec3 sd = vec3(wf_gstd_c(stock, 0u, v.r), wf_gstd_c(stock, 1u, v.g), wf_gstd_c(stock, 2u, v.b)) * amt;
        const vec3 d0 = n0 * sd, dp = 0.5 * (d0 + n1 * sd);
        const vec3 wy = vec3(77.0, 150.0, 29.0) / 256.0;
        dv = vec3(dot(d0, wy)) + (dp - vec3(dot(dp, wy))) * 0.5;
    }
    return L + wf_grain_delta(L, min(v, vec3(254.75)), dv);
}
#endif
