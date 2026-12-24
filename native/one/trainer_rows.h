/* trainer_rows.h - the Trainer's fixed facts for PPSA38500 01.002.001 (THIET-KE-TRAINER.md, "MVP for tonight" M1-M5):
 * the game's clock, pause, frame and game-mode words, the two tick anchors' expected bytes, the natives the MVP calls,
 * the weather types, and the small pure helpers both sides use. Shared by the payload (native/one/trainer.inc), the
 * module (native/m3b3/trainer.inc, menu_tr.h) and the host test (native/one/tests/trainer_test.c). No console code.
 *
 * Credits - the sources the ids, the call forms and the tick point come from (no file of theirs is in this repository):
 *   GTA VI NativeDB from ScriptHook VI (github.com/modpapi/scripthook-vi), CC BY 4.0. Changed: reduced to the natives
 *   this mod calls.
 *   Native call forms and game-mode check after ScriptHook VI (modpapi, GPL-3.0-or-later).
 *   Script tick point on PS5 after Chiev VI / ScriptHook VI PS5 (GPL-3.0-or-later).
 * Every address is this game build's, measured on its own eboot (ps5-fsr4-lite/trainer: hook_sites.py, ps5_natives.py);
 * a handler's id is checked in the game's code by the payload before any row that needs it is offered. */
#pragma once
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

#define TR_GAME_VER "01.002.001"

/* ---- data words (M1) [measured] ---- */
#define TR_VA_HOUR 0xDCEC6E0u       /* int32: what GET_CLOCK_HOURS returns, what SET_CLOCK_TIME writes */
#define TR_VA_MINUTE 0xDCEC6E4u     /* int32 */
#define TR_VA_SECOND 0xDCEC6E8u     /* int32 */
#define TR_VA_PAUSE 0xC354BA0u      /* byte: PAUSE_CLOCK writes arg != 0 here */
#define TR_VA_TIMER 0xE799610u      /* int32: what GET_GAME_TIMER returns */
#define TR_VA_FRAME 0xE799614u      /* int32: what GET_FRAME_COUNT returns (moves only while the game runs) */
#define TR_VA_MODE_PTR 0xDCECDE8u   /* the game-mode object */
#define TR_MODE_CUR_OFF 0x40u       /* uint32: the current mode */
#define TR_MODE_REQ_OFF 0x48u       /* uint32: the requested mode */

/* ---- the game modes (section 3) ---- */
#define TR_MODE_STORY_ID 0x5B5EEFFEu /* joaat("Story000") */
#define TR_MODE_STORY_ALT 0xFF2E93E0u /* the other value the setup writes beside Story000 */
#define TR_MODE_DEFAULT 0x31B22B23u   /* joaat("DefaultGameMode") */
static const uint32_t TR_MODE_OTHERS[5] = {0x609AE393u, 0x62C09CC6u, 0x8D3A6A32u, 0xA4F76795u, 0xC4986FCDu};
enum
{
    TR_MODE_NOOBJ, /* no game-mode object (or not readable): wait */
    TR_MODE_WAIT,  /* the default mode, zeros, anything not known: wait */
    TR_MODE_STORY, /* both words story: the trainer may work */
    TR_MODE_OTHER  /* one of the five other content ids in either word: off until the game closes (latched) */
};
/* the guard's decision on the two words (fail-closed: only both Story000, or both the other story value, is story) */
static inline int tr_mode_decide(int obj_ok, uint32_t cur, uint32_t req)
{
    if (!obj_ok)
        return TR_MODE_NOOBJ;
    for (int i = 0; i < 5; i++)
        if (cur == TR_MODE_OTHERS[i] || req == TR_MODE_OTHERS[i])
            return TR_MODE_OTHER;
    if ((cur == TR_MODE_STORY_ID && req == TR_MODE_STORY_ID) || (cur == TR_MODE_STORY_ALT && req == TR_MODE_STORY_ALT))
        return TR_MODE_STORY;
    return TR_MODE_WAIT;
}

/* ---- the tick anchors (M2) [measured] ---- */
#define TR_VA_SCRIPT_CALL 0x124F2D0u /* anchor A: script_call's entry */
#define TR_SC_LEN 17u                /* push rbp ... sub rsp, 0x18: no rip-relative operand, a boundary at 17 */
#define TR_VA_GGT 0x6BC4590u         /* anchor B: GET_GAME_TIMER, replaced whole */
#define TR_GGT_LEN 14u
#define TR_GGT_ID 0x582C0998B0981713ull
static const uint8_t TR_SC_BYTES[TR_SC_LEN] = {0x55, 0x48, 0x89, 0xE5, 0x41, 0x57, 0x41, 0x56, 0x41,
                                               0x55, 0x41, 0x54, 0x53, 0x48, 0x83, 0xEC, 0x18};
static const uint8_t TR_GGT_BYTES[TR_GGT_LEN] = {0x83, 0x7F, 0x10, 0x00, 0x78, 0x0F, 0x48,
                                                 0x63, 0x05, 0x73, 0x50, 0xBD, 0x07, 0x48};
/* the jump written over an anchor: movabs r11, target ; jmp r11 (13 bytes), the rest nop. NOT jmp [rip + 0] with the
 * address after it (M2's first form): the game's code pages are execute-only for the game's own instructions too
 * (ps5fg.c install_count_stub: the first world-wait stub's jmp [rip + 0] would have faulted), so the jump may not read
 * its target from there. r11 is scratch at a call boundary (no argument in it), at both entries. */
#define TR_JMP_LEN 13u
static inline int tr_detour_bytes(uint8_t *out, size_t len, uint64_t target)
{
    if (len < TR_JMP_LEN || len > 32u)
        return -1;
    out[0] = 0x49, out[1] = 0xBB;
    memcpy(out + 2, &target, 8);
    out[10] = 0x41, out[11] = 0xFF, out[12] = 0xE3;
    for (size_t i = TR_JMP_LEN; i < len; i++)
        out[i] = 0x90;
    return 0;
}
/* the three writes into running code, in order (M2): 1. EB FE (a jump to itself) over the first two bytes - written as
 * the first 8 bytes, the other 6 unchanged, so a kernel copy of an aligned qword puts both bytes in at once; wait, so
 * every thread inside the old first bytes has left them; 2. bytes 2..len-1; 3. the first 8 bytes of the new code. */
struct tr_wstep
{
    uint32_t off, len;
    uint8_t b[32];
};
static inline int tr_detour_steps(const uint8_t *orig, const uint8_t *patch, size_t len, struct tr_wstep st[3])
{
    if (len < 8u || len > 32u)
        return -1;
    memset(st, 0, 3 * sizeof(st[0]));
    st[0].off = 0, st[0].len = 8;
    memcpy(st[0].b, orig, 8);
    st[0].b[0] = 0xEB, st[0].b[1] = 0xFE;
    st[1].off = 2, st[1].len = (uint32_t)(len - 2u);
    memcpy(st[1].b, patch + 2, len - 2u);
    st[2].off = 0, st[2].len = 8;
    memcpy(st[2].b, patch, 8);
    return 0;
}

/* ---- the module <-> payload handshake ---- */
/* the module writes this file at its start (menu_install): where its tick entries and its shared words are */
#define TR_THUNK_FILE "/data/viceFx/ps5-framegen-logs/ps5-trainer-thunk.txt"
#define TR_THUNK_MAGIC 0x314B4E5548545254ull  /* "TRTHUNK1": the 8 bytes right before tr_scriptcall_thunk */
#define TR_GGT_MAGIC 0x31544747545254ull      /* "TRTGGT1\0": the 8 bytes right before tr_ggt_entry */
#define TR_SHARED_MAGIC 0x3352485354525452ull /* "RTRTSHR3": the first word of the module's tr_shared (F8.5) */
#define TR_THUNK_HEAD 0x08EC8348u             /* tr_scriptcall_thunk's first 4 bytes: sub rsp, 8 */
/* in the module's data; the payload writes bound, then seen, then (once the jump is in) anchor. Round 2
 * (THIET-KE-TRAINER2.md 2.2): bound and seen are 64-bit (the natives no longer fit 32 bits). F8.5: the module writes
 * quiet / quiet_why, the payload reads them; the mark is RTRTSHR3, so a payload of round 2 never reads past a round 3
 * module's words or the reverse (the payload checks the mark first) */
struct tr_shared
{
    uint64_t magic;
    uint64_t bound;     /* the natives whose id the payload found in their handler (bit TR_N_*) */
    uint64_t seen;      /* 1: the payload read this (its switch was on) */
    uint32_t anchor;    /* 1: the jump is in script_call; 2: in GET_GAME_TIMER; 0: none */
    uint32_t fail;      /* the payload's reason when there is none (TR_FAIL_*) */
    uint32_t season_ok; /* 1: the season setter and its lock calls hold the expected bytes (ViceTuner port V6) */
    uint32_t spawn_ok;  /* 1: the game's vehicle cheat function and its handle word hold the expected bytes (T9) */
    uint32_t quiet;     /* F8.5, the module: 1 while the launch has settled (tr_quiet_decide), the jump may go in */
    uint32_t quiet_why; /* F8.5, the module: why not yet (TR_Q_*), for the payload's log */
};
enum
{
    TR_FAIL_NONE,
    TR_FAIL_BYTES,    /* the tick point's bytes are not the expected ones */
    TR_FAIL_WRITE,    /* the write into the game's code failed (put back) */
    TR_FAIL_GATE,     /* PLAYER_PED_ID / IS_SCREEN_FADED_IN not found: a tick would do nothing */
    TR_FAIL_ELSEWHERE, /* the tick point already jumps somewhere else */
    TR_FAIL_BUSY      /* F8.5: the launch did not settle within TR_QUIET_WAIT_S: no jump this launch */
};

/* ---- F8.5: the jump goes in only once the launch has settled ----
 * 12-17 (FIND-lsfg-crash-xo-1217.md): the jump written while our launch compiles ran (FSR4 rcas, LSFG's 76 kernels,
 * the chain builds) crashed the game in ~20-40 % of launches (an XO fault on a game thread at 0x15f1c4b, 2-5 log lines
 * after "detour in"); written on a light launch, 0 of 10; the switch off, 0 of 6. So the payload reads the natives at
 * once but writes the jump only when the module says the launch is quiet: up a while, no heavy call on the frame
 * worker (a compile, a build: TR_BUSY_CALL_MS or more) for TR_QUIET_MS, the game's render reset closed, no LSFG build
 * still to come. Bounded: TR_QUIET_WAIT_S, then no tick this launch (the State row says so). */
