/* tclight.inc - the GTA VI lighting switch (the lighting handoff of 2026-12-16, part B): the mod's lighting (NH9iG) or
 * the game's own, live, by rewriting the values the title keeps in its timecycle store; the next frame's blend uses
 * them. No title code is changed, nothing is reloaded.
 * Included by menu.inc after menu_lk.inc; tc_load from menu_install, tc_poll from menu_poll (the worker, twice a
 * second); the row's page calls tc_row_* (the pad) and reads tc_row_* (the page). The pure pieces and the store's layout:
 * tc_switch.h; the table: /tmp/tc_table_data.h (gen_tc_table_h.py, setup.sh - private, empty unless the build is given
 * TC_TABLE=<.tctg>; with it empty this file does nothing and the row is not shown).
 *
 * Step 1 (tcl1, all17) only read. Step 2 writes, under these rules (the handoff 4.2, timecycle_switch.rs):
 * - at launch the table must agree with the title's own var table (every var's index and name hash), else nothing ever;
 * - a write is a look first: every entry in a loaded cycle must hold the game's half or the mod's (an entry in a cycle
 *   not loaded is skipped); one that holds neither and NOTHING is written, now or at any later look, until a look is
 *   clean again;
 * - only aligned u16 stores where the value is not already the wanted one, from this worker (inside the game process,
 *   off the render thread), after sceKernelQueryMemoryProtection says the whole range is mapped readable + writable;
 * - the row at GAME with nothing of ours written this launch writes nothing (the stock game is left alone);
 * - every 5 s a look again: a cycle the title loaded since (or loaded again) gets the row's lighting too.
 * The row's pick is kept in /data/viceFx/ps5-fg-tclight (there = NH9iG), applied once the store is loaded at the next launch.
 * Crash guard (F4t's pattern, tc_guard_start / tc_guard_after): /data/viceFx/ps5-fg-tclight-writing is made before every
 * write and taken away TC_GUARD_HOLD_NS after the last one; no write without it. A launch that finds it applies no
 * NH9iG and takes /data/viceFx/ps5-fg-tclight away (else a write that crashed the game would come back at every launch).
 * Log: /data/viceFx/ps5-framegen-logs/ps5-tclight.txt, a line each time something changes. */
#include "tc_switch.h"
#include "tc_table_data.h"

#define TC_LOG "/data/viceFx/ps5-framegen-logs/ps5-tclight.txt"
#define TC_SW "tclight"          /* /data/viceFx/ps5-fg-tclight: the row at NH9iG */
#define TC_LOOK_NS 5000000000ull /* a look every 5 s (at once after a press) */
#define TC_LOG_MAX 160           /* lines a launch (the looks go on after it, unlogged) */
#define TC_NEITHER_SHOWN 8       /* "neither" entries shown in full, per change */
#define TC_GUARD "/data/viceFx/ps5-fg-tclight-writing" /* there from right before a write to TC_GUARD_HOLD_NS after it */
#define TC_GUARD_HOLD_NS 5000000000ull          /* the frames that blend the new values */

static volatile int g_tc_want = 0;     /* the row: 1 NH9iG, 0 the game's (the pad writes, the worker reads) */
static volatile uint32_t g_tc_rev = 0; /* bumped at every press */
static volatile int g_tc_rs = TC_RS_OFF; /* the row's state (the worker writes, the page reads) */
static volatile int g_tc_hold = 0;       /* WMENU3: a Look holds the lighting at the game's (menu_lk.inc lk_hold_sync) */

#if TC_TAB_PRESENT
static bool g_tc_ok = false;         /* the table is in and agrees with the var table */
static bool g_tc_nowrite = false;    /* the store was not writable once: no more tries this launch */
static uint32_t g_tc_rev_done = 0;   /* the press last taken */
static int g_tc_wrote = TC_W_NONE;   /* what this launch last wrote */
static uint64_t g_tc_next = 0;       /* tsc of the next look */
static uint64_t g_tc_store_seen = 0; /* the store and count last logged */
static uint32_t g_tc_count_seen = 0;
static int g_tc_wait_seen = -1;      /* the last "not yet" reason logged */
static tc_seen g_tc_last = {};
static bool g_tc_have_last = false;
static int g_tc_lines = 0;
static uint32_t g_tc_looks = 0;
static bool g_tc_marked = false;     /* TC_GUARD is there (made by this launch) */
static uint64_t g_tc_mark_until = 0; /* tsc it goes at */

