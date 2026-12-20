/* cargloss.h - glossy cars on the PS5 by program swap (route C; design notes-2/cargloss/FABLE-ROUTEC-DESIGN.md,
 * PRIVATE branch). Plain C++20: no system calls, no globals. The gloss block's encoder and emitter, the presets, the exp
 * block parser, the copy builder, the program lookup by hash, the seen-set and queue (status thread -> worker), the
 * tables' switch state machine (memory through callbacks), the pad chord and the mode file's rule. cargloss.inc is the
 * console side; tests/cargloss_test.cpp runs all of this on the host.
 *
 * A vehicle G-buffer pixel program ends in 5 or 6 `exp mrtN compr` and s_endpgm. Our copy of it is the game's code up to
 * the exp block, the gloss block, the game's exp block, s_endpgm: the block rewrites the five export registers of albedo
 * (mrt0), smoothness (mrt1.x) and encoded F0 (mrt2.rgb) as the PC's car gloss does. A copy is switched in by one 32-bit
 * compare-and-swap of PGM_LO in the program's SH register table (op 0x63) and out by the same with the game's value. */
#pragma once
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "cg_pick.h" /* the Car preset row (wf_menu.h too) */

/* ---- gfx10 operand codes and encodings (golden words: llvm-mc-18 -mcpu=gfx1013) ---- */
static constexpr uint32_t CG_C0 = 128u;   /* inline 0 */
static constexpr uint32_t CG_C16 = 144u;  /* inline 16 */
static constexpr uint32_t CG_C1F = 242u;  /* 1.0 */
static constexpr uint32_t CG_C2F = 244u;  /* 2.0 */
static constexpr uint32_t CG_CM2F = 245u; /* -2.0 */
static constexpr uint32_t cg_s(uint32_t n) { return n; }
static constexpr uint32_t cg_v(uint32_t n) { return 256u + n; }

static constexpr uint32_t CG_OP_CNDMASK = 1, CG_OP_ADD = 3, CG_OP_SUB = 4, CG_OP_SUBREV = 5, CG_OP_MUL = 8,
                          CG_OP_MIN = 15, CG_OP_MAX = 16, CG_OP_LSHRREV = 22, CG_OP_AND = 27, CG_OP_XOR = 29,
                          CG_OP_PKRTZ = 47;                  /* VOP2 */
static constexpr uint32_t CG_OP_CVT_F32_F16 = 11, CG_OP_SQRT = 51; /* VOP1 */
static constexpr uint32_t CG_OP_CMP_LT = 1;                       /* VOPC */

static constexpr uint32_t CG_W_WAITCNT_LGKM0 = 0xbf8cc07fu;
static constexpr uint32_t CG_W_ENDPGM = 0xbf810000u;
static constexpr uint32_t CG_W_CODE_END = 0xbf9f0000u;
static constexpr uint32_t CG_W_V_NOP = 0x7e000000u;
static constexpr uint32_t CG_W_LOAD_X8_0 = 0xf40c0004u, CG_W_LOAD_X8_1 = 0xfa000000u; /* s_load_dwordx8 s[0:7], s[8:9], 0 */

/* VOP2: vdst = src0 op vsrc1 (vsrc1 a VGPR number); VOP1: vdst = op(src0); VOPC: vcc = src0 op vsrc1 */
static constexpr uint32_t cg_vop2(uint32_t op, uint32_t vdst, uint32_t src0, uint32_t vsrc1)
{
    return op << 25 | (vdst & 0xffu) << 17 | (vsrc1 & 0xffu) << 9 | (src0 & 0x1ffu);
}
static constexpr uint32_t cg_vop1(uint32_t op, uint32_t vdst, uint32_t src0)
{
    return 0x7e000000u | (vdst & 0xffu) << 17 | op << 9 | (src0 & 0x1ffu);
}
static constexpr uint32_t cg_vopc(uint32_t op, uint32_t src0, uint32_t vsrc1)
{
    return 0x7c000000u | op << 17 | (vsrc1 & 0xffu) << 9 | (src0 & 0x1ffu);
}
static constexpr uint32_t cg_s_mov_lit(uint32_t sdst) { return 0xbe8003ffu | (sdst & 0x7fu) << 16; }

/* the words out, and (for the test's llvm-mc check) the same block as assembly text */
struct cg_out
{
    uint32_t *w;
    uint32_t n, cap;
    char *txt;
    size_t tn, tcap;
    bool over;
};
static inline void cg_put(cg_out *o, uint32_t v)
{
    if (o->n < o->cap)
        o->w[o->n] = v;
    else
        o->over = true;
    o->n++;
}
static inline void cg_txt(cg_out *o, const char *fmt, ...)
{
    if (!o->txt || o->tn >= o->tcap)
        return;
    va_list ap;
    va_start(ap, fmt);
    const int k = vsnprintf(o->txt + o->tn, o->tcap - o->tn, fmt, ap);
    va_end(ap);
    if (k > 0)
        o->tn = o->tn + (size_t)k < o->tcap ? o->tn + (size_t)k : o->tcap - 1u;
}
static inline void cg_src_name(char *b, size_t cap, uint32_t s)
{
    if (s >= 256u)
        snprintf(b, cap, "v%u", s - 256u);
    else if (s < 106u)
        snprintf(b, cap, "s%u", s);
    else
        snprintf(b, cap, "%s", s == CG_C0 ? "0" : s == CG_C16 ? "16" : s == CG_C1F ? "1.0" : s == CG_C2F ? "2.0" : s == CG_CM2F ? "-2.0" : "?");
}
static inline const char *cg_vop2_name(uint32_t op)
{
    switch (op)
    {
    case CG_OP_CNDMASK: return "v_cndmask_b32";
    case CG_OP_ADD: return "v_add_f32";
    case CG_OP_SUB: return "v_sub_f32";
    case CG_OP_SUBREV: return "v_subrev_f32";
    case CG_OP_MUL: return "v_mul_f32";
    case CG_OP_MIN: return "v_min_f32";
    case CG_OP_MAX: return "v_max_f32";
    case CG_OP_LSHRREV: return "v_lshrrev_b32";
    case CG_OP_AND: return "v_and_b32";
    case CG_OP_XOR: return "v_xor_b32";
    case CG_OP_PKRTZ: return "v_cvt_pkrtz_f16_f32";
    default: return "?";
    }
}
static inline void cg_v2(cg_out *o, uint32_t op, uint32_t vdst, uint32_t src0, uint32_t vsrc1)
{
    cg_put(o, cg_vop2(op, vdst, src0, vsrc1));
    char s[16];
    cg_src_name(s, sizeof(s), src0);
    cg_txt(o, op == CG_OP_CNDMASK ? "%s_e32 v%u, %s, v%u, vcc\n" : "%s_e32 v%u, %s, v%u\n", cg_vop2_name(op), vdst, s,
           vsrc1);
}
static inline void cg_v1(cg_out *o, uint32_t op, uint32_t vdst, uint32_t src0)
{
    cg_put(o, cg_vop1(op, vdst, src0));
    char s[16];
    cg_src_name(s, sizeof(s), src0);
    cg_txt(o, "%s_e32 v%u, %s\n", op == CG_OP_SQRT ? "v_sqrt_f32" : "v_cvt_f32_f16", vdst, s);
}
static inline void cg_vc(cg_out *o, uint32_t op, uint32_t src0, uint32_t vsrc1)
{
    cg_put(o, cg_vopc(op, src0, vsrc1));
    char s[16];
    cg_src_name(s, sizeof(s), src0);
    cg_txt(o, "v_cmp_lt_f32_e32 vcc, %s, v%u\n", s, vsrc1);
}

/* ---- the gloss block ----
 * K (32 bytes, ours): amount, smoothness to, F0 floor, metal, low, 1 / (high - low), 0xffff0000, 3.0 -> s0..s7.
 * w = amount * smoothstep(low, high, S), on = w > 0; S' = S + max(to - S, 0) w; albedo' = albedo (1 - metal w); per
 * channel x = sat(e), f0 = x^2 (2 - x^2), f = sat(f0 + max(floor - f0, 0) w + albedo metal w), e' = sqrt(1 - sqrt(1 - f)).
 * Off (on false) keeps every bit; the halves not changed (mrt0 alpha, mrt1.y, mrt2.w) are kept bit for bit. Temporaries
 * v20..v33, s0..s9, VCC: all dead here (only the exports and s_endpgm follow; export sources are <= v19). */
