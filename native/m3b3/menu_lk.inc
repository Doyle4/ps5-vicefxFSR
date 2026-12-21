/* menu_lk.inc - the ORIGINAL GAME SETTINGS page's pad, values and worker half (ps5-fsr4-lite THIET-KE-VICETUNER-PORT.md 3.2-3.4).
 * Its rows: menu_lk.h; the look tick: lookfx.inc. Included by menu.inc after menu_tr.inc. The pad (menu_input, under
 * the pad lock) changes the values in memory and builds the page again; the worker (lk_poll, from menu_poll twice a
 * second) builds and publishes the look tick's table at once, writes the lock switches at once, and
 * /data/viceFx/ps5-fg-look.txt with /data/viceFx/ps5-fg-look 1 s after the last change. Credits: menu_lk.h. */

static lk_vals g_lk = lk_defaults();     /* the page's values (the pad; the worker reads them under the pad lock) */
static volatile uint32_t g_lk_rev = 0;   /* bumped at every change (the pad) */
static uint32_t g_lk_rev_done = 0;       /* the change last taken (the worker) */
static lk_page_state g_lk_ps = {LK_ST_STOCK}; /* what the page shows besides the values (the worker) */
static bool g_lk_sw_launch = false;      /* /data/viceFx/ps5-fg-look at this launch */
static uint64_t g_lk_save_tsc = 0;       /* look.txt and the switch are due 1 s after this change (0: nothing due) */
static char g_lk_saved[LK_LINE_MAX] = ""; /* the line last written (or read) */
static bool g_lk_table_due = false;      /* a table waits to be published (a tick stayed inside) */
static void lk_hold_sync(void);          /* WMENU3: the Look's hold on the film and Windy Natural (below) */

/* a row's value index for md_view.vals (the menu thread), by the row's place; within the row's pills (a greyed
 * UNAVAILABLE row has one) */
static int lk_view_val(int row)
{
    if (row < 0 || row >= g_lk_count)
        return 0;
    const int x = lk_row_val(g_lk, g_lk_rowid[row]);
    return x >= 0 && x < g_lk_items[row].nvals ? x : 0;
}

/* the switches -> the lock rows */
static void lk_read_locks(lk_vals &v)
{
    v.qlock = flag_on("patch-qualitylock") ? 1 : 0;
    v.llock = flag_on("patch-lodlock") ? 1 : 0;
}

/* menu_install: the thunk's file for the payload, the values from look.txt and the switches, the first table, and
 * the page's rows before the pad hook */
static void lk_load(void)
{
    const bool thunk_ok = lk_publish_thunk();
    g_lk_sw_launch = flag_on(LK_SW);
    lk_vals v = lk_defaults();
    char buf[256]; /* VPVT F4: the longest line is LK_LINE_MAX (was 160) */
    const ssize_t n = menu_read_file(LK_TXT_FILE, buf, sizeof(buf));
    const int fields = n > 0 ? lk_parse(buf, v) : 0;
    lk_read_locks(v);
    /* WMENU3 4.1: an older line ("profile=3 sat=120 ...") is written again in the new form, once, by lk_poll */
    char line[LK_LINE_MAX];
    snprintf(g_lk_saved, sizeof(g_lk_saved), "%.*s", n > 0 ? (int)n : 0, n > 0 ? buf : "");
    const bool rewrite = n > 0 && lk_format(line, sizeof(line), v) > 0 && strcmp(line, g_lk_saved) != 0;
    if (rewrite)
        g_lk_save_tsc = tsc() | 1u;
    lk_table t;
    const uint32_t entries = lk_build_table(v, t);
    (void)lk_publish_table(t); /* no tick runs yet: always published */
    g_lk = v;
    g_lk_ps.state = lk_state(false, false, false, lk_is_stock(v));
    md_build_lk_page(g_lk, g_lk_ps);
    lk_hold_sync(); /* before wf_load: its first publish already has the hold */
    flog(LK_LOG, "look: thunk %p, shared %p%s; look tick %s; %s %s (%d fields%s); profile %d (%s), rows sat %d exp %d "
                 "warm %d bloom %d (x%.2f) grain %d lens %d con %d neon %d black %d hdrw %d shadow %d lod %d far %d "
                 "vig %d stars %d sun %d, %u entries; Quality lock %s, LOD lock %s (the next launch's switches)\n",
         (void *)&lk_thunk, (void *)&g_lk_shared, thunk_ok ? "" : " (NOT written to " LK_THUNK_FILE ")",
         g_lk_sw_launch ? "switched on (/data/viceFx/ps5-fg-look): the payload checks the site" : "off (no /data/viceFx/ps5-fg-look)",
         LK_TXT_FILE, n < 0 ? "not there" : "read", fields, rewrite ? ", an older line: written again" : "", v.profile,
         VT_PRESET_NAMES[v.profile], v.gsat, v.gexp, v.gwarm, v.gbloom, (double)lk_gbloom_mul(v.gbloom), v.ggrain,
         v.glens, v.gcon, v.gneon, v.gblack, v.ghdrw, v.gshadow, v.glod, v.gfar, v.gvig, v.gstars, v.gsun, entries,
         v.qlock ? "ON" : "OFF", v.llock ? "ON" : "OFF");
}

