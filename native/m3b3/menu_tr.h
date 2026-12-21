/* menu_tr.h - the Trainer's pages (THIET-KE-TRAINER.md M4; round 2: THIET-KE-TRAINER2.md 3): TRAINER (MD_TR) with its
 * four page rows, the teleports and State, and its pages PLAYER, WEAPONS, VEHICLE and WORLD (MD_TRP..MD_TRO): their rows,
 * their texts and what greys them, the moves between the pages (tr_nav) and what a press on a row asks for
 * (tr_pad_decide). No console code: menu_draw.h includes it (md_page_items), tests/menu_test.cpp checks every state of
 * it; menu_tr.inc applies the presses, trainer.inc has the clock words, the script tick and the natives.
 * Credits: ../one/trainer_rows.h, ../one/trainer_holds.h. */
#pragma once
#include "tc_switch.h" /* WORLD's Lighting row: TC_RS_* (tclight.inc) */
#if __has_include("../one/trainer_rows.h")
#include "../one/trainer_rows.h"
#include "../one/trainer_holds.h" /* round 2's holds: their values and names (THIET-KE-TRAINER2.md 2.4) */
#else
#include "trainer_rows.h"
#include "trainer_holds.h"
#endif

/* TRAINER (THIET-KE-TRAINER2.md 3.2): the four pages, then the teleports and State */
enum
{
    TR_R_PLAYER,
    TR_R_WEAPONS,
    TR_R_VEHICLE,
    TR_R_WORLD,
    TR_R_WAYPOINT,
    TR_R_PLACE, /* T13: Go to place (the gap list, ps5-fsr4-lite/TRAINER-GAP.md) */
    TR_R_SLOT,
    TR_R_GOTO,
    TR_R_SAVE,
    TR_R_STATE,
    TR_NROWS
};
/* WORLD (3.6): round 1's clock, weather and season rows as they were, then round 2's three holds */
enum
{
    TR_O_HOUR,
    TR_O_FREEZE,
    TR_O_WEATHER,
    TR_O_CLEAR,
    TR_O_SEASON, /* ViceTuner port V6 */
    TR_O_SLOWMO, /* round 2 (3.6): holds */
    TR_O_TRAFFIC,
    TR_O_PEDS,
    TR_O_NROWS
};
/* the lighting switch (tclight.inc, the lighting handoff of 12-16 part B): WORLD's ninth row, only in a build with its
 * table (tr_page_state.light_shown); not a trainer row - no script tick, never greyed by the trainer's rules. In an F4
 * build it shows the switch only (TR_LIGHT_RO): WINDYLIGHTING's row changes it */
#define TR_O_LIGHT TR_O_NROWS
static_assert(TR_O_LIGHT + 1 <= MD_MAX_ITEMS, "WORLD's lighting row fits a page");
/* PLAYER (3.3) */
enum
{
    TR_P_GOD,
    TR_P_NOWANTED,
    TR_P_WANTED,
    TR_P_HEAL,
    TR_P_STAMINA,
    TR_P_RUN,
    TR_P_INVIS,
    TR_P_JUMP, /* T10, experimental (2.8's kill rule) */
    TR_P_NORAGDOLL, /* T14 */
    TR_P_IGNORED,   /* T15 */
    TR_P_NROWS
};
/* WEAPONS (3.4) */
enum
{
    TR_W_AMMO,
    TR_W_REFILL,
    TR_W_WSET, /* T12 */
    TR_W_NROWS
};
/* VEHICLE (3.5) */
enum
{
    TR_V_SPAWN, /* T9 */
    TR_V_REPAIR,
    TR_V_VEHGOD,
    TR_V_FLIP,
    TR_V_TOPSPEED, /* T16 */
    TR_V_SEATBELT, /* T17, experimental */
    TR_V_WASH,     /* T18 */
    TR_V_NROWS
};
#define TR_NSUB 4 /* the four pages, in the order of TRAINER's rows 0..3 and of MD_TRP..MD_TRO */
static const int TR_SUB_NROWS[TR_NSUB] = {TR_P_NROWS, TR_W_NROWS, TR_V_NROWS, TR_O_NROWS};
static const char *const TR_SUB_TITLES[TR_NSUB] = {"PLAYER", "WEAPONS", "VEHICLE", "WORLD"};
/* the page each hold's row is on (TRAINER's "N ON" pills) */
static const int8_t TR_HOLD_SUB[TR_H_COUNT] = {0 /* God mode */,    0 /* Never wanted */,  0 /* Infinite stamina */,
                                               0 /* Run speed */,   0 /* Invisible */,     1 /* Infinite ammo */,
                                               2 /* Vehicle god */, 3 /* Slow motion */,   3 /* Traffic */,
                                               3 /* Pedestrians */, 0 /* Super jump */,    0 /* No ragdoll */,
                                               0 /* Ignored by */,  2 /* Seatbelt */,      2 /* Top speed */};
static const char *const TR_N_ON[10] = {"", "1 ON", "2 ON", "3 ON", "4 ON", "5 ON", "6 ON", "7 ON", "8 ON", "9 ON"};
static_assert(TR_NROWS <= MD_MAX_ITEMS && TR_P_NROWS <= MD_MAX_ITEMS && TR_W_NROWS <= MD_MAX_ITEMS &&
                  TR_V_NROWS <= MD_MAX_ITEMS && TR_O_NROWS <= MD_MAX_ITEMS,
              "the Trainer's pages fit a page");
static_assert(MD_TRO - MD_TRP + 1 == TR_NSUB && TR_R_WORLD - TR_R_PLAYER + 1 == TR_NSUB, "four pages, four rows");

