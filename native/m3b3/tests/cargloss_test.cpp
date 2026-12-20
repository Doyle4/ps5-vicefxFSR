/* cargloss_test.cpp - host test of cargloss.h (route C of the glossy cars; design notes-2/cargloss/FABLE-ROUTEC-DESIGN.md):
 * the encoder against llvm-mc-18's words, the gloss block run by a small interpreter against the PC's math, the exp block
 * parser and its refusals, the copy builder, the lookup by hash, the seen-set and queue, the tables' switch state machine
 * on made-up memory, the chord, the mode file and the params text. No game bytes: every program here is made up.
 *   bash native/m3b3/tests/run_cargloss_test.sh
 * --asm F --bin F: also write the stage-3 block as assembly text and as words (the runner assembles the text with
 * llvm-mc-18 and hands its listing back with --llvm F). */
#include "../cargloss.h"
#include "cargloss_isa.h"
#include <map>
#include <string>
#include <vector>

static int g_checks = 0, g_failed = 0;
#define CHECK(c, what)                                                                                                 \
    do                                                                                                                 \
    {                                                                                                                  \
        g_checks++;                                                                                                    \
        if (!(c))                                                                                                      \
        {                                                                                                              \
            g_failed++;                                                                                                \
            printf("FAILED line %d: %s\n", __LINE__, what);                                                            \
        }                                                                                                              \
    } while (0)

/* ---- 1. the encoder ---- */
static void test_encoder()
{
    CHECK(cg_vop2(CG_OP_CNDMASK, 5, cg_v(5), 23) == 0x020a2f05u, "v_cndmask_b32 v5, v5, v23, vcc");
    CHECK(cg_vop2(CG_OP_ADD, 22, cg_s(7), 22) == 0x062c2c07u, "v_add_f32 v22, s7, v22");
    CHECK(cg_vop2(CG_OP_SUB, 23, cg_s(1), 20) == 0x082e2801u, "v_sub_f32 v23, s1, v20");
    CHECK(cg_vop2(CG_OP_SUBREV, 21, cg_s(4), 20) == 0x0a2a2804u, "v_subrev_f32 v21, s4, v20");
    CHECK(cg_vop2(CG_OP_MUL, 21, cg_s(5), 21) == 0x102a2a05u, "v_mul_f32 v21, s5, v21");
    CHECK(cg_vop2(CG_OP_MIN, 21, CG_C1F, 21) == 0x1e2a2af2u, "v_min_f32 v21, 1.0, v21");
    CHECK(cg_vop2(CG_OP_MAX, 21, CG_C0, 21) == 0x202a2a80u, "v_max_f32 v21, 0, v21");
    CHECK(cg_vop2(CG_OP_LSHRREV, 27, CG_C16, 3) == 0x2c360690u, "v_lshrrev_b32 v27, 16, v3");
    CHECK(cg_vop2(CG_OP_AND, 29, cg_s(6), 5) == 0x363a0a06u, "v_and_b32 v29, s6, v5");
    CHECK(cg_vop2(CG_OP_XOR, 29, cg_v(23), 5) == 0x3a3a0b17u, "v_xor_b32 v29, v23, v5");
    CHECK(cg_vop2(CG_OP_PKRTZ, 23, cg_v(23), 23) == 0x5e2e2f17u, "v_cvt_pkrtz_f16_f32 v23, v23, v23");
    CHECK(cg_vop1(CG_OP_CVT_F32_F16, 20, cg_v(5)) == 0x7e281705u, "v_cvt_f32_f16 v20, v5");
    CHECK(cg_vop1(CG_OP_SQRT, 31, cg_v(29)) == 0x7e3e671du, "v_sqrt_f32 v31, v29");
    CHECK(cg_vopc(CG_OP_CMP_LT, CG_C0, 22) == 0x7c022c80u, "v_cmp_lt_f32 vcc, 0, v22");
    CHECK(cg_vop2(CG_OP_MUL, 22, CG_CM2F, 21) == 0x102c2af5u, "v_mul_f32 v22, -2.0, v21");
    CHECK(cg_vop2(CG_OP_SUB, 30, CG_C2F, 29) == 0x083c3af4u, "v_sub_f32 v30, 2.0, v29");
    CHECK(cg_s_mov_lit(8) == 0xbe8803ffu && cg_s_mov_lit(9) == 0xbe8903ffu, "s_mov_b32 s8 / s9, literal");
    CHECK(cg_vop2(CG_OP_PKRTZ, 0, cg_v(1), 2) == 0x5e000501u, "v_cvt_pkrtz_f16_f32 v0, v1, v2 (progscan's vector)");
    CHECK(cg_vop1(CG_OP_CVT_F32_F16, 0, cg_v(1)) == 0x7e001701u, "v_cvt_f32_f16 v0, v1 (progscan's vector)");
    /* the block's size per stage */
    uint32_t w[256];
    for (int st = 1; st <= 3; st++)
    {
        cg_out o = {w, 0, 256, nullptr, 0, 0, false};
        cg_emit_block(&o, {0, 1, 2, 4, 5}, 0x234567800ull, st);
        CHECK(!o.over && o.n * 4u == cg_block_bytes(st), "block size per stage");
    }
    CHECK(cg_block_bytes(3) == 424u && cg_block_bytes(2) == 32u && cg_block_bytes(1) == 0u, "424 / 32 / 0 bytes");
}