/* WMENU3 3.4: the Look holds the film and Windy Natural, or lets them go; the Look row handed to WINDYLIGHTING. Under
 * the pad lock (or before the pad hook): lk_load, a Look press, lk_poll when the state changes */
static void lk_hold_sync(void)
{
    const bool refused = g_lk_shared.seen && g_lk_shared.fail != LK_FAIL_NONE;
    const bool h = lk_holds(g_lk, refused), changed = (g_wf_hold != 0) != h;
    g_wf_hold = h ? 1 : 0;
    tc_hold_set(h);
    g_wf_look_item = lk_look_item(g_lk, g_lk_ps.state);
    g_wf_look_val = lk_row_val(g_lk, LK_R_LOOK);
    g_wf_light_rs = tc_row_shown() ? tc_row_rs() : -1;
    if (g_wf_built)
    {
        md_build_wf_page(g_wf);
        if (changed)
            wf_publish(g_wf); /* the film's id 0 / back at once (before the first wf_load: wf_load publishes it) */
    }
    if (changed)
        flog(LK_LOG, "look: %s (Look %s)\n", h ? "holds the film and Windy Natural: both OFF, their picks kept"
                                              : "lets the film and Windy Natural go: their picks again",
             VT_PRESET_NAMES[g_lk.profile >= 0 && g_lk.profile < VT_PRESET_COUNT ? g_lk.profile : 0]);
    g_menu_change++;
}

/* a press on row s (menu_input, under the pad lock): the row's id from its place */
static void lk_pad(int s, uint32_t pressed)
{
    if (s < 0 || s >= g_lk_count)
        return;
    const int d = (pressed & MB_RIGHT) ? 1 : (pressed & MB_LEFT) ? -1 : 0;
    if (g_lk_items[s].greyed || !lk_step(g_lk, g_lk_rowid[s], d, (pressed & MB_CROSS) != 0))
        return;
    md_build_lk_page(g_lk, g_lk_ps);
    __atomic_add_fetch(&g_lk_rev, 1u, __ATOMIC_RELEASE);
    lk_hold_sync(); /* the Look row here (a build without WINDYLIGHTING) */
}
/* WINDYLIGHTING's Look row (wf_menu.h WF_R_LOOK; menu.inc, under the pad lock) */
static void lk_look_press(int d, bool cross)
{
    if (!lk_step(g_lk, LK_R_LOOK, d, cross))
        return;
    md_build_lk_page(g_lk, g_lk_ps);
    __atomic_add_fetch(&g_lk_rev, 1u, __ATOMIC_RELEASE);
    lk_hold_sync();
}

/* the row the page was opened from (DESIGN-GAMEBLOOM-1219 commit 3): Tuning's Original game (IT_LOOKWORLD) or
 * Upscaling's (IT_ORIGGAME); the pad, under the pad lock */
