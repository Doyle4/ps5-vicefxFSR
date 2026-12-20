// wl_glass.glsl - the measured lens in the PS5's shaders: wl_glass.h's table, read by hand (no sampler, no image).
// Before the include: #define WL_BUF <name of a "readonly buffer ... { uvec2 x[]; }"> that holds the whole table, or, with
// WL_CURVES_ONLY, rows 128-130 alone (384 uvec2: what the last pass needs when nothing is blurred).
// The formulas are the PC's (pc-source/film-shaders.hlsl: glass_curve, glass_field, glass_map, composite).
// Checked: compiles (glslangValidator, vulkan 1.1). Not run on a console.
// PS5 (lensa-1217): #define WL_BASE <an int> before the include to read a table that starts further into the buffer (the
// last pass's two halves, swapped as the film's tables); default 0.
#ifdef WL_CURVES_ONLY
#define WL_ROW0 128
#else
#define WL_ROW0 0
#endif
#ifndef WL_BASE
#define WL_BASE 0
#endif
vec4 wl_texel(int x, int y)
{
    const uvec2 v = WL_BUF[WL_BASE + (y - WL_ROW0) * 128 + x];
    return vec4(unpackHalf2x16(v.x), unpackHalf2x16(v.y));
}
// a curve at h: 0 the picture's middle, 1 its corners. 128: r edge blur (radius, picture widths), g lateral colour;
// 129: the light with its tint
vec4 wl_curve(float h, int row)
{
    const float p = clamp(h, 0.0, 1.0) * 127.0;
    const int i = min(int(p), 126);
    return mix(wl_texel(i, row), wl_texel(i + 1, row), p - float(i));
}
bool wl_on() { return wl_texel(0, 130).w > 0.0; } // a zeroed table is no lens
// how much an anamorphic over the lens stretched the picture sideways (1 none)
float wl_squeeze() { return max(wl_texel(3, 130).x, 1.0); }
// a place (uv 0..1) from the middle as the lens had it, squeezed: 1 at the corners
vec2 wl_field(vec2 uv, float aspect)
{
    const vec2 a = vec2(aspect / wl_squeeze(), 1.0);
    return (uv * 2.0 - 1.0) * a / length(a);
}
// where the picture comes from at uv: the distortion, the corners kept
vec2 wl_warp(vec2 uv, float aspect)
{
    const vec2 f = wl_field(uv, aspect);
    const float r2 = dot(f, f);
    const vec4 g = wl_texel(0, 130);
    return 0.5 + (uv - 0.5) * (1.0 + g.x * r2 + g.y * r2 * r2) * g.z;
}
vec3 wl_light(vec2 uv, float aspect) { return wl_curve(length(wl_field(uv, aspect)), 129).rgb; }
// the lateral colour at uv: how many reads (1: none), and a read's place and weight. The PC goes up to 33; 9 keep a pixel
// and a half between reads up to about 9 px of colour, more than that steps a little
int wl_ca_reads(vec2 uv, vec2 uvd, vec2 size, int most, out float amt)
{
    amt = wl_curve(length(wl_field(uv, size.x / size.y)), 128).g;
    const int n = int(ceil(amt * length((uvd - 0.5) * size) * 1.4)) + 1;
    return n < 2 ? 1 : clamp(n, 5, most);
}
vec2 wl_ca_at(vec2 uvd, float amt, int i, int n, out vec3 w)
{
    const float t = float(i) / float(n - 1) * 2.0 - 1.0;
    w = vec3(clamp(t * 0.5 + 0.5, 0.0, 1.0), 1.0 - abs(t), clamp(-t * 0.5 + 0.5, 0.0, 1.0)) + 0.001;
    return 0.5 + (uvd - 0.5) * (1.0 + amt * t); // sum of colour x w over sum of w, per channel
}
#ifndef WL_CURVES_ONLY
// the measured bokeh's light at q (its circle's radius 1, y down) for a light at field place d: the map turned along the
// radius, round in the middle of the picture, as measured at the corners. In front of the focus pass -q. Nothing outside the
// map: nine lenses have 2 to 4 % of light at its edge, and a lamp drew streaks from it.
float wl_map(vec2 q, vec2 d, vec4 box, vec4 sides)
{
    const float l = length(d);
    const vec2 r = l > 1e-4 ? d / l : vec2(1.0, 0.0);
    const vec2 p = vec2(dot(q, r), q.y * r.x - q.x * r.y) / mix(vec2(1.0), sides.xy, clamp(l, 0.0, 1.0) * sides.w);
    const vec2 at = box.xy + p * box.zw;
    if (any(notEqual(at, clamp(at, vec2(0.0), vec2(128.0))))) return 0.0;
    const vec2 c = clamp(at, vec2(0.5), vec2(127.5)) - 0.5;
    const ivec2 i = min(ivec2(c), ivec2(126));
    const vec2 f = c - vec2(i);
    return mix(mix(wl_texel(i.x, i.y).r, wl_texel(i.x + 1, i.y).r, f.x),
               mix(wl_texel(i.x, i.y + 1).r, wl_texel(i.x + 1, i.y + 1).r, f.x), f.y);
}
// a sample's circle over this pixel (o: this pixel from the sample, s its radius in pixels, sc the same with its sign). Under an
// anamorphic the bokeh is s high and s / wl_squeeze() wide: take the spiral's places at (cos / wl_squeeze(), sin) x r, so that
// all of them lie in that oval and a lamp keeps its light
void wl_cover(vec2 o, float s, float sc, vec2 d, vec4 box, vec4 sides, out float cov, out float prof)
{
    o.x *= wl_squeeze();
    const float m = wl_map((sc < 0.0 ? -o : o) / max(s, 1e-3), d, box, sides), big = clamp(s - 1.0, 0.0, 1.0);
    cov = mix(clamp(s - length(o) + 0.5, 0.0, 1.0), clamp(m, 0.0, 1.0), big);
    prof = mix(1.0, max(m, 1.0) * sides.z, big);
}
#endif