/* ---- 2. the block's math ---- */
struct kmem
{
    uint64_t a;
    uint32_t w[8];
};
static const uint32_t *kmem_read(void *ctx, uint64_t a, uint32_t n)
{
    kmem *const k = (kmem *)ctx;
    return (a == k->a && n == 8u) ? k->w : nullptr;
}
static float h(uint32_t v, int hi) { return isa_h2f((uint16_t)(hi ? v >> 16 : v)); }
static uint32_t pk(float lo, float hi) { return (uint32_t)isa_f2h_rtz(lo) | (uint32_t)isa_f2h_rtz(hi) << 16; }
struct gb_in
{
    float alb[3], s, e[3];
    uint16_t alpha, s_y, e_w; /* the halves the block must keep */
};
struct gb_out
{
    uint32_t a0, b0, a1, a2, b2;
};
static const cg_regs R = {3, 7, 1, 12, 19};
static bool run_block(int mode, const float *own, const gb_in &in, gb_out *out, uint32_t *v_before = nullptr)
{
    static uint32_t w[256];
    cg_out o = {w, 0, 256, nullptr, 0, 0, false};
    kmem k;
    k.a = 0x2001234500ull;
    cg_k_words(mode, own, k.w);
    cg_emit_block(&o, R, k.a, 3);
    isa_lane l;
    memset(&l, 0, sizeof(l));
    for (int i = 0; i < 256; i++)
        l.v[i] = 0xdead0000u + (uint32_t)i;
    l.mem = kmem_read;
    l.ctx = &k;
    l.v[R.a0] = pk(in.alb[0], in.alb[1]);
    l.v[R.b0] = (uint32_t)isa_f2h_rtz(in.alb[2]) | (uint32_t)in.alpha << 16;
    l.v[R.a1] = (uint32_t)isa_f2h_rtz(in.s) | (uint32_t)in.s_y << 16;
    l.v[R.a2] = pk(in.e[0], in.e[1]);
    l.v[R.b2] = (uint32_t)isa_f2h_rtz(in.e[2]) | (uint32_t)in.e_w << 16;
    if (v_before)
        memcpy(v_before, l.v, sizeof(l.v));
    if (!isa_run(&l, w, o.n))
    {
        printf("  interpreter: %s\n", l.err);
        return false;
    }
    *out = {l.v[R.a0], l.v[R.b0], l.v[R.a1], l.v[R.a2], l.v[R.b2]};
    if (v_before)
        memcpy(v_before, l.v, sizeof(l.v));
    return true;
}
/* the PC's reference() (lmb-larp-shader-emit-gloss.rs, metal move on) */
static void pc_reference(const float c[6], const float alb[3], float s, const float e[3], float ao[3], float *so, float eo[3])
{
    const float amount = c[0], to = c[1], floor_ = c[2], metal = c[3], low = c[4], per = c[5];
    float t = (s - low) * per;
    t = t < 0.0f ? 0.0f : t > 1.0f ? 1.0f : t;
    const float w = amount * (t * t * (3.0f - 2.0f * t));
    for (int k = 0; k < 3; k++)
        ao[k] = alb[k], eo[k] = e[k];
    *so = s;
    if (!(w > 0.0f))
        return;
    *so = s + fmaxf(to - s, 0.0f) * w;
    const float keep = 1.0f - metal * w;
    for (int k = 0; k < 3; k++)
    {
        ao[k] = alb[k] * keep;
        const float x = e[k] < 0.0f ? 0.0f : e[k] > 1.0f ? 1.0f : e[k];
        const float q = x * x, f0 = q * (2.0f - q);
        float f = f0 + fmaxf(floor_ - f0, 0.0f) * w + alb[k] * metal * w;
        f = f < 0.0f ? 0.0f : f > 1.0f ? 1.0f : f;
        eo[k] = sqrtf(1.0f - sqrtf(1.0f - f));
    }
}
static int steps(uint16_t a, uint16_t b) /* fp16 steps between two values of the same sign */
{
    if ((a ^ b) & 0x8000u)
        return (a & 0x7fffu) + (b & 0x7fffu);
    return a > b ? a - b : b - a;
}
static float f0_of(float e) { return e * e * (2.0f - e * e); }
static float enc(float f0) { return sqrtf(1.0f - sqrtf(1.0f - f0)); }
static void test_block_math()
{
    const float S[] = {0.0f, 0.1f, 0.25f, 0.3f, 0.34f, 0.35f, 0.4f, 0.5f, 0.6f, 0.7f, 0.75f, 0.8f, 0.9f, 0.95f, 0.99f, 1.0f};
    const float A[][3] = {{0.5f, 0.05f, 0.05f}, {0.03f, 0.03f, 0.03f}, {0.9f, 0.9f, 0.9f}, {0.0f, 0.2f, 0.8f}, {1.0f, 1.0f, 1.0f}};
    const float E[] = {enc(0.02f), enc(0.04f), enc(0.08f), enc(0.5f), enc(0.9f), 0.0f, 1.0f};
    int worst = 0, n = 0, bad = 0, changed = 0;
    for (int mode = 0; mode <= 3; mode++)
        for (float s : S)
            for (const auto &a : A)
                for (float e : E)
                {
                    gb_in in = {{a[0], a[1], a[2]}, s, {e, E[(n + 1) % 7], E[(n + 3) % 7]}, 0x3c00u, 0x1234u, 0xbeefu};
                    gb_out o;
                    if (!run_block(mode, nullptr, in, &o))
                    {
                        bad++;
                        continue;
                    }
                    n++;
                    /* the reference on the same fp16 inputs the block saw */
                    float c[6], alb[3] = {h(pk(a[0], a[1]), 0), h(pk(a[0], a[1]), 1), h(isa_f2h_rtz(a[2]), 0)};
                    float ein[3] = {h(pk(in.e[0], in.e[1]), 0), h(pk(in.e[0], in.e[1]), 1), h(isa_f2h_rtz(in.e[2]), 0)};
                    const float sin_ = h(isa_f2h_rtz(s), 0);
                    cg_constants(mode, nullptr, c);
                    float ao[3], so, eo[3];
                    pc_reference(c, alb, sin_, ein, ao, &so, eo);
                    const uint16_t got[6] = {(uint16_t)o.a0, (uint16_t)(o.a0 >> 16), (uint16_t)o.b0, (uint16_t)o.a1,
                                             (uint16_t)o.a2, (uint16_t)(o.a2 >> 16)};
                    const uint16_t want[6] = {isa_f2h_rtz(ao[0]), isa_f2h_rtz(ao[1]), isa_f2h_rtz(ao[2]), isa_f2h_rtz(so),
                                              isa_f2h_rtz(eo[0]), isa_f2h_rtz(eo[1])};
                    for (int k = 0; k < 6; k++)
                    {
                        const int d = steps(got[k], want[k]);
                        worst = d > worst ? d : worst;
                        if (d > 2)
                        {
                            bad++;
                            if (bad < 6)
                                printf("  mode %d S %.3f alb %.2f e %.3f: half %d got 0x%04x want 0x%04x\n", mode, s, a[0],
                                       e, k, got[k], want[k]);
                        }
                    }
                    const int d2 = steps((uint16_t)o.b2, isa_f2h_rtz(eo[2]));
                    worst = d2 > worst ? d2 : worst;
                    bad += d2 > 2;
                    /* the kept halves: always the game's bits */
                    if ((o.b0 >> 16) != 0x3c00u || (o.a1 >> 16) != 0x1234u || (o.b2 >> 16) != 0xbeefu)
                        bad++;
                    /* nothing changed where w is 0 */
                    gb_out same = {pk(a[0], a[1]), (uint32_t)isa_f2h_rtz(a[2]) | 0x3c000000u,
                                   (uint32_t)isa_f2h_rtz(s) | 0x12340000u, pk(in.e[0], in.e[1]),
                                   (uint32_t)isa_f2h_rtz(in.e[2]) | 0xbeef0000u};
                    const bool any = memcmp(&o, &same, sizeof(o)) != 0;
                    changed += any;
                    if (mode == 0 || sin_ <= c[4])
                        bad += any;
                }
    printf("  block math: %d cases, %d changed, worst %d fp16 steps from the PC's reference\n", n, changed, worst);
    CHECK(bad == 0 && n == 4 * 16 * 5 * 7, "the block = the PC's math within 2 fp16 steps; Off and S <= low untouched");
    CHECK(changed > 500, "the modes do change things");

    /* the PC's own unit tests: ON = Very glossy's numbers */
    const float on[6] = {1.0f, 0.96f, 0.08f, 0.3f, 0.3f, 0.65f};
    gb_out o;
    gb_in tyre = {{0.03f, 0.03f, 0.03f}, 0.25f, {0.3f, 0.3f, 0.3f}, 0x3c00u, 0, 0};
    CHECK(run_block(2, on, tyre, &o) && o.a0 == pk(0.03f, 0.03f) && o.a1 == isa_f2h_rtz(0.25f) &&
              o.a2 == pk(0.3f, 0.3f) && o.b2 == isa_f2h_rtz(0.3f),
          "rough surfaces stay rough (bit for bit)");
    const float sp = enc(0.04f);
    gb_in paint = {{0.5f, 0.05f, 0.05f}, 0.75f, {sp, sp, sp}, 0x3c00u, 0, 0};
    CHECK(run_block(2, on, paint, &o), "paint runs");
    const float s2 = h(o.a1, 0), e0 = h(o.a2, 0), e1 = h(o.a2, 1), a0 = h(o.a0, 0);
    CHECK(s2 > 0.9f && s2 <= 0.96f, "glossy paint: smoothness up to the mode's");
    CHECK(fabsf(f0_of(e1) - (0.08f + 0.05f * 0.3f)) < 2e-3f, "glossy paint: the floor and the metal move on green");
    CHECK(f0_of(e0) > f0_of(e1) + 0.1f, "glossy paint: red reflects most");
    CHECK(a0 < 0.5f * 0.75f && a0 > 0.0f, "glossy paint: albedo moved into F0");
    gb_in smooth = {{0.5f, 0.5f, 0.5f}, 0.99f, {sp, sp, sp}, 0x3c00u, 0, 0};
    CHECK(run_block(2, on, smooth, &o) && h(o.a1, 0) == h(isa_f2h_rtz(0.99f), 0), "never rougher than the game's");

    /* random bits in the kept halves (NaN and Inf patterns too) and only v20..v33 + the five touched */
    uint32_t seed = 12345u, before[256], after[256];
    int kept_bad = 0, other_bad = 0;
    for (int i = 0; i < 300; i++)
    {
        seed = seed * 1664525u + 1013904223u;
        gb_in in = {{0.4f, 0.3f, 0.2f}, 0.8f, {0.4f, 0.4f, 0.4f}, (uint16_t)(seed >> 16), (uint16_t)seed,
                    (uint16_t)(i % 3 == 0 ? 0x7e01u : i % 3 == 1 ? 0xfc00u : seed >> 8)};
        if (!run_block(3, nullptr, in, &o, before))
        {
            kept_bad++;
            continue;
        }
        kept_bad += (o.b0 >> 16) != in.alpha || (o.a1 >> 16) != in.s_y || (o.b2 >> 16) != in.e_w;
        run_block(3, nullptr, in, &o, after);
        (void)after;
    }
    {
        gb_in in = {{0.4f, 0.3f, 0.2f}, 0.8f, {0.4f, 0.4f, 0.4f}, 1, 2, 3};
        uint32_t vb[256];
        static uint32_t w[256];
        cg_out ob = {w, 0, 256, nullptr, 0, 0, false};
        kmem k;
        k.a = 0x2001234500ull;
        cg_k_words(3, nullptr, k.w);
        cg_emit_block(&ob, R, k.a, 3);
        isa_lane l;
        memset(&l, 0, sizeof(l));
        for (int i = 0; i < 256; i++)
            l.v[i] = 0xdead0000u + (uint32_t)i;
        l.v[R.a0] = pk(0.4f, 0.3f), l.v[R.b0] = pk(0.2f, 1.0f), l.v[R.a1] = pk(0.8f, 0.5f);
        l.v[R.a2] = pk(0.4f, 0.4f), l.v[R.b2] = pk(0.4f, 1.0f);
        memcpy(vb, l.v, sizeof(vb));
        l.mem = kmem_read, l.ctx = &k;
        CHECK(isa_run(&l, w, ob.n), "runs");
        for (uint32_t i = 0; i < 256; i++)
        {
            const bool touched = (i >= 20 && i <= 33) || i == R.a0 || i == R.b0 || i == R.a1 || i == R.a2 || i == R.b2;
            other_bad += !touched && l.v[i] != vb[i];
        }
        for (uint32_t i = 10; i < 106; i++)
            other_bad += l.s[i] != 0u;
        (void)in;
    }
    CHECK(kept_bad == 0, "the kept halves keep every bit (random, NaN, Inf)");
    CHECK(other_bad == 0, "only v20..v33, the five export registers and s0..s9 are written");
}