#define TR_QUIET_START_MS 20000u /* the module up at least this long (the launch's first compiles come in its first s) */
#define TR_QUIET_MS 10000u       /* no heavy call on the worker for this long (LSFG's 120-frame gate is ~3.5 s) */
#define TR_BUSY_CALL_MS 100u     /* a call on the worker this long is a compile or a build (a switches poll: ~3 ms) */
#define TR_QUIET_WAIT_S 300      /* the payload's bound, from the natives read */
enum
{
    TR_Q_SETTLED,
    TR_Q_STARTING, /* the module started less than TR_QUIET_START_MS ago */
    TR_Q_RESET,    /* the game's render reset is asked for or running */
    TR_Q_LSFG,     /* the LSFG build is still to come */
    TR_Q_BUILD,    /* a heavy call on the worker less than TR_QUIET_MS ago */
    TR_Q_COUNT
};
static const char *const TR_Q_NAMES[TR_Q_COUNT] = {"settled", "the module started less than 20 s ago",
                                                    "the game's render reset is open", "the LSFG build is still to come",
                                                    "a compile or a build ran in the last 10 s"};
static inline int tr_quiet_decide(uint64_t up_ms, uint64_t since_busy_ms, int reset_open, int lsfg_to_come)
{
    if (up_ms < TR_QUIET_START_MS)
        return TR_Q_STARTING;
    if (reset_open)
        return TR_Q_RESET;
    if (lsfg_to_come)
        return TR_Q_LSFG;
    if (since_busy_ms < TR_QUIET_MS)
        return TR_Q_BUILD;
    return TR_Q_SETTLED;
}
static inline int tr_thunk_format(char *buf, size_t cap, uint64_t thunk, uint64_t ggt, uint64_t shared)
{
    const int n = snprintf(buf, cap, "thunk=%#llx ggt=%#llx shared=%#llx\n", (unsigned long long)thunk,
                           (unsigned long long)ggt, (unsigned long long)shared);
    return n > 0 && (size_t)n < cap ? n : -1;
}
static inline int tr_hex_after(const char *s, const char *key, uint64_t *v)
{
    const char *p = strstr(s, key);
    if (!p)
        return 0;
    p += strlen(key);
    if (p[0] != '0' || (p[1] != 'x' && p[1] != 'X'))
        return 0;
    p += 2;
    uint64_t x = 0;
    int n = 0;
    for (;; p++, n++)
    {
        const char c = *p;
        const int d = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
        if (d < 0)
            break;
        if (n >= 16)
            return 0;
        x = (x << 4) | (uint64_t)d;
    }
    if (!n)
        return 0;
    *v = x;
    return 1;
}
/* 1 when all three are there and look like user addresses */
static inline int tr_thunk_parse(const char *s, uint64_t *thunk, uint64_t *ggt, uint64_t *shared)
{
    if (!s || !tr_hex_after(s, "thunk=", thunk) || !tr_hex_after(s, "ggt=", ggt) || !tr_hex_after(s, "shared=", shared))
        return 0;
    const uint64_t lo = 0x10000ull, hi = 0x0000800000000000ull;
    return *thunk >= lo && *thunk < hi && *ggt >= lo && *ggt < hi && *shared >= lo && *shared < hi;
}

/* ---- the natives (M3; round 2: THIET-KE-TRAINER2.md 2.1): handler VAs measured on 01.002.001, ids / cells from the
 * NativeDB ---- */