struct cg_regs
{
    uint32_t a0, b0, a1, a2, b2; /* mrt0.vsrc0 (r g), mrt0.vsrc1 (b a), mrt1.vsrc0 (S, y), mrt2.vsrc0, mrt2.vsrc1 */
};
static constexpr uint32_t CG_PREAMBLE_BYTES = 32u, CG_VALU_COUNT = 98u;
static constexpr uint32_t cg_block_bytes(int stage)
{
    return stage >= 3 ? CG_PREAMBLE_BYTES + CG_VALU_COUNT * 4u : stage == 2 ? CG_PREAMBLE_BYTES : 0u;
}
/* pk = pk ^ ((pk ^ old) & 0xffff0000): the low half ours, the high half the game's (v29 a temporary) */
static inline void cg_keep_hi(cg_out *o, uint32_t pk, uint32_t old)
{
    cg_v2(o, CG_OP_XOR, 29, cg_v(pk), old);
    cg_v2(o, CG_OP_AND, 29, cg_s(6), 29);
    cg_v2(o, CG_OP_XOR, pk, cg_v(pk), 29);
}
/* e in v29 -> the new e in dst (alb: the channel's albedo, v24 = metal w, v22 = w; v30 a temporary) */
static inline void cg_f0(cg_out *o, uint32_t dst, uint32_t alb)
{
    cg_v2(o, CG_OP_MAX, 29, CG_C0, 29);
    cg_v2(o, CG_OP_MIN, 29, CG_C1F, 29);
    cg_v2(o, CG_OP_MUL, 29, cg_v(29), 29); /* q */
    cg_v2(o, CG_OP_SUB, 30, CG_C2F, 29);
    cg_v2(o, CG_OP_MUL, 29, cg_v(29), 30); /* f0 = q (2 - q) */
    cg_v2(o, CG_OP_SUB, 30, cg_s(2), 29);
    cg_v2(o, CG_OP_MAX, 30, CG_C0, 30);
    cg_v2(o, CG_OP_MUL, 30, cg_v(30), 22);
    cg_v2(o, CG_OP_ADD, 29, cg_v(29), 30); /* + max(floor - f0, 0) w */
    cg_v2(o, CG_OP_MUL, 30, cg_v(alb), 24);
    cg_v2(o, CG_OP_ADD, 29, cg_v(29), 30); /* + albedo metal w */
    cg_v2(o, CG_OP_MAX, 29, CG_C0, 29);
    cg_v2(o, CG_OP_MIN, 29, CG_C1F, 29);
    cg_v2(o, CG_OP_SUB, 29, CG_C1F, 29);
    cg_v1(o, CG_OP_SQRT, 29, cg_v(29));
    cg_v2(o, CG_OP_SUB, 29, CG_C1F, 29);
    cg_v1(o, CG_OP_SQRT, dst, cg_v(29));
}
/* stage 1: nothing; 2: the K load only; 3: the whole block. The v_nop first: gfx10 wants a VALU between a memory
 * instruction reading SGPRs (the game's last before the exports could be one) and a SALU / SMEM writing them (ours) */
static inline void cg_emit_block(cg_out *o, const cg_regs &r, uint64_t k_addr, int stage)
{
    if (stage < 2)
        return;
    cg_put(o, CG_W_V_NOP);
    cg_txt(o, "v_nop\n");
    cg_put(o, cg_s_mov_lit(8));
    cg_put(o, (uint32_t)k_addr);
    cg_put(o, cg_s_mov_lit(9));
    cg_put(o, (uint32_t)(k_addr >> 32));
    cg_put(o, CG_W_LOAD_X8_0);
    cg_put(o, CG_W_LOAD_X8_1);
    cg_put(o, CG_W_WAITCNT_LGKM0);
    cg_txt(o, "s_mov_b32 s8, 0x%x\ns_mov_b32 s9, 0x%x\ns_load_dwordx8 s[0:7], s[8:9], 0x0\ns_waitcnt lgkmcnt(0)\n",
           (uint32_t)k_addr, (uint32_t)(k_addr >> 32));
    if (stage < 3)
        return;
    /* w */
    cg_v1(o, CG_OP_CVT_F32_F16, 20, cg_v(r.a1)); /* S */
    cg_v2(o, CG_OP_SUBREV, 21, cg_s(4), 20);
    cg_v2(o, CG_OP_MUL, 21, cg_s(5), 21);
    cg_v2(o, CG_OP_MAX, 21, CG_C0, 21);
    cg_v2(o, CG_OP_MIN, 21, CG_C1F, 21); /* t */
    cg_v2(o, CG_OP_MUL, 22, CG_CM2F, 21);
    cg_v2(o, CG_OP_ADD, 22, cg_s(7), 22); /* 3 - 2t */
    cg_v2(o, CG_OP_MUL, 23, cg_v(21), 21);
    cg_v2(o, CG_OP_MUL, 22, cg_v(23), 22);
    cg_v2(o, CG_OP_MUL, 22, cg_s(0), 22); /* w */
    cg_vc(o, CG_OP_CMP_LT, CG_C0, 22);    /* on */
    /* smoothness */
    cg_v2(o, CG_OP_SUB, 23, cg_s(1), 20);
    cg_v2(o, CG_OP_MAX, 23, CG_C0, 23);
    cg_v2(o, CG_OP_MUL, 23, cg_v(23), 22);
    cg_v2(o, CG_OP_ADD, 23, cg_v(20), 23); /* S' */
    cg_v2(o, CG_OP_PKRTZ, 23, cg_v(23), 23);
    cg_keep_hi(o, 23, r.a1);
    cg_v2(o, CG_OP_CNDMASK, r.a1, cg_v(r.a1), 23);
    /* metal share, albedo unpacked */
    cg_v2(o, CG_OP_MUL, 24, cg_s(3), 22);  /* metal w */
    cg_v2(o, CG_OP_SUB, 25, CG_C1F, 24);   /* keep */
    cg_v1(o, CG_OP_CVT_F32_F16, 26, cg_v(r.a0));
    cg_v2(o, CG_OP_LSHRREV, 27, CG_C16, r.a0);
    cg_v1(o, CG_OP_CVT_F32_F16, 27, cg_v(27));
    cg_v1(o, CG_OP_CVT_F32_F16, 28, cg_v(r.b0));
    /* F0, three channels */
    cg_v1(o, CG_OP_CVT_F32_F16, 29, cg_v(r.a2));
    cg_f0(o, 31, 26);
    cg_v2(o, CG_OP_LSHRREV, 29, CG_C16, r.a2);
    cg_v1(o, CG_OP_CVT_F32_F16, 29, cg_v(29));
    cg_f0(o, 32, 27);
    cg_v1(o, CG_OP_CVT_F32_F16, 29, cg_v(r.b2));
    cg_f0(o, 33, 28);
    /* mrt2 back */
    cg_v2(o, CG_OP_PKRTZ, 31, cg_v(31), 32);
    cg_v2(o, CG_OP_CNDMASK, r.a2, cg_v(r.a2), 31);
    cg_v2(o, CG_OP_PKRTZ, 33, cg_v(33), 33);
    cg_keep_hi(o, 33, r.b2);
    cg_v2(o, CG_OP_CNDMASK, r.b2, cg_v(r.b2), 33);
    /* albedo back */
    cg_v2(o, CG_OP_MUL, 26, cg_v(26), 25);
    cg_v2(o, CG_OP_MUL, 27, cg_v(27), 25);
    cg_v2(o, CG_OP_MUL, 28, cg_v(28), 25);
    cg_v2(o, CG_OP_PKRTZ, 26, cg_v(26), 27);
    cg_v2(o, CG_OP_CNDMASK, r.a0, cg_v(r.a0), 26);
    cg_v2(o, CG_OP_PKRTZ, 28, cg_v(28), 28);
    cg_keep_hi(o, 28, r.b0);
    cg_v2(o, CG_OP_CNDMASK, r.b0, cg_v(r.b0), 28);
}

