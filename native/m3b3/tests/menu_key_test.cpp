/* Host test of menu_key.h (the Menu button row, owner 12-13): which buttons open and close the in-game menu, and what
 * the game gets while they are pressed - under ASan + UBSan. The reads go through the same button bookkeeping as
 * menu.inc's menu_input (a button is down from the first read it is down at, up again after two up reads in two game
 * frames 15 ms apart), so "held" is what the console's pad thread hands mk_step.
 *   - every value: its buttons (L3 0x2 / R3 0x4 against the pad's L1 0x400 / R1 0x800 / touchpad 0x100000), HOLD or
 *     click, an unknown value = the default;
 *   - the switches: none, each one, two or three (by hand: the default, said as a mix);
 *   - click values: every press order (the read that completes the combo toggles, never a partial one), the game
 *     masked from that read until every button is up, a click again while the rest are held toggles again, closing;
 *   - HOLD values: open at >= 1 s with all of them down, not at 0.999 s, once per hold, a release before 1 s cancels
 *     (and gives the pad back at once), a fresh hold after a cancel starts its own second, an empty read inside the
 *     hold is not a release, closing by a second hold;
 *   - single buttons and partial combos never masked (L1, R1, L3, R3 alone, L1 + R1, the other value's combo);
 *   - the pick changed in the middle of a hold; mk_idle (the menu cannot open: only the whole combo kept back);
 *   - native/one/settings.inc lists every switch (argv[1]: its path).
 *   bash native/m3b3/tests/run_menu_key_test.sh */
#include "../menu_key.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>

static int g_fail = 0;
static long g_checks = 0;
#define CHECK(c, ...)                                                                                                  \
    do                                                                                                                 \
    {                                                                                                                  \
        g_checks++;                                                                                                    \
        if (!(c))                                                                                                      \
        {                                                                                                              \
            if (g_fail < 60)                                                                                           \
            {                                                                                                          \
                printf("FAIL (line %d): ", __LINE__);                                                                  \
                printf(__VA_ARGS__);                                                                                   \
                printf("\n");                                                                                          \
            }                                                                                                          \
            g_fail++;                                                                                                  \
        }                                                                                                              \
    } while (0)

static const uint64_t MS = 1000000ull; /* the clock is in ns here (menu.inc: tsc ticks) */
static const uint32_t TOUCH3 = MK_L1 | MK_R1 | MK_TOUCHPAD, STICKS = MK_L3 | MK_R3;

/* menu.inc menu_input's bookkeeping, then mk_step */
struct pad
{
    int pick = MK_TOUCH;
    mk_state s = {};
    bool down[31] = {};
    uint64_t up_t[31] = {};
    uint8_t up_n[31] = {};
    bool open = false;
    int toggles = 0;
    mk_out last = {};
    /* one read at t (ns) of the buttons b: true when the game gets a neutral pad (the menu open, or the shortcut) */
    bool read(uint32_t b, uint64_t t)
    {
        uint32_t pressed = 0, held = 0;
        for (int i = 0; i < 31; i++)
        {
            const uint32_t bit = 1u << i;
            if (b & bit)
            {
                if (!down[i])
                    pressed |= bit;
                down[i] = true, up_t[i] = 0, up_n[i] = 0;
            }
            else if (down[i])
            {
                if (!up_t[i] || t < up_t[i])
                    up_t[i] = t;
                if (up_n[i] < 255)
                    up_n[i]++;
                if (up_n[i] >= 2 && t - up_t[i] >= 15 * MS)
                    down[i] = false;
            }
            if (down[i])
                held |= bit;
        }
        last = mk_step(s, pick, b, held, pressed, t, MK_HOLD_NS);
        if (last.toggle)
            open = !open, toggles++;
        return open || last.mask;
    }
    /* reads every 13 ms (the game reads ~77 times a second) from t0 up to t1, the same buttons: the last read's mask */
    bool hold_for(uint32_t b, uint64_t t0, uint64_t t1, bool *any_unmasked = nullptr)
    {
        bool m = false;
        for (uint64_t t = t0; t <= t1; t += 13 * MS)
        {
            m = read(b, t);
            if (any_unmasked && !m)
                *any_unmasked = true;
        }
        return m;
    }
};