enum
{
    TR_N_PLAYER_PED_ID,
    TR_N_GET_PLAYER_INDEX,
    TR_N_IS_SCREEN_FADED_IN,
    TR_N_SET_CLOCK_TIME,
    TR_N_SET_WEATHER_TYPE,
    TR_N_CLEAR_OVERRIDE_WEATHER,
    TR_N_CLEAR_WEATHER_TYPE_PERSIST,
    TR_N_IS_WAYPOINT_ACTIVE,
    TR_N_GET_WAYPOINT_COORDS,
    TR_N_GET_ENTITY_COORDS,
    TR_N_GET_ENTITY_HEADING,
    TR_N_START_PLAYER_TELEPORT,
    TR_N_IS_PLAYER_TELEPORT_ACTIVE,
    TR_N_SET_ENTITY_COORDS,
    /* round 2 (THIET-KE-TRAINER2.md 2.1): the PLAYER, WEAPONS, VEHICLE and WORLD pages */
    TR_N_SET_ENTITY_INVINCIBLE, /* 14 */
    TR_N_GET_ENTITY_HEALTH,
    TR_N_SET_ENTITY_HEALTH,
    TR_N_GET_ENTITY_MAX_HEALTH,
    TR_N_DOES_ENTITY_EXIST,
    TR_N_CLEAR_PLAYER_WANTED_LEVEL, /* 19 */
    TR_N_SET_MAX_WANTED_LEVEL,
    TR_N_GET_MAX_WANTED_LEVEL,
    TR_N_GET_PLAYER_WANTED_LEVEL,
    TR_N_RAISE_PLAYER_WANTED_LEVEL, /* VI_RAISE_PLAYER_WANTED_LEVEL */
    TR_N_RESTORE_PED_STAMINA,       /* 24 */
    TR_N_GET_PED_MAX_STAMINA,
    TR_N_SET_PED_MOVE_RATE_OVERRIDE,
    TR_N_SET_ENTITY_VISIBLE,
    TR_N_SET_PED_INFINITE_AMMO_CLIP,
    TR_N_SET_PED_AMMO_BY_TYPE, /* 29 */
    TR_N_IS_PED_IN_ANY_VEHICLE,
    TR_N_GET_VEHICLE_PED_IS_USING,
    TR_N_SET_VEHICLE_FIXED,
    TR_N_SET_VEHICLE_ENGINE_HEALTH,
    TR_N_SET_VEHICLE_BODY_HEALTH, /* 34 */
    TR_N_SET_VEHICLE_PETROL_TANK_HEALTH,
    TR_N_SET_VEHICLE_STRONG,
    TR_N_SET_VEHICLE_TYRES_CAN_BURST,
    TR_N_SET_VEHICLE_CAN_BE_VISIBLY_DAMAGED,
    TR_N_SET_VEHICLE_ON_GROUND_PROPERLY, /* 39 */
    TR_N_SET_TIME_SCALE,
    TR_N_VEHICLE_DENSITY,        /* SET_VEHICLE_DENSITY_MULTIPLIER_THIS_FRAME */
    TR_N_RANDOM_VEHICLE_DENSITY, /* SET_RANDOM_VEHICLE_DENSITY_MULTIPLIER_THIS_FRAME */
    TR_N_PARKED_VEHICLE_DENSITY, /* SET_PARKED_VEHICLE_DENSITY_MULTIPLIER_THIS_FRAME */
    TR_N_PED_DENSITY,            /* 44: SET_PED_DENSITY_MULTIPLIER_THIS_FRAME */
    TR_N_SCENARIO_PED_DENSITY,   /* SET_SCENARIO_PED_DENSITY_MULTIPLIER_THIS_FRAME */
    TR_N_AMBIENT_PED_DENSITY,    /* _SET_AMBIENT_PED_DENSITY_MULTIPLIER_THIS_FRAME */
    TR_N_IS_MODEL_A_VEHICLE,     /* 47 */
    TR_N_REQUEST_MODEL,
    TR_N_HAS_MODEL_LOADED,
    TR_N_SET_MODEL_AS_NO_LONGER_NEEDED, /* 50 */
    TR_N_IS_PED_JUMPING,                /* 51: T10, Super jump (experimental: THIET-KE-TRAINER2.md 2.8's kill rule) */
    TR_N_SET_ENTITY_VELOCITY,           /* 52 */
    TR_N_GET_ENTITY_SPEED_VECTOR,       /* 53 */
    TR_N_GIVE_WEAPON_COLLECTION,        /* 54: T12, Weapon set (_GIVE_WEAPON_COLLECTION_TO_PED, a guide name) */
    TR_N_GET_CLOSEST_VEHICLE,           /* 55: T9b, the spawned vehicle found again to put it on the ground */
    TR_N_SET_PED_CAN_RAGDOLL,           /* 56: T14, PLAYER's No ragdoll (the gap list, TRAINER-GAP.md) */
    TR_N_SET_POLICE_IGNORE_PLAYER,      /* 57: T15, PLAYER's Ignored by */
    TR_N_SET_EVERYONE_IGNORE_PLAYER,    /* 58 */
    TR_N_MODIFY_VEHICLE_TOP_SPEED,      /* 59: T16, VEHICLE's Top speed */
    TR_N_SET_PED_CAN_BE_KNOCKED_OFF_VEHICLE, /* 60: T17, VEHICLE's Seatbelt */
    TR_N_SET_VEHICLE_DIRT_LEVEL,        /* 61: T18, VEHICLE's Wash */
    TR_N_COUNT
};
struct tr_native
{
    const char *name;
    uint64_t id;
    uint32_t va;     /* the handler's start */
    uint32_t id_off; /* where the id's 8 bytes sit, from the start (measured; the payload searches the whole window) */
    int8_t argc, retc;
};
static const struct tr_native TR_NATIVES[TR_N_COUNT] = {
    {"PLAYER_PED_ID", 0x6471F11FF69D8A77ull, 0x6C7C1D0u, 0x07Eu, 0, 2},
    {"GET_PLAYER_INDEX", 0x26A8372BB81C7A4Full, 0x6C7C550u, 0x03Bu, 0, 1},
    {"IS_SCREEN_FADED_IN", 0x0430B50DC8065BD9ull, 0x6B19920u, 0x063u, 0, 1},
    {"SET_CLOCK_TIME", 0x04D21127C5AD3A60ull, 0x6B144D0u, 0x2F2u, 4, 0},
    {"SET_WEATHER_TYPE", 0x01F6A4A5A6E8B0E5ull, 0x6BC52E0u, 0x1ACu, 7, 0},
    {"CLEAR_OVERRIDE_WEATHER", 0x9001C33C7F5C670Eull, 0x6BC97E0u, 0x102u, 0, 0},
    {"CLEAR_WEATHER_TYPE_PERSIST", 0xECE1B51627A201A3ull, 0x6BCC050u, 0x03Cu, 0, 0},
    {"IS_WAYPOINT_ACTIVE", 0x3954A11BDFD4E440ull, 0x6D15650u, 0x061u, 0, 1},
    {"_GET_WAYPOINT_COORDS", 0x3C0878C4D64CF2F8ull, 0x6D16CB0u, 0x0DCu, 0, 2},
    {"GET_ENTITY_COORDS", 0x6C660BB25792A0F9ull, 0x6B5D2E0u, 0x0F7u, 3, 2},
    {"GET_ENTITY_HEADING", 0x91D0AAF83DCF226Aull, 0x6B5EAF0u, 0x10Du, 2, 1},
    {"START_PLAYER_TELEPORT", 0xA12259A42077DD3Aull, 0x6C7E770u, 0x4ACu, 10, 0},
    {"IS_PLAYER_TELEPORT_ACTIVE", 0x787C014AF7A11514ull, 0x6C80EE0u, 0x044u, 0, 1},
    {"SET_ENTITY_COORDS", 0xF9F5FD94F97BC258ull, 0x6B5E540u, 0x087u, 9, 0},
    /* round 2 (THIET-KE-TRAINER2.md 2.1), measured in the owner's eboot with ps5_natives.py. The cells as the handler
     * reads them (an entity reference takes two, a float sits in the low 32 bits of one), then NativeDB's confidence */
    {"SET_ENTITY_INVINCIBLE", 0x3BD903475A3C78C9ull, 0x6B63A70u, 0x121u, 3, 0},              /* [2,1] verified-medium */
    {"GET_ENTITY_HEALTH", 0x158C3F087DC97878ull, 0x6B5D3F0u, 0x048u, 2, 1},                  /* [2] verified-high */
    {"SET_ENTITY_HEALTH", 0x742054EA53D89812ull, 0x6B5E690u, 0x387u, 7, 0},                  /* [2,1,2,1,1] verified-medium */
    {"GET_ENTITY_MAX_HEALTH", 0x92E8F3C3EA28A89Full, 0x6B62670u, 0x0CDu, 3, 1},              /* [2,1] verified-high */
    {"DOES_ENTITY_EXIST", 0xD1F0E9882BD42914ull, 0x6B5D230u, 0x093u, 2, 1},                  /* [2] corroborated */
    {"CLEAR_PLAYER_WANTED_LEVEL", 0x6D738559B1B46693ull, 0x6BBAD60u, 0x18Bu, 2, 0},          /* [2] verified-medium */
    {"SET_MAX_WANTED_LEVEL", 0x11DC91E6D75B42D3ull, 0x6BBBEA0u, 0x045u, 1, 0},               /* [1] verified-high */
    {"GET_MAX_WANTED_LEVEL", 0x1D4867B52FB3052Eull, 0x6BBBB20u, 0x03Eu, 0, 1},               /* [] corroborated */
    {"GET_PLAYER_WANTED_LEVEL", 0xF6740262543ACD06ull, 0x6BB9B40u, 0x102u, 2, 1},            /* [2] verified-medium */
    {"VI_RAISE_PLAYER_WANTED_LEVEL", 0x88C97E5E37D82C5Full, 0x6BB9F60u, 0x0AEu, 3, 0},       /* [2,1] inferred-medium */
    {"_RESTORE_PED_STAMINA", 0x76405DE098A97F2Full, 0x6C41890u, 0x0D7u, 3, 0},               /* [2,1] guide */
    {"_GET_PED_MAX_STAMINA", 0x49EC11AA34BD501Dull, 0x6C3DD00u, 0x15Bu, 2, 1},               /* [2] guide */
    {"SET_PED_MOVE_RATE_OVERRIDE", 0x5AF5C62EF7A407F0ull, 0x6C60EF0u, 0x0F8u, 3, 0},         /* [2,1] corroborated */
    {"SET_ENTITY_VISIBLE", 0x37B27ED0E86B4B03ull, 0x6B60110u, 0x140u, 3, 0},                 /* [2,1] corroborated */
    {"SET_PED_INFINITE_AMMO_CLIP", 0x494358BE0455E1F9ull, 0x6D83800u, 0x141u, 3, 0},         /* [2,1] corroborated */
    {"SET_PED_AMMO_BY_TYPE", 0xEE189281A02E1E0Full, 0x6D7A720u, 0x1F5u, 5, 0},               /* [2,1,1,1] corroborated */
    {"IS_PED_IN_ANY_VEHICLE", 0xE2DA35F466854298ull, 0x6AECEA0u, 0x0F2u, 5, 1},              /* [2,1,1,1] corroborated */
    {"GET_VEHICLE_PED_IS_USING", 0xE5D157829F6B52FEull, 0x6AEEB50u, 0x162u, 3, 2},           /* [2,1] corroborated */
    {"SET_VEHICLE_FIXED", 0x562E51A9867EED7Dull, 0x6D95430u, 0x08Du, 2, 0},                  /* [2] corroborated */
    {"SET_VEHICLE_ENGINE_HEALTH", 0x74B9AB107423A466ull, 0x6DA6780u, 0x08Du, 3, 0},          /* [2,1] corroborated */
    {"SET_VEHICLE_BODY_HEALTH", 0x0D73985FAA33551Bull, 0x6DA1450u, 0x08Du, 3, 0},            /* [2,1] corroborated */
    {"SET_VEHICLE_PETROL_TANK_HEALTH", 0x1C4136B3954D6E71ull, 0x6DB2700u, 0x08Du, 3, 0},     /* [2,1] corroborated */
    {"SET_VEHICLE_STRONG", 0x36077FC254CEAAEAull, 0x6D96F10u, 0x0A4u, 3, 0},                 /* [2,1] corroborated */
    {"SET_VEHICLE_TYRES_CAN_BURST", 0xCAEF901A142F5B16ull, 0x6DAA5B0u, 0x0C4u, 3, 0},        /* [2,1] corroborated */
    {"SET_VEHICLE_CAN_BE_VISIBLY_DAMAGED", 0x17EEABE3B407ECE5ull, 0x6DBA9A0u, 0x0A7u, 3, 0}, /* [2,1] corroborated */
    {"SET_VEHICLE_ON_GROUND_PROPERLY", 0xFE1F80AD8D9CCCDAull, 0x6DB2690u, 0x060u, 5, 1},     /* [2,1,1,1] corroborated */
    {"SET_TIME_SCALE", 0xAF7AB7A9697D509Full, 0x6BC4840u, 0x0C5u, 1, 0},                     /* [1] corroborated */
    {"SET_VEHICLE_DENSITY_MULTIPLIER_THIS_FRAME", 0x03D84ECC9F9C8B14ull, 0x6DC3B10u, 0x0AAu, 1, 0},        /* corroborated */
    {"SET_RANDOM_VEHICLE_DENSITY_MULTIPLIER_THIS_FRAME", 0x6F1E15F3E06E2BBBull, 0x6DC7F40u, 0x073u, 1, 0}, /* corroborated */
    {"SET_PARKED_VEHICLE_DENSITY_MULTIPLIER_THIS_FRAME", 0xC729E2B501205689ull, 0x6DC7EC0u, 0x073u, 1, 0}, /* corroborated */
    {"SET_PED_DENSITY_MULTIPLIER_THIS_FRAME", 0x20E10293D13ADD21ull, 0x6C65DA0u, 0x03Fu, 1, 0},  /* inferred-medium */
    {"SET_SCENARIO_PED_DENSITY_MULTIPLIER_THIS_FRAME", 0x5E3FC76785AA9EBCull, 0x6C6ABE0u, 0x047u, 1, 0}, /* corroborated */
    {"_SET_AMBIENT_PED_DENSITY_MULTIPLIER_THIS_FRAME", 0x1DF591DA54F2AAC0ull, 0x6C6A230u, 0x047u, 1, 0}, /* guide */
    {"IS_MODEL_A_VEHICLE", 0xD21824F5CAB09D98ull, 0x6CD29B0u, 0x14Cu, 1, 1},                 /* [1] corroborated */
    {"REQUEST_MODEL", 0x9DB903CF05D701C5ull, 0x6CD1E10u, 0x03Du, 2, 0},                      /* [1,1] corroborated */
    {"HAS_MODEL_LOADED", 0x622A2E49ED7C4747ull, 0x6CD0CD0u, 0x045u, 1, 1},                   /* [1] corroborated */
    {"SET_MODEL_AS_NO_LONGER_NEEDED", 0xD742B065B5269106ull, 0x6CD6590u, 0x03Bu, 1, 0},      /* [1] corroborated */
    {"IS_PED_JUMPING", 0xFF5F4068312543A6ull, 0x6C373F0u, 0x0C8u, 2, 1},                     /* [2] corroborated */
    {"SET_ENTITY_VELOCITY", 0x91692E90E3664484ull, 0x6B61490u, 0x0D8u, 4, 0},                /* [2, x|y, z] corroborated */
    {"GET_ENTITY_SPEED_VECTOR", 0x95BE623A0D24F67Eull, 0x6B64340u, 0x0C8u, 3, 2},            /* [2,1] -> x|y, z; corroborated */
    {"_GIVE_WEAPON_COLLECTION_TO_PED", 0x338DA2FB7665FB50ull, 0x6D7A0B0u, 0x186u, 4, 0},     /* [2,1,1] guide */
    /* T9b: measured in the 01.002.001 eboot (2026-12-14): coords 16 bytes at args+0, radius float +0x10, model key
     * +0x18 (0: any), flags +0x20; the closest vehicle's two cells (zero: none) through ret */
    {"GET_CLOSEST_VEHICLE", 0xC9BAE7E4AD0BA2FCull, 0x6D97290u, 0x21Eu, 5, 2},                /* [2,1,1,1] corroborated */
    /* T13..T18, the gap list (ps5-fsr4-lite/TRAINER-GAP.md): measured in the 01.002.001 eboot with ps5_natives.py
     * (2026-12-14). Their effects as Chiev VI's trainer found them in game (docs/TRAINER.md, GPL-3.0-or-later): the two
     * ignore flags are flags of the ped's script-owned flag set; MODIFY_VEHICLE_TOP_SPEED takes a percent (0: the
     * vehicle's own again); SET_PED_CAN_BE_KNOCKED_OFF_VEHICLE takes 1 never, 0 the game's default */
    {"SET_PED_CAN_RAGDOLL", 0xA95AB1D54ED7C88Full, 0x6C3ED40u, 0x122u, 3, 0},                /* [2,1] corroborated */
    {"SET_POLICE_IGNORE_PLAYER", 0x3CDC5451252F7504ull, 0x6BBA9D0u, 0x151u, 3, 0},           /* [2,1] inferred-high */
    {"SET_EVERYONE_IGNORE_PLAYER", 0x76DA47ADCB9CF589ull, 0x6BBBD40u, 0x149u, 3, 0},         /* [2,1] corroborated */
    {"MODIFY_VEHICLE_TOP_SPEED", 0x8B353295CA526C73ull, 0x6DA3360u, 0x0E4u, 3, 0},           /* [2,1 float] corroborated */
    {"SET_PED_CAN_BE_KNOCKED_OFF_VEHICLE", 0xE4B883B7859ACA96ull, 0x6AF5060u, 0x199u, 3, 0}, /* [2,1] corroborated */
    {"SET_VEHICLE_DIRT_LEVEL", 0x116EA2F58A73CB9Full, 0x6D9E2B0u, 0x0DAu, 3, 0},             /* [2,1 float] corroborated */
};
/* the window the payload reads at each handler to find its id (M3 says 0x400; START_PLAYER_TELEPORT's id sits at
 * +0x4ac, so 0x800) */