/* ---- presets (the PC's car_gloss PRESETS / constants_for): amount, to, floor, metal, low, high ----
 * the PC's stronger ones of 12-18 (LMB e88f06f4 / VODKA 4b6f0b1; the owner: the first ones were hardly seen): a higher F0
 * floor and metal share, a ramp that starts lower. Were 0.7 0.92 0.06 0.15 0.35 0.70 / 1 0.96 0.08 0.30 0.30 0.65 /
 * 1 0.985 0.12 0.50 0.25 0.60 (rc1 / rc2, all36). */
inline constexpr float CG_PRESETS[4][6] = {
    {0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f},
    {0.85f, 0.94f, 0.10f, 0.25f, 0.30f, 0.65f},
    {1.0f, 0.97f, 0.16f, 0.45f, 0.22f, 0.57f},
    {1.0f, 0.99f, 0.25f, 0.70f, 0.15f, 0.50f},
};
inline constexpr const char *CG_MODE_NAME[4] = {"Off", "Glossy", "Very glossy", "Mirror"};
static inline float cg_sat(float x) { return x > 0.0f ? (x < 1.0f ? x : 1.0f) : 0.0f; } /* NaN -> 0 */
/* K[0..5] for a mode (own: six numbers in place of the preset, or nullptr). lift (MatteLift, 0..1, an option the PC
 * does not have; 0 = the PC's math): slides the smoothness window down by low * lift, its width kept - at 1 it starts at
 * 0, so matte or worn paint (smoothness under low, untouched by the PC's presets) is lifted too, and so is anything else
 * the vehicle programs draw that is matte (tyres, rubber, plastic trim). K's layout and the block do not change. */
static inline void cg_constants(int mode, const float *own, float out[6], float lift = 0.0f)
{
    if (mode <= 0)
    {
        out[0] = out[1] = out[2] = out[3] = out[4] = 0.0f;
        out[5] = 1.0f;
        return;
    }
    const float *p = own ? own : CG_PRESETS[mode > 3 ? 3 : mode];
    float c[6];
    for (int k = 0; k < 6; k++)
        c[k] = cg_sat(p[k]);
    for (int k = 0; k < 5; k++)
        out[k] = c[k];
    const float d = c[5] - c[4];
    out[5] = 1.0f / (d > 1e-3f ? d : 1e-3f);
    const float l = cg_sat(lift);
    if (l > 0.0f)
        out[4] = c[4] * (1.0f - l);
}
static inline uint32_t cg_f2u(float f)
{
    uint32_t u;
    memcpy(&u, &f, 4);
    return u;
}
/* the 8 words of K */
static inline void cg_k_words(int mode, const float *own, uint32_t k[8], float lift = 0.0f)
{
    float c[6];
    cg_constants(mode, own, c, lift);
    for (int i = 0; i < 6; i++)
        k[i] = cg_f2u(c[i]);
    k[6] = 0xffff0000u;
    k[7] = cg_f2u(3.0f);
}
/* "700 920 60 150 350 700 [500]": six integers in thousandths -> six floats, and an optional seventh, MatteLift, into
 * *lift (0 when not given; false: not six or seven numbers) */
static inline bool cg_parse_params(const char *s, float out[6], float *lift = nullptr)
{
    int n = 0;
    float v7[7];
    if (lift)
        *lift = 0.0f;
    while (*s && n < 7)
    {
        while (*s == ' ' || *s == '\t' || *s == ',' || *s == '\n' || *s == '\r')
            s++;
        if (!*s)
            break;
        bool neg = false;
        if (*s == '-')
            neg = true, s++;
        if (*s < '0' || *s > '9')
            return false;
        long v = 0;
        while (*s >= '0' && *s <= '9' && v < 100000)
            v = v * 10 + (*s++ - '0');
        v7[n++] = (float)(neg ? -v : v) / 1000.0f;
    }
    while (*s == ' ' || *s == '\t' || *s == ',' || *s == '\n' || *s == '\r')
        s++;
    if (*s || n < 6 || (n == 7 && !lift))
        return false;
    for (int i = 0; i < 6; i++)
        out[i] = v7[i];
    if (n == 7)
        *lift = v7[6];
    return true;
}

/* ---- the ENB-style config (/data/viceFx/ps5-cargloss.ini): [GENERAL] Mode=0..3, then [GLOSS] / [VERYGLOSSY] /
 * [MIRROR] with the seven numbers below as plain decimals. ';' or '#' starts a comment; names in any case, '_' and
 * spaces in section names ignored. A key not given keeps the preset's number; unknown keys and lines that do not read
 * are counted and skipped, the rest still applies. ---- */
inline constexpr const char *CG_INI_KEYS[7] = {"Amount",        "SmoothnessTarget", "F0Floor",  "Metalness",
                                               "SmoothnessLow", "SmoothnessHigh",   "MatteLift"};
inline constexpr const char *CG_INI_SECTIONS[4] = {"GENERAL", "GLOSS", "VERYGLOSSY", "MIRROR"};
struct cg_ini
{
    int mode;           /* [GENERAL] Mode, -1 when not given */
    float v[4][7];      /* [mode 1..3][key] */
    uint8_t has[4];     /* bit k: key k given for that mode */
    uint32_t unknown;   /* keys (or sections) we do not know */
    uint32_t bad;       /* lines that do not read, values out of reach (Mode 7) */
    uint32_t first_bad; /* the first such line's number (1-based), 0: none */
};
static inline char cg_up(char ch) { return (ch >= 'a' && ch <= 'z') ? (char)(ch - 32) : ch; }
/* [a, b) equals name, case and (for sections) '_' / ' ' ignored */
static inline bool cg_ini_eq(const char *a, const char *b, const char *name, bool section)
{
    for (; a < b; a++)
    {
        if (section && (*a == '_' || *a == ' ' || *a == '\t'))
            continue;
        if (!*name || cg_up(*a) != cg_up(*name))
            return false;
        name++;
    }
    return !*name;
}
/* a plain decimal filling [a, b) exactly: [-+]digits[.digits] or .digits */
static inline bool cg_ini_num(const char *a, const char *b, float *out)
{
    bool neg = false;
    if (a < b && (*a == '-' || *a == '+'))
        neg = *a++ == '-';
    uint64_t m = 0; /* every digit, then one division: "0.985" = 985 / 1000, the float nearest */
    int digits = 0, frac = 0;
    for (; a < b && *a >= '0' && *a <= '9'; a++, digits++)
        m = m * 10u + (uint64_t)(*a - '0');
    if (a < b && *a == '.')
        for (a++; a < b && *a >= '0' && *a <= '9'; a++, digits++, frac++)
            m = m * 10u + (uint64_t)(*a - '0');
    if (a != b || digits == 0 || digits > 12)
        return false;
    double p = 1.0;
    for (int i = 0; i < frac; i++)
        p *= 10.0;
    const double v = (double)m / p;
    *out = (float)(neg ? -v : v);
    return true;
}
static inline void cg_parse_ini(const char *s, size_t n, cg_ini *ini)
{
    memset(ini, 0, sizeof(*ini));
    ini->mode = -1;
    int sec = -2; /* -2: before any section, -1: one we do not know */
    uint32_t line = 0;
    const char *const end = s + n;
    while (s < end && *s)
    {
        line++;
        const char *e = s;
        while (e < end && *e && *e != '\n')
            e++;
        const char *next = e < end && *e == '\n' ? e + 1 : e;
        const char *a = s, *b = e;
        for (const char *q = a; q < b; q++)
            if (*q == ';' || *q == '#')
            {
                b = q;
                break;
            }
        while (a < b && (*a == ' ' || *a == '\t' || *a == '\r'))
            a++;
        while (b > a && (b[-1] == ' ' || b[-1] == '\t' || b[-1] == '\r'))
            b--;
        bool bad = false;
        if (a == b)
            ;
        else if (*a == '[')
        {
            if (b[-1] != ']')
                bad = true;
            else
            {
                sec = -1;
                for (int i = 0; i < 4; i++)
                    if (cg_ini_eq(a + 1, b - 1, CG_INI_SECTIONS[i], true))
                        sec = i;
                if (sec < 0)
                    ini->unknown++;
            }
        }
        else
        {
            const char *eq = a;
            while (eq < b && *eq != '=')
                eq++;
            const char *ke = eq, *vb = eq + 1;
            while (ke > a && (ke[-1] == ' ' || ke[-1] == '\t'))
                ke--;
            while (vb < b && (*vb == ' ' || *vb == '\t'))
                vb++;
            float v = 0.0f;
            if (eq == b || ke == a || !cg_ini_num(vb, b, &v))
                bad = true;
            else if (sec == 0 && cg_ini_eq(a, ke, "Mode", false))
            {
                if (v >= 0.0f && v <= 3.0f && v == (float)(int)v)
                    ini->mode = (int)v;
                else
                    bad = true;
            }
            else if (sec >= 1)
            {
                int k = -1;
                for (int i = 0; i < 7; i++)
                    if (cg_ini_eq(a, ke, CG_INI_KEYS[i], false))
                        k = i;
                if (k < 0)
                    ini->unknown++;
                else
                    ini->v[sec][k] = v, ini->has[sec] |= (uint8_t)(1u << k);
            }
            else
                ini->unknown++; /* a key before any section, in [GENERAL] other than Mode, or in a section we do not know */
        }
        if (bad && !ini->bad++)
            ini->first_bad = line;
        s = next;
    }
}
/* the numbers a mode runs with: its preset, each key the ini gives over it; *lift 0 unless given (ini nullptr: preset) */
static inline void cg_ini_numbers(const cg_ini *ini, int mode, float out[6], float *lift)
{
    const int m = mode < 1 ? 1 : mode > 3 ? 3 : mode;
    for (int k = 0; k < 6; k++)
        out[k] = CG_PRESETS[m][k];
    *lift = 0.0f;
    if (!ini)
        return;
    const float span = out[5] - out[4];
    for (int k = 0; k < 7; k++)
        if (ini->has[m] & (1u << k))
            (k < 6 ? out[k] : *lift) = ini->v[m][k];
    if ((ini->has[m] & 0x30u) == 0x10u) /* SmoothnessLow without SmoothnessHigh: the PC's Reach - the mode's span kept */
        out[5] = out[4] + span;
}