static void test_values(void)
{
    CHECK(mk_combo(MK_TOUCH) == 0x100c00u && mk_combo(MK_TOUCH_HOLD) == 0x100c00u, "L1 + R1 + touchpad: %#x",
          mk_combo(MK_TOUCH));
    CHECK(mk_combo(MK_L3R3) == 0x6u && mk_combo(MK_L3R3_HOLD) == 0x6u, "L3 + R3: %#x", mk_combo(MK_L3R3));
    CHECK(!mk_is_hold(MK_TOUCH) && mk_is_hold(MK_TOUCH_HOLD) && !mk_is_hold(MK_L3R3) && mk_is_hold(MK_L3R3_HOLD),
          "HOLD values");
    const int bad[5] = {-1, MK_COUNT, 7, 1000, -2147483647};
    for (int i = 0; i < 5; i++)
        CHECK(mk_valid(bad[i]) == MK_TOUCH && mk_combo(bad[i]) == TOUCH3 && !mk_is_hold(bad[i]),
              "value %d: the default", bad[i]);
    for (int k = 0; k < MK_COUNT; k++)
        CHECK(mk_valid(k) == k && MK_NAMES[k] && MK_LOG_NAMES[k] && MK_HOWTO[k] && MK_HELP[k] && MK_SWITCHES[k],
              "value %d has its texts", k);
    CHECK(!strcmp(MK_NAMES[0], "L1+R1+TOUCH") && !strcmp(MK_NAMES[1], "HOLD 1 S") && !strcmp(MK_NAMES[2], "L3+R3") &&
              !strcmp(MK_NAMES[3], "L3+R3 HOLD"),
          "the pills");
    CHECK(!strcmp(MK_LOG_NAMES[MK_L3R3_HOLD], "L3+R3 (hold 1 s)"), "the log's name: %s", MK_LOG_NAMES[MK_L3R3_HOLD]);
    CHECK(MK_SWITCHES[0][0] == 0, "the default has no switch");
    CHECK(MK_HOLD_NS == 1000000000ull, "1 s");
}

/* the switches as a set of names */
struct fs
{
    const char *on[4];
};
static int fs_on(const char *name, void *ctx)
{
    const fs *f = (const fs *)ctx;
    for (int i = 0; i < 4 && f->on[i]; i++)
        if (!strcmp(f->on[i], name))
            return 1;
    return 0;
}
static void test_switches(void)
{
    bool mixed = true;
    fs none = {{nullptr}};
    CHECK(mk_from_switches(fs_on, &none, &mixed) == MK_TOUCH && !mixed, "no switch: the default");
    for (int k = 1; k < MK_COUNT; k++)
    {
        fs one = {{MK_SWITCHES[k], nullptr}};
        mixed = true;
        CHECK(mk_from_switches(fs_on, &one, &mixed) == k && !mixed, "%s alone: value %d", MK_SWITCHES[k], k);
        for (int j = 1; j < MK_COUNT; j++)
            if (j != k)
            {
                fs two = {{MK_SWITCHES[k], MK_SWITCHES[j], nullptr}};
                mixed = false;
                CHECK(mk_from_switches(fs_on, &two, &mixed) == MK_TOUCH && mixed, "%s + %s: the default, a mix",
                      MK_SWITCHES[k], MK_SWITCHES[j]);
            }
    }
    fs all = {{"menukey-hold", "menukey-l3r3", "menukey-l3r3-hold", nullptr}};
    CHECK(mk_from_switches(fs_on, &all, &mixed) == MK_TOUCH && mixed, "all three: the default");
    fs other = {{"menukey", "menukey-l1r1", "antilag", nullptr}};
    CHECK(mk_from_switches(fs_on, &other, nullptr) == MK_TOUCH, "names that are not the row's: the default");
    CHECK(!strcmp(MK_SWITCHES[1], "menukey-hold") && !strcmp(MK_SWITCHES[2], "menukey-l3r3") &&
              !strcmp(MK_SWITCHES[3], "menukey-l3r3-hold"),
          "the switch names");
    for (int k = 1; k < MK_COUNT; k++)
    {
        const char *n = MK_SWITCHES[k];
        bool ok = strlen(n) > 0 && strlen(n) <= 48;
        for (const char *c = n; *c; c++)
            ok = ok && ((*c >= 'a' && *c <= 'z') || (*c >= '0' && *c <= '9') || *c == '-');
        CHECK(ok, "%s is a name settings.inc can hold", n);
    }
}

