/* menu_key.h - the Menu button row (Tuning, owner 12-13: the menu kept opening by accident): which buttons open and
 * close the in-game menu, and the pad logic that goes with it. No console code: menu_draw.h shows the row (its values,
 * its help), menu.inc runs mk_step on the game's input thread (menu_pad_hook -> menu_input, under the pad lock, memory
 * only) and reads / writes the switches on the worker; tests/menu_key_test.cpp drives every value.
 *
 * The values (ScePadData button bits, as menu.inc's MB_*: L3 0x2, R3 0x4, L1 0x400, R1 0x800, touchpad 0x100000):
 *   MK_TOUCH       L1 + R1 + touchpad, on the read whose press completes the three (the menu's shortcut since it came).
 *                  The default: no switch.
 *   MK_TOUCH_HOLD  the same three held 1 s                    (/data/viceFx/ps5-fg-menukey-hold)
 *   MK_L3R3        L3 + R3, on the press that completes the pair (/data/viceFx/ps5-fg-menukey-l3r3)
 *   MK_L3R3_HOLD   L3 + R3 held 1 s                           (/data/viceFx/ps5-fg-menukey-l3r3-hold)
 * One switch at a time (the menu writes them so). None, or more than one (set by hand), is the default: a state the row
 * cannot name never takes the menu's way in away. A value out of range is the default too (mk_valid).
 *
 * What the game gets (menu.inc masks the whole pad - buttons, sticks, triggers, touches - while mk_out.mask is set, as
 * it always did once L1 + R1 + touchpad were all down):
 *   - a combo's buttons on their own, or any of them short of the whole combo, reach the game (L1, R1, L3, R3 alone);
 *   - from the read where all of them are down, nothing:
 *       click values: that read toggles the menu, then nothing until every one of them is up again (mk_state.hold);
 *       HOLD values:  nothing for the whole hold - at MK_HOLD_NS with all of them still down the menu toggles, then as
 *                     above; one of them up before that (up as the menu counts it: two up reads in two game frames)
 *                     cancels, and the game gets the pad back at once.
 * Closing is the same as opening; Circle on the main page closes it too (menu.inc). The pick applies at once: the pad
 * thread reads the row's value at every read. */
#pragma once
#include <stdint.h>

enum
{
    MK_TOUCH,
    MK_TOUCH_HOLD,
    MK_L3R3,
    MK_L3R3_HOLD,
    MK_COUNT
};
#define MK_L3 0x2u
#define MK_R3 0x4u
#define MK_L1 0x400u
#define MK_R1 0x800u
#define MK_TOUCHPAD 0x100000u
#define MK_HOLD_NS 1000000000ull /* the HOLD values: 1 s */

/* the pills (menu_draw.h MD_IT[IT_MENUKEY] takes the same list: no run-time initialisation in the module) - capitals,
 * digits, '+' and spaces: the pill face has them all (tests/menu_test.cpp checks) */
#define MK_PILLS {"L1+R1+TOUCH", "HOLD 1 S", "L3+R3", "L3+R3 HOLD"}
__attribute__((unused)) static const char *const MK_NAMES[MK_COUNT] = MK_PILLS;
/* the switch of each value (/data/viceFx/ps5-fg-<name>); the default has none. native/one/settings.inc lists them */
__attribute__((unused)) static const char *const MK_SWITCHES[MK_COUNT] = {"", "menukey-hold", "menukey-l3r3",
                                                                          "menukey-l3r3-hold"};
/* the worker log's "menu: open with ..." */
__attribute__((unused)) static const char *const MK_LOG_NAMES[MK_COUNT] = {"L1+R1+touchpad", "L1+R1+touchpad (hold 1 s)",
                                                                           "L3+R3", "L3+R3 (hold 1 s)"};
/* "menu: ready (...) - <how> to open it" */
__attribute__((unused)) static const char *const MK_HOWTO[MK_COUNT] = {
    "hold L1 + R1 and click the touchpad", "hold L1 + R1 + touchpad for 1 second", "click L3 + R3 together",
    "hold L3 + R3 together for 1 second"};
