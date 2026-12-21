/* wf_a.h - WindyFilm's k from the game's own tonemap (PROMPT-4-WINDYFILM-K-1216, the PC's fix 77229ec): the pure part,
 * host-tested in tests/wf_film_test.cpp (test_a).
 *
 * The game's tonemap computes (picture x A + bloom) x r: r its exposure (the 1 x 1 texel at the upscaler's inputs
 * +0x30, (r, log2 r, the target log2, 0), read each block by fsr4_f4.inc f4_game_exposure), A the scale the picture is
 * stored at - the first dword of a 16-byte buffer {A, 1/A, B, 1/B} a 1 x 1 x 1 compute writes in the same frame and
 * the tonemap's pixel shader reads. So the film's light is the picture x A x r, and its middle grey (the game's 0.30
 * before the tonemap) goes to the film's 0.18 with x 0.6: k = A x r x 0.6. On the PC: noon r 0.00027, A 255.9, k 0.044;
 * 18:20 r 0.033, A 47.5, k 0.99; 22:00 r 1.1, A 8.0, k 4.4 - 5.1 (night about 100 x noon, as it must be).
 *
 * The PS5's shaders are not the Xbox's: A's buffer is found at run time (fsr4_f4.inc wfa_*). The status thread scans
 * the memory around the texel (WF_A_TICK a second, off the render thread) for quads that read as {A, 1/A, B, 1/B};
 * the render thread reads each candidate again (WF_A_PERBLK a block, in turn) - by its offset from the texel (a
 * per-frame buffer moves with it; the texel has two places, one a frame) and at its own address - and the candidate
 * that keeps the pattern at both of the texel's places is A: alone, or the only one of those whose A has moved (a
 * size or a constant never does). Until then (or when its reads go bad) the film keeps the old k (wf_k.h).
 * /data/viceFx/ps5-fg-film-aoff puts A by hand (bytes from the texel; 0: A off, the old k). */
#pragma once
#include <math.h>
#include <stdint.h>

#define WF_A_K 0.6f                  /* the game's middle grey 0.30 (no film, before the tonemap) -> the film's 0.18 */
/* Fable 12-17 (FABLE-WINDYFILM-K-INDOOR-1217.md): the PS5's own constant. Four console shots with A found (FG ON,
 * 12-16 18:45 - 18:52) give A x r x 0.70 within 0.07 stop of the k meter; the PC's 0.6 sits 0.2 stop low there.
 * /data/viceFx/ps5-fg-film-ak trims it without a build */
#define WF_A_K_PS5 0.70f
#define WF_A_TRUST 1.5f       /* stops: an A whose k is further than this from the r-curve's is not trusted */
#define WF_A_MIXBLK 32u       /* blocks the ease between the curve's k and A's takes (about 1 s) */
#define WF_A_UNTRUSTRUN 64u   /* untrusted blocks in a row that drop a found A (and start the search again) */
#define WF_A_HALF (32ll << 20)       /* the scan: the texel's address +- this */
#define WF_A_TICK (2u << 20)         /* scanned a second (the status thread) */
#define WF_A_CHUNK (64u << 10)       /* each asked of sceKernelQueryMemoryProtection before it is read */
#define WF_A_NCAND 64                /* candidates kept */
#define WF_A_PERBLK 16u              /* candidates read again at one block (render thread), in turn */
#define WF_A_HITS 24u                /* reads that keep the pattern before a candidate counts */
#define WF_A_PRUNE 32u               /* reads after which a way (offset / address) that mostly fails is no longer read */
#define WF_A_SWEEPS 6u               /* full scans before the scan stops (the candidates are still read) */
#define WF_A_BADRUN 64u              /* bad reads in a row that drop a found A (and start the search again) */
#define WF_A_KMIN 0.005f             /* a k outside this is not A's (a scale that is not the picture's) */
#define WF_A_KMAX 50.0f

/* four floats that read as {A, 1/A, B, 1/B}: positive, finite, each pair's product 1 (float rounding), not all ones,
 * and not a size pair (both whole numbers of 64 and up: {3840, 1/3840, 2160, 1/2160} is in many constant buffers) */
static inline bool wf_a_quad(const float q[4])
{
    for (int i = 0; i < 4; i++)
        if (!(q[i] > 0.0f) || isinf(q[i])) /* NaN fails > 0 */
            return false;
    if (!(q[0] >= 1.0f && q[0] <= 65536.0f) || !(q[2] >= 1.0f / 1048576.0f && q[2] <= 1048576.0f)) /* A: a gain */
        return false;
    if (fabsf(q[0] * q[1] - 1.0f) > 2e-4f || fabsf(q[2] * q[3] - 1.0f) > 2e-4f)
        return false;
    if (q[0] == 1.0f && q[2] == 1.0f)
        return false;
    if (q[0] >= 64.0f && q[2] >= 64.0f && q[0] == floorf(q[0]) && q[2] == floorf(q[2]))
        return false;
    return true;
}
/* k = A x r x kc (the PC's 0.6, the PS5's WF_A_K_PS5), or 0 (keep the old k) when it is outside what a picture's
 * scale can give */
static inline float wf_a_k(float A, float r, float kc = WF_A_K)
{
    const float k = A * r * kc;
    return k >= WF_A_KMIN && k <= WF_A_KMAX ? k : 0.0f; /* NaN: 0 */
}
/* the quad's shape on the PS5, as every console read had it (12-16, ten reads): {A, 1/A, 8, 0.125}, A at least 4 and
 * at most 1024 - B is A's floor (8, the PC's night A too) */
