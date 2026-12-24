/* Host test of the Trainer's pure parts (native/one/trainer_rows.h, THIET-KE-TRAINER.md MVP): the story guard's
 * decision, the weather table (each hash the joaat of the game's name), the hour step, the slots file's parse and
 * format, the weather pick's file, the two tick points' expected bytes and the jump written over them (17 and 14
 * bytes, the three writes in order), the id search, the module's address line, the natives table, who holds the
 * weather (our Weather's persist word or the game's), the rain words (the rain modifier's index and the amount
 * override: when a rain row may write them, the entry and amount each row uses, its fallback), and, with EBOOT=, the
 * instructions all that rests on.
 *   bash native/one/tests/run_trainer_test.sh */
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

#include "../trainer_rows.h"
#include "../trainer_holds.h"

static int g_fail = 0, g_checks = 0;
#define CHECK(c, ...)                                                                                                  \
    do {                                                                                                               \
        g_checks++;                                                                                                    \
        if (!(c)) {                                                                                                    \
            g_fail++;                                                                                                  \
            printf("FAIL (line %d): ", __LINE__);                                                                      \
            printf(__VA_ARGS__);                                                                                       \
            printf("\n");                                                                                              \
        }                                                                                                              \
    } while (0)

static void test_guard(void) {
    const uint32_t S = TR_MODE_STORY_ID, A = TR_MODE_STORY_ALT;
    CHECK(tr_mode_decide(1, S, S) == TR_MODE_STORY, "both Story000: story");
    CHECK(tr_mode_decide(1, A, A) == TR_MODE_STORY, "both the other story value: story");
    CHECK(tr_mode_decide(1, S, A) == TR_MODE_WAIT && tr_mode_decide(1, A, S) == TR_MODE_WAIT, "mixed: wait");
    CHECK(tr_mode_decide(1, 0, 0) == TR_MODE_WAIT, "zeros: wait");
    CHECK(tr_mode_decide(1, TR_MODE_DEFAULT, TR_MODE_DEFAULT) == TR_MODE_WAIT, "the default mode: wait");
    CHECK(tr_mode_decide(1, S, 0) == TR_MODE_WAIT && tr_mode_decide(1, 0, S) == TR_MODE_WAIT, "one word story: wait");
    CHECK(tr_mode_decide(1, 0x12345678u, 0x12345678u) == TR_MODE_WAIT, "unknown: wait");
    CHECK(tr_mode_decide(0, S, S) == TR_MODE_NOOBJ, "no object: no object, whatever the words");
    for (int i = 0; i < 5; i++) {
        const uint32_t o = TR_MODE_OTHERS[i];
        CHECK(tr_mode_decide(1, o, o) == TR_MODE_OTHER, "other mode %#x: off", o);
        CHECK(tr_mode_decide(1, S, o) == TR_MODE_OTHER && tr_mode_decide(1, o, S) == TR_MODE_OTHER,
              "other mode %#x in either word beats story", o);
        CHECK(o != S && o != A && o != TR_MODE_DEFAULT, "other mode %#x is not a story value", o);
    }
    CHECK(tr_joaat("Story000") == TR_MODE_STORY_ID, "Story000's joaat: %#x", tr_joaat("Story000"));
    CHECK(tr_joaat("DefaultGameMode") == TR_MODE_DEFAULT, "DefaultGameMode's joaat: %#x", tr_joaat("DefaultGameMode"));
}

static void test_weather(void) {
    static const char *const ROW[TR_NWEATHER] = {"SUNNY", "HIGH PRESSURE", "CLOUDS", "OVERCAST", "DARK OVERCAST",
                                                 "MISTY", "FOG",           "DRIZZLE", "RAIN",    "SHOWER",
                                                 "THUNDER", "THUNDERSTORM", "HURRICANE", "HAIL", "SANDSTORM"};
    static const uint32_t DESIGN[TR_NWEATHER] = {0x614A1F91u, 0xF5A87B65u, 0x30FDAF5Cu, 0xBB898D2Du, 0x19D4F1D9u,
                                                 0x5974E8E5u, 0xD61BDE01u, 0x995C7F44u, 0x54A69840u, 0xE72679D5u,
                                                 0xB677829Fu, 0x7C1C4A13u, 0x320D0951u, 0x75A9E268u, 0xB17F6111u};
    for (int i = 0; i < TR_NWEATHER; i++) {
        CHECK(!strcmp(TR_WEATHER_NAMES[i], ROW[i]), "weather %d is %s (the row's order)", i, ROW[i]);
        CHECK(TR_WEATHER_HASH[i] == DESIGN[i], "weather %s: %#x (design %#x)", ROW[i], TR_WEATHER_HASH[i], DESIGN[i]);
        CHECK(tr_joaat(TR_WEATHER_KEYS[i]) == TR_WEATHER_HASH[i], "weather %s: joaat(%s) = %#x", ROW[i],
              TR_WEATHER_KEYS[i], tr_joaat(TR_WEATHER_KEYS[i]));
        CHECK(strlen(TR_WEATHER_NAMES[i]) <= 14, "weather %s: a short pill", ROW[i]);
        for (int j = 0; j < i; j++)
            CHECK(TR_WEATHER_HASH[i] != TR_WEATHER_HASH[j], "weather %d and %d differ", i, j);
    }
    CHECK(tr_weather_parse("7\n") == 7 && tr_weather_parse(" 14") == 14 && tr_weather_parse("0") == 0,
          "the pick file: a number");
    CHECK(tr_weather_parse("15") == 0 && tr_weather_parse("-1") == 0 && tr_weather_parse("x") == 0 &&
              tr_weather_parse("") == 0 && tr_weather_parse(NULL) == 0 && tr_weather_parse("99999999999") == 0,
          "the pick file: anything else is SUNNY");
}

static void test_hour(void) {
    CHECK(tr_hour_step(14, 1) == 15 && tr_hour_step(23, 1) == 0 && tr_hour_step(0, -1) == 23, "hour +1 / -1 wraps");
    CHECK(tr_hour_step(14, 3) == 17 && tr_hour_step(1, -3) == 22 && tr_hour_step(5, 24) == 5 && tr_hour_step(5, -25) == 4,
          "hour steps of several");
    CHECK(tr_hour_step(-4, 1) == 1 && tr_hour_step(99, 0) == 0, "a word that is not an hour starts from 0");
}

static void test_slots(void) {
    struct tr_slot s[TR_NSLOTS], t[TR_NSLOTS];
    CHECK(tr_slots_parse("", s) == 0 && !s[0].used && !s[3].used, "empty file: four empty slots");
    CHECK(tr_slots_parse(NULL, s) == 0, "no file: four empty slots");
    CHECK(tr_slots_parse("-\n1.5 -2.25 30 1.5708\n-\n-4000 5000.5 12.75 -3.1\n", s) == 2, "two places");
    CHECK(!s[0].used && s[1].used && !s[2].used && s[3].used, "the right slots");
    CHECK(s[1].x == 1.5f && s[1].y == -2.25f && s[1].z == 30.f && s[1].h > 1.5707f && s[1].h < 1.5709f, "slot 2's numbers");
    CHECK(s[3].x == -4000.f && s[3].y == 5000.5f && s[3].z == 12.75f && s[3].h == -3.1f, "slot 4's numbers");
    char buf[512];
    const int n = tr_slots_format(buf, sizeof(buf), s);
    CHECK(n > 0 && !strcmp(buf, "-\n1.50 -2.25 30.00 1.5708\n-\n-4000.00 5000.50 12.75 -3.1000\n"), "format: \"%s\"", buf);
    CHECK(tr_slots_parse(buf, t) == 2 && t[1].used && t[3].used && t[3].y == 5000.5f && t[1].h == s[1].h,
          "format -> parse keeps the places");
    /* CRLF, a UTF-8 mark, fewer lines, junk */
    CHECK(tr_slots_parse("\xEF\xBB\xBF" "1 2 3 4\r\n-\r\n", s) == 1 && s[0].used && s[0].h == 4.f, "BOM + CRLF");
    CHECK(tr_slots_parse("1 2 3\n", s) == 0, "three numbers: empty");
    CHECK(tr_slots_parse("1 2 3 4 5\n", s) == 0, "five numbers: empty");
    CHECK(tr_slots_parse("1 2 3 x\n", s) == 0 && tr_slots_parse("a b c d\n", s) == 0, "not numbers: empty");
    CHECK(tr_slots_parse("1,2 3 4 5\n", s) == 0, "commas: empty");
    CHECK(tr_slots_parse("100000 2 3 4\n", s) == 0 && tr_slots_parse("1 2 -100000 4\n", s) == 0, "out of the map: empty");
    CHECK(tr_slots_parse("1 2 3 4\n5 6 7 8\n9 9 9 9\n1 1 1 1\n2 2 2 2\n", s) == 4, "a fifth line: ignored");
    CHECK(tr_slots_parse("  -7 .5 +3 0\n", s) == 1 && s[0].x == -7.f && s[0].y == 0.5f && s[0].z == 3.f, "signs, .5");
    struct tr_slot e[TR_NSLOTS];
    memset(e, 0, sizeof(e));
    CHECK(tr_slots_format(buf, sizeof(buf), e) == 8 && !strcmp(buf, "-\n-\n-\n-\n"), "four empty slots: four dashes");
    CHECK(tr_slots_format(buf, 10, s) == -1, "too small a buffer: -1");
    e[2].used = 1, e[2].x = 0.f / 0.f;
    CHECK(tr_slots_format(buf, sizeof(buf), e) > 0 && !strcmp(buf, "-\n-\n-\n-\n"), "a NaN place is written empty");
}

static void test_detour(void) {
    static const uint8_t SC[17] = {0x55, 0x48, 0x89, 0xE5, 0x41, 0x57, 0x41, 0x56, 0x41,
                                   0x55, 0x41, 0x54, 0x53, 0x48, 0x83, 0xEC, 0x18};
    static const uint8_t GGT[14] = {0x83, 0x7F, 0x10, 0x00, 0x78, 0x0F, 0x48, 0x63, 0x05, 0x73, 0x50, 0xBD, 0x07, 0x48};
    CHECK(TR_SC_LEN == 17 && !memcmp(TR_SC_BYTES, SC, 17), "script_call's 17 bytes (M2)");
    CHECK(TR_GGT_LEN == 14 && !memcmp(TR_GGT_BYTES, GGT, 14), "GET_GAME_TIMER's 14 bytes (M2)");
    CHECK(TR_VA_SCRIPT_CALL == 0x124F2D0u && TR_VA_GGT == 0x6BC4590u, "the tick points' VAs");
    const uint64_t target = 0x0000000812345670ull;
    uint8_t p[32];
    for (int k = 0; k < 2; k++) {
        const size_t len = k ? TR_GGT_LEN : TR_SC_LEN;
        const uint8_t *orig = k ? GGT : SC;
        memset(p, 0xCC, sizeof(p));
        CHECK(tr_detour_bytes(p, len, target) == 0, "%zu: built", len);
        CHECK(p[0] == 0x49 && p[1] == 0xBB, "%zu: movabs r11", len);
        uint64_t imm;
        memcpy(&imm, p + 2, 8);
        CHECK(imm == target, "%zu: the target in the movabs", len);
        CHECK(p[10] == 0x41 && p[11] == 0xFF && p[12] == 0xE3, "%zu: jmp r11", len);
        int nops = 1;
        for (size_t i = TR_JMP_LEN; i < len; i++)
            nops &= p[i] == 0x90;
        CHECK(nops && p[len] == 0xCC, "%zu: nops to the end, nothing past it", len);
        /* the three writes applied in order to a copy of the original */
        struct tr_wstep st[3];
        CHECK(tr_detour_steps(orig, p, len, st) == 0, "%zu: steps", len);
        uint8_t mem[32];
        memcpy(mem, orig, len);
        memcpy(mem + st[0].off, st[0].b, st[0].len);
        CHECK(st[0].off == 0 && st[0].len == 8 && mem[0] == 0xEB && mem[1] == 0xFE && !memcmp(mem + 2, orig + 2, 6),
              "%zu: step 1 = EB FE, the next 6 unchanged", len);
        memcpy(mem + st[1].off, st[1].b, st[1].len);
        CHECK(st[1].off == 2 && st[1].len == len - 2 && mem[0] == 0xEB && mem[1] == 0xFE && !memcmp(mem + 2, p + 2, len - 2),
              "%zu: step 2 = bytes 2.. while +0 still spins", len);
        memcpy(mem + st[2].off, st[2].b, st[2].len);
        CHECK(st[2].off == 0 && st[2].len == 8 && !memcmp(mem, p, len), "%zu: step 3 = the jump, whole", len);
        CHECK(st[0].len <= 64 && st[1].len <= 64 && st[2].len <= 64, "%zu: each write within wr()'s 64 bytes", len);
    }
    CHECK(tr_detour_bytes(p, 12, target) == -1 && tr_detour_bytes(p, 33, target) == -1, "lengths outside 13..32 refused");
    struct tr_wstep st[3];
    CHECK(tr_detour_steps(SC, p, 7, st) == -1, "steps need 8 bytes at least");
    CHECK(TR_THUNK_HEAD == 0x08EC8348u, "the thunk starts with sub rsp, 8 (48 83 EC 08)");
}