static void tc_log(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
static void tc_log(const char *fmt, ...)
{
    if (g_tc_lines > TC_LOG_MAX)
        return;
    char msg[1000];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(msg, sizeof(msg), fmt, ap);
    va_end(ap);
    if (g_tc_lines++ == TC_LOG_MAX)
        flog(TC_LOG, "tclight: %d lines - the log stops here; the looks go on\n", TC_LOG_MAX);
    else
        flog(TC_LOG, "%s", msg);
}

/* [p, p + n) mapped with every bit of `need` (1 read, 2 write), over as many mappings as it spans */
static bool tc_mapped(uint64_t p, uint64_t n, uint32_t need)
{
    if (!sceKernelQueryMemoryProtection || p < 0x10000ull || n == 0 || p + n < p || p + n > 0x0000800000000000ull)
        return false;
    for (int k = 0; k < 64 && n; k++)
    {
        void *start = nullptr, *end = nullptr;
        uint32_t prot = 0;
        if (sceKernelQueryMemoryProtection((void *)(uintptr_t)p, &start, &end, &prot) != 0)
            return false;
        const uint64_t s = (uint64_t)(uintptr_t)start, e = (uint64_t)(uintptr_t)end;
        if ((prot & need) != need || s > p || e <= p)
            return false;
        const uint64_t take = e - p >= n ? n : e - p;
        p += take, n -= take;
    }
    return n == 0;
}
static bool tc_readable(uint64_t p, uint64_t n)
{
    return tc_mapped(p, n, 1u);
}

/* the crash guard: made / taken away on /data at once (not through the switch cache: it must be there before the
 * stores) */
static bool tc_guard_make(void)
{
    struct stat st;
    (void)mkdir(TC_GUARD, 0777);
    return stat(TC_GUARD, &st) == 0;
}
static void tc_guard_drop(void)
{
    if (rmdir(TC_GUARD) != 0)
        (void)unlink(TC_GUARD);
}
#endif

/* ---- the row (the pad, under its lock; the page) ---- */
/* the row is there: a table in this build */
static inline bool tc_row_shown(void)
{
    return TC_TAB_PRESENT != 0;
}
/* 1 NH9iG, 0 the game's */
static inline int tc_row_val(void)
{
    return g_tc_want ? 1 : 0;
}
static inline int tc_row_rs(void)
{
    return tc_row_shown_state(g_tc_rs, g_tc_hold != 0);
}
/* the value the pages show: 2 (LOOK ON, shown only) while a Look holds, else the pick */
static inline int tc_row_view(void)
{
    return tc_row_rs() == TC_RS_HELD ? 2 : tc_row_val();
}
/* a press (Left, Right or Cross): the other lighting; the worker writes it at its next poll (<= 0.5 s). Nothing while
 * a Look holds (the row is greyed there too) */
static inline void tc_row_press(void)
{
    if (g_tc_hold)
        return;
    g_tc_want = g_tc_want ? 0 : 1;
    __atomic_add_fetch(&g_tc_rev, 1u, __ATOMIC_RELEASE);
}
/* WMENU3: a Look holds the lighting (the game's own runs; the pick and its switch are kept), or lets it go. The worker
 * looks at once, as after a press */
static inline void tc_hold_set(bool held)
{
    if ((g_tc_hold != 0) == held)
        return;
    g_tc_hold = held ? 1 : 0;
    __atomic_add_fetch(&g_tc_rev, 1u, __ATOMIC_RELEASE);
}

/* menu_install: the table against the title's var table, the row's pick from the switch */
static void tc_load(void)
{
#if !TC_TAB_PRESENT
    flog(TC_LOG, "tclight: no lighting table in this build - nothing to do\n");
#else
    const tc_table &t = k_tc_table;
    struct stat st;
    const bool marker = stat(TC_GUARD, &st) == 0, sw = flag_on(TC_SW);
    if (marker)
        tc_guard_drop();
    const tc_start_out so = tc_guard_start(marker, sw);
    if (so.clear_sw)
    {
        flag_set(TC_SW, false); /* the cache */
        if (rmdir("/data/viceFx/ps5-fg-" TC_SW) != 0)
            (void)unlink("/data/viceFx/ps5-fg-" TC_SW); /* and on /data now, should this launch stop again soon */
    }
    g_tc_want = so.want ? 1 : 0;
    /* hotfix 1.0.1 (owner 12-20): while the film rows' files are older than WF_FILES_VER 4 (wf_film.h; menu_install runs
     * this before wf_load, which writes the version once the rows are written), the row starts at NH9iG - unless the
     * crash guard just took it away */
    const bool hf101 = !so.why && wf_read_num(WF_FILE_VER, 0) < WF_FILES_VER;
    if (hf101 && !g_tc_want)
    {
        g_tc_want = 1;
        flag_set(TC_SW, true);
        tc_log("tclight: hotfix - the film files are older than version %d: the row starts at NH9iG (Windy Natural 1.0)\n",
               WF_FILES_VER);
    }
    tc_log("tclight: step 2 (writes, crash guard). Table %s (sha %s): %u values in %u cycles, %u vars; the row at %s "
           "(/data/viceFx/ps5-fg-" TC_SW " %s)\n",
           t.label, TC_TAB_SHA, t.n, t.ncyc, t.nvars, g_tc_want ? "NH9iG" : "GAME",
           so.clear_sw ? "taken away" : sw ? "there" : "not there");
    if (so.why)
        tc_log("tclight: " TC_GUARD " was there at launch: %s. The row starts at GAME; a press tries again\n", so.why);
    for (uint32_t k = 0; k < t.n; k++)
        if (!tc_fits(t.e[k], t.ncyc))
        {
            tc_log("tclight: entry %u is outside the store (var %u region %u sample %u cycle %u) - off\n", k, t.e[k].var,
                   tc_region(t.e[k]), tc_sample(t.e[k]), t.e[k].cyc);
            return;
        }
    if (!tc_lay_known())
    {
        tc_log("tclight: the timecycle data's shape on %s is not known to this build - off\n", gb_version());
        return;
    }
    const uint64_t vt = GAME_BASE + GB(TC_VA_VARS);
    if (!tc_readable(vt, (uint64_t)tc_lay_now()->vars * TC_VAR_ROW))
    {
        tc_log("tclight: the var table at %#llx is not readable - off\n", (unsigned long long)vt);
        return;
    }
    uint32_t bad = 0;
    if (!tc_vars_agree((const volatile uint8_t *)(uintptr_t)vt, t, &bad))
    {
        const tc_var &v = t.vars[bad];
        const uint32_t vn = tc_var_now(v.index);
        const volatile uint32_t *row = (const volatile uint32_t *)(uintptr_t)(vt + (uint64_t)vn * TC_VAR_ROW);
        tc_log("tclight: the game's var table disagrees at var %u: holds index %u hash %#010x, the table wants hash %#010x "
               "- another game build? off\n",
               vn, vn < tc_lay_now()->vars ? row[0] : 0u, vn < tc_lay_now()->vars ? row[1] : 0u, v.hash);
        return;
    }
    const bool g_ok = tc_readable(GAME_BASE + GB(TC_VA_STORE), 8) && tc_readable(GAME_BASE + GB(TC_VA_COUNT), 2) &&
                      tc_readable(GAME_BASE + GB(TC_VA_REGION), 4);
    if (!g_ok)
    {
        tc_log("tclight: the store's globals (%#llx, %#llx, %#llx) are not readable - off\n",
               (unsigned long long)(GAME_BASE + GB(TC_VA_STORE)), (unsigned long long)(GAME_BASE + GB(TC_VA_COUNT)),
               (unsigned long long)(GAME_BASE + GB(TC_VA_REGION)));
        return;
    }
    g_tc_ok = true;
    g_tc_rs = TC_RS_WAIT;
    g_tc_rev_done = __atomic_load_n(&g_tc_rev, __ATOMIC_ACQUIRE);
    tc_log("tclight: the game's var table agrees with all %u vars; store pointer now %#llx, cycles %u. A look every %llu s "
           "from now on\n",
           t.nvars, (unsigned long long)*(volatile uint64_t *)(uintptr_t)(GAME_BASE + GB(TC_VA_STORE)),
           (unsigned)*(volatile uint16_t *)(uintptr_t)(GAME_BASE + GB(TC_VA_COUNT)), TC_LOOK_NS / 1000000000ull);
#endif
}

#if TC_TAB_PRESENT
/* "not yet" reasons, logged once each time they change */
enum
{
    TC_WT_NOSTORE,
    TC_WT_NOCOUNT,
    TC_WT_UNREADABLE,
    TC_WT_LOOKED
};
static void tc_wait(int why, const char *fmt, ...) __attribute__((format(printf, 2, 3)));
static void tc_wait(int why, const char *fmt, ...)
{
    if (why != TC_WT_LOOKED)
        g_tc_rs = g_tc_nowrite ? TC_RS_OFF : TC_RS_WAIT;
    if (why == g_tc_wait_seen)
        return;
    g_tc_wait_seen = why;
    char msg[400];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(msg, sizeof(msg), fmt, ap);
    va_end(ap);
    tc_log("%s", msg);
}

/* the store's cycles, one line */
static void tc_log_cycles(const volatile uint8_t *store, uint32_t count, uint64_t cap, int32_t region)
{
    char list[TC_MAX_CYCLES * 11 + 8];
    size_t o = 0;
    list[0] = 0;
    for (uint32_t i = 0; i < count && i < TC_MAX_CYCLES && o + 12 < sizeof(list); i++)
        o += (size_t)snprintf(list + o, sizeof(list) - o, " %08x", tc_cycle_hash(store, i));
    tc_log("tclight: store %#llx (the qword before it: %llu%s), %u cycles, forced region %d; their hashes:%s\n",
           (unsigned long long)(uintptr_t)store, (unsigned long long)cap, cap == TC_STORE_CAP ? ", as expected" : ", NOT 64",
           count, region, list);
}

/* the "neither" entries, up to TC_NEITHER_SHOWN of them (a second pass: read only) */
static void tc_log_neither(const volatile uint8_t *store, const tc_table &t, const tc_seen &s)
{
    int shown = 0;
    for (uint32_t k = 0; k < t.n && shown < TC_NEITHER_SHOWN; k++)
    {
        const tc_entry &e = t.e[k];
        if (e.cyc >= TC_MAX_CYCLES || s.at[e.cyc] < 0)
            continue;
        const uint16_t now = *(const volatile uint16_t *)(store + tc_offset((uint32_t)s.at[e.cyc], e));
        if (now == e.mod_half || now == e.game_half)
            continue;
        tc_log("tclight:   neither: entry %u cycle %08x (store #%d) region %u sample %u var %u holds %#06x, game %#06x, "
               "mod %#06x\n",
               k, t.cycles[e.cyc], s.at[e.cyc], tc_region(e), tc_sample(e), e.var, now, e.game_half, e.mod_half);
        shown++;
    }
}

/* the look's counts, one line (and the "neither" ones) */
static void tc_log_seen(const volatile uint8_t *st, const tc_table &t, const tc_seen &s, uint64_t us, const char *why)
{
    char miss[600];
    size_t o = 0;
    miss[0] = 0;
    for (uint32_t c = 0; c < t.ncyc && c < TC_MAX_CYCLES && o + 24 < sizeof(miss); c++)
        if (s.at[c] < 0)
            o += (size_t)snprintf(miss + o, sizeof(miss) - o, "%s%08x (%u)", o ? ", " : "", t.cycles[c], s.miss[c]);
    const int v = tc_verdict(s);
    tc_log("tclight: %s %u (%llu us): of %u values %u hold the game's, %u the mod's, %u neither, %u are in cycles not "
           "loaded%s%s%s; %u table cycles found twice -> %s%s\n",
           why, g_tc_looks, (unsigned long long)us, t.n, s.games, s.mods, s.other, s.missing, o ? " [not loaded: " : "",
           miss, o ? "]" : "", s.dup, TC_V_NAMES[v],
           v == TC_V_NEITHER ? " = STOP: the layout is not the handoff's, nothing is written" : "");
    if (s.other)
        tc_log_neither(st, t, s);
}
#endif

/* the worker, twice a second: a press at once, else a look every 5 s; a write when tc_decide says so */
static void tc_poll(void)
{
#if TC_TAB_PRESENT
    if (!g_tc_ok)
        return;
    const uint64_t now = tsc();
    if (g_tc_marked && (int64_t)(now - g_tc_mark_until) >= 0)
    {
        g_tc_marked = false;
        tc_guard_drop();
        tc_log("tclight: guard taken away (%llu s after the last write, the game still running)\n",
               TC_GUARD_HOLD_NS / 1000000000ull);
    }
    const uint32_t rev = __atomic_load_n(&g_tc_rev, __ATOMIC_ACQUIRE);
    const bool pressed = rev != g_tc_rev_done;
    if (!pressed && g_tc_next && (int64_t)(now - g_tc_next) < 0)
        return;
    g_tc_next = now + NS_TO_TSC(TC_LOOK_NS);
    const bool pick = g_tc_want != 0, held = g_tc_hold != 0, want = pick && !held; /* WMENU3: a Look holds it at GAME */
    if (pressed)
    {
        g_tc_rev_done = rev;
        flag_set(TC_SW, pick); /* the next launch's pick: the row's, held or not */
        tc_log("tclight: the row -> %s%s\n", want ? "NH9iG" : "GAME",
               !held ? "" : pick ? " (held by a Look; the pick NH9iG kept)" : " (held by a Look)");
    }
    const uint64_t store = *(volatile uint64_t *)(uintptr_t)(GAME_BASE + GB(TC_VA_STORE));
    const uint32_t count = *(volatile uint16_t *)(uintptr_t)(GAME_BASE + GB(TC_VA_COUNT));
    const int32_t region = *(volatile int32_t *)(uintptr_t)(GAME_BASE + GB(TC_VA_REGION));
    if (!store)
        return tc_wait(TC_WT_NOSTORE, "tclight: no store yet (pointer 0, cycles %u)\n", count);
    if (!count)
        return tc_wait(TC_WT_NOCOUNT, "tclight: store %#llx, no cycles loaded yet\n", (unsigned long long)store);
    const uint32_t n = count < TC_MAX_CYCLES ? count : TC_MAX_CYCLES;
    const uint64_t lo = store - 0x20u, len = 0x20u + (uint64_t)n * tc_lay_now()->cycle;
    if (!tc_readable(lo, len))
        return tc_wait(TC_WT_UNREADABLE, "tclight: store %#llx with %u cycles is not readable as a whole - not looked at\n",
                       (unsigned long long)store, count);
    g_tc_wait_seen = TC_WT_LOOKED;
    volatile uint8_t *st = (volatile uint8_t *)(uintptr_t)store;
    const uint64_t cap = *(const volatile uint64_t *)(st - 8);
    const tc_table &t = k_tc_table;
    const bool moved = store != g_tc_store_seen || count != g_tc_count_seen;
    if (moved)
    {
        g_tc_store_seen = store, g_tc_count_seen = count;
        if (count > TC_MAX_CYCLES)
            tc_log("tclight: the title says %u cycles; only the first %u are looked at\n", count, TC_MAX_CYCLES);
        tc_log_cycles(st, count, cap, region);
    }
    tc_seen s;
    uint64_t t0 = tsc();
    tc_look(st, count, t, &s);
    uint64_t us = TSC_NS(t0, tsc()) / 1000ull;
    g_tc_looks++;
    const int v = tc_verdict(s);
    if (!g_tc_have_last || moved || !tc_same(s, g_tc_last))
        tc_log_seen(st, t, s, us, "look");
    g_tc_last = s, g_tc_have_last = true;
    const bool usable = !g_tc_nowrite && cap == TC_STORE_CAP; /* the allocation's capacity word as the code writes it */
    int rs = tc_row_state(usable, v, true);
    const int act = usable ? tc_decide(want, g_tc_wrote, v) : TC_DO_NOTHING;
    if (act != TC_DO_NOTHING)
    {
        if (!tc_mapped(lo, len, 3u))
        {
            g_tc_nowrite = true, rs = TC_RS_OFF;
            tc_log("tclight: store %#llx (%u cycles) is not writable as a whole - nothing written, no more tries this "
                   "launch\n",
                   (unsigned long long)store, count);
        }
        else if (!g_tc_marked && !tc_guard_make())
        {
            g_tc_nowrite = true, rs = TC_RS_OFF;
            tc_log("tclight: could not make " TC_GUARD " - nothing written without its crash guard, no more tries this "
                   "launch\n");
        }
        else
        {
            const bool held = g_tc_marked, to_mod = act == TC_DO_MOD;
            g_tc_marked = true;
            t0 = tsc();
            const int64_t w = tc_set(st, count, t, to_mod, &s); /* a look again right before the stores */
            const uint64_t t1 = tsc();
            us = TSC_NS(t0, t1) / 1000ull;
            const int g = tc_guard_after(held, w);
            if (g == TC_G_HOLD)
                g_tc_mark_until = t1 + NS_TO_TSC(TC_GUARD_HOLD_NS);
            else if (g == TC_G_DROP)
                g_tc_marked = false, tc_guard_drop();
            if (w < 0)
                tc_log_seen(st, t, s, us, "NOT switched, nothing written at look");
            else
            {
                g_tc_wrote = to_mod ? TC_W_MOD : TC_W_GAME;
                tc_log("tclight: switched to %s%s: %lld written of %u in %u cycles, %u in cycles not loaded (%llu us)\n",
                       to_mod ? "NH9iG" : "the game's own", pressed ? " (the row)" : "", (long long)w, tc_present(s),
                       s.cycles, s.missing, (unsigned long long)us);
                tc_look(st, count, t, &s);
                g_tc_last = s;
                rs = tc_row_state(true, tc_verdict(s), true);
            }
        }
    }
    if (rs != g_tc_rs)
        tc_log("tclight: row state %d -> %d\n", g_tc_rs, rs);
    g_tc_rs = rs;
#endif
}
