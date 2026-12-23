/* tc_layout.h - the shape of the title's timecycle data in the running build: how many variables there are, which
 * number each has, and how far apart the samples, regions, cycles and the two frame arrays are.
 *
 * The sources name a variable by its number on 01.002.001 everywhere (the lighting table, ViceTuner's looks, the
 * trainer's rain report). A later game version can add variables in the middle of the list: every number after a new
 * one moves up, and the stores grow. tc_var_now(was) gives a variable's number in the running build, tc_lay() the
 * sizes. On 01.002.001 both give exactly the old values. The other build's numbers are in game_tc_0103.h, PRIVATE like
 * game_build_0103.h and made from the two eboots by native/tools/tc_layout_gen.py; without it (a public tree) that
 * build's timecycle parts stay off (tc_lay_known). Pure C and C++, host-tested (tests/tc_switch_test.cpp). */
#ifndef TC_LAYOUT_H
#define TC_LAYOUT_H
#include <stdint.h>
#include "game_build.h"

#ifndef GB_HAVE_TC_0103
#if GB_HAVE_0103 && defined(__has_include)
#if __has_include("game_tc_0103.h")
#define GB_HAVE_TC_0103 1
#endif
#endif
#endif
#ifndef GB_HAVE_TC_0103
#define GB_HAVE_TC_0103 0
#endif
#if GB_HAVE_TC_0103
#include "game_tc_0103.h"
#endif

#define TC_LAY_SAMPLES 13u /* samples a region, regions a cycle: the same in both builds */
#define TC_LAY_REGIONS 2u
#define TC_LAY_HEAD 0x20u  /* before the first sample; the cycle's hash follows the last, its own 0x20 bytes */

struct tc_lay
{
    uint32_t vars;    /* rows in the variable table */
    uint32_t sample;  /* bytes a sample (u16 in variable order, rounded up) */
    uint32_t region;  /* bytes a region: 13 samples */
    uint32_t hash_at; /* the cycle's name hash */
    uint32_t cycle;   /* bytes a cycle */
    uint32_t ren_off; /* from the first frame array to the second, bytes */
};
#define TC_LAY_OF(vars, sample, ren_off)                                                                               \
    {vars, sample, TC_LAY_SAMPLES * (sample), TC_LAY_HEAD + TC_LAY_REGIONS * TC_LAY_SAMPLES * (sample),                \
     2u * TC_LAY_HEAD + TC_LAY_REGIONS * TC_LAY_SAMPLES * (sample), ren_off}
static const struct tc_lay TC_LAY_0102 = TC_LAY_OF(1407u, 0xb00u, 0x16c0u);
#if GB_HAVE_TC_0103
static const struct tc_lay TC_LAY_0103 = TC_LAY_OF(GB_0103_TC_VARS, GB_0103_TC_SAMPLE, GB_0103_TC_REN_OFF);
#endif

/* the running build's shape is known: without it nothing that names a variable may read or write */
static inline int tc_lay_known(void)
{
    return g_gb == GB_0102 || (GB_HAVE_TC_0103 && g_gb == 1);
}
static inline const struct tc_lay *tc_lay_now(void)
{
#if GB_HAVE_TC_0103
    if (g_gb == GB_0103)
        return &TC_LAY_0103;
#endif
    return &TC_LAY_0102;
}
/* a variable's number in the running build, from its number on 01.002.001. The new build's added variables are listed
 * by their own numbers, lowest first: each one at or below the number so far pushes it one up */
static inline uint32_t tc_var_now(uint32_t was)
{
#if GB_HAVE_TC_0103
    if (g_gb == GB_0103)
        for (uint32_t i = 0; i < sizeof(GB_0103_TC_ADDED) / sizeof(GB_0103_TC_ADDED[0]) && was >= GB_0103_TC_ADDED[i]; i++)
            was++;
#endif
    return was;
}
#endif
