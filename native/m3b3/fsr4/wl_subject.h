/* wl_subject.h - PRIVATE: the game's own offsets (01.002.001; the other builds by game_build.h). Never in a public cut, a release, a post or an issue.
 *
 * How far the player's character is from the camera, metres along the camera's front axis, for the depth of field's
 * focus THE CHARACTER (the lighting handoff 1217's add-2: the PC reads the same at its camera handoff). Nothing is
 * hooked: the camera frame the game published for its render side and the local player's place are read as they are,
 * every value checked; any check that fails gives 0, and the focus is then the auto focus. One frame of lag is harmless
 * (the focus eases). Host-tested with made-up memory: tests/run_wl_subject_test.sh.
 *
 * Read in the eboot (VAs from 0; the module adds GAME_BASE):
 *  - the camera function copies its frame (0x730 bytes) into one of 4 slots at WLS_VA_FRAMES; the render side reads the
 *    slot whose number is the int32 at WLS_VA_SLOT (the update thread writes the one at WLS_VA_SLOT - 4);
 *  - in a frame: the camera's matrix at WLS_F_ROWS, rows of 16 bytes: right, up, back (w 0), then its place (w 1),
 *    world metres - the front is minus row 2 (the console probe 12-17); near and far at WLS_F_PLANES (0.05, 10000);
 *  - the local player: the pointer at WLS_VA_PLAYER (PLAYER_PED_ID's); a ped has kind 3 at +0x30; its place is the
 *    three floats at +0x70 plus 32 x the two int16 at +0x7c on x and y (GET_ENTITY_COORDS decodes it so). */
#pragma once
#include <math.h>
#include <stddef.h>
#include <stdio.h>
#include <stdint.h>
#include <string.h>
/* the addresses below are 01.002.001's: GB(x) is x in the running build (flat beside this one where the module is built) */
#if __has_include("../../one/game_build.h")
#include "../../one/game_build.h"
#else
#include "game_build.h"
#endif

#define WLS_VA_FRAMES 0xdcc8350ull /* the published camera frames, WLS_NFRAMES x WLS_FRAME_BYTES */
#define WLS_FRAME_BYTES 0x730u
#define WLS_NFRAMES 4
#define WLS_VA_SLOT 0xe6b6fecull   /* int32: the slot the render side reads */
#define WLS_VA_PLAYER 0xdcdbcb0ull /* the local player's ped */
#define WLS_F_ROWS 0x1c0u          /* in a frame: right, up, back, place - 4 x 16 bytes */
#define WLS_F_PLANES 0x6d0u        /* in a frame: near, far */
#define WLS_P_KIND 0x30u
#define WLS_P_PLACE 0x70u /* f32 x, y, z, then int16 x, y (32 m each) */
#define WLS_P_BYTES 0x80u /* what is read of a ped */
#define WLS_PED 3u
#define WLS_FRONT_ROW 2       /* right, up, BACK: the console probe 12-17 (the camera turned: the ped stayed 0.58 m
                                  * along minus row 2, 0.29 m left on row 0; row 1 the world's up). Not the PC's order */
#define WLS_FRONT_SIGN -1.0f /* the front is minus that row */
#define WLS_SECTOR 32.0f
#define WLS_FAR_MIN 0.3f   /* add-2's guards */
#define WLS_FAR_MAX 200.0f
#define WLS_UNIT_MIN 0.9f
#define WLS_UNIT_MAX 1.1f

/* why there is no distance (0: there is one); the log's words in WLS_WHY */
enum wls_why
{
    WLS_OK = 0,
    WLS_NO_SLOT,    /* the slot number is out of 0..3 or unreadable */
    WLS_NO_FRAME,   /* the frame is unreadable */
    WLS_NO_PLAYER,  /* no local player (a load, the map) */
    WLS_NOT_PED,    /* the player's entity is not a ped */
    WLS_NOT_FINITE, /* a value is not a number */
    WLS_NOT_UNIT,   /* the front is not a unit vector */
    WLS_BEHIND,     /* closer than 0.3 m or behind the camera */
    WLS_TOO_FAR,    /* 200 m or more */
    WLS_NWHY
};
static const char *const WLS_WHY[WLS_NWHY] = {"ok",           "no camera slot",    "no camera frame",
                                              "no player",    "not a ped",         "not a number",
                                              "front not a unit vector", "behind the camera", "too far"};