/* the State row's pill */
enum
{
    TR_ST_READY,    /* story mode, the script tick runs: every row */
    TR_ST_CLOCK,    /* story mode, no script tick: Hour and Freeze time only */
    TR_ST_NOTSTORY, /* not story mode (yet), or the game is loading: nothing */
    TR_ST_OFF       /* a mode other than story was seen: nothing until the game closes */
};
static const char *const TR_STATE_NAMES[4] = {"READY", "CLOCK ONLY", "NOT STORY", "OFF"};
/* why the state is what it is: the State row's help */
enum
{
    TR_WHY_READY,
    TR_WHY_SW_OFF,    /* no /data/viceFx/ps5-fg-trainer at this launch, none now */
    TR_WHY_SW_NEXT,   /* switched on during this launch */
    TR_WHY_SW_GONE,   /* the tick runs, the switch was removed: none at the next launch */
    TR_WHY_NOT_IN,    /* the switch was there, the payload did not put the tick in */
    TR_WHY_NO_TICK,   /* the tick is in but has not run for 5 s */
    TR_WHY_NOT_STORY, /* the mode words are not story's (or not readable) */
    TR_WHY_OFF,       /* another mode was seen */
    TR_WHY_WX_GAME,   /* READY, and the game holds the weather (trainer_rows.h tr_wx_hold: a mission or story script) */
    TR_WHY_WAIT,      /* F8.5: the payload waits for the launch to settle before it puts the tick in */
    TR_WHY_COUNT
};
static const char *const TR_WHY_HELP[TR_WHY_COUNT] = {
    "Story mode, the script tick runs: every row works.\nCross: no script tick from the next launch.",
    "No script tick: Hour and Freeze time only.\nCross: the script tick from the next launch.",
    "The script tick comes in at the next launch.\nCross: not at the next launch after all.",
    "Story mode, the tick runs. Not at the next launch.\nCross: the script tick at the next launch too.",
    "The script tick did not go in: see ps5-fg-loader.txt.\nCross: no script tick from the next launch.",
    "No script tick for 5 s (a load, a cutscene?).\nHour and Freeze time work as without the tick.",
    "Not in story mode, or the game is loading.\nNothing is changed until story mode runs.",
    "A mode other than story was seen.\nNothing is changed until the game is closed.",
    "Story mode, the tick runs. A mission holds the weather:\nSeason waits for it; free roam after it lets it go.",
    "The script tick goes in once the launch has settled\n(no build for 10 s). Hour and Freeze time work now.",
};

/* each row's own help (line 1, line 2) */
#define TR_H_HOUR "Left / Right: one hour back / forward, at once.\nMinutes stay. The row shows the game's clock."
#define TR_H_FREEZE "ON: the game's clock stops. OFF: it runs again.\nNot kept for the next launch."
#define TR_H_WEATHER1 "Cross: this weather now. Left / Right only picks."
#define TR_H_WEATHER TR_H_WEATHER1 "\nStays until you clear it or the game changes it."
#define TR_H_CLEAR1 "Cross: drop our weather; the game's own returns."
#define TR_H_CLEAR TR_H_CLEAR1 "\nDynamic weather (Game patches) works as before."
#define TR_H_SEASON1 "Cross: this season's weather cycle. It changes over"
#define TR_H_SEASON TR_H_SEASON1 "\na few minutes, under a Weather pick until Clear."
#define TR_H_SEASON_WAIT "A mission holds the weather: Season waits for it.\nCross: asked again every 15 s, until free roam."
#define TR_H_WAYPOINT1 "Cross: go to the waypoint set on the game's map."
#define TR_H_WAYPOINT TR_H_WAYPOINT1 "\nOn foot or in your vehicle. Not during cutscenes."
#define TR_H_SLOT "Left / Right: pick one of four saved places.\nThe row shows the place, or EMPTY."
#define TR_H_GOTO1 "Cross: go to the place saved in this slot."
#define TR_H_GOTO TR_H_GOTO1 "\nThe area loads first, then you stand on the ground."
#define TR_H_SAVE1 "Cross: save where you stand now in this slot."
#define TR_H_SAVE TR_H_SAVE1 "\nKept in /data/viceFx/ps5-fg-tr-slots.txt for all launches."
#define TR_H_PLACE1 "Left / Right pick a place, Cross goes there."
#define TR_H_PLACE TR_H_PLACE1 "\nThe area loads first, then you stand on the ground."
/* WORLD's Lighting row (tclight.inc): its help by state (tc_switch.h TC_RS_*) */
/* the mod's lighting (NH9iG) is shown as Windy Natural Lighting 1.0 (owner 12-16: "đổi tên cái NH9i gì là Windy Natural
 * Lighting 1.0"); its pill WINDY NATURAL 1.0, wider than the page's 330 px, as WINDYFILM's Film pill (label short) */