/* ---- 3, 4. the exp block, the copy ---- */
static uint32_t exp_w0(uint32_t target, uint32_t en, bool compr = true, bool done = false)
{
    return 0xf8000000u | (done ? 0x1800u : 0u) | (compr ? 0x400u : 0u) | target << 4 | en;
}
struct prog_b
{
    std::vector<uint8_t> b;
    uint32_t exp_off, n_exp;
};
static void put32(std::vector<uint8_t> &b, uint32_t v)
{
    for (int i = 0; i < 4; i++)
        b.push_back((uint8_t)(v >> (8 * i)));
}
/* a made-up program: `words` words of VALU (some branch words as data), then n exports, s_endpgm, a fake tail */
static prog_b make_prog(uint32_t words, uint32_t n, const uint32_t src[6][2], uint32_t salt, const uint32_t *en = nullptr)
{
    prog_b p;
    for (uint32_t i = 0; i < words; i++)
        put32(p.b, i % 17 == 5 ? 0xbf880000u | (i & 0xffu) : cg_vop2(CG_OP_MUL, (i + salt) % 20, cg_v(i % 20), (i * 7) % 20));
    p.exp_off = (uint32_t)p.b.size();
    p.n_exp = n;
    for (uint32_t k = 0; k < n; k++)
    {
        put32(p.b, exp_w0(k, en ? en[k] : 0xfu, true, k + 1 == n));
        put32(p.b, src[k][0] | src[k][1] << 8);
    }
    put32(p.b, CG_W_ENDPGM);
    for (int i = 0; i < 64; i++)
        put32(p.b, i == 8 ? 0x30306c73u : 0u); /* zero padding, then "sl00" metadata (never run) */
    return p;
}
static const uint32_t SRC6[6][2] = {{0, 1}, {2, 3}, {4, 5}, {6, 7}, {8, 9}, {10, 11}};
static cg_prog prog_entry(const prog_b &p)
{
    cg_prog e = {cg_fnv(p.b.data(), CG_HEAD), 0, p.exp_off, (uint16_t)p.n_exp, 0};
    e.h_full = cg_fnv(p.b.data(), cg_end(e));
    return e;
}
static void test_exp_and_copy()
{
    cg_exp e;
    prog_b p6 = make_prog(400, 6, SRC6, 1), p5 = make_prog(300, 5, SRC6, 2);
    CHECK(cg_parse_exp(p6.b.data(), p6.exp_off, 6, &e) == CG_OK && e.r.a0 == 0 && e.r.b0 == 1 && e.r.a1 == 2 &&
              e.r.a2 == 4 && e.r.b2 == 5,
          "6 exports: the five registers");
    CHECK(cg_parse_exp(p5.b.data(), p5.exp_off, 5, &e) == CG_OK, "5 exports");
    CHECK(cg_parse_exp(p6.b.data(), p6.exp_off, 4, &e) == CG_R_EXP_SHAPE, "4 exports refused");
    auto refuse = [&](auto change) {
        prog_b q = p6;
        change(q);
        return cg_parse_exp(q.b.data(), q.exp_off, q.n_exp, &e);
    };
    auto w0 = [](prog_b &q, uint32_t k, uint32_t v) { memcpy(&q.b[q.exp_off + 8 * k], &v, 4); };
    auto w1 = [](prog_b &q, uint32_t k, uint32_t v) { memcpy(&q.b[q.exp_off + 8 * k + 4], &v, 4); };
    CHECK(refuse([&](prog_b &q) { w0(q, 2, exp_w0(3, 0xf)); }) == CG_R_EXP_SHAPE, "target out of order");
    CHECK(refuse([&](prog_b &q) { w0(q, 1, exp_w0(1, 0xf, false)); }) == CG_R_EXP_SHAPE, "compr clear");
    CHECK(refuse([&](prog_b &q) { w0(q, 1, exp_w0(1, 0x3)); }) == CG_R_EXP_SHAPE, "en not 0xf on mrt1");
    CHECK(refuse([&](prog_b &q) { memset(&q.b[q.exp_off + 48], 0, 4); }) == CG_R_EXP_SHAPE, "no s_endpgm after");
    CHECK(refuse([&](prog_b &q) { w1(q, 3, 4u | 7u << 8); }) == CG_R_ALIAS, "a changed register read by mrt3");
    CHECK(refuse([&](prog_b &q) { w1(q, 1, 2u | 2u << 8); }) == CG_R_ALIAS, "mrt1.y = mrt1.x's register");
    CHECK(refuse([&](prog_b &q) { w1(q, 2, 0u | 5u << 8); }) == CG_R_ALIAS, "two changed registers are one");
    CHECK(refuse([&](prog_b &q) { w1(q, 4, 20u | 9u << 8); }) == CG_R_SRC_HIGH, "a source register v20");
    CHECK(refuse([&](prog_b &q) { w0(q, 4, exp_w0(4, 0x3)); w1(q, 4, 8u | 0u << 8); }) == CG_OK,
          "a disabled field's register is not a reader");
    CHECK(refuse([&](prog_b &q) { w0(q, 0, 0xc8000000u | 0x40f); }) == CG_R_EXP_SHAPE, "not an exp word");

    const cg_prog e6 = prog_entry(p6);
    static uint8_t dst[1 << 16];
    const uint64_t K = 0x200000000ull, D = 0x200000100ull;
    cg_why why;
    for (int st = 1; st <= 3; st++)
    {
        memset(dst, 0xcc, sizeof(dst));
        const uint32_t n = cg_build(p6.b.data(), e6, 0x22c0308u, 0, K, st, dst, D, sizeof(dst), &e, &why);
        const uint32_t blk = cg_block_bytes(st), tail = p6.exp_off + blk;
        CHECK(why == CG_OK && n == cg_copy_bytes(e6, st) && n % 256u == 0, "built, 256-aligned size");
        CHECK(memcmp(dst, p6.b.data(), p6.exp_off) == 0, "the prefix the game's");
        CHECK(memcmp(dst + tail, p6.b.data() + p6.exp_off, 6 * 8 + 4) == 0, "the exp block + s_endpgm after the block");
        bool ce = true;
        for (uint32_t i = 0; i < CG_CODE_END_WORDS; i++)
            ce = ce && cg_rd32(dst + tail + 52 + 4 * i) == CG_W_CODE_END;
        CHECK(ce, "48 s_code_end");
        bool zero = true;
        for (uint32_t i = tail + 52 + CG_CODE_END_WORDS * 4u; i < n; i++)
            zero = zero && dst[i] == 0;
        CHECK(zero && dst[n] == 0xcc, "zero to the end, nothing past it");
        if (st >= 2)
            CHECK(cg_rd32(dst + p6.exp_off) == CG_W_V_NOP && cg_rd32(dst + p6.exp_off + 4) == 0xbe8803ffu &&
                      cg_rd32(dst + p6.exp_off + 8) == (uint32_t)K && cg_rd32(dst + p6.exp_off + 16) == (uint32_t)(K >> 32),
                  "v_nop, then K's address in the literals");
    }
    CHECK(cg_build(p6.b.data(), e6, 0x22c0307u, 0, K, 3, dst, D, sizeof(dst), &e, &why) == 0 && why == CG_R_VGPRS,
          "RSRC1 with 8 blocks (32 VGPRs) refused");
    CHECK(cg_build(p6.b.data(), e6, 0x22c0308u, 1, K, 3, dst, D, sizeof(dst), &e, &why) == 0 && why == CG_R_HI,
          "HI mismatch refused");
    CHECK(cg_build(p6.b.data(), e6, 0x22c0308u, 0, K, 3, dst, D + 4, sizeof(dst), &e, &why) == 0 && why == CG_R_ALIGN,
          "unaligned destination refused");
    CHECK(cg_build(p6.b.data(), e6, 0x22c0308u, 0, K, 3, dst, D, 256, &e, &why) == 0 && why == CG_R_ROOM,
          "too small a buffer refused");
}

