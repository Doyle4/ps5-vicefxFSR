// wf_film.glsl - WindyFilm's film colour in one lookup (the lighting handoff's windyfilm pack, 2026-12-16: its
// wf_film.glsl, the same maths as the PC module's film.rs film_cube / film_colour + code_delta).
//
// ps5vk makes 2D images only, so the 33^3 table is not a 3D texture here: it is a storage buffer and the lookup is
// 8 fetches and a trilinear blend by hand - the same nodes, weights and clamp as a 3D texture's linear filter at
// (u * 32 + 0.5) / 33 (bake_film.py trilin), in fp32 (a sampler's own weights would be 8-bit).
// Before including: #define WF_TABLE <an array of uvec2 in a storage buffer>, each node packHalf2x16(r, g),
// packHalf2x16(b, a); node (x = R, y = G, z = B) at base + x + 33 (y + 33 z) - a .f33 file's nodes as they are.
//
// c: the game's linear picture after the upscaler; k: display light per unit of c (c * k = 0.18 is middle grey, 1.0
// the display's white); ei: the LUT EI in stops / 3 (0 = as graded); s: 0 off .. 1 full; con: how much of the film's
// own contrast goes in (1 = as graded; 0 = the film's colour on the game's own light, exposed by ei: its luminance
// Y_in^(1 - con) Y_film^con, the film's hue and saturation kept). The owner 12-16: "HDR sẵn đã contrast quá rồi, mình
// phải chỉnh sao cho game nó HDR hơn" - the game's HDR is contrasty already. hc: the HDR contrast of the whole result
// (1 = the game's; below 1 - lutfix 12-20 - a gain (Y / 0.18)^(hc - 1) with Y held in 0.02 .. 0.18: grey and over stay,
// the shadows rise at most (1/9)^(hc - 1); it was Y^hc about the display's white, which lifted the night x2.2 - the
// HDR highlights keep their light - the owner 12-16 "HDR contrast quá rồi ... giảm bớt contrast xuống ở HDR
// ấy"), after the strength mix and never weakened by it. cap: the table's top light (WF_CAP, or WF_CAP_N for a
// Neutral-input table, FILM3 3). Every index is clamped to
// the table (a NaN or an infinity in c reads a node of the table, never past it); the caller drops a NaN result.
const float WF_EPS = 0.001953125, WF_CAP = 1.8996491, WF_R = 12.000352; // WF_R = log2((8 + EPS) / EPS)
const float WF_CAP_N = 1.6872175; // FILM3 3: a Neutral-input table's top light (wf_film.h WF_CAP_N_F; private)
vec3 wf_node(uint i)
{
    const uvec2 q = WF_TABLE[i];
    return vec3(unpackHalf2x16(q.x), unpackHalf2x16(q.y).x);
}
// lutfix (the PC's f0cfd878, Fable 12-20): can = a Film LUT can (ids over WF_ID_FILMS). Its highlights: the exposed
// light's brightest channel through a tanh shoulder from 0.25 towards 0.8, the three channels scaled alike, the table's
// colour scaled back up after (the cubes' print shoulder made every lamp paper white: a green lamp 0.9 -> 0.16
// saturation, now ~0.7); grey (0.18) is under the knee. Its black: the table's no-light node (node 0) taken off channel
// by channel and the rest stretched back to the top. tanh's argument is held under 9 (HLSL's gave NaN for a big one).
vec3 wf_film(uint base, vec3 c, float k, float ei, float s, float con, float hc, float cap, bool can)
{
    if (!(k > 1e-8) || isinf(k))
        return c; // no exposure yet: the picture as it is
    const vec3 L = max(c, vec3(0.0)) * k, Le = L * exp2(ei / 3.0);
    const float m = max(Le.r, max(Le.g, Le.b));
    const float sh = can && m > 0.25 ? (0.25 + 0.55 * tanh(min((m - 0.25) / 0.55, 9.0))) / m : 1.0;
    const vec3 u = (log2(min(Le * sh, vec3(8.0)) + WF_EPS) + 9.0) / WF_R;
    const vec3 g = clamp(u, 0.0, 1.0) * 32.0;
    const uvec3 i0 = min(uvec3(g), uvec3(31u));
    const vec3 f = g - vec3(i0);
    const uint b = base + i0.x + 33u * (i0.y + 33u * i0.z);
    const vec3 x00 = mix(wf_node(b), wf_node(b + 1u), f.x);
    const vec3 x10 = mix(wf_node(b + 33u), wf_node(b + 34u), f.x);
    const vec3 x01 = mix(wf_node(b + 1089u), wf_node(b + 1090u), f.x);
    const vec3 x11 = mix(wf_node(b + 1122u), wf_node(b + 1123u), f.x);
    const vec3 t = mix(mix(x00, x10, f.y), mix(x01, x11, f.y), f.z);
    // light over the table's top is kept, in the film's colour (PROMPT-4 12-16, the PC's pink patches: added channel by
    // channel, a yellow lamp's red crossed the top first and went pink): the film's colour, brighter by the brightest
    // channel's excess. Under the top (every channel of L at most CAP) this is the film's output as before.
    const vec3 fo = max(exp2(t * WF_R - 9.0) - WF_EPS, vec3(0.0));
    vec3 o;
    if (can)
    {
        const vec3 blk = min(max(exp2(wf_node(base) * WF_R - 9.0) - WF_EPS, vec3(0.0)), vec3(0.5));
        o = max(fo - blk, vec3(0.0)) * (cap / (cap - blk)) / sh;
    }
    else
    {
        const float over = max(max(L.r, max(L.g, L.b)) - cap, 0.0);
        o = fo * (1.0 + over / max(max(fo.r, max(fo.g, fo.b)), 1e-3));
    }
    if (con != 1.0) // lutfix: black no longer skips the mix (it let a can's black floor through)
    {
        const float Yi = max(dot(Le, vec3(0.2126, 0.7152, 0.0722)), 1e-6), Yo = dot(o, vec3(0.2126, 0.7152, 0.0722));
        if (Yo > 1e-6)
            o *= exp2((1.0 - con) * log2(Yi / Yo));
    }
    vec3 r = mix(L, o, s);
    if (hc != 1.0) // lutfix: a gain (Y / 0.18)^(hc - 1), Y held in 0.02 .. 0.18 (was Y^hc about 1: the grey night)
        r *= exp2((hc - 1.0) * log2(clamp(dot(r, vec3(0.2126, 0.7152, 0.0722)), 0.02, 0.18) / 0.18));
    return r / k;
}