#define TR_ID_WINDOW 0x800u
#define TR_BIT(n) (1ull << (n))
#define TR_ALL_BOUND (TR_BIT(TR_N_COUNT) - 1ull)
/* what each feature needs bound (the tick's gate is PLAYER_PED_ID + IS_SCREEN_FADED_IN) */
#define TR_NEED_GATE (TR_BIT(TR_N_PLAYER_PED_ID) | TR_BIT(TR_N_IS_SCREEN_FADED_IN))
#define TR_NEED_HOUR (TR_NEED_GATE | TR_BIT(TR_N_SET_CLOCK_TIME))
#define TR_NEED_WEATHER (TR_NEED_GATE | TR_BIT(TR_N_SET_WEATHER_TYPE))
#define TR_NEED_CLEAR (TR_NEED_GATE | TR_BIT(TR_N_CLEAR_OVERRIDE_WEATHER) | TR_BIT(TR_N_CLEAR_WEATHER_TYPE_PERSIST))
#define TR_NEED_POS (TR_NEED_GATE | TR_BIT(TR_N_GET_ENTITY_COORDS) | TR_BIT(TR_N_GET_ENTITY_HEADING))
#define TR_NEED_TP (TR_NEED_GATE | TR_BIT(TR_N_GET_PLAYER_INDEX) | TR_BIT(TR_N_START_PLAYER_TELEPORT) |               \
                    TR_BIT(TR_N_IS_PLAYER_TELEPORT_ACTIVE))
#define TR_NEED_TP_DIRECT (TR_NEED_GATE | TR_BIT(TR_N_SET_ENTITY_COORDS))
#define TR_NEED_WAYPOINT (TR_NEED_POS | TR_BIT(TR_N_IS_WAYPOINT_ACTIVE) | TR_BIT(TR_N_GET_WAYPOINT_COORDS))
/* round 2 (THIET-KE-TRAINER2.md 2.3, the "Needs" column; each with the tick's gate, as round 1's): one mask a feature,
 * so a native that is not found greys only the rows that call it */
#define TR_NEED_GOD (TR_NEED_GATE | TR_BIT(TR_N_SET_ENTITY_INVINCIBLE) | TR_BIT(TR_N_DOES_ENTITY_EXIST))
#define TR_NEED_NOWANTED (TR_NEED_GATE | TR_BIT(TR_N_CLEAR_PLAYER_WANTED_LEVEL) | TR_BIT(TR_N_SET_MAX_WANTED_LEVEL) |    \
                          TR_BIT(TR_N_GET_MAX_WANTED_LEVEL) | TR_BIT(TR_N_GET_PLAYER_WANTED_LEVEL) |                    \
                          TR_BIT(TR_N_RAISE_PLAYER_WANTED_LEVEL))
#define TR_NEED_WANTED (TR_NEED_GATE | TR_BIT(TR_N_CLEAR_PLAYER_WANTED_LEVEL) | TR_BIT(TR_N_GET_PLAYER_WANTED_LEVEL) |    \
                        TR_BIT(TR_N_RAISE_PLAYER_WANTED_LEVEL))
#define TR_NEED_HEAL (TR_NEED_GATE | TR_BIT(TR_N_GET_ENTITY_HEALTH) | TR_BIT(TR_N_SET_ENTITY_HEALTH) |                    \
                      TR_BIT(TR_N_GET_ENTITY_MAX_HEALTH))
#define TR_NEED_STAMINA (TR_NEED_GATE | TR_BIT(TR_N_RESTORE_PED_STAMINA) | TR_BIT(TR_N_GET_PED_MAX_STAMINA))
#define TR_NEED_RUN (TR_NEED_GATE | TR_BIT(TR_N_SET_PED_MOVE_RATE_OVERRIDE))
#define TR_NEED_INVIS (TR_NEED_GATE | TR_BIT(TR_N_SET_ENTITY_VISIBLE) | TR_BIT(TR_N_DOES_ENTITY_EXIST))
#define TR_NEED_AMMO (TR_NEED_GATE | TR_BIT(TR_N_SET_PED_INFINITE_AMMO_CLIP) | TR_BIT(TR_N_DOES_ENTITY_EXIST))
#define TR_NEED_REFILL (TR_NEED_GATE | TR_BIT(TR_N_SET_PED_AMMO_BY_TYPE))
#define TR_NEED_VEH (TR_NEED_GATE | TR_BIT(TR_N_IS_PED_IN_ANY_VEHICLE) | TR_BIT(TR_N_GET_VEHICLE_PED_IS_USING))
#define TR_NEED_REPAIR (TR_NEED_VEH | TR_BIT(TR_N_SET_VEHICLE_FIXED) | TR_BIT(TR_N_SET_VEHICLE_ENGINE_HEALTH) |           \
                        TR_BIT(TR_N_SET_VEHICLE_BODY_HEALTH) | TR_BIT(TR_N_SET_VEHICLE_PETROL_TANK_HEALTH))
#define TR_NEED_VEHGOD (TR_NEED_VEH | TR_BIT(TR_N_SET_ENTITY_INVINCIBLE) | TR_BIT(TR_N_DOES_ENTITY_EXIST) |              \
                        TR_BIT(TR_N_SET_VEHICLE_STRONG) | TR_BIT(TR_N_SET_VEHICLE_TYRES_CAN_BURST) |                    \
                        TR_BIT(TR_N_SET_VEHICLE_CAN_BE_VISIBLY_DAMAGED))
#define TR_NEED_FLIP (TR_NEED_VEH | TR_BIT(TR_N_SET_VEHICLE_ON_GROUND_PROPERLY))
#define TR_NEED_SLOWMO (TR_NEED_GATE | TR_BIT(TR_N_SET_TIME_SCALE))
#define TR_NEED_TRAFFIC (TR_NEED_GATE | TR_BIT(TR_N_VEHICLE_DENSITY) | TR_BIT(TR_N_RANDOM_VEHICLE_DENSITY) |              \
                         TR_BIT(TR_N_PARKED_VEHICLE_DENSITY))
#define TR_NEED_PEDS (TR_NEED_GATE | TR_BIT(TR_N_PED_DENSITY) | TR_BIT(TR_N_SCENARIO_PED_DENSITY) |                      \
                      TR_BIT(TR_N_AMBIENT_PED_DENSITY))
/* Spawn (T9, 2.7): the model natives 47..50, and the vehicle read (riding: the earlier cheat vehicle is kept) */
#define TR_NEED_SPAWN (TR_NEED_VEH | TR_BIT(TR_N_IS_MODEL_A_VEHICLE) | TR_BIT(TR_N_REQUEST_MODEL) |                      \
                       TR_BIT(TR_N_HAS_MODEL_LOADED) | TR_BIT(TR_N_SET_MODEL_AS_NO_LONGER_NEEDED))
/* T9b: after the call, the new vehicle is looked for beside the player and put on the ground (55, 9, 39); without
 * them the spawn works as before and is not greyed */
#define TR_NEED_SPAWN_GROUND (TR_NEED_SPAWN | TR_BIT(TR_N_GET_ENTITY_COORDS) | TR_BIT(TR_N_GET_CLOSEST_VEHICLE) |          \
                              TR_BIT(TR_N_SET_VEHICLE_ON_GROUND_PROPERLY) | TR_BIT(TR_N_SET_ENTITY_VELOCITY))
/* T9c: on foot at the hand-over, the new vehicle is first brought in front of where the player stood (the position and
 * heading read, SET_ENTITY_COORDS); without them it is only put on the ground where the game left it */
#define TR_NEED_SPAWN_BRING (TR_NEED_SPAWN_GROUND | TR_NEED_POS | TR_BIT(TR_N_SET_ENTITY_COORDS))
/* Weapon set (T12): 54 */
#define TR_NEED_WSET (TR_NEED_GATE | TR_BIT(TR_N_GIVE_WEAPON_COLLECTION))
/* Super jump (T10): 51..53, and the vehicle read (2.8: only on foot) */
#define TR_NEED_JUMP (TR_NEED_VEH | TR_BIT(TR_N_IS_PED_JUMPING) | TR_BIT(TR_N_SET_ENTITY_VELOCITY) |                       \
                      TR_BIT(TR_N_GET_ENTITY_SPEED_VECTOR))
/* the gap list's rows (T14..T18): the ped holds also need DOES_ENTITY_EXIST (the old ped undone, as God mode's);
 * Top speed and Wash the vehicle read */
#define TR_NEED_NORAGDOLL (TR_NEED_GATE | TR_BIT(TR_N_SET_PED_CAN_RAGDOLL) | TR_BIT(TR_N_DOES_ENTITY_EXIST))
#define TR_NEED_IGNORED (TR_NEED_GATE | TR_BIT(TR_N_SET_POLICE_IGNORE_PLAYER) | TR_BIT(TR_N_SET_EVERYONE_IGNORE_PLAYER) |  \
                         TR_BIT(TR_N_DOES_ENTITY_EXIST))
#define TR_NEED_SEATBELT (TR_NEED_GATE | TR_BIT(TR_N_SET_PED_CAN_BE_KNOCKED_OFF_VEHICLE) | TR_BIT(TR_N_DOES_ENTITY_EXIST))
#define TR_NEED_TOPSPEED (TR_NEED_VEH | TR_BIT(TR_N_MODIFY_VEHICLE_TOP_SPEED) | TR_BIT(TR_N_DOES_ENTITY_EXIST))
#define TR_NEED_WASH (TR_NEED_VEH | TR_BIT(TR_N_SET_VEHICLE_DIRT_LEVEL))

/* the id's 8 bytes in a window of code: how many times (the first offset in *at, -1 none) */
static inline int tr_find_id(const uint8_t *buf, size_t n, uint64_t id, int *at)
{
    int count = 0;
    *at = -1;
    for (size_t i = 0; i + 8u <= n; i++)
        if (memcmp(buf + i, &id, 8) == 0)
        {
            if (*at < 0)
                *at = (int)i;
            count++;
        }
    return count;
}

/* ---- weather (M3: the row's order) [licensed list; joaat recomputed] ---- */
#define TR_NWEATHER 15
static const char *const TR_WEATHER_NAMES[TR_NWEATHER] = {
    "SUNNY", "HIGH PRESSURE", "CLOUDS", "OVERCAST", "DARK OVERCAST", "MISTY", "FOG", "DRIZZLE",
    "RAIN",  "SHOWER",        "THUNDER", "THUNDERSTORM", "HURRICANE", "HAIL", "SANDSTORM"};