/* ---- the menu's five rows (O9; the PC's Knob::CarGlossAmount / Smoothness / Fresnel / Metal / Reach, car_gloss.rs
 * constants_for): amount, to, floor, metal, low in thousandths, -1 = as the mode. Each row not -1 takes the place of
 * the number it names; Reach (low) keeps the span high - low as it stood. True when any row applied. ---- */
static inline bool cg_rows_apply(float p[6], const int rows[5])
{
    const float span = p[5] - p[4];
    bool any = false;
    for (int k = 0; k < 5; k++)
        if (rows[k] >= 0)
            p[k] = (float)(rows[k] > 1000 ? 1000 : rows[k]) / 1000.0f, any = true;
    if (rows[4] >= 0)
        p[5] = p[4] + span;
    return any;
}
/* the rows file (/data/viceFx/ps5-cargloss-rows, the menu's): five integers, e.g. "-1 940 -1 400 300"; below 0 is -1,
 * above 1000 is 1000. Anything else (fewer, more, text): false and all -1 */
static inline bool cg_parse_rows(const char *s, int out[5])
{
    int v[5];
    int n = 0;
    while (*s)
    {
        while (*s == ' ' || *s == '\t' || *s == '\n' || *s == '\r')
            s++;
        if (!*s)
            break;
        const bool neg = *s == '-';
        if (neg)
            s++;
        if (*s < '0' || *s > '9' || n == 5)
            n = -1;
        long x = 0;
        int d = 0;
        for (; *s >= '0' && *s <= '9'; s++, d++)
            if (d < 7)
                x = x * 10 + (*s - '0');
        if (n < 0 || (*s && *s != ' ' && *s != '\t' && *s != '\n' && *s != '\r'))
        {
            n = -1;
            break;
        }
        v[n++] = neg ? -1 : (x > 1000 ? 1000 : (int)x);
    }
    for (int k = 0; k < 5; k++)
        out[k] = n == 5 ? v[k] : -1;
    return n == 5;
}
/* the numbers a mode runs with, and where they came from: the params file (six + its lift) wins; else the ini's section
 * over the preset, then the rows over that ("As the mode" = the mode as the ini has it; MatteLift stays the ini's) */
enum
{
    CG_SRC_PRESET,
    CG_SRC_INI,
    CG_SRC_ROWS,
    CG_SRC_INI_ROWS,
    CG_SRC_PARAMS
};
inline constexpr const char *CG_SRC_NAME[5] = {"preset", "ini", "menu rows", "ini + menu rows", "params file"};
static inline int cg_numbers(const float *params, float params_lift, const cg_ini *ini, int mode, const int rows[5],
                             float out[6], float *lift)
{
    if (params)
    {
        for (int k = 0; k < 6; k++)
            out[k] = params[k];
        *lift = params_lift;
        return CG_SRC_PARAMS;
    }
    cg_ini_numbers(ini, mode, out, lift);
    const int m = mode < 1 ? 1 : mode > 3 ? 3 : mode;
    const bool from_ini = ini && ini->has[m];
    const bool r = rows && cg_rows_apply(out, rows);
    return r ? (from_ini ? CG_SRC_INI_ROWS : CG_SRC_ROWS) : from_ini ? CG_SRC_INI : CG_SRC_PRESET;
}

/* the Car preset row's pure part (cg_pick.h, the menu's too): its copy of the presets is these */
static_assert([] {
    for (int m = 0; m < 4; m++)
        for (int k = 0; k < 5; k++)
            if (CG_PRESET_X1000[m][k] != (int)(CG_PRESETS[m][k] * 1000.0f + 0.5f))
                return false;
    return true;
}(), "cg_pick.h's presets are CG_PRESETS");

/* ---- the program table (cargloss_tab.h, generated from the pack by notes-2's gen_cargloss_tab.py) ---- */
struct cg_prog
{
    uint64_t h_head; /* FNV-1a 64 of code[0, CG_HEAD) */
    uint64_t h_full; /* FNV-1a 64 of code[0, end), end = exp_off + n_exp * 8 + 4 (through s_endpgm) */
    uint32_t exp_off;
    uint16_t n_exp;
    uint16_t pad;
};
static constexpr uint32_t CG_HEAD = 0x400u;
static constexpr uint32_t cg_end(const cg_prog &p) { return p.exp_off + p.n_exp * 8u + 4u; }
static inline uint64_t cg_fnv(const uint8_t *p, size_t n)
{
    uint64_t h = 0xcbf29ce484222325ull;
    for (size_t i = 0; i < n; i++)
        h = (h ^ p[i]) * 0x100000001b3ull;
    return h;
}
/* the first entry with h_head (sorted table), or ntab */
static inline uint32_t cg_lookup_head(const cg_prog *tab, uint32_t ntab, uint64_t h)
{
    uint32_t lo = 0, hi = ntab;
    while (lo < hi)
    {
        const uint32_t m = lo + (hi - lo) / 2u;
        if (tab[m].h_head < h)
            lo = m + 1u;
        else
            hi = m;
    }
    return lo < ntab && tab[lo].h_head == h ? lo : ntab;
}

/* ---- the exp block and the copy ---- */
enum cg_why : uint8_t
{
    CG_OK = 0,
    CG_R_EXP_SHAPE,  /* not 5 / 6 exp mrt0.. compr in order, en 0xf on mrt0..2, s_endpgm after */
    CG_R_ALIAS,      /* a changed register also feeds another export field, or two of them are one */
    CG_R_SRC_HIGH,   /* an export source above v19 (our temporaries start at v20) */
    CG_R_VGPRS,      /* RSRC1 gives fewer than 36 VGPRs */
    CG_R_HI,         /* the copy's address is not under the table's PGM_HI */
    CG_R_ALIGN,      /* the copy's address not 256-aligned, or K's beyond 48 bits */
    CG_R_ROOM,       /* the buffer too small */
    CG_R_HASH,       /* the head matches a vehicle program, the code does not */
    CG_R_UNREADABLE, /* the code not readable */
    CG_R_NOT_RW,     /* the table not CPU read + write */
    CG_R_NO_RSRC1,   /* no RSRC1 record in the table */
    CG_R_NOMEM,      /* no arena room / allocation failed */
    CG_R_VERIFY,     /* the copy differs from the original after writing */
    CG_R_COUNT
};
inline constexpr const char *CG_WHY[CG_R_COUNT] = {
    "ok", "exp block shape", "alias", "source register > 19", "VGPRs", "HI differs", "alignment", "no room",
    "head matches, code differs", "code not readable", "table not writable", "no RSRC1 record", "no memory",
    "copy differs"};