// hdrsdr (Fable's design FABLE-HDRSDR-DESIGN-1217.md, D2-lite): the HDR-only trim of the film's result, so that the
// game's HDR shows what its SDR shows (the owner 12-17: "HDR đẹp như SDR, lấy SDR làm chuẩn"). On the film's display
// light h = o * k (1.0 = the film's white): a gain g, a gamma gam around middle grey (0.18), a saturation s that keeps the
// luminance. m: the four floats of UBO bytes 224..239 (wf_film.h wf_hm_vec of the word wf_hm_word): x = log2 g - (gam - 1)
// log2 0.18, y = gam - 1, z = s - 1, w = 1; all 0 (every SDR block, and HDR with the trim off) = o untouched. The
// luminance is clamped to 1e-6 .. 1e30 for its log; a NaN or an infinity out, or an infinite k (its 0 / k would pass as
// 0), keeps o; k 0 gives 0 / 0 and keeps o too.
// A macro, not a function: inline it costs f4_rcas.comp ~1.2 KB of SPIR-V, a call ~1.6 KB (the compile arena,
// THIET-KE-DOF-B-1217.md 10). wf_film_test.comp runs this same text; wf_film.h wf_hdrmatch_cpu mirrors it.
#define WF_WY vec3(0.2126, 0.7152, 0.0722)
#define WF_HDRMATCH(o, k, m)                                                                                           \
    if ((m).w != 0.0)                                                                                                  \
    {                                                                                                                  \
        vec3 wf_h = max(o, vec3(0.0)) * (k);                                                                           \
        wf_h *= exp2((m).x + (m).y * log2(clamp(dot(wf_h, WF_WY), 1e-6, 1e30)));                                       \
        wf_h = max(wf_h + (m).z * (wf_h - dot(wf_h, WF_WY)), vec3(0.0)) / (k);                                         \
        if (all(lessThan(abs(vec4(wf_h, k)), vec4(3.0e38))))                                                           \
            o = wf_h;                                                                                                  \
    }