static void test_ids(void) {
    uint8_t w[TR_ID_WINDOW];
    memset(w, 0x90, sizeof(w));
    int at = 7;
    const uint64_t id = TR_NATIVES[TR_N_START_PLAYER_TELEPORT].id;
    CHECK(tr_find_id(w, sizeof(w), id, &at) == 0 && at == -1, "not there");
    memcpy(w + 0x4AC, &id, 8);
    CHECK(tr_find_id(w, sizeof(w), id, &at) == 1 && at == 0x4AC, "START_PLAYER_TELEPORT's id at +0x4ac: in the window");
    CHECK(tr_find_id(w, 0x400, id, &at) == 0, "... and not in M3's 0x400 (why the window is 0x800)");
    memcpy(w + 0x10, &id, 8);
    CHECK(tr_find_id(w, sizeof(w), id, &at) == 2 && at == 0x10, "twice: counted, the first offset");
    memcpy(w + sizeof(w) - 8, &id, 8);
    CHECK(tr_find_id(w, sizeof(w), id, &at) == 3, "at the window's very end");
    /* the table (N, THIET-KE-TRAINER2.md 2.2 and 5): ids and VAs unique, in the text, the id in the window, the cells
     * within the arrays the callers pass (round 1's: 12 cells; round 2's: the 8 of struct tr_call), fewer than 64 */
    CHECK(TR_N_COUNT == 62, "62 natives (14 of M3, 37 of round 2, 3 of T10's Super jump, 1 of T12's Weapon set, 1 of "
                            "T9b's ground step, 6 of the gap list's T14..T18): %d",
          (int)TR_N_COUNT);
    CHECK(TR_N_COUNT < 64 && sizeof(TR_NATIVES) / sizeof(TR_NATIVES[0]) == TR_N_COUNT, "the table fills the enum, < 64");
    for (int i = 0; i < TR_N_COUNT; i++) {
        const struct tr_native *n = &TR_NATIVES[i];
        CHECK(n->name && n->id, "native %d: a name and an id", i);
        CHECK(n->id_off + 8u <= TR_ID_WINDOW, "%s: its id within the window", n->name);
        CHECK(n->argc >= 0 && n->argc <= (i < TR_N_SET_ENTITY_INVINCIBLE ? 10 : 8) && n->retc >= 0 && n->retc <= 2,
              "%s: cells within the module's arrays", n->name);
        CHECK(n->va >= 0x1000u && n->va < 0x8f6a000u, "%s: in the game's text", n->name);
        for (int j = 0; j < i; j++)
            CHECK(n->id != TR_NATIVES[j].id && n->va != TR_NATIVES[j].va, "%s and %s differ", n->name, TR_NATIVES[j].name);
    }
    CHECK(TR_NATIVES[TR_N_SET_CLOCK_TIME].argc == 4 && TR_NATIVES[TR_N_SET_WEATHER_TYPE].argc == 7 &&
              TR_NATIVES[TR_N_START_PLAYER_TELEPORT].argc == 10 && TR_NATIVES[TR_N_SET_ENTITY_COORDS].argc == 9 &&
              TR_NATIVES[TR_N_GET_ENTITY_COORDS].argc == 3 && TR_NATIVES[TR_N_PLAYER_PED_ID].retc == 2,
          "the argument forms of M3");
    /* round 2's rows of the design's table 2.1, typed again here: name, id, va, id_off, argc, retc */
    static const struct tr_native DESIGN[] = {
        {"SET_ENTITY_INVINCIBLE", 0x3BD903475A3C78C9ull, 0x6B63A70u, 0x121u, 3, 0},
        {"GET_ENTITY_HEALTH", 0x158C3F087DC97878ull, 0x6B5D3F0u, 0x48u, 2, 1},
        {"SET_ENTITY_HEALTH", 0x742054EA53D89812ull, 0x6B5E690u, 0x387u, 7, 0},
        {"GET_ENTITY_MAX_HEALTH", 0x92E8F3C3EA28A89Full, 0x6B62670u, 0xCDu, 3, 1},
        {"DOES_ENTITY_EXIST", 0xD1F0E9882BD42914ull, 0x6B5D230u, 0x93u, 2, 1},
        {"CLEAR_PLAYER_WANTED_LEVEL", 0x6D738559B1B46693ull, 0x6BBAD60u, 0x18Bu, 2, 0},
        {"SET_MAX_WANTED_LEVEL", 0x11DC91E6D75B42D3ull, 0x6BBBEA0u, 0x45u, 1, 0},
        {"GET_MAX_WANTED_LEVEL", 0x1D4867B52FB3052Eull, 0x6BBBB20u, 0x3Eu, 0, 1},
        {"GET_PLAYER_WANTED_LEVEL", 0xF6740262543ACD06ull, 0x6BB9B40u, 0x102u, 2, 1},
        {"VI_RAISE_PLAYER_WANTED_LEVEL", 0x88C97E5E37D82C5Full, 0x6BB9F60u, 0xAEu, 3, 0},
        {"_RESTORE_PED_STAMINA", 0x76405DE098A97F2Full, 0x6C41890u, 0xD7u, 3, 0},
        {"_GET_PED_MAX_STAMINA", 0x49EC11AA34BD501Dull, 0x6C3DD00u, 0x15Bu, 2, 1},
        {"SET_PED_MOVE_RATE_OVERRIDE", 0x5AF5C62EF7A407F0ull, 0x6C60EF0u, 0xF8u, 3, 0},
        {"SET_ENTITY_VISIBLE", 0x37B27ED0E86B4B03ull, 0x6B60110u, 0x140u, 3, 0},
        {"SET_PED_INFINITE_AMMO_CLIP", 0x494358BE0455E1F9ull, 0x6D83800u, 0x141u, 3, 0},
        {"SET_PED_AMMO_BY_TYPE", 0xEE189281A02E1E0Full, 0x6D7A720u, 0x1F5u, 5, 0},
        {"IS_PED_IN_ANY_VEHICLE", 0xE2DA35F466854298ull, 0x6AECEA0u, 0xF2u, 5, 1},
        {"GET_VEHICLE_PED_IS_USING", 0xE5D157829F6B52FEull, 0x6AEEB50u, 0x162u, 3, 2},
        {"SET_VEHICLE_FIXED", 0x562E51A9867EED7Dull, 0x6D95430u, 0x8Du, 2, 0},
        {"SET_VEHICLE_ENGINE_HEALTH", 0x74B9AB107423A466ull, 0x6DA6780u, 0x8Du, 3, 0},
        {"SET_VEHICLE_BODY_HEALTH", 0x0D73985FAA33551Bull, 0x6DA1450u, 0x8Du, 3, 0},
        {"SET_VEHICLE_PETROL_TANK_HEALTH", 0x1C4136B3954D6E71ull, 0x6DB2700u, 0x8Du, 3, 0},
        {"SET_VEHICLE_STRONG", 0x36077FC254CEAAEAull, 0x6D96F10u, 0xA4u, 3, 0},
        {"SET_VEHICLE_TYRES_CAN_BURST", 0xCAEF901A142F5B16ull, 0x6DAA5B0u, 0xC4u, 3, 0},
        {"SET_VEHICLE_CAN_BE_VISIBLY_DAMAGED", 0x17EEABE3B407ECE5ull, 0x6DBA9A0u, 0xA7u, 3, 0},
        {"SET_VEHICLE_ON_GROUND_PROPERLY", 0xFE1F80AD8D9CCCDAull, 0x6DB2690u, 0x60u, 5, 1},
        {"SET_TIME_SCALE", 0xAF7AB7A9697D509Full, 0x6BC4840u, 0xC5u, 1, 0},
        {"SET_VEHICLE_DENSITY_MULTIPLIER_THIS_FRAME", 0x03D84ECC9F9C8B14ull, 0x6DC3B10u, 0xAAu, 1, 0},
        {"SET_RANDOM_VEHICLE_DENSITY_MULTIPLIER_THIS_FRAME", 0x6F1E15F3E06E2BBBull, 0x6DC7F40u, 0x73u, 1, 0},
        {"SET_PARKED_VEHICLE_DENSITY_MULTIPLIER_THIS_FRAME", 0xC729E2B501205689ull, 0x6DC7EC0u, 0x73u, 1, 0},
        {"SET_PED_DENSITY_MULTIPLIER_THIS_FRAME", 0x20E10293D13ADD21ull, 0x6C65DA0u, 0x3Fu, 1, 0},
        {"SET_SCENARIO_PED_DENSITY_MULTIPLIER_THIS_FRAME", 0x5E3FC76785AA9EBCull, 0x6C6ABE0u, 0x47u, 1, 0},
        {"_SET_AMBIENT_PED_DENSITY_MULTIPLIER_THIS_FRAME", 0x1DF591DA54F2AAC0ull, 0x6C6A230u, 0x47u, 1, 0},
        {"IS_MODEL_A_VEHICLE", 0xD21824F5CAB09D98ull, 0x6CD29B0u, 0x14Cu, 1, 1},
        {"REQUEST_MODEL", 0x9DB903CF05D701C5ull, 0x6CD1E10u, 0x3Du, 2, 0},
        {"HAS_MODEL_LOADED", 0x622A2E49ED7C4747ull, 0x6CD0CD0u, 0x45u, 1, 1},
        {"SET_MODEL_AS_NO_LONGER_NEEDED", 0xD742B065B5269106ull, 0x6CD6590u, 0x3Bu, 1, 0},
        /* T10 (THIET-KE-TRAINER2.md 2.8): 51..53 */
        {"IS_PED_JUMPING", 0xFF5F4068312543A6ull, 0x6C373F0u, 0xC8u, 2, 1},
        {"SET_ENTITY_VELOCITY", 0x91692E90E3664484ull, 0x6B61490u, 0xD8u, 4, 0},
        {"GET_ENTITY_SPEED_VECTOR", 0x95BE623A0D24F67Eull, 0x6B64340u, 0xC8u, 3, 2},
        /* T12: 54 */
        {"_GIVE_WEAPON_COLLECTION_TO_PED", 0x338DA2FB7665FB50ull, 0x6D7A0B0u, 0x186u, 4, 0},
        /* T9b: 55 (measured 2026-12-14: the handler's id-writing branch at +0x218, movabs rcx at +0x21c) */
        {"GET_CLOSEST_VEHICLE", 0xC9BAE7E4AD0BA2FCull, 0x6D97290u, 0x21Eu, 5, 2},
        /* the gap list (TRAINER-GAP.md), T14..T18: 56..61 (measured 2026-12-14 with ps5_natives.py: the id's movabs
         * in each handler) */
        {"SET_PED_CAN_RAGDOLL", 0xA95AB1D54ED7C88Full, 0x6C3ED40u, 0x122u, 3, 0},
        {"SET_POLICE_IGNORE_PLAYER", 0x3CDC5451252F7504ull, 0x6BBA9D0u, 0x151u, 3, 0},
        {"SET_EVERYONE_IGNORE_PLAYER", 0x76DA47ADCB9CF589ull, 0x6BBBD40u, 0x149u, 3, 0},
        {"MODIFY_VEHICLE_TOP_SPEED", 0x8B353295CA526C73ull, 0x6DA3360u, 0xE4u, 3, 0},
        {"SET_PED_CAN_BE_KNOCKED_OFF_VEHICLE", 0xE4B883B7859ACA96ull, 0x6AF5060u, 0x199u, 3, 0},
        {"SET_VEHICLE_DIRT_LEVEL", 0x116EA2F58A73CB9Full, 0x6D9E2B0u, 0xDAu, 3, 0},
    };
    const int nd = (int)(sizeof(DESIGN) / sizeof(DESIGN[0]));
    CHECK(TR_N_SET_ENTITY_INVINCIBLE == 14 && TR_N_SET_MODEL_AS_NO_LONGER_NEEDED == 50 && TR_N_IS_PED_JUMPING == 51 &&
              TR_N_GET_ENTITY_SPEED_VECTOR == 53 && TR_N_GIVE_WEAPON_COLLECTION == 54 &&
              TR_N_GET_CLOSEST_VEHICLE == 55 && TR_N_SET_PED_CAN_RAGDOLL == 56 && TR_N_SET_VEHICLE_DIRT_LEVEL == 61 &&
              nd == 48,
          "round 2's entries are 14..61 (the design's numbers, T9b's, then the gap list's)");
    for (int i = 0; i < nd && 14 + i < TR_N_COUNT; i++) {
        const struct tr_native *n = &TR_NATIVES[14 + i], *d = &DESIGN[i];
        CHECK(!strcmp(n->name, d->name) && n->id == d->id && n->va == d->va && n->id_off == d->id_off &&
                  n->argc == d->argc && n->retc == d->retc,
              "native %d is the design's %s", 14 + i, d->name);
    }
    CHECK(TR_ALL_BOUND == (1ull << TR_N_COUNT) - 1ull && TR_BIT(50) == 0x0004000000000000ull &&
              (TR_NEED_WAYPOINT & TR_NEED_POS) == TR_NEED_POS && (TR_NEED_TP & TR_NEED_GATE) == TR_NEED_GATE,
          "the need masks");
    /* every need mask names only natives of the table, and has the tick's gate */
    const uint64_t NEEDS[] = {TR_NEED_GATE,    TR_NEED_HOUR,   TR_NEED_WEATHER, TR_NEED_CLEAR,   TR_NEED_POS,
                              TR_NEED_TP,      TR_NEED_TP_DIRECT, TR_NEED_WAYPOINT, TR_NEED_GOD, TR_NEED_NOWANTED,
                              TR_NEED_WANTED,  TR_NEED_HEAL,   TR_NEED_STAMINA, TR_NEED_RUN,     TR_NEED_INVIS,
                              TR_NEED_AMMO,    TR_NEED_REFILL, TR_NEED_VEH,     TR_NEED_REPAIR,  TR_NEED_VEHGOD,
                              TR_NEED_FLIP,    TR_NEED_SLOWMO, TR_NEED_TRAFFIC, TR_NEED_PEDS,    TR_NEED_JUMP,
                              TR_NEED_SPAWN,   TR_NEED_WSET,   TR_NEED_SPAWN_GROUND, TR_NEED_SPAWN_BRING,
                              TR_NEED_NORAGDOLL, TR_NEED_IGNORED, TR_NEED_SEATBELT, TR_NEED_TOPSPEED, TR_NEED_WASH};
    for (size_t k = 0; k < sizeof(NEEDS) / sizeof(NEEDS[0]); k++)
        CHECK((NEEDS[k] & ~TR_ALL_BOUND) == 0 && (NEEDS[k] & TR_NEED_GATE) == TR_NEED_GATE,
              "need mask %zu: only the table's natives, with the gate", k);
    /* the design's "Needs" column (2.3) */
    CHECK(TR_NEED_GOD == (TR_NEED_GATE | TR_BIT(14) | TR_BIT(18)) &&
              TR_NEED_NOWANTED == (TR_NEED_GATE | TR_BIT(19) | TR_BIT(20) | TR_BIT(21) | TR_BIT(22) | TR_BIT(23)) &&
              TR_NEED_WANTED == (TR_NEED_GATE | TR_BIT(19) | TR_BIT(22) | TR_BIT(23)) &&
              TR_NEED_HEAL == (TR_NEED_GATE | TR_BIT(15) | TR_BIT(16) | TR_BIT(17)) &&
              TR_NEED_STAMINA == (TR_NEED_GATE | TR_BIT(24) | TR_BIT(25)) && TR_NEED_RUN == (TR_NEED_GATE | TR_BIT(26)) &&
              TR_NEED_INVIS == (TR_NEED_GATE | TR_BIT(27) | TR_BIT(18)) &&
              TR_NEED_AMMO == (TR_NEED_GATE | TR_BIT(28) | TR_BIT(18)) && TR_NEED_REFILL == (TR_NEED_GATE | TR_BIT(29)) &&
              TR_NEED_REPAIR == (TR_NEED_GATE | TR_BIT(30) | TR_BIT(31) | TR_BIT(32) | TR_BIT(33) | TR_BIT(34) | TR_BIT(35)) &&
              TR_NEED_VEHGOD == (TR_NEED_GATE | TR_BIT(14) | TR_BIT(18) | TR_BIT(30) | TR_BIT(31) | TR_BIT(36) |
                                 TR_BIT(37) | TR_BIT(38)) &&
              TR_NEED_FLIP == (TR_NEED_GATE | TR_BIT(30) | TR_BIT(31) | TR_BIT(39)) &&
              TR_NEED_SLOWMO == (TR_NEED_GATE | TR_BIT(40)) &&
              TR_NEED_TRAFFIC == (TR_NEED_GATE | TR_BIT(41) | TR_BIT(42) | TR_BIT(43)) &&
              TR_NEED_PEDS == (TR_NEED_GATE | TR_BIT(44) | TR_BIT(45) | TR_BIT(46)) &&
              TR_NEED_JUMP == (TR_NEED_GATE | TR_BIT(30) | TR_BIT(31) | TR_BIT(51) | TR_BIT(52) | TR_BIT(53)) &&
              TR_NEED_SPAWN == (TR_NEED_GATE | TR_BIT(30) | TR_BIT(31) | TR_BIT(47) | TR_BIT(48) | TR_BIT(49) | TR_BIT(50)) &&
              TR_NEED_WSET == (TR_NEED_GATE | TR_BIT(54)),
          "the need masks are the design's (Super jump: 51..53 and the vehicle read, 2.8 is on foot only)");
    CHECK((TR_NEED_SPAWN_GROUND & TR_BIT(TR_N_SET_ENTITY_VELOCITY)) && (TR_NEED_SPAWN_BRING & TR_NEED_SPAWN_GROUND) ==
              TR_NEED_SPAWN_GROUND && (TR_NEED_SPAWN_BRING & TR_NEED_POS) == TR_NEED_POS &&
              (TR_NEED_SPAWN_BRING & TR_BIT(TR_N_SET_ENTITY_COORDS)),
          "T9c: the ground mask holds the push, the bring mask the position read and SET_ENTITY_COORDS");
    /* the gap list's masks: the ped holds with DOES_ENTITY_EXIST (the old ped), the vehicle ones with the vehicle read */
    CHECK(TR_NEED_NORAGDOLL == (TR_NEED_GATE | TR_BIT(56) | TR_BIT(18)) &&
              TR_NEED_IGNORED == (TR_NEED_GATE | TR_BIT(57) | TR_BIT(58) | TR_BIT(18)) &&
              TR_NEED_SEATBELT == (TR_NEED_GATE | TR_BIT(60) | TR_BIT(18)) &&
              TR_NEED_TOPSPEED == (TR_NEED_GATE | TR_BIT(30) | TR_BIT(31) | TR_BIT(59) | TR_BIT(18)) &&
              TR_NEED_WASH == (TR_NEED_GATE | TR_BIT(30) | TR_BIT(31) | TR_BIT(61)),
          "the gap list's need masks (T14..T18)");
}

static void test_handshake(void) {
    char s[160];
    uint64_t a = 0, b = 0, c = 0;
    CHECK(tr_thunk_format(s, sizeof(s), 0x812345678ull, 0x8123456a8ull, 0x812400040ull) > 0, "format");
    CHECK(tr_thunk_parse(s, &a, &b, &c) && a == 0x812345678ull && b == 0x8123456a8ull && c == 0x812400040ull,
          "parse(format) = the three: %s", s);
    CHECK(!tr_thunk_parse("thunk=0x8 ggt=0x812345678 shared=0x812345678", &a, &b, &c), "a low address: refused");
    CHECK(!tr_thunk_parse("thunk=0x812345678 shared=0x812345678", &a, &b, &c), "one missing: refused");
    CHECK(!tr_thunk_parse("thunk=812345678 ggt=0x812345678 shared=0x812345678", &a, &b, &c), "no 0x: refused");
    CHECK(!tr_thunk_parse("thunk=0x11112222333344445 ggt=0x1 shared=0x1", &a, &b, &c), "17 digits: refused");
    CHECK(!tr_thunk_parse(NULL, &a, &b, &c) && !tr_thunk_parse("", &a, &b, &c), "nothing: refused");
    /* round 2: pinned, the payload and the module are built apart */
    CHECK(offsetof(struct tr_shared, bound) == 8 && offsetof(struct tr_shared, seen) == 16 &&
              offsetof(struct tr_shared, anchor) == 24 && offsetof(struct tr_shared, fail) == 28 &&
              offsetof(struct tr_shared, season_ok) == 32 && offsetof(struct tr_shared, spawn_ok) == 36 &&
              offsetof(struct tr_shared, quiet) == 40 && offsetof(struct tr_shared, quiet_why) == 44 &&
              sizeof(struct tr_shared) == 48 && sizeof(((struct tr_shared *)0)->bound) == 8,
          "the shared words' places");
    CHECK(TR_THUNK_MAGIC != TR_GGT_MAGIC && TR_THUNK_MAGIC != TR_SHARED_MAGIC, "three different marks");
    CHECK(TR_SHARED_MAGIC == 0x3352485354525452ull && TR_SHARED_MAGIC != 0x3252485354525452ull &&
              TR_SHARED_MAGIC != 0x3152485354525452ull,
          "the F8.5 mark (RTRTSHR3), not round 1's or 2's: an old payload refuses the new module");
    /* F8.5: the jump goes in only once the launch has settled */
    CHECK(tr_quiet_decide(19999, 60000, 0, 0) == TR_Q_STARTING, "Q: up < 20 s waits, whatever else");
    CHECK(tr_quiet_decide(20000, 60000, 1, 0) == TR_Q_RESET, "Q: the game's reset open waits");
    CHECK(tr_quiet_decide(20000, 60000, 0, 1) == TR_Q_LSFG, "Q: an LSFG build to come waits");
    CHECK(tr_quiet_decide(60000, 9999, 0, 0) == TR_Q_BUILD, "Q: a build less than 10 s ago waits");
    CHECK(tr_quiet_decide(20000, 10000, 0, 0) == TR_Q_SETTLED, "Q: 20 s up, 10 s quiet, nothing open: settled");
    CHECK(tr_quiet_decide(20000, 10000, 1, 1) == TR_Q_RESET, "Q: the reset is named before LSFG");
    for (int q = 0; q < TR_Q_COUNT; q++)
        CHECK(TR_Q_NAMES[q] && TR_Q_NAMES[q][0], "Q: every reason has its words (%d)", q);
    CHECK(TR_FAIL_BUSY == TR_FAIL_ELSEWHERE + 1, "Q: TR_FAIL_BUSY appended, the older codes keep their numbers");
}

/* V6 (ViceTuner port): the Season row's table, the three guard words, the cycle walk, the pick file */
static void test_season(void) {
    CHECK(TR_NSEASON == 5 && !strcmp(TR_SEASON_NAMES[0], "GAME") && TR_SEASON_SET[0] == 0 && TR_SEASON_CYC[0] == 0,
          "GAME: no call");
    static const uint32_t SET[4] = {0x3eac282au, 0x6a4fdbc9u, 0x91f6d955u, 0x6c51f409u};
    static const uint32_t CYC[4] = {0xd74c17e3u, 0x6f9d6d8au, 0xe402eeeau, 0xb0f34e0cu};
    static const char *const N[4] = {"FOG", "RAIN", "SUNNY", "STORM"};
    for (int i = 0; i < 4; i++)
        CHECK(TR_SEASON_SET[i + 1] == SET[i] && TR_SEASON_CYC[i + 1] == CYC[i] && !strcmp(TR_SEASON_NAMES[i + 1], N[i]),
              "season %s: ViceTuner's pair", N[i]);
    CHECK(tr_season_free(0, -1, -1), "no override, no forced weather, no script: the call is made");
    CHECK(!tr_season_free(1, -1, -1), "the override byte: no call");
    CHECK(!tr_season_free(0, 3, -1) && !tr_season_free(0, 0, -1), "a forced weather: no call");
    CHECK(!tr_season_free(0, -1, 0) && !tr_season_free(0, -1, 7), "a script's weather: no call");
    CHECK(tr_cycle_elem0(0x1000, 2, 3) == 0x1000 + 48 && tr_cycle_elem0(0x1000, 3, 3) == 0 && tr_cycle_elem0(0, 0, 3) == 0,
          "the first level: 24-byte entries, the index below the count");
    CHECK(tr_cycle_at(0x2000, 1, 2) == 0x2000 + 40 && tr_cycle_at(0x2000, 2, 2) == 0 && tr_cycle_at(0, 0, 1) == 0,
          "the second level: 40-byte entries");
    CHECK(tr_season_parse("2\n") == 2 && tr_season_parse("4") == 4 && tr_season_parse("5") == 0 &&
              tr_season_parse("x") == 0 && tr_season_parse(NULL) == 0 && tr_season_parse(" 1") == 1,
          "the pick file");
    CHECK(TR_SEASON_TRIES == 3 && TR_SEASON_GAP_NS == 15000000000ull, "ViceTuner's retry rule: 3 tries, 15 s apart");
    CHECK(sizeof(TR_SEASON_SET_BYTES) == 27 && sizeof(TR_LOCK_BYTES) == 16 && sizeof(TR_UNLOCK_BYTES) == 16,
          "the bytes the payload checks");
}