/* a click value: each order of its buttons going down, one a read 40 ms apart */
static void click_orders(int pick, const uint32_t *bits, int n)
{
    int perm[3] = {0, 1, 2};
    int orders = 0;
    auto next = [&](int *a, int m) { /* std::next_permutation, by hand */
        int i = m - 2;
        while (i >= 0 && a[i] >= a[i + 1])
            i--;
        if (i < 0)
            return false;
        int j = m - 1;
        while (a[j] <= a[i])
            j--;
        int t = a[i];
        a[i] = a[j], a[j] = t;
        for (int l = i + 1, r = m - 1; l < r; l++, r--)
            t = a[l], a[l] = a[r], a[r] = t;
        return true;
    };
    do
    {
        orders++;
        pad p;
        p.pick = pick;
        uint32_t b = 0;
        uint64_t t = 1000 * MS;
        for (int i = 0; i < n; i++, t += 40 * MS)
        {
            b |= bits[perm[i]];
            const bool m = p.read(b, t);
            if (i < n - 1)
                CHECK(!m && !p.last.toggle && !p.open, "pick %d order %d: %d of %d down - not masked, no toggle", pick,
                      orders, i + 1, n);
            else
                CHECK(m && p.last.toggle && p.open, "pick %d order %d: the press that completes it opens", pick, orders);
        }
        /* held on: masked, no second toggle */
        CHECK(p.hold_for(b, t, t + 3000 * MS) && p.toggles == 1, "pick %d: held 3 s - masked, one toggle", pick);
        t += 3013 * MS;
        /* one up (the rest held): the game still gets nothing until every one of them is up */
        const uint32_t rest = b & ~bits[perm[0]];
        CHECK(p.hold_for(rest, t, t + 500 * MS) && p.s.hold, "pick %d: one up, the rest held - still masked", pick);
        t += 513 * MS;
        p.hold_for(0, t, t + 13 * MS);
        t += 52 * MS;
        p.read(0, t);
        CHECK(!p.last.mask && !p.s.hold && p.open, "pick %d: all up - the hold is over (the menu stays open)", pick);
        /* closing: the same combo again */
        b = 0;
        for (int i = 0; i < n; i++, t += 40 * MS)
            b |= bits[perm[i]], p.read(b, t);
        CHECK(!p.open && p.toggles == 2 && p.last.mask, "pick %d: the combo again closes it, masked", pick);
        p.hold_for(0, t, t + 100 * MS);
        t += 113 * MS;
        CHECK(!p.read(0, t), "pick %d: closed, all up - the game gets the pad", pick);
        /* all of them in one read */
        CHECK(p.read(mk_combo(pick), t + 50 * MS) && p.open && p.toggles == 3, "pick %d: all at once opens", pick);
    } while (next(perm, n));
    CHECK(orders == (n == 3 ? 6 : 2), "pick %d: %d orders", pick, orders);
}
static void test_click(void)
{
    const uint32_t t3[3] = {MK_L1, MK_R1, MK_TOUCHPAD}, s2[2] = {MK_L3, MK_R3};
    click_orders(MK_TOUCH, t3, 3);
    click_orders(MK_L3R3, s2, 2);
    click_orders(99, t3, 3); /* an unknown value: the default */
    /* a click of the last button again while the rest stay held toggles again (as since the menu came) */
    pad p;
    p.read(MK_L1 | MK_R1, 0);
    p.read(TOUCH3, 40 * MS);
    CHECK(p.open, "opened");
    p.hold_for(MK_L1 | MK_R1, 80 * MS, 300 * MS);
    CHECK(p.open && p.s.hold, "touchpad up, L1 + R1 held: still the hold");
    p.read(TOUCH3, 313 * MS);
    CHECK(!p.open && p.toggles == 2, "touchpad clicked again: closed");
    /* L3 + R3 under the default, L1 + R1 + touchpad under L3+R3: neither masked nor a toggle */
    pad q;
    bool unmasked = false;
    q.hold_for(STICKS, 0, 2000 * MS, &unmasked);
    CHECK(unmasked && !q.open && !q.toggles && !q.last.mask, "default: L3 + R3 reach the game");
    pad r;
    r.pick = MK_L3R3;
    unmasked = false;
    r.hold_for(TOUCH3, 0, 2000 * MS, &unmasked);
    CHECK(unmasked && !r.open && !r.toggles && !r.last.mask, "L3+R3: L1 + R1 + touchpad reach the game");
}

static void test_singles(void)
{
    const uint32_t singles[] = {MK_L1, MK_R1, MK_TOUCHPAD, MK_L3, MK_R3, MK_L1 | MK_R1, MK_L1 | MK_TOUCHPAD,
                                MK_R1 | MK_TOUCHPAD, MK_L3 | MK_L1, MK_R3 | MK_R1 | MK_TOUCHPAD, 0x4000u /* cross */};
    for (int pick = 0; pick < MK_COUNT; pick++)
        for (uint32_t b : singles)
        {
            if ((b & mk_combo(pick)) == mk_combo(pick))
                continue;
            pad p;
            p.pick = pick;
            bool any_masked = false;
            for (uint64_t t = 0; t <= 3000 * MS; t += 13 * MS)
                any_masked |= p.read(b, t);
            CHECK(!any_masked && !p.toggles, "pick %d: %#x held 3 s - never masked, no toggle", pick, b);
        }
}