static inline uint32_t cg_rd32(const uint8_t *p)
{
    uint32_t v;
    memcpy(&v, p, 4);
    return v;
}
struct cg_exp
{
    uint32_t n;
    uint32_t en[6];
    uint32_t src[6][2];
    cg_regs r;
};
/* the live exp block at exp_off: its shape and the five registers (CG_OK or the refusal) */
static inline cg_why cg_parse_exp(const uint8_t *code, uint32_t exp_off, uint32_t n_exp, cg_exp *e)
{
    if (n_exp != 5u && n_exp != 6u)
        return CG_R_EXP_SHAPE;
    e->n = n_exp;
    for (uint32_t k = 0; k < n_exp; k++)
    {
        const uint32_t w0 = cg_rd32(code + exp_off + 8u * k), w1 = cg_rd32(code + exp_off + 8u * k + 4u);
        if ((w0 >> 26) != 0x3eu || ((w0 >> 4) & 0x3fu) != k || !(w0 & (1u << 10)))
            return CG_R_EXP_SHAPE;
        e->en[k] = w0 & 0xfu;
        if (k <= 2u && e->en[k] != 0xfu)
            return CG_R_EXP_SHAPE;
        e->src[k][0] = w1 & 0xffu;
        e->src[k][1] = (w1 >> 8) & 0xffu;
    }
    if (cg_rd32(code + exp_off + 8u * n_exp) != CG_W_ENDPGM)
        return CG_R_EXP_SHAPE;
    e->r = {e->src[0][0], e->src[0][1], e->src[1][0], e->src[2][0], e->src[2][1]};
    const uint32_t five[5] = {e->r.a0, e->r.b0, e->r.a1, e->r.a2, e->r.b2};
    for (int i = 0; i < 5; i++)
        for (int j = i + 1; j < 5; j++)
            if (five[i] == five[j])
                return CG_R_ALIAS;
    for (uint32_t k = 0; k < n_exp; k++)
        for (uint32_t f = 0; f < 2u; f++)
        {
            if (!(e->en[k] & (f ? 0xcu : 0x3u)))
                continue;
            const uint32_t v = e->src[k][f];
            if (v > 19u)
                return CG_R_SRC_HIGH;
            const bool ours = (k == 0) || (k == 1 && f == 0) || (k == 2);
            if (ours)
                continue;
            for (int i = 0; i < 5; i++)
                if (v == five[i])
                    return CG_R_ALIAS;
        }
    return CG_OK;
}
static inline bool cg_vgprs_ok(uint32_t rsrc1) { return ((rsrc1 & 0x3fu) + 1u) * 4u >= 36u; }
static constexpr uint32_t CG_CODE_END_WORDS = 48u; /* 3 x 64 B, as llvm pads for the instruction prefetch */
static constexpr uint32_t cg_copy_bytes(const cg_prog &p, int stage)
{
    return (cg_end(p) + cg_block_bytes(stage) + CG_CODE_END_WORDS * 4u + 255u) & ~255u;
}
/* our copy of orig (the live code, already hashed equal to p) at dst (dst_addr: its GPU address): bytes written, or 0
 * with *why */
static inline uint32_t cg_build(const uint8_t *orig, const cg_prog &p, uint32_t rsrc1, uint32_t hi, uint64_t k_addr,
                                int stage, uint8_t *dst, uint64_t dst_addr, size_t cap, cg_exp *e, cg_why *why)
{
    *why = cg_parse_exp(orig, p.exp_off, p.n_exp, e);
    if (*why != CG_OK)
        return 0;
    if (!cg_vgprs_ok(rsrc1))
        return *why = CG_R_VGPRS, 0;
    if ((dst_addr & 255u) || k_addr >= (1ull << 48) || (k_addr & 31u))
        return *why = CG_R_ALIGN, 0;
    if ((dst_addr >> 40) != hi)
        return *why = CG_R_HI, 0;
    const uint32_t bytes = cg_copy_bytes(p, stage);
    if (cap < bytes)
        return *why = CG_R_ROOM, 0;
    memcpy(dst, orig, p.exp_off);
    uint32_t words[CG_PREAMBLE_BYTES / 4u + CG_VALU_COUNT];
    cg_out o = {words, 0, (uint32_t)(sizeof(words) / 4u), nullptr, 0, 0, false};
    cg_emit_block(&o, e->r, k_addr, stage);
    if (o.over || o.n * 4u != cg_block_bytes(stage))
        return *why = CG_R_ROOM, 0;
    memcpy(dst + p.exp_off, words, o.n * 4u);
    const uint32_t tail = p.exp_off + o.n * 4u;
    memcpy(dst + tail, orig + p.exp_off, p.n_exp * 8u + 4u);
    uint32_t at = tail + p.n_exp * 8u + 4u;
    for (uint32_t i = 0; i < CG_CODE_END_WORDS; i++, at += 4u)
        memcpy(dst + at, &CG_W_CODE_END, 4);
    memset(dst + at, 0, bytes - at);
    if (memcmp(dst, orig, p.exp_off) != 0 || memcmp(dst + tail, orig + p.exp_off, p.n_exp * 8u + 4u) != 0)
        return *why = CG_R_VERIFY, 0;
    return bytes;
}

/* ---- the seen-set and the queue: the status thread's walk -> the worker ----
 * The status thread alone writes the set; the worker asks for it to be cleared by moving `forget` on. */
static constexpr uint32_t CG_SEEN = 16384u, CG_QUEUE = 2048u;
struct cg_feed
{
    uint64_t seen[CG_SEEN];
    uint32_t nseen;
    uint32_t gen;               /* the worker's forget count applied */
    uint64_t q[CG_QUEUE];       /* table | nrec << 56 */
    uint32_t head, tail;        /* head: the status thread's, tail: the worker's */
    uint32_t calls, q_full, cleared;
};
static inline uint64_t *cg_seen_slot(cg_feed *f, uint64_t a, bool *found)
{
    uint64_t h = (a >> 3) * 0x9E3779B97F4A7C15ull;
    for (uint32_t probe = 0; probe < CG_SEEN; probe++)
    {
        uint64_t *const s = &f->seen[(h >> 50) & (CG_SEEN - 1u)];
        if (*s == a || *s == 0)
        {
            *found = *s == a;
            return s;
        }
        h += 0x9E3779B97F4A7C15ull;
    }
    *found = false;
    return nullptr;
}
static inline bool cg_q_push(cg_feed *f, uint64_t v)
{
    const uint32_t h = f->head, t = __atomic_load_n(&f->tail, __ATOMIC_ACQUIRE);
    if (h - t >= CG_QUEUE)
        return false;
    f->q[h % CG_QUEUE] = v;
    __atomic_store_n(&f->head, h + 1u, __ATOMIC_RELEASE);
    return true;
}
static inline bool cg_q_pop(cg_feed *f, uint64_t *v)
{
    const uint32_t t = f->tail, h = __atomic_load_n(&f->head, __ATOMIC_ACQUIRE);
    if (t == h)
        return false;
    *v = f->q[t % CG_QUEUE];
    __atomic_store_n(&f->tail, t + 1u, __ATOMIC_RELEASE);
    return true;
}
/* the status thread: a pixel-program table the walk met (forget: the worker's count) */
static inline void cg_feed_table(cg_feed *f, uint64_t table, uint32_t nrec, uint32_t forget)
{
    f->calls++;
    if (forget != f->gen || f->nseen >= CG_SEEN / 2u)
    {
        memset(f->seen, 0, sizeof(f->seen));
        f->nseen = 0;
        f->gen = forget;
        f->cleared++;
    }
    if (!table || table >= (1ull << 48))
        return;
    bool found = false;
    uint64_t *const s = cg_seen_slot(f, table, &found);
    if (found || !s)
        return;
    if (!cg_q_push(f, table | (uint64_t)(nrec > 255u ? 255u : nrec) << 56))
    {
        f->q_full++; /* not marked seen: the next walk hands it in again */
        return;
    }
    *s = table;
    f->nseen++;
}

/* ---- the tables: discovery and the switch (the worker) ---- */
static constexpr uint32_t CG_ARENA_CHUNK = 2u << 20, CG_ARENA_CHUNKS = 3u, CG_MAX_COPIES = 276u, /* one a table row (FABLE-COST-REVIEW-1219: never freed) */
                          CG_MAX_TABLES = 512u, CG_CODEMAP = 4096u, CG_K_ROOM = 0x100u,
                          CG_TAIL_ROOM = 0x100u; /* kept free at a chunk's end: the prefetch never runs off it */
