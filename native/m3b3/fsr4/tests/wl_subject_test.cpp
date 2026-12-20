// wl_subject.h on made-up memory: the slot, the frame, the ped and every guard (no game bytes here).
#include "../wl_subject.h"
#include <map>
#include <stdio.h>
#include <stdlib.h>
#include <vector>

static int g_fail = 0;
#define CHECK(c)                                                                                                       \
    do                                                                                                                 \
    {                                                                                                                  \
        if (!(c))                                                                                                      \
        {                                                                                                              \
            printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c);                                                         \
            g_fail++;                                                                                                  \
        }                                                                                                              \
    } while (0)
#define NEAR(a, b) CHECK(fabsf((a) - (b)) < 1e-4f)

// a sparse address space: regions of bytes
struct mem
{
    std::map<uint64_t, std::vector<uint8_t>> r;
    void put(uint64_t a, const void *p, size_t n)
    {
        for (auto &kv : r)
            if (kv.first <= a && a + n <= kv.first + kv.second.size())
            {
                memcpy(kv.second.data() + (a - kv.first), p, n);
                return;
            }
        std::vector<uint8_t> v(n);
        memcpy(v.data(), p, n);
        r[a] = v;
    }
    void zero(uint64_t a, size_t n) { r[a] = std::vector<uint8_t>(n, 0); }
    bool rd(uint64_t a, void *d, size_t n) const
    {
        for (auto &kv : r)
            if (kv.first <= a && a + n <= kv.first + kv.second.size())
            {
                memcpy(d, kv.second.data() + (a - kv.first), n);
                return true;
            }
        return false;
    }
};

static const uint64_t BASE = 0x400000ull;
static const uint64_t PED = 0x2001230000ull;

// a world: the camera at `at` looking along `front` (right and up made up), the ped at `place` (encoded with sectors)
static mem world(int slot, const float front[3], const float at[3], float fx, float fy, float fz, int16_t sx, int16_t sy,
                 uint8_t kind = WLS_PED)
{
    mem m;
    int32_t s = slot;
    m.put(BASE + WLS_VA_SLOT, &s, 4);
    m.zero(BASE + WLS_VA_FRAMES, WLS_NFRAMES * WLS_FRAME_BYTES);
    // the console's order: right, up, back (back = minus the front)
    const float rows[4][4] = {{1, 0, 0, 0}, {0, 0, 1, 0}, {-front[0], -front[1], -front[2], 0}, {at[0], at[1], at[2], 1}};
    const uint64_t fr = BASE + WLS_VA_FRAMES + (uint64_t)(slot < 0 ? 0 : slot % WLS_NFRAMES) * WLS_FRAME_BYTES;
    m.put(fr + WLS_F_ROWS, rows, sizeof rows);
    const float planes[2] = {0.05f, 10000.0f};
    m.put(fr + WLS_F_PLANES, planes, 8);
    uint64_t p = PED;
    m.put(BASE + WLS_VA_PLAYER, &p, 8);
    m.zero(PED, WLS_P_BYTES);
    m.put(PED + WLS_P_KIND, &kind, 1);
    const float f[3] = {fx, fy, fz};
    const int16_t sec[2] = {sx, sy};
    m.put(PED + WLS_P_PLACE, f, 12);
    m.put(PED + WLS_P_PLACE + 12, sec, 4);
    return m;
}

static float run(const mem &m, wls_seen *s, int *why)
{
    return wls_metres(BASE, [&](uint64_t a, void *d, size_t n) { return m.rd(a, d, n); }, s, why);
}