static int g_lk_from_page = 1, g_lk_from_id = IT_LOOKWORLD;
static void lk_from(int page, int id)
{
    g_lk_from_page = page, g_lk_from_id = id;
}
/* Circle on the page: back to the row it was opened from (Tuning's, when that row is gone) */
static int lk_back(int *row)
{
    return lk_back_to(g_lk_from_page, g_lk_from_id, row);
}

/* look.txt and /data/viceFx/ps5-fg-look, as the rows are now */
static void lk_save(const lk_vals &v)
{
    char line[LK_LINE_MAX];
    if (lk_format(line, sizeof(line), v) <= 0)
        return;
    const bool stock = lk_is_stock(v); /* no look ON, every row the game's own: no tick at the next launch */
    flag_set(LK_SW, !stock);
    if (strcmp(line, g_lk_saved) != 0)
    {
        const int fd = open(LK_TXT_FILE, O_WRONLY | O_CREAT | O_TRUNC, 0777);
        if (fd >= 0)
        {
            (void)!write(fd, line, strlen(line));
            close(fd);
            snprintf(g_lk_saved, sizeof(g_lk_saved), "%s", line);
        }
        else
            flog(LK_LOG, "look: could not write %s\n", LK_TXT_FILE);
    }
    char shown[LK_LINE_MAX];
    snprintf(shown, sizeof(shown), "%s", line);
    shown[strcspn(shown, "\n")] = 0;
    flog(LK_LOG, "look: profile %d (%s), rows sat %d exp %d warm %d bloom %d (x%.2f) grain %d lens %d, %u entries (%s; "
                 "/data/viceFx/ps5-fg-look %s)\n",
         v.profile, VT_PRESET_NAMES[v.profile >= 0 && v.profile < VT_PRESET_COUNT ? v.profile : 0], v.gsat, v.gexp,
         v.gwarm, v.gbloom, (double)lk_gbloom_mul(v.gbloom), v.ggrain, v.glens, lk_published_count(), shown,
         stock ? "removed: no look tick at the next launch" : "there: the look tick at the next launch");
}

/* the worker: a change -> the table (at once), the lock switches (at once), look.txt (1 s later); the State row */
static void lk_poll(void)
{
    const uint64_t now = tsc();
    const uint32_t rev = __atomic_load_n(&g_lk_rev, __ATOMIC_ACQUIRE);
    mpad_lock();
    const lk_vals v = g_lk;
    mpad_unlock();
    if (rev != g_lk_rev_done)
    {
        g_lk_rev_done = rev;
        g_lk_table_due = true;
        g_lk_save_tsc = now ? now : 1;
        flag_set("patch-qualitylock", v.qlock != 0);
        flag_set("patch-lodlock", v.llock != 0);
    }
    if (g_lk_table_due)
    {
        lk_table t;
        (void)lk_build_table(v, t);
        g_lk_table_due = !lk_publish_table(t);
    }
    if (g_lk_save_tsc && TSC_NS(g_lk_save_tsc, now) >= 1000000000ull)
    {
        g_lk_save_tsc = 0;
        lk_save(v);
    }
    bool tick_in = false;
    const bool ticking = lk_tick_health(now, &tick_in);
    const bool refused = g_lk_shared.seen && g_lk_shared.fail != LK_FAIL_NONE;
    const int st = lk_state(tick_in, ticking, refused, lk_is_stock(v));
    if (st != g_lk_ps.state)
    {
        flog(LK_LOG, "look: State %s -> %s\n", LK_STATE_NAMES[g_lk_ps.state], LK_STATE_NAMES[st]);
        mpad_lock();
        g_lk_ps.state = st;
        md_build_lk_page(g_lk, g_lk_ps);
        lk_hold_sync(); /* the Look row's help; refused: the hold goes */
        mpad_unlock();
    }
}

/* the menu opened: the lock switches as they are now (a profile, settings.txt), unless a press is on its way */
static void lk_on_open(void)
{
    if (__atomic_load_n(&g_lk_rev, __ATOMIC_ACQUIRE) != g_lk_rev_done)
        return;
    lk_read_locks(g_lk);
    md_build_lk_page(g_lk, g_lk_ps);
}