#define TR_LIGHT_NAME "WINDY NATURAL 1.0"
#define TR_LIGHT_PILL_MAX 420.f
#define TR_H_LIGHT "Windy Natural Lighting 1.0, live in every weather and\nhour. GAME: the game's own. Kept for the next launch."
#define TR_H_LIGHT_WAIT "The game's lighting is not loaded yet: the pick\napplies once it is. Kept for the next launch."
#define TR_H_LIGHT_BLOCKED "Off: the game's lighting data is not what the mod\nexpects. Nothing changed: see ps5-tclight.txt."
#define TR_H_LIGHT_OFF "Off: this game version or its memory does not fit\nthe mod. Nothing changed: see ps5-tclight.txt."
/* WMENU3: a Look holds the lighting (tc_switch.h TC_RS_HELD) - greyed, LOOK ON shown only, the pick kept */
#define TR_LIGHT_HELD "LOOK ON"
#if G6_FSR4_F4
#define TR_H_LIGHT_LOOK "Off while a Look is on: one at a time. Your pick is kept.\nSet Look to OFF (WINDYLIGHTING: Square) and it is back."
#else
#define TR_H_LIGHT_LOOK "Off while a Look is on: one at a time. Your pick is kept.\nSet Look to OFF (Tuning > Original game) and it is back."
#endif
/* WORLD's Lighting shows the switch only (owner 12-18: "cái windynatural lighting ở mục trainer thì đừng cho change
 * nữa"): WINDYLIGHTING's last row (wf_menu.h WF_R_LIGHT, Square from any page) is the one place it changes. F4 builds
 * only: the others have no WINDYLIGHTING (menu.inc's Square), and there WORLD's row still switches it. The state, the
 * greying and the BLOCKED / OFF / LOOK helps are as before; the two that offered a pick name WINDYLIGHTING instead */
#if G6_FSR4_F4
#define TR_LIGHT_RO 1
#define TR_H_LIGHT_TR "Windy Natural Lighting 1.0 or the game's own: shown here\nonly. Set it on WINDYLIGHTING (Square), its last row."
#define TR_H_LIGHT_WAIT_TR "The game's lighting is not loaded yet. Shown here only:\nset it on WINDYLIGHTING (Square), its last row."
#else
#define TR_LIGHT_RO 0
#define TR_H_LIGHT_TR TR_H_LIGHT
#define TR_H_LIGHT_WAIT_TR TR_H_LIGHT_WAIT
#endif
/* round 2: TRAINER's four page rows (3.2) */
#define TR_HELP_PLAYER "God mode, wanted level, health, stamina, speed.\nCross opens the page. All OFF at every launch."
#define TR_HELP_WEAPONS "Infinite ammo, ammo refill, weapon sets.\nCross opens the page."
#define TR_HELP_VEHICLE "Spawn, repair, god mode, top speed, seatbelt, wash.\nCross opens the page."
#define TR_HELP_WORLD "Clock, weather, season, slow motion, traffic.\nCross opens the page."
/* a greyed row's help: why, then what it does */
#define TR_NEEDS_TICK "Needs the script tick: see State."
#define TR_NEEDS_TICK_SUB "Needs the script tick: see State on TRAINER." /* the four pages (3.8) */
#define TR_NEEDS_STORY "Story mode only: see State."
#define TR_NEEDS_ID "Not found in this game version: see the log."
#define TR_NEEDS_NO_NOWANTED "Never wanted is ON: switch it OFF first." /* 3.8 rule 4 */
#define TR_NEEDS_VEH "Get in a vehicle first."                     /* 3.8 rule 5 */
#define TR_NEEDS_SPAWNING "Spawning..."                              /* 3.8 rule 6 */

/* ---- what a press on a row asks for (menu_tr.inc applies it; tests/menu_test.cpp runs every row and state) ---- */
enum
{
    TR_PK_NONE,
    TR_PK_HOUR,   /* value: hours to add */
    TR_PK_FREEZE, /* value: Freeze time's new want */
    TR_PK_PICK,   /* id TR_PICK_*, value: the new pick */
    TR_PK_REQ,    /* id TR_REQ_*: one more press for the worker */
    TR_PK_HOLD,   /* id TR_H_*, value: the hold's new want */
    TR_PK_LIGHT   /* WORLD's Lighting: value 1 NH9iG, 0 the game's (not in an F4 build: TR_LIGHT_RO) */
};
enum
{
    TR_PICK_WEATHER,
    TR_PICK_SEASON,
    TR_PICK_SLOT,
    TR_PICK_WANTED, /* round 2: PLAYER's Wanted level, 0..5 */
    TR_PICK_VEH,    /* T9: VEHICLE's Spawn, the 16 of trainer_rows.h TR_VEHS */
    TR_PICK_WSET,   /* T12: WEAPONS' Weapon set, the 3 of trainer_rows.h TR_WSETS */
    TR_PICK_PLACE,  /* T13: TRAINER's Go to place, the 16 of trainer_rows.h TR_PLACES */
    TR_PICK_COUNT
};
enum
{
    TR_REQ_WEATHER,
    TR_REQ_CLEAR,
    TR_REQ_SEASON,
    TR_REQ_WP,
    TR_REQ_GOTO,
    TR_REQ_SAVE,
    TR_REQ_SWITCH,
    TR_REQ_HEAL,   /* round 2 */
    TR_REQ_WANTED, /* ... with the Wanted level pick */
    TR_REQ_REFILL, /* WEAPONS' Refill ammo */
    TR_REQ_REPAIR, /* VEHICLE's Repair */
    TR_REQ_FLIP,   /* ... and Flip upright */
    TR_REQ_SPAWN,  /* ... and Spawn, with its pick (T9) */
    TR_REQ_WSET,   /* WEAPONS' Weapon set, with its pick (T12) */
    TR_REQ_PLACE,  /* TRAINER's Go to place, with its pick (T13) */
    TR_REQ_WASH,   /* VEHICLE's Wash (T18) */
    TR_REQ_COUNT
};
struct tr_press
{
    int kind, id, value;
};

/* round 2's rows (THIET-KE-TRAINER2.md 3.3 - 3.6): what each is, its help, and its help when greyed by 3.8's rules 1..3
 * (no script tick: OFF or CLOCK ONLY; not story mode; a native it calls not found) - the reason, then its own line 1 */