int main()
{
    wls_seen s;
    int why = -1;
    const float north[3] = {0, 1, 0};
    {   // the place's sectors: x = 3.5 + 32 x 10, y = -2 + 32 x (-3)
        uint8_t b[16];
        const float f[3] = {3.5f, -2.0f, 7.0f};
        const int16_t sec[2] = {10, -3};
        memcpy(b, f, 12), memcpy(b + 12, sec, 4);
        float p[3];
        wls_place(b, p);
        NEAR(p[0], 323.5f); NEAR(p[1], -98.0f); NEAR(p[2], 7.0f);
    }
    {   // third person: the camera 4 m behind the ped, looking north; the ped's place is in sector (10, 20)
        const float at[3] = {320.0f + 1.0f, 640.0f + 2.0f, 30.0f};
        mem m = world(2, north, at, 1.5f, 6.0f, 29.0f, 10, 20); // ped (321.5, 646, 29): 4 m ahead, 0.5 m right, 1 m down
        const float d = run(m, &s, &why);
        CHECK(why == WLS_OK); NEAR(d, 4.0f); CHECK(s.slot == 2); CHECK(s.kind == WLS_PED); CHECK(s.ped == PED);
        NEAR(s.planes[0], 0.05f); NEAR(s.planes[1], 10000.0f);
        // the distance is along the front, not the straight line (sqrt(16 + 0.25 + 1) = 4.15)
        CHECK(fabsf(d - 4.153f) > 0.1f);
    }
    {   // a front 1.05 long: divided out
        const float f[3] = {0, 1.05f, 0}, at[3] = {0, 0, 0};
        mem m = world(0, f, at, 0, 5.0f, 0, 0, 0);
        NEAR(run(m, &s, &why), 5.0f); CHECK(why == WLS_OK);
    }
    {   // every slot is read where its number says
        for (int k = 0; k < WLS_NFRAMES; k++)
        {
            const float at[3] = {0, (float)-k, 0};
            mem m = world(k, north, at, 0, 3.0f, 0, 0, 0);
            NEAR(run(m, &s, &why), 3.0f + (float)k); CHECK(s.slot == k);
        }
    }
    const float at0[3] = {0, 0, 0};
    {   // the guards
        mem m = world(4, north, at0, 0, 3, 0, 0, 0);
        CHECK(run(m, &s, &why) == 0.0f && why == WLS_NO_SLOT);
        m = world(-1, north, at0, 0, 3, 0, 0, 0);
        CHECK(run(m, &s, &why) == 0.0f && why == WLS_NO_SLOT);
        m = world(0, north, at0, 0, 3, 0, 0, 0, 4); // a vehicle, not a ped
        CHECK(run(m, &s, &why) == 0.0f && why == WLS_NOT_PED);
        m = world(0, north, at0, 0, 3, 0, 0, 0);
        uint64_t p = 0;
        m.put(BASE + WLS_VA_PLAYER, &p, 8); // no player (a load)
        CHECK(run(m, &s, &why) == 0.0f && why == WLS_NO_PLAYER);
        p = PED + 4; // not aligned
        m.put(BASE + WLS_VA_PLAYER, &p, 8);
        CHECK(run(m, &s, &why) == 0.0f && why == WLS_NO_PLAYER);
        p = 0x3000000000ull; // aligned, but nothing there
        m.put(BASE + WLS_VA_PLAYER, &p, 8);
        CHECK(run(m, &s, &why) == 0.0f && why == WLS_NO_PLAYER);
        p = 1ull << 47; // not user space
        m.put(BASE + WLS_VA_PLAYER, &p, 8);
        CHECK(run(m, &s, &why) == 0.0f && why == WLS_NO_PLAYER);
        const float nan3[3] = {0, NAN, 0};
        m = world(0, nan3, at0, 0, 3, 0, 0, 0);
        CHECK(run(m, &s, &why) == 0.0f && why == WLS_NOT_FINITE);
        m = world(0, north, at0, 0, INFINITY, 0, 0, 0);
        CHECK(run(m, &s, &why) == 0.0f && why == WLS_NOT_FINITE);
        const float two[3] = {0, 2, 0}, zero3[3] = {0, 0, 0};
        m = world(0, two, at0, 0, 3, 0, 0, 0);
        CHECK(run(m, &s, &why) == 0.0f && why == WLS_NOT_UNIT);
        m = world(0, zero3, at0, 0, 3, 0, 0, 0);
        CHECK(run(m, &s, &why) == 0.0f && why == WLS_NOT_UNIT);
        m = world(0, north, at0, 0, -3, 0, 0, 0); // behind
        CHECK(run(m, &s, &why) == 0.0f && why == WLS_BEHIND);
        m = world(0, north, at0, 0, 0.2f, 0, 0, 0); // closer than 0.3 m
        CHECK(run(m, &s, &why) == 0.0f && why == WLS_BEHIND);
        m = world(0, north, at0, 0, 0.3f, 0, 0, 0); // 0.3 m is in
        NEAR(run(m, &s, &why), 0.3f); CHECK(why == WLS_OK);
        m = world(0, north, at0, 0, 8.0f, 0, 0, 6); // 8 + 192 = 200 m: out
        CHECK(run(m, &s, &why) == 0.0f && why == WLS_TOO_FAR);
        m = world(0, north, at0, 0, 7.0f, 0, 0, 6); // 199 m: in
        NEAR(run(m, &s, &why), 199.0f); CHECK(why == WLS_OK);
    }
    {   // an unreadable frame
        mem m = world(1, north, at0, 0, 3, 0, 0, 0);
        m.r.erase(BASE + WLS_VA_FRAMES);
        CHECK(run(m, &s, &why) == 0.0f && why == WLS_NO_FRAME);
    }
    for (int w = 0; w < WLS_NWHY; w++)
        CHECK(WLS_WHY[w] != nullptr && WLS_WHY[w][0] != 0);
    {   // B7: the build marks - all four as recorded; one byte off, or one place unreadable, is not this build
        mem m = world(0, north, at0, 0, 3, 0, 0, 0);
        const auto rd = [&](uint64_t a, void *d, size_t n) { return m.rd(a, d, n); };
        CHECK(wls_marks_ok(BASE, rd) == 0);
        for (const wls_mark &k : WLS_MARKS)
            m.put(BASE + k.va, k.b, 16);
        CHECK(wls_marks_ok(BASE, rd) == WLS_NMARKS);
        uint8_t b = WLS_MARKS[2].b[7] ^ 1u;
        m.put(BASE + WLS_MARKS[2].va + 7, &b, 1);
        CHECK(wls_marks_ok(BASE, rd) == WLS_NMARKS - 1);
        m.r.erase(BASE + WLS_MARKS[0].va);
        CHECK(wls_marks_ok(BASE, rd) == WLS_NMARKS - 2);
        for (const wls_mark &k : WLS_MARKS) // the marks are in the read-only segment, not where the globals are read
            CHECK(k.va < WLS_VA_DATA_LO && k.va > 0x8f6c000ull);
    }
    {   // B7: the probe - its lines, the three rows, and the scan finds a planted triple (the camera 2 m away)
        const float at[3] = {100.0f, 200.0f, 30.0f};
        mem m = world(3, north, at, 100.0f, 204.0f, 30.0f, 0, 0);
        m.zero(PED, WLS_SCAN_BYTES);
        const uint8_t kind = WLS_PED;
        m.put(PED + WLS_P_KIND, &kind, 1);
        const float f[3] = {100.0f, 204.0f, 30.0f};
        const int16_t sec[2] = {0, 0};
        m.put(PED + WLS_P_PLACE, f, 12);
        m.put(PED + WLS_P_PLACE + 12, sec, 4);
        const float near2[3] = {101.0f, 201.0f, 31.0f};
        m.put(PED + 0x300, near2, 12);
        int lines = 0, rows3 = 0, front4 = 0;
        bool saw_hit = false;
        const int hits = wls_probe(BASE, [&](uint64_t a, void *d, size_t n) { return m.rd(a, d, n); },
                                   [&](const char *fmt, auto... a) {
                                       char t[400];
                                       snprintf(t, sizeof t, fmt, a...);
                                       lines++;
                                       CHECK(strncmp(t, "dof probe: ", 11) == 0 && t[strlen(t) - 1] == '\n');
                                       rows3 += strstr(t, "as the front") != nullptr;
                                       front4 += strstr(t, "-row 2 as the front: 4.000 m (ok)") != nullptr;
                                       saw_hit |= strstr(t, "ped+0x300: 101.000 201.000 31.000") != nullptr;
                                   });
        CHECK(hits >= 2 && saw_hit && rows3 == 6 && front4 == 1 && lines == 16 + hits);
    }
    {   // the planes on their own (the console run 12-17: 0.05 playing, 0.15 the idle camera); bad ones refused
        const float at[3] = {100.0f, 200.0f, 30.0f};
        mem m = world(2, north, at, 100.0f, 204.0f, 30.0f, 0, 0);
        const auto rd = [&](uint64_t a, void *d, size_t n) { return m.rd(a, d, n); };
        float p[2] = {};
        CHECK(wls_planes(BASE, rd, p) && p[0] == 0.05f && p[1] == 10000.0f);
        const uint64_t pl = BASE + WLS_VA_FRAMES + 2u * WLS_FRAME_BYTES + WLS_F_PLANES;
        const float idle[2] = {0.15f, 10000.0f};
        m.put(pl, idle, 8);
        CHECK(wls_planes(BASE, rd, p) && p[0] == 0.15f);
        const float bad[4][2] = {{0.0f, 10000.0f}, {3.0f, 10000.0f}, {0.05f, 0.4f}, {NAN, 10000.0f}};
        for (const auto &b : bad)
        {
            m.put(pl, b, 8);
            p[0] = p[1] = -1.0f;
            CHECK(!wls_planes(BASE, rd, p) && p[0] == -1.0f);
        }
        int32_t s7 = 7;
        m.put(BASE + WLS_VA_SLOT, &s7, 4);
        CHECK(!wls_planes(BASE, rd, p));
    }
    {   // G6 C4: the frame's own angle (D0's words on foot at Field of view 120 %), and every refusal
        const float at[3] = {100.0f, 200.0f, 30.0f};
        mem m = world(3, north, at, 100.0f, 204.0f, 30.0f, 0, 0);
        const auto rd = [&](uint64_t a, void *d, size_t n) { return m.rd(a, d, n); };
        const uint64_t fa = BASE + WLS_VA_FRAMES + 3u * WLS_FRAME_BYTES + WLS_F_FOV;
        const auto put = [&](float deg, float tx, float ty) {
            const float w[8] = {deg, 0, 0, 0, 0, 0, tx, ty};
            m.put(fa, w, sizeof w);
        };
        float o[3] = {-1, -1, -1};
        put(57.959f, 0.98462f, 0.55385f);
        CHECK(wls_fov(BASE, rd, o) == WLS_FOV_OK && o[0] == 57.959f && o[1] == 0.98462f && o[2] == 0.55385f);
        put(49.55f, 0.8205f, 0.46152f); /* on foot at 100 % */
        CHECK(wls_fov(BASE, rd, o) == WLS_FOV_OK && o[0] == 49.55f);
        o[0] = -1.0f;
        put(NAN, 0.98462f, 0.55385f);
        CHECK(wls_fov(BASE, rd, o) == WLS_FOV_NAN && o[0] == -1.0f);
        put(57.959f, INFINITY, 0.55385f);
        CHECK(wls_fov(BASE, rd, o) == WLS_FOV_NAN);
        put(4.0f, 0.0621f, 0.0349f);
        CHECK(wls_fov(BASE, rd, o) == WLS_FOV_RANGE);
        put(130.0f, 3.81f, 2.1445f);
        CHECK(wls_fov(BASE, rd, o) == WLS_FOV_RANGE);
        put(1.0116f, 0.98462f, 0.55385f); /* radians by mistake */
        CHECK(wls_fov(BASE, rd, o) == WLS_FOV_RANGE);
        put(57.959f, 0.98462f, 0.5600f); /* the tan off by 1.1 % */
        CHECK(wls_fov(BASE, rd, o) == WLS_FOV_TAN);
        put(57.959f, 0.98462f * 1.03f, 0.55385f); /* not 16 / 9 */
        CHECK(wls_fov(BASE, rd, o) == WLS_FOV_ASPECT);
        put(57.959f, 0.98462f * 1.01f, 0.55385f * 1.004f); /* inside both */
        CHECK(wls_fov(BASE, rd, o) == WLS_FOV_OK);
        int32_t s4 = 4;
        m.put(BASE + WLS_VA_SLOT, &s4, 4);
        CHECK(wls_fov(BASE, rd, o) == WLS_FOV_SLOT);
        mem none; /* nothing mapped */
        const auto rd0 = [&](uint64_t a, void *d, size_t n) { return none.rd(a, d, n); };
        CHECK(wls_fov(BASE, rd0, o) == WLS_FOV_SLOT);
        mem noframe; /* a slot, no frame */
        int32_t s1 = 1;
        noframe.put(BASE + WLS_VA_SLOT, &s1, 4);
        const auto rd1 = [&](uint64_t a, void *d, size_t n) { return noframe.rd(a, d, n); };
        CHECK(wls_fov(BASE, rd1, o) == WLS_FOV_READ);
    }
    {   // D0: the cinematic probe's sample - the head line, the whole frame in hex, a word placed where it is said
        const float at[3] = {100.0f, 200.0f, 30.0f};
        mem m = world(1, north, at, 100.0f, 203.0f, 30.0f, 0, 0);
        const auto rd = [&](uint64_t a, void *d, size_t n) { return m.rd(a, d, n); };
        const uint32_t mark = 0xdeadbeefu;
        m.put(BASE + WLS_VA_FRAMES + 1u * WLS_FRAME_BYTES + 0x78u, &mark, 4);
        static char out[WLS_CINE_CAP];
        const size_t n = wls_cine_sample(BASE, rd, 125, out, sizeof out);
        CHECK(n > 0 && n < sizeof out && strlen(out) == n);
        CHECK(strncmp(out, "cine t=12.5 s: slot 1, near 0.05, far 10000, the character 3.000 m (ok)\n", 72) == 0);
        int lines = 0;
        for (const char *c = out; *c; c++)
            lines += *c == '\n';
        CHECK(lines == 1 + (int)((WLS_CINE_WORDS + WLS_CINE_ROW - 1u) / WLS_CINE_ROW));
        CHECK(strstr(out, "\n  +000 ") && strstr(out, "\n  +080 ") && strstr(out, " deadbeef"));
        // +0x78 is word 30 of the first line: 29 words before it on that line
        const char *l0 = strstr(out, "\n  +000 ") + 8;
        CHECK(strncmp(l0 + 30 * 9, "deadbeef", 8) == 0);
        // the near plane's float (0.05 = 0x3d4ccccd) at +0x6d0
        CHECK(strstr(out, "3d4ccccd") != nullptr);
        // a small buffer: cut, still a string, never past the end
        char small[100];
        const size_t k = wls_cine_sample(BASE, rd, 0, small, sizeof small);
        CHECK(k == sizeof small - 1 && strlen(small) == k);
        // no slot: the head line and "(no frame)"
        int32_t bad = 9;
        m.put(BASE + WLS_VA_SLOT, &bad, 4);
        const size_t j = wls_cine_sample(BASE, rd, 3, out, sizeof out);
        CHECK(j > 0 && strstr(out, "slot -1") && strstr(out, "(no camera slot)") && strstr(out, "(no frame)"));
    }
    if (g_fail)
    {
        printf("wl_subject_test: %d FAILED\n", g_fail);
        return 1;
    }
    printf("wl_subject_test: all passed\n");
    return 0;
}