/* ---- 5, 6. hash, lookup, seen-set, queue ---- */
static void test_hash_and_feed()
{
    CHECK(cg_fnv((const uint8_t *)"", 0) == 0xcbf29ce484222325ull, "FNV-1a 64 of nothing");
    CHECK(cg_fnv((const uint8_t *)"a", 1) == 0xaf63dc4c8601ec8cull, "FNV-1a 64 of a");
    CHECK(cg_fnv((const uint8_t *)"foobar", 6) == 0x85944171f73967e8ull, "FNV-1a 64 of foobar");
    const cg_prog tab[5] = {{1, 10, 0, 6, 0}, {5, 50, 0, 6, 0}, {5, 51, 0, 6, 0}, {9, 90, 0, 5, 0}, {12, 120, 0, 5, 0}};
    CHECK(cg_lookup_head(tab, 5, 5) == 1 && cg_lookup_head(tab, 5, 1) == 0 && cg_lookup_head(tab, 5, 12) == 4,
          "the first entry of a head");
    CHECK(cg_lookup_head(tab, 5, 6) == 5 && cg_lookup_head(tab, 5, 0) == 5 && cg_lookup_head(tab, 5, 99) == 5,
          "no entry -> ntab");
    static cg_feed f;
    memset(&f, 0, sizeof(f));
    cg_feed_table(&f, 0x1008000100ull, 6, 0);
    cg_feed_table(&f, 0x1008000100ull, 6, 0);
    cg_feed_table(&f, 0x1008000200ull, 40, 0);
    uint64_t v;
    CHECK(cg_q_pop(&f, &v) && v == (0x1008000100ull | 6ull << 56), "new table queued with its records");
    CHECK(cg_q_pop(&f, &v) && v == (0x1008000200ull | 40ull << 56), "the second");
    CHECK(!cg_q_pop(&f, &v), "a table seen before is not queued again");
    cg_feed_table(&f, 0x1008000100ull, 6, 1); /* the worker asked to forget */
    CHECK(cg_q_pop(&f, &v) && v == (0x1008000100ull | 6ull << 56) && f.cleared == 1, "forget: judged again");
    memset(&f, 0, sizeof(f));
    for (uint32_t i = 0; i < CG_QUEUE + 5; i++)
        cg_feed_table(&f, 0x1000000000ull + 0x40ull * i, 6, 0);
    CHECK(f.q_full == 5 && f.nseen == CG_QUEUE, "queue full: dropped and not marked seen");
    for (uint32_t i = 0; i < 10; i++)
        cg_q_pop(&f, &v);
    cg_feed_table(&f, 0x1000000000ull + 0x40ull * CG_QUEUE, 6, 0);
    CHECK(f.q_full == 5 && f.nseen == CG_QUEUE + 1, "handed in again later");
    memset(&f, 0, sizeof(f));
    for (uint32_t i = 0; i < CG_SEEN / 2u + 1; i++)
    {
        cg_feed_table(&f, 0x2000000000ull + 0x40ull * i, 6, 0);
        while (cg_q_pop(&f, &v))
            ;
    }
    CHECK(f.cleared == 1 && f.nseen == 1, "a half-full set is cleared");
}

/* ---- 7, 8. tables on made-up memory ---- */
struct region
{
    std::vector<uint8_t> b;
    uint32_t prot;
};
struct fake
{
    std::map<uint64_t, region> r;
    std::vector<std::string> log;
    uint64_t next_chunk = 0x200000000ull;
    int chunks = 0, chunk_fail_after = 99, cas_calls = 0, flushes = 0;
    region *find(uint64_t a, uint64_t n, uint64_t *off)
    {
        auto it = r.upper_bound(a);
        if (it == r.begin())
            return nullptr;
        --it;
        *off = a - it->first;
        return *off + n <= it->second.b.size() ? &it->second : nullptr;
    }
};
static const uint8_t *f_read(void *ctx, uint64_t a, uint64_t n)
{
    uint64_t off;
    region *const g = ((fake *)ctx)->find(a, n, &off);
    return g && (g->prot & 1u) ? g->b.data() + off : nullptr;
}
static uint32_t f_prot(void *ctx, uint64_t a, uint64_t n)
{
    uint64_t off;
    region *const g = ((fake *)ctx)->find(a, n, &off);
    return g ? g->prot : 0u;
}
static bool f_cas(void *ctx, uint64_t a, uint32_t e, uint32_t v)
{
    fake *const m = (fake *)ctx;
    m->cas_calls++;
    uint64_t off;
    region *const g = m->find(a, 4, &off);
    if (!g || (g->prot & 2u) == 0 || (a & 3u))
        return false;
    uint32_t cur;
    memcpy(&cur, g->b.data() + off, 4);
    if (cur != e)
        return false;
    memcpy(g->b.data() + off, &v, 4);
    return true;
}
static void f_flush(void *ctx, uint64_t, uint64_t) { ((fake *)ctx)->flushes++; }
static uint8_t *f_chunk(void *ctx, uint32_t bytes, uint64_t *gpu, int32_t *arc, int32_t *mrc)
{
    fake *const m = (fake *)ctx;
    if (m->chunks >= m->chunk_fail_after)
    {
        *arc = (int32_t)0x80020016;
        *mrc = -1;
        return nullptr;
    }
    m->chunks++;
    *arc = *mrc = 0;
    *gpu = m->next_chunk;
    region &g = m->r[m->next_chunk];
    g.b.assign(bytes, 0);
    g.prot = 0x33;
    m->next_chunk += bytes;
    return g.b.data();
}
static void f_log(void *ctx, const char *line) { ((fake *)ctx)->log.push_back(line); }
static uint64_t place(fake &m, uint64_t a, const std::vector<uint8_t> &b, uint32_t prot, size_t room = 0)
{
    region &g = m.r[a];
    g.b = b;
    if (g.b.size() < room)
        g.b.resize(room, 0);
    g.prot = prot;
    return a;
}
static std::vector<uint8_t> table_bytes(uint64_t code, uint32_t rsrc1, bool with_rs1 = true)
{
    std::vector<uint8_t> b;
    const uint32_t lo = (uint32_t)(code >> 8), hi = (uint32_t)(code >> 40);
    const uint32_t rec[6][2] = {{8, lo}, {9, hi}, {with_rs1 ? 0xau : 0x20u, rsrc1}, {0xb, 0x10}, {0xc, 0}, {0xd, 0}};
    for (auto &r : rec)
        put32(b, r[0]), put32(b, r[1]);
    return b;
}
static uint32_t table_lo(fake &m, uint64_t t)
{
    uint32_t v;
    memcpy(&v, f_read(&m, t + 4, 4), 4);
    return v;
}
static bool has_log(const fake &m, const char *s)
{
    for (const auto &l : m.log)
        if (l.find(s) != std::string::npos)
            return true;
    return false;
}
static void test_tables()
{
    fake m;
    static cg_core c;
    memset(&c, 0, sizeof(c));
    c.ops = {&m, f_read, f_prot, f_cas, f_flush, f_chunk, f_log};
    prog_b pa = make_prog(500, 6, SRC6, 3), pb = make_prog(600, 5, SRC6, 4), other = make_prog(400, 6, SRC6, 9);
    const uint64_t CA = place(m, 0x106d000000ull, pa.b, 0xf3), CB = place(m, 0x106d100000ull, pb.b, 0xf3);
    const uint64_t CO = place(m, 0x106d200000ull, other.b, 0xf3);
    cg_prog tab[2] = {prog_entry(pa), prog_entry(pb)};
    if (tab[0].h_head > tab[1].h_head)
    {
        const cg_prog t = tab[0];
        tab[0] = tab[1], tab[1] = t;
    }
    c.tab = tab, c.ntab = 2, c.stage = 3;
    const uint64_t TA = place(m, 0x1008000100ull, table_bytes(CA, 0x22c0308u), 0xf3);
    const uint64_t TB = place(m, 0x1008000200ull, table_bytes(CB, 0x22c0316u), 0xf3);
    const uint64_t TO = place(m, 0x1008000300ull, table_bytes(CO, 0x22c0316u), 0xf3);
    const uint64_t TN = place(m, 0x1008000400ull, table_bytes(CB, 0x22c0316u, false), 0xf3); /* no RSRC1 record */
    const uint64_t TR = place(m, 0x1008000500ull, table_bytes(CA, 0x22c0316u), 0x11);        /* read-only */
    const uint64_t TV = place(m, 0x1008000600ull, table_bytes(CA, 0x22c0307u), 0xf3);        /* 32 VGPRs */
    const std::vector<uint8_t> ta0(f_read(&m, TA, 48), f_read(&m, TA, 48) + 48);
    const std::vector<uint8_t> tb0(f_read(&m, TB, 48), f_read(&m, TB, 48) + 48);

    CHECK(cg_arm(&c) && c.k_addr == 0x200000000ull && has_log(m, "armed: chunk 0x200000000"), "armed");
    cg_write_k(&c, 2, nullptr);
    CHECK(cg_rd32(f_read(&m, c.k_addr, 32)) == cg_f2u(1.0f) && cg_rd32(f_read(&m, c.k_addr + 28, 4)) == cg_f2u(3.0f),
          "K written");
    for (uint64_t t : {TA, TB, TO, TN, TR, TV})
        cg_take_table(&c, t, 6, false);
    CHECK(c.ntables == 2 && c.ncopies == 2 && c.n_vehicle == 2 && c.n_other == 1, "two vehicle tables, one other");
    CHECK(has_log(m, "refuse no RSRC1 record") && has_log(m, "refuse table not writable") && has_log(m, "refuse VGPRs"),
          "the refusals logged with their reasons");
    CHECK(table_lo(m, TA) == (uint32_t)(CA >> 8), "classified Off: the table untouched");
    /* the copy is the program with the block */
    const cg_copy &k0 = c.copies[c.tables[0].copy];
    const uint8_t *const cp = f_read(&m, k0.addr, k0.bytes);
    CHECK(cp && k0.addr % 256u == 0 && memcmp(cp, pa.b.data(), pa.exp_off) == 0 &&
              memcmp(cp + pa.exp_off + cg_block_bytes(3), pa.b.data() + pa.exp_off, 52) == 0,
          "the copy: prefix, block, exp block");

    /* on */
    cg_apply_out o = cg_apply(&c, true);
    CHECK(o.switched == 2 && o.verified == 2 && o.lost == 0, "on: both switched and verified");
    CHECK(table_lo(m, TA) == (uint32_t)(c.copies[0].addr >> 8) || table_lo(m, TA) == (uint32_t)(c.copies[1].addr >> 8),
          "TA points at a copy");
    o = cg_apply(&c, true);
    CHECK(o.switched == 0 && o.verified == 2, "on again: nothing written");
    /* off: byte for byte the game's */
    o = cg_apply(&c, false);
    CHECK(o.switched == 2 && o.verified == 2 && o.lost == 0, "off: both back");
    CHECK(memcmp(f_read(&m, TA, 48), ta0.data(), 48) == 0 && memcmp(f_read(&m, TB, 48), tb0.data(), 48) == 0,
          "off: the tables' 48 bytes as at the start");
    /* the game changes a table while ours: lost, nothing written */
    cg_apply(&c, true);
    region &ga = m.r[TA];
    const uint32_t game = 0x106d3000u;
    memcpy(ga.b.data() + 4, &game, 4);
    const int cas0 = m.cas_calls;
    const uint32_t fg0 = c.forget;
    o = cg_apply(&c, false);
    CHECK(o.lost == 1 && o.switched == 1 && c.ntables == 1 && c.forget == fg0 + 1, "changed by the game: lost");
    CHECK(m.cas_calls == cas0 + 1 && table_lo(m, TA) == game, "nothing written to the changed table");
    CHECK(has_log(m, "lost (changed): table 0x1008000100"), "the lost line");
    /* found again: a new program at that address is not ours */
    cg_take_table(&c, TA, 6, true);
    CHECK(c.ntables == 1, "the changed table holds no vehicle program now");
    memcpy(ga.b.data(), ta0.data(), 48);
    cg_take_table(&c, TA, 6, true);
    CHECK(c.ntables == 2 && table_lo(m, TA) != (uint32_t)(CA >> 8), "the table back: found and switched");
    /* code changed under an ORIG entry: not switched */
    cg_apply(&c, false);
    region &gb = m.r[CB];
    gb.b[40] ^= 0xffu;
    o = cg_apply(&c, true);
    CHECK(o.lost == 1 && table_lo(m, TB) == (uint32_t)(CB >> 8), "the code changed: the table left alone");
    gb.b[40] ^= 0xffu;
    /* the head matches, the code does not -> refused once */
    prog_b pc = pa;
    pc.b[pa.exp_off - 8] ^= 0x1u;
    const uint64_t CC = place(m, 0x106d400000ull, pc.b, 0xf3);
    const uint64_t TC = place(m, 0x1008000700ull, table_bytes(CC, 0x22c0316u), 0xf3);
    cg_take_table(&c, TC, 6, true);
    CHECK(has_log(m, "refuse head matches, code differs") && table_lo(m, TC) == (uint32_t)(CC >> 8), "head-only match refused");
    /* a table we did not switch that points at our copy: left alone, logged */
    cg_apply(&c, true);
    const uint64_t TF = place(m, 0x1008000800ull, std::vector<uint8_t>(f_read(&m, TA, 48), f_read(&m, TA, 48) + 48), 0xf3); /* TA is ours now */
    const uint32_t nt0 = c.ntables, cas1 = (uint32_t)m.cas_calls;
    cg_take_table(&c, TF, 6, true);
    CHECK(c.ntables == nt0 + 1 && c.tables[c.ntables - 1].state == CG_T_OURS && c.n_foreign == 1 &&
              (uint32_t)m.cas_calls == cas1 && has_log(m, "taken on"),
          "a table copied from one of ours: taken on as ours, nothing written");
    std::vector<uint8_t> tg(f_read(&m, TA, 48), f_read(&m, TA, 48) + 48);
    const uint32_t odd = table_lo(m, TA) + 1u; /* into our arena, not a copy's start */
    memcpy(tg.data() + 4, &odd, 4);
    const uint64_t TG = place(m, 0x1008000900ull, tg, 0xf3);
    cg_take_table(&c, TG, 6, true);
    CHECK(c.ntables == nt0 + 1 && c.n_foreign == 2 && has_log(m, "left alone"), "into the arena, no copy: left alone");
    /* a table not readable, or not writable, at Off: kept and put back later */
    region &gta = m.r[TA];
    gta.prot = 0x10;
    o = cg_apply(&c, false);
    CHECK(o.waiting >= 1 && o.lost == 0, "unreadable at Off: waiting, not lost");
    gta.prot = 0x11;
    o = cg_apply(&c, false);
    CHECK(o.waiting == 1 && o.lost == 0 && table_lo(m, TA) != (uint32_t)(CA >> 8), "read-only at Off: nothing written");
    gta.prot = 0xf3;
    o = cg_apply(&c, false);
    CHECK(o.switched == 1 && o.lost == 0 && table_lo(m, TA) == (uint32_t)(CA >> 8) && table_lo(m, TF) == (uint32_t)(CA >> 8),
          "writable again: put back; the taken-on table back too");
    cg_apply(&c, true);
    region &gcb = m.r[CB];
    gcb.b[0x500] ^= 0x10u; /* a sibling now at TB's code address: same head, other code */
    const uint32_t nrf = c.n_refused;
    cg_take_table(&c, TB, 6, true);
    CHECK(c.n_refused == nrf + 1 && table_lo(m, TB) == (uint32_t)(CB >> 8), "a cached head, other code: refused, not copied");
    gcb.b[0x500] ^= 0x10u;
    /* the stage: only while Off; tables forgotten */
    cg_apply(&c, false);
    const uint32_t nt = c.ntables;
    cg_set_stage(&c, 1);
    CHECK(c.stage == 1 && c.ntables == 0 && nt > 0, "stage changed while Off: tables forgotten");
    cg_take_table(&c, TB, 6, true);
    CHECK(c.ntables == 1 && c.copies[c.tables[0].copy].stage == 1 && c.copies[c.tables[0].copy].bytes == cg_copy_bytes(tab[0].h_full == prog_entry(pb).h_full ? tab[0] : tab[1], 1),
          "a stage-1 copy (no block)");
    cg_set_stage(&c, 3);
    CHECK(c.stage == 1, "not while a table is ours");
    cg_apply(&c, false);
    /* no memory */
    fake m2;
    static cg_core c2;
    memset(&c2, 0, sizeof(c2));
    c2.ops = {&m2, f_read, f_prot, f_cas, f_flush, f_chunk, f_log};
    m2.chunk_fail_after = 0;
    CHECK(!cg_arm(&c2) && c2.nomem && has_log(m2, "arm FAILED"), "allocation refused: not armed, logged");
}