struct tr_rowdef
{
    const char *icon, *label;
    int hold;            /* TR_H_*: a switch the tick holds; -1 none */
    int pick;            /* TR_PICK_*: Left / Right pick (also greyed); -1 none */
    int req;             /* TR_REQ_*: what Cross asks for; -1 none */
    uint64_t need;       /* the natives it calls (trainer_rows.h TR_NEED_*) */
    const char *help;    /* its own two lines */
    const char *grey[3]; /* 3.8 rules 1, 2, 3 */
};
#define TR_RD(icon, label, hold, pick, req, need, l1, l2)                                                              \
    {icon, label, hold, pick, req, need, l1 "\n" l2,                                                                   \
     {TR_NEEDS_TICK_SUB "\n" l1, TR_NEEDS_STORY "\n" l1, TR_NEEDS_ID "\n" l1}}
#define TR_WANTED_L1 "Left / Right pick, Cross sets it once."
static const tr_rowdef TR_P_ROWS[TR_P_NROWS] = {
    TR_RD("✦", "God mode", TR_H_GOD, -1, -1, TR_NEED_GOD, "The player takes no damage. Written twice a second.",
          "Scripted deaths and mission fails still happen."),
    TR_RD("⊗", "Never wanted", TR_H_NOWANTED, -1, -1, TR_NEED_NOWANTED, "Wanted level held at 0. Switch OFF for missions",
          "that need the police."),
    TR_RD("★", "Wanted level", -1, TR_PICK_WANTED, TR_REQ_WANTED, TR_NEED_WANTED, TR_WANTED_L1,
          "Some missions and the intro ignore it."),
    TR_RD("✚", "Heal", -1, -1, TR_REQ_HEAL, TR_NEED_HEAL, "Cross: health back to full.",
          "There is no armour value to set in this game."),
    TR_RD("⚡", "Infinite stamina", TR_H_STAMINA, -1, -1, TR_NEED_STAMINA, "Stamina refilled twice a second.", ""),
    TR_RD("⇥", "Run speed", TR_H_RUN, -1, -1, TR_NEED_RUN, "On-foot movement rate. +15% is the most", "the game accepts."),
    TR_RD("◈", "Invisible", TR_H_INVIS, -1, -1, TR_NEED_INVIS, "Hides the player model. Police and peds",
          "still react to you."),
    TR_RD("▦", "Super jump", TR_H_JUMP, -1, -1, TR_NEED_JUMP, "Experimental: pushes a jump upward.",
          "Use with God mode: falls still hurt."),
    TR_RD("▤", "No ragdoll", TR_H_NORAGDOLL, -1, -1, TR_NEED_NORAGDOLL, "Bumps and falls do not knock you down.",
          "Written every frame. Blasts can still do it."),
    TR_RD("⊗", "Ignored by", TR_H_IGNORED, -1, -1, TR_NEED_IGNORED, "POLICE: cops ignore you. ALL: everyone does.",
          "Written twice a second. Missions may still react."),
};
static const tr_rowdef TR_W_ROWS[TR_W_NROWS] = {
    TR_RD("◉", "Infinite ammo", TR_H_AMMO, -1, -1, TR_NEED_AMMO, "The clip stays full: no reload, no ammo used.",
          "Written twice a second."),
    TR_RD("↻", "Refill ammo", -1, -1, TR_REQ_REFILL, TR_NEED_REFILL, "Cross: every ammo type to its maximum.",
          "Ammo counts are kept by your save."),
    TR_RD("✕", "Weapon set", -1, TR_PICK_WSET, TR_REQ_WSET, TR_NEED_WSET, "Replaces what you carry. Kept by your save.",
          "Left / Right pick a set, Cross gives it."),
};
#define TR_REPAIR_L1 "Cross: fixes the vehicle you are in."
#define TR_FLIP_L1 "Cross: puts the vehicle you are in on its wheels."
#define TR_SPAWN_L1 "Left / Right pick, Cross spawns it beside you."
#define TR_WASH_L1 "Cross: cleans the vehicle you are in."
static const tr_rowdef TR_V_ROWS[TR_V_NROWS] = {
    TR_RD("▣", "Spawn", -1, TR_PICK_VEH, TR_REQ_SPAWN, TR_NEED_SPAWN, TR_SPAWN_L1,
          "Uses the game's own vehicle cheat: copy your save."),
    TR_RD("✚", "Repair", -1, -1, TR_REQ_REPAIR, TR_NEED_REPAIR, TR_REPAIR_L1, ""),
    TR_RD("✦", "Vehicle god mode", TR_H_VEHGOD, -1, -1, TR_NEED_VEHGOD, "The vehicle you ride takes no damage.",
          "Undone when you leave it."),
    TR_RD("↻", "Flip upright", -1, -1, TR_REQ_FLIP, TR_NEED_FLIP, TR_FLIP_L1, ""),
    TR_RD("⇥", "Top speed", TR_H_TOPSPEED, -1, -1, TR_NEED_TOPSPEED, "The top speed of the vehicle you ride.",
          "Set when you get in, back to GAME when you leave."),
    TR_RD("◉", "Seatbelt", TR_H_SEATBELT, -1, -1, TR_NEED_SEATBELT, "Experimental: not thrown off a bike or out",
          "of a car in a crash. Written twice a second."),
    TR_RD("≈", "Wash", -1, -1, TR_REQ_WASH, TR_NEED_WASH, TR_WASH_L1, ""),
};
static const tr_rowdef TR_O_ROWS[TR_O_NROWS - TR_O_SLOWMO] = { /* WORLD from TR_O_SLOWMO on */
    TR_RD("≋", "Slow motion", TR_H_SLOWMO, -1, -1, TR_NEED_SLOWMO, "Game speed. Written every frame while not OFF.",
          "Frame rate stays the same; the world slows."),
    TR_RD("▣", "Traffic", TR_H_TRAFFIC, -1, -1, TR_NEED_TRAFFIC, "Vehicles the game puts on the road. Changes over",
          "about 20 s. HIGH costs frame rate."),
    TR_RD("☰", "Pedestrians", TR_H_PEDS, -1, -1, TR_NEED_PEDS, "People the game puts on the street. Changes over",
          "about 20 s. HIGH costs frame rate."),
};
static const char *const TR_WANTED_VALS[TR_WANTED_MAX + 1] = {"0", "1", "2", "3", "4", "5"};
static const int TR_PICK_N[TR_PICK_COUNT] = {TR_NWEATHER, TR_NSEASON, TR_NSLOTS, TR_WANTED_MAX + 1,
                                             TR_NVEH,     TR_NWSET,   TR_NPLACE};
