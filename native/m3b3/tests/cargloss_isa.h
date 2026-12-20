/* cargloss_isa.h - a test-only interpreter of exactly the gfx10 instructions cargloss.h's gloss block uses, for one
 * lane: s_mov_b32 (literal), s_load_dwordx8, s_waitcnt, s_endpgm, the VOP2 / VOP1 / VOPC ops of the block. Anything
 * else stops it with an error. */
#pragma once
#include <math.h>
#include <stdint.h>
#include <string.h>

static inline float isa_u2f(uint32_t u)
{
    float f;
    memcpy(&f, &u, 4);
    return f;
}
static inline uint32_t isa_f2u(float f)
{
    uint32_t u;
    memcpy(&u, &f, 4);
    return u;
}
static inline float isa_h2f(uint16_t h)
{
    const uint32_t s = (uint32_t)(h >> 15) << 31, e = (h >> 10) & 0x1fu, m = h & 0x3ffu;
    if (e == 0x1fu)
        return isa_u2f(s | 0x7f800000u | m << 13);
    if (e == 0)
    {
        if (m == 0)
            return isa_u2f(s);
        const float v = (float)m * (1.0f / 16777216.0f); /* m x 2^-24 */
        return s ? -v : v;
    }
    return isa_u2f(s | (e + 112u) << 23 | m << 13);
}
/* f32 -> f16, round toward zero (v_cvt_pkrtz_f16_f32) */
static inline uint16_t isa_f2h_rtz(float f)
{
    const uint32_t u = isa_f2u(f), s = (u >> 16) & 0x8000u;
    const int e = (int)((u >> 23) & 0xffu) - 127 + 15;
    const uint32_t m = u & 0x7fffffu;
    if (((u >> 23) & 0xffu) == 0xffu)
        return (uint16_t)(s | (m ? 0x7e00u : 0x7c00u));
    if (e >= 31)
        return (uint16_t)(s | 0x7bffu); /* toward zero: the largest finite */
    if (e <= 0)
    {
        if (e < -10)
            return (uint16_t)s;
        const uint32_t mm = m | 0x800000u;
        return (uint16_t)(s | (mm >> (14 - e)));
    }
    return (uint16_t)(s | (uint32_t)e << 10 | m >> 13);
}