/* who holds the weather (tr2run4..6): our own Weather's persist word is ours to let go; anything else is the game's */
static void test_wx_hold(void) {
    CHECK(tr_wx_hold(0, -1, -1, -1) == TR_HOLD_NONE && tr_wx_hold(0, -1, -1, 12) == TR_HOLD_NONE,
          "no persist type, no override, no forced type: the season's cycle runs");
    CHECK(tr_wx_hold(0, -1, 12, 12) == TR_HOLD_OURS, "the persist word is the type our Weather left: ours");
    CHECK(tr_wx_hold(0, -1, 0, 0) == TR_HOLD_OURS, "type 0 (the first type) is a type too");
    CHECK(tr_wx_hold(0, -1, 12, -1) == TR_HOLD_GAME && tr_wx_hold(0, -1, 12, 7) == TR_HOLD_GAME,
          "a persist type we did not leave there: the game's");
    CHECK(tr_wx_hold(1, -1, 12, 12) == TR_HOLD_GAME && tr_wx_hold(0, 3, 12, 12) == TR_HOLD_GAME &&
              tr_wx_hold(1, -1, -1, -1) == TR_HOLD_GAME && tr_wx_hold(0, 0, -1, -1) == TR_HOLD_GAME,
          "the override byte or a forced type (other natives only): the game's, even over ours");
    for (int ovr = 0; ovr < 2; ovr++)
        for (int force = -1; force < 2; force++)
            for (int script = -1; script < 2; script++)
                CHECK((tr_wx_hold((uint8_t)ovr, force, script, -1) == TR_HOLD_NONE) ==
                          !!tr_season_free((uint8_t)ovr, force, script),
                      "without a type of ours, NONE is exactly ViceTuner's free (%d %d %d)", ovr, force, script);
    CHECK(TR_VA_WX_SCRIPT == 0xD796D4Cu && TR_VA_WX_RAIN == 0xD796D84u && TR_VA_WX_PREV + 4 == TR_VA_WX_NEXT &&
              TR_VA_WX_NEXT + 4 == TR_VA_WX_INTERP && TR_WX_TYPE_STRIDE == 0x38u && TR_WX_TYPE_VALS == 0x28u &&
              TR_WX_VAL_RAIN == 0x18u,
          "the weather words");
    for (int k = 0; k < 4; k++) {
        const struct tr_wx_site *w = &TR_WX_SITES[k];
        int32_t d;
        memcpy(&d, &w->bytes[2], 4);
        CHECK(w->len >= 6 && w->len <= 7 && w->va + w->len + (uint32_t)d == TR_VA_WX_SCRIPT,
              "site %#x: its rip-relative target is the persist word", w->va);
    }
    int32_t call;
    memcpy(&call, &TR_WX_RELEASE_CALL_BYTES[1], 4);
    CHECK(TR_VA_WX_RELEASE_CALL + 5u + (uint32_t)call == 0x53BB0F0u && TR_WX_RELEASE_CALL_BYTES[5] == 0x84 &&
              TR_WX_RELEASE_CALL_BYTES[7] == 0x0F && TR_WX_RELEASE_CALL_BYTES[8] == 0x84,
          "the release calls the forecast search, then je past the release");
}

/* where SET_WEATHER_TYPE lands (tr4run1): the game's {from, to} pairs, and when the row leaves them out */
static void test_wx_remap(void) {
    /* the console's three: RAIN -> am_rain, THUNDERSTORM -> am_thunder_storm, HURRICANE -> am_hurricane */
    static const uint32_t P[8] = {0x54A69840u, 0x2F55E2BEu, 0x7C1C4A13u, 0xFA4D667Fu,
                                  0x320D0951u, 0x03653F47u, 0x2F55E2BEu, 0x12345678u};
    CHECK(tr_wx_remap(0x54A69840u, P, 3) == 0x2F55E2BEu && tr_wx_remap(0x7C1C4A13u, P, 3) == 0xFA4D667Fu &&
              tr_wx_remap(0x320D0951u, P, 3) == 0x03653F47u,
          "the pairs send RAIN, THUNDERSTORM, HURRICANE to their am_ types");
    CHECK(tr_wx_remap(0x614A1F91u, P, 3) == 0x614A1F91u && tr_wx_remap(0x54A69840u, P, 0) == 0x54A69840u &&
              tr_wx_remap(0x54A69840u, NULL, 3) == 0x54A69840u,
          "a hash with no pair, no pairs, no table: unchanged");
    CHECK(tr_wx_remap(0x54A69840u, P, 4) == 0x12345678u, "every pair in order, no stop at the first (0x6bc5349)");
    CHECK(tr_wx_remap(0x2F55E2BEu, P, 4) == 0x12345678u, "a pair later in the table still applies");
    CHECK(tr_wx_direct(8, 0.60f, 36, 0.00f) && tr_wx_direct(10, 1.00f, 43, 0.00f) && tr_wx_direct(7, 0.40f, 20, 0.f),
          "RAIN, THUNDERSTORM, DRIZZLE: their own entries carry rain, the am_ ones do not: left out");
    CHECK(!tr_wx_direct(11, 0.80f, 45, 0.80f), "HURRICANE: as much rain where the game sends it (it rained): kept");
    CHECK(!tr_wx_direct(1, 0.f, 30, 0.f) && !tr_wx_direct(9, 0.f, 43, 0.f), "dry rows: where the game sends them");
    CHECK(!tr_wx_direct(8, 0.60f, 8, 0.60f) && !tr_wx_direct(-1, 0.f, 36, 0.f), "the same entry, or no own entry: kept");
    CHECK(tr_wx_direct(8, 0.60f, -1, -1.f), "the pairs send it nowhere the table has: its own entry");
    CHECK(!tr_wx_direct(8, 0.20f, 36, 0.50f), "the game's is wetter: kept");
    CHECK(TR_VA_WX_REMAP_N == 0xD796A54u && TR_VA_WX_REMAP == 0xD796A58u && TR_WX_REMAP_MAX >= 64u, "the pairs' words");
    static const uint32_t TGT[3] = {TR_VA_WX_LOCK, TR_VA_WX_REMAP_N, TR_VA_WX_REMAP};
    for (int k = 0; k < 3; k++) {
        const struct tr_wx_site *w = &TR_WX_REMAP_SITES[k];
        int32_t d;
        memcpy(&d, &w->bytes[w->len - 4], 4);
        CHECK(w->va + w->len + (uint32_t)d == TGT[k], "remap site %#x: its rip-relative target %#x", w->va, TGT[k]);
    }
    CHECK(TR_WX_REMAP_SITES[0].va < TR_WX_REMAP_SITES[1].va && TR_WX_REMAP_SITES[1].va < TR_WX_REMAP_SITES[2].va,
          "the lock before the pairs");
    int32_t lc;
    memcpy(&lc, &TR_WX_LOCK_CALL_BYTES[1], 4);
    CHECK(TR_WX_LOCK_CALL_BYTES[0] == 0xE8 && 0x6BC52FFu + 5u + (uint32_t)lc == TR_VA_LOCK_FN,
          "the native's lock call is the lock the tick takes");
}
/* the rain (trainer_rows.h "the rain"): the modifier list, when the words may be written, each row's entry and amount */
static uint32_t rd32le(const uint8_t *b) {
    return (uint32_t)b[0] | (uint32_t)b[1] << 8 | (uint32_t)b[2] << 16 | (uint32_t)b[3] << 24;
}
static void test_rain(void) {
    /* the frame's vars: the addresses the modifier pass reads */
    CHECK(TR_VA_TC_FRAME + 4u * TR_TC_VAR_RAIN == 0xD79A87Cu && TR_VA_TC_FRAME + 4u * TR_TC_VAR_BLOCK_A == 0xD79A85Cu &&
              TR_VA_TC_FRAME + 4u * TR_TC_VAR_BLOCK_B == 0xD79A860u && TR_VA_TC_FRAME + 4u * TR_TC_VAR_FLOOR == 0xD79A884u &&
              TR_VA_TC_FRAME + 4u * TR_TC_VAR_PLACE == 0xD79A890u && TR_VA_TC_FRAME + 4u * TR_TC_VAR_WEIGHT == 0xD79A868u &&
              TR_VA_TC_FRAME + 4u * TR_TC_VAR_LANE_Y == 0xD79A880u && TR_TC_VAR_PLACE < TR_TC_NVARS,
          "the frame's vars the rain modifier reads");
    CHECK(TR_VA_RAIN_MOD_FORCE - TR_VA_RAIN_AMOUNT == 0x18u && TR_VA_RAIN_FREEZE - TR_VA_RAIN_AMOUNT == 0x10u &&
              TR_VA_TC_MODS - TR_VA_TC_MODS_N == 4u && TR_VA_TC_RAIN_STR < TR_VA_RAIN_AMOUNT &&
              TR_VA_RAIN_MOD_FORCE + 4u - TR_VA_TC_RAIN_STR < 0x400u,
          "the words: the override lanes, the freeze copy, the forced index; the worker checks one span");
    /* the list search, as 0x81fa333 does it */
    static uint8_t mods[6 * TR_TC_MOD_STRIDE];
    memset(mods, 0, sizeof(mods));
    const uint32_t hs[6] = {0x11111111u, 0x62F8544Cu, 0x22222222u, 0x33333333u, 0x44444444u, TR_TC_MOD_RAIN};
    for (int i = 0; i < 6; i++)
        memcpy(mods + (size_t)i * TR_TC_MOD_STRIDE, &hs[i], 4);
    CHECK(tr_tc_mod_find(mods, 6, TR_TC_MOD_RAIN) == 5, "the rain modifier at entry 5 (tr7run1's \"modifier 5\")");
    CHECK(tr_tc_mod_find(mods, 5, TR_TC_MOD_RAIN) == -1 && tr_tc_mod_find(NULL, 6, TR_TC_MOD_RAIN) == -1 &&
              tr_tc_mod_find(mods, TR_TC_MODS_MAX + 1u, TR_TC_MOD_RAIN) == -1 && tr_tc_mod_find(mods, 0, TR_TC_MOD_RAIN) == -1,
          "not in the count, no list, a count not believed, none");
    memcpy(mods + 2u * TR_TC_MOD_STRIDE, &hs[5], 4);
    CHECK(tr_tc_mod_find(mods, 6, TR_TC_MOD_RAIN) == 2, "the first entry with the hash");
    /* when the words may be written */
    CHECK(tr_rain_free(5, -1.f, -1, 0) == TR_RAIN_OK && tr_rain_free(0, -0.5f, -7, 1) == TR_RAIN_OK,
          "the game's own values (< 0), not frozen: yes");
    CHECK(tr_rain_free(-1, -1.f, -1, 0) == TR_RAIN_NO_MOD, "no rain modifier: no");
    CHECK(tr_rain_free(5, 0.f, -1, 0) == TR_RAIN_AMOUNT_SET && tr_rain_free(5, 0.6f, -1, 0) == TR_RAIN_AMOUNT_SET,
          "an amount already >= 0 (someone's, or the freeze's): no");
    CHECK(tr_rain_free(5, -1.f, 0, 0) == TR_RAIN_FORCE_SET && tr_rain_free(5, -1.f, 5, 0) == TR_RAIN_FORCE_SET,
          "a forced index already >= 0: no");
    CHECK(tr_rain_free(5, -1.f, -1, TR_TC_STATE_FROZEN) == TR_RAIN_FROZEN, "the world frozen: no");
    {
        const uint32_t qnan = 0x7FC00000u;
        float nan;
        memcpy(&nan, &qnan, 4);
        CHECK(tr_rain_free(5, nan, -1, 0) == TR_RAIN_AMOUNT_SET, "an amount that is not a number: not the game's own");
    }
    CHECK(TR_RAIN_NWHY == sizeof(TR_RAIN_WHY) / sizeof(TR_RAIN_WHY[0]) && TR_RAIN_NWHY <= 16, "every reason has a text");
    /* each row: the entry it lands on, whose own rain is its amount, and the fallback */
    for (int r = 0; r < TR_NWEATHER; r++) {
        const int as = TR_RAIN_ROW_AS[r];
        CHECK((as >= 0) == (TR_WX_FALLBACK[r] != NULL), "row %s: a fallback exactly when it is a rain row",
              TR_WEATHER_NAMES[r]);
        CHECK(as < 0 || TR_RAIN_ROW_AS[as] == as, "row %s: lands on a row that lands on itself", TR_WEATHER_NAMES[r]);
    }
    CHECK(!strcmp(TR_WEATHER_NAMES[7], "DRIZZLE") && TR_RAIN_ROW_AS[7] == 7 && !strcmp(TR_WEATHER_NAMES[8], "RAIN") &&
              TR_RAIN_ROW_AS[8] == 8 && !strcmp(TR_WEATHER_NAMES[9], "SHOWER") && TR_RAIN_ROW_AS[9] == 9,
          "DRIZZLE, RAIN, SHOWER: their own entries");
    CHECK(!strcmp(TR_WEATHER_NAMES[10], "THUNDER") && !strcmp(TR_WEATHER_NAMES[TR_RAIN_ROW_AS[10]], "THUNDERSTORM") &&
              TR_RAIN_ROW_AS[11] == 11,
          "THUNDER (own rain 0.00): THUNDERSTORM's entry and amount");
    CHECK(!strcmp(TR_WEATHER_NAMES[12], "HURRICANE") && TR_RAIN_ROW_AS[12] < 0 && TR_RAIN_ROW_AS[0] < 0 &&
              TR_RAIN_ROW_AS[13] < 0 && TR_RAIN_ROW_AS[14] < 0,
          "HURRICANE as the game sends it (it rains by itself); SUNNY, HAIL, SANDSTORM no words");
    CHECK(TR_WEATHER_HASH[7] == 0x995C7F44u && TR_WEATHER_HASH[8] == 0x54A69840u && TR_WEATHER_HASH[9] == 0xE72679D5u &&
              TR_WEATHER_HASH[11] == 0x7C1C4A13u,
          "the entries' hashes (#7, #8, #12, #10 on the console: own rain 0.40, 0.60, 0.20, 1.00)");
    /* the fallbacks are the tr7 types, names the game's scripts use (NativeDB's script hash list) */
    CHECK(tr_joaat("am_hurricane") == 0x03653F47u && tr_joaat("am_hurricane_au") == 0x2392C7ACu,
          "am_hurricane #45, am_hurricane_au #148 on the console");
    CHECK(!strcmp(TR_WX_FALLBACK[7], "am_hurricane_au") && !strcmp(TR_WX_FALLBACK[8], "am_hurricane_au") &&
              !strcmp(TR_WX_FALLBACK[9], "am_hurricane_au") && !strcmp(TR_WX_FALLBACK[10], "am_hurricane") &&
              !strcmp(TR_WX_FALLBACK[11], "am_hurricane"),
          "the tr7 mapping: DRIZZLE, RAIN, SHOWER -> #148, THUNDER, THUNDERSTORM -> #45");
    /* the plan */
    CHECK(tr_rain_plan(8, TR_RAIN_OK, 0) == TR_RAIN_PLAN_OWN && tr_rain_plan(10, TR_RAIN_OK, 0) == TR_RAIN_PLAN_OWN,
          "the words may be written: the row's entry");
    CHECK(tr_rain_plan(8, TR_RAIN_OK, 1) == TR_RAIN_PLAN_FB_AMT, "its entry stayed dry: the fallback, with the words");
    for (int w = 1; w < TR_RAIN_NWHY; w++)
        CHECK(tr_rain_plan(7, w, 0) == TR_RAIN_PLAN_FB && tr_rain_plan(7, w, 1) == TR_RAIN_PLAN_FB,
              "why %d (%s): the fallback, nothing written", w, TR_RAIN_WHY[w]);
    CHECK(tr_rain_plan(0, TR_RAIN_OK, 0) == TR_RAIN_PLAN_NONE && tr_rain_plan(12, TR_RAIN_OK, 0) == TR_RAIN_PLAN_NONE &&
              tr_rain_plan(12, TR_RAIN_NO_MOD, 1) == TR_RAIN_PLAN_NONE && tr_rain_plan(-1, 0, 0) == TR_RAIN_PLAN_NONE &&
              tr_rain_plan(TR_NWEATHER, 0, 0) == TR_RAIN_PLAN_NONE,
          "a dry row, HURRICANE, out of range: as before");
    CHECK(2 * TR_RAIN_PLAN_FB + 16 * (TR_RAIN_NWHY - 1) + 256 + 1 < (1 << 24), "the event's code fits a float exactly");
    CHECK(TR_RAIN_DRY_LEVEL > 0.f && TR_RAIN_DRY_LEVEL < 0.2f, "the dry check under the lightest row's amount (0.20)");
    /* the sites: rip-relative targets, and the constants in the others */
    const size_t ns = sizeof(TR_TC_SITES) / sizeof(TR_TC_SITES[0]);
    for (size_t k = 0; k < ns; k++) {
        const struct tr_tc_site *s = &TR_TC_SITES[k];
        CHECK(s->len >= 3 && s->len <= sizeof(s->bytes), "tc site %#x: its length", s->va);
        if (!s->rip)
            continue;
        int32_t d;
        memcpy(&d, &s->bytes[s->len - 4], 4);
        CHECK(s->va + s->len + (uint32_t)d == s->rip, "tc site %#x: its rip-relative target %#x", s->va, s->rip);
    }
    CHECK(rd32le(&TR_TC_SITES[2].bytes[2]) == TR_TC_MOD_RAIN && rd32le(&TR_TC_SITES[3].bytes[3]) == TR_TC_MOD_STRIDE &&
              TR_TC_SITES[8].bytes[3] == TR_TC_STATE_FROZEN && TR_TC_SITES[17].bytes[4] == 8 &&
              TR_TC_SITES[19].bytes[4] == 4 && TR_TC_SITES[20].bytes[4] == 8 && TR_TC_SITES[23].bytes[4] == TR_WX_VAL_RAIN,
          "the rain modifier's hash and stride, the frozen state, the slot's weight (+4) and amount (+8), the own rain");
}

