// FILM-TAA step 6: the worker's decisions (ftaa_pick.h). Plain C++, no console.
#include "../ftaa_pick.h"
#include <stdio.h>

static int g_fail = 0, g_checks = 0;
#define CHECK(c)                                                                                                       \
    do                                                                                                                 \
    {                                                                                                                  \
        g_checks++;                                                                                                    \
        if (!(c))                                                                                                      \
        {                                                                                                              \
            printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c);                                                         \
            g_fail++;                                                                                                  \
        }                                                                                                              \
    } while (0)

int main(void)
{
    const int TV = 25; /* F4_VAR_TAA stands past the table */
    int combos = 0;
    for (int chain = -1; chain <= 3; chain += 4)
        for (int m = 0; m < 64; m++)
        {
            ft_in in = {};
            in.chain = chain, in.taa_var = TV;
            in.dead = m & 1, in.have = m & 2, in.wanted = m & 4, in.kill = m & 8, in.failed = m & 16, in.key_ok = m & 32;
            const int w = ft_want(in);
            if (chain >= 0)
                CHECK(w == chain); /* FSR4 picked with a chain (or GAME TAA keeping one) never yields TAA */
            else
                CHECK(w == ((!in.dead && in.have && in.wanted && !in.kill && !in.failed && in.key_ok) ? TV : -1));
            combos++;
        }
    /* 8.3: the hold and the quiet gate (asked at the start only) */
    CHECK(!ft_may_start(0, true, true));
    CHECK(!ft_may_start(FT_HOLD_NS - 1, true, true));
    CHECK(ft_may_start(FT_HOLD_NS, false, true));
    CHECK(!ft_may_start(FT_HOLD_NS * 10, false, false)); /* the launch not settled: wait */
    CHECK(ft_may_start(FT_HOLD_NS, true, false));        /* begun: our own compile's busy does not stop it */
    /* the live words: never both, FSR4's as before */
    for (int var = 0; var <= 1; var++)
        for (int m = 0; m < 8; m++)
        {
            const int v = var ? TV : 3;
            const bool flag = m & 1, wanted = m & 2, kill = m & 4;
            int live = 9, tl = 9;
            ft_live(v, TV, flag, wanted, kill, &live, &tl);
            CHECK(live < 0 || tl < 0);
            if (v != TV)
            {
                CHECK(live == (flag ? v : -1));                  /* FSR4's live word exactly as before */
                CHECK(tl == (!flag && wanted && !kill ? v : -1)); /* GAME TAA after FSR4: the chain lent */
            }
            else
            {
                CHECK(live == -1);
                CHECK(tl == (wanted && !kill ? TV : -1)); /* the kill switch wins */
            }
            combos++;
        }
    if (g_fail)
    {
        printf("ftaa_pick_test: %d of %d checks FAILED\n", g_fail, g_checks);
        return 1;
    }
    printf("ftaa_pick_test: %d cases, all %d checks passed\n", combos, g_checks);
    return 0;
}