static const uint32_t TR_WEATHER_HASH[TR_NWEATHER] = {
    0x614A1F91u, 0xF5A87B65u, 0x30FDAF5Cu, 0xBB898D2Du, 0x19D4F1D9u, 0x5974E8E5u, 0xD61BDE01u, 0x995C7F44u,
    0x54A69840u, 0xE72679D5u, 0xB677829Fu, 0x7C1C4A13u, 0x320D0951u, 0x75A9E268u, 0xB17F6111u};
/* the game's own names of those types, whose joaat the hashes are (the host test recomputes them) */
static const char *const TR_WEATHER_KEYS[TR_NWEATHER] = {
    "SUNNY", "HIGHPRESSURE", "CLOUDS", "OVERCAST", "OVERCASTDARK", "MISTY", "FOG", "DRIZZLE",
    "RAIN",  "SHOWER",       "THUNDER", "THUNDERSTORM", "HURRICANE", "HAIL", "SANDSTORM"};
static inline uint32_t tr_joaat(const char *s)
{
    uint32_t h = 0;
    for (; *s; s++)
    {
        const char c = (*s >= 'A' && *s <= 'Z') ? (char)(*s + 32) : *s;
        h += (uint8_t)c;
        h += h << 10;
        h ^= h >> 6;
    }
    h += h << 3;
    h ^= h >> 11;
    h += h << 15;
    return h;
}
/* the weather pick's file (/data/viceFx/ps5-fg-tr-weather): one number; anything else, or out of range: 0 (SUNNY) */
static inline int tr_weather_parse(const char *s)
{
    if (!s)
        return 0;
    while (*s == ' ' || *s == '\t')
        s++;
    if (*s < '0' || *s > '9')
        return 0;
    int v = 0;
    for (; *s >= '0' && *s <= '9' && v < 1000; s++)
        v = v * 10 + (*s - '0');
    return v < TR_NWEATHER ? v : 0;
}

/* ---- the season (ViceTuner port V6, THIET-KE-VICETUNER-PORT.md 3.6) ----
 * From ViceTuner v2.3.0 (github.com/HSgod/ViceTuner, commit 3bc7287, GPL-3.0; HSgod), src/core/heap_patch.c
 * weather_chapter_tick: the four season pairs {set hash, cycle hash}, the setter 0x53bacd0(set, cycle) called with
 * the lock at 0xe6b6f10 taken (lock 0x1050, unlock 0x1000), the three words that say a mission or script owns the
 * weather, the active cycle's walk, and the retry rule (at most 3 calls, 15 s apart, until the cycle is the one asked
 * for). Not taken: their 72-byte cave and mailbox at 0x151bf25 (the site of our Story Mode Weather Fix): here the
 * Trainer's script tick makes the call. */
#define TR_VA_LOCK_FN 0x1050u      /* lock(rdi = &lock) */
#define TR_VA_UNLOCK_FN 0x1000u    /* unlock(rdi = &lock) */
#define TR_VA_SEASON_SET 0x53BACD0u /* set(edi = set hash, esi = cycle hash) */
#define TR_VA_WX_LOCK 0xE6B6F10u
#define TR_VA_WX_OVR 0xD796D50u    /* byte: != 0 an override is on */
#define TR_VA_WX_FORCE 0xD796D68u  /* int: != -1 a forced weather */
#define TR_VA_WX_SCRIPT 0xD796D4Cu /* int: >= 0 the persist type: a script's, or our own Weather's (tr_wx_hold) */
#define TR_VA_CYC_ARR0 0xD7970B8u  /* the active cycle: arr0 (8), cnt0 (2) at +8, idx0 (4) at +0x10, idx1 (4) at +0x14 */
#define TR_VA_CYC_CNT0 0xD7970C0u
#define TR_VA_CYC_IDX0 0xD7970C8u
#define TR_VA_CYC_IDX1 0xD7970CCu
#define TR_SEASON_TRIES 3
#define TR_SEASON_GAP_NS 15000000000ull
static const uint8_t TR_UNLOCK_BYTES[16] = {0x48, 0x8B, 0x07, 0x4C, 0x8B, 0x47, 0x08, 0xFF,
                                            0x4F, 0x18, 0x75, 0x37, 0x49, 0x89, 0xC1, 0x48};
static const uint8_t TR_LOCK_BYTES[16] = {0x55, 0x48, 0x89, 0xE5, 0x41, 0x57, 0x41, 0x56,
                                          0x41, 0x55, 0x41, 0x54, 0x53, 0x50, 0x44, 0x8B};
static const uint8_t TR_SEASON_SET_BYTES[27] = {0x55, 0x48, 0x89, 0xE5, 0x41, 0x57, 0x41, 0x56, 0x41,
                                                0x55, 0x41, 0x54, 0x53, 0x48, 0x81, 0xEC, 0x98, 0x00,
                                                0x00, 0x00, 0x4C, 0x8B, 0x2D, 0xBD, 0xF2, 0x02, 0x05};
enum
{
    TR_SEASON_GAME, /* no call: the story's own season (Cross stops our tries) */
    TR_SEASON_FOG,
    TR_SEASON_RAIN,
    TR_SEASON_SUNNY,
    TR_SEASON_STORM,
    TR_NSEASON
};
static const char *const TR_SEASON_NAMES[TR_NSEASON] = {"GAME", "FOG", "RAIN", "SUNNY", "STORM"};
static const uint32_t TR_SEASON_SET[TR_NSEASON] = {0u, 0x3EAC282Au, 0x6A4FDBC9u, 0x91F6D955u, 0x6C51F409u};
static const uint32_t TR_SEASON_CYC[TR_NSEASON] = {0u, 0xD74C17E3u, 0x6F9D6D8Au, 0xE402EEEAu, 0xB0F34E0Cu};
/* the three words: the call is made only when no mission or script owns the weather */
static inline int tr_season_free(uint8_t ovr, int32_t force, int32_t script)
{
    return ovr == 0 && force == -1 && script < 0;
}
/* ---- who holds the weather [measured on 01.002.001's eboot, 2026-12-13, after the tr2run4..6 logs] ----
 * SET_WEATHER_TYPE (0x6bc52e0) in the Weather row's form (a1 = a2 = 1) sets the type now (0x14f2790) and writes its
 * index into TR_VA_WX_SCRIPT (0x6bc541b): the game's persist word, the word tr_season_free reads. So our own Weather
 * made the Season say "a script owns the weather". CLEAR_WEATHER_TYPE_PERSIST (0x6bcc050 -> 0x14f29f0(type, 1)) puts
 * -1 there (0x14f2b0a) only when 0x53bb0f0 finds that type in the active season's forecast; otherwise it starts a
 * transition to one of the season's types and the word stays (RAIN in a dry season, THUNDER, HURRICANE ...). While the
 * word is >= 0 the weather update skips the season's cycle (0x151c953). The override byte and the forced type are
 * written by other natives only (a mission's), never by the Weather row's. */
#define TR_VA_WX_PREV 0xD796D10u     /* int: the type the weather comes from */
#define TR_VA_WX_NEXT 0xD796D14u     /* int: ... the type it goes to */
#define TR_VA_WX_INTERP 0xD796D18u   /* float 0..1 between them */
#define TR_VA_WX_RAIN 0xD796D84u     /* float: what GET_RAIN_LEVEL returns; the update writes it from the time cycle */
#define TR_VA_WX_NTYPES 0xD796A00u   /* uint32: the weather types */
#define TR_VA_WX_TYPES 0xD796A38u    /* pointer to them, TR_WX_TYPE_STRIDE bytes each: +0 hash, +0x28 their values */
#define TR_VA_TC_RAIN_MOD 0xD42BC9Cu /* int: the rain modifier's index this frame (-1: none, no rain; 0x81fa5e6) */
#define TR_WX_TYPE_STRIDE 0x38u
#define TR_WX_TYPE_VALS 0x28u /* the pointer to the type's values */
#define TR_WX_VAL_RAIN 0x18u  /* float in them: the rain set-now copies (0x14f2790); the next update replaces it */
/* the instructions those facts rest on (the host test checks them with EBOOT=): va, length, bytes; each one's
 * rip-relative target is TR_VA_WX_SCRIPT */
static const struct tr_wx_site
{
    uint32_t va;
    uint8_t len;
    uint8_t bytes[7];
} TR_WX_SITES[4] = {
    {0x6BC541Bu, 6, {0x89, 0x1D, 0x2B, 0x19, 0xBD, 0x06}},       /* SET_WEATHER_TYPE a1 && a2: the word = the type */
    {0x6BC544Fu, 6, {0x89, 0x1D, 0xF7, 0x18, 0xBD, 0x06}},       /* SET_WEATHER_TYPE !a1 && a2: the same */
    {0x14F2B0Au, 6, {0x89, 0x05, 0x3C, 0x42, 0x2A, 0x0C}},       /* the persist release: the word = -1 */
    {0x151C953u, 7, {0x83, 0x3D, 0xF2, 0xA3, 0x27, 0x0C, 0x00}}, /* the update: >= 0 skips the season's cycle */
};
/* 0x14f29f0 calls the forecast search, and gives the word back only when it says yes (je past the release) */
#define TR_VA_WX_RELEASE_CALL 0x14F2A67u
static const uint8_t TR_WX_RELEASE_CALL_BYTES[13] = {0xE8, 0x84, 0x86, 0xEC, 0x03, 0x84, 0xC0,
                                                     0x0F, 0x84, 0xC6, 0x00, 0x00, 0x00};
enum
{
    TR_HOLD_NONE, /* the season's cycle runs */
    TR_HOLD_OURS, /* the persist word is the type our last Weather left there */
    TR_HOLD_GAME  /* the override byte, a forced type, or a persist type that is not ours: a mission or story script */
};
/* ours: the persist word our last SET_WEATHER_TYPE left (-1: none, or it has gone since) */
static inline int tr_wx_hold(uint8_t ovr, int32_t force, int32_t script, int32_t ours)
{
    if (ovr != 0 || force != -1)
        return TR_HOLD_GAME;
    if (script < 0)
        return TR_HOLD_NONE;
    return script == ours ? TR_HOLD_OURS : TR_HOLD_GAME;
}
/* ---- where SET_WEATHER_TYPE lands [measured: the eboot, and tr4run1 on the console, 2026-12-13] ----
 * The game has 168 types: the 15 the row names (#0..#14, each with its own rain value: DRIZZLE 0.40, RAIN 0.60,
 * SHOWER 0.20, THUNDERSTORM 1.00, HURRICANE 0.80, HAIL 0.30) and the newer am_* types with their season variants
 * (_sp, _su, _au, _w). After taking the weather lock the native sends the hash through a table of {from, to} pairs
 * loaded with the weather data (0x3c686c0 fills it), every pair in order, no stop at the first match (0x6bc5334..5a),
 * and only then looks the type up. That table sends RAIN to am_rain (#36), THUNDERSTORM and THUNDER to
 * am_thunder_storm (#43), HURRICANE to am_hurricane (#45): on the console #36 and #43 carry no rain of their own and
 * gave rain level 0.00 (time-cycle rain modifier -1), #45 carries 0.80 and gave 1.00. The weather lock is recursive
 * (0x1050: the same thread only counts up), so the tick can hold it, leave the pairs out (count 0) for its one call,
 * and put the count back before anyone else can take the lock: the native then lands on the entry the row names. */