/* the row's help, a value each: two lines, at most 54 characters and 848 px of the help face each */
__attribute__((unused)) static const char *const MK_HELP[MK_COUNT] = {
    "Hold L1 + R1 and click the touchpad to open the menu.\nHOLD 1 S or L3 + R3 are harder to hit by accident.",
    "Hold L1 + R1 + touchpad for 1 second to open the menu.\nA shorter press does nothing. Applies at once.",
    "Click L3 + R3 (both sticks) together to open the menu.\nL3 + R3 together no longer reach the game. At once.",
    "Hold L3 + R3 together for 1 second to open the menu.\nShorter does nothing; the game never gets L3 + R3."};

static inline int mk_valid(int pick)
{
    return pick >= 0 && pick < MK_COUNT ? pick : MK_TOUCH;
}
/* the buttons of a value */
static inline uint32_t mk_combo(int pick)
{
    const int p = mk_valid(pick);
    return p == MK_L3R3 || p == MK_L3R3_HOLD ? MK_L3 | MK_R3 : MK_L1 | MK_R1 | MK_TOUCHPAD;
}
static inline bool mk_is_hold(int pick)
{
    const int p = mk_valid(pick);
    return p == MK_TOUCH_HOLD || p == MK_L3R3_HOLD;
}
/* the value from the switches (on(name, ctx): the switch is there): exactly one -> its value; none -> the default;
 * more than one -> the default, and *mixed (when given) is set */
static inline int mk_from_switches(int (*on)(const char *, void *), void *ctx, bool *mixed)
{
    int pick = MK_TOUCH, n = 0;
    for (int k = 1; k < MK_COUNT; k++)
        if (on(MK_SWITCHES[k], ctx))
            pick = k, n++;
    if (mixed)
        *mixed = n > 1;
    return n == 1 ? pick : MK_TOUCH;
}

/* the pad thread's state */
struct mk_state
{
    uint32_t hold;   /* toggled: the combo's buttons then - the game gets nothing until every one of them is up */
    uint32_t timing; /* a HOLD value: the combo whose buttons are all down since t0 (0: none) */
    uint64_t t0;
};
struct mk_out
{
    bool toggle; /* open / close the menu at this read */
    bool mask;   /* the game gets a neutral pad at this read (the menu being open masks it too: menu.inc) */
};
/* one read of the pad. pick: the row's value; down: the buttons down at this read (every handle's, menu_pad_merge);
 * held: down as the menu counts it (a button stays down until two up reads in two game frames); pressed: the buttons
 * that went down at this read; now, hold_ticks: the clock (menu.inc: tsc ticks, the test: ns) */
static inline mk_out mk_step(mk_state &s, int pick, uint32_t down, uint32_t held, uint32_t pressed, uint64_t now,
                             uint64_t hold_ticks)
{
    const uint32_t c = mk_combo(pick);
    mk_out o = {false, false};
    /* a hold for another combo (the pick changed), or one of its buttons up: cancelled */
    if (s.timing && (s.timing != c || (held & c) != c))
        s.timing = 0;
    if (!mk_is_hold(pick))
    {
        s.timing = 0;
        o.toggle = (down & c) == c && (pressed & c) != 0; /* the press that completes the combo */
    }
    else if (!s.hold) /* after a toggle: every button up first, so one hold toggles once */
    {
        if (!s.timing && (down & c) == c)
            s.timing = c, s.t0 = now;
        if (s.timing && now >= s.t0 && now - s.t0 >= hold_ticks)
            o.toggle = true, s.timing = 0;
    }
    if (o.toggle)
        s.hold = c;
    else if (s.hold && !(held & s.hold))
        s.hold = 0;
    o.mask = s.hold || s.timing || (down & c) == c;
    return o;
}
/* a read while the menu cannot be open (our loop not on screen): no hold, no timing - only the whole combo is kept
 * from the game, as before */
static inline bool mk_idle(mk_state &s, int pick, uint32_t down)
{
    s.hold = s.timing = 0;
    const uint32_t c = mk_combo(pick);
    return (down & c) == c;
}