static inline bool wf_a_ps5(const float q[4])
{
    return wf_a_quad(q) && q[2] == 8.0f && q[3] == 0.125f && q[0] >= 4.0f && q[0] <= 1024.0f;
}
/* A's k is trusted while it is within WF_A_TRUST stops of the r-curve's (the curve is within 0.26 stop outdoors and
 * 0.75 indoors, so a real A never fails this; a wrong quad does as soon as r moves) */
static inline bool wf_a_trust(float kA, float kR)
{
    if (!(kA > 0.0f) || !(kR > 0.0f) || isinf(kA) || isinf(kR))
        return false;
    return fabsf(log2f(kA / kR)) <= WF_A_TRUST;
}
/* the blend's weight: 1 / WF_A_MIXBLK a block toward 1 while trusted, toward 0 while not */
static inline float wf_a_mix(float w, bool trusted)
{
    w += trusted ? 1.0f / (float)WF_A_MIXBLK : -1.0f / (float)WF_A_MIXBLK;
    return w < 0.0f ? 0.0f : w > 1.0f ? 1.0f : w;
}
/* k between the curve's and A's, in stops; w 0: the curve's bit for bit, w 1: A's */
static inline float wf_a_kmix(float kR, float kA, float w)
{
    if (!(w > 0.0f) || !(kA > 0.0f))
        return kR;
    if (w >= 1.0f)
        return kA;
    return exp2f((1.0f - w) * log2f(kR) + w * log2f(kA));
}
/* a candidate: its offset from the texel at the scan, its own address; reads that kept the pattern / did not, by
 * offset (o) and at the address (a); which of the texel's places (bits, wf_a_base) they kept it at; how often A moved */
struct wf_acand
{
    int64_t off;
    uint64_t abs;
    uint32_t ho, mo, ha, ma, bo, ba, vary;
    float q[4];
};
/* a way that mostly fails is not read any more (its reads cost a syscall each when the memory is not mapped) */
static inline bool wf_a_pruned(uint32_t hits, uint32_t miss)
{
    return miss >= WF_A_PRUNE && hits * 8u < miss;
}
static inline bool wf_a_good(uint32_t hits, uint32_t miss, uint32_t bases)
{
    return hits >= WF_A_HITS && miss * 32u <= hits && __builtin_popcount(bases) >= 2;
}
/* the candidate to lock on (Fable 12-17: A's buffer is a ping-pong pair, and once both copies had moved the old rule
 * never picked - the 12-16 lock was luck). The good ones hold (by offset or at their address) with a k in range at the
 * r now; they group by A (within 5 %): one group, or the only group with a member whose A has moved, is A's; its member
 * with the most reads kept at its address (then by offset, then the first) is picked. -1 when no group, or more than one,
 * is that (*n_good: how many hold; *mode: 1 by offset, 2 at its address) */
static inline int wf_a_pick(const wf_acand *c, int n, float r, int *mode, int *n_good, float kc = WF_A_K)
{
    int idx[WF_A_NCAND], md[WF_A_NCAND], grp[WF_A_NCAND], ng = 0, ngrp = 0;
    float ga_[WF_A_NCAND];
    bool moved[WF_A_NCAND];
    for (int i = 0; i < n && ng < WF_A_NCAND; i++)
    {
        const bool go = wf_a_good(c[i].ho, c[i].mo, c[i].bo), ga = wf_a_good(c[i].ha, c[i].ma, c[i].ba);
        if ((!go && !ga) || wf_a_k(c[i].q[0], r, kc) <= 0.0f)
            continue;
        const float A = c[i].q[0];
        int g = -1;
        for (int j = 0; j < ngrp && g < 0; j++)
            if (fabsf(A - ga_[j]) <= 0.05f * (A > ga_[j] ? A : ga_[j]))
                g = j;
        if (g < 0)
            g = ngrp, ga_[ngrp] = A, moved[ngrp] = false, ngrp++;
        moved[g] = moved[g] || c[i].vary != 0u;
        idx[ng] = i, md[ng] = go ? 1 : 2, grp[ng] = g, ng++;
    }
    *n_good = ng;
    *mode = 0;
    int chosen = -1;
    if (ngrp == 1)
        chosen = 0;
    else
    {
        int nm = 0;
        for (int j = 0; j < ngrp; j++)
            if (moved[j])
                nm++, chosen = j;
        chosen = nm == 1 ? chosen : -1;
    }
    if (chosen < 0)
        return -1;
    int best = -1;
    for (int j = 0; j < ng; j++)
    {
        if (grp[j] != chosen)
            continue;
        const wf_acand &a = c[idx[j]];
        if (best < 0 || a.ha > c[idx[best]].ha || (a.ha == c[idx[best]].ha && a.ho > c[idx[best]].ho))
            best = j;
    }
    *mode = md[best];
    return idx[best];
}
/* the texel's place as an index 0..3 (bit in bo / ba): a new place takes a free slot, the fifth and on share slot 3 */
static inline uint32_t wf_a_base(uint64_t *bases, uint32_t *nb, uint64_t base)
{
    for (uint32_t i = 0; i < *nb; i++)
        if (bases[i] == base)
            return i;
    if (*nb < 4u)
    {
        bases[*nb] = base;
        return (*nb)++;
    }
    return 3u;
}