/* ---- 8b. the state made at the first arm (no static cg_core / cg_feed): as the static one stood ---- */
static void test_state()
{
    CHECK(CG_STATE_BYTES % CG_STATE_PAGE == 0 && CG_STATE_BYTES >= sizeof(cg_state) &&
              CG_STATE_BYTES - sizeof(cg_state) < CG_STATE_PAGE && sizeof(cg_state) >= 270000u,
          "the state's block: 64 KiB pages, holds the core and the feed");
    fake m;
    const cg_ops ops = {&m, f_read, f_prot, f_cas, f_flush, f_chunk, f_log};
    prog_b pa = make_prog(500, 6, SRC6, 3);
    const cg_prog tab[1] = {prog_entry(pa)};
    /* the static way: zeroed, set up at the first poll, the stage file (2) read while Off */
    static cg_core old_c;
    memset(&old_c, 0, sizeof(old_c));
    old_c.ops = ops, old_c.tab = tab, old_c.ntab = 1, old_c.stage = 3;
    cg_set_stage(&old_c, 2);
    /* now: cg_pre until the arm, then fresh memory (garbage in it) */
    cg_pre pre = {3, 0};
    CHECK(!cg_pre_stage(&pre, 3) && !cg_pre_stage(&pre, 0) && !cg_pre_stage(&pre, 4) && pre.forget == 0,
          "no state: the same stage, or none valid, changes nothing");
    CHECK(cg_pre_stage(&pre, 2) && pre.stage == 2 && pre.forget == 1 && !cg_pre_stage(&pre, 2), "no state: 3 -> 2, one forget");
    std::vector<uint8_t> mem(CG_STATE_BYTES, 0xa5);
    cg_state *const s = cg_state_init(mem.data(), ops, tab, 1, pre);
    CHECK((void *)s == (void *)mem.data() && memcmp(&s->core, &old_c, sizeof(cg_core)) == 0,
          "the core byte for byte as the static one (ops, table, stage 2, forget 1, the rest zero)");
    static cg_feed zero_f;
    CHECK(memcmp(&s->feed, &zero_f, sizeof(cg_feed)) == 0, "the feed zero, as the static one");
    cg_feed_table(&s->feed, 0x1008000100ull, 6, s->core.forget);
    CHECK(s->feed.cleared == 1 && s->feed.gen == 1 && s->feed.nseen == 1, "the first table: the asked forget, then seen");
    CHECK(cg_arm(&s->core) && has_log(m, "K 0x200000000, stage 2") && s->core.k_addr == 0x200000000ull, "arms as before, stage kept");
    cg_pre none = {3, 0};
    std::vector<uint8_t> mem2(CG_STATE_BYTES, 0x5a);
    const cg_state *const s2 = cg_state_init(mem2.data(), ops, tab, 1, none);
    CHECK(s2->core.stage == 3 && s2->core.forget == 0 && s2->core.ntables == 0 && s2->core.nchunks == 0 &&
              s2->feed.head == 0 && s2->feed.tail == 0 && s2->feed.seen[CG_SEEN - 1] == 0,
          "no stage file: stage 3, nothing forgotten, empty");
}