#define TR_VA_WX_REMAP_N 0xD796A54u /* uint32: the {from, to} pairs */
#define TR_VA_WX_REMAP 0xD796A58u   /* pointer to them, 8 bytes each */
#define TR_WX_REMAP_MAX 4096u       /* more than this: not believed, the call goes as the game makes it */
/* the native's walk over the pairs (0x6bc5349): every pair, in order */
static inline uint32_t tr_wx_remap(uint32_t h, const uint32_t *pairs, uint32_t n)
{
    for (uint32_t i = 0; pairs && i < n; i++)
        if (pairs[2u * i] == h)
            h = pairs[2u * i + 1u];
    return h;
}
/* the row lands on the type it names (the pairs left out) only when that one carries more rain of its own than the
 * one the pairs send it to: RAIN #8 0.60 over am_rain 0.00; HURRICANE stays on am_hurricane (0.80 = 0.80, the one
 * that rained); a dry row (SUNNY, FOG ...) goes where the game sends it */
static inline int tr_wx_direct(int32_t named, float named_rain, int32_t game, float game_rain)
{
    if (named < 0 || named == game)
        return 0;
    return game < 0 || named_rain > game_rain;
}
/* the native's instructions this rests on (host test with EBOOT=): the lock first, then the pairs' count and pointer */
static const struct tr_wx_site TR_WX_REMAP_SITES[3] = {
    {0x6BC52F8u, 7, {0x48, 0x8D, 0x3D, 0x11, 0x1C, 0xAF, 0x07}}, /* lea rdi, [the weather lock] (then call 0x1050) */
    {0x6BC5334u, 6, {0x8B, 0x3D, 0x1A, 0x17, 0xBD, 0x06}},       /* mov edi, [the pairs' count] */
    {0x6BC533Fu, 7, {0x4C, 0x8B, 0x05, 0x12, 0x17, 0xBD, 0x06}}, /* mov r8, [the pairs] */
};
static const uint8_t TR_WX_LOCK_CALL_BYTES[5] = {0xE8, 0x4C, 0xBD, 0x43, 0xF9}; /* at 0x6bc52ff: call 0x1050 */

/* ---- the rain: what makes it, and how strong [measured on 01.002.001's eboot, 2026-12-13, after tr6run3 and
 * tr7run1] ----
 * The rain level (GET_RAIN_LEVEL's word, 0xd796d84) is written every frame by the weather update (0x151c98b) from the
 * time-cycle rain slot alone: weight x amount (0xd42bcac, 0x81fa61f), averaged with the slot's second lane by two
 * weights; with weight x amount at 0 the level is 0 (0x151c2d6). A type's own rain value (its values + 0x18) is only
 * copied into the level once by set-now (0x14f28a7); the next update writes over it. The slot is filled each frame by
 * the time-cycle modifier pass (0x81f94c0):
 *   index   the place of the rain modifier (hash 0xe947723d) in the loaded modifier list (0x81fa333..66): one number
 *           for the whole game, not a field of the 168 types. tr7run1 logged it as "time-cycle rain modifier 5".
 *   amount  the amount override (0xd42c030) when it is >= 0, else the time cycle's own: the rain var (1215), or, while
 *           var 1220 is not 0, the rain sampled at the player's place (0x1520610); never under the floor var (1217).
 *   weight  the frame's var 1210 (0x81fa565 -> the slot's +4, 0x820315d).
 * The index becomes -1 (no rain: the slot fades out) when block var 1207 or 1208 is above 0 or the amount is not
 * above 0 (0x81fa45f..f0); a forced index (0xd42c048) >= 0 wins over all that (0x81fa526..31). The game's own init
 * (0x81cc41f, 0x81cc42f) leaves the override at -1.0 and the forced index at -1; only the world freeze touches them
 * (0x53a20b0 keeps both lanes and writes the amount only when it is < 0; 0x6c92ae0 puts them back). So a type
 * "rains" when its time cycle gives an amount above 0 at the player's place: am_hurricane's does (tr7run1: rain var
 * 1.00, place 1.00, level 1.00), DRIZZLE #7, RAIN #8 and THUNDERSTORM #10 gave index -1 and level 0.00 (tr6run3).
 * The rain rows therefore land on their own entry and set the two words for as long as that weather is ours: the
 * index the game finds for the rain modifier, and the amount = the row's own rain value (DRIZZLE 0.40, RAIN 0.60,
 * SHOWER 0.20, THUNDERSTORM 1.00). THUNDER's own rain is 0.00, so THUNDER takes THUNDERSTORM's entry and amount.
 * HURRICANE stays where the game's pairs send it (am_hurricane, which rains by itself). SET_RAIN (0x6bc3e30) writes
 * 0xd796f84, which nothing reads. The names of the fallback types are the game's (NativeDB's script hash list). */
#define TR_VA_TC_FRAME 0xD799580u /* the blended time-cycle frame, floats */
#define TR_TC_NVARS 1408u
#define TR_TC_VAR_BLOCK_A 1207u /* 0xd79a85c */
#define TR_TC_VAR_BLOCK_B 1208u /* 0xd79a860 */
#define TR_TC_VAR_WEIGHT 1210u  /* 0xd79a868: the rain slot's weight */
#define TR_TC_VAR_RAIN 1215u    /* 0xd79a87c: the amount when var 1220 is 0 */
#define TR_TC_VAR_LANE_Y 1216u  /* 0xd79a880: the slot's second lane */
#define TR_TC_VAR_FLOOR 1217u   /* 0xd79a884: the amount's floor */
#define TR_TC_VAR_PLACE 1220u   /* 0xd79a890: not 0: the amount is sampled at the player's place */
#define TR_VA_TC_MODS_N 0xD42BCBCu      /* uint32: the time-cycle modifiers loaded */
#define TR_VA_TC_MODS 0xD42BCC0u        /* pointer to them, TR_TC_MOD_STRIDE bytes each, +0 the hash */
#define TR_TC_MOD_STRIDE 0x240u
#define TR_TC_MODS_MAX 4096u            /* more: not believed */
#define TR_TC_MOD_RAIN 0xE947723Du      /* the rain modifier */
#define TR_VA_TC_RAIN_STR 0xD42BCACu    /* float: the rain slot's weight x amount */
#define TR_VA_RAIN_AMOUNT 0xD42C030u    /* float: the amount override, < 0 none (the game's own value: -1.0) */
#define TR_VA_RAIN_FREEZE 0xD42C040u    /* float: the amount kept while the world is frozen */
#define TR_VA_RAIN_MOD_FORCE 0xD42C048u /* int32: the rain slot's index forced, < 0 none (the game's own value: -1) */
#define TR_VA_TC_STATE_PTR 0xD7000C8u   /* pointer to an int32: 2 while the world is frozen */
#define TR_TC_STATE_FROZEN 2
#define TR_RAIN_DRY_LEVEL 0.01f /* a rain level at or under this, 10 s after the row: the row's entry stays dry */
/* the instructions this rests on (host test with EBOOT=): va, length, bytes; rip: their rip-relative target (else 0) */
static const struct tr_tc_site
{
    uint32_t va;
    uint8_t len;
    uint8_t bytes[12];
    uint32_t rip;
} TR_TC_SITES[31] = {
    {0x81FA333u, 6, {0x8B, 0x05, 0x83, 0x19, 0x23, 0x05}, TR_VA_TC_MODS_N},          /* mov eax, [the modifiers' count] */
    {0x81FA344u, 7, {0x48, 0x8B, 0x15, 0x75, 0x19, 0x23, 0x05}, TR_VA_TC_MODS},      /* mov rdx, [the modifiers] */
    {0x81FA34Du, 6, {0x81, 0x3A, 0x3D, 0x72, 0x47, 0xE9}, 0},                        /* cmp [rdx], the rain modifier */
    {0x81FA358u, 7, {0x48, 0x81, 0xC2, 0x40, 0x02, 0x00, 0x00}, 0},                  /* add rdx, 0x240 */
    {0x81FA369u, 8, {0xC5, 0xFA, 0x10, 0x05, 0x1F, 0x05, 0x5A, 0x05}, TR_VA_TC_FRAME + 4u * TR_TC_VAR_PLACE},
    {0x81FA371u, 7, {0x48, 0x8B, 0x05, 0x50, 0x5D, 0x50, 0x05}, TR_VA_TC_STATE_PTR}, /* the freeze state */
    {0x81FA40Cu, 8, {0xC5, 0xFA, 0x10, 0x0D, 0x68, 0x04, 0x5A, 0x05}, TR_VA_TC_FRAME + 4u * TR_TC_VAR_RAIN},
    {0x81FA414u, 8, {0xC5, 0xFB, 0x10, 0x2D, 0x14, 0x1C, 0x23, 0x05}, TR_VA_RAIN_AMOUNT}, /* the two override lanes */
    {0x81FA41Cu, 4, {0x41, 0x83, 0xFE, 0x02}, 0},                                    /* frozen: the overrides only */
    {0x81FA43Cu, 5, {0xC5, 0xE8, 0xC2, 0xD5, 0x06}, 0},                              /* a lane < 0: the time cycle's */
    {0x81FA447u, 8, {0xC5, 0xFB, 0x10, 0x0D, 0x35, 0x04, 0x5A, 0x05}, TR_VA_TC_FRAME + 4u * TR_TC_VAR_FLOOR},
    {0x81FA44Fu, 8, {0xC5, 0xFA, 0x10, 0x15, 0x05, 0x04, 0x5A, 0x05}, TR_VA_TC_FRAME + 4u * TR_TC_VAR_BLOCK_A},
    {0x81FA4E0u, 8, {0xC5, 0xFA, 0x10, 0x0D, 0x78, 0x03, 0x5A, 0x05}, TR_VA_TC_FRAME + 4u * TR_TC_VAR_BLOCK_B},
    {0x81FA526u, 6, {0x8B, 0x0D, 0x1C, 0x1B, 0x23, 0x05}, TR_VA_RAIN_MOD_FORCE},     /* mov ecx, [the forced index] */
    {0x81FA531u, 4, {0x44, 0x0F, 0x49, 0xF9}, 0},                                    /* cmovns r15d, ecx: it wins */
    {0x81FA565u, 8, {0xC5, 0xFA, 0x10, 0x1D, 0xFB, 0x02, 0x5A, 0x05}, TR_VA_TC_FRAME + 4u * TR_TC_VAR_WEIGHT},
    {0x81FA5E6u, 7, {0x44, 0x89, 0x3D, 0xAF, 0x16, 0x23, 0x05}, TR_VA_TC_RAIN_MOD},  /* the index, for the log */
    {0x81FA61Fu, 5, {0xC5, 0xFA, 0x59, 0x41, 0x08}, 0},                              /* weight x amount */
    {0x81FA624u, 8, {0xC5, 0xFA, 0x11, 0x05, 0x80, 0x16, 0x23, 0x05}, TR_VA_TC_RAIN_STR},
    {0x820315Du, 5, {0xC5, 0xFA, 0x11, 0x59, 0x04}, 0},                              /* the slot's +4: the weight */
    {0x8203162u, 5, {0xC5, 0xFA, 0x11, 0x49, 0x08}, 0},                              /* the slot's +8: the amount */
    {0x151C2C2u, 8, {0xC5, 0xFA, 0x10, 0x0D, 0xE2, 0xF9, 0xF0, 0x0B}, TR_VA_TC_RAIN_STR}, /* the update reads it */
    {0x151C98Bu, 8, {0xC5, 0xFA, 0x11, 0x15, 0xF1, 0xA3, 0x27, 0x0C}, TR_VA_WX_RAIN},     /* ... and writes the level */
    {0x14F28A2u, 5, {0xC5, 0xFB, 0x10, 0x40, 0x18}, 0},                              /* set-now: the type's own rain */
    {0x14F28A7u, 8, {0xC5, 0xFB, 0x11, 0x05, 0xD5, 0x44, 0x2A, 0x0C}, TR_VA_WX_RAIN},     /* ... into the level, once */
    {0x81CC41Fu, 8, {0xC5, 0xF8, 0x11, 0x15, 0x09, 0xFC, 0x25, 0x05}, TR_VA_RAIN_AMOUNT}, /* init: -1, -1, -1, 1 */
    {0x81CC42Fu, 7, {0x48, 0x89, 0x0D, 0x12, 0xFC, 0x25, 0x05}, TR_VA_RAIN_MOD_FORCE},    /* init: -1 */
    {0x53A212Eu, 8, {0xC5, 0xFB, 0x11, 0x05, 0x0A, 0x9F, 0x08, 0x08}, TR_VA_RAIN_FREEZE}, /* freeze: both kept */
    {0x53A2150u, 8, {0xC5, 0xFA, 0x11, 0x15, 0xD8, 0x9E, 0x08, 0x08}, TR_VA_RAIN_AMOUNT}, /* ... set when < 0 */
    {0x6C92BDBu, 8, {0xC5, 0xFB, 0x11, 0x05, 0x4D, 0x94, 0x79, 0x06}, TR_VA_RAIN_AMOUNT}, /* unfreeze: put back */
    {0x6BC3E59u, 8, {0xC5, 0xFA, 0x11, 0x05, 0x23, 0x31, 0xBD, 0x06}, 0xD796F84u}, /* SET_RAIN: a word nothing reads */
};
#define TR_VA_RAIN_INIT_CONST 0x9AABEA0u /* the init's four floats: -1, -1, -1, 1 */
/* the rain modifier's place in the list, as 0x81fa333 finds it: the first entry with the hash (-1: none) */
static inline int32_t tr_tc_mod_find(const uint8_t *mods, uint32_t n, uint32_t hash)
{
    if (!mods || n > TR_TC_MODS_MAX)
        return -1;
    for (uint32_t i = 0; i < n; i++)
    {
        uint32_t h;
        memcpy(&h, mods + (uint64_t)i * TR_TC_MOD_STRIDE, 4);
        if (h == hash)
            return (int32_t)i;
    }
    return -1;
}
/* may the rain words be written: why not (TR_RAIN_OK: yes). The game's own values (-1.0, -1) are the only ones we
 * write over; the world frozen, the modifier not loaded, the row's entry missing or dry: no */