/* what was read, for the log and the probe */
struct wls_seen
{
    int slot;
    float rows[4][4]; /* right, up, back, place */
    float planes[2];  /* near, far */
    uint64_t ped;
    uint32_t kind;
    float place[3]; /* the ped's, decoded */
};

/* the ped's place from its 16 bytes at +0x70 */
static inline void wls_place(const uint8_t p[16], float out[3])
{
    float f[3];
    int16_t s[2];
    memcpy(f, p, 12);
    memcpy(s, p + 12, 4);
    out[0] = f[0] + WLS_SECTOR * (float)s[0];
    out[1] = f[1] + WLS_SECTOR * (float)s[1];
    out[2] = f[2];
}

static inline bool wls_finite3(const float v[3])
{
    return isfinite(v[0]) && isfinite(v[1]) && isfinite(v[2]);
}

/* metres along the front from the camera at `at` to `place`; 0 and *why when a guard fails */
static inline float wls_far(const float front[3], const float at[3], const float place[3], int *why)
{
    if (!wls_finite3(front) || !wls_finite3(at) || !wls_finite3(place))
        return *why = WLS_NOT_FINITE, 0.0f;
    const float unit = sqrtf(front[0] * front[0] + front[1] * front[1] + front[2] * front[2]);
    if (!(unit >= WLS_UNIT_MIN && unit <= WLS_UNIT_MAX))
        return *why = WLS_NOT_UNIT, 0.0f;
    const float d[3] = {place[0] - at[0], place[1] - at[1], place[2] - at[2]};
    const float far = (front[0] * d[0] + front[1] * d[1] + front[2] * d[2]) / unit;
    if (!isfinite(far) || far < WLS_FAR_MIN)
        return *why = WLS_BEHIND, 0.0f;
    if (far >= WLS_FAR_MAX)
        return *why = WLS_TOO_FAR, 0.0f;
    return *why = WLS_OK, far;
}

/* the depth's planes of the frame the render side reads, the ped not read. The console run 12-17: near 0.05 while
 * playing, 0.15 at the idle camera - so the depth of field takes them from here at each insert. false: a check failed */
#define WLS_NEAR_MIN 0.005f
#define WLS_NEAR_MAX 2.0f
template <class RD> static inline bool wls_planes(uint64_t base, RD rd, float planes[2])
{
    int32_t slot = -1;
    float p[2] = {0.0f, 0.0f};
    if (!rd(base + GB(WLS_VA_SLOT), &slot, 4) || slot < 0 || slot >= WLS_NFRAMES)
        return false;
    if (!rd(base + GB(WLS_VA_FRAMES) + (uint64_t)slot * WLS_FRAME_BYTES + WLS_F_PLANES, p, sizeof p))
        return false;
    if (!(isfinite(p[0]) && isfinite(p[1]) && p[0] >= WLS_NEAR_MIN && p[0] <= WLS_NEAR_MAX && p[1] > 10.0f * p[0] &&
          p[1] < 1e7f))
        return false;
    planes[0] = p[0], planes[1] = p[1];
    return true;
}

/* G6 livefov C4, the log only: the camera's own vertical angle in the frame the render side reads - degrees at
 * WLS_F_FOV, then tan(half angle) horizontal / vertical at +0x18 / +0x1c (D0 12-18: in 434 of 434 samples the tan was
 * tan(deg / 2) to 8e-8 and the ratio 16/9 to 6e-8). It is after the view code. The game's upscaler inputs (what the
 * picture takes, as on the PC) say another angle on foot: 32.79 deg against this frame's 49.55 at Field of view 100 %;
 * the log shows both until a console run says why. out: deg, tan x, tan y; WLS_FOV_OK, or why not */