/* ---- 9. controls ---- */
static void test_controls()
{
    bool held = false;
    int steps_ = 0;
    const uint32_t seq[] = {0x0, 0x4, 0x14, 0x14, 0x14, 0x0, 0x14, 0x10, 0x14, 0x34, 0x14, 0x0, 0x16, 0x0, 0x10, 0x0};
    for (uint32_t b : seq)
        steps_ += cg_chord_step(b, false, &held);
    CHECK(steps_ == 4, "R3 + Up steps once per press (held = one); + Right, + L3, Up alone do not");
    held = false;
    CHECK(!cg_chord_step(0x14, true, &held) && held && !cg_chord_step(0x14, false, &held), "menu open: no step, held after");
    held = false;
    CHECK(!cg_chord_step(0x24, false, &held) && !cg_chord_step(0x34, false, &held), "R3 + Right (VI-Patch's) never");
    CHECK(cg_chord_step(0x14 | 0x4000u | 0x800u, false, &held), "other buttons (face, shoulders) do not matter");
    CHECK(cg_pad_hide(0x14, false) == 0x10u && cg_pad_hide(0x04, false) == 0x10u && cg_pad_hide(0x10, false) == 0u &&
              cg_pad_hide(0x14, true) == 0u && cg_pad_hide(0x24, false) == 0x10u,
          "Up hidden from the game while R3 is held (the phone), not while the menu masks all, not Up alone");
    int mode = 0;
    for (int i = 0; i < 4; i++)
        mode = (mode + 1) & 3;
    CHECK(mode == 0, "Off -> Gloss -> Very glossy -> Mirror -> Off");
    int last = -1;
    CHECK(cg_mode_file_edge(2, &last) == 2, "the file at launch: its mode");
    CHECK(cg_mode_file_edge(2, &last) == -1, "the same digit: nothing");
    CHECK(cg_mode_file_edge(-1, &last) == -1 && last == -1, "removed: nothing");
    CHECK(cg_mode_file_edge(2, &last) == 2, "made again: applied");
    CHECK(cg_mode_file_edge(3, &last) == 3 && cg_mode_file_edge(7, &last) == -1, "changed digit; 7 ignored");
    float p[6];
    CHECK(cg_parse_params("700 920 60 150 350 700\n", p) && p[0] == 0.7f && p[5] == 0.7f, "params in thousandths");
    CHECK(cg_parse_params("1000,960,80,300,300,650", p) && p[1] == 0.96f, "commas");
    CHECK(!cg_parse_params("700 920 60", p) && !cg_parse_params("700 x 60 1 2 3", p), "not six numbers");
    float c[6];
    cg_constants(0, nullptr, c);
    CHECK(c[0] == 0.0f && c[5] == 1.0f, "Off: amount 0");
    cg_constants(1, nullptr, c);
    float c3[6];
    cg_constants(3, nullptr, c3);
    CHECK(c[0] > 0.0f && c3[0] >= c[0] && c3[1] > c[1] && c3[2] > c[2], "the presets climb");
    const float own[6] = {2.0f, 0.9f, 0.1f, 0.2f, 0.5f, 0.5f};
    cg_constants(2, own, c);
    CHECK(c[0] == 1.0f && fabsf(c[5] - 1000.0f) < 0.1f, "own numbers clamped, high = low safe");
    /* MatteLift (an option the PC does not have): 0 = K word for word as before; 1 = the window from 0, its width kept */
    uint32_t k0[8], kl0[8];
    cg_k_words(3, nullptr, k0);
    cg_k_words(3, nullptr, kl0, 0.0f);
    CHECK(memcmp(k0, kl0, sizeof(k0)) == 0 && k0[4] == cg_f2u(CG_PRESETS[3][4]), "lift 0: K as before");
    float m0[6], m1[6], m5[6], mbig[6], mnan[6];
    cg_constants(3, nullptr, m0);
    cg_constants(3, nullptr, m1, 1.0f);
    cg_constants(3, nullptr, m5, 0.5f);
    cg_constants(3, nullptr, mbig, 7.0f);
    cg_constants(3, nullptr, mnan, NAN);
    CHECK(m1[4] == 0.0f && m1[5] == m0[5] && m1[0] == m0[0] && m1[1] == m0[1] && m1[2] == m0[2] && m1[3] == m0[3] &&
              fabsf(m5[4] - 0.5f * CG_PRESETS[3][4]) < 1e-6f && mbig[4] == 0.0f && mnan[4] == m0[4],
          "lift 1: low 0, the same width and the rest; 0.5: half of low; clamped, NaN = 0");
    cg_constants(0, nullptr, m5, 1.0f);
    CHECK(m5[0] == 0.0f && m5[4] == 0.0f && m5[5] == 1.0f, "Off: the lift changes nothing");
    const float alb[3] = {0.6f, 0.45f, 0.05f}, e[3] = {0.2f, 0.2f, 0.2f};
    float ao[3], eo[3], so = 0.0f;
    pc_reference(m0, alb, 0.12f, e, ao, &so, eo);
    CHECK(so == 0.12f && ao[0] == alb[0] && eo[0] == e[0], "Mirror, no lift: matte paint (S 0.12 < low 0.15) untouched");
    pc_reference(m1, alb, 0.12f, e, ao, &so, eo);
    CHECK(so > 0.3f && ao[0] < alb[0] && eo[0] > e[0], "Mirror, lift 1: the same paint lifted (S 0.12 -> about 0.36)");
    float pp[6], lf = -1.0f;
    CHECK(cg_parse_params("1000 985 120 500 250 600 1000\n", pp, &lf) && lf == 1.0f && pp[4] == 0.25f && pp[5] == 0.6f,
          "params: a seventh number is the lift");
    CHECK(cg_parse_params("700 920 60 150 350 700", pp, &lf) && lf == 0.0f, "six numbers: lift 0");
    CHECK(!cg_parse_params("1 2 3 4 5 6 7 8", pp, &lf) && !cg_parse_params("1 2 3 4 5 6 7", pp) &&
              !cg_parse_params("1 2 3 4 5 6 x", pp, &lf),
          "eight numbers, seven with nowhere for the lift, or text after: refused");
}

/* ---- 10. the ENB-style ini (cg_parse_ini) and the default file beside cargloss.inc ---- */
static void test_ini(const char *path)
{
    cg_ini ini;
    if (path)
    {
        std::string text;
        if (FILE *f = fopen(path, "rb"))
        {
            char b[4096];
            size_t n;
            while ((n = fread(b, 1, sizeof(b), f)) > 0)
                text.append(b, n);
            fclose(f);
        }
        CHECK(!text.empty() && text.size() < 4095, "the default ini read, and it fits the console's 4 KiB read");
        cg_parse_ini(text.data(), text.size(), &ini);
        bool same = ini.mode == 0 && ini.unknown == 0 && ini.bad == 0;
        for (int m = 1; m <= 3; m++)
        {
            same = same && ini.has[m] == 0x7f && ini.v[m][6] == 0.0f;
            float p[6], lift = -1.0f;
            cg_ini_numbers(&ini, m, p, &lift);
            uint32_t kd[8], ki[8];
            cg_k_words(m, nullptr, kd);
            cg_k_words(m, p, ki, lift);
            same = same && lift == 0.0f && memcmp(kd, ki, sizeof(kd)) == 0;
            for (int k = 0; k < 6; k++)
                same = same && ini.v[m][k] == CG_PRESETS[m][k];
        }
        CHECK(same, "the default ini = the built-in presets exactly (K word for word), Mode 0, every key, nothing skipped");
    }
    const char *t = "; c\n[general]\r\n mode = 3 ; x\n[Very_Glossy]\nAMOUNT=0.5\nsmoothnesslow = .1\nFoo=1\nMatteLift=1\n"
                    "[MIRROR]\nAmount=abc\nAmount=0.25\n[NOPE]\nAmount=0.9\nMode=2\n=5\n[GLOSS\n";
    cg_parse_ini(t, strlen(t), &ini);
    CHECK(ini.mode == 3 && ini.has[1] == 0 && ini.has[2] == 0x51 && ini.v[2][0] == 0.5f && ini.v[2][4] == 0.1f &&
              ini.v[2][6] == 1.0f && ini.has[3] == 0x01 && ini.v[3][0] == 0.25f,
          "case, spaces, CR, comments, VERY_GLOSSY, .1: read");
    CHECK(ini.unknown == 4 && ini.bad == 3 && ini.first_bad == 10,
          "unknown key / section / keys under it counted; 'abc', '=5', '[GLOSS' not read (first line 10)");
    float p[6], lift = -1.0f;
    cg_ini_numbers(&ini, 2, p, &lift);
    CHECK(p[0] == 0.5f && p[4] == 0.1f && p[1] == CG_PRESETS[2][1] &&
              p[5] == 0.1f + (CG_PRESETS[2][5] - CG_PRESETS[2][4]) && lift == 1.0f,
          "Very glossy: the given keys over its preset; Low alone moves High with it (the PC's Reach: the span kept)");
    {
        cg_ini both;
        const char *lh = "[MIRROR]\nSmoothnessLow=0.1\nSmoothnessHigh=0.9\n[GLOSS]\nSmoothnessHigh=0.8\n";
        cg_parse_ini(lh, strlen(lh), &both);
        float q[6], ql;
        cg_ini_numbers(&both, 3, q, &ql);
        const bool lh_ok = q[4] == 0.1f && q[5] == 0.9f;
        cg_ini_numbers(&both, 1, q, &ql);
        CHECK(lh_ok && q[4] == CG_PRESETS[1][4] && q[5] == 0.8f, "Low and High both given: as given; High alone: as given");
    }
    cg_ini_numbers(&ini, 1, p, &lift);
    CHECK(memcmp(p, CG_PRESETS[1], sizeof(p)) == 0 && lift == 0.0f, "Gloss: no keys, its preset");
    cg_ini_numbers(nullptr, 3, p, &lift);
    CHECK(memcmp(p, CG_PRESETS[3], sizeof(p)) == 0 && lift == 0.0f, "no ini: the preset");
    const char *m7 = "[GENERAL]\nMode=7\n", *m15 = "[GENERAL]\nMode=1.5\n", *m2 = "[GENERAL]\nMode=2";
    cg_parse_ini(m7, strlen(m7), &ini);
    const bool r7 = ini.mode == -1 && ini.bad == 1;
    cg_parse_ini(m15, strlen(m15), &ini);
    const bool r15 = ini.mode == -1 && ini.bad == 1;
    cg_parse_ini(m2, strlen(m2), &ini);
    CHECK(r7 && r15 && ini.mode == 2 && ini.bad == 0, "Mode 7 and 1.5 refused; Mode=2 with no newline at the end read");
    const char *big = "[MIRROR]\nAmount=1234567890123\nF0Floor=-0.5\nSmoothnessTarget=1.\n";
    cg_parse_ini(big, strlen(big), &ini);
    CHECK(ini.bad == 1 && ini.v[3][2] == -0.5f && ini.v[3][1] == 1.0f && ini.has[3] == 0x06,
          "13 digits refused; -0.5 and '1.' read (cg_sat clamps later)");
    const char nul[] = "[MIRROR]\nAmount=0.5\0\nAmount=0.9\n";
    cg_parse_ini(nul, sizeof(nul) - 1, &ini);
    CHECK(ini.v[3][0] == 0.5f && ini.bad == 0, "stops at a NUL");
    cg_parse_ini("", 0, &ini);
    CHECK(ini.mode == -1 && !ini.has[1] && !ini.has[2] && !ini.has[3] && !ini.unknown && !ini.bad, "empty: nothing");
}