/* the round 2 row at (page, row), or none (TRAINER's rows and round 1's on WORLD have their own code) */
static inline const tr_rowdef *tr_rowdef_of(int page, int row)
{
    if (page == MD_TRP && row >= 0 && row < TR_P_NROWS)
        return &TR_P_ROWS[row];
    if (page == MD_TRW && row >= 0 && row < TR_W_NROWS)
        return &TR_W_ROWS[row];
    if (page == MD_TRV && row >= 0 && row < TR_V_NROWS)
        return &TR_V_ROWS[row];
    if (page == MD_TRO && row >= TR_O_SLOWMO && row < TR_O_NROWS)
        return &TR_O_ROWS[row - TR_O_SLOWMO];
    return nullptr;
}

/* what the pages show (trainer.inc fills it on the worker; the test, every combination) */
struct tr_page_state
{
    int state;              /* TR_ST_* */
    int why;                /* TR_WHY_* */
    uint64_t bound;         /* the natives found (trainer_rows.h TR_N_*) */
    bool wp_none;           /* the tick saw no waypoint on the map (while this page is open) */
    bool season_ok;         /* the payload found the season setter's bytes (trainer_rows.h tr_shared) */
    bool slot_used[TR_NSLOTS];
    int slot;               /* the picked slot, 0..3 */
    const char *clock;      /* "14.35" (the pill's face has no ':'), "--.--" unknown */
    const char *slot_txt[TR_NSLOTS]; /* "1  EMPTY", "2  -1234 5678" */
    uint8_t hold[TR_H_COUNT];        /* round 2: the holds' wants (TRAINER's "N ON" pills) */
    bool freeze;                     /* Freeze time is ON (WORLD's pill counts it) */
    int in_veh; /* -1 not known, 0 on foot, 1 in a vehicle: read by the tick while VEHICLE is open (3.8 rule 5) */
    bool spawn_ok; /* T9: the payload found the vehicle cheat function's bytes (trainer_rows.h tr_shared) */
    bool spawning; /* T9: a spawn is in flight (3.8 rule 6) */
    int light_shown; /* WORLD's Lighting row is there (a build with the lighting table: tclight.inc tc_row_shown) */
    int light_val;   /* its pick: 1 NH9iG, 0 the game's */
    int light_rs;    /* its state: tc_switch.h TC_RS_* */
};

static md_item g_tr_items[TR_NROWS];
static const int g_tr_count = TR_NROWS;
static md_item g_tr_sub_items[TR_NSUB][MD_MAX_ITEMS]; /* PLAYER, WEAPONS, VEHICLE, WORLD */
static bool g_tr_light_shown = false; /* WORLD has its Lighting row (md_page_items: one row more) */

/* how many switches of page k are not at their off value (THIET-KE-TRAINER2.md 3.2) */
static inline int tr_page_on(const tr_page_state &s, int k)
{
    int n = k == 3 && s.freeze ? 1 : 0;
    n += k == 3 && s.light_shown && s.light_val && s.light_rs != TC_RS_HELD ? 1 : 0; /* held by a Look: not on */
    for (int h = 0; h < TR_H_COUNT; h++)
        n += TR_HOLD_SUB[h] == k && s.hold[h] != 0;
    return n;
}

/* a round 2 row as its table says, greyed by 3.8's rules 1..3 in that order */
static inline void tr_build_row(md_item &it, const tr_rowdef &d, const tr_page_state &s)
{
    it = md_item{d.icon, d.label, 0, {}, d.help};
    if (d.hold >= 0)
    {
        it.nvals = TR_HOLD_NVALS[d.hold];
        for (int v = 0; v < it.nvals && v < MD_MAX_VALS; v++)
            it.vals[v] = tr_hold_val_name(d.hold, v);
    }
    else if (d.pick == TR_PICK_WANTED)
    {
        it.nvals = TR_WANTED_MAX + 1;
        for (int v = 0; v < it.nvals; v++)
            it.vals[v] = TR_WANTED_VALS[v];
    }
    else if (d.pick == TR_PICK_WSET)
    {
        it.nvals = TR_NWSET;
        for (int v = 0; v < it.nvals; v++)
            it.vals[v] = TR_WSETS[v].pill;
    }
    else if (d.pick == TR_PICK_VEH)
    {
        it.nvals = TR_NVEH;
        for (int v = 0; v < it.nvals && v < MD_MAX_VALS; v++)
            it.vals[v] = TR_VEHS[v].pill;
    }
    const int rule = s.state == TR_ST_READY         ? ((s.bound & d.need) == d.need ? -1 : 2)
                     : s.state == TR_ST_NOTSTORY ? 1
                                                 : 0; /* OFF, CLOCK ONLY */
    if (rule >= 0)
        it.greyed = true, it.help = d.grey[rule];
}