struct cg_ops
{
    void *ctx;
    const uint8_t *(*read)(void *ctx, uint64_t a, uint64_t n); /* [a, a + n) CPU-readable in one mapping, or nullptr */
    uint32_t (*prot)(void *ctx, uint64_t a, uint64_t n);       /* that mapping's prot, 0 when not mapped */
    bool (*cas32)(void *ctx, uint64_t a, uint32_t expect, uint32_t val);
    void (*flush)(void *ctx, uint64_t a, uint64_t n);
    uint8_t *(*chunk)(void *ctx, uint32_t bytes, uint64_t *gpu, int32_t *arc, int32_t *mrc);
    void (*log)(void *ctx, const char *line);
};
enum cg_tstate : uint8_t
{
    CG_T_ORIG = 0,
    CG_T_OURS,
    CG_T_LOST,
    CG_T_UNREAD /* cg_table_now: not readable at this poll (kept, looked at again) */
};
struct cg_copy
{
    uint64_t addr;
    uint64_t code; /* the game's code it was made from */
    uint32_t bytes;
    uint16_t prog;
    uint8_t stage;
};
struct cg_table
{
    uint64_t addr, code;
    uint32_t w0, orig_lo, w2, hi, copy_lo;
    uint16_t copy;
    uint8_t state;
};
struct cg_code
{
    uint64_t code, h_head;
    int16_t prog; /* >= 0: the table's entry; -1 not a vehicle program; -2 refused */
};
struct cg_core
{
    cg_ops ops;
    const cg_prog *tab;
    uint32_t ntab;
    int stage;
    uint8_t *chunk_p[CG_ARENA_CHUNKS];
    uint64_t chunk_a[CG_ARENA_CHUNKS];
    uint32_t chunk_used[CG_ARENA_CHUNKS];
    uint32_t nchunks;
    bool nomem;
    uint64_t k_addr;
    cg_copy copies[CG_MAX_COPIES];
    uint32_t ncopies;
    cg_table tables[CG_MAX_TABLES];
    uint32_t ntables;
    cg_code codes[CG_CODEMAP];
    uint32_t ncodes;
    uint32_t forget; /* the seen-set clears asked for */
    struct
    {
        uint64_t code;
        uint32_t gen;
        int16_t prog;
        bool ok;
    } hashed[256]; /* the whole-code hashes of this poll: one per code address (siblings share heads) */
    uint32_t gen;  /* bumped at the end of cg_apply, once a poll */
    /* counters */
    uint32_t n_vehicle, n_other, n_refused, n_lost, n_said_switch, n_tables_full, n_said_refuse, n_foreign;
    uint64_t copy_bytes;
};
static inline void cg_log(cg_core *c, const char *fmt, ...)
{
    if (!c->ops.log)
        return;
    char b[320];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(b, sizeof(b), fmt, ap);
    va_end(ap);
    c->ops.log(c->ops.ctx, b);
}
static inline uint32_t cg_prog_id(const cg_core *c, int prog) { return (uint32_t)(c->tab[prog].h_full >> 32); }
/* the game's code at `code` is still program `prog`, whole (hashed once a poll per address) */
static inline bool cg_code_ok(cg_core *c, uint64_t code, int prog)
{
    auto &h = c->hashed[(code >> 8 ^ code >> 16) & 255u];
    if (h.gen == c->gen + 1u && h.code == code && h.prog == prog)
        return h.ok;
    const cg_prog &p = c->tab[prog];
    const uint8_t *const orig = c->ops.read(c->ops.ctx, code, cg_end(p));
    h = {code, c->gen + 1u, (int16_t)prog, orig && cg_fnv(orig, cg_end(p)) == p.h_full};
    return h.ok;
}
/* the first chunk (K at its start): false when the allocation failed (logged) */
static inline bool cg_arm(cg_core *c)
{
    if (c->nchunks)
        return true;
    if (c->nomem)
        return false;
    int32_t arc = -1, mrc = -1;
    uint64_t a = 0;
    uint8_t *const p = c->ops.chunk(c->ops.ctx, CG_ARENA_CHUNK, &a, &arc, &mrc);
    if (!p || (a & 255u) || a >= (1ull << 40))
    {
        c->nomem = true;
        cg_log(c, "arm FAILED: chunk alloc rc 0x%08x map rc 0x%08x at 0x%llx - the mode stays Off", (unsigned)arc,
               (unsigned)mrc, (unsigned long long)a);
        return false;
    }
    memset(p, 0, CG_ARENA_CHUNK);
    c->chunk_p[0] = p, c->chunk_a[0] = a, c->chunk_used[0] = CG_K_ROOM, c->nchunks = 1;
    c->k_addr = a;
    cg_log(c, "armed: chunk 0x%llx (alloc rc 0x%08x, map rc 0x%08x), K 0x%llx, stage %d", (unsigned long long)a,
           (unsigned)arc, (unsigned)mrc, (unsigned long long)a, c->stage);
    return true;
}
/* K's words for a mode (own: the params file's six numbers or nullptr) */
static inline void cg_write_k(cg_core *c, int mode, const float *own, float lift = 0.0f)
{
    if (!c->nchunks)
        return;
    uint32_t k[8];
    cg_k_words(mode, own, k, lift);
    for (int i = 0; i < 8; i++)
        __atomic_store_n((uint32_t *)(c->chunk_p[0] + 4 * i), k[i], __ATOMIC_RELAXED);
    c->ops.flush(c->ops.ctx, c->k_addr, 32);
}
/* room for `bytes` in the arena: its CPU pointer and address, or nullptr */
static inline uint8_t *cg_room(cg_core *c, uint32_t bytes, uint64_t *addr)
{
    if (bytes > CG_ARENA_CHUNK - CG_K_ROOM - CG_TAIL_ROOM)
        return nullptr;
    for (uint32_t i = 0; i < c->nchunks; i++)
        if (c->chunk_used[i] + bytes <= CG_ARENA_CHUNK - CG_TAIL_ROOM)
        {
            uint8_t *const p = c->chunk_p[i] + c->chunk_used[i];
            *addr = c->chunk_a[i] + c->chunk_used[i];
            c->chunk_used[i] += bytes;
            return p;
        }
    if (c->nchunks >= CG_ARENA_CHUNKS || c->nomem)
        return nullptr;
    int32_t arc = -1, mrc = -1;
    uint64_t a = 0;
    uint8_t *const p = c->ops.chunk(c->ops.ctx, CG_ARENA_CHUNK, &a, &arc, &mrc);
    if (!p || (a & 255u) || a >= (1ull << 40))
    {
        c->nomem = true;
        cg_log(c, "chunk %u FAILED: alloc rc 0x%08x map rc 0x%08x - no more copies", c->nchunks, (unsigned)arc,
               (unsigned)mrc);
        return nullptr;
    }
    memset(p, 0, CG_ARENA_CHUNK);
    const uint32_t i = c->nchunks++;
    c->chunk_p[i] = p, c->chunk_a[i] = a, c->chunk_used[i] = CG_K_ROOM;
    cg_log(c, "chunk %u: 0x%llx", i, (unsigned long long)a);
    return cg_room(c, bytes, addr);
}
static inline void cg_refuse(cg_core *c, cg_why why, uint64_t table, uint64_t code)
{
    c->n_refused++;
    if (c->n_said_refuse++ < 64u)
        cg_log(c, "refuse %s: table 0x%llx code 0x%llx", CG_WHY[why], (unsigned long long)table,
               (unsigned long long)code);
}
/* the code map's slot for a code address (cleared when full) */
static inline cg_code *cg_code_slot(cg_core *c, uint64_t code, bool *found)
{
    if (c->ncodes >= CG_CODEMAP / 2u)
    {
        memset(c->codes, 0, sizeof(c->codes));
        c->ncodes = 0;
    }
    uint64_t h = (code >> 8) * 0x9E3779B97F4A7C15ull;
    for (uint32_t probe = 0; probe < CG_CODEMAP; probe++)
    {
        cg_code *const s = &c->codes[(h >> 52) & (CG_CODEMAP - 1u)];
        if (s->code == code || s->code == 0)
        {
            *found = s->code == code;
            return s;
        }
        h += 0x9E3779B97F4A7C15ull;
    }
    *found = false;
    return nullptr;
}
/* which vehicle program the code at `code` is: its entry, -1 (none), -2 (refused, logged once per address) */
static inline int cg_verdict(cg_core *c, uint64_t table, uint64_t code)
{
    const uint8_t *const head = c->ops.read(c->ops.ctx, code, CG_HEAD);
    bool found = false;
    cg_code *const s = cg_code_slot(c, code, &found);
    if (!head)
    {
        if (s && !found)
        {
            *s = {code, 0, -2};
            c->ncodes++;
            cg_refuse(c, CG_R_UNREADABLE, table, code);
        }
        return -2;
    }
    const uint64_t hh = cg_fnv(head, CG_HEAD);
    if (s && found && s->h_head == hh)
        return s->prog;
    int prog = -1;
    const uint32_t first = cg_lookup_head(c->tab, c->ntab, hh);
    if (first < c->ntab)
    {
        prog = -2;
        for (uint32_t i = first; i < c->ntab && c->tab[i].h_head == hh; i++)
        {
            const uint32_t end = cg_end(c->tab[i]);
            const uint8_t *const p = c->ops.read(c->ops.ctx, code, end);
            if (p && cg_fnv(p, end) == c->tab[i].h_full)
            {
                prog = (int)i;
                break;
            }
        }
        if (prog == -2)
            cg_refuse(c, CG_R_HASH, table, code);
    }
    if (prog >= 0)
        c->n_vehicle++;
    else if (prog == -1)
        c->n_other++;
    if (s)
    {
        if (!found)
            c->ncodes++;
        *s = {code, hh, (int16_t)prog};
    }
    return prog;
}
/* the copy of a program at the current stage (built when there is none): its index, or -1 */
static inline int cg_copy_for(cg_core *c, int prog, uint64_t table, uint64_t code, uint32_t rsrc1, uint32_t hi)
{
    for (uint32_t i = 0; i < c->ncopies; i++)
        if (c->copies[i].prog == prog && c->copies[i].stage == c->stage)
        {
            if ((c->copies[i].addr >> 40) != hi)
                return cg_refuse(c, CG_R_HI, table, code), -1;
            return (int)i;
        }
    const cg_prog &p = c->tab[prog];
    if (c->ncopies >= CG_MAX_COPIES)
        return cg_refuse(c, CG_R_NOMEM, table, code), -1;
    const uint8_t *const orig = c->ops.read(c->ops.ctx, code, cg_end(p));
    if (!orig)
        return cg_refuse(c, CG_R_UNREADABLE, table, code), -1;
    const uint32_t need = cg_copy_bytes(p, c->stage);
    uint64_t a = 0;
    uint8_t *const dst = cg_room(c, need, &a);
    if (!dst)
        return cg_refuse(c, CG_R_NOMEM, table, code), -1;
    cg_exp e;
    cg_why why = CG_OK;
    const uint32_t bytes = cg_build(orig, p, rsrc1, hi, c->k_addr, c->stage, dst, a, need, &e, &why);
    if (!bytes)
        return cg_refuse(c, why, table, code), -1; /* the room stays used: small, rare */
    c->ops.flush(c->ops.ctx, a, bytes);
    cg_copy &k = c->copies[c->ncopies];
    k = {a, code, bytes, (uint16_t)prog, (uint8_t)c->stage};
    c->copy_bytes += bytes;
    cg_log(c, "program %08x: code 0x%llx, exp +0x%x x%u, regs A0 v%u B0 v%u A1 v%u A2 v%u B2 v%u, RSRC1 0x%x, copy 0x%llx "
              "(%u B, stage %d)",
           cg_prog_id(c, prog), (unsigned long long)code, p.exp_off, p.n_exp, e.r.a0, e.r.b0, e.r.a1, e.r.a2, e.r.b2,
           rsrc1, (unsigned long long)a, bytes, c->stage);
    return (int)c->ncopies++;
}
/* switch one ORIG table to ours (rehash: check first that the game's code is still the program's): true when switched */
static inline bool cg_to_ours(cg_core *c, cg_table *t, bool rehash)
{
    const cg_copy &k = c->copies[t->copy];
    if (rehash && !cg_code_ok(c, t->code, k.prog)) /* the game may have put another program there since */
        return false;
    if ((c->ops.prot(c->ops.ctx, t->addr, 16) & 3u) != 3u)
        return false;
    if (!c->ops.cas32(c->ops.ctx, t->addr + 4u, t->orig_lo, t->copy_lo))
        return false;
    c->ops.flush(c->ops.ctx, t->addr, 16);
    t->state = CG_T_OURS;
    if (c->n_said_switch++ < 16u)
        cg_log(c, "table 0x%llx: 0x%08x -> 0x%08x (ours, program %08x)", (unsigned long long)t->addr, t->orig_lo,
               t->copy_lo, cg_prog_id(c, k.prog));
    return true;
}
/* back to the game's value: 1 done, 0 the table not writable now (kept, tried again), -1 its value changed */
static inline int cg_to_orig(cg_core *c, cg_table *t)
{
    if ((c->ops.prot(c->ops.ctx, t->addr, 16) & 3u) != 3u) /* a locked cmpxchg needs write access even when it fails */
        return 0;
    if (!c->ops.cas32(c->ops.ctx, t->addr + 4u, t->copy_lo, t->orig_lo))
        return -1;
    c->ops.flush(c->ops.ctx, t->addr, 16);
    t->state = CG_T_ORIG;
    return 1;
}
/* what the table holds now: ORIG, OURS, UNREAD (not readable now), or LOST (anything else) */
static inline int cg_table_now(cg_core *c, const cg_table *t)
{
    const uint8_t *const p = c->ops.read(c->ops.ctx, t->addr, 16);
    if (!p)
        return CG_T_UNREAD;
    const uint32_t w0 = cg_rd32(p), lo = cg_rd32(p + 4), w2 = cg_rd32(p + 8), hi = cg_rd32(p + 12);
    if (w0 != t->w0 || w2 != t->w2 || hi != t->hi)
        return CG_T_LOST;
    return lo == t->orig_lo ? CG_T_ORIG : lo == t->copy_lo ? CG_T_OURS : CG_T_LOST;
}
static inline void cg_drop_table(cg_core *c, uint32_t i, const char *what)
{
    const cg_table &t = c->tables[i];
    c->n_lost++;
    if (c->n_lost <= 32u)
    {
        const uint8_t *const p = c->ops.read(c->ops.ctx, t.addr, 16);
        cg_log(c, "lost (%s): table 0x%llx expected {0x%x, 0x%08x|0x%08x, 0x%x, 0x%x} found {%s0x%x, 0x%08x, 0x%x, 0x%x}",
               what, (unsigned long long)t.addr, t.w0, t.orig_lo, t.copy_lo, t.w2, t.hi, p ? "" : "unreadable ",
               p ? cg_rd32(p) : 0u, p ? cg_rd32(p + 4) : 0u, p ? cg_rd32(p + 8) : 0u, p ? cg_rd32(p + 12) : 0u);
    }
    c->tables[i] = c->tables[--c->ntables];
    c->forget++; /* the walk hands every table in again: this one is judged afresh */
}
/* a table the walk handed in (nrec: its records): classified, and switched to ours when `on` */
static inline void cg_take_table(cg_core *c, uint64_t table, uint32_t nrec, bool on)
{
    for (uint32_t i = 0; i < c->ntables; i++)
        if (c->tables[i].addr == table)
            return;
    if (nrec < 2u || nrec > 32u)
        nrec = 6u;
    const uint8_t *const t = c->ops.read(c->ops.ctx, table, nrec * 8u);
    if (!t || (cg_rd32(t) & 0xffffu) != 8u || (cg_rd32(t + 8) & 0xffffu) != 9u)
        return;
    const uint32_t lo = cg_rd32(t + 4), hi = cg_rd32(t + 12);
    const uint64_t code = (uint64_t)lo << 8 | (uint64_t)hi << 40;
    for (uint32_t i = 0; i < c->nchunks; i++)
        if (code - c->chunk_a[i] < CG_ARENA_CHUNK)
        {
            /* not one we switched (those are in c->tables): the game copied or moved one. Taken on as ours, so that Off
             * puts it back, when it names one of our copies whose game code is still the program's; else left alone */
            for (uint32_t j = 0; j < c->ncopies; j++)
                if (c->copies[j].addr == code)
                {
                    const cg_copy &k = c->copies[j];
                    if (cg_code_ok(c, k.code, k.prog) && (k.code >> 40) == hi &&
                        c->ntables < CG_MAX_TABLES && (c->ops.prot(c->ops.ctx, table, nrec * 8u) & 3u) == 3u)
                    {
                        c->tables[c->ntables++] = {table, k.code, cg_rd32(t), (uint32_t)(k.code >> 8), cg_rd32(t + 8), hi,
                                                   lo, (uint16_t)j, (uint8_t)CG_T_OURS};
                        c->n_foreign++;
                        if (c->n_foreign <= 8u)
                            cg_log(c, "table 0x%llx points at our copy 0x%llx: taken on (back to 0x%08x at Off)",
                                   (unsigned long long)table, (unsigned long long)code, (uint32_t)(k.code >> 8));
                        return;
                    }
                    break;
                }
            if (c->n_foreign++ < 8u)
                cg_log(c, "table 0x%llx points into our arena at 0x%llx, not a copy we can name: left alone",
                       (unsigned long long)table, (unsigned long long)code);
            return;
        }
    const int prog = cg_verdict(c, table, code);
    if (prog < 0)
        return;
    bool has_rs1 = false;
    uint32_t rsrc1 = 0;
    for (uint32_t r = 2; r < nrec; r++)
        if ((cg_rd32(t + 8u * r) & 0xffffu) == 0xau)
        {
            rsrc1 = cg_rd32(t + 8u * r + 4u), has_rs1 = true;
            break;
        }
    if (!has_rs1)
        return cg_refuse(c, CG_R_NO_RSRC1, table, code);
    if (!cg_vgprs_ok(rsrc1))
        return cg_refuse(c, CG_R_VGPRS, table, code);
    if ((c->ops.prot(c->ops.ctx, table, nrec * 8u) & 3u) != 3u)
        return cg_refuse(c, CG_R_NOT_RW, table, code);
    if (c->ntables >= CG_MAX_TABLES)
    {
        c->n_tables_full++;
        return;
    }
    if (!cg_code_ok(c, code, prog)) /* the whole code, now: a cached verdict only matched the head */
        return cg_refuse(c, CG_R_HASH, table, code);
    const int k = cg_copy_for(c, prog, table, code, rsrc1, hi);
    if (k < 0)
        return;
    cg_table &e = c->tables[c->ntables++];
    e = {table, code, cg_rd32(t), lo, cg_rd32(t + 8), hi, (uint32_t)(c->copies[k].addr >> 8), (uint16_t)k,
         (uint8_t)CG_T_ORIG};
    if (on && !cg_to_ours(c, &e, false))
    {
        c->ntables--; /* not forgotten: found again only when the game changes some table */
        c->n_lost++;
        if (c->n_lost <= 32u)
            cg_log(c, "not switched: table 0x%llx code 0x%llx (table prot or its value changed)",
                   (unsigned long long)table, (unsigned long long)code);
    }
}
struct cg_apply_out
{
    uint32_t switched, verified, lost, waiting; /* waiting: not readable / writable at this poll, kept */
};
/* every known table to the wanted state, each checked first; nothing is written to a table that does not hold exactly
 * the value expected */