/* ---- 11. the menu's five rows (O9: cg_rows_apply, cg_numbers, cg_parse_rows; FABLE-CGROWS-DESIGN.md 4, 6) ---- */
static void test_rows(void)
{
    const int none[5] = {-1, -1, -1, -1, -1};
    float p[6], lift = -1.0f;
    /* the PC's the_rows_take_the_place_of_the_modes_values: Fresnel 0.35 and Reach 0.1 on mode 2 */
    for (int k = 0; k < 6; k++)
        p[k] = CG_PRESETS[2][k];
    const int fr[5] = {-1, -1, 350, -1, 100};
    CHECK(cg_rows_apply(p, fr), "rows applied");
    float k2[6], kp[6];
    cg_constants(2, nullptr, k2);
    cg_constants(2, p, kp);
    CHECK(kp[0] == k2[0] && kp[1] == k2[1] && kp[3] == k2[3] && fabsf(kp[2] - 0.35f) < 1e-6f && fabsf(kp[4] - 0.1f) < 1e-6f &&
              fabsf(kp[5] - k2[5]) < 1e-3f,
          "Fresnel + Reach rows: the rest the mode's, low 0.1, the slope the mode's (the PC's test)");
    for (int k = 0; k < 6; k++)
        p[k] = CG_PRESETS[3][k];
    CHECK(!cg_rows_apply(p, none) && memcmp(p, CG_PRESETS[3], sizeof(p)) == 0, "all As the mode: nothing changes");
    const int big[5] = {5000, -7, -1, -1, -1};
    CHECK(cg_rows_apply(p, big) && p[0] == 1.0f && p[1] == CG_PRESETS[3][1], "above 1000 is 1; any negative as the mode");
    /* cg_numbers: the precedence params file > rows > ini > preset */
    CHECK(cg_numbers(nullptr, 0.0f, nullptr, 1, none, p, &lift) == CG_SRC_PRESET && memcmp(p, CG_PRESETS[1], sizeof(p)) == 0 &&
              lift == 0.0f,
          "preset alone");
    cg_ini ini;
    const char *t = "[GLOSS]\nF0Floor=0.2\nSmoothnessLow=0.4\nSmoothnessHigh=0.9\nMatteLift=0.5\n";
    cg_parse_ini(t, strlen(t), &ini);
    CHECK(cg_numbers(nullptr, 0.0f, &ini, 1, none, p, &lift) == CG_SRC_INI && p[2] == 0.2f && p[4] == 0.4f && p[5] == 0.9f &&
              lift == 0.5f && p[0] == CG_PRESETS[1][0],
          "ini over the preset");
    CHECK(cg_numbers(nullptr, 0.0f, &ini, 2, none, p, &lift) == CG_SRC_PRESET && memcmp(p, CG_PRESETS[2], sizeof(p)) == 0,
          "a mode the ini does not name: its preset");
    const int f3[5] = {-1, -1, 300, -1, -1};
    CHECK(cg_numbers(nullptr, 0.0f, &ini, 1, f3, p, &lift) == CG_SRC_INI_ROWS && fabsf(p[2] - 0.3f) < 1e-6f && p[4] == 0.4f &&
              lift == 0.5f,
          "a row over the ini's key; As the mode keeps the ini's; the lift stays the ini's");
    const int r2[5] = {-1, -1, -1, -1, 200};
    CHECK(cg_numbers(nullptr, 0.0f, &ini, 1, r2, p, &lift) == CG_SRC_INI_ROWS && fabsf(p[4] - 0.2f) < 1e-6f &&
              fabsf(p[5] - 0.7f) < 1e-6f,
          "Reach over an ini with low + high: the ini's span kept (0.2 .. 0.7)");
    CHECK(cg_numbers(nullptr, 0.0f, nullptr, 3, r2, p, &lift) == CG_SRC_ROWS &&
              fabsf((p[5] - p[4]) - (CG_PRESETS[3][5] - CG_PRESETS[3][4])) < 1e-6f,
          "Reach with no ini: the preset's span kept");
    const float own[6] = {0.5f, 0.9f, 0.1f, 0.2f, 0.3f, 0.6f};
    CHECK(cg_numbers(own, 0.25f, &ini, 1, f3, p, &lift) == CG_SRC_PARAMS && memcmp(p, own, sizeof(p)) == 0 && lift == 0.25f,
          "the params file wins over the rows and the ini (its own lift)");
    /* MatteLift with a Reach row: K's low is reach * (1 - lift), the slope the same */
    cg_numbers(nullptr, 0.0f, &ini, 1, r2, p, &lift);
    float kk[6], kn[6];
    cg_constants(1, p, kk, lift);
    cg_constants(1, p, kn, 0.0f);
    CHECK(fabsf(kk[4] - 0.1f) < 1e-6f && kk[5] == kn[5], "Reach 0.2 with MatteLift 0.5: the ramp starts at 0.1, same slope");
    /* Off stays Off whatever the rows say: the worker writes K for mode 0 with cg_write_k(c, 0, nullptr) */
    cg_constants(0, p, kk, 1.0f);
    CHECK(kk[0] == 0.0f, "Off: amount 0 with rows and a lift");
    /* cg_parse_rows */
    int r[5];
    CHECK(cg_parse_rows("-1 940 -1 400 300\n", r) && r[0] == -1 && r[1] == 940 && r[3] == 400 && r[4] == 300,
          "a good line");
    CHECK(cg_parse_rows("  250\t-1  1200 -9 0 \r\n", r) && r[0] == 250 && r[1] == -1 && r[2] == 1000 && r[3] == -1 && r[4] == 0,
          "spaces, tabs, CRLF; 1200 -> 1000, -9 -> -1");
    CHECK(!cg_parse_rows("1 2 3 4", r) && r[0] == -1 && r[3] == -1 && r[4] == -1, "four numbers: refused, all -1");
    CHECK(!cg_parse_rows("1 2 3 4 5 6", r) && !cg_parse_rows("1 2 x 4 5", r) && !cg_parse_rows("1 2 3 4 5x", r) &&
              !cg_parse_rows("", r) && !cg_parse_rows("- 1 2 3 4", r) && r[2] == -1,
          "six numbers, text, a bare minus, empty: refused");
}