/* the help of a greyed row: the reason on line 1, the row's own first line on line 2 */
#define TR_GREY(why, line1) why "\n" line1
static void md_build_tr_page(const tr_page_state &s)
{
    const bool story = s.state == TR_ST_READY || s.state == TR_ST_CLOCK;
    const bool tick = s.state == TR_ST_READY;
    auto has = [&](uint64_t need) { return (s.bound & need) == need; };
    md_item *it = g_tr_items;

    /* TRAINER rows 0..3: the four pages, never greyed (a page can always be looked at); a pill when something is on */
    static const char *const ICON[TR_NSUB] = {"★", "✕", "▣", "☀"};
    static const char *const LABEL[TR_NSUB] = {"Player", "Weapons", "Vehicle", "World"};
    static const char *const HELP[TR_NSUB] = {TR_HELP_PLAYER, TR_HELP_WEAPONS, TR_HELP_VEHICLE, TR_HELP_WORLD};
    for (int k = 0; k < TR_NSUB; k++)
    {
        const int n = tr_page_on(s, k);
        it[TR_R_PLAYER + k] = md_item{ICON[k], LABEL[k], n > 0 ? 1 : 0, {n > 0 ? TR_N_ON[n < 10 ? n : 9] : nullptr}, HELP[k]};
    }

    /* round 2's rows on the four pages (PLAYER, ...): as their tables say */
    for (int k = 0; k < TR_NSUB; k++)
        for (int r = 0; r < TR_SUB_NROWS[k]; r++)
            if (const tr_rowdef *d = tr_rowdef_of(MD_TRP + k, r))
                tr_build_row(g_tr_sub_items[k][r], *d, s);
    {
        md_item &w = g_tr_sub_items[MD_TRP - MD_TRP][TR_P_WANTED]; /* rule 4: the hold would clear it again at once */
        if (!w.greyed && s.hold[TR_H_NOWANTED])
            w.greyed = true, w.help = TR_GREY(TR_NEEDS_NO_NOWANTED, TR_WANTED_L1);
    }
    {
        md_item &sp = g_tr_sub_items[MD_TRV - MD_TRP][TR_V_SPAWN];
        if (!sp.greyed && !s.spawn_ok) /* rule 3: the payload did not find the function's bytes */
            sp.greyed = true, sp.help = TR_V_ROWS[TR_V_SPAWN].grey[2];
        if (!sp.greyed && s.spawning) /* rule 6 */
            sp.greyed = true, sp.help = TR_GREY(TR_NEEDS_SPAWNING, TR_SPAWN_L1);
    }
    if (s.in_veh == 0) /* rule 5: Repair, Flip upright and Wash on foot (the vehicle holds are not: they take the next
                        * one) */
    {
        md_item *const v = g_tr_sub_items[MD_TRV - MD_TRP];
        if (!v[TR_V_REPAIR].greyed)
            v[TR_V_REPAIR].greyed = true, v[TR_V_REPAIR].help = TR_GREY(TR_NEEDS_VEH, TR_REPAIR_L1);
        if (!v[TR_V_FLIP].greyed)
            v[TR_V_FLIP].greyed = true, v[TR_V_FLIP].help = TR_GREY(TR_NEEDS_VEH, TR_FLIP_L1);
        if (!v[TR_V_WASH].greyed)
            v[TR_V_WASH].greyed = true, v[TR_V_WASH].help = TR_GREY(TR_NEEDS_VEH, TR_WASH_L1);
    }

    /* WORLD: Hour, Freeze time, Weather, Clear weather, Season (round 1's rows; a missing tick now points one page up) */
    md_item *o = g_tr_sub_items[MD_TRO - MD_TRP];
    o[TR_O_HOUR] = md_item{"◷", "Hour", 1, {s.clock ? s.clock : "--.--"}, TR_H_HOUR};
    o[TR_O_HOUR].greyed = !story;
    if (!story)
        o[TR_O_HOUR].help = TR_GREY(TR_NEEDS_STORY, "Left / Right: one hour back / forward, at once.");

    o[TR_O_FREEZE] = md_item{"◉", "Freeze time", 2, {"OFF", "ON"}, TR_H_FREEZE};
    o[TR_O_FREEZE].greyed = !story;
    if (!story)
        o[TR_O_FREEZE].help = TR_GREY(TR_NEEDS_STORY, "ON: the game's clock stops. OFF: it runs again.");

    o[TR_O_WEATHER] = md_item{"☀", "Weather", TR_NWEATHER, {}, TR_H_WEATHER};
    for (int i = 0; i < TR_NWEATHER && i < MD_MAX_VALS; i++)
        o[TR_O_WEATHER].vals[i] = TR_WEATHER_NAMES[i];
    o[TR_O_CLEAR] = md_item{"↻", "Clear weather", 0, {}, TR_H_CLEAR};
    o[TR_O_SEASON] = md_item{"≈", "Season", TR_NSEASON, {}, TR_H_SEASON};
    for (int i = 0; i < TR_NSEASON && i < MD_MAX_VALS; i++)
        o[TR_O_SEASON].vals[i] = TR_SEASON_NAMES[i];
    /* WORLD's Lighting (tclight.inc): the store's state decides the help; greyed only when nothing can be written */
    g_tr_light_shown = s.light_shown != 0;
    if (g_tr_light_shown)
    {
        const int rs = s.light_rs;
        o[TR_O_LIGHT] = md_item{"☀", "Lighting", 2, {"GAME", TR_LIGHT_NAME, TR_LIGHT_HELD},
                                rs == TC_RS_WAIT      ? TR_H_LIGHT_WAIT_TR
                                : rs == TC_RS_BLOCKED ? TR_H_LIGHT_BLOCKED
                                : rs == TC_RS_OFF     ? TR_H_LIGHT_OFF
                                : rs == TC_RS_HELD    ? TR_H_LIGHT_LOOK
                                                      : TR_H_LIGHT_TR}; /* F4: shown only (TR_LIGHT_RO) */
        o[TR_O_LIGHT].greyed = rs == TC_RS_BLOCKED || rs == TC_RS_OFF || rs == TC_RS_HELD;
    }
    else
        o[TR_O_LIGHT] = md_item{};

    /* TRAINER: the teleports, the slot */
    it[TR_R_WAYPOINT] = md_item{"⇥", "To map waypoint", 0, {}, TR_H_WAYPOINT};
    it[TR_R_PLACE] = md_item{"⇥", "Go to place", TR_NPLACE, {}, TR_H_PLACE}; /* T13 */
    for (int k = 0; k < TR_NPLACE && k < MD_MAX_VALS; k++)
        it[TR_R_PLACE].vals[k] = TR_PLACES[k].pill;
    it[TR_R_SLOT] = md_item{"▤", "Slot", TR_NSLOTS, {}, TR_H_SLOT};
    for (int k = 0; k < TR_NSLOTS; k++)
        it[TR_R_SLOT].vals[k] = s.slot_txt[k] ? s.slot_txt[k] : "-";
    it[TR_R_GOTO] = md_item{"⇥", "Go to slot", 0, {}, TR_H_GOTO};
    it[TR_R_SAVE] = md_item{"✚", "Save here", 0, {}, TR_H_SAVE};

    /* the rows that need the tick: greyed without it (or without their natives), with the reason first */
    struct
    {
        md_item *row;
        uint64_t need;
        const char *tick, *id;
    } const T[6] = {
        {&o[TR_O_WEATHER], TR_NEED_WEATHER, TR_GREY(TR_NEEDS_TICK_SUB, TR_H_WEATHER1), TR_GREY(TR_NEEDS_ID, TR_H_WEATHER1)},
        {&o[TR_O_CLEAR], TR_NEED_CLEAR, TR_GREY(TR_NEEDS_TICK_SUB, TR_H_CLEAR1), TR_GREY(TR_NEEDS_ID, TR_H_CLEAR1)},
        {&it[TR_R_WAYPOINT], TR_NEED_WAYPOINT | TR_NEED_TP, TR_GREY(TR_NEEDS_TICK, TR_H_WAYPOINT1),
         TR_GREY(TR_NEEDS_ID, TR_H_WAYPOINT1)},
        {&it[TR_R_GOTO], TR_NEED_TP, TR_GREY(TR_NEEDS_TICK, TR_H_GOTO1), TR_GREY(TR_NEEDS_ID, TR_H_GOTO1)},
        {&it[TR_R_PLACE], TR_NEED_TP, TR_GREY(TR_NEEDS_TICK, TR_H_PLACE1), TR_GREY(TR_NEEDS_ID, TR_H_PLACE1)},
        {&it[TR_R_SAVE], TR_NEED_POS, TR_GREY(TR_NEEDS_TICK, TR_H_SAVE1), TR_GREY(TR_NEEDS_ID, TR_H_SAVE1)},
    };
    for (const auto &t : T)
    {
        md_item &r = *t.row;
        if (!tick)
            r.greyed = true, r.help = t.tick;
        else if (!has(t.need))
            r.greyed = true, r.help = t.id;
    }
    /* Season: the tick, the player's natives and the setter's bytes (the pick still picks when greyed) */
    if (!tick)
        o[TR_O_SEASON].greyed = true, o[TR_O_SEASON].help = TR_GREY(TR_NEEDS_TICK_SUB, TR_H_SEASON1);
    else if (!s.season_ok || !has(TR_NEED_GATE))
        o[TR_O_SEASON].greyed = true, o[TR_O_SEASON].help = TR_GREY(TR_NEEDS_ID, TR_H_SEASON1);
    else if (s.why == TR_WHY_WX_GAME)
        o[TR_O_SEASON].help = TR_H_SEASON_WAIT; /* not greyed: the pick and Cross still work, the call waits */
    if (tick && !it[TR_R_WAYPOINT].greyed && s.wp_none)
        it[TR_R_WAYPOINT].greyed = true, it[TR_R_WAYPOINT].help = TR_GREY("No waypoint on the game's map.", TR_H_WAYPOINT1);
    const int k = s.slot >= 0 && s.slot < TR_NSLOTS ? s.slot : 0;
    if (tick && !it[TR_R_GOTO].greyed && !s.slot_used[k])
        it[TR_R_GOTO].greyed = true, it[TR_R_GOTO].help = TR_GREY("This slot is empty: Save here first.", TR_H_GOTO1);

    const int st = s.state >= 0 && s.state < 4 ? s.state : TR_ST_NOTSTORY;
    it[TR_R_STATE] = md_item{"⚙", "State", 1, {TR_STATE_NAMES[st]}, TR_WHY_HELP[s.why >= 0 && s.why < TR_WHY_COUNT ? s.why : TR_WHY_NOT_STORY]};
    it[TR_R_STATE].greyed = true; /* shown only; Cross still turns the switch on / off (menu_tr.inc) */
}
#undef TR_GREY