#define WLS_F_FOV 0x6d8u /* in a frame: f32 the vertical angle (deg); 32 bytes read */
enum
{
    WLS_FOV_OK = 0, WLS_FOV_SLOT, WLS_FOV_READ, WLS_FOV_NAN, WLS_FOV_RANGE, WLS_FOV_TAN, WLS_FOV_ASPECT, WLS_FOV_NWHY
};
template <class RD> static inline int wls_fov(uint64_t base, RD rd, float out[3])
{
    int32_t slot = -1;
    float w[8];
    if (!rd(base + GB(WLS_VA_SLOT), &slot, 4) || slot < 0 || slot >= WLS_NFRAMES)
        return WLS_FOV_SLOT;
    if (!rd(base + GB(WLS_VA_FRAMES) + (uint64_t)slot * WLS_FRAME_BYTES + WLS_F_FOV, w, sizeof w))
        return WLS_FOV_READ;
    const float deg = w[0], tx = w[6], ty = w[7];
    if (!isfinite(deg) || !isfinite(tx) || !isfinite(ty))
        return WLS_FOV_NAN;
    if (!(deg >= 5.0f && deg <= 120.0f))
        return WLS_FOV_RANGE;
    const float t = tanf(deg * (3.14159265f / 360.0f));
    if (!(fabsf(ty - t) <= 0.005f * t))
        return WLS_FOV_TAN;
    if (!(fabsf(tx / ty - 16.0f / 9.0f) <= 0.02f * (16.0f / 9.0f)))
        return WLS_FOV_ASPECT;
    out[0] = deg, out[1] = tx, out[2] = ty;
    return WLS_FOV_OK;
}
static_assert(WLS_F_FOV + 32u <= WLS_FRAME_BYTES, "the angle's 32 bytes are inside a frame");

/* a ped pointer that can be one: in user space, 8-aligned */
static inline bool wls_ptr_sane(uint64_t p)
{
    return p >= 0x10000ull && (p >> 47) == 0 && (p & 7u) == 0;
}

/* the distance, with `rd(addr, dst, n)` the only way to read the game (false: not readable); `base` = GAME_BASE.
 * The module's own globals and frames are in the eboot's data, always mapped; the ped is checked by rd. */
template <class RD> static inline float wls_metres(uint64_t base, RD rd, wls_seen *s, int *why)
{
    memset(s, 0, sizeof *s);
    s->slot = -1;
    int32_t slot = -1;
    if (!rd(base + GB(WLS_VA_SLOT), &slot, 4) || slot < 0 || slot >= WLS_NFRAMES)
        return *why = WLS_NO_SLOT, 0.0f;
    s->slot = slot;
    const uint64_t fr = base + GB(WLS_VA_FRAMES) + (uint64_t)slot * WLS_FRAME_BYTES;
    if (!rd(fr + WLS_F_ROWS, s->rows, sizeof s->rows) || !rd(fr + WLS_F_PLANES, s->planes, sizeof s->planes))
        return *why = WLS_NO_FRAME, 0.0f;
    uint64_t ped = 0;
    uint8_t pb[WLS_P_BYTES];
    if (!rd(base + GB(WLS_VA_PLAYER), &ped, 8) || !wls_ptr_sane(ped) || !rd(ped, pb, sizeof pb))
        return *why = WLS_NO_PLAYER, 0.0f;
    s->ped = ped;
    s->kind = pb[WLS_P_KIND];
    if (s->kind != WLS_PED)
        return *why = WLS_NOT_PED, 0.0f;
    wls_place(pb + WLS_P_PLACE, s->place);
    const float front[3] = {WLS_FRONT_SIGN * s->rows[WLS_FRONT_ROW][0], WLS_FRONT_SIGN * s->rows[WLS_FRONT_ROW][1],
                            WLS_FRONT_SIGN * s->rows[WLS_FRONT_ROW][2]};
    return wls_far(front, s->rows[3], s->place, why);
}

/* ---- Step B (B7): the build test, where the globals live, the probe ---- */
#define WLS_EBOOT "01.002.001 (B6), sha256 af0e5e7b56fb669b4b8e5989e10c2ada3423b73870135e742cbd7aca8c065f4f"
/* the eboot's writable segment with its bss: the slot, the frames and the player's pointer are in it, always mapped */
#define WLS_VA_DATA_LO 0xa3f0000ull
#define WLS_VA_DATA_HI 0xe7c54e8ull
static_assert(WLS_VA_FRAMES >= WLS_VA_DATA_LO && WLS_VA_FRAMES + (uint64_t)WLS_NFRAMES * WLS_FRAME_BYTES <= WLS_VA_DATA_HI &&
                  WLS_VA_SLOT >= WLS_VA_DATA_LO && WLS_VA_SLOT + 4u <= WLS_VA_DATA_HI && WLS_VA_PLAYER >= WLS_VA_DATA_LO &&
                  WLS_VA_PLAYER + 8u <= WLS_VA_DATA_HI,
              "the globals read live are in the eboot's writable segment");