/* with EBOOT=<eboot.bin>: the season setter's and the lock calls' bytes in the eboot (text: va + 0x4000) */
static void test_season_eboot(const char *path) {
    FILE *f = fopen(path, "rb");
    CHECK(f != NULL, "open %s", path);
    if (!f)
        return;
    const struct {
        uint32_t va, len;
        const uint8_t *want;
    } S[3] = {{TR_VA_SEASON_SET, 27, TR_SEASON_SET_BYTES}, {TR_VA_LOCK_FN, 16, TR_LOCK_BYTES},
              {TR_VA_UNLOCK_FN, 16, TR_UNLOCK_BYTES}};
    for (int k = 0; k < 3; k++) {
        uint8_t b[32];
        const int ok = fseek(f, (long)(S[k].va + 0x4000u), SEEK_SET) == 0 && fread(b, 1, S[k].len, f) == S[k].len;
        CHECK(ok && !memcmp(b, S[k].want, S[k].len), "the eboot's bytes at %#x", S[k].va);
    }
    /* the persist word's sites and the release's call (trainer_rows.h "who holds the weather") */
    for (int k = 0; k < 4; k++) {
        uint8_t b[8];
        const struct tr_wx_site *w = &TR_WX_SITES[k];
        const int ok = fseek(f, (long)(w->va + 0x4000u), SEEK_SET) == 0 && fread(b, 1, w->len, f) == w->len;
        CHECK(ok && !memcmp(b, w->bytes, w->len), "the eboot's persist-word site at %#x", w->va);
    }
    {
        uint8_t b[13];
        const int ok = fseek(f, (long)(TR_VA_WX_RELEASE_CALL + 0x4000u), SEEK_SET) == 0 && fread(b, 1, 13, f) == 13;
        CHECK(ok && !memcmp(b, TR_WX_RELEASE_CALL_BYTES, 13), "the eboot's release call at %#x", TR_VA_WX_RELEASE_CALL);
    }
    for (int k = 0; k < 3; k++) {
        uint8_t b[8];
        const struct tr_wx_site *w = &TR_WX_REMAP_SITES[k];
        const int ok = fseek(f, (long)(w->va + 0x4000u), SEEK_SET) == 0 && fread(b, 1, w->len, f) == w->len;
        CHECK(ok && !memcmp(b, w->bytes, w->len), "the eboot's remap site at %#x", w->va);
    }
    {
        uint8_t b[5];
        const int ok = fseek(f, (long)(0x6BC52FFu + 0x4000u), SEEK_SET) == 0 && fread(b, 1, 5, f) == 5;
        CHECK(ok && !memcmp(b, TR_WX_LOCK_CALL_BYTES, 5), "the eboot's lock call in SET_WEATHER_TYPE");
    }
    {
        /* the lock is recursive: the owner's thread only counts up (0x108e: cmp r12, r14; jne; inc dword [rbx+0x18]) */
        static const uint8_t REC[11] = {0x4D, 0x39, 0xF4, 0x75, 0x08, 0xFF, 0x43, 0x18, 0xE9, 0xB8, 0x00};
        uint8_t b[11];
        const int ok = fseek(f, (long)(0x108Eu + 0x4000u), SEEK_SET) == 0 && fread(b, 1, 11, f) == 11;
        CHECK(ok && !memcmp(b, REC, 11), "the eboot's weather lock counts up on its owner's thread");
    }
    /* the rain: the modifier pass, the slot, the update, set-now, the init and the freeze (trainer_rows.h "the rain") */
    for (size_t k = 0; k < sizeof(TR_TC_SITES) / sizeof(TR_TC_SITES[0]); k++) {
        uint8_t b[12];
        const struct tr_tc_site *s = &TR_TC_SITES[k];
        const int ok = fseek(f, (long)(s->va + 0x4000u), SEEK_SET) == 0 && fread(b, 1, s->len, f) == s->len;
        CHECK(ok && !memcmp(b, s->bytes, s->len), "the eboot's rain site at %#x", s->va);
    }
    {
        /* the init's four floats (0x81cc3dc loads them for 0x81cc41f): the override lanes start at -1 */
        static const float WANT[4] = {-1.f, -1.f, -1.f, 1.f};
        float v[4];
        const int ok = fseek(f, (long)(TR_VA_RAIN_INIT_CONST + 0x4000u), SEEK_SET) == 0 && fread(v, 4, 4, f) == 4;
        CHECK(ok && !memcmp(v, WANT, sizeof(v)), "the eboot's init values for the rain words");
        static const uint8_t LOAD[8] = {0xC5, 0xF8, 0x10, 0x15, 0xBC, 0xFA, 0x8D, 0x01};
        uint8_t b[8];
        int32_t d;
        const int ok2 = fseek(f, (long)(0x81CC3DCu + 0x4000u), SEEK_SET) == 0 && fread(b, 1, 8, f) == 8;
        memcpy(&d, &LOAD[4], 4);
        CHECK(ok2 && !memcmp(b, LOAD, 8) && 0x81CC3DCu + 8u + (uint32_t)d == TR_VA_RAIN_INIT_CONST,
              "the init loads them from there");
        static const uint8_t NEG1[5] = {0xB9, 0xFF, 0xFF, 0xFF, 0xFF}; /* 0x81cc367: mov ecx, -1 (the forced index) */
        const int ok3 = fseek(f, (long)(0x81CC367u + 0x4000u), SEEK_SET) == 0 && fread(b, 1, 5, f) == 5;
        CHECK(ok3 && !memcmp(b, NEG1, 5), "the init's forced index is -1");
    }
    /* S (T9): the vehicle cheat function's first 32 bytes and the two instructions on its handle word */
    {
        const struct {
            uint32_t va, len;
            const uint8_t *want;
        } P[3] = {{TR_VA_SPAWN_FN, 32, TR_SPAWN_FN_BYTES}, {TR_VA_SPAWN_RD, 7, TR_SPAWN_RD_BYTES},
                  {TR_VA_SPAWN_WR, 7, TR_SPAWN_WR_BYTES}};
        for (int k = 0; k < 3; k++) {
            uint8_t b[32];
            const int ok = fseek(f, (long)(P[k].va + 0x4000u), SEEK_SET) == 0 && fread(b, 1, P[k].len, f) == P[k].len;
            CHECK(ok && !memcmp(b, P[k].want, P[k].len), "the eboot's spawn bytes at %#x", P[k].va);
        }
        /* the game's own "none": or dword [rip -> the word], 0x1ffff at 0x537a395 (what the caller does while riding) */
        uint8_t b[10];
        int32_t d;
        const int ok = fseek(f, (long)(0x537A395u + 0x4000u), SEEK_SET) == 0 && fread(b, 1, 10, f) == 10;
        memcpy(&d, &b[2], 4);
        CHECK(ok && b[0] == 0x81 && b[1] == 0x0D && 0x537A395u + 10u + (uint32_t)d == TR_VA_SPAWN_WORD &&
                  rd32le(&b[6]) == TR_SPAWN_NONE,
              "the eboot's own or of 0x1ffff into the handle word");
        printf("eboot: the spawn function's bytes and its handle word's instructions checked\n");
    }
    /* N (THIET-KE-TRAINER2.md 2.2): every native's id at va + id_off, and exactly once in [va, va + TR_ID_WINDOW) by
     * the payload's own search */
    {
        static uint8_t win[TR_ID_WINDOW];
        int ok_n = 0;
        for (int k = 0; k < TR_N_COUNT; k++) {
            const struct tr_native *n = &TR_NATIVES[k];
            uint64_t got = 0;
            const int ok = fseek(f, (long)(n->va + n->id_off + 0x4000u), SEEK_SET) == 0 && fread(&got, 1, 8, f) == 8;
            CHECK(ok && got == n->id, "the eboot's %s: id %#llx at %#x + %#x (read %#llx)", n->name,
                  (unsigned long long)n->id, n->va, n->id_off, (unsigned long long)got);
            int at = -1;
            const int okw = fseek(f, (long)(n->va + 0x4000u), SEEK_SET) == 0 && fread(win, 1, sizeof(win), f) == sizeof(win);
            const int c = okw ? tr_find_id(win, sizeof(win), n->id, &at) : -1;
            CHECK(c == 1 && at == (int)n->id_off, "the eboot's %s: its id once in the window (%d, at %#x)", n->name, c, at);
            ok_n += ok && got == n->id && c == 1;
        }
        printf("eboot: %d of %d natives carry their id where the table says\n", ok_n, (int)TR_N_COUNT);
    }
    fclose(f);
    printf("eboot: the season setter's bytes and the weather's persist-word sites checked against %s\n", path);
}

/* ---- H (THIET-KE-TRAINER2.md 5, T2): the holds planner (trainer_holds.h), one case per rule of 2.4 ---- */
static const uint64_t HP1[2] = {0x1001, 0x11}, HP2[2] = {0x2002, 0x22};
static const uint64_t HV1[2] = {0x3001, 0x31}, HV2[2] = {0x3002, 0x32}, HV3[2] = {0x3003, 0x33}, HV4[2] = {0x3004, 0x34};

static uint64_t tf(float f) { /* the test's own float-to-cell */
    uint32_t u;
    memcpy(&u, &f, sizeof(u));
    return (uint64_t)u;
}
static struct tr_hctx hcx(const uint64_t ped[2], const uint64_t *veh) {
    struct tr_hctx c;
    memset(&c, 0, sizeof(c));
    c.ped[0] = ped[0], c.ped[1] = ped[1];
    if (veh)
        c.veh[0] = veh[0], c.veh[1] = veh[1], c.in_veh = 1;
    c.bound = TR_ALL_BOUND;
    c.wanted = 2, c.max_wanted_now = 4, c.max_stamina = 100.0f;
    return c;
}
struct xc { /* an expected call */
    int n, k;
    uint64_t a[8];
};
static char g_why[200];
static int calls_eq(const struct tr_call *got, int n, const struct xc *x, int m) {
    if (n != m) {
        snprintf(g_why, sizeof(g_why), "%d calls, expected %d", n, m);
        return 0;
    }
    for (int i = 0; i < n; i++) {
        if (got[i].n != x[i].n || got[i].argc != x[i].k || TR_NATIVES[x[i].n].argc != x[i].k) {
            snprintf(g_why, sizeof(g_why), "call %d: native %d/%d cells, expected %s/%d", i, got[i].n, got[i].argc,
                     TR_NATIVES[x[i].n].name, x[i].k);
            return 0;
        }
        for (int j = 0; j < 8; j++)
            if (got[i].a[j] != (j < x[i].k ? x[i].a[j] : 0u)) {
                snprintf(g_why, sizeof(g_why), "call %d (%s): cell %d is %#llx, expected %#llx", i, TR_NATIVES[x[i].n].name,
                         j, (unsigned long long)got[i].a[j], (unsigned long long)(j < x[i].k ? x[i].a[j] : 0u));
                return 0;
            }
    }
    return 1;
}
static void xset(struct xc *x, int n, int k, uint64_t a0, uint64_t a1, uint64_t a2) {
    x->n = n, x->k = k, x->a[0] = a0, x->a[1] = a1, x->a[2] = a2;
}
/* 2.3's on calls of hold h at value v, written out from the design's table */
static int g_due; /* 1: the hold's own phase, not its switching on (Never wanted plans less then) */
static int x_on(int h, int v, const struct tr_hctx *c, struct xc *x) {
    const uint64_t p0 = c->ped[0], p1 = c->ped[1], v0 = c->veh[0], v1 = c->veh[1];
    const float run[4] = {1.0f, 1.05f, 1.10f, 1.15f}, slow[5] = {1.0f, 0.75f, 0.50f, 0.25f, 0.10f},
                dens[4] = {1.0f, 0.0f, 0.5f, 2.0f};
    switch (h) {
    case TR_H_GOD: xset(&x[0], TR_N_SET_ENTITY_INVINCIBLE, 3, p0, p1, 1); return 1;
    case TR_H_NOWANTED:
        if (g_due && c->wanted <= 0) {
            xset(&x[0], TR_N_SET_MAX_WANTED_LEVEL, 1, 0, 0, 0);
            return 1;
        }
        xset(&x[0], TR_N_CLEAR_PLAYER_WANTED_LEVEL, 2, p0, p1, 0);
        xset(&x[1], TR_N_RAISE_PLAYER_WANTED_LEVEL, 3, p0, p1, 0);
        xset(&x[2], TR_N_SET_MAX_WANTED_LEVEL, 1, 0, 0, 0);
        return 3;
    case TR_H_STAMINA: xset(&x[0], TR_N_RESTORE_PED_STAMINA, 3, p0, p1, tf(c->max_stamina)); return c->max_stamina > 0;
    case TR_H_RUN: xset(&x[0], TR_N_SET_PED_MOVE_RATE_OVERRIDE, 3, p0, p1, tf(run[v])); return 1;
    case TR_H_INVIS: xset(&x[0], TR_N_SET_ENTITY_VISIBLE, 3, p0, p1, 0); return 1;
    case TR_H_AMMO: xset(&x[0], TR_N_SET_PED_INFINITE_AMMO_CLIP, 3, p0, p1, 1); return 1;
    case TR_H_VEHGOD:
        if (c->in_veh <= 0)
            return 0;
        xset(&x[0], TR_N_SET_ENTITY_INVINCIBLE, 3, v0, v1, 1);
        xset(&x[1], TR_N_SET_VEHICLE_STRONG, 3, v0, v1, 1);
        xset(&x[2], TR_N_SET_VEHICLE_TYRES_CAN_BURST, 3, v0, v1, 0);
        xset(&x[3], TR_N_SET_VEHICLE_CAN_BE_VISIBLY_DAMAGED, 3, v0, v1, 0);
        return 4;
    case TR_H_SLOWMO: xset(&x[0], TR_N_SET_TIME_SCALE, 1, tf(slow[v]), 0, 0); return 1;
    case TR_H_TRAFFIC:
        xset(&x[0], TR_N_VEHICLE_DENSITY, 1, tf(dens[v]), 0, 0);
        xset(&x[1], TR_N_RANDOM_VEHICLE_DENSITY, 1, tf(dens[v]), 0, 0);
        xset(&x[2], TR_N_PARKED_VEHICLE_DENSITY, 1, tf(dens[v]), 0, 0);
        return 3;
    case TR_H_PEDS:
        xset(&x[0], TR_N_PED_DENSITY, 1, tf(dens[v]), 0, 0);
        xset(&x[1], TR_N_SCENARIO_PED_DENSITY, 1, tf(dens[v]), 0, 0);
        xset(&x[2], TR_N_AMBIENT_PED_DENSITY, 1, tf(dens[v]), 0, 0);
        return 3;
    /* the gap list (TRAINER-GAP.md): T14..T17 */
    case TR_H_NORAGDOLL: xset(&x[0], TR_N_SET_PED_CAN_RAGDOLL, 3, p0, p1, 0); return 1;
    case TR_H_IGNORED:
        xset(&x[0], TR_N_SET_POLICE_IGNORE_PLAYER, 3, p0, p1, v >= 1);
        xset(&x[1], TR_N_SET_EVERYONE_IGNORE_PLAYER, 3, p0, p1, v >= 2);
        return 2;
    case TR_H_SEATBELT: xset(&x[0], TR_N_SET_PED_CAN_BE_KNOCKED_OFF_VEHICLE, 3, p0, p1, 1); return 1;
    case TR_H_TOPSPEED: {
        const float pct[4] = {0.0f, 25.0f, 50.0f, 100.0f};
        if (c->in_veh <= 0)
            return 0;
        xset(&x[0], TR_N_MODIFY_VEHICLE_TOP_SPEED, 3, v0, v1, tf(pct[v]));
        return 1;
    }
    }
    return 0;
}
/* ... and its off calls (veh: the vehicle it was on; maxw: what Never wanted remembered) */
static int x_off(int h, const uint64_t ped[2], const uint64_t veh[2], int maxw, struct xc *x) {
    switch (h) {
    case TR_H_GOD: xset(&x[0], TR_N_SET_ENTITY_INVINCIBLE, 3, ped[0], ped[1], 0); return 1;
    case TR_H_NOWANTED: xset(&x[0], TR_N_SET_MAX_WANTED_LEVEL, 1, (uint64_t)maxw, 0, 0); return 1;
    case TR_H_RUN: xset(&x[0], TR_N_SET_PED_MOVE_RATE_OVERRIDE, 3, ped[0], ped[1], tf(1.0f)); return 1;
    case TR_H_INVIS: xset(&x[0], TR_N_SET_ENTITY_VISIBLE, 3, ped[0], ped[1], 1); return 1;
    case TR_H_AMMO: xset(&x[0], TR_N_SET_PED_INFINITE_AMMO_CLIP, 3, ped[0], ped[1], 0); return 1;
    case TR_H_VEHGOD:
        if (!veh)
            return 0;
        xset(&x[0], TR_N_SET_ENTITY_INVINCIBLE, 3, veh[0], veh[1], 0);
        xset(&x[1], TR_N_SET_VEHICLE_STRONG, 3, veh[0], veh[1], 0);
        xset(&x[2], TR_N_SET_VEHICLE_TYRES_CAN_BURST, 3, veh[0], veh[1], 1);
        xset(&x[3], TR_N_SET_VEHICLE_CAN_BE_VISIBLY_DAMAGED, 3, veh[0], veh[1], 1);
        return 4;
    case TR_H_SLOWMO: xset(&x[0], TR_N_SET_TIME_SCALE, 1, tf(1.0f), 0, 0); return 1;
    case TR_H_NORAGDOLL: xset(&x[0], TR_N_SET_PED_CAN_RAGDOLL, 3, ped[0], ped[1], 1); return 1;
    case TR_H_IGNORED:
        xset(&x[0], TR_N_SET_POLICE_IGNORE_PLAYER, 3, ped[0], ped[1], 0);
        xset(&x[1], TR_N_SET_EVERYONE_IGNORE_PLAYER, 3, ped[0], ped[1], 0);
        return 2;
    case TR_H_SEATBELT: xset(&x[0], TR_N_SET_PED_CAN_BE_KNOCKED_OFF_VEHICLE, 3, ped[0], ped[1], 0); return 1;
    case TR_H_TOPSPEED:
        if (!veh)
            return 0;
        xset(&x[0], TR_N_MODIFY_VEHICLE_TOP_SPEED, 3, veh[0], veh[1], tf(0.0f));
        return 1;
    }
    return 0; /* Infinite stamina, Traffic, Pedestrians, Super jump: no off call */
}
/* one passing tick as the module's tick does it: plan with the full buffer, then the tick count */
static int htick(struct tr_hstate *st, const struct tr_hwant *w, const struct tr_hctx *cx, uint32_t ex,
                 struct tr_call *c, struct tr_hev *ev) {
    const int n = tr_holds_plan(st, w, cx, ex, c, TR_HOLD_CALLS_MAX, ev);
    st->tick++;
    return n;
}
static uint32_t g_rng = 12345u;
static unsigned RND(void) {
    g_rng = g_rng * 1103515245u + 12345u;
    return (g_rng >> 8) & 0xFFFFu;
}
static void htick_to(struct tr_hstate *st, uint32_t t, const struct tr_hwant *w, const struct tr_hctx *cx) {
    struct tr_call c[TR_HOLD_CALLS_MAX];
    while (st->tick != t)
        htick(st, w, cx, 0, c, NULL);
}