/* ---- 12. the Car preset row (FABLE-CARPRESET-DESIGN) ---- */
static void test_preset(void)
{
    const int none[5] = {-1, -1, -1, -1, -1};
    int r[5], mode, base;
    /* cg_parse_rows7 */
    CHECK(cg_parse_rows7("-1 940 -1 400 300 2 0\n", r, &mode, &base) == 7 && r[1] == 940 && r[4] == 300 && mode == 2 &&
              base == 0,
          "v2 line");
    CHECK(cg_parse_rows7("-1 -1 -1 -1 -1", r, &mode, &base) == 5 && mode == -1 && base == 1 && r[0] == -1, "old line, rows unset");
    CHECK(cg_parse_rows7("-1 940 -1 -1 -1\r\n", r, &mode, &base) == 5 && mode == -1 && base == 0 && r[1] == 940,
          "old line with a row: base menu");
    CHECK(cg_parse_rows7("1 2 3 4", r, &mode, &base) == 0 && r[0] == -1 && mode == -1 && base == 1, "four: refused");
    CHECK(cg_parse_rows7("1 2 3 4 5 6", r, &mode, &base) == 0 && cg_parse_rows7("1 2 3 4 5 6 7 8", r, &mode, &base) == 0 &&
              cg_parse_rows7("", r, &mode, &base) == 0 && cg_parse_rows7("1 2 x 4 5", r, &mode, &base) == 0 &&
              cg_parse_rows7("- 1 2 3 4", r, &mode, &base) == 0 && r[2] == -1,
          "six, eight, empty, text, bare minus: refused");
    CHECK(cg_parse_rows7("5000 -9 0 1 2 7 9", r, &mode, &base) == 7 && r[0] == 1000 && r[1] == -1 && r[2] == 0 && mode == -1 &&
              base == 1,
          "clamps; mode 7 -> -1; base 9 -> 1");
    CHECK(cg_parse_rows7("\t1 2 3 4 5 -3 0", r, &mode, &base) == 7 && mode == -1 && base == 0, "mode -3 -> -1; tabs");
    /* cg_preset_x1000 and the names */
    const int want[4][5] = {{0, 0, 0, 0, 0}, {850, 940, 100, 250, 300}, {1000, 970, 160, 450, 220}, {1000, 990, 250, 700, 150}};
    bool ok = true;
    for (int m = 0; m < 4; m++)
        for (int k = 0; k < 5; k++)
            ok &= cg_preset_x1000(m, k) == want[m][k];
    CHECK(ok, "the presets' numbers in thousandths");
    CHECK(!strcmp(CG_MODE_NAME[1], "Glossy") && !strcmp(CG_MODE_NAME[2], "Very glossy") && !strcmp(CG_MODE_NAME[3], "Mirror"),
          "the PC's names");
    /* cg_pick_of */
    const int ed[5] = {-1, 900, -1, -1, -1}, same[5] = {850, 940, -1, -1, -1};
    CHECK(cg_pick_of(0, 0xe, true, ed, true) == CG_PICK_OFF, "mode 0: Off whatever else");
    CHECK(cg_pick_of(2, 0xe, true, ed, true) == CG_PICK_PARAMS, "params first");
    CHECK(cg_pick_of(2, 0x4, true, ed, false) == CG_PICK_INI, "INI over edited rows");
    CHECK(cg_pick_of(2, 0x2, true, none, false) == 2, "base INI without the mode's bit: the preset");
    CHECK(cg_pick_of(2, 0x4, false, none, false) == 2, "base menu: the ini not in effect");
    CHECK(cg_pick_of(1, 0, false, ed, false) == CG_PICK_CUSTOM, "an edited row: Custom");
    CHECK(cg_pick_of(1, 0, false, same, false) == CG_PICK_GLOSSY, "rows equal to the preset's: the preset");
    CHECK(cg_pick_of(2, 0, false, same, false) == CG_PICK_CUSTOM, "Glossy's numbers on Very glossy: Custom");
    CHECK(cg_pick_of(3, 0, false, none, false) == CG_PICK_MIRROR, "Mirror");
    /* cg_pick_can / cg_pick_step / cg_pick_ini_mode */
    CHECK(cg_pick_can(0, 1, 0, none) && cg_pick_can(3, 1, 0, none) && !cg_pick_can(CG_PICK_INI, 1, 0, none) &&
              cg_pick_can(CG_PICK_INI, 1, 0x8, none) && !cg_pick_can(CG_PICK_CUSTOM, 1, 0, none) &&
              cg_pick_can(CG_PICK_CUSTOM, 1, 0, ed) && !cg_pick_can(CG_PICK_PARAMS, 1, 0xe, ed),
          "can");
    CHECK(cg_pick_step(0, -1, false, 0, 0, none) == 0 && cg_pick_step(3, 1, false, 3, 0, none) == 3 &&
              cg_pick_step(3, 1, false, 3, 0x2, none) == CG_PICK_INI && cg_pick_step(CG_PICK_INI, 1, false, 3, 0x2, none) == CG_PICK_INI,
          "ends held; INI only with bits; Custom skipped unedited");
    CHECK(cg_pick_step(3, 0, true, 3, 0, none) == 0 && cg_pick_step(3, 0, true, 3, 0, ed) == CG_PICK_CUSTOM &&
              cg_pick_step(CG_PICK_CUSTOM, 0, true, 3, 0, ed) == 0,
          "Cross round");
    CHECK(cg_pick_step(CG_PICK_PARAMS, 1, true, 2, 0xe, ed) == CG_PICK_PARAMS && cg_pick_step(CG_PICK_CUSTOM, 1, false, 1, 0, ed) ==
              CG_PICK_CUSTOM,
          "Params never left, never reached");
    CHECK(cg_pick_step(CG_PICK_CUSTOM, -1, false, 1, 0, ed) == CG_PICK_MIRROR, "Left from Custom skips INI without bits");
    CHECK(cg_pick_ini_mode(2, 0x4) == 2 && cg_pick_ini_mode(2, 0xa) == 1 && cg_pick_ini_mode(1, 0) == 0, "ini mode");
    /* the worker's numbers (design D3): base INI + bit -> the ini's, rows ignored; base menu -> rows over the preset */
    cg_ini ini;
    const char *t = "[VERYGLOSSY]\nF0Floor=0.3\nMatteLift=0.5\n";
    cg_parse_ini(t, strlen(t), &ini);
    float p[6], lift = -1.0f;
    CHECK(cg_numbers(nullptr, 0.0f, &ini, 2, nullptr, p, &lift) == CG_SRC_INI && p[2] == 0.3f && lift == 0.5f, "INI: the ini's");
    CHECK(cg_numbers(nullptr, 0.0f, nullptr, 2, ed, p, &lift) == CG_SRC_ROWS && fabsf(p[1] - 0.9f) < 1e-6f && lift == 0.0f &&
              p[2] == CG_PRESETS[2][2],
          "menu: rows over the preset, no lift");
}

/* ---- the llvm-mc listing (the runner's) against our words ---- */
static int check_llvm(const char *path, const char *bin)
{
    FILE *f = fopen(path, "r"), *g = fopen(bin, "rb");
    if (!f || !g)
        return printf("cannot open %s / %s\n", path, bin), 1;
    std::vector<uint8_t> want, got;
    int c;
    while ((c = fgetc(g)) != EOF)
        want.push_back((uint8_t)c);
    char line[512];
    while (fgets(line, sizeof(line), f))
    {
        const char *e = strstr(line, "encoding: [");
        if (!e)
            continue;
        e += 11;
        while (*e && *e != ']')
        {
            unsigned v;
            if (sscanf(e, "0x%x", &v) == 1)
                got.push_back((uint8_t)v);
            const char *n = strchr(e, ',');
            if (!n)
                break;
            e = n + 1;
        }
    }
    fclose(f), fclose(g);
    const bool same = got == want;
    printf("llvm-mc-18: %zu bytes, ours %zu: %s\n", got.size(), want.size(), same ? "identical" : "DIFFERENT");
    if (!same)
        for (size_t i = 0; i < got.size() && i < want.size(); i++)
            if (got[i] != want[i])
            {
                printf("  first difference at byte %zu (instruction %zu)\n", i, i / 4);
                break;
            }
    return same ? 0 : 1;
}

int main(int argc, char **argv)
{
    const char *asm_out = nullptr, *bin_out = nullptr, *llvm_in = nullptr, *ini_in = nullptr;
    for (int i = 1; i + 1 < argc; i += 2)
    {
        if (!strcmp(argv[i], "--asm"))
            asm_out = argv[i + 1];
        else if (!strcmp(argv[i], "--bin"))
            bin_out = argv[i + 1];
        else if (!strcmp(argv[i], "--llvm"))
            llvm_in = argv[i + 1];
        else if (!strcmp(argv[i], "--ini"))
            ini_in = argv[i + 1];
    }
    if (llvm_in)
        return check_llvm(llvm_in, bin_out);
    test_encoder();
    test_block_math();
    test_exp_and_copy();
    test_hash_and_feed();
    test_tables();
    test_state();
    test_controls();
    test_ini(ini_in);
    test_rows();
    test_preset();
    if (asm_out && bin_out)
    {
        static uint32_t w[256];
        static char txt[16384];
        cg_out o = {w, 0, 256, txt, 0, sizeof(txt), false};
        cg_emit_block(&o, {3, 7, 1, 12, 19}, 0x123456789a00ull, 3); /* K's halves not inline constants */
        FILE *a = fopen(asm_out, "w"), *b = fopen(bin_out, "wb");
        if (a && b)
        {
            fputs(txt, a);
            fwrite(w, 4, o.n, b);
        }
        if (a)
            fclose(a);
        if (b)
            fclose(b);
    }
    printf("%s: %d checks, %d failed\n", g_failed ? "FAIL" : "PASS", g_checks, g_failed);
    return g_failed ? 1 : 0;
}