/* ---- the moves between the Trainer's pages (THIET-KE-TRAINER2.md 3.1; menu.inc's pad, before a page's own presses) */
struct tr_back
{
    int page, row; /* where Circle on TRAINER goes: the page and row Triangle was pressed on */
};
/* 1: go to *to_page at *to_row; -1: the press is taken, nothing moves (Triangle on one of the four pages: TRAINER
 * would remember one of its own pages as "back" and Circle would go round in a loop); 0: not a Trainer move */
static inline int tr_nav(tr_back &b, int page, int sel, bool triangle, bool circle, bool cross, int *to_page, int *to_row)
{
    if (triangle)
    {
        if (MD_TR_IS_SUB(page))
            return -1;
        if (page != MD_TR)
        {
            b.page = page, b.row = sel;
            *to_page = MD_TR, *to_row = 0;
            return 1;
        }
    }
    if (circle)
    {
        if (MD_TR_IS_SUB(page)) /* back to TRAINER, on the row that opened the page */
        {
            *to_page = MD_TR, *to_row = TR_R_PLAYER + page - MD_TRP;
            return 1;
        }
        if (page == MD_TR) /* back where Triangle was pressed */
        {
            const bool ok = b.page >= 0 && b.page < MD_PAGES && b.page != MD_TR && !MD_TR_IS_SUB(b.page);
            *to_page = ok ? b.page : 0, *to_row = ok ? b.row : 0;
            return 1;
        }
    }
    if (cross && page == MD_TR && sel >= TR_R_PLAYER && sel <= TR_R_WORLD) /* a page row opens its page */
    {
        *to_page = MD_TRP + sel - TR_R_PLAYER, *to_row = 0;
        return 1;
    }
    return 0;
}