static void test_hold(int pick)
{
    const uint32_t c = mk_combo(pick);
    {
        pad p;
        p.pick = pick;
        const uint64_t t0 = 5000 * MS;
        CHECK(p.read(c, t0) && !p.open, "pick %d: all down - masked, not yet open", pick);
        CHECK(p.hold_for(c, t0 + 13 * MS, t0 + 988 * MS) && !p.open, "pick %d: 0.988 s - masked, not open", pick);
        CHECK(p.read(c, t0 + 999 * MS) && !p.open, "pick %d: 0.999 s - not open", pick);
        CHECK(p.read(c, t0 + 1000 * MS) && p.open && p.toggles == 1, "pick %d: 1.000 s - open", pick);
        CHECK(p.hold_for(c, t0 + 1013 * MS, t0 + 4000 * MS) && p.toggles == 1, "pick %d: held 4 s - opens once", pick);
        p.hold_for(0, t0 + 4013 * MS, t0 + 4100 * MS);
        p.read(0, t0 + 4113 * MS);
        CHECK(!p.last.mask && p.open && !p.s.hold, "pick %d: all up - the hold is over (the menu stays open)", pick);
        /* closing: another hold of 1 s */
        const uint64_t t1 = t0 + 6000 * MS;
        p.read(c, t1);
        p.hold_for(c, t1 + 13 * MS, t1 + 987 * MS);
        CHECK(p.open, "pick %d: 0.987 s into the second hold - still open", pick);
        p.read(c, t1 + 1001 * MS);
        CHECK(!p.open && p.toggles == 2 && p.last.mask, "pick %d: a second 1 s hold closes it", pick);
        p.hold_for(0, t1 + 1014 * MS, t1 + 1100 * MS);
        CHECK(!p.read(0, t1 + 1113 * MS), "pick %d: closed, all up - the pad back", pick);
    }
    /* a release before 1 s cancels, and gives the pad back at once; a new hold has its own second */
    for (int up = 0; up < 3; up++)
    {
        const uint32_t bit = up == 0 ? (c & MK_L3 ? MK_L3 : MK_L1) : up == 1 ? (c & MK_R3 ? MK_R3 : MK_R1) : c;
        pad p;
        p.pick = pick;
        p.hold_for(c, 0, 500 * MS);
        bool masked_after = false;
        uint64_t t = 513 * MS;
        for (; t <= 1600 * MS; t += 13 * MS)
        {
            const bool m = p.read(c & ~bit, t);
            if (t >= 600 * MS) /* up as the menu counts it (two up reads, 15 ms) by then */
                masked_after |= m;
        }
        CHECK(!p.toggles && !p.open && !masked_after && !p.s.timing,
              "pick %d: %#x up at 0.5 s - cancelled, the rest reach the game, nothing at 1 s", pick, bit);
        /* down again at 1.6 s: its own second (no toggle at 2.0 s, at 2.6 s) */
        p.hold_for(c, t, 2587 * MS);
        CHECK(!p.toggles, "pick %d: the new hold - not open before its second (%d)", pick, p.toggles);
        p.hold_for(c, 2600 * MS, 2700 * MS);
        CHECK(p.toggles == 1 && p.open, "pick %d: the new hold opens after its own second", pick);
    }
    /* an empty read inside the hold (one game frame with no buttons) is not a release */
    {
        pad p;
        p.pick = pick;
        p.hold_for(c, 0, 400 * MS);
        CHECK(p.read(0, 413 * MS) && p.s.timing, "pick %d: one empty read - still the hold, masked", pick);
        p.hold_for(c, 426 * MS, 990 * MS);
        CHECK(!p.open, "pick %d: not yet", pick);
        p.hold_for(c, 1003 * MS, 1020 * MS);
        CHECK(p.open && p.toggles == 1, "pick %d: opens at 1 s from the first read all were down", pick);
    }
    /* built up one by one: the second counts from the last one down; nothing masked before it */
    {
        pad p;
        p.pick = pick;
        bool masked = false;
        uint32_t b = 0;
        uint64_t t = 0;
        for (uint32_t bit = 1; bit; bit <<= 1)
            if (c & bit)
            {
                b |= bit;
                if (b != c)
                    for (uint64_t e = t + 200 * MS; t < e; t += 13 * MS)
                        masked |= p.read(b, t);
            }
        CHECK(!masked, "pick %d: building the combo - nothing masked", pick);
        const uint64_t all = t;
        CHECK(p.read(c, all), "pick %d: the last one down - masked from here", pick);
        p.hold_for(c, all + 13 * MS, all + 987 * MS);
        CHECK(!p.open, "pick %d: not open 0.987 s after the last one", pick);
        p.hold_for(c, all + 1000 * MS, all + 1000 * MS);
        CHECK(p.open, "pick %d: open 1 s after the last one", pick);
    }
    /* tapped (the game's own use of the buttons, quick): masked while all are down, never a toggle */
    {
        pad p;
        p.pick = pick;
        for (int tap = 0; tap < 5; tap++)
        {
            const uint64_t t = (uint64_t)tap * 700 * MS;
            p.hold_for(c, t, t + 150 * MS);
            p.hold_for(0, t + 163 * MS, t + 600 * MS);
        }
        CHECK(!p.toggles && !p.open && !p.read(0, 4000 * MS), "pick %d: five 0.15 s taps - no toggle", pick);
    }
}