/* the build test: 16 bytes at four places of the eboot's read-only segment (its unwind tables: they move with any change
 * of the code) as this build has them. The code itself is never read: execute-only on the PS5 */
struct wls_mark
{
    uint64_t va;
    uint8_t b[16];
};
static const wls_mark WLS_MARKS[4] = {
    {0x90abc60ull, {0x90, 0xde, 0x51, 0x00, 0x40, 0x0d, 0x5c, 0xfc, 0x84, 0x21, 0x52, 0x00, 0x50, 0x0e, 0x5c, 0xfc}},
    {0x93c2780ull, {0x8c, 0x05, 0x8e, 0x04, 0x8f, 0x03, 0x02, 0x9f, 0x0c, 0x07, 0x08, 0x41, 0x0c, 0x06, 0x10, 0x00}},
    {0x9806bc0ull, {0x86, 0x02, 0x43, 0x0d, 0x06, 0x4b, 0x83, 0x06, 0x8c, 0x05, 0x8e, 0x04, 0x8f, 0x03, 0x03, 0x8f}},
    {0x9c4b6f0ull, {0x93, 0xb7, 0xa2, 0x93, 0x7f, 0x21, 0x8c, 0x06, 0xe0, 0xde, 0x15, 0xe0, 0x64, 0x3d, 0xca, 0xf8}}};
#define WLS_NMARKS 4
template <class RD> static inline int wls_marks_ok(uint64_t base, RD rd)
{
    int ok = 0;
#if GB_HAVE_0103
    if (g_gb == GB_0103)
    {
        for (const gb_mark &m : GB_0103_MARKS)
        {
            uint8_t t[16];
            if (rd(base + m.va, t, sizeof t) && memcmp(t, m.b, sizeof t) == 0)
                ok++;
        }
        return ok;
    }
#endif
    for (const wls_mark &m : WLS_MARKS)
    {
        uint8_t t[16];
        if (rd(base + m.va, t, sizeof t) && memcmp(t, m.b, sizeof t) == 0)
            ok++;
    }
    return ok;
}

/* the probe (THIET-KE-DOF-B-1217.md 7.3): what is read, each of the three rows' distance as the front, and every float
 * triple of the ped's first WLS_SCAN_BYTES (step 4) within 0.05-12 m of the camera (add-2's scan). say(fmt, ...) writes
 * one line. Returns the triples found */
#define WLS_SCAN_BYTES 0x600u
#define WLS_SCAN_MAX 24
template <class RD, class SAY> static inline int wls_probe(uint64_t base, RD rd, SAY say)
{
    wls_seen s;
    int why = 0;
    const float m = wls_metres(base, rd, &s, &why);
    say("dof probe: eboot %s; build marks %d of %d\n", g_gb == GB_0102 ? WLS_EBOOT : gb_version(), wls_marks_ok(base, rd),
        WLS_NMARKS);
    say("dof probe: slot %d, the distance %.3f m (%s), front %srow %d\n", s.slot, (double)m, WLS_WHY[why],
        WLS_FRONT_SIGN < 0.0f ? "-" : "", WLS_FRONT_ROW);
    for (int r = 0; r < 4; r++)
        say("dof probe: row %d (+0x%x): %.4f %.4f %.4f %.4f\n", r, WLS_F_ROWS + 16u * (unsigned)r, (double)s.rows[r][0],
            (double)s.rows[r][1], (double)s.rows[r][2], (double)s.rows[r][3]);
    say("dof probe: near %.5g, far %.7g (+0x%x)\n", (double)s.planes[0], (double)s.planes[1], WLS_F_PLANES);
    say("dof probe: ped 0x%llx, kind %u\n", (unsigned long long)s.ped, s.kind);
    if (!s.ped)
        return 0;
    uint8_t pb[16];
    if (rd(s.ped + WLS_P_PLACE, pb, sizeof pb))
    {
        float f[3];
        int16_t q[2];
        memcpy(f, pb, 12), memcpy(q, pb + 12, 4);
        say("dof probe: +0x%x raw %.4f %.4f %.4f, sectors %d %d -> %.3f %.3f %.3f\n", WLS_P_PLACE, (double)f[0], (double)f[1],
            (double)f[2], q[0], q[1], (double)s.place[0], (double)s.place[1], (double)s.place[2]);
    }
    for (int r = 0; r < 3; r++)
        for (int sg = 0; sg < 2; sg++) /* each row and minus it */
        {
            const float g = sg ? -1.0f : 1.0f, fr[3] = {g * s.rows[r][0], g * s.rows[r][1], g * s.rows[r][2]};
            int w = 0;
            const float d = wls_far(fr, s.rows[3], s.place, &w);
            say("dof probe: %srow %d as the front: %.3f m (%s)\n", sg ? "-" : "", r, (double)d, WLS_WHY[w]);
        }
    int hits = 0;
    for (uint32_t o = 0; o + 12u <= WLS_SCAN_BYTES && hits < WLS_SCAN_MAX; o += 4u)
    {
        float v[3];
        if (!rd(s.ped + o, v, sizeof v))
            break;
        if (!wls_finite3(v))
            continue;
        const float dx = v[0] - s.rows[3][0], dy = v[1] - s.rows[3][1], dz = v[2] - s.rows[3][2];
        const float d = sqrtf(dx * dx + dy * dy + dz * dz);
        if (d >= 0.05f && d <= 12.0f)
        {
            say("dof probe: ped+0x%03x: %.3f %.3f %.3f (%.2f m from the camera)\n", o, (double)v[0], (double)v[1],
                (double)v[2], (double)d);
            hits++;
        }
    }
    say("dof probe: the ped's first 0x%x bytes: %d float triples within 0.05-12 m of the camera%s\n", WLS_SCAN_BYTES, hits,
        hits >= WLS_SCAN_MAX ? " (stopped at the most)" : "");
    return hits;
}