static inline cg_apply_out cg_apply(cg_core *c, bool ours)
{
    cg_apply_out o = {0, 0, 0, 0};
    for (uint32_t i = c->ntables; i-- > 0;)
    {
        cg_table *const t = &c->tables[i];
        const int now = cg_table_now(c, t);
        if (now == CG_T_UNREAD)
        {
            o.waiting++;
            continue;
        }
        if (now != t->state)
        {
            cg_drop_table(c, i, now == CG_T_LOST ? "changed" : "state");
            o.lost++;
            continue;
        }
        if (ours && t->state == CG_T_ORIG)
        {
            if (!cg_to_ours(c, t, true))
            {
                cg_drop_table(c, i, "switch on");
                o.lost++;
                continue;
            }
            o.switched++;
        }
        else if (!ours && t->state == CG_T_OURS)
        {
            const int r = cg_to_orig(c, t);
            if (r == 0)
            {
                o.waiting++;
                continue;
            }
            if (r < 0)
            {
                cg_drop_table(c, i, "switch off");
                o.lost++;
                continue;
            }
            o.switched++;
        }
        const int after = cg_table_now(c, t);
        if (after == (ours ? CG_T_OURS : CG_T_ORIG))
            o.verified++;
        else if (after == CG_T_UNREAD)
            o.waiting++;
        else
        {
            cg_drop_table(c, i, "verify");
            o.lost++;
        }
    }
    c->gen++; /* the next poll hashes afresh */
    return o;
}
/* the stage changed (only while Off): every table forgotten, found again with copies of the new stage */
static inline void cg_set_stage(cg_core *c, int stage)
{
    if (stage < 1 || stage > 3 || stage == c->stage)
        return;
    for (uint32_t i = 0; i < c->ntables; i++)
        if (c->tables[i].state != CG_T_ORIG)
            return; /* not while any is ours */
    cg_log(c, "stage %d -> %d (%u tables forgotten)", c->stage, stage, c->ntables);
    c->stage = stage;
    c->ntables = 0;
    c->forget++;
}

