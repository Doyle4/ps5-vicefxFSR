/* stab_card.h - #37 L3 (ps5-fsr4-lite THIET-KE-PCTAB-1217 4.6): the lens picture card over the game's own Settings tab,
 * its pure part. The PC's rule (larp settings_tab.rs: text, collect, picture and its watcher): the cursor is on the row
 * whose about text the game asked for last - that row's card when it is a pictured one, none for another row; a collect
 * hides the card until the next ask; none once the menu's row pool holds fewer places than it did after the last
 * collect (the page is gone). stab.inc feeds it two words the game's threads store (the label the text hook answered
 * last, the pool's count after a collect) and the pool as it is now; tests/stab_test.cpp its own. */
#pragma once
#include <stdint.h>

#include "stab.h"
#include "wlp.h"

#define STAB_CARD_NONE 0xFFFFFFFFu /* the last-label word: nothing of ours asked since the last collect */

/* the card a row of ours has, by its field (wlp.h WLP_K_*; -1: none): the ViceFX menu's pictured rows (wlp_menu.h
 * wlp_row_kind), the same nine of the PC's less its studio, and All lenses */
static inline int stab_card_kind(int field)
{
    switch (field)
    {
    case STAB_F_LENS:
    case STAB_F_LENSALL:
        return WLP_K_LENS;
    case STAB_F_AMT:
        return WLP_K_AMOUNT;
    case STAB_F_ANA:
        return WLP_K_ANA;
    case STAB_F_STREAK:
    case STAB_F_SSTR:
    case STAB_F_SCOL:
        return WLP_K_STREAK;
    case STAB_F_DOF:
        return WLP_K_BLUR;
    case STAB_F_DSTOP:
    case STAB_F_DSCALE:
        return WLP_K_APERTURE;
    default:
        return -1;
    }
}

/* the row (STAB_DEFS index) whose about text is label lab (an index from STAB_LABELS, as the text hook stores it); -1:
 * none asked, or no row's about (a row's name, a value, a section's or a tab's name: no news of the cursor) */
static inline int stab_card_about_row(const stab_pages &P, uint32_t lab)
{
    if (lab == STAB_CARD_NONE || !P.fixed)
        return -1;
    for (int i = 0; i < STAB_NDEFS; i++)
        if (P.row[i].about_lab >= 0 && (uint32_t)P.row[i].about_lab == lab)
            return i;
    return -1;
}

/* the menu thread's view: the row the cursor was last seen on (-1: none since the page came) */
struct stab_card_view
{
    int row;
};
struct stab_card_look
{
    int row;     /* the row whose card is wanted (-1: none) */
    int kind;    /* its card (stab_card_kind; -1 with row -1) */
    bool forget; /* set the last-label word back to STAB_CARD_NONE: the page went, and an old about must not bring the
                    card back over whatever takes the pool next */
};
/* one look. lab: the last-label word; page_taken: the pool's count after the last collect (0: a collect under way, or
 * the pool did not read sanely then); sane, taken: the pool now */
static inline stab_card_look stab_card_step(stab_card_view &v, const stab_pages &P, uint32_t lab, uint32_t page_taken,
                                            bool sane, uint32_t taken)
{
    stab_card_look o = {-1, -1, false};
    if (page_taken == 0u) /* the collect set the word back itself */
    {
        v.row = -1;
        return o;
    }
    if (!sane || taken < page_taken) /* the PC's watcher: fewer places than once our page was there */
    {
        v.row = -1;
        o.forget = lab != STAB_CARD_NONE;
        return o;
    }
    const int r = stab_card_about_row(P, lab);
    if (r >= 0)
        v.row = r;
    else if (lab == STAB_CARD_NONE)
        v.row = -1;
    if (v.row >= 0 && stab_card_kind(STAB_DEFS[v.row].field) >= 0)
        o.row = v.row, o.kind = stab_card_kind(STAB_DEFS[v.row].field);
    return o;
}