static void test_holds(void) {
    struct tr_call c[TR_HOLD_CALLS_MAX];
    struct xc x[TR_HOLD_CALLS_MAX];
    struct tr_hev ev;
    CHECK(tf(1.0f) == 0x3F800000u && tf(0.5f) == 0x3F000000u && tf(2.0f) == 0x40000000u && tf(0.0f) == 0,
          "the test's float cells");
    CHECK(tr_hf(1.15f) == tf(1.15f) && tr_hf(0.10f) == tf(0.10f), "tr_hf: the float's bits in the low 32");
    CHECK(TR_H_COUNT == 15 && TR_H_COUNT <= 16, "15 holds, one bit each in tr_hev's 16");
    CHECK(TR_Q_OLD_PED(TR_H_COUNT - 1) < 0x80000000u && !(TR_Q_OLD_VSPD & (TR_Q_VEH | TR_Q_WANTED | TR_Q_MAXWANTED |
                                                                       TR_Q_STAMINA | TR_Q_OLD_VEH | TR_Q_JUMPING |
                                                                       TR_Q_SPEED | TR_Q_OLD_PED(0))),
          "the reads' bits: every old ped's within 32, Top speed's old vehicle its own");
    CHECK(TR_H_COUNT - 8 <= 7, "the event's holds 8.. fit 28 bits: under 2^30, a float's bits that are never a NaN");
    for (int h = 0; h < TR_H_COUNT; h++) {
        CHECK(TR_HOLD_NVALS[h] >= 2 && TR_HOLD_NVALS[h] <= 5 && strcmp(tr_hold_val_name(h, 0), "?") &&
                  !strcmp(tr_hold_val_name(h, TR_HOLD_NVALS[h]), "?"),
              "hold %d: its values", h);
        CHECK((TR_HOLD_NEED[h] & TR_NEED_GATE) == TR_NEED_GATE && (TR_HOLD_NEED[h] & ~TR_ALL_BOUND) == 0,
              "hold %d: its need mask", h);
        for (int g = 0; g < h; g++)
            CHECK(!tr_hold_interval(h) || !tr_hold_interval(g) || TR_HOLD_PHASE(h) != TR_HOLD_PHASE(g),
                  "interval holds %d and %d on different ticks", g, h);
    }
    CHECK(!strcmp(tr_hold_val_name(TR_H_RUN, 3), "+15%") && !strcmp(tr_hold_val_name(TR_H_SLOWMO, 4), "10%") &&
              !strcmp(tr_hold_val_name(TR_H_PEDS, 1), "NONE") && !strcmp(tr_hold_val_name(TR_H_GOD, 1), "ON"),
          "the value names of 3.3 - 3.6");
    CHECK(!strcmp(tr_hold_val_name(TR_H_IGNORED, 1), "POLICE") && !strcmp(tr_hold_val_name(TR_H_IGNORED, 2), "ALL") &&
              !strcmp(tr_hold_val_name(TR_H_TOPSPEED, 0), "GAME") && !strcmp(tr_hold_val_name(TR_H_TOPSPEED, 3), "+100%") &&
              !strcmp(tr_hold_val_name(TR_H_NORAGDOLL, 1), "ON") && !strcmp(tr_hold_val_name(TR_H_SEATBELT, 0), "OFF") &&
              !strcmp(TR_HOLD_NAME[TR_H_TOPSPEED], "Top speed") && !strcmp(TR_HOLD_NAME[TR_H_IGNORED], "Ignored by"),
          "the gap list's holds: their names and values");
    CHECK(tr_hold_on_ped(TR_H_NORAGDOLL) && !tr_hold_interval(TR_H_NORAGDOLL) && tr_hold_on_ped(TR_H_IGNORED) &&
              tr_hold_interval(TR_H_IGNORED) && tr_hold_on_ped(TR_H_SEATBELT) && tr_hold_interval(TR_H_SEATBELT) &&
              tr_hold_once(TR_H_TOPSPEED) && !tr_hold_on_ped(TR_H_TOPSPEED) && !tr_hold_interval(TR_H_TOPSPEED),
          "No ragdoll every tick on the ped (Chiev VI's every frame); Ignored by and Seatbelt twice a second on the ped; "
          "Top speed once a vehicle");
    for (int h = 0; h < TR_H_COUNT; h++)
        CHECK(tr_hold_once(h) == (h == TR_H_TOPSPEED), "hold %d: written once only if Top speed", h);
    CHECK(TR_NAMMO == 17 && TR_AMMO_TYPES[0] == 0x743D4F54u && TR_AMMO_TYPES[16] == 0x9AAA64ACu &&
              tr_joaat("ammo_pistol") == 0x743D4F54u && tr_joaat("ammo_rifle") == 0x0D05319Fu &&
              tr_joaat("ammo_mg") == 0x6AA1343Fu && tr_joaat("ammo_molotov") == 0x5633F9D5u,
          "the ammo types of 2.5 (named ones are the joaat of their name)");
    for (int i = 0; i < TR_NAMMO; i++)
        for (int j = 0; j < i; j++)
            CHECK(TR_AMMO_TYPES[i] != TR_AMMO_TYPES[j], "ammo types %d and %d differ", j, i);

    /* H1: nothing wanted -> no call for 1000 ticks, in a vehicle or not */
    {
        struct tr_hstate st;
        struct tr_hwant w;
        memset(&st, 0, sizeof(st)), memset(&w, 0, sizeof(w));
        const struct tr_hctx a = hcx(HP1, HV1), b = hcx(HP1, NULL);
        int calls = 0, reads = 0;
        for (int t = 0; t < 1000; t++) {
            calls += htick(&st, &w, t & 1 ? &a : &b, ~0u, c, &ev);
            reads += tr_holds_reads(&st, &w, &a) != 0;
        }
        CHECK(calls == 0 && reads == 0, "H1: nothing wanted, nothing called or read (%d, %d)", calls, reads);
    }
    /* H2 + H3: each hold alone, every value: its calls on the edge whatever the phase, then only on its phase (interval)
     * or every tick; off: its off call once, then nothing */
    for (int h = 0; h < TR_H_COUNT; h++)
        for (int v = 1; v < TR_HOLD_NVALS[h]; v++) {
            struct tr_hstate st;
            struct tr_hwant w;
            memset(&st, 0, sizeof(st)), memset(&w, 0, sizeof(w));
            const struct tr_hctx cx = hcx(HP1, HV1);
            st.tick = 5; /* on no interval hold's phase */
            w.v[h] = (uint8_t)v;
            int n = htick(&st, &w, &cx, 0, c, &ev), m = x_on(h, v, &cx, x);
            CHECK(calls_eq(c, n, x, m), "H2 %s %s: the edge's calls: %s", TR_HOLD_NAME[h], tr_hold_val_name(h, v), g_why);
            CHECK(ev.changed == (1u << h) && !ev.moved && !ev.undone && !ev.gone && st.applied[h] == v,
                  "H2 %s: the edge is reported", TR_HOLD_NAME[h]);
            int bad = 0, on_phase = 0;
            for (int t = 0; t < 70; t++) {
                const int due = !tr_hold_once(h) && (!tr_hold_interval(h) || st.tick % 32u == TR_HOLD_PHASE(h));
                on_phase += due && tr_hold_interval(h);
                n = htick(&st, &w, &cx, 0, c, &ev);
                bad += !calls_eq(c, n, x, due ? m : 0) || ev.changed;
            }
            CHECK(!bad, "H2 %s %s: the calls after the edge (%d ticks wrong)", TR_HOLD_NAME[h], tr_hold_val_name(h, v), bad);
            CHECK(!tr_hold_interval(h) || on_phase == 2 + (TR_HOLD_PHASE(h) >= 6 && TR_HOLD_PHASE(h) <= 11),
                  "H2 %s: on its phase only, every 32 ticks (%d in ticks 6..75)", TR_HOLD_NAME[h], on_phase);
            /* H3: off on a tick that is not its phase */
            while (st.tick % 32u == TR_HOLD_PHASE(h))
                htick(&st, &w, &cx, 0, c, NULL);
            w.v[h] = 0;
            n = htick(&st, &w, &cx, 0, c, &ev);
            m = x_off(h, HP1, HV1, 4, x);
            CHECK(calls_eq(c, n, x, m), "H3 %s: the off calls: %s", TR_HOLD_NAME[h], g_why);
            CHECK(ev.changed == (1u << h) && st.applied[h] == 0 && !tr_ent_set(st.on_veh) && st.max_wanted == 0 &&
                      !tr_ent_set(st.on_ped[h]) && !tr_ent_set(st.on_vspd),
                  "H3 %s: off reported, nothing remembered", TR_HOLD_NAME[h]);
            bad = 0;
            for (int t = 0; t < 70; t++)
                bad += htick(&st, &w, &cx, 0, c, &ev) != 0 || ev.changed;
            CHECK(!bad, "H3 %s: nothing after the off calls", TR_HOLD_NAME[h]);
        }
    /* H4: the player ped changes while the interval ped holds are on (God mode, Invisible, Infinite ammo, and the gap
     * list's Ignored by at ALL and Seatbelt); No ragdoll, every tick, after it */
    {
        static const int H[5] = {TR_H_GOD, TR_H_INVIS, TR_H_AMMO, TR_H_IGNORED, TR_H_SEATBELT};
        for (int exists = 0; exists < 2; exists++) {
            struct tr_hstate st;
            struct tr_hwant w;
            memset(&st, 0, sizeof(st)), memset(&w, 0, sizeof(w));
            struct tr_hctx a = hcx(HP1, NULL), b = hcx(HP2, NULL);
            for (int i = 0; i < 5; i++)
                w.v[H[i]] = (uint8_t)(TR_HOLD_NVALS[H[i]] - 1);
            htick(&st, &w, &a, 0, c, NULL);
            htick_to(&st, 40, &w, &a);
            b.in_veh = -1;
            uint32_t want_q = 0;
            for (int i = 0; i < 5; i++)
                want_q |= TR_Q_OLD_PED(H[i]);
            const uint32_t q = tr_holds_reads(&st, &w, &b);
            CHECK(q == want_q, "H4: the reads ask whether the old ped exists, for the five only (%#x)", q);
            CHECK(tr_holds_reads(&st, &w, &a) == 0, "H4: the same ped: nothing to ask");
            b.in_veh = 0;
            const int n = htick(&st, &w, &b, exists ? q : 0, c, &ev);
            int m = 0;
            for (int i = 0; i < 5; i++) {
                if (exists)
                    m += x_off(H[i], HP1, NULL, 0, x + m);
                m += x_on(H[i], TR_HOLD_NVALS[H[i]] - 1, &b, x + m);
            }
            CHECK(calls_eq(c, n, x, m), "H4 (old ped %s): off to the old ped, on to the new: %s",
                  exists ? "there" : "gone", g_why);
            uint16_t bits = 0;
            for (int i = 0; i < 5; i++)
                bits = (uint16_t)(bits | 1u << H[i]);
            CHECK(ev.moved == bits && ev.undone == (exists ? bits : 0) && ev.gone == (exists ? 0 : bits) && !ev.changed,
                  "H4: moved / undone / gone reported");
            CHECK(tr_ent_eq(st.on_ped[TR_H_GOD], HP2) && tr_ent_eq(st.on_ped[TR_H_AMMO], HP2) &&
                      tr_ent_eq(st.on_ped[TR_H_IGNORED], HP2) && tr_ent_eq(st.on_ped[TR_H_SEATBELT], HP2),
                  "H4: the new ped is remembered");
            CHECK(htick(&st, &w, &b, 0, c, &ev) == 0 && tr_holds_reads(&st, &w, &b) == 0, "H4: then quiet again");
        }
        /* off on the same tick the ped changes: off to the current ped and to the old one */
        struct tr_hstate st;
        struct tr_hwant w;
        memset(&st, 0, sizeof(st)), memset(&w, 0, sizeof(w));
        const struct tr_hctx a = hcx(HP1, NULL), b = hcx(HP2, NULL);
        w.v[TR_H_GOD] = 1;
        htick(&st, &w, &a, 0, c, NULL);
        w.v[TR_H_GOD] = 0;
        int n = htick(&st, &w, &b, TR_Q_OLD_PED(TR_H_GOD), c, &ev);
        int m = x_off(TR_H_GOD, HP2, NULL, 0, x);
        m += x_off(TR_H_GOD, HP1, NULL, 0, x + m);
        CHECK(calls_eq(c, n, x, m) && ev.changed && ev.undone && !ev.moved,
              "H4: off while the ped changes: the current ped and the remembered one: %s", g_why);
        /* No ragdoll (T14): every tick on the ped; a new ped - the old one gets its ragdoll back (there) or nothing */
        for (int exists = 0; exists < 2; exists++) {
            memset(&st, 0, sizeof(st)), memset(&w, 0, sizeof(w));
            w.v[TR_H_NORAGDOLL] = 1;
            int bad = 0;
            for (int t = 0; t < 40; t++) {
                n = htick(&st, &w, &a, 0, c, &ev);
                m = x_on(TR_H_NORAGDOLL, 1, &a, x);
                bad += !calls_eq(c, n, x, m);
            }
            CHECK(!bad && tr_ent_eq(st.on_ped[TR_H_NORAGDOLL], HP1), "H4 No ragdoll: written every tick (%d wrong)", bad);
            CHECK(tr_holds_reads(&st, &w, &b) == TR_Q_OLD_PED(TR_H_NORAGDOLL), "H4 No ragdoll: a new ped asks about the old");
            n = htick(&st, &w, &b, exists ? TR_Q_OLD_PED(TR_H_NORAGDOLL) : 0, c, &ev);
            m = exists ? x_off(TR_H_NORAGDOLL, HP1, NULL, 0, x) : 0;
            m += x_on(TR_H_NORAGDOLL, 1, &b, x + m);
            CHECK(calls_eq(c, n, x, m) && ev.moved == 1u << TR_H_NORAGDOLL &&
                      (exists ? ev.undone : ev.gone) == 1u << TR_H_NORAGDOLL,
                  "H4 No ragdoll, a new ped (old %s): %s", exists ? "there" : "gone", g_why);
        }
        /* Ignored by: a new value on the same ped writes both flags again at once */
        memset(&st, 0, sizeof(st)), memset(&w, 0, sizeof(w));
        w.v[TR_H_IGNORED] = 1;
        htick(&st, &w, &a, 0, c, NULL);
        htick_to(&st, 9, &w, &a);
        for (int v = 2; v >= 0; v--) {
            w.v[TR_H_IGNORED] = (uint8_t)v;
            n = htick(&st, &w, &a, 0, c, &ev);
            m = v ? x_on(TR_H_IGNORED, v, &a, x) : x_off(TR_H_IGNORED, HP1, NULL, 0, x);
            CHECK(calls_eq(c, n, x, m) && ev.changed == 1u << TR_H_IGNORED && !ev.undone,
                  "H4 Ignored by -> %s on the same ped: %s", tr_hold_val_name(TR_H_IGNORED, v), g_why);
        }
    }
    /* H5: Vehicle god mode: on foot, enter, its phase, another car (there / gone), leave (there / gone), off in a car */
    {
        struct tr_hstate st;
        struct tr_hwant w;
        memset(&st, 0, sizeof(st)), memset(&w, 0, sizeof(w));
        const struct tr_hctx foot = hcx(HP1, NULL), v1 = hcx(HP1, HV1), v2 = hcx(HP1, HV2), v3 = hcx(HP1, HV3),
                             v4 = hcx(HP1, HV4);
        struct tr_hctx r = foot;
        r.in_veh = -1;
        CHECK(!(tr_holds_reads(&st, &w, &r) & TR_Q_VEH), "H5: no vehicle read while no vehicle hold is on");
        w.v[TR_H_GOD] = 1;
        CHECK(!(tr_holds_reads(&st, &w, &r) & TR_Q_VEH), "H5: ... nor for God mode alone");
        w.v[TR_H_GOD] = 0, w.v[TR_H_VEHGOD] = 1;
        CHECK(tr_holds_reads(&st, &w, &r) == TR_Q_VEH, "H5: the vehicle read when Vehicle god mode is on");
        st.tick = 1;
        int n = htick(&st, &w, &foot, 0, c, &ev);
        CHECK(n == 0 && ev.changed == (1u << TR_H_VEHGOD) && st.applied[TR_H_VEHGOD] == 1,
              "H5: on, on foot: nothing to call yet, the change reported");
        n = htick(&st, &w, &v1, 0, c, &ev);
        int m = x_on(TR_H_VEHGOD, 1, &v1, x);
        CHECK(calls_eq(c, n, x, m) && !ev.changed && tr_ent_eq(st.on_veh, HV1), "H5: enter: the four on calls: %s", g_why);
        htick_to(&st, 32 + TR_HOLD_PHASE(TR_H_VEHGOD), &w, &v1);
        n = htick(&st, &w, &v1, 0, c, &ev);
        CHECK(calls_eq(c, n, x, m), "H5: its phase: the four again: %s", g_why);
        n = htick(&st, &w, &v1, 0, c, &ev);
        CHECK(n == 0, "H5: then not");
        r = v2, r.in_veh = 1;
        CHECK(tr_holds_reads(&st, &w, &r) == (TR_Q_VEH | TR_Q_OLD_VEH), "H5: another car: ask whether the old exists");
        r = v1;
        CHECK(tr_holds_reads(&st, &w, &r) == TR_Q_VEH, "H5: the same car: no old to ask about");
        n = htick(&st, &w, &v2, TR_Q_OLD_VEH, c, &ev);
        m = x_off(TR_H_VEHGOD, HV1, HV1, 0, x);
        m += x_on(TR_H_VEHGOD, 1, &v2, x + m);
        CHECK(calls_eq(c, n, x, m) && ev.moved && ev.undone && !ev.gone && tr_ent_eq(st.on_veh, HV2),
              "H5: another car, the old one there: off to it, on to the new: %s", g_why);
        n = htick(&st, &w, &v3, 0, c, &ev);
        m = x_on(TR_H_VEHGOD, 1, &v3, x);
        CHECK(calls_eq(c, n, x, m) && ev.moved && ev.gone && !ev.undone, "H5: another car, the old one gone: %s", g_why);
        n = htick(&st, &w, &foot, TR_Q_OLD_VEH, c, &ev);
        m = x_off(TR_H_VEHGOD, HV3, HV3, 0, x);
        CHECK(calls_eq(c, n, x, m) && ev.undone && !ev.moved && !ev.changed && !tr_ent_set(st.on_veh) &&
                  st.applied[TR_H_VEHGOD] == 1,
              "H5: leave the car: it is undone, the hold stays on: %s", g_why);
        CHECK(htick(&st, &w, &foot, 0, c, &ev) == 0, "H5: on foot: nothing");
        htick(&st, &w, &v4, 0, c, &ev);
        n = htick(&st, &w, &foot, 0, c, &ev);
        CHECK(n == 0 && ev.gone && !ev.undone && !tr_ent_set(st.on_veh), "H5: leave, the car gone: nothing sent to it");
        htick(&st, &w, &v1, 0, c, &ev);
        w.v[TR_H_VEHGOD] = 0;
        r = v1;
        CHECK(tr_holds_reads(&st, &w, &r) == TR_Q_VEH, "H5: off in the car: the vehicle read, no exists read");
        n = htick(&st, &w, &v1, 0, c, &ev);
        m = x_off(TR_H_VEHGOD, HV1, HV1, 0, x);
        CHECK(calls_eq(c, n, x, m) && ev.changed && ev.undone && st.applied[TR_H_VEHGOD] == 0, "H5: off in the car: %s",
              g_why);
        CHECK(htick(&st, &w, &v1, 0, c, &ev) == 0 && tr_holds_reads(&st, &w, &v1) == 0, "H5: then nothing at all");
    }
    /* H6: a native missing: no call, applied stays 0; the hold starts when the bit appears */
    for (int h = 0; h < TR_H_COUNT; h++) {
        const uint64_t own = TR_HOLD_NEED[h] & ~TR_NEED_GATE;
        for (int k = 0; k < 64; k++) {
            if (!(own & TR_BIT(k)))
                continue;
            struct tr_hstate st;
            struct tr_hwant w;
            memset(&st, 0, sizeof(st)), memset(&w, 0, sizeof(w));
            struct tr_hctx cx = hcx(HP1, HV1);
            cx.bound = TR_ALL_BOUND & ~TR_BIT(k);
            w.v[h] = (uint8_t)(TR_HOLD_NVALS[h] - 1);
            int calls = 0, reads = 0;
            for (int t = 0; t < 100; t++) {
                reads += tr_holds_reads(&st, &w, &cx) != 0;
                calls += htick(&st, &w, &cx, ~0u, c, &ev);
            }
            CHECK(calls == 0 && reads == 0 && st.applied[h] == 0 && !ev.changed, "H6 %s without %s: nothing",
                  TR_HOLD_NAME[h], TR_NATIVES[k].name);
            cx.bound = TR_ALL_BOUND;
            const int n = htick(&st, &w, &cx, 0, c, &ev), m = x_on(h, TR_HOLD_NVALS[h] - 1, &cx, x);
            CHECK(calls_eq(c, n, x, m) && ev.changed == (1u << h), "H6 %s: starts when %s is there: %s", TR_HOLD_NAME[h],
                  TR_NATIVES[k].name, g_why);
        }
    }
    /* H7: Never wanted remembers the maximum it found (1..6, else 5), puts it back; sets level 0 when switched on, later only
     * over a level above 0 */
    {
        static const int32_t found[8] = {0, 9, -1, 3, 1, 6, 7, 5}, kept[8] = {5, 5, 5, 3, 1, 6, 5, 5};
        for (int i = 0; i < 8; i++) {
            struct tr_hstate st;
            struct tr_hwant w;
            memset(&st, 0, sizeof(st)), memset(&w, 0, sizeof(w));
            struct tr_hctx cx = hcx(HP1, NULL), r;
            cx.max_wanted_now = found[i], cx.wanted = i & 1 ? 0 : 3;
            w.v[TR_H_NOWANTED] = 1;
            r = cx, r.in_veh = -1;
            CHECK(tr_holds_reads(&st, &w, &r) == (TR_Q_WANTED | TR_Q_MAXWANTED), "H7: the edge reads both levels");
            int n = htick(&st, &w, &cx, 0, c, &ev), m = x_on(TR_H_NOWANTED, 1, &cx, x);
            CHECK(calls_eq(c, n, x, m) && st.max_wanted == kept[i], "H7: found %d, keeps %d (kept %d): %s", found[i],
                  kept[i], st.max_wanted, g_why);
            cx.max_wanted_now = 2; /* a later read does not replace it */
            htick_to(&st, TR_HOLD_PHASE(TR_H_NOWANTED) + 32, &w, &cx);
            r = cx, r.in_veh = -1;
            CHECK(tr_holds_reads(&st, &w, &r) == TR_Q_WANTED, "H7: its phase reads the level only");
            n = htick(&st, &w, &cx, 0, c, &ev);
            g_due = 1, m = x_on(TR_H_NOWANTED, 1, &cx, x), g_due = 0;
            CHECK(m == (i & 1 ? 1 : 3) && calls_eq(c, n, x, m) && st.max_wanted == kept[i], "H7: its phase: %s", g_why);
            w.v[TR_H_NOWANTED] = 0;
            n = htick(&st, &w, &cx, 0, c, &ev);
            m = x_off(TR_H_NOWANTED, HP1, NULL, kept[i], x);
            CHECK(calls_eq(c, n, x, m) && st.max_wanted == 0, "H7: off puts %d back: %s", kept[i], g_why);
        }
    }
    /* H8: the worst tick, and a buffer one call too small */
    {
        struct tr_hstate st, keep;
        struct tr_hwant w;
        memset(&st, 0, sizeof(st)), memset(&w, 0, sizeof(w));
        const struct tr_hctx a = hcx(HP1, HV1), b = hcx(HP2, HV2);
        for (int h = 0; h < TR_H_COUNT; h++)
            w.v[h] = (uint8_t)(TR_HOLD_NVALS[h] - 1);
        w.v[TR_H_NOWANTED] = w.v[TR_H_STAMINA] = 0;
        htick(&st, &w, &a, 0, c, NULL);
        htick_to(&st, 40, &w, &a);
        w.v[TR_H_NOWANTED] = w.v[TR_H_STAMINA] = 1;
        struct tr_hctx r = b;
        r.in_veh = -1;
        const uint32_t q1 = tr_holds_reads(&st, &w, &r);
        const uint32_t q = tr_holds_reads(&st, &w, &b);
        CHECK((q1 & TR_Q_VEH) && !(q1 & TR_Q_OLD_VEH) && !(q1 & TR_Q_OLD_VSPD) && (q & TR_Q_OLD_VEH) &&
                  (q & TR_Q_OLD_VSPD) && (q & TR_Q_STAMINA) && (q & TR_Q_MAXWANTED) && (q & TR_Q_OLD_PED(TR_H_INVIS)) &&
                  (q & TR_Q_OLD_PED(TR_H_IGNORED)) && (q & TR_Q_OLD_PED(TR_H_NORAGDOLL)),
              "H8: the worst tick's reads (%#x, %#x)", q1, q);
        keep = st;
        int n = tr_holds_plan(&st, &w, &b, q, c, TR_HOLD_CALLS_MAX, &ev);
        CHECK(n == 36 && n <= TR_HOLD_CALLS_MAX, "H8: the worst tick plans 36 calls, at most %d (%d)", TR_HOLD_CALLS_MAX, n);
        st = keep;
        n = tr_holds_plan(&st, &w, &b, q, c, 35, &ev);
        CHECK(n == -1 && !memcmp(&st, &keep, sizeof(st)) && !ev.changed && !ev.moved,
              "H8: one call short of room: -1, nothing changed, nothing reported");
        n = tr_holds_plan(&st, &w, &b, q, c, 36, &ev);
        CHECK(n == 36 && memcmp(&st, &keep, sizeof(st)), "H8: room for exactly 36: planned");
        st = keep;
        CHECK(tr_holds_plan(&st, &w, &b, q, c, 0, &ev) == -1 && !memcmp(&st, &keep, sizeof(st)), "H8: no room: -1");
    }
    /* H9: Traffic / Pedestrians at GAME call nothing, on or off; NONE's float cells are exactly 0 */
    for (int h = TR_H_TRAFFIC; h <= TR_H_PEDS; h++) {
        struct tr_hstate st;
        struct tr_hwant w;
        memset(&st, 0, sizeof(st)), memset(&w, 0, sizeof(w));
        const struct tr_hctx cx = hcx(HP1, NULL);
        int calls = 0;
        for (int t = 0; t < 100; t++)
            calls += htick(&st, &w, &cx, 0, c, NULL);
        w.v[h] = 1;
        const int n = htick(&st, &w, &cx, 0, c, NULL);
        CHECK(n == 3 && c[0].a[0] == 0 && c[1].a[0] == 0 && c[2].a[0] == 0 && c[0].argc == 1, "H9 %s NONE: 0.0 exactly",
              TR_HOLD_NAME[h]);
        w.v[h] = 0;
        calls += htick(&st, &w, &cx, 0, c, NULL);
        CHECK(calls == 0, "H9 %s GAME: nothing called, not even on the way back", TR_HOLD_NAME[h]);
    }
    /* H10: the reads: stamina only on its edge and phase, the vehicle only with a vehicle hold, nothing without a ped */
    {
        struct tr_hstate st;
        struct tr_hwant w;
        memset(&st, 0, sizeof(st)), memset(&w, 0, sizeof(w));
        struct tr_hctx cx = hcx(HP1, NULL);
        cx.in_veh = -1;
        w.v[TR_H_STAMINA] = 1;
        CHECK(tr_holds_reads(&st, &w, &cx) == TR_Q_STAMINA, "H10: stamina on its edge");
        htick(&st, &w, &cx, 0, c, NULL);
        int asked = 0, wrong = 0;
        for (int t = 0; t < 64; t++) {
            const uint32_t q = tr_holds_reads(&st, &w, &cx);
            asked += q == TR_Q_STAMINA;
            wrong += q != 0 && (q != TR_Q_STAMINA || st.tick % 32u != TR_HOLD_PHASE(TR_H_STAMINA));
            htick(&st, &w, &cx, 0, c, NULL);
        }
        CHECK(asked == 2 && !wrong, "H10: stamina read on its phase only (%d, %d)", asked, wrong);
        const struct tr_hctx none = hcx((const uint64_t[2]){0, 0}, HV1);
        w.v[TR_H_VEHGOD] = 1, w.v[TR_H_NOWANTED] = 1;
        CHECK(tr_holds_reads(&st, &w, &none) == 0, "H10: no ped, no read");
        struct tr_hstate keep = st;
        CHECK(tr_holds_plan(&st, &w, &none, ~0u, c, TR_HOLD_CALLS_MAX, &ev) == 0 && !memcmp(&st, &keep, sizeof(st)) &&
                  !ev.changed,
              "H10 (rule 4): no ped, no call, nothing changed");
    }
    /* H11: after a reset (the worker's, through g_tr_hreset) an on want is a fresh edge */
    {
        struct tr_hstate st;
        struct tr_hwant w;
        memset(&st, 0, sizeof(st)), memset(&w, 0, sizeof(w));
        const struct tr_hctx cx = hcx(HP1, HV1);
        w.v[TR_H_GOD] = 1, w.v[TR_H_NOWANTED] = 1, w.v[TR_H_VEHGOD] = 1;
        htick(&st, &w, &cx, 0, c, NULL);
        htick_to(&st, 9, &w, &cx);
        CHECK(htick(&st, &w, &cx, 0, c, NULL) == 0, "H11: quiet before the reset");
        memset(&st, 0, sizeof(st));
        st.tick = 9;
        const int n = htick(&st, &w, &cx, 0, c, &ev);
        int m = x_on(TR_H_GOD, 1, &cx, x);
        m += x_on(TR_H_NOWANTED, 1, &cx, x + m);
        m += x_on(TR_H_VEHGOD, 1, &cx, x + m);
        CHECK(calls_eq(c, n, x, m) && ev.changed == ((1u << TR_H_GOD) | (1u << TR_H_NOWANTED) | (1u << TR_H_VEHGOD)) &&
                  st.max_wanted == 4,
              "H11: written again as a fresh edge: %s", g_why);
    }
    /* H12 (T10, 2.8): Super jump - on foot and jumping, the first 8 ticks of a jump while going up: SET_ENTITY_VELOCITY
     * (ped, x | y << 32, 9.0); the reads: the vehicle and the jump first, the speed only when it can push */
    {
        struct tr_hstate st;
        struct tr_hwant w;
        memset(&st, 0, sizeof(st)), memset(&w, 0, sizeof(w));
        w.v[TR_H_JUMP] = 1;
        struct tr_hctx cx = hcx(HP1, NULL), r;
        r = cx, r.in_veh = -1, r.jumping = -1;
        CHECK(tr_holds_reads(&st, &w, &r) == (TR_Q_VEH | TR_Q_JUMPING), "H12: first the vehicle and the jump");
        cx.jumping = 0;
        CHECK(tr_holds_reads(&st, &w, &cx) == 0 && htick(&st, &w, &cx, 0, c, &ev) == 0 && ev.changed == 1u << TR_H_JUMP,
              "H12: on foot, not jumping: no speed read, no call, the edge reported");
        cx.jumping = 1;
        CHECK(tr_holds_reads(&st, &w, &cx) == TR_Q_SPEED, "H12: jumping: the speed is read");
        cx.vel_ok = 1, cx.vel[0] = 1.5f, cx.vel[1] = -2.0f, cx.vel[2] = 3.0f;
        struct xc xj;
        memset(&xj, 0, sizeof(xj));
        xj.n = TR_N_SET_ENTITY_VELOCITY, xj.k = 4, xj.a[0] = HP1[0], xj.a[1] = HP1[1];
        xj.a[2] = tf(1.5f) | (uint64_t)tf(-2.0f) << 32, xj.a[3] = tf(9.0f);
        int pushed = 0, bad = 0;
        for (int t = 0; t < 12; t++) {
            const uint32_t q = tr_holds_reads(&st, &w, &cx);
            struct tr_hctx k = cx;
            k.vel_ok = (q & TR_Q_SPEED) != 0; /* the tick reads the speed only when asked */
            const int n = htick(&st, &w, &k, 0, c, &ev);
            pushed += n;
            bad += n != (t < 8) || (n && !calls_eq(c, n, &xj, 1)) || (t < 8) != ((q & TR_Q_SPEED) != 0);
        }
        CHECK(pushed == 8 && !bad && st.jump_ticks == 12, "H12: 8 pushes, then none for the rest of the jump (%d, %d)",
              pushed, bad);
        cx.jumping = 0;
        CHECK(htick(&st, &w, &cx, 0, c, &ev) == 0 && st.jump_ticks == 0, "H12: landed: the count starts again");
        cx.jumping = 1, cx.vel[2] = -0.5f;
        CHECK(htick(&st, &w, &cx, 0, c, &ev) == 0 && st.jump_ticks == 1, "H12: going down: no push, the tick counts");
        cx.vel[2] = 3.0f, cx.vel_ok = 0;
        CHECK(htick(&st, &w, &cx, 0, c, &ev) == 0, "H12: the speed not read: no push");
        struct tr_hctx in = hcx(HP1, HV1);
        in.jumping = 1, in.vel_ok = 1, in.vel[2] = 3.0f;
        CHECK(tr_holds_reads(&st, &w, &in) == 0 && htick(&st, &w, &in, 0, c, &ev) == 0 && st.jump_ticks == 0,
              "H12: in a vehicle: no read, no push");
        cx.vel_ok = 1, cx.jumping = 1;
        w.v[TR_H_JUMP] = 0;
        CHECK(htick(&st, &w, &cx, 0, c, &ev) == 0 && ev.changed == 1u << TR_H_JUMP && st.jump_ticks == 0 &&
                  tr_holds_reads(&st, &w, &cx) == 0,
              "H12: off: no off call, no read");
        CHECK(TR_JUMP_TICKS == 8 && TR_JUMP_VZ == 9.0f && TR_NATIVES[TR_N_SET_ENTITY_VELOCITY].argc == 4 &&
                  TR_NATIVES[TR_N_GET_ENTITY_SPEED_VECTOR].retc == 2,
              "H12: 2.8's numbers and cells");
    }
    /* H13 (T16): Top speed - written once a vehicle and once a value, 0 back to a car left (there) or nothing (gone) */
    {
        struct tr_hstate st;
        struct tr_hwant w;
        memset(&st, 0, sizeof(st)), memset(&w, 0, sizeof(w));
        const struct tr_hctx foot = hcx(HP1, NULL), v1 = hcx(HP1, HV1), v2 = hcx(HP1, HV2), v3 = hcx(HP1, HV3);
        struct tr_hctx r = foot;
        r.in_veh = -1;
        w.v[TR_H_TOPSPEED] = 2;
        CHECK(tr_holds_reads(&st, &w, &r) == TR_Q_VEH, "H13: the vehicle read when Top speed is on");
        int n = htick(&st, &w, &foot, 0, c, &ev);
        CHECK(n == 0 && ev.changed == 1u << TR_H_TOPSPEED && st.applied[TR_H_TOPSPEED] == 2 && !tr_ent_set(st.on_vspd),
              "H13: +50%% on foot: nothing to call yet, the change reported");
        n = htick(&st, &w, &v1, 0, c, &ev);
        int m = x_on(TR_H_TOPSPEED, 2, &v1, x);
        CHECK(calls_eq(c, n, x, m) && tr_ent_eq(st.on_vspd, HV1) && c[0].a[2] == tf(50.0f), "H13: enter: 50 once: %s",
              g_why);
        int calls = 0;
        for (int t = 0; t < 100; t++)
            calls += htick(&st, &w, &v1, 0, c, &ev);
        CHECK(calls == 0, "H13: then never again in that car (%d calls in 100 ticks)", calls);
        w.v[TR_H_TOPSPEED] = 3;
        n = htick(&st, &w, &v1, 0, c, &ev);
        m = x_on(TR_H_TOPSPEED, 3, &v1, x);
        CHECK(calls_eq(c, n, x, m) && ev.changed && !ev.undone && !ev.moved, "H13: +100%% in the same car: 100, no 0 first: %s",
              g_why);
        r = v2;
        CHECK(tr_holds_reads(&st, &w, &r) == (TR_Q_VEH | TR_Q_OLD_VSPD), "H13: another car: ask whether the old exists");
        n = htick(&st, &w, &v2, TR_Q_OLD_VSPD, c, &ev);
        m = x_off(TR_H_TOPSPEED, HP1, HV1, 0, x);
        m += x_on(TR_H_TOPSPEED, 3, &v2, x + m);
        CHECK(calls_eq(c, n, x, m) && ev.moved && ev.undone && tr_ent_eq(st.on_vspd, HV2),
              "H13: another car, the old one there: 0 to it, 100 to the new: %s", g_why);
        n = htick(&st, &w, &v3, 0, c, &ev);
        m = x_on(TR_H_TOPSPEED, 3, &v3, x);
        CHECK(calls_eq(c, n, x, m) && ev.moved && ev.gone && !ev.undone, "H13: another car, the old one gone: %s", g_why);
        n = htick(&st, &w, &foot, TR_Q_OLD_VSPD, c, &ev);
        m = x_off(TR_H_TOPSPEED, HP1, HV3, 0, x);
        CHECK(calls_eq(c, n, x, m) && ev.undone && !ev.changed && !tr_ent_set(st.on_vspd) && st.applied[TR_H_TOPSPEED] == 3,
              "H13: leave the car: back to 0, the hold stays on: %s", g_why);
        htick(&st, &w, &v1, 0, c, &ev);
        w.v[TR_H_TOPSPEED] = 0;
        n = htick(&st, &w, &v1, 0, c, &ev);
        m = x_off(TR_H_TOPSPEED, HP1, HV1, 0, x);
        CHECK(calls_eq(c, n, x, m) && ev.changed && ev.undone && !tr_ent_set(st.on_vspd), "H13: GAME in the car: 0: %s",
              g_why);
        CHECK(htick(&st, &w, &v1, 0, c, &ev) == 0 && tr_holds_reads(&st, &w, &v1) == 0, "H13: then nothing at all");
        CHECK(TR_HOLD_TOPSPEED_PCT[0] == 0.0f && TR_HOLD_TOPSPEED_PCT[3] == 100.0f &&
                  TR_NATIVES[TR_N_MODIFY_VEHICLE_TOP_SPEED].argc == 3,
              "H13: the percents (0 is the car's own), its cells (vehicle, float)");
    }
    /* H0: 200 000 ticks of random wants, peds, vehicles, missing natives and resets: never more than the buffer, every
     * call's cells as the table says, no call without its natives, every entity call aimed at a ped or car of this
     * tick or one remembered */
    {
        struct tr_hstate st;
        struct tr_hwant w;
        memset(&st, 0, sizeof(st)), memset(&w, 0, sizeof(w));
        uint32_t worst = 0;
        int bad_n = 0, bad_cells = 0, bad_need = 0, bad_ent = 0, bad_inv = 0;
        const uint64_t *peds[3] = {HP1, HP2, NULL}, *vehs[5] = {NULL, HV1, HV2, HV3, HV4};
        uint64_t need_all = 0;
        for (int h = 0; h < TR_H_COUNT; h++)
            need_all |= TR_HOLD_NEED[h];
        for (int t = 0; t < 200000; t++) {
            if (RND() % 16 == 0) {
                const unsigned h = RND() % TR_H_COUNT;
                w.v[h] = (uint8_t)(RND() % 7); /* out of range sometimes */
            }
            const unsigned pi = RND() % 64 == 0 ? 2 : RND() % 50 == 0 ? 1 - (t & 1) : (unsigned)((t >> 9) & 1);
            const uint64_t zero[2] = {0, 0};
            struct tr_hctx cx = hcx(peds[pi] ? peds[pi] : zero, vehs[(t >> 7) % 5]);
            if (RND() % 40 == 0)
                cx.bound = TR_ALL_BOUND & ~TR_BIT(RND() % TR_N_COUNT);
            cx.wanted = (int32_t)(RND() % 3), cx.max_wanted_now = (int32_t)(RND() % 9) - 1;
            cx.max_stamina = RND() % 5 == 0 ? 0.0f : 80.0f;
            cx.jumping = (int)(RND() % 3) - 1, cx.vel_ok = (int)(RND() % 2);
            cx.vel[0] = 1.0f, cx.vel[1] = 2.0f, cx.vel[2] = (float)((int)(RND() % 5) - 2);
            if (RND() % 5000 == 0)
                memset(&st, 0, sizeof(st));
            struct tr_hctx r = cx;
            r.in_veh = -1;
            const uint32_t q = tr_holds_reads(&st, &w, &r) | tr_holds_reads(&st, &w, &cx);
            const uint32_t ex = q & (RND() | (uint32_t)RND() << 16); /* every old ped's bit, up to hold 15 */
            const struct tr_hstate before = st;
            const int n = htick(&st, &w, &cx, ex, c, &ev);
            if (n < 0 || n > TR_HOLD_CALLS_MAX) {
                bad_n++;
                continue;
            }
            if ((uint32_t)n > worst)
                worst = (uint32_t)n;
            for (int i = 0; i < n; i++) {
                const int k = c[i].n;
                bad_cells += k >= TR_N_COUNT || c[i].argc != TR_NATIVES[k].argc;
                for (int j = c[i].argc; j < 8; j++)
                    bad_cells += c[i].a[j] != 0;
                bad_need += !(need_all & TR_BIT(k)) || !(cx.bound & TR_BIT(k));
                if (c[i].argc == 4) /* Super jump's SET_ENTITY_VELOCITY: this tick's ped, on foot, going up */
                    bad_ent += !tr_ent_eq(c[i].a, cx.ped) || cx.in_veh > 0 || cx.jumping <= 0 || !cx.vel_ok ||
                               cx.vel[2] <= 0.0f || c[i].a[3] != tf(9.0f);
                if (c[i].argc == 3) { /* (entity, value): a ped or a car of this tick, or one this state remembered */
                    const uint64_t *e = c[i].a;
                    int ok = tr_ent_eq(e, cx.ped) || (cx.in_veh > 0 && tr_ent_eq(e, cx.veh)) ||
                             tr_ent_eq(e, before.on_veh) || tr_ent_eq(e, before.on_vspd);
                    for (int h = 0; h < TR_H_COUNT; h++)
                        ok |= tr_ent_eq(e, before.on_ped[h]);
                    bad_ent += !ok || !tr_ent_set(e);
                }
            }
            if (!tr_ent_set(cx.ped))
                bad_n += n != 0 || memcmp(&before.applied, &st.applied, sizeof(st.applied));
            if (tr_ent_set(cx.ped) && tr_hold_has(&cx, TR_H_VEHGOD)) /* the hold ran this tick */
                bad_inv += tr_ent_set(st.on_veh) && (st.applied[TR_H_VEHGOD] != 1 || !tr_ent_eq(st.on_veh, cx.veh));
            if (tr_ent_set(cx.ped) && tr_hold_has(&cx, TR_H_TOPSPEED)) /* T16: remembered only while on, in that car */
                bad_inv += tr_ent_set(st.on_vspd) && (!st.applied[TR_H_TOPSPEED] || !tr_ent_eq(st.on_vspd, cx.veh));
            for (int h = 0; h < TR_H_COUNT; h++)
                bad_inv += st.applied[h] >= TR_HOLD_NVALS[h];
        }
        CHECK(!bad_n && !bad_cells && !bad_need && !bad_ent && !bad_inv && worst <= TR_HOLD_CALLS_MAX,
              "H0: 200000 random ticks (count %d, cells %d, needs %d, entities %d, state %d, most calls %u)", bad_n,
              bad_cells, bad_need, bad_ent, bad_inv, worst);
    }
}