enum
{
    TR_RAIN_OK,
    TR_RAIN_NO_LOCK,     /* the weather lock's bytes not checked (season_ok): nothing written under it */
    TR_RAIN_NO_MOD,      /* the rain modifier is not in the loaded list (or the list not readable) */
    TR_RAIN_AMOUNT_SET,  /* the amount override is already >= 0: someone else's */
    TR_RAIN_FORCE_SET,   /* the forced index is already >= 0: someone else's */
    TR_RAIN_FROZEN,      /* the world is frozen */
    TR_RAIN_NO_STATE,    /* the freeze state's word not checked by the worker */
    TR_RAIN_NO_ENTRY,    /* the row's own entry is not in the type table */
    TR_RAIN_DRY_ENTRY,   /* its own rain value is not above 0 */
    TR_RAIN_NWHY
};
static const char *const TR_RAIN_WHY[TR_RAIN_NWHY] = {
    "ok", "the weather lock's bytes not checked", "the rain modifier not loaded", "the amount override already set",
    "the forced index already set", "the world is frozen", "the freeze state not readable",
    "the row's entry not in the table",
    "the row's entry carries no rain"};
static inline int tr_rain_free(int32_t mod, float amount, int32_t force, int32_t state)
{
    if (mod < 0)
        return TR_RAIN_NO_MOD;
    if (!(amount < 0.f))
        return TR_RAIN_AMOUNT_SET;
    if (force >= 0)
        return TR_RAIN_FORCE_SET;
    return state == TR_TC_STATE_FROZEN ? TR_RAIN_FROZEN : TR_RAIN_OK;
}
/* the rain rows: the row whose entry each lands on and whose own rain is its amount (-1: not a rain row this way;
 * HURRICANE rains by itself where the game sends it) */
static const int8_t TR_RAIN_ROW_AS[TR_NWEATHER] = {-1, -1, -1, -1, -1, -1, -1, 7 /* DRIZZLE */, 8 /* RAIN */,
                                                   9 /* SHOWER */, 11 /* THUNDER: THUNDERSTORM's */,
                                                   11 /* THUNDERSTORM */, -1, -1, -1};
/* where a rain row goes when the words cannot be written (the tr7 mapping, which rained), and after its own entry
 * stayed dry (then with the amount) */
static const char *const TR_WX_FALLBACK[TR_NWEATHER] = {
    0, 0, 0, 0, 0, 0, 0, "am_hurricane_au", "am_hurricane_au", "am_hurricane_au", "am_hurricane", "am_hurricane", 0, 0, 0};
enum
{
    TR_RAIN_PLAN_NONE,   /* not a rain row (or HURRICANE): the call as before, no words */
    TR_RAIN_PLAN_OWN,    /* its own entry, the pairs left out, the words set */
    TR_RAIN_PLAN_FB_AMT, /* its own entry stayed dry: the fallback type, the words set */
    TR_RAIN_PLAN_FB      /* the words may not be written: the fallback type, nothing written */
};
static inline int tr_rain_plan(int row, int why, int dry_before)
{
    if (row < 0 || row >= TR_NWEATHER || TR_RAIN_ROW_AS[row] < 0)
        return TR_RAIN_PLAN_NONE;
    if (why != TR_RAIN_OK)
        return TR_RAIN_PLAN_FB;
    return dry_before ? TR_RAIN_PLAN_FB_AMT : TR_RAIN_PLAN_OWN;
}
/* the active cycle's place: the second level's entry from the two indices (0 when out of range) */
static inline uint64_t tr_cycle_elem0(uint64_t arr0, uint32_t idx0, uint16_t cnt0)
{
    return arr0 && idx0 < cnt0 ? arr0 + (uint64_t)idx0 * 24u : 0u;
}
static inline uint64_t tr_cycle_at(uint64_t arr1, uint32_t idx1, uint16_t cnt1)
{
    return arr1 && idx1 < cnt1 ? arr1 + (uint64_t)idx1 * 40u : 0u;
}
/* the Season pick's file (/data/viceFx/ps5-fg-tr-season): one number 0..4; anything else 0 (GAME) */
static inline int tr_season_parse(const char *s)
{
    if (!s)
        return 0;
    while (*s == ' ' || *s == '\t')
        s++;
    if (*s < '0' || *s > '9')
        return 0;
    int v = 0;
    for (; *s >= '0' && *s <= '9' && v < 1000; s++)
        v = v * 10 + (*s - '0');
    return v < TR_NSEASON ? v : 0;
}

/* ---- Spawn (T9, THIET-KE-TRAINER2.md 2.7), measured in our own copy of 01.002.001 ----
 * The game's own "spawn a vehicle" cheat function: one argument, the 64-bit model key (rdi); 0x590 bytes, the next
 * function at 0x5378910; the game calls it from 9 places, each with a fixed key (movabs rdi, key; call at 0x53782ec).
 * It keeps the handle of the last vehicle it made in a 32-bit word and removes that vehicle when it makes the next;
 * the game's own code sets the word to "none" with or dword [word], 0x1ffff (0x537a395, 0x537a3b0). The payload
 * checks these bytes at install (spawn_ok); without them the address is never called. Fact sources: Chiev VI's notes
 * on the Z-ROX trainer (GPL-3.0-or-later) and vice-mod-menu-ps5 (Kuroosh; facts only, no code): the call from the
 * pad-read thread on this version, and keeping the earlier vehicle while riding (removing it crashed there). */
#define TR_VA_SPAWN_FN 0x5378380u   /* fn(rdi = the model key) */
#define TR_VA_SPAWN_WORD 0xA753E4Cu /* the last cheat vehicle's handle */
#define TR_VA_SPAWN_RD 0x5378488u   /* mov r13d, [rip -> the word] */
#define TR_VA_SPAWN_WR 0x53785B1u   /* mov [rip -> the word], r13d */
#define TR_SPAWN_NONE 0x1FFFFu      /* or'ed into the word: "none", as the game's own code does */
static const uint8_t TR_SPAWN_FN_BYTES[32] = {0x55, 0x48, 0x89, 0xE5, 0x41, 0x57, 0x41, 0x56, 0x41, 0x55, 0x41,
                                              0x54, 0x53, 0x48, 0x81, 0xEC, 0x28, 0x08, 0x00, 0x00, 0x4C, 0x8B,
                                              0x3D, 0x0D, 0x1C, 0x07, 0x05, 0x49, 0x8B, 0x07, 0x48, 0x89};
static const uint8_t TR_SPAWN_RD_BYTES[7] = {0x44, 0x8B, 0x2D, 0xBD, 0xB9, 0x3D, 0x05};
static const uint8_t TR_SPAWN_WR_BYTES[7] = {0x44, 0x89, 0x2D, 0x94, 0xB8, 0x3D, 0x05};
/* the Spawn row's 16 vehicles (2.5; MD_MAX_VALS). The key is the low 64 bits of MurmurHash3_x64_128 (seed 0) of the
 * lower-case model name, which the game's model natives take (joaat is another number); the host test recomputes each.
 * Names: ragetools/vi-data (commit 83e3ab2) as ScriptHook VI's vehicle list names them. Whether a key is a vehicle in
 * this game is asked at spawn time (IS_MODEL_A_VEHICLE). The pill font has no apostrophe: "BUFFALO '19" is BUFFALO. */
