// wf_hal.glsl - WindyFilm steps 5b / 5c: the halation / bloom / streak buffer's texels (R11G11B10 floats in a uint) and its bilinear
// read, for f4_hal.comp and f4_rcas.comp (the composite). WF_HBUF names the buffer's uint array. wf_hal.h mirrors it.
// 5e: Lab's bloom and glow composite on display codes (wf_code.glsl), and the composite's Lab read (wf_lab).
// Halation Wrap (THIET-KE-LENSFX-1217.md 7): its mask's curve (f4_hal.comp mode 13) and its composite (wf_wrap).
#include "wf_code.glsl"
const vec3 WF_W601 = vec3(0.299, 0.587, 0.114); // film-lab's luma
// film-lab's bloom on a pixel's display codes v: its glow (x the amount already) x (1 - ease x luma^0.25), at most white
// (film.rs lab_bloom)
vec3 wf_lab_bloom(vec3 v, vec3 glow, float ease)
{
    const float kl = 1.0 - ease * pow(clamp(dot(v, WF_W601) / 255.0, 0.0, 1.0), 0.25);
    return min(v + 255.0 * kl * glow, vec3(255.0));
}
// film-lab's glow composite on one channel's code: the halo as it is while it fills at most half the headroom, past
// that 255 - hd / 2 x exp(1 - 2a / hd) (the same value and slope there, towards white; film.rs lab_glow)
float wf_lab_glow(float v, float a)
{
    const float hd = 255.0 - v;
    if (2.0 * a <= hd)
        return v + a;
    if (hd <= 0.0)
        return 255.0;
    return 255.0 - 0.5 * hd * exp(1.0 - 2.0 * a / hd);
}
uint wf_hpack(vec3 c)
{
    c = clamp(c, vec3(0.0), vec3(65000.0));
    const uint rg = packHalf2x16(c.rg), b = packHalf2x16(vec2(c.b, 0.0));
    const uint r11 = min(((rg & 0xffffu) + 8u) >> 4, 0x7bfu);
    const uint g11 = min(((rg >> 16) + 8u) >> 4, 0x7bfu);
    const uint b10 = min(((b & 0xffffu) + 16u) >> 5, 0x3dfu);
    return r11 | g11 << 11 | b10 << 22;
}
vec3 wf_hunpack(uint u)
{
    const uint r = (u & 0x7ffu) << 4, g = ((u >> 11) & 0x7ffu) << 4, b = (u >> 22) << 5;
    return vec3(unpackHalf2x16(r | g << 16), unpackHalf2x16(b).x);
}
// NaN and negatives to 0, +Inf to 65000 (film_dof.full.hlsl guard)
vec3 wf_hguard(vec3 c)
{
    return vec3(c.r > 0.0 ? min(c.r, 65000.0) : 0.0, c.g > 0.0 ? min(c.g, 65000.0) : 0.0,
                c.b > 0.0 ? min(c.b, 65000.0) : 0.0);
}
// Wrap's highlight mask of a display code (film.rs wrap_a)
float wf_wrap_a(float l)
{
    return clamp(-0.55 + 1.0 / (0.626 * atan(6.5267 - 9.2033 * (0.58 + 0.37 * (l - 240.0) / 15.0)) + 1.147), 0.0, 1.0);
}
vec3 wf_codes(vec3 L) { return vec3(wf_to_code(L.r), wf_to_code(L.g), wf_to_code(L.b)); }
// Wrap's mask of a pixel's light L (W2, notes-2/COST-WRAP-EV-1219.md): wf_wrap_a of the mean code is 0 at or under
// code 237.1 and the mean is at most the brightest channel's code, so under light 0.89 (code 236.2) it is 0 without
// the maths; the same value as wf_wrap_a(mean code) everywhere (a NaN takes the long way, as before)
float wf_wrap_own(vec3 L)
{
    return max(L.r, max(L.g, L.b)) < 0.89 ? 0.0 : wf_wrap_a(dot(wf_codes(L), vec3(1.0 / 3.0)));
}
#ifdef WF_HBUF
// a level at `off`, w x h, read bilinear at texel position q (texel centres at integers), clamped at its edges
vec3 wf_hat(uint off, uvec2 sz, vec2 q)
{
    const vec2 f = floor(q), a = q - f;
    const ivec2 p0 = ivec2(f), mx = ivec2(sz) - 1;
    const ivec2 x = clamp(ivec2(p0.x, p0.x + 1), ivec2(0), ivec2(mx.x)), y = clamp(ivec2(p0.y, p0.y + 1), ivec2(0), ivec2(mx.y));
    const vec3 c00 = wf_hunpack(WF_HBUF[off + uint(y.x) * sz.x + uint(x.x)]);
    const vec3 c10 = wf_hunpack(WF_HBUF[off + uint(y.x) * sz.x + uint(x.y)]);
    const vec3 c01 = wf_hunpack(WF_HBUF[off + uint(y.y) * sz.x + uint(x.x)]);
    const vec3 c11 = wf_hunpack(WF_HBUF[off + uint(y.y) * sz.x + uint(x.y)]);
    return mix(mix(c00, c10, a.x), mix(c01, c11, a.x), a.y);
}
// the composite's halo for output pixel p of a w x h output: level 0 (a quarter of the output) bilinear, its luma
// capped at 2 (film.rs: K_HALCAP 2.0)
vec3 wf_halo(ivec2 p, uvec2 out_sz)
{
    const uvec2 q0 = (out_sz + 3u) / 4u;
    vec3 h = wf_hat(0u, q0, (vec2(p) + 0.5) * vec2(q0) / vec2(out_sz) - 0.5);
    const float l = dot(h, vec3(0.30, 0.59, 0.11));
    if (l > 2.0)
        h *= 2.0 / l;
    return h;
}
// step 5c: the streak's level 0, in temp A - its offset past the five levels (wf_hal.h wf_hlayout_at)
uint wf_hta(uvec2 out_sz)
{
    uvec2 s = (out_sz + 3u) / 4u;
    uint o = 0u;
    for (int l = 0; l < 5; l++)
    {
        s = max(s, uvec2(1u));
        o += s.x * s.y;
        s = (s + 1u) / 2u;
    }
    return o;
}
// the composite's streak for output pixel p: level 0 bilinear (no cap, as on the PC)
vec3 wf_streak(ivec2 p, uvec2 out_sz)
{
    const uvec2 q0 = max((out_sz + 3u) / 4u, uvec2(1u));
    return wf_hat(wf_hta(out_sz), q0, (vec2(p) + 0.5) * vec2(q0) / vec2(out_sz) - 0.5);
}
// FILM3: the mist on the film's light L (x k) at output pixel p: the sum at 1/8 in temp B (wf_hal.h wf_mlayout: past
// temp A's level-0-sized block), x K (the grain word's bits 24..30 x 0.01); Black (bit 31) weighs K by the pixel's own
// light. A flat picture stays as it is (film.rs composite; wf_hal.h wf_hmist_cpu mirrors it)
// softlens: level 1 of temp B read at output pixel p, bilinear - the mist's sum, or lens softness's Gaussian
vec3 wf_mist_g(ivec2 p, uvec2 out_sz)
{
    const uvec2 q0 = max((out_sz + 3u) / 4u, uvec2(1u)), s1 = max((q0 + 1u) / 2u, uvec2(1u));
    return wf_hat(wf_hta(out_sz) + q0.x * q0.y, s1, (vec2(p) + 0.5) * vec2(s1) / vec2(out_sz) - 0.5);
}
vec3 wf_mist(vec3 L, ivec2 p, uvec2 out_sz, uint word)
{
    float K = float(word >> 24 & 127u) * 0.01;
    const vec3 G = K * wf_mist_g(p, out_sz);
    if ((word & 0x80000000u) != 0u)
    {
        const float ln = dot(L, vec3(0.30, 0.59, 0.11)) / 1.8996;
        K *= ln * ln / (ln * ln + 0.0144);
    }
    return L * (1.0 - K) + G;
}
// 5e: Lab on display light Ld (after the film colour) at output pixel p: the bloom from level 1 (the grain word's bit
// 12; its ease x 1000 in bits 16..23), then the halo from level 0 through the glow composite (bit 13), on codes, back
// as one change of light (light over the top code kept); wf_hal.h wf_hlab_cpu mirrors it
vec3 wf_lab(vec3 Ld, ivec2 p, uvec2 out_sz, uint word)
{
    const uvec2 q0 = max((out_sz + 3u) / 4u, uvec2(1u)), s1 = max((q0 + 1u) / 2u, uvec2(1u));
    const vec3 v = min(vec3(wf_to_code(Ld.r), wf_to_code(Ld.g), wf_to_code(Ld.b)), vec3(254.75));
    vec3 v1 = v;
    if ((word & 0x1000u) != 0u)
        v1 = wf_lab_bloom(v, wf_hat(q0.x * q0.y, s1, (vec2(p) + 0.5) * vec2(s1) / vec2(out_sz) - 0.5),
                          float(word >> 16 & 255u) * 0.001);
    vec3 v2 = v1;
    if ((word & 0x2000u) != 0u)
    {
        const vec3 a = 255.0 * wf_hat(0u, q0, (vec2(p) + 0.5) * vec2(q0) / vec2(out_sz) - 0.5);
        v2 = vec3(wf_lab_glow(v1.r, a.r), wf_lab_glow(v1.g, a.g), wf_lab_glow(v1.b, a.b));
    }
    return Ld + wf_gdelta(v, v2 - v);
}
// Wrap on display light Ld (after the film colour; L0 the picture's own light before the halation) at output pixel
// p: the blurred mask past the pixel's own, in codes, kept off bright pixels (film.rs composite, HALMODE 3). The
// mask is in level 0's R, or level 1's (the grain word's bit 15); its strength x 32 in bits 16..23; wf_hal.h
// wf_hwrap_cpu mirrors it
vec3 wf_wrap(vec3 Ld, vec3 L0, ivec2 p, uvec2 out_sz, uint word)
{
    const uvec2 q0 = max((out_sz + 3u) / 4u, uvec2(1u)), s1 = max((q0 + 1u) / 2u, uvec2(1u));
    const bool one = (word & 0x8000u) != 0u;
    const uvec2 sz = one ? s1 : q0;
    const float m = wf_hat(one ? q0.x * q0.y : 0u, sz, (vec2(p) + 0.5) * vec2(sz) / vec2(out_sz) - 0.5).r;
    if (!(m > 0.0)) // W1 (COST-WRAP-EV-1219.md): no highlight within the blur's reach - the lift is 0, Ld as it is
        return Ld;
    const float own = wf_wrap_own(L0);
    if (!(m > own)) // W1: on the highlight itself - the lift is 0 too
        return Ld;
    const vec3 v = wf_codes(Ld);
    const vec3 g = 1.0 - clamp(0.491 - 0.507 * atan(-5.5 * (v / 255.0 - 0.3)), 0.0, 1.0);
    const vec3 cr = max(m - own, 0.0) * vec3(0.40, 0.50, 0.45) * g * (255.0 / 32.0) * float(word >> 16 & 255u);
    return Ld + max(wf_gdelta(min(v, vec3(254.75)), cr), vec3(0.0));
}
#endif