/* A (THIET-KE-TRAINER2.md 5): the actions' planned calls, exactly; every call they plan is in their need mask */
static void xcells(struct xc *x, int n, int k, const uint64_t *cells) {
    x->n = n, x->k = k;
    memset(x->a, 0, sizeof(x->a));
    for (int i = 0; i < k && i < 8; i++)
        x->a[i] = cells[i];
}
static int in_need(const struct tr_call *c, int n, uint64_t need) {
    for (int i = 0; i < n; i++)
        if (!(need & TR_BIT(c[i].n)))
            return 0;
    return 1;
}
static void test_actions(void) {
    static const uint64_t Z[2] = {0, 0};
    struct tr_call c[40];
    struct xc x[40];
    int n;
    /* Heal: SET_ENTITY_HEALTH(ped, max, 0 0, 0, 0) - 7 cells; nothing for max <= 0 or a dead ped */
    {
        const uint64_t cells[7] = {HP1[0], HP1[1], 200, 0, 0, 0, 0};
        xcells(&x[0], TR_N_SET_ENTITY_HEALTH, 7, cells);
        memset(c, 0xAB, sizeof(c));
        n = tr_plan_heal(HP1, 200, 137, c, 40);
        CHECK(calls_eq(c, n, x, 1) && in_need(c, n, TR_NEED_HEAL), "A heal 137 of 200: %s", g_why);
        CHECK(TR_NATIVES[TR_N_SET_ENTITY_HEALTH].argc == 7, "A heal: SET_ENTITY_HEALTH has 7 cells");
        n = tr_plan_heal(HP1, 200, 200, c, 40);
        CHECK(calls_eq(c, n, x, 1), "A heal at full health still writes it: %s", g_why);
        const int32_t bad[4][2] = {{0, 100}, {-1, 100}, {200, 0}, {0, 0}};
        for (int i = 0; i < 4; i++)
            CHECK(tr_plan_heal(HP1, bad[i][0], bad[i][1], c, 40) == 0, "A heal: max %d health %d plans nothing", bad[i][0],
                  bad[i][1]);
        CHECK(tr_plan_heal(Z, 200, 100, c, 40) == 0, "A heal: no ped, no call");
        CHECK(tr_plan_heal(HP1, 200, 100, c, 0) == -1, "A heal: cap 0 -> -1");
        CHECK((TR_NEED_HEAL & TR_BIT(TR_N_GET_ENTITY_MAX_HEALTH)) && (TR_NEED_HEAL & TR_BIT(TR_N_GET_ENTITY_HEALTH)),
              "A heal: its two reads are in its need mask");
    }
    /* Wanted level: CLEAR_PLAYER_WANTED_LEVEL(ped), then VI_RAISE_PLAYER_WANTED_LEVEL(ped, n), for 0 too */
    for (int w = -2; w <= TR_WANTED_MAX + 2; w++) {
        memset(c, 0xAB, sizeof(c));
        n = tr_plan_wanted(HP2, w, c, 40);
        if (w < 0 || w > TR_WANTED_MAX) {
            CHECK(n == 0, "A wanted %d: out of 0..5, nothing (%d)", w, n);
            continue;
        }
        int m = 0;
        xset(&x[m++], TR_N_CLEAR_PLAYER_WANTED_LEVEL, 2, HP2[0], HP2[1], 0);
        xset(&x[m++], TR_N_RAISE_PLAYER_WANTED_LEVEL, 3, HP2[0], HP2[1], (uint64_t)w);
        CHECK(calls_eq(c, n, x, m) && in_need(c, n, TR_NEED_WANTED), "A wanted %d: %s", w, g_why);
    }
    CHECK(tr_plan_wanted(Z, 3, c, 40) == 0, "A wanted: no ped, no call");
    CHECK(tr_plan_wanted(HP1, 3, c, 1) == -1 && tr_plan_wanted(HP1, 0, c, 1) == -1, "A wanted: cap 1 -> -1");
    CHECK(TR_NEED_WANTED & TR_BIT(TR_N_GET_PLAYER_WANTED_LEVEL), "A wanted: its read back is in its need mask");
    /* Refill: 17 x SET_PED_AMMO_BY_TYPE(ped, type, 9999, 0), the types of 2.5 in order */
    {
        for (int i = 0; i < TR_NAMMO; i++) {
            const uint64_t cells[5] = {HP1[0], HP1[1], TR_AMMO_TYPES[i], 9999, 0};
            xcells(&x[i], TR_N_SET_PED_AMMO_BY_TYPE, 5, cells);
        }
        memset(c, 0xAB, sizeof(c));
        n = tr_plan_refill(HP1, c, 40);
        CHECK(n == 17 && calls_eq(c, n, x, TR_NAMMO) && in_need(c, n, TR_NEED_REFILL), "A refill: %s", g_why);
        CHECK(tr_plan_refill(Z, c, 40) == 0, "A refill: no ped, no call");
        CHECK(tr_plan_refill(HP1, c, 16) == -1 && tr_plan_refill(HP1, c, 17) == 17, "A refill: cap 16 -> -1, 17 fits");
        CHECK(TR_AMMO_TYPES[0] == 0x743D4F54u && TR_AMMO_TYPES[16] == 0x9AAA64ACu, "A refill: the first and last types");
    }
    /* Repair: SET_VEHICLE_FIXED(veh), the engine, body and petrol tank healths to 1.0f (bits 0x3F800000) */
    {
        int m = 0;
        xset(&x[m++], TR_N_SET_VEHICLE_FIXED, 2, HV1[0], HV1[1], 0);
        xset(&x[m++], TR_N_SET_VEHICLE_ENGINE_HEALTH, 3, HV1[0], HV1[1], 0x3F800000u);
        xset(&x[m++], TR_N_SET_VEHICLE_BODY_HEALTH, 3, HV1[0], HV1[1], 0x3F800000u);
        xset(&x[m++], TR_N_SET_VEHICLE_PETROL_TANK_HEALTH, 3, HV1[0], HV1[1], 0x3F800000u);
        memset(c, 0xAB, sizeof(c));
        n = tr_plan_repair(HV1, c, 40);
        CHECK(calls_eq(c, n, x, m) && in_need(c, n, TR_NEED_REPAIR), "A repair: %s", g_why);
        CHECK(tr_plan_repair(Z, c, 40) == 0, "A repair: on foot (no vehicle), no call");
        CHECK(tr_plan_repair(HV1, c, 3) == -1, "A repair: cap 3 -> -1");
    }
    /* Flip upright: SET_VEHICLE_ON_GROUND_PROPERLY(veh, 1, 0, 0) - 5 cells */
    {
        const uint64_t cells[5] = {HV2[0], HV2[1], 1, 0, 0};
        xcells(&x[0], TR_N_SET_VEHICLE_ON_GROUND_PROPERLY, 5, cells);
        memset(c, 0xAB, sizeof(c));
        n = tr_plan_flip(HV2, c, 40);
        CHECK(calls_eq(c, n, x, 1) && in_need(c, n, TR_NEED_FLIP), "A flip: %s", g_why);
        CHECK(tr_plan_flip(Z, c, 40) == 0 && tr_plan_flip(HV2, c, 0) == -1, "A flip: on foot nothing, cap 0 -> -1");
        CHECK(TR_NATIVES[TR_N_SET_VEHICLE_ON_GROUND_PROPERLY].retc == 1, "A flip: it returns a BOOL");
    }
    /* Weapon set (T12): (ped, the set, joaat("loadout")) for the three named sets only */
    {
        CHECK(TR_NWSET == 3 && TR_WSET_LOADOUT == tr_joaat("loadout"), "A weapon set: 3 sets, the scripts' LoadOut");
        for (int k = 0; k < TR_NWSET; k++) {
            CHECK(TR_WSETS[k].hash == tr_joaat(TR_WSETS[k].name), "A weapon set %s: the joaat of its name",
                  TR_WSETS[k].name);
            int caps = strlen(TR_WSETS[k].pill) <= 14;
            for (const char *ch = TR_WSETS[k].pill; *ch; ch++)
                caps &= (*ch >= 'A' && *ch <= 'Z') || *ch == ' ' || *ch == '&';
            CHECK(caps, "A weapon set %s: its pill in the pill font", TR_WSETS[k].pill);
            memset(c, 0xAB, sizeof(c));
            const int n = tr_plan_wset(HP1, k, c, 40);
            memset(x, 0, sizeof(struct xc));
            x[0].n = TR_N_GIVE_WEAPON_COLLECTION, x[0].k = 4;
            x[0].a[0] = HP1[0], x[0].a[1] = HP1[1], x[0].a[2] = TR_WSETS[k].hash, x[0].a[3] = 0x066532DDu;
            CHECK(calls_eq(c, n, x, 1) && in_need(c, n, TR_NEED_WSET), "A weapon set %s: %s", TR_WSETS[k].name, g_why);
        }
        CHECK(TR_WSETS[0].hash == 0xAFEF2A99u && TR_WSETS[1].hash == 0x3B8F078Au && TR_WSETS[2].hash == 0x9D5558E1u,
              "A weapon set: the design's loadout_default, MELEE, fists_or_knife");
        CHECK(tr_plan_wset(HP1, -1, c, 40) == 0 && tr_plan_wset(HP1, TR_NWSET, c, 40) == 0 && tr_plan_wset(Z, 0, c, 40) == 0 &&
                  tr_plan_wset(HP1, 0, c, 0) == -1,
              "A weapon set: not a set or no ped: nothing; cap 0 -> -1");
    }
    /* Wash (T18): SET_VEHICLE_DIRT_LEVEL(veh, 0.0f) */
    {
        xset(&x[0], TR_N_SET_VEHICLE_DIRT_LEVEL, 3, HV3[0], HV3[1], 0);
        memset(c, 0xAB, sizeof(c));
        n = tr_plan_wash(HV3, c, 40);
        CHECK(calls_eq(c, n, x, 1) && in_need(c, n, TR_NEED_WASH), "A wash: %s", g_why);
        CHECK(tr_plan_wash(Z, c, 40) == 0 && tr_plan_wash(HV3, c, 0) == -1, "A wash: on foot nothing, cap 0 -> -1");
    }
    /* the vehicle read every vehicle action does first is in their need masks */
    CHECK((TR_NEED_REPAIR & TR_NEED_VEH) == TR_NEED_VEH && (TR_NEED_FLIP & TR_NEED_VEH) == TR_NEED_VEH &&
              (TR_NEED_WASH & TR_NEED_VEH) == TR_NEED_VEH,
          "A repair / flip / wash: IS_PED_IN_ANY_VEHICLE and GET_VEHICLE_PED_IS_USING in their masks");
    /* Places (T13): 16 (one pill each, MD_MAX_VALS), in the pill font, distinct, on the map, Menyoo's names kept */
    {
        CHECK(TR_NPLACE == 16 && sizeof(TR_PLACES) / sizeof(TR_PLACES[0]) == TR_NPLACE, "A places: 16");
        for (int k = 0; k < TR_NPLACE; k++) {
            const struct tr_place *pl = &TR_PLACES[k];
            int caps = pl->pill && strlen(pl->pill) >= 3 && strlen(pl->pill) <= 14;
            for (const char *ch = pl->pill; caps && *ch; ch++)
                caps &= (*ch >= 'A' && *ch <= 'Z') || (*ch >= '0' && *ch <= '9') || *ch == ' ' || *ch == '-';
            CHECK(caps, "A place %d \"%s\": its pill in the pill font, 3..14 characters", k, pl->pill);
            CHECK(pl->name && *pl->name && tr_num_ok(pl->x) && tr_num_ok(pl->y) && tr_num_ok(pl->z) &&
                      pl->x > -10000.f && pl->x < 2000.f && pl->y > -10000.f && pl->y < 10000.f && pl->z > 0.f &&
                      pl->z < 400.f,
                  "A place %s: on the map (%.2f %.2f %.2f)", pl->pill, (double)pl->x, (double)pl->y, (double)pl->z);
            for (int j = 0; j < k; j++)
                CHECK(strcmp(pl->pill, TR_PLACES[j].pill) && (pl->x != TR_PLACES[j].x || pl->y != TR_PLACES[j].y),
                      "A places %s and %s differ", TR_PLACES[j].pill, pl->pill);
        }
        CHECK(TR_PLACES[0].x == -2337.45f && TR_PLACES[0].y == -763.49f && TR_PLACES[11].z == 229.56f &&
                  !strcmp(TR_PLACES[12].name, "Port Gellhorn Int'l Raceway"),
              "A places: Menyoo DX12 v3.1.0's coordinates and names (spot checks)");
    }
}