/* ---- D0 (THIET-KE-PCTAB-1217.md 3.3 and probe K2; PC-PARITY-1217.md F1 / F2): the cinematic probe ----
 * One sample = what the render side's camera frame holds now: the slot, near and far, THE CHARACTER's distance, then
 * the whole frame (WLS_FRAME_BYTES) as 32-bit words in hex, WLS_CINE_ROW words a line. Read only, nothing changes on
 * screen. What it is for: which word tells play from a cutscene / the idle camera (near alone 0.05 / 0.15, the field
 * of view, or a camera-kind word), and whether the frame holds a focus distance and a focus hold (the PC's frame:
 * +0x74 metres, +0x78 hold 0..1) next to the character's distance. Returns the bytes written to out (cut at cap) */
#define WLS_CINE_WORDS (WLS_FRAME_BYTES / 4u)
#define WLS_CINE_ROW 32u
#define WLS_CINE_CAP 6144u /* one sample: a head line and 15 lines of at most 8 + 32 x 9 + 1 bytes */
static_assert(WLS_CINE_CAP >= 160u + ((WLS_CINE_WORDS + WLS_CINE_ROW - 1u) / WLS_CINE_ROW) * (9u + 9u * WLS_CINE_ROW),
              "a whole sample fits");
template <class RD> static inline size_t wls_cine_sample(uint64_t base, RD rd, unsigned t_ds, char *out, size_t cap)
{
    if (cap == 0)
        return 0;
    wls_seen s;
    int why = 0;
    const float m = wls_metres(base, rd, &s, &why);
    size_t n = 0;
    const auto add = [&](int k) {
        if (k > 0)
            n += (size_t)k < cap - n ? (size_t)k : cap - n - 1;
    };
    add(snprintf(out, cap, "cine t=%u.%u s: slot %d, near %.5g, far %.7g, the character %.3f m (%s)\n", t_ds / 10u,
                 t_ds % 10u, s.slot, (double)s.planes[0], (double)s.planes[1], (double)m, WLS_WHY[why]));
    uint32_t w[WLS_CINE_WORDS];
    if (s.slot < 0 || !rd(base + GB(WLS_VA_FRAMES) + (uint64_t)s.slot * WLS_FRAME_BYTES, w, sizeof w))
    {
        add(snprintf(out + n, cap - n, "  (no frame)\n"));
        return n;
    }
    for (uint32_t i = 0; i < WLS_CINE_WORDS && n + 1 < cap; i++)
    {
        if (i % WLS_CINE_ROW == 0)
            add(snprintf(out + n, cap - n, "  +%03x", i * 4u));
        add(snprintf(out + n, cap - n, " %08x", w[i]));
        if (i % WLS_CINE_ROW == WLS_CINE_ROW - 1u || i + 1u == WLS_CINE_WORDS)
            add(snprintf(out + n, cap - n, "\n"));
    }
    return n;
}