/* ---- the worker's state and the walk's feed: one block of our own memory made at the first arm, not static (the
 * crash hunt 12-18: the FG ON launch crash follows the module's loaded size, and these ~270 KB counted in every
 * launch, the mode Off included). Until then only cg_pre: the stage file's stage and the forgets it asked for. ---- */
struct cg_state
{
    cg_core core;
    cg_feed feed;
};
static constexpr uint32_t CG_STATE_PAGE = 0x10000u;
static constexpr uint32_t CG_STATE_BYTES =
    (uint32_t)((sizeof(cg_state) + CG_STATE_PAGE - 1u) & ~(size_t)(CG_STATE_PAGE - 1u));
struct cg_pre
{
    int stage;       /* 3 until the stage file says otherwise */
    uint32_t forget; /* as cg_set_stage counts them */
};
/* cg_set_stage's rule with no state yet (no tables): true when it changed (the caller logs it) */
static inline bool cg_pre_stage(cg_pre *p, int stage)
{
    if (stage < 1 || stage > 3 || stage == p->stage)
        return false;
    p->stage = stage;
    p->forget++;
    return true;
}
/* the state in fresh memory (any bytes in it), as the static one stood at the first arm */
static inline cg_state *cg_state_init(void *mem, const cg_ops &ops, const cg_prog *tab, uint32_t ntab, const cg_pre &pre)
{
    cg_state *const s = (cg_state *)mem;
    memset(s, 0, sizeof(*s));
    s->core.ops = ops;
    s->core.tab = tab;
    s->core.ntab = ntab;
    s->core.stage = pre.stage;
    s->core.forget = pre.forget;
    return s;
}

/* ---- controls ---- */
/* R3 + D-pad Up, no other direction, no L3: true on the read that completes it, not while the menu is open */
static constexpr uint32_t CG_PAD_R3 = 0x4u, CG_PAD_L3 = 0x2u, CG_PAD_UP = 0x10u, CG_PAD_DIRS = 0xf0u;
static inline bool cg_chord_step(uint32_t b, bool menu, bool *held)
{
    const bool on = (b & (CG_PAD_R3 | CG_PAD_L3 | CG_PAD_DIRS)) == (CG_PAD_R3 | CG_PAD_UP);
    const bool step = on && !*held && !menu;
    *held = on;
    return step;
}
/* the buttons the game must not see on this read: D-pad Up while R3 is held (Up alone opens the game's phone, so the
 * chord would open it too, rc1 on the console 12-18); none while our menu is open (it masks everything itself) */
static inline uint32_t cg_pad_hide(uint32_t b, bool menu) { return (!menu && (b & CG_PAD_R3)) ? CG_PAD_UP : 0u; }
/* the mode file: v = its digit (-1: no file); a mode to apply when it appears or its digit changes, else -1 */
static inline int cg_mode_file_edge(int v, int *last)
{
    const int was = *last;
    *last = v;
    return (v >= 0 && v <= 3 && v != was) ? v : -1;
}