/* S (THIET-KE-TRAINER2.md 5, T9): the vehicle list, its pick file, and tr_spawn_step through every path of 2.7 */
static uint64_t mm3_rotl(uint64_t x, int r) { return (x << r) | (x >> (64 - r)); }
static uint64_t mm3_fmix(uint64_t k) {
    k ^= k >> 33, k *= 0xff51afd7ed558ccdull, k ^= k >> 33, k *= 0xc4ceb9fe1a85ec53ull, k ^= k >> 33;
    return k;
}
/* MurmurHash3_x64_128 (seed 0), its first 64 bits: the test's own short copy of the public algorithm */
static uint64_t mm3_low64(const char *s) {
    const uint8_t *d = (const uint8_t *)s;
    const size_t n = strlen(s), nb = n / 16;
    const uint64_t c1 = 0x87c37b91114253d5ull, c2 = 0x4cf5ad432745937full;
    uint64_t h1 = 0, h2 = 0, k1, k2;
    for (size_t i = 0; i < nb; i++) {
        memcpy(&k1, d + 16 * i, 8), memcpy(&k2, d + 16 * i + 8, 8);
        k1 *= c1, k1 = mm3_rotl(k1, 31), k1 *= c2, h1 ^= k1;
        h1 = mm3_rotl(h1, 27), h1 += h2, h1 = h1 * 5 + 0x52dce729;
        k2 *= c2, k2 = mm3_rotl(k2, 33), k2 *= c1, h2 ^= k2;
        h2 = mm3_rotl(h2, 31), h2 += h1, h2 = h2 * 5 + 0x38495ab5;
    }
    const uint8_t *t = d + 16 * nb;
    const size_t r = n & 15;
    k1 = k2 = 0;
    for (size_t i = r; i > 8; i--)
        k2 ^= (uint64_t)t[i - 1] << (8 * (i - 9));
    if (r > 8)
        k2 *= c2, k2 = mm3_rotl(k2, 33), k2 *= c1, h2 ^= k2;
    for (size_t i = r < 8 ? r : 8; i > 0; i--)
        k1 ^= (uint64_t)t[i - 1] << (8 * (i - 1));
    if (r)
        k1 *= c1, k1 = mm3_rotl(k1, 31), k1 *= c2, h1 ^= k1;
    h1 ^= n, h2 ^= n, h1 += h2, h2 += h1, h1 = mm3_fmix(h1), h2 = mm3_fmix(h2), h1 += h2;
    return h1;
}
static void sp_in(struct tr_spawn_in *in, uint64_t now, int ok, int isv, int loaded, int in_veh, uint64_t go) {
    memset(in, 0, sizeof(*in));
    in->now = now, in->ok = ok, in->is_vehicle = isv, in->loaded = loaded, in->in_veh = in_veh, in->go = go;
}
static void test_spawn(void) {
    const uint64_t S = 1000000000ull; /* 1 s in ns */
    /* the list */
    CHECK(TR_NVEH == 16 && TR_NVEH <= 16, "S: 16 vehicles, the most a value row holds");
    for (int i = 0; i < TR_NVEH; i++) {
        const char *n = TR_VEHS[i].pill;
        const int want = !strcmp(n, "ENDURO") || !strcmp(n, "BMX") ? 4 : !strcmp(n, "MAVERICK") ? 16 : !strcmp(n, "DODO") ? 35 : 9;
        CHECK(TR_VEH_AHEAD[i] == want, "S T9c: %s brought %d m in front (wants %d: car 9, bike 4, helicopter 16, plane 35)",
              n, TR_VEH_AHEAD[i], want);
    }
    {
        double worst = 0;
        for (int i = -4000; i <= 4000; i++) {
            const float h = (float)i * 0.005f;
            float sn, cs;
            tr_sincos(h, &sn, &cs);
            const double e1 = fabs(sn - sin((double)h)), e2 = fabs(cs - cos((double)h));
            worst = e1 > worst ? e1 : worst, worst = e2 > worst ? e2 : worst;
        }
        float sn = 9, cs = 9;
        tr_sincos(NAN, &sn, &cs);
        CHECK(worst < 1e-5 && sn == 0.f && fabsf(cs - 1.f) < 1e-5f, "S T9c: tr_sincos within 1e-5 of the C library on [-20, 20] (%.2g), "
              "a NaN as 0", worst);
    }
    CHECK(mm3_low64("") == 0 && mm3_low64("hello") == 0xcbd8a7b341bd9b02ull &&
              mm3_low64("The quick brown fox jumps over the lazy dog") == 0xe34bbc7bbc071b6cull,
          "S: the test's MurmurHash3_x64_128 (seed 0) gives the published values");
    for (int i = 0; i < TR_NVEH; i++) {
        const struct tr_veh *v = &TR_VEHS[i];
        CHECK(v->pill && strlen(v->pill) >= 3 && strlen(v->pill) <= 14, "S %d: its pill within 14 characters", i);
        int caps = 1, lower = 1;
        for (const char *c = v->pill; *c; c++)
            caps &= (*c >= 'A' && *c <= 'Z') || (*c >= '0' && *c <= '9') || *c == ' ';
        for (const char *c = v->name; *c; c++)
            lower &= (*c >= 'a' && *c <= 'z') || (*c >= '0' && *c <= '9');
        CHECK(caps, "S %s: the pill only has the pill font's capitals, digits and spaces", v->pill);
        CHECK(lower && strlen(v->name) >= 3 && strlen(v->name) <= 31, "S %s: its model name in lower case", v->name);
        CHECK(v->key == mm3_low64(v->name), "S %s: the key is MurmurHash3's low 64 bits of the name (%#llx, %#llx)", v->name,
              (unsigned long long)v->key, (unsigned long long)mm3_low64(v->name));
        CHECK(v->key > TR_SPAWN_DONE, "S %s: the key is not one of the word's markers", v->name);
        CHECK(tr_veh_parse(v->name) == i, "S %s: the pick file names it", v->name);
        for (int j = 0; j < i; j++)
            CHECK(strcmp(v->pill, TR_VEHS[j].pill) && strcmp(v->name, TR_VEHS[j].name) && v->key != TR_VEHS[j].key,
                  "S: %s and %s differ", TR_VEHS[j].name, v->name);
    }
    CHECK(TR_VEHS[0].key == 0x4892BE1F9E76DE37ull && TR_VEHS[15].key == 0xAFBE251620DAF34Dull &&
              !strcmp(TR_VEHS[14].name, "maverick") && !strcmp(TR_VEHS[13].name, "bmx"),
          "S: the design's table (2.5)");
    /* the pick file */
    CHECK(tr_veh_parse("dodo\n") == 15 && tr_veh_parse("dodo\r\n") == 15 && tr_veh_parse("  maverick \t\n") == 14 &&
              tr_veh_parse("bmx\nbanshee\n") == 13,
          "S: the pick file: the first line, spaces, CR and LF dropped");
    CHECK(tr_veh_parse(NULL) == 0 && tr_veh_parse("") == 0 && tr_veh_parse("\n") == 0 && tr_veh_parse("DODO") == 0 &&
              tr_veh_parse("bmxx") == 0 && tr_veh_parse("bm") == 0 && tr_veh_parse("7") == 0 &&
              tr_veh_parse("dodoaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\n") == 0,
          "S: unknown, empty, over-long or upper case: the first entry");
    /* the state machine */
    struct tr_spawn sp;
    struct tr_spawn_in in;
    struct tr_spawn_out o;
    struct xc x;
    memset(&sp, 0, sizeof(sp));
    CHECK(tr_spawn_reads(&sp, 1) == 0, "S: idle, nothing read");
    sp_in(&in, 0, 1, 0, 0, -1, 0);
    tr_spawn_step(&sp, &in, &o);
    CHECK(o.n == 0 && o.ev == 0 && !o.publish && sp.st == TR_SP_IDLE, "S: idle, nothing done");
    CHECK(!tr_spawn_begin(&sp, -1) && !tr_spawn_begin(&sp, TR_NVEH) && sp.st == TR_SP_IDLE, "S: not an entry: refused");
    for (int keep = 0; keep < 2; keep++) {
        /* the happy path, on foot and riding */
        memset(&sp, 0, sizeof(sp));
        CHECK(tr_spawn_begin(&sp, 14) && sp.st == TR_SP_CHECK && sp.key == TR_VEHS[14].key, "S: a Cross starts it");
        const struct tr_spawn busy = sp;
        CHECK(!tr_spawn_begin(&sp, 3) && !memcmp(&sp, &busy, sizeof(sp)), "S: busy: a second Cross changes nothing");
        CHECK(tr_spawn_reads(&sp, 1) == TR_SPQ_ISVEH && tr_spawn_reads(&sp, 0) == 0, "S: CHECK reads IS_MODEL_A_VEHICLE");
        sp_in(&in, 10 * S, 1, 1, 0, -1, 0);
        tr_spawn_step(&sp, &in, &o);
        memset(&x, 0, sizeof(x));
        x.n = TR_N_REQUEST_MODEL, x.k = 2, x.a[0] = TR_VEHS[14].key, x.a[1] = 0;
        CHECK(calls_eq(o.c, o.n, &x, 1) && o.ev == TR_SPE_REQUESTED && sp.st == TR_SP_LOADING && !o.publish,
              "S: a vehicle: REQUEST_MODEL(key, 0): %s", g_why);
        CHECK(tr_spawn_reads(&sp, 1) == TR_SPQ_LOADED, "S: LOADING reads HAS_MODEL_LOADED");
        sp_in(&in, 15 * S, 1, 0, 0, -1, 0);
        tr_spawn_step(&sp, &in, &o);
        CHECK(o.n == 0 && o.ev == 0 && sp.st == TR_SP_LOADING, "S: not loaded at 5 s: waits");
        sp_in(&in, 10 * S + 1412000000ull, 1, 0, 1, keep, 0);
        tr_spawn_step(&sp, &in, &o);
        CHECK(o.n == 0 && o.publish && o.ev == TR_SPE_LOADED && o.ms == 1412 && sp.st == TR_SP_READY && sp.keep == keep,
              "S: loaded: handed over, keep %d, 1412 ms (%u)", keep, o.ms);
        CHECK(tr_spawn_reads(&sp, 1) == 0, "S: READY reads nothing");
        sp_in(&in, 12 * S, 1, 0, 0, -1, sp.key);
        tr_spawn_step(&sp, &in, &o);
        CHECK(o.n == 0 && !o.ev && !o.retract && sp.st == TR_SP_READY, "S: handed over, not taken yet: waits");
        sp_in(&in, 20 * S, keep, 0, 0, -1, TR_SPAWN_TAKEN);
        tr_spawn_step(&sp, &in, &o);
        CHECK(o.n == 0 && !o.ev && !o.retract && sp.st == TR_SP_READY, "S: taken: no time limit while the call runs");
        sp_in(&in, 21 * S, 1, 0, 0, -1, TR_SPAWN_DONE);
        tr_spawn_step(&sp, &in, &o);
        x.n = TR_N_SET_MODEL_AS_NO_LONGER_NEEDED, x.k = 1, x.a[1] = 0;
        CHECK(calls_eq(o.c, o.n, &x, 1) && o.clear && o.ev == TR_SPE_DONE && sp.st == TR_SP_IDLE,
              "S: done: released, the word cleared: %s", g_why);
    }
    /* T9b: with the ground natives bound, DONE goes on to GROUND. Path 0: found at once -> on the ground, again
     * 0.5 s later, idle. 1: never found -> NOTFOUND after 3 s. 2: a fade -> NOTFOUND at once. 3: found once, then
     * gone (the player got in) -> idle after 3 s without a second event. */
    for (int path = 0; path < 6; path++) {
        memset(&sp, 0, sizeof(sp));
        tr_spawn_begin(&sp, 6);
        sp_in(&in, 0, 1, 1, 0, -1, 0);
        tr_spawn_step(&sp, &in, &o);
        /* 4: on foot with where the player stood read; 5: riding (stand read anyway): never brought */
        sp_in(&in, S, 1, 0, 1, path == 5 ? 1 : 0, 0);
        if (path >= 4)
            in.stand_ok = 1, in.stand[0] = 100.f, in.stand[1] = 200.f, in.stand[2] = 30.f, in.stand[3] = 1.57079633f;
        tr_spawn_step(&sp, &in, &o);
        CHECK(sp.onfoot == (path == 4), "S9c: on foot with the stand read: %d (path %d)", sp.onfoot, path);
        const uint64_t t0 = S + S / 10;
        sp_in(&in, t0, 1, 0, 0, -1, TR_SPAWN_DONE);
        in.can_ground = 1;
        tr_spawn_step(&sp, &in, &o);
        CHECK(o.ev == TR_SPE_DONE && o.clear && o.n == 1 && sp.st == TR_SP_GROUND &&
                  tr_spawn_reads(&sp, 1) == TR_SPQ_FIND && tr_spawn_reads(&sp, 0) == 0,
              "S9b: DONE with the ground natives: released, GROUND, reads FIND (path %d)", path);
        const uint64_t V0 = 0x1234567800000000ull, V1 = 0x42ull;
        struct xc xg[2];
        memset(xg, 0, sizeof(xg));
        xg[0].n = TR_N_SET_VEHICLE_ON_GROUND_PROPERLY, xg[0].k = 5, xg[0].a[0] = V0, xg[0].a[1] = V1, xg[0].a[2] = 1;
        xg[1].n = TR_N_SET_ENTITY_VELOCITY, xg[1].k = 4, xg[1].a[0] = V0, xg[1].a[1] = V1, xg[1].a[2] = 0,
        xg[1].a[3] = 0xC0000000ull; /* -2.0f */
        if (path != 1 && path != 2) {
            sp_in(&in, t0 + S / 20, 1, 0, 0, -1, 0);
            in.veh[0] = V0, in.veh[1] = V1;
            tr_spawn_step(&sp, &in, &o);
            CHECK(calls_eq(o.c, o.n, xg, 2) && o.ev == TR_SPE_GROUNDED && o.gn == 1 && o.ms == 50 &&
                      sp.st == TR_SP_GROUND,
                  "S9b: found 50 ms after DONE: SET_VEHICLE_ON_GROUND_PROPERLY(veh, 1, 0, 0), then SET_ENTITY_VELOCITY(veh, "
                  "0, 0, -2), the first time (path %d): %s", path, g_why);
            if (path == 4)
                CHECK(o.bring && o.ahead == 9.f && fabsf(o.to[0] - 91.f) < 1e-3f && fabsf(o.to[1] - 200.f) < 1e-3f &&
                          o.to[2] == 30.f,
                      "S9c: on foot, facing pi/2: brought 9 m along (-sin, cos) = (91, 200, 30) (%.3f %.3f %.3f)",
                      (double)o.to[0], (double)o.to[1], (double)o.to[2]);
            else
                CHECK(!o.bring, "S9c: riding, or the stand not read: not brought (path %d)", path);
        }
        if (path == 0 || path >= 4) {
            sp_in(&in, t0 + S / 20 + S / 2 - 1, 1, 0, 0, -1, 0);
            in.veh[0] = V0, in.veh[1] = V1;
            tr_spawn_step(&sp, &in, &o);
            CHECK(o.n == 0 && !o.ev && sp.st == TR_SP_GROUND, "S9b: under 0.5 s after the first time: waits");
            sp_in(&in, t0 + S / 20 + S / 2, 1, 0, 0, -1, 0);
            in.veh[0] = V0, in.veh[1] = V1;
            tr_spawn_step(&sp, &in, &o);
            CHECK(calls_eq(o.c, o.n, xg, 2) && o.ev == TR_SPE_GROUNDED && o.gn == 2 && !o.bring &&
                      sp.st == TR_SP_GROUND && tr_spawn_reads(&sp, 1) == TR_SPQ_FIND,
                  "S9b: 0.5 s later: on the ground and pushed again, never brought twice, still watched: %s", g_why);
            sp_in(&in, t0 + S / 20 + 2 * S - 1, 1, 0, 0, -1, 0);
            in.veh[0] = V0, in.veh[1] = V1;
            tr_spawn_step(&sp, &in, &o);
            CHECK(o.n == 0 && !o.ev && sp.st == TR_SP_GROUND, "S9c: under 2 s after the first time: waits");
            sp_in(&in, t0 + S / 20 + 2 * S, 1, 0, 0, -1, 0);
            in.veh[0] = V0, in.veh[1] = V1;
            tr_spawn_step(&sp, &in, &o);
            CHECK(o.n == 0 && o.ev == TR_SPE_SETTLED && o.ms == 2050 && sp.st == TR_SP_IDLE && tr_spawn_reads(&sp, 1) == 0,
                  "S9c: 2 s after the first time: SETTLED (%u ms), nothing called, idle", o.ms);
        } else if (path == 1) {
            sp_in(&in, t0 + S, 1, 0, 0, -1, 0);
            tr_spawn_step(&sp, &in, &o);
            CHECK(o.n == 0 && !o.ev && sp.st == TR_SP_GROUND, "S9b: not seen at 1 s: still looking");
            sp_in(&in, t0 + 3 * S, 1, 0, 0, -1, 0);
            tr_spawn_step(&sp, &in, &o);
            CHECK(o.n == 0 && !o.ev && sp.st == TR_SP_GROUND, "S9b: 3 s exactly: still looking");
            sp_in(&in, t0 + 3 * S + 1, 1, 0, 0, -1, 0);
            tr_spawn_step(&sp, &in, &o);
            CHECK(o.n == 0 && o.ev == TR_SPE_NOTFOUND && o.ms == 3000 && sp.st == TR_SP_IDLE,
                  "S9b: not seen in 3 s: NOTFOUND (%u ms), nothing called", o.ms);
        } else if (path == 2) {
            sp_in(&in, t0 + S / 10, 0, 0, 0, -1, 0);
            in.veh[0] = V0, in.veh[1] = V1; /* not looked at while not ok */
            tr_spawn_step(&sp, &in, &o);
            CHECK(o.n == 0 && o.ev == TR_SPE_NOTFOUND && o.ms == 100 && sp.st == TR_SP_IDLE,
                  "S9b: a fade before it was found: stops, nothing called (%u ms)", o.ms);
        } else {
            sp_in(&in, t0 + 2 * S, 1, 0, 0, -1, 0);
            tr_spawn_step(&sp, &in, &o);
            CHECK(o.n == 0 && !o.ev && sp.st == TR_SP_GROUND, "S9b: gone after the first time: waits");
            sp_in(&in, t0 + S / 20 + 3 * S, 1, 0, 0, -1, 0);
            tr_spawn_step(&sp, &in, &o);
            CHECK(o.n == 0 && !o.ev && sp.st == TR_SP_GROUND, "S9c: 3 s after the first time exactly: still looking");
            sp_in(&in, t0 + S / 20 + 3 * S + 1, 1, 0, 0, -1, 0);
            tr_spawn_step(&sp, &in, &o);
            CHECK(o.n == 0 && !o.ev && sp.st == TR_SP_IDLE, "S9b: 3 s after the first time and gone: idle, no second event");
        }
    }
    /* not a vehicle */
    memset(&sp, 0, sizeof(sp));
    tr_spawn_begin(&sp, 2);
    sp_in(&in, 0, 1, 0, 0, -1, 0);
    tr_spawn_step(&sp, &in, &o);
    CHECK(o.n == 0 && o.ev == TR_SPE_NOTVEH && sp.st == TR_SP_IDLE, "S: not a vehicle model: nothing asked for");
    /* 6 s */
    memset(&sp, 0, sizeof(sp));
    tr_spawn_begin(&sp, 0);
    sp_in(&in, 100 * S, 1, 1, 0, -1, 0);
    tr_spawn_step(&sp, &in, &o);
    sp_in(&in, 106 * S, 1, 0, 0, -1, 0);
    tr_spawn_step(&sp, &in, &o);
    CHECK(o.n == 0 && sp.st == TR_SP_LOADING, "S: 6 s exactly: still waiting");
    sp_in(&in, 106 * S + 1, 1, 0, 0, -1, 0);
    tr_spawn_step(&sp, &in, &o);
    x.n = TR_N_SET_MODEL_AS_NO_LONGER_NEEDED, x.k = 1, x.a[0] = TR_VEHS[0].key;
    CHECK(calls_eq(o.c, o.n, &x, 1) && o.ev == TR_SPE_TIMEOUT && sp.st == TR_SP_IDLE && !o.publish,
          "S: did not load in 6 s: released: %s", g_why);
    /* a fade or a teleport: before the request nothing to release, while loading released */
    memset(&sp, 0, sizeof(sp));
    tr_spawn_begin(&sp, 5);
    CHECK(tr_spawn_reads(&sp, 0) == 0, "S: not ok: no read");
    sp_in(&in, 0, 0, 1, 0, -1, 0);
    tr_spawn_step(&sp, &in, &o);
    CHECK(o.n == 0 && o.ev == TR_SPE_ABORT && sp.st == TR_SP_IDLE, "S: faded before the request: stopped, nothing called");
    tr_spawn_begin(&sp, 5);
    sp_in(&in, 0, 1, 1, 0, -1, 0);
    tr_spawn_step(&sp, &in, &o);
    sp_in(&in, S, 0, 0, 1, 1, 0); /* a loaded flag while not ok is not looked at */
    tr_spawn_step(&sp, &in, &o);
    x.a[0] = TR_VEHS[5].key;
    CHECK(calls_eq(o.c, o.n, &x, 1) && o.ev == TR_SPE_ABORT && sp.st == TR_SP_IDLE && !o.publish,
          "S: faded while loading: released, not handed over: %s", g_why);
    /* the caller did not run in 2 s: take back; it took it just then: wait for DONE; withdrawn: released */
    for (int race = 0; race < 3; race++) {
        memset(&sp, 0, sizeof(sp));
        tr_spawn_begin(&sp, 9);
        sp_in(&in, 0, 1, 1, 0, -1, 0);
        tr_spawn_step(&sp, &in, &o);
        sp_in(&in, S, 1, 0, 1, 0, 0);
        tr_spawn_step(&sp, &in, &o);
        const uint64_t key = sp.key;
        sp_in(&in, 3 * S, 1, 0, 0, -1, key);
        tr_spawn_step(&sp, &in, &o);
        CHECK(o.n == 0 && !o.retract && sp.st == TR_SP_READY, "S: 2 s exactly: still waiting");
        sp_in(&in, 3 * S + 1, race == 2 ? 0 : 1, 0, 0, -1, key);
        tr_spawn_step(&sp, &in, &o);
        CHECK(o.retract && o.n == 0 && !o.ev && sp.st == TR_SP_READY, "S: over 2 s: take it back (even faded)");
        in.go = race == 1 ? TR_SPAWN_TAKEN : 0; /* what the compare-exchange left */
        tr_spawn_step(&sp, &in, &o);
        x.a[0] = TR_VEHS[9].key;
        if (race == 1)
            CHECK(o.n == 0 && !o.ev && !o.retract && sp.st == TR_SP_READY, "S: taken just before: waits for DONE");
        else
            CHECK(calls_eq(o.c, o.n, &x, 1) && o.ev == TR_SPE_NOCALLER && o.ms == 2000 && sp.st == TR_SP_IDLE,
                  "S: caller did not run: released (%u ms): %s", o.ms, g_why);
    }
    memset(&sp, 0, sizeof(sp));
    tr_spawn_begin(&sp, 11);
    sp_in(&in, 0, 1, 1, 0, -1, 0);
    tr_spawn_step(&sp, &in, &o);
    sp_in(&in, S, 1, 0, 1, 0, 0);
    tr_spawn_step(&sp, &in, &o);
    sp_in(&in, S + 300000000ull, 1, 0, 0, -1, 0); /* the worker took it back (the trainer left READY) */
    tr_spawn_step(&sp, &in, &o);
    x.a[0] = TR_VEHS[11].key;
    CHECK(calls_eq(o.c, o.n, &x, 1) && o.ev == TR_SPE_NOCALLER && o.ms == 300 && sp.st == TR_SP_IDLE,
          "S: taken back by the worker: released: %s", g_why);
    /* every call it plans is in Spawn's need mask; the mask has the vehicle read */
    CHECK((TR_NEED_SPAWN & TR_NEED_VEH) == TR_NEED_VEH && (TR_NEED_SPAWN & TR_BIT(TR_N_REQUEST_MODEL)) &&
              (TR_NEED_SPAWN & TR_BIT(TR_N_SET_MODEL_AS_NO_LONGER_NEEDED)) && (TR_NEED_SPAWN & TR_BIT(TR_N_HAS_MODEL_LOADED)) &&
              (TR_NEED_SPAWN & TR_BIT(TR_N_IS_MODEL_A_VEHICLE)) && (TR_NEED_SPAWN & ~TR_ALL_BOUND) == 0,
          "S: Spawn's need mask");
    CHECK(TR_SPAWN_LOAD_NS == 6 * S && TR_SPAWN_CALLER_NS == 2 * S, "S: 2.7's 6 s and 2 s");
    /* the gate's bytes: rip-relative targets of the two instructions are the word */
    int32_t d1, d2;
    memcpy(&d1, &TR_SPAWN_RD_BYTES[3], 4), memcpy(&d2, &TR_SPAWN_WR_BYTES[3], 4);
    CHECK(TR_VA_SPAWN_RD + 7u + (uint32_t)d1 == TR_VA_SPAWN_WORD && TR_VA_SPAWN_WR + 7u + (uint32_t)d2 == TR_VA_SPAWN_WORD,
          "S: both instructions address the handle word 0xa753e4c");
    CHECK(TR_VA_SPAWN_FN < TR_VA_SPAWN_RD && TR_VA_SPAWN_WR < TR_VA_SPAWN_FN + 0x590u,
          "S: both inside the function's 0x590 bytes");
    CHECK(offsetof(struct tr_shared, spawn_ok) == offsetof(struct tr_shared, season_ok) + 4, "S: spawn_ok after season_ok");
}

int main(void) {
    test_guard();
    test_weather();
    test_hour();
    test_slots();
    test_detour();
    test_ids();
    test_handshake();
    test_season();
    test_wx_hold();
    test_wx_remap();
    test_rain();
    test_holds();
    test_actions();
    test_spawn();
    const char *eb = getenv("EBOOT");
    if (eb && *eb)
        test_season_eboot(eb);
    else
        printf("eboot: not given (EBOOT=<eboot.bin> also checks the season setter's bytes)\n");
    printf("trainer_test: %s (%d checks, %d failed)\n", g_fail ? "FAIL" : "PASS", g_checks, g_fail);
    return g_fail ? 1 : 0;
}