/* a press on row `row` of page `page` (it: the row as built, cur: its value as shown, d: -1 Left / +1 Right / 0, cross).
 * Greyed rows do nothing, but the pick rows still pick and the State row's Cross still turns the switch for the next
 * launch on or off (round 1), and Season's Cross on GAME stops our tries greyed or not. */
static inline tr_press tr_pad_decide(int page, int row, const md_item &it, int cur, int d, bool cross)
{
    tr_press p = {TR_PK_NONE, 0, 0};
    const bool g = it.greyed;
    auto pick = [&](int id, int n) {
        const int c = cur >= 0 && cur < n ? cur : 0;
        p = tr_press{TR_PK_PICK, id, (c + n + d) % n};
    };
    auto req = [&](int id) { p = tr_press{TR_PK_REQ, id, 0}; };
    if (const tr_rowdef *rd = tr_rowdef_of(page, row)) /* round 2 (3.7) */
    {
        if (rd->hold >= 0) /* a hold: never when greyed; OFF / ON toggles on Left, Right or Cross; a value row steps,
                            * clamped at both ends, Cross does nothing */
        {
            const int n = TR_HOLD_NVALS[rd->hold], c = cur >= 0 && cur < n ? cur : 0;
            if (g)
                ;
            else if (n == 2 && (d || cross))
                p = tr_press{TR_PK_HOLD, rd->hold, c ? 0 : 1};
            else if (n > 2 && d && c + d >= 0 && c + d < n)
                p = tr_press{TR_PK_HOLD, rd->hold, c + d};
        }
        else if (d && rd->pick >= 0) /* a pick: also while greyed */
            pick(rd->pick, TR_PICK_N[rd->pick]);
        else if (cross && !g && rd->req >= 0)
            req(rd->req);
        return p;
    }
    if (page == MD_TR)
        switch (row)
        {
        case TR_R_WAYPOINT:
            if (cross && !g)
                req(TR_REQ_WP);
            break;
        case TR_R_PLACE: /* T13: Left / Right pick (also greyed), Cross goes */
            if (d)
                pick(TR_PICK_PLACE, TR_NPLACE);
            else if (cross && !g)
                req(TR_REQ_PLACE);
            break;
        case TR_R_SLOT:
            if (d)
                pick(TR_PICK_SLOT, TR_NSLOTS);
            break;
        case TR_R_GOTO:
            if (cross && !g)
                req(TR_REQ_GOTO);
            break;
        case TR_R_SAVE:
            if (cross && !g)
                req(TR_REQ_SAVE);
            break;
        case TR_R_STATE:
            if (cross)
                req(TR_REQ_SWITCH);
            break;
        }
    else if (page == MD_TRO)
        switch (row)
        {
        case TR_O_HOUR:
            if (d && !g)
                p = tr_press{TR_PK_HOUR, 0, d};
            break;
        case TR_O_FREEZE:
            if ((d || cross) && !g)
                p = tr_press{TR_PK_FREEZE, 0, cur ? 0 : 1};
            break;
        case TR_O_WEATHER:
            if (d)
                pick(TR_PICK_WEATHER, TR_NWEATHER);
            else if (cross && !g)
                req(TR_REQ_WEATHER);
            break;
        case TR_O_CLEAR:
            if (cross && !g)
                req(TR_REQ_CLEAR);
            break;
        case TR_O_SEASON: /* Left / Right pick, Cross applies (GAME: stops our tries, greyed or not) */
            if (d)
                pick(TR_PICK_SEASON, TR_NSEASON);
            else if (cross && (!g || cur == TR_SEASON_GAME))
                req(TR_REQ_SEASON);
            break;
        case TR_O_LIGHT: /* F4: shown only, WINDYLIGHTING's row changes it (TR_LIGHT_RO); else Left, Right or Cross: the
                          * other lighting, never when greyed */
            if (!TR_LIGHT_RO && (d || cross) && !g && it.label)
                p = tr_press{TR_PK_LIGHT, 0, cur ? 0 : 1};
            break;
        }
    return p;
}
