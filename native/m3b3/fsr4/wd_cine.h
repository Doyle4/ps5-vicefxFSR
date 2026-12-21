/* wd_cine.h - #21 Depth of field "Cinematics only": the cinematic test (ps5-fsr4-lite THIET-KE-PCTAB-1217.md 3.3, D1).
 * The PC blurs, with the row at Cinematics only, while "a camera of the title's (a cutscene, a cinematic view) has the
 * picture"; its test is the game side's and was not in the copies. The PS5 has one measured signal: the camera frame's
 * near plane, 0.05 while playing, 0.15 in the idle cinematic camera (THIET-KE-DOF-B-1217.md 763-769), read at every
 * insert already (wl_subject.h wls_planes).
 *
 * THE RULE HERE IS v1, KEPT BY THE CONSOLE PROBE D0 (12-18, notes-2/pcpar-cine-logs-1218/D0-RESULT-1218.md): the
 * whole published camera frame (0x730 bytes) dumped once a second over 434 samples. Near read 0.15 only in the idle
 * camera; walking, leaning, the lean zoom, sprinting, the phone, its camera and selfie, the map and the trainer menu all
 * read 0.05. The field of view (24.6 .. 53.7 degrees playing) does not tell the idle camera apart, and the frame has no
 * camera-kind word: near is the one signal. Not probed: cutscenes, driving, first person, aiming - a camera there with
 * near 0.05 stays sharp at Cinematics only. This file alone holds the rule, so a later answer changes it and its test only.
 * D2 wires it (fsr4_f4.inc): the render thread steps the state once an insert (wd_cine_insert) with the camera's planes
 * as read for that block, and the worker builds each block's plan with wd_now(row, on) (wd_dof.h).
 *
 * v1: a read says "cinematic" when the planes were read (planes_ok) and near >= WD_CINE_NEAR (0.10 m, between the two
 * measured values). The state flips after WD_CINE_RUN equal reads in a row that differ from it (three inserts: one odd
 * frame does not flicker the blur). Planes not readable - or /data/viceFx/ps5-fg-dof-z set, the fixed planes of
 * fsr4_f4.inc - read as "not cinematic": Cinematics only then stays sharp, the safe side. The field of view is an input
 * so that the rule can be widened without a new signature; v1 ignores it.
 * Pure: no console code. tests/wd_cine_test.cpp (run_wd_cine_test.sh). */
#pragma once

#define WD_CINE_NEAR 0.10f /* metres: play 0.05, the idle cinematic camera 0.15 [measured, THIET-KE-DOF-B-1217.md] */
#define WD_CINE_RUN 3      /* equal reads in a row to flip */

/* the state: the render thread's own (one insert at a time) */
struct wd_cine
{
    int on;  /* 1: cinematic now */
    int run; /* reads in a row that differ from on */
};
/* the planes can be used for the test: read this insert, and not the fixed ones of /data/viceFx/ps5-fg-dof-z */
static inline bool wd_cine_planes_usable(bool read_ok, bool fixed_planes)
{
    return read_ok && !fixed_planes;
}
/* one read, v1: the near plane alone (a NaN is not cinematic). fov_deg: the view's field of view, 0 unknown - unused */
static inline bool wd_cine_read(bool planes_ok, float near_m, float fov_deg)
{
    (void)fov_deg;
    return planes_ok && near_m >= WD_CINE_NEAR;
}
/* one insert: the read, then the state; returns the state (true: cinematic) */
static inline bool wd_cine_step(wd_cine &s, bool planes_ok, float near_m, float fov_deg /* 0: unknown */)
{
    const int r = wd_cine_read(planes_ok, near_m, fov_deg) ? 1 : 0;
    if (r == (s.on ? 1 : 0))
        s.run = 0;
    else if (++s.run >= WD_CINE_RUN)
        s.on = r, s.run = 0;
    return s.on != 0;
}
/* D2's glue, one insert on the render thread (fsr4_f4.inc f4_apply_after). test: a row asks for the test - the Depth
 * of field row at CINEMATICS ONLY (as the blocks take it: not when the depth of field was not made this session) or
 * The lens's own view at CINEMATICS ONLY (lensview #17, THIET-KE-LENSVIEW-1218.md 5.2); read_ok: the camera's planes
 * were read for this insert, near_m their near; fixed: /data/viceFx/ps5-fg-dof-z is set. Asked, it steps the test; not asked,
 * it starts it over, off (asked again, it waits for its reads again). The field of view is not read (v1: 0, unknown).
 * Returns the state */
static inline bool wd_cine_insert(wd_cine &s, bool test, bool read_ok, bool fixed, float near_m)
{
    if (!test)
    {
        s.on = 0, s.run = 0;
        return false;
    }
    return wd_cine_step(s, wd_cine_planes_usable(read_ok, fixed), near_m, 0.0f);
}
