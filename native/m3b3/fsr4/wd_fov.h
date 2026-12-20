/* wd_fov.h - G6 (livefov-1218, PC parity 12-18; design FABLE-LIVEFOV-DESIGN.md): the depth of field's blur and the
 * natural vignetting at the camera's live field of view, as on the PC. The PC's film.rs record() takes `fov`, "the
 * vertical field of view in radians" of the upscale it records, and uses tan(fov / 2) unsmoothed for both (natural
 * vignetting :3451, the DOF :3994; 0.577 outside 0.01 .. 3.1). No console code: fsr4_f4.inc uses it on the render
 * thread, tests/wd_fov_test.cpp on the host.
 *
 * The PS5's `fov`: the game's upscaler inputs +0x48, radians (mvview.inc copies the 22 input qwords into g_mv_in on the
 * render thread, in the call that then runs f4_apply_after; +0x48 is g_mv_in[9]'s low half). On foot at Field of view
 * 100 % it is 32.79 deg (tan 0.2942), the PC's PLAY_VIEW; the view code (the fov-* patch and its live word) scales the
 * camera before the game hands it on, so the Field of view row is never applied on top. +0x40 / +0x44 (near / far, m)
 * are checked as the struct's shape. Read only, and no new game address: the inputs are copied already.
 *
 * Not used for the picture: the published camera frame's +0x6d8 (deg) / +0x6f4 (tan), which says 49.55 deg on foot at
 * 100 % (D0, 12-18) - the log shows both until a console run says why they differ (FABLE-LIVEFOV-DESIGN.md 0, K2). */
#pragma once
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#define WFV_RAD_MIN 0.0873f /* 5 deg */
#define WFV_RAD_MAX 2.0944f /* 120 deg */
#define WFV_NEAR_MIN 0.005f /* m (wl_subject.h's planes) */
#define WFV_NEAR_MAX 2.0f
#define WFV_FAR_MAX 1e7f

/* a 32-bit input word as a float */
static inline float wfv_f(uint32_t bits)
{
    float f;
    memcpy(&f, &bits, 4);
    return f;
}

/* tan(fov / 2) of the upscaler's inputs, or 0: not usable - a word not finite, the angle outside 5 .. 120 deg (the PC
 * takes 0.6 .. 177 deg; the game gives 30 .. 43: the narrower range only refuses what it never gave, and keeps a wrong
 * word from a 100 x blur), or planes that are not a camera's (near 0.005 .. 2 m, far > 10 x near and < 1e7) */
static inline float wfv_tan_up(float near_m, float far_m, float fov_rad)
{
    if (!isfinite(near_m) || !isfinite(far_m) || !isfinite(fov_rad))
        return 0.f;
    if (fov_rad < WFV_RAD_MIN || fov_rad > WFV_RAD_MAX)
        return 0.f;
    if (near_m < WFV_NEAR_MIN || near_m > WFV_NEAR_MAX || !(far_m > 10.f * near_m) || far_m >= WFV_FAR_MAX)
        return 0.f;
    return tanf(fov_rad * 0.5f);
}

/* the DOF's circle scale (wd_dof.h wd_k_make k->e[2] = ... / tan_x^2, tan_x = tan_y x the picture's aspect) built at
 * ty_built, at the live tan instead: x (ty_built / ty_live)^2. Either tan not > 0: as built (the hidden file's, or no
 * live value) */
static inline float wfv_cocs(float e2_built, float ty_built, float ty_live)
{
    if (!(ty_built > 0.f) || !(ty_live > 0.f))
        return e2_built;
    const float r = ty_built / ty_live;
    return e2_built * r * r;
}

/* natural vignetting's tan (wx_fx.h wx_ubo out[6]): the live one while the row is on (ubo_tany > 0: OFF writes 0) and no
 * hidden file gave it; else as the worker made it */
static inline float wfv_natvig(float ubo_tany, bool file, float ty_live)
{
    return ubo_tany > 0.f && !file && ty_live > 0.f ? ty_live : ubo_tany;
}
