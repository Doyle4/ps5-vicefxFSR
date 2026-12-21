/* ftaa_pick.h - FILM-TAA (FABLE-FILM-TAA-DESIGN.md 8.2-8.5): the worker's decisions for the film over the game's TAA,
 * as plain functions (host-tested by tests/ftaa_pick_test.cpp). fsr4_f4.inc's f4_tick calls them; nothing here reads
 * the console. */
#pragma once
#include <stdint.h>

#define FT_HOLD_NS 2000000000ull /* 8.3: TAA-film wanted this long with no break before its variant is built */

struct ft_in
{
    int chain;     /* f4_tick's want from its FSR4 rules (a table chain, or -1) - FSR4 always wins */
    int taa_var;   /* F4_VAR_TAA */
    bool dead;     /* F4 is off for the session */
    bool have;     /* an upscaler call within the last second */
    bool wanted;   /* wd_taa_want: a film / colour / DOF / lens / lens effect row asks for blocks */
    bool kill;     /* /data/viceFx/ps5-fg-film-taa-off */
    bool failed;   /* the TAA variant failed this pick */
    bool key_ok;   /* the published key's images are a block's (f4_key_shape_ok, render <= output) */
};
/* the chain this moment asks for: FSR4's when it has one, else the TAA variant when the film wants it, else -1 */
static inline int ft_want(const ft_in &in)
{
    if (in.chain >= 0)
        return in.chain;
    if (in.dead || !in.have || !in.wanted || in.kill || in.failed || !in.key_ok)
        return -1;
    return in.taa_var;
}
/* NONE -> may the TAA variant's build start: wanted for FT_HOLD_NS with no break, and the launch settled (F8.5's
 * quiet) when it begins - asked only at the start (go): the build's own compile marks the launch busy */
static inline bool ft_may_start(uint64_t wanted_ns, bool go, bool quiet)
{
    return wanted_ns >= FT_HOLD_NS && (go || quiet);
}
/* READY: the two live words. var: the chain held (a table chain, or taa_var); flag: FSR4 picked (g_f4_flag != 0).
 * A table chain: FSR4's blocks while FSR4 is picked (as before), else TAA-film blocks on it while the film wants them.
 * The TAA variant: only TAA-film blocks. Never both >= 0 */
static inline void ft_live(int var, int taa_var, bool flag, bool wanted, bool kill, int *live, int *taa_live)
{
    const bool tv = var == taa_var;
    *live = !tv && flag ? var : -1;
    *taa_live = (tv || !flag) && wanted && !kill ? var : -1;
}
