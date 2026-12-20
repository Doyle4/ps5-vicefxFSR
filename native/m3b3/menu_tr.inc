/* menu_tr.inc - the Trainer pages' pad and values (THIET-KE-TRAINER.md M4; round 2: THIET-KE-TRAINER2.md 3.7). Their
 * rows, the moves between them (tr_nav) and what a press asks for (tr_pad_decide): menu_tr.h; what the presses do:
 * trainer.inc's worker (tr_poll), which applies them twice a second, and its tick (the holds' wants). Included by
 * menu.inc after trainer.inc. */

/* where Circle on TRAINER goes back to (menu.inc's pad, under the pad lock) */
static tr_back g_tr_back = {0, 0};

/* a row's value index for md_view.vals (the menu thread) */
static int tr_row_val(int page, int row)
{
    if (const tr_rowdef *rd = tr_rowdef_of(page, row)) /* round 2: a hold's want, a pick */
    {
        if (rd->hold >= 0)
        {
            const int v = __atomic_load_n(&g_tr_hwant[rd->hold], __ATOMIC_ACQUIRE);
            return v < TR_HOLD_NVALS[rd->hold] ? v : 0;
        }
        if (rd->pick == TR_PICK_WANTED)
            return g_tr_wanted_pick >= 0 && g_tr_wanted_pick <= TR_WANTED_MAX ? g_tr_wanted_pick : 0;
        if (rd->pick == TR_PICK_VEH)
            return g_tr_veh_pick >= 0 && g_tr_veh_pick < TR_NVEH ? g_tr_veh_pick : 0;
        if (rd->pick == TR_PICK_WSET)
            return g_tr_wset_pick >= 0 && g_tr_wset_pick < TR_NWSET ? g_tr_wset_pick : 0;
        return 0;
    }
    if (page == MD_TR)
    {
        if (row == TR_R_PLACE) /* T13 */
            return g_tr_place_pick >= 0 && g_tr_place_pick < TR_NPLACE ? g_tr_place_pick : 0;
        return row == TR_R_SLOT && g_tr_slot >= 0 && g_tr_slot < TR_NSLOTS ? g_tr_slot : 0;
    }
    if (page == MD_TRO)
        switch (row)
        {
        case TR_O_FREEZE:
            return g_tr_freeze_want ? 1 : 0;
        case TR_O_WEATHER:
            return g_tr_wpick >= 0 && g_tr_wpick < TR_NWEATHER ? g_tr_wpick : 0;
        case TR_O_SEASON:
            return g_tr_spick >= 0 && g_tr_spick < TR_NSEASON ? g_tr_spick : 0;
        case TR_O_LIGHT: /* tclight.inc: LOOK ON (shown only) while a Look holds it */
            return tc_row_view();
        default:
            return 0;
        }
    return 0;
}

/* a press on row s of a Trainer page (menu_input, under the pad lock): menu_tr.h decides, this applies */
static void tr_pad(int page, int s, uint32_t pressed)
{
    int count = 0;
    const md_item *items = md_page_items(page, &count);
    if (s < 0 || s >= count)
        return;
    const int d = (pressed & MB_RIGHT) ? 1 : (pressed & MB_LEFT) ? -1 : 0;
    const tr_press p = tr_pad_decide(page, s, items[s], tr_row_val(page, s), d, (pressed & MB_CROSS) != 0);
    switch (p.kind)
    {
    case TR_PK_NONE:
        return;
    case TR_PK_HOUR:
        __atomic_add_fetch(&g_tr_req_hour, p.value, __ATOMIC_ACQ_REL);
        break;
    case TR_PK_FREEZE:
        g_tr_freeze_want = p.value;
        break;
    case TR_PK_PICK:
        if (p.id == TR_PICK_WEATHER)
            g_tr_wpick = p.value, g_tr_pick_n++;
        else if (p.id == TR_PICK_SEASON)
            g_tr_spick = p.value, g_tr_spick_n++;
        else if (p.id == TR_PICK_SLOT)
            g_tr_slot = p.value;
        else if (p.id == TR_PICK_WANTED)
            g_tr_wanted_pick = p.value;
        else if (p.id == TR_PICK_VEH)
            g_tr_veh_pick = p.value, g_tr_veh_pick_n++;
        else if (p.id == TR_PICK_WSET)
            g_tr_wset_pick = p.value;
        else if (p.id == TR_PICK_PLACE)
            g_tr_place_pick = p.value;
        break;
    case TR_PK_REQ:
    {
        volatile uint32_t *const R[TR_REQ_COUNT] = {&g_tr_req_weather, &g_tr_req_clear,  &g_tr_req_season,
                                                    &g_tr_req_wp,      &g_tr_req_goto,   &g_tr_req_save,
                                                    &g_tr_req_switch,  &g_tr_req_heal,   &g_tr_req_wanted,
                                                    &g_tr_req_refill,  &g_tr_req_repair, &g_tr_req_flip,
                                                    &g_tr_req_spawn,   &g_tr_req_wset,   &g_tr_req_place,
                                                    &g_tr_req_wash};
        if (p.id >= 0 && p.id < TR_REQ_COUNT)
            __atomic_add_fetch(R[p.id], 1u, __ATOMIC_ACQ_REL);
        break;
    }
    case TR_PK_HOLD: /* one byte; the tick sees it on its next pass */
        if (p.id >= 0 && p.id < TR_H_COUNT)
            __atomic_store_n(&g_tr_hwant[p.id], (uint8_t)p.value, __ATOMIC_RELEASE);
        break;
    case TR_PK_LIGHT: /* tclight.inc's worker writes it at its next poll */
        if (p.value != tc_row_val())
            tc_row_press();
        break;
    }
    g_menu_change++;
}