#define TR_NVEH 16
struct tr_veh
{
    const char *pill, *name;
    uint64_t key;
};
static const struct tr_veh TR_VEHS[TR_NVEH] = {
    {"BANSHEE", "banshee", 0x4892BE1F9E76DE37ull},     {"COQUETTE", "coquette", 0xEAAF21F38026627Dull},
    {"ITALI RSX", "italirsx", 0xFC18EF4CCE88602Dull},  {"THRAX", "thrax", 0x98616824B640027Aull},
    {"DOMINATOR", "dominator", 0x01A1AE9AB2380F78ull}, {"GAUNTLET HF", "gauntlet4", 0x1E4C5B339626C217ull},
    {"BUFFALO", "buffalo6", 0x006FB8715D528CAEull},    {"BALLER", "baller2", 0xAC66DA55BED1EB5Full},
    {"BISON", "bison", 0x81BDC927EE9C8D03ull},         {"OUTLAW", "outlaw", 0x047F7E807B407545ull},
    {"BURRITO", "burrito", 0x6D2E53BDC0867BE1ull},     {"CARBON RS", "carbonrs", 0x736D06980A834213ull},
    {"ENDURO", "enduro", 0xC63881012176A9D4ull},       {"BMX", "bmx", 0x70D54E4D43616BCBull},
    {"MAVERICK", "maverick", 0x7261F9EAA39B720Eull},   {"DODO", "dodo", 0xAFBE251620DAF34Dull},
};
/* T9c: how far in front of where the player stood each entry is brought (metres): more than half its length plus a
 * margin, so it does not land on the player - cars 9, motorbike and bicycle 4, helicopter 16 (rotor), plane 35
 * (wingspan): the distances chiev-vi's trainer uses for these kinds (docs: its AheadFor) */
static const uint8_t TR_VEH_AHEAD[TR_NVEH] = {9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 4, 4, 16, 35};
/* the Spawn pick's file (/data/viceFx/ps5-fg-tr-vehicle): the model name on the first line (a name, not an index, so a later
 * list change cannot point at another vehicle); spaces, tabs, CR and LF around it are dropped; unknown, empty or over
 * 31 characters: the first entry */
static inline int tr_veh_parse(const char *s)
{
    if (!s)
        return 0;
    while (*s == ' ' || *s == '\t')
        s++;
    size_t n = 0;
    while (s[n] && s[n] != '\n' && s[n] != '\r')
        n++;
    while (n && (s[n - 1] == ' ' || s[n - 1] == '\t'))
        n--;
    if (!n || n > 31)
        return 0;
    for (int i = 0; i < TR_NVEH; i++)
        if (strlen(TR_VEHS[i].name) == n && !memcmp(TR_VEHS[i].name, s, n))
            return i;
    return 0;
}

/* ---- Weapon set (T12, THIET-KE-TRAINER2.md 4 and 2.6): _GIVE_WEAPON_COLLECTION_TO_PED(ped, set, 0x066532DD) gives
 * a named set, and it REPLACES what the player carries (the save keeps the result). The game's scripts call it this
 * way (610 sites; 0x066532DD is "LoadOut"); Chiev VI's trainer confirmed it in game (its runs 47 and 50). Only the
 * three named sets below: what most of the other sets hold is not known. Each hash is the joaat of its name. */
#define TR_WSET_LOADOUT 0x066532DDu /* joaat("loadout") */
#define TR_NWSET 3
struct tr_wset
{
    const char *pill, *name;
    uint32_t hash;
};
static const struct tr_wset TR_WSETS[TR_NWSET] = {
    {"DEFAULT", "loadout_default", 0xAFEF2A99u},
    {"MELEE", "melee", 0x3B8F078Au},
    {"FIST & KNIFE", "fists_or_knife", 0x9D5558E1u},
};

/* ---- Places (T13): TRAINER's Place row, one teleport each through START_PLAYER_TELEPORT as Go to slot (heading 0).
 * The coordinates are Menyoo DX12's (menyooStuff/names.json of v3.1.0, MIT, Copyright (c) 2026 joeplenty), as Chiev VI's
 * trainer (GPL-3.0-or-later) carries them in samples/trainer/menyoo_data.inc; the choice of 16 and the pill names are
 * ours (the pill font has no apostrophe). ---- */
#define TR_NPLACE 16
struct tr_place
{
    const char *pill, *name; /* the row's pill; Menyoo's name (the log) */
    float x, y, z;
};
static const struct tr_place TR_PLACES[TR_NPLACE] = {
    {"AIRPORT", "VCIA Central Terminal", -2337.45f, -763.49f, 10.10f},
    {"CITY HALL", "Vice City Hall", -971.54f, -2165.63f, 3.70f},
    {"HOSPITAL", "Vice City Hospital", -1100.25f, 947.03f, 6.60f},
    {"STADIUM", "Aqua Stadium", 597.19f, -1856.59f, 2.30f},
    {"ZOO", "Wildland Zoo", 379.32f, 425.05f, 4.69f},
    {"CASINO", "Vice City Casino", -107.50f, 3136.70f, 3.00f},
    {"AUTO CUSTOMS", "Vice Auto Customs", -1621.20f, 412.14f, 3.50f},
    {"AMMU-NATION", "Phil's Ammu-Nation", -1789.61f, -2474.04f, 5.10f},
    {"MAVEN TOWER", "Maven Tower Rooftop", -512.53f, 530.43f, 175.74f},
    {"PRISON", "Leonida State Prison", -5211.97f, 1638.49f, 22.80f},
    {"DAM", "Leonida Hydroelectric Dam", -3404.81f, 5108.52f, 25.99f},
    {"MOUNT KALAGA", "Mount Kalaga Ranger Station", -4746.73f, 5979.14f, 229.56f},
    {"RACEWAY", "Port Gellhorn Int'l Raceway", -6786.20f, 2331.20f, 18.80f},
    {"JASON HOUSE", "Jason's House", -2351.63f, -5522.83f, 8.42f},
    {"ABISMO KEY", "Abismo Key State Park", -4804.91f, -7302.81f, 4.00f},
    {"SEAPLANE BASE", "J. F. Seaplane Base", -1514.50f, 4477.40f, 22.00f},
};

/* ---- the clock ---- */
static inline int tr_hour_step(int h, int d)
{
    if (h < 0 || h > 23)
        h = 0;
    return ((h + 24 + (d % 24)) % 24);
}

/* ---- the saved places (/data/viceFx/ps5-fg-tr-slots.txt): four lines "x y z heading", "-" = empty ---- */
#define TR_NSLOTS 4
#define TR_COORD_MAX 100000.0
struct tr_slot
{
    int used;
    float x, y, z, h;
};
static inline int tr_num_ok(double v)
{
    return v == v && v > -TR_COORD_MAX && v < TR_COORD_MAX; /* not NaN, not huge */
}
/* one decimal number ([spaces] [-|+] digits [. digits]); no libc strtod (the module's own, the same on the host).
 * 1 and *p past it, or 0 */
static inline int tr_parse_num(const char **p, double *v)
{
    const char *s = *p;
    while (*s == ' ' || *s == '\t')
        s++;
    int neg = 0;
    if (*s == '-' || *s == '+')
        neg = *s++ == '-';
    double x = 0.0, scale = 1.0;
    int digits = 0;
    for (; *s >= '0' && *s <= '9'; s++, digits++)
    {
        if (digits > 9)
            return 0;
        x = x * 10.0 + (double)(*s - '0');
    }
    if (*s == '.')
        for (s++; *s >= '0' && *s <= '9'; s++, digits++)
            if (scale > 1e-9)
                scale *= 0.1, x += (double)(*s - '0') * scale;
    if (!digits)
        return 0;
    *v = neg ? -x : x;
    *p = s;
    return 1;
}
/* one line (it may end in \r); 1 = a place, 0 = empty or not readable */
static inline int tr_slot_parse_line(const char *line, size_t n, struct tr_slot *s)
{
    char b[128];
    if (n >= sizeof(b))
        n = sizeof(b) - 1;
    memcpy(b, line, n);
    b[n] = 0;
    memset(s, 0, sizeof(*s));
    double v[4];
    const char *p = b;
    for (int k = 0; k < 4; k++)
    {
        if (!tr_parse_num(&p, &v[k]) || !tr_num_ok(v[k]))
            return 0;
        if (k < 3 && *p != ' ' && *p != '\t')
            return 0;
    }
    while (*p == ' ' || *p == '\t' || *p == '\r')
        p++;
    if (*p)
        return 0; /* more than four numbers, or something else after them */
    s->used = 1, s->x = (float)v[0], s->y = (float)v[1], s->z = (float)v[2], s->h = (float)v[3];
    return 1;
}
/* the file's text (NUL-terminated) -> the four slots; returns how many hold a place */
static inline int tr_slots_parse(const char *text, struct tr_slot slots[TR_NSLOTS])
{
    memset(slots, 0, TR_NSLOTS * sizeof(slots[0]));
    int k = 0, used = 0;
    if (text && (uint8_t)text[0] == 0xEF && (uint8_t)text[1] == 0xBB && (uint8_t)text[2] == 0xBF)
        text += 3; /* a UTF-8 mark from an editor */
    for (const char *l = text; l && *l && k < TR_NSLOTS;)
    {
        const char *e = strchr(l, '\n');
        const size_t n = e ? (size_t)(e - l) : strlen(l);
        used += tr_slot_parse_line(l, n, &slots[k]);
        k++;
        l = e ? e + 1 : NULL;
    }
    return used;
}
/* the four slots -> the file's text; its length, or -1 when cap is too small */
static inline int tr_slots_format(char *buf, size_t cap, const struct tr_slot slots[TR_NSLOTS])
{
    size_t n = 0;
    for (int k = 0; k < TR_NSLOTS; k++)
    {
        const struct tr_slot *s = &slots[k];
        const int w = s->used && tr_num_ok(s->x) && tr_num_ok(s->y) && tr_num_ok(s->z) && tr_num_ok(s->h)
                          ? snprintf(buf + n, cap - n, "%.2f %.2f %.2f %.4f\n", (double)s->x, (double)s->y, (double)s->z,
                                     (double)s->h)
                          : snprintf(buf + n, cap - n, "-\n");
        if (w < 0 || (size_t)w >= cap - n)
            return -1;
        n += (size_t)w;
    }
    return (int)n;
}