struct isa_lane
{
    uint32_t v[256];
    uint32_t s[106];
    bool vcc;
    /* s_load's memory: [a, a + n) or nullptr */
    const uint32_t *(*mem)(void *ctx, uint64_t a, uint32_t nwords);
    void *ctx;
    const char *err;
    uint32_t executed;
};
static inline bool isa_src(const isa_lane *l, uint32_t code, uint32_t *out)
{
    if (code >= 256u)
        return *out = l->v[code - 256u], true;
    if (code < 106u)
        return *out = l->s[code], true;
    if (code >= 128u && code <= 192u)
        return *out = code - 128u, true;
    if (code >= 193u && code <= 208u)
        return *out = (uint32_t)(-(int32_t)(code - 192u)), true;
    static const float fc[8] = {0.5f, -0.5f, 1.0f, -1.0f, 2.0f, -2.0f, 4.0f, -4.0f};
    if (code >= 240u && code <= 247u)
        return *out = isa_f2u(fc[code - 240u]), true;
    return false;
}
static inline float isa_min(float a, float b) { return isnan(a) ? b : isnan(b) ? a : (a < b ? a : b); }
static inline float isa_max(float a, float b) { return isnan(a) ? b : isnan(b) ? a : (a > b ? a : b); }
/* run words [0, n): true when all ran (or s_endpgm) */
static inline bool isa_run(isa_lane *l, const uint32_t *w, uint32_t n)
{
    for (uint32_t i = 0; i < n;)
    {
        const uint32_t x = w[i];
        l->executed++;
        if ((x >> 23) == 0x17Du) /* SOP1 */
        {
            if (((x >> 8) & 0xffu) != 3u || (x & 0xffu) != 0xffu || i + 1u >= n)
                return l->err = "SOP1 other than s_mov_b32 literal", false;
            l->s[(x >> 16) & 0x7fu] = w[i + 1u];
            i += 2u;
            continue;
        }
        if ((x >> 23) == 0x17Fu) /* SOPP */
        {
            const uint32_t op = (x >> 16) & 0x7fu;
            if (op == 1u)
                return true;
            if (op != 0xcu)
                return l->err = "SOPP other than s_waitcnt / s_endpgm", false;
            i++;
            continue;
        }
        if ((x >> 26) == 0x3Du) /* SMEM */
        {
            if (((x >> 18) & 0xffu) != 3u || i + 1u >= n)
                return l->err = "SMEM other than s_load_dwordx8", false;
            const uint32_t sdata = (x >> 6) & 0x7fu, sbase = (x & 0x3fu) * 2u, y = w[i + 1u];
            if ((y >> 25) != 0x7du)
                return l->err = "SMEM with an soffset", false;
            const uint64_t a = ((uint64_t)l->s[sbase + 1u] << 32 | l->s[sbase]) + (y & 0x1fffffu);
            const uint32_t *const m = l->mem ? l->mem(l->ctx, a, 8) : nullptr;
            if (!m || sdata + 8u > 106u)
                return l->err = "s_load: memory not there", false;
            memcpy(&l->s[sdata], m, 32);
            i += 2u;
            continue;
        }
        if ((x >> 25) == 0x3Fu) /* VOP1 */
        {
            const uint32_t op = (x >> 9) & 0xffu, vdst = (x >> 17) & 0xffu;
            uint32_t a;
            if (!isa_src(l, x & 0x1ffu, &a))
                return l->err = "VOP1 source", false;
            if (op == 0u)
            {
                /* v_nop */
            }
            else if (op == 11u)
                l->v[vdst] = isa_f2u(isa_h2f((uint16_t)a));
            else if (op == 51u)
                l->v[vdst] = isa_f2u(sqrtf(isa_u2f(a)));
            else
                return l->err = "VOP1 op", false;
            i++;
            continue;
        }
        if ((x >> 25) == 0x3Eu) /* VOPC */
        {
            uint32_t a;
            if (((x >> 17) & 0xffu) != 1u || !isa_src(l, x & 0x1ffu, &a))
                return l->err = "VOPC", false;
            l->vcc = isa_u2f(a) < isa_u2f(l->v[(x >> 9) & 0xffu]);
            i++;
            continue;
        }
        if ((x >> 31) == 0) /* VOP2 */
        {
            const uint32_t op = (x >> 25) & 0x3fu, vdst = (x >> 17) & 0xffu, b = l->v[(x >> 9) & 0xffu];
            uint32_t a;
            if (!isa_src(l, x & 0x1ffu, &a) || (x & 0x1ffu) == 255u)
                return l->err = "VOP2 source", false;
            const float fa = isa_u2f(a), fb = isa_u2f(b);
            uint32_t r;
            switch (op)
            {
            case 1: r = l->vcc ? b : a; break;
            case 3: r = isa_f2u(fa + fb); break;
            case 4: r = isa_f2u(fa - fb); break;
            case 5: r = isa_f2u(fb - fa); break;
            case 8: r = isa_f2u(fa * fb); break;
            case 15: r = isa_f2u(isa_min(fa, fb)); break;
            case 16: r = isa_f2u(isa_max(fa, fb)); break;
            case 22: r = b >> (a & 31u); break;
            case 27: r = a & b; break;
            case 29: r = a ^ b; break;
            case 47: r = (uint32_t)isa_f2h_rtz(fa) | (uint32_t)isa_f2h_rtz(fb) << 16; break;
            default: return l->err = "VOP2 op", false;
            }
            l->v[vdst] = r;
            i++;
            continue;
        }
        return l->err = "an instruction outside the block's set", false;
    }
    return true;
}
