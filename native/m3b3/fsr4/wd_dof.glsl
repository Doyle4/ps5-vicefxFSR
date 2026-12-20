// wd_dof.glsl - Step B, the depth of field (THIET-KE-DOF-B-1217.md 6): the constants block and the pieces f4_dofa,
// f4_dofp, f4_dofg and f4_dofz share. wd_dof.h mirrors the block (wd_k, 128 bytes) and the pieces the host tests hold.
// The PC's passes (pc-source/film-shaders.hlsl dof_*) at a QUARTER of the output (or a HALF: dofhalf, kh.w = G, the DOF
// texels a quarter pixel; every circle stays in quarter pixels - FABLE-DOFHALF-DESIGN.md 1), the scratch in the halation's buffer
// (wf_h, R11G11B10 words, wf_hal.glsl): A (the quarter picture, later the gathered), B (the spread), M (the circle as a
// half float in bits 0-15, the cover x 255 in bits 16-23, dofedge's SPLIT bit 24 and EDGE bit 25 - FABLE-DOFEDGE-DESIGN.md
// 3), T (each 8 x 8 tile's largest circle). Sizes from the block,
// never gl_NumWorkGroups; 8 x 8 groups; no shared memory; no local array indexed at run time.
// Before the include: binding 0 is this block, the buffer of wf_h is WF_HBUF.
layout(set = 0, binding = 0, std140) uniform DofK
{
    uvec4 ka; // W, H, W4, H4
    uvec4 kb; // RW, RH, TW, TH
    uvec4 kc; // mode, flags, the gather's loop cap, offA
    uvec4 kd; // offB, offM, offT, the lens curves' base
    vec4 ke;  // ZA, ZB, COCS, COCMAX
    vec4 kf;  // FOCM, FRATE, SPIRAL, EDGE
    vec4 kg;  // BOOST, BOOST_AT, SUBJ_M, film_k
    vec4 kh;  // aspect, squeeze, preExposure, G (DOF texels a quarter pixel: 1 Quarter, 2 Half)
};
#include "wf_hal.glsl"
#define WD_F_LENS 1u
#define WD_F_TINT 2u
#define WD_F_NOTINV 4u
#define WD_F_RESTART 8u
#define WD_F_MAP 16u // dofmap: the lens's measured bokeh in D4 (f4_dofg.comp binding 7)
// the map's table (wl_lens.h WM_*): a half is WM_HEAD header words, then 128 x 128 words of four bytes
#define WM_HEAD 16u
#define WM_HALF_WORDS 16400u
float luma3(vec3 c) { return dot(c, vec3(0.30, 0.59, 0.11)); }
// a depth texel's dioptres (1 / metres): (d + ZA) / ZB of the planes, flag 4 when the depth is 1 far
float wd_dio_of(float d)
{
    if ((kc.y & WD_F_NOTINV) != 0u)
        d = 1.0 - d;
    return clamp((d + ke.x) / ke.y, 0.0, 100.0);
}
// the circle (quarter pixels, signed: + behind the focus, - in front) in an M word
float wd_mc(uint m) { return unpackHalf2x16(m & 0xffffu).x; }
// dofedge (FABLE-DOFEDGE-DESIGN.md 3): M's bit 24 (D1: this quarter texel's own depths differ by over 0.25) and bit 25
// (D4: bit 24 or a circle step within its 3 x 3 - D5's edge path may run here); wd_dof.h mirrors both
#define WD_M_SPLIT 0x01000000u
#define WD_M_EDGE 0x02000000u
// how blurred a circle reads (0 sharp under 0.125 quarter px .. 1 from 0.375), as D5's `own`
float wd_az(float c) { return clamp(4.0 * abs(c) - 0.5, 0.0, 1.0); }
uint wd_qi(ivec2 q) { return uint(q.y) * ka.z + uint(q.x); }