static void test_pick_change(void)
{
    /* the pick changed in the middle of a HOLD (the row is in the menu: only while it is open) */
    pad p;
    p.pick = MK_TOUCH_HOLD;
    p.hold_for(TOUCH3 | STICKS, 0, 500 * MS);
    p.pick = MK_L3R3_HOLD;
    p.hold_for(TOUCH3 | STICKS, 513 * MS, 1300 * MS);
    CHECK(!p.toggles, "a hold for the old combo does not carry over to the new one");
    p.hold_for(TOUCH3 | STICKS, 1313 * MS, 1508 * MS);
    CHECK(!p.toggles, "the new combo: not before its own second (from 0.513 s)");
    p.read(TOUCH3 | STICKS, 1513 * MS);
    CHECK(p.toggles == 1, "the new combo's own second (from 0.513 s)");
    /* from a HOLD value to a click value mid-hold: the hold ends, the next completing press toggles */
    pad q;
    q.pick = MK_L3R3_HOLD;
    q.hold_for(STICKS, 0, 300 * MS);
    q.pick = MK_L3R3;
    q.read(STICKS, 313 * MS);
    CHECK(!q.toggles && !q.s.timing && q.last.mask, "to L3+R3: no toggle without a new press, still masked (all down)");
    q.hold_for(0, 326 * MS, 400 * MS);
    q.read(STICKS, 450 * MS);
    CHECK(q.toggles == 1, "to L3+R3: the next click toggles");
}

static void test_idle(void)
{
    for (int pick = 0; pick < MK_COUNT; pick++)
    {
        mk_state s = {};
        s.hold = mk_combo(pick), s.timing = mk_combo(pick), s.t0 = 5;
        CHECK(!mk_idle(s, pick, 0) && !s.hold && !s.timing, "pick %d idle: nothing held, nothing masked", pick);
        CHECK(mk_idle(s, pick, mk_combo(pick) | 0x4000u), "pick %d idle: the whole combo kept back", pick);
        CHECK(!mk_idle(s, pick, mk_combo(pick) & (mk_combo(pick) - 1u)), "pick %d idle: part of it reaches the game",
              pick);
    }
}

/* native/one/settings.inc (the payload's settings.txt) lists every switch of the row, in the Overlay and launcher group */
static void test_settings_listed(const char *path)
{
    FILE *f = path ? fopen(path, "rb") : nullptr;
    CHECK(f != nullptr, "settings.inc at %s", path ? path : "(no path)");
    if (!f)
        return;
    static char buf[1 << 18];
    const size_t n = fread(buf, 1, sizeof(buf) - 1, f);
    buf[n] = 0;
    fclose(f);
    for (int k = 1; k < MK_COUNT; k++)
    {
        char want[96];
        snprintf(want, sizeof(want), "{ST_G_OVERLAY, \"%s\", \"", MK_SWITCHES[k]);
        CHECK(strstr(buf, want) != nullptr, "settings.inc lists %s (Overlay and launcher)", MK_SWITCHES[k]);
    }
}

int main(int argc, char **argv)
{
    test_values();
    test_switches();
    test_click();
    test_singles();
    test_hold(MK_TOUCH_HOLD);
    test_hold(MK_L3R3_HOLD);
    test_pick_change();
    test_idle();
    test_settings_listed(argc > 1 ? argv[1] : nullptr);
    printf("menu_key_test: %s (%ld checks, %d failed)\n", g_fail ? "FAIL" : "PASS", g_checks, g_fail);
    return g_fail ? 1 : 0;
}
