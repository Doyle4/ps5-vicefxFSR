/* trainer_holds.h - the Trainer's holds, round 2 (THIET-KE-TRAINER2.md 2.3 - 2.5): the switches that stay on (God mode,
 * Never wanted, Run speed, Slow motion, ...), which native calls they want on each tick and what undoes them. Pure: the
 * module's tick (native/m3b3/trainer.inc) does the reads tr_holds_reads asks for and runs the calls tr_holds_plan
 * plans; native/one/tests/trainer_test.c (group H) runs every rule of 2.4 on the host. Plain C that also compiles as
 * C++ (the module); shared by the module and the host test, beside trainer_rows.h.
 *
 * Credits: the call forms, the hold timing (a hold written about twice a second, the per-frame densities every frame)
 * and the ammo type list after Chiev VI's trainer (Lechefdev/chiev-vi, GPL-3.0-or-later); native names, ids and cells
 * from ScriptHook VI's NativeDB (modpapi/scripthook-vi, CC BY 4.0). See trainer_rows.h. */
#pragma once
#include "trainer_rows.h"

/* the holds, in this order everywhere (the want bytes, the log, the event's value nibbles) */
enum {
    TR_H_GOD,      /* PLAYER  God mode          OFF / ON                    interval, on the ped */
    TR_H_NOWANTED, /* PLAYER  Never wanted      OFF / ON                    interval */
    TR_H_STAMINA,  /* PLAYER  Infinite stamina  OFF / ON                    interval */
    TR_H_RUN,      /* PLAYER  Run speed         GAME / +5% / +10% / +15%    every tick */
    TR_H_INVIS,    /* PLAYER  Invisible         OFF / ON                    interval, on the ped */
    TR_H_AMMO,     /* WEAPONS Infinite ammo     OFF / ON                    interval, on the ped */
    TR_H_VEHGOD,   /* VEHICLE Vehicle god mode  OFF / ON                    interval, on the vehicle */
    TR_H_SLOWMO,   /* WORLD   Slow motion       OFF / 75% / 50% / 25% / 10% every tick */
    TR_H_TRAFFIC,  /* WORLD   Traffic           GAME / NONE / LOW / HIGH    every tick (GAME: no call) */
    TR_H_PEDS,     /* WORLD   Pedestrians       GAME / NONE / LOW / HIGH    every tick (GAME: no call) */
    TR_H_JUMP,     /* PLAYER  Super jump        OFF / ON                    every tick, on foot (T10, experimental) */
    TR_H_NORAGDOLL, /* PLAYER  No ragdoll       OFF / ON                    every tick, on the ped (T14) */
    TR_H_IGNORED,  /* PLAYER  Ignored by        OFF / POLICE / ALL          interval, on the ped (T15) */
    TR_H_SEATBELT, /* VEHICLE Seatbelt          OFF / ON                    interval, on the ped (T17, experimental) */
    TR_H_TOPSPEED, /* VEHICLE Top speed         GAME / +25% / +50% / +100%  once a vehicle, on the vehicle (T16) */
    TR_H_COUNT
};

/* the most calls one tick can plan (rule 6). The worst tick: Run speed, Slow motion and both densities (8 calls), God
 * mode, Invisible, Infinite ammo, No ragdoll and Seatbelt moving to a new ped with the old one undone (10), Ignored by
 * doing the same (4), Vehicle god mode and Top speed moving to a new vehicle with the old one undone (8 + 2), Never
 * wanted and Infinite stamina switching on (4): 36; host test H8. Super jump's one call needs the player on foot, where
 * the vehicle holds plan at most their 5 undo calls: 32 then */
#define TR_HOLD_CALLS_MAX 48
#define TR_HOLD_PERIOD 32u                    /* an interval hold writes once every 32 passing ticks ... */
#define TR_HOLD_PHASE(h) (((h) * 3u) % 32u)   /* ... on its own one of them */

struct tr_call {      /* one native call: the table's index and its cells (unused cells zero) */
    uint8_t n, argc;
    uint64_t a[8];
};
struct tr_hwant {     /* what the menu wants: 0 = OFF / GAME, 1.. = the value's index */
    uint8_t v[TR_H_COUNT];
};
struct tr_hstate {    /* the tick's own, all zero at the start and after a reset */
    uint8_t applied[TR_H_COUNT];      /* the value last planned, 0 = none */
    uint64_t on_ped[TR_H_COUNT][2];   /* the ped a ped hold last wrote its on value to (God mode, Invisible, ammo) */
    uint64_t on_veh[2];               /* the vehicle Vehicle god mode last wrote to, 0 = none */
    uint64_t on_vspd[2];              /* the vehicle Top speed last wrote a percent to, 0 = none (T16) */
    int32_t max_wanted;               /* the maximum Never wanted found and puts back, 0 = none */
    uint8_t jump_ticks;               /* Super jump: passing ticks of this jump so far (0: not jumping) */
    uint32_t tick;                    /* passing ticks (the tick adds one after each plan) */
};
struct tr_hctx {      /* what the tick read this tick, before planning */
    uint64_t ped[2], veh[2];          /* PLAYER_PED_ID's two cells; GET_VEHICLE_PED_IS_USING's when in_veh > 0 */
    int in_veh;                       /* -1 not read this tick, 0 on foot, 1 in a vehicle */
    uint64_t bound;                   /* the natives found (tr_shared.bound) */
    int32_t wanted, max_wanted_now;   /* GET_PLAYER_WANTED_LEVEL, GET_MAX_WANTED_LEVEL: when asked (TR_Q_*) */
    float max_stamina;                /* _GET_PED_MAX_STAMINA: when asked */
    int jumping;                      /* IS_PED_JUMPING: -1 not read, 0, 1 */
    float vel[3];                     /* GET_ENTITY_SPEED_VECTOR(ped, 0), world space: when vel_ok */
    int vel_ok;
};
struct tr_hev {       /* what a plan did, a bit per hold: for the worker's log lines */
    uint16_t changed; /* the value changed (an edge) */
    uint16_t moved;   /* a hold that is on went to a new ped or vehicle */
    uint16_t undone;  /* the off value went to the old ped or vehicle */
    uint16_t gone;    /* the old ped or vehicle no longer existed: nothing sent to it */
};

/* the reads tr_holds_reads asks for */
#define TR_Q_VEH 0x1u         /* IS_PED_IN_ANY_VEHICLE, then GET_VEHICLE_PED_IS_USING if yes -> in_veh, veh */
#define TR_Q_WANTED 0x2u      /* GET_PLAYER_WANTED_LEVEL(ped) -> wanted */
#define TR_Q_MAXWANTED 0x4u   /* GET_MAX_WANTED_LEVEL() -> max_wanted_now */
#define TR_Q_STAMINA 0x8u     /* _GET_PED_MAX_STAMINA(ped) -> max_stamina */
#define TR_Q_OLD_VEH 0x10u    /* DOES_ENTITY_EXIST(on_veh) -> the same bit in exists_mask */
#define TR_Q_JUMPING 0x20u    /* IS_PED_JUMPING(ped) -> jumping */
#define TR_Q_SPEED 0x40u      /* GET_ENTITY_SPEED_VECTOR(ped, 0) -> vel, vel_ok (asked once on foot and jumping) */
#define TR_Q_OLD_VSPD 0x80u   /* DOES_ENTITY_EXIST(on_vspd) -> the same bit in exists_mask (T16) */
#define TR_Q_OLD_PED(h) (0x100u << (h)) /* DOES_ENTITY_EXIST(on_ped[h]) -> the same bit in exists_mask */

/* names (the log) and values (the menu's pills and the log) */
static const char *const TR_HOLD_NAME[TR_H_COUNT] = {"God mode",      "Never wanted",     "Infinite stamina",
                                                     "Run speed",     "Invisible",        "Infinite ammo",
                                                     "Vehicle god mode", "Slow motion",   "Traffic",
                                                     "Pedestrians",   "Super jump",       "No ragdoll",
                                                     "Ignored by",    "Seatbelt",         "Top speed"};
static const uint8_t TR_HOLD_NVALS[TR_H_COUNT] = {2, 2, 2, 4, 2, 2, 2, 5, 4, 4, 2, 2, 3, 2, 4};
static const char *const TR_HOLD_OFFON[2] = {"OFF", "ON"};
static const char *const TR_HOLD_RUN_VALS[4] = {"GAME", "+5%", "+10%", "+15%"};
static const char *const TR_HOLD_SLOWMO_VALS[5] = {"OFF", "75%", "50%", "25%", "10%"};
static const char *const TR_HOLD_DENSITY_VALS[4] = {"GAME", "NONE", "LOW", "HIGH"};
static const char *const TR_HOLD_IGNORED_VALS[3] = {"OFF", "POLICE", "ALL"};
static const char *const TR_HOLD_TOPSPEED_VALS[4] = {"GAME", "+25%", "+50%", "+100%"};
/* 2.5: the game clamps the move rate to 0.2..1.15; time scales above 1.0 need another mode, not offered */
static const float TR_HOLD_RUN_RATE[4] = {1.0f, 1.05f, 1.10f, 1.15f};
static const float TR_HOLD_SLOWMO_SCALE[5] = {1.0f, 0.75f, 0.50f, 0.25f, 0.10f};
static const float TR_HOLD_DENSITY[4] = {1.0f /* GAME: not called */, 0.0f, 0.5f, 2.0f};
/* T16: MODIFY_VEHICLE_TOP_SPEED's percent (Chiev VI in game: 100 took a car from about 19 to 37 m/s; 0 is the vehicle's
 * own again) */
static const float TR_HOLD_TOPSPEED_PCT[4] = {0.0f, 25.0f, 50.0f, 100.0f};
static const uint64_t TR_HOLD_NEED[TR_H_COUNT] = {TR_NEED_GOD,   TR_NEED_NOWANTED, TR_NEED_STAMINA, TR_NEED_RUN,
                                                  TR_NEED_INVIS, TR_NEED_AMMO,     TR_NEED_VEHGOD,  TR_NEED_SLOWMO,
                                                  TR_NEED_TRAFFIC, TR_NEED_PEDS,   TR_NEED_JUMP,    TR_NEED_NORAGDOLL,
                                                  TR_NEED_IGNORED, TR_NEED_SEATBELT, TR_NEED_TOPSPEED};
/* Super jump (2.8): during the first 8 passing ticks of a jump, while the player still goes up, upward at 9 m/s */
#define TR_JUMP_TICKS 8u
#define TR_JUMP_VZ 9.0f

static inline const char *tr_hold_val_name(int h, int v)
{
    if (h < 0 || h >= TR_H_COUNT || v < 0 || v >= TR_HOLD_NVALS[h])
        return "?";
    return h == TR_H_RUN                            ? TR_HOLD_RUN_VALS[v]
           : h == TR_H_SLOWMO                       ? TR_HOLD_SLOWMO_VALS[v]
           : h == TR_H_TRAFFIC || h == TR_H_PEDS    ? TR_HOLD_DENSITY_VALS[v]
           : h == TR_H_IGNORED                      ? TR_HOLD_IGNORED_VALS[v]
           : h == TR_H_TOPSPEED                     ? TR_HOLD_TOPSPEED_VALS[v]
                                                    : TR_HOLD_OFFON[v];
}
static inline int tr_hold_interval(int h)
{
    return h == TR_H_GOD || h == TR_H_NOWANTED || h == TR_H_STAMINA || h == TR_H_INVIS || h == TR_H_AMMO ||
           h == TR_H_VEHGOD || h == TR_H_IGNORED || h == TR_H_SEATBELT;
}
static inline int tr_hold_on_ped(int h) /* rule 3's ped holds */
{
    return h == TR_H_GOD || h == TR_H_INVIS || h == TR_H_AMMO || h == TR_H_NORAGDOLL || h == TR_H_IGNORED ||
           h == TR_H_SEATBELT;
}
/* T16: a hold written once (on a change of its value or of the vehicle), never again while both stay: Top speed (the
 * percent may add up on the vehicle if written again; Chiev VI wrote it once) */
static inline int tr_hold_once(int h)
{
    return h == TR_H_TOPSPEED;
}

/* Refill ammo's 17 ammo types (2.5: the hash as the game's scripts pass it) */
#define TR_NAMMO 17
static const uint32_t TR_AMMO_TYPES[TR_NAMMO] = {
    0x743D4F54u /* AMMO_PISTOL */, 0x0D05319Fu /* AMMO_RIFLE */, 0x6C7D23B8u /* AMMO_SMG */,
    0x90083D3Bu /* AMMO_SHOTGUN */, 0x4C98087Bu /* AMMO_SNIPER */, 0xF84B15C2u, 0x64356159u /* AMMO_REVOLVER */,
    0x8328416Bu, 0x57BD498Fu, 0x6AA1343Fu /* AMMO_MG */, 0x6D3194F3u, 0x2144350Eu, 0x5633F9D5u /* AMMO_MOLOTOV */,
    0x785B097Bu, 0x7BCB8955u, 0x7EE6CAA1u, 0x9AAA64ACu};

/* a float argument: its bits in the low 32 of the cell */
static inline uint64_t tr_hf(float f)
{
    uint32_t u;
    memcpy(&u, &f, 4);
    return u;
}
static inline int tr_ent_set(const uint64_t e[2])
{
    return e[0] != 0 || e[1] != 0;
}
static inline int tr_ent_eq(const uint64_t a[2], const uint64_t b[2])
{
    return a[0] == b[0] && a[1] == b[1];
}

/* a call into out[], counted even past cap (the caller then refuses the whole plan) */
struct tr_hplan {
    struct tr_call *out;
    int cap, n;
};
static inline void tr_hp_call(struct tr_hplan *p, int nat, const uint64_t *cells, int k)
{
    if (p->n < p->cap) {
        struct tr_call *c = &p->out[p->n];
        memset(c, 0, sizeof(*c));
        c->n = (uint8_t)nat;
        c->argc = (uint8_t)TR_NATIVES[nat].argc;
        for (int i = 0; i < k && i < 8; i++)
            c->a[i] = cells[i];
    }
    p->n++;
}
static inline void tr_hp_ent(struct tr_hplan *p, int nat, const uint64_t e[2], uint64_t v) /* (entity, v) */
{
    const uint64_t c[3] = {e[0], e[1], v};
    tr_hp_call(p, nat, c, 3);
}
static inline void tr_hp_one(struct tr_hplan *p, int nat, uint64_t v) /* (v) */
{
    tr_hp_call(p, nat, &v, 1);
}
static inline void tr_hp_vehgod(struct tr_hplan *p, const uint64_t veh[2], int on) /* the four, on or off */
{
    tr_hp_ent(p, TR_N_SET_ENTITY_INVINCIBLE, veh, on ? 1u : 0u);
    tr_hp_ent(p, TR_N_SET_VEHICLE_STRONG, veh, on ? 1u : 0u);
    tr_hp_ent(p, TR_N_SET_VEHICLE_TYRES_CAN_BURST, veh, on ? 0u : 1u);
    tr_hp_ent(p, TR_N_SET_VEHICLE_CAN_BE_VISIBLY_DAMAGED, veh, on ? 0u : 1u);
}
/* a ped hold's calls for value v on ped (0: its off value): rule 3's holds */
static inline void tr_hp_ped_hold(struct tr_hplan *p, int h, const uint64_t ped[2], int v)
{
    switch (h) {
    case TR_H_GOD:
        tr_hp_ent(p, TR_N_SET_ENTITY_INVINCIBLE, ped, v ? 1u : 0u);
        break;
    case TR_H_INVIS:
        tr_hp_ent(p, TR_N_SET_ENTITY_VISIBLE, ped, v ? 0u : 1u);
        break;
    case TR_H_AMMO:
        tr_hp_ent(p, TR_N_SET_PED_INFINITE_AMMO_CLIP, ped, v ? 1u : 0u);
        break;
    case TR_H_NORAGDOLL: /* SET_PED_CAN_RAGDOLL(ped, 0) every tick, as Chiev VI holds it every frame */
        tr_hp_ent(p, TR_N_SET_PED_CAN_RAGDOLL, ped, v ? 0u : 1u);
        break;
    case TR_H_IGNORED: /* POLICE: the police flag; ALL: both */
        tr_hp_ent(p, TR_N_SET_POLICE_IGNORE_PLAYER, ped, v >= 1 ? 1u : 0u);
        tr_hp_ent(p, TR_N_SET_EVERYONE_IGNORE_PLAYER, ped, v >= 2 ? 1u : 0u);
        break;
    case TR_H_SEATBELT: /* 1: never knocked off; 0: the game's default */
        tr_hp_ent(p, TR_N_SET_PED_CAN_BE_KNOCKED_OFF_VEHICLE, ped, v ? 1u : 0u);
        break;
    default:
        break;
    }
}
static inline int tr_hold_has(const struct tr_hctx *cx, int h)
{
    return (cx->bound & TR_HOLD_NEED[h]) == TR_HOLD_NEED[h];
}
static inline uint8_t tr_hold_want(const struct tr_hwant *w, int h)
{
    return w->v[h] < TR_HOLD_NVALS[h] ? w->v[h] : 0; /* a value out of range counts as OFF */
}
static inline int tr_hold_due(const struct tr_hstate *st, int h) /* rule 2 */
{
    if (tr_hold_once(h))
        return 0;
    return !tr_hold_interval(h) || st->tick % TR_HOLD_PERIOD == TR_HOLD_PHASE(h);
}
static inline int tr_cx_in_veh(const struct tr_hctx *cx)
{
    return cx->in_veh > 0 && tr_ent_set(cx->veh);
}

/* The reads the tick must do before tr_holds_plan this tick. Call it with cx->ped and cx->bound set, in_veh = -1 and
 * jumping = -1: it asks for the vehicle, the jump, the wanted levels, the stamina and the old peds; call it again after
 * the vehicle and jump reads for TR_Q_OLD_VEH and TR_Q_SPEED. */
static inline uint32_t tr_holds_reads(const struct tr_hstate *st, const struct tr_hwant *w, const struct tr_hctx *cx)
{
    uint32_t q = 0;
    if (!tr_ent_set(cx->ped))
        return 0;
    for (int h = 0; h < TR_H_COUNT; h++) {
        if (!tr_hold_has(cx, h))
            continue;
        const uint8_t want = tr_hold_want(w, h);
        const int edge = want != st->applied[h], due = tr_hold_due(st, h);
        if (h == TR_H_NOWANTED && want) {
            if (edge || due)
                q |= TR_Q_WANTED;
            if (edge)
                q |= TR_Q_MAXWANTED;
        }
        if (h == TR_H_STAMINA && want && (edge || due))
            q |= TR_Q_STAMINA;
        if (tr_hold_on_ped(h) && st->applied[h] && tr_ent_set(st->on_ped[h]) && !tr_ent_eq(st->on_ped[h], cx->ped))
            q |= TR_Q_OLD_PED(h);
        if (h == TR_H_JUMP && want) {
            if (cx->in_veh < 0)
                q |= TR_Q_VEH;
            if (cx->jumping < 0)
                q |= TR_Q_JUMPING;
            if (cx->in_veh == 0 && cx->jumping > 0 && st->jump_ticks < TR_JUMP_TICKS)
                q |= TR_Q_SPEED;
        }
        if (h == TR_H_VEHGOD && (want || st->applied[h] || tr_ent_set(st->on_veh))) {
            q |= TR_Q_VEH;
            if (cx->in_veh >= 0 && tr_ent_set(st->on_veh) && !(tr_cx_in_veh(cx) && tr_ent_eq(st->on_veh, cx->veh)))
                q |= TR_Q_OLD_VEH;
        }
        if (h == TR_H_TOPSPEED && (want || st->applied[h] || tr_ent_set(st->on_vspd))) {
            q |= TR_Q_VEH;
            if (cx->in_veh >= 0 && tr_ent_set(st->on_vspd) && !(tr_cx_in_veh(cx) && tr_ent_eq(st->on_vspd, cx->veh)))
                q |= TR_Q_OLD_VSPD;
        }
    }
    return q;
}

/* Plans this tick's calls (rules 1-7 of 2.4) into out[], returns their count; -1 (and nothing changed) when they would
 * not fit in cap. exists_mask: the TR_Q_OLD_* bits whose DOES_ENTITY_EXIST said yes. ev (may be 0): what changed. */
static inline int tr_holds_plan(struct tr_hstate *st, const struct tr_hwant *w, const struct tr_hctx *cx,
                                uint32_t exists_mask, struct tr_call *out, int cap, struct tr_hev *ev)
{
    struct tr_hev e = {0, 0, 0, 0};
    if (ev)
        *ev = e;
    if (!tr_ent_set(cx->ped)) /* rule 4: no ped, no call (the tick's guard returned before already) */
        return 0;
    struct tr_hstate s = *st;
    struct tr_hplan p = {out, cap < 0 ? 0 : cap, 0};
    for (int h = 0; h < TR_H_COUNT; h++) {
        if (!tr_hold_has(cx, h)) /* rule 5: a native missing, the hold never runs and stays at 0 */
            continue;
        const uint16_t bit = (uint16_t)(1u << h);
        const uint8_t want = tr_hold_want(w, h);
        const int edge = want != s.applied[h], due = tr_hold_due(&s, h);
        if (edge)
            e.changed |= bit;
        if (tr_hold_on_ped(h)) { /* rule 3 on the ped: God mode, Invisible, Infinite ammo, No ragdoll, Ignored by, Seatbelt */
            const int old = s.applied[h] && tr_ent_set(s.on_ped[h]) && !tr_ent_eq(s.on_ped[h], cx->ped);
            if (want) {
                if (old) { /* the player ped changed: the old one gets the off value if it is still there */
                    e.moved |= bit;
                    if (exists_mask & TR_Q_OLD_PED(h))
                        tr_hp_ped_hold(&p, h, s.on_ped[h], 0), e.undone |= bit;
                    else
                        e.gone |= bit;
                }
                if (edge || old || due)
                    tr_hp_ped_hold(&p, h, cx->ped, want);
                s.on_ped[h][0] = cx->ped[0], s.on_ped[h][1] = cx->ped[1];
            } else if (s.applied[h]) { /* off: the current ped, and the remembered one if different and there */
                tr_hp_ped_hold(&p, h, cx->ped, 0);
                if (old) {
                    if (exists_mask & TR_Q_OLD_PED(h))
                        tr_hp_ped_hold(&p, h, s.on_ped[h], 0), e.undone |= bit;
                    else
                        e.gone |= bit;
                }
                s.on_ped[h][0] = s.on_ped[h][1] = 0;
            }
        } else if (h == TR_H_NOWANTED) {
            if (want) {
                if (edge) { /* rule 7: remember the maximum found, 1..6, else the story's 5 */
                    const int32_t m = cx->max_wanted_now;
                    s.max_wanted = m >= 1 && m <= 6 ? m : 5;
                }
                if (edge || due) {
                    /* the Wanted level row's two calls for 0 (tr_plan_wanted), before the maximum; switching on always
                     * makes them: GET_PLAYER_WANTED_LEVEL read 0 with stars on the HUD (12-24) */
                    if (edge || cx->wanted > 0) {
                        tr_hp_call(&p, TR_N_CLEAR_PLAYER_WANTED_LEVEL, cx->ped, 2);
                        tr_hp_ent(&p, TR_N_RAISE_PLAYER_WANTED_LEVEL, cx->ped, 0u);
                    }
                    tr_hp_one(&p, TR_N_SET_MAX_WANTED_LEVEL, 0u);
                }
            } else if (s.applied[h]) {
                tr_hp_one(&p, TR_N_SET_MAX_WANTED_LEVEL, (uint64_t)(uint32_t)(s.max_wanted ? s.max_wanted : 5));
                s.max_wanted = 0;
            }
        } else if (h == TR_H_STAMINA) { /* no off call: the game's own stamina just runs down again */
            if (want && (edge || due) && cx->max_stamina > 0.0f)
                tr_hp_ent(&p, TR_N_RESTORE_PED_STAMINA, cx->ped, tr_hf(cx->max_stamina));
        } else if (h == TR_H_RUN) {
            if (want || s.applied[h]) /* GAME: 1.0 once */
                tr_hp_ent(&p, TR_N_SET_PED_MOVE_RATE_OVERRIDE, cx->ped, tr_hf(TR_HOLD_RUN_RATE[want]));
        } else if (h == TR_H_SLOWMO) {
            if (want || s.applied[h]) /* OFF: 1.0 once */
                tr_hp_one(&p, TR_N_SET_TIME_SCALE, tr_hf(TR_HOLD_SLOWMO_SCALE[want]));
        } else if (h == TR_H_TRAFFIC || h == TR_H_PEDS) { /* *_THIS_FRAME: every tick or not at all, no off call */
            if (want) {
                const uint64_t d = tr_hf(TR_HOLD_DENSITY[want]);
                if (h == TR_H_TRAFFIC) {
                    tr_hp_one(&p, TR_N_VEHICLE_DENSITY, d);
                    tr_hp_one(&p, TR_N_RANDOM_VEHICLE_DENSITY, d);
                    tr_hp_one(&p, TR_N_PARKED_VEHICLE_DENSITY, d);
                } else {
                    tr_hp_one(&p, TR_N_PED_DENSITY, d);
                    tr_hp_one(&p, TR_N_SCENARIO_PED_DENSITY, d);
                    tr_hp_one(&p, TR_N_AMBIENT_PED_DENSITY, d);
                }
            }
        } else if (h == TR_H_JUMP) { /* 2.8: no off call - the game's own jump is back on the next one */
            if (!(want && cx->in_veh == 0 && cx->jumping > 0))
                s.jump_ticks = 0;
            else {
                if (s.jump_ticks < 255u)
                    s.jump_ticks++;
                if (s.jump_ticks <= TR_JUMP_TICKS && cx->vel_ok && cx->vel[2] > 0.0f) {
                    /* SET_ENTITY_VELOCITY(ped, x | y << 32, z): the speed along the ground kept, upward at 9 m/s */
                    const uint64_t c[4] = {cx->ped[0], cx->ped[1], tr_hf(cx->vel[0]) | (uint64_t)tr_hf(cx->vel[1]) << 32,
                                           tr_hf(TR_JUMP_VZ)};
                    tr_hp_call(&p, TR_N_SET_ENTITY_VELOCITY, c, 4);
                }
            }
        } else if (h == TR_H_VEHGOD) { /* rules 3 and 4 on the vehicle */
            const int cur = tr_cx_in_veh(cx);
            const int keep = want && cur && tr_ent_eq(s.on_veh, cx->veh);
            if (tr_ent_set(s.on_veh) && !keep) { /* off, left the vehicle, or another one: the old one back to normal */
                if ((cur && tr_ent_eq(s.on_veh, cx->veh)) || (exists_mask & TR_Q_OLD_VEH))
                    tr_hp_vehgod(&p, s.on_veh, 0), e.undone |= bit;
                else
                    e.gone |= bit;
                if (want && cur)
                    e.moved |= bit;
                s.on_veh[0] = s.on_veh[1] = 0;
            }
            if (want && cur && (!tr_ent_set(s.on_veh) || due)) {
                tr_hp_vehgod(&p, cx->veh, 1);
                s.on_veh[0] = cx->veh[0], s.on_veh[1] = cx->veh[1];
            }
        } else if (h == TR_H_TOPSPEED) { /* T16, rules 3 and 4 on the vehicle, written once: a new value or vehicle */
            const int cur = tr_cx_in_veh(cx);
            const int keep = want && cur && tr_ent_eq(s.on_vspd, cx->veh);
            if (tr_ent_set(s.on_vspd) && !keep) { /* GAME, left the vehicle, or another one: the old one back to 0 */
                if ((cur && tr_ent_eq(s.on_vspd, cx->veh)) || (exists_mask & TR_Q_OLD_VSPD))
                    tr_hp_ent(&p, TR_N_MODIFY_VEHICLE_TOP_SPEED, s.on_vspd, tr_hf(0.0f)), e.undone |= bit;
                else
                    e.gone |= bit;
                if (want && cur)
                    e.moved |= bit;
                s.on_vspd[0] = s.on_vspd[1] = 0;
            }
            if (want && cur && (!tr_ent_set(s.on_vspd) || edge)) {
                tr_hp_ent(&p, TR_N_MODIFY_VEHICLE_TOP_SPEED, cx->veh, tr_hf(TR_HOLD_TOPSPEED_PCT[want]));
                s.on_vspd[0] = cx->veh[0], s.on_vspd[1] = cx->veh[1];
            }
        }
        s.applied[h] = want;
    }
    if (p.n > p.cap) /* rule 6 */
        return -1;
    *st = s;
    if (ev)
        *ev = e;
    return p.n;
}

/* ---- the actions (THIET-KE-TRAINER2.md 2.3): one press, run once on the tick as a queued command. Each returns the
 * calls it plans (into out[], at most cap) or -1 when they would not fit (nothing planned); host group A. ---- */
#define TR_WANTED_MAX 5 /* the Wanted level row's 0..5 */
static inline int tr_plan_end(const struct tr_hplan *p)
{
    return p->n > p->cap ? -1 : p->n;
}
/* Heal: SET_ENTITY_HEALTH(ped, max, killer 0 0, 0, 0). Nothing when the game gives no maximum, or the ped is dead
 * (health 0: setting it would stand a dead ped up in the middle of the game's own death and respawn) */
static inline int tr_plan_heal(const uint64_t ped[2], int32_t max, int32_t cur, struct tr_call *out, int cap)
{
    struct tr_hplan p = {out, cap, 0};
    if (tr_ent_set(ped) && max > 0 && cur > 0) {
        const uint64_t c[7] = {ped[0], ped[1], (uint32_t)max, 0, 0, 0, 0};
        tr_hp_call(&p, TR_N_SET_ENTITY_HEALTH, c, 7);
    }
    return tr_plan_end(&p);
}
/* Wanted level n (0..5): CLEAR_PLAYER_WANTED_LEVEL(ped), then VI_RAISE_PLAYER_WANTED_LEVEL(ped, n), for 0 too: the game's
 * own setter behind it has a branch for 0 that ends the search. Console, 01.003.001, 12-24: the first alone left three
 * stars three; SET_MAX_WANTED_LEVEL(0) and the second ended the search but left the stars, red; both took five stars off
 * the HUD within a second */
static inline int tr_plan_wanted(const uint64_t ped[2], int n, struct tr_call *out, int cap)
{
    struct tr_hplan p = {out, cap, 0};
    if (tr_ent_set(ped) && n >= 0 && n <= TR_WANTED_MAX) {
        tr_hp_call(&p, TR_N_CLEAR_PLAYER_WANTED_LEVEL, ped, 2);
        tr_hp_ent(&p, TR_N_RAISE_PLAYER_WANTED_LEVEL, ped, (uint32_t)n);
    }
    return tr_plan_end(&p);
}
/* Refill ammo: SET_PED_AMMO_BY_TYPE(ped, type, 9999, 0) for each of the 17 ammo types (the game keeps each at its own
 * maximum) */
#define TR_REFILL_AMOUNT 9999u
static inline int tr_plan_refill(const uint64_t ped[2], struct tr_call *out, int cap)
{
    struct tr_hplan p = {out, cap, 0};
    if (tr_ent_set(ped))
        for (int i = 0; i < TR_NAMMO; i++) {
            const uint64_t c[5] = {ped[0], ped[1], TR_AMMO_TYPES[i], TR_REFILL_AMOUNT, 0};
            tr_hp_call(&p, TR_N_SET_PED_AMMO_BY_TYPE, c, 5);
        }
    return tr_plan_end(&p);
}
/* Repair: SET_VEHICLE_FIXED(veh), then the engine, body and petrol tank healths to 1.0 (this game's vehicle healths run
 * 0..1: an untouched vehicle reads 1) */
static inline int tr_plan_repair(const uint64_t veh[2], struct tr_call *out, int cap)
{
    struct tr_hplan p = {out, cap, 0};
    if (tr_ent_set(veh)) {
        tr_hp_call(&p, TR_N_SET_VEHICLE_FIXED, veh, 2);
        tr_hp_ent(&p, TR_N_SET_VEHICLE_ENGINE_HEALTH, veh, tr_hf(1.0f));
        tr_hp_ent(&p, TR_N_SET_VEHICLE_BODY_HEALTH, veh, tr_hf(1.0f));
        tr_hp_ent(&p, TR_N_SET_VEHICLE_PETROL_TANK_HEALTH, veh, tr_hf(1.0f));
    }
    return tr_plan_end(&p);
}
/* Flip upright: SET_VEHICLE_ON_GROUND_PROPERLY(veh, 1, 0, 0) (it returns a BOOL: logged) */
/* Weapon set (T12): _GIVE_WEAPON_COLLECTION_TO_PED(ped, set, 0x066532DD) for one of the named sets */
static inline int tr_plan_wset(const uint64_t ped[2], int k, struct tr_call *out, int cap)
{
    struct tr_hplan p = {out, cap, 0};
    if (tr_ent_set(ped) && k >= 0 && k < TR_NWSET) {
        const uint64_t c[4] = {ped[0], ped[1], TR_WSETS[k].hash, TR_WSET_LOADOUT};
        tr_hp_call(&p, TR_N_GIVE_WEAPON_COLLECTION, c, 4);
    }
    return tr_plan_end(&p);
}
/* Wash (T18): SET_VEHICLE_DIRT_LEVEL(veh, 0.0) */
static inline int tr_plan_wash(const uint64_t veh[2], struct tr_call *out, int cap)
{
    struct tr_hplan p = {out, cap, 0};
    if (tr_ent_set(veh))
        tr_hp_ent(&p, TR_N_SET_VEHICLE_DIRT_LEVEL, veh, tr_hf(0.0f));
    return tr_plan_end(&p);
}
static inline int tr_plan_flip(const uint64_t veh[2], struct tr_call *out, int cap)
{
    struct tr_hplan p = {out, cap, 0};
    if (tr_ent_set(veh)) {
        const uint64_t c[5] = {veh[0], veh[1], 1, 0, 0};
        tr_hp_call(&p, TR_N_SET_VEHICLE_ON_GROUND_PROPERLY, c, 5);
    }
    return tr_plan_end(&p);
}

/* ---- Spawn (T9, THIET-KE-TRAINER2.md 2.7): the model is asked for with natives over ticks, so the game's vehicle
 * function finds it loaded and does not wait inside the call; then it is handed to the caller on the pad-read thread
 * (menu.inc tr_spawn_caller) through one 64-bit word, then released. Pure: the tick reads what tr_spawn_reads asks for,
 * tr_spawn_step plans at most one call and says what to do with the word; host group S. ---- */
#define TR_SPAWN_LOAD_NS 6000000000ull   /* the model must load within 6 s */
#define TR_SPAWN_CALLER_NS 2000000000ull /* the caller must take it within 2 s of the hand-over */
#define TR_SPAWN_GROUND_NS 3000000000ull  /* T9b: the new vehicle must be found within 3 s of DONE */
#define TR_SPAWN_REGROUND_NS 500000000ull /* ... and is put on the ground again 0.5 s after the first time */
#define TR_SPAWN_FIND_RADIUS 20.0f        /* GET_CLOSEST_VEHICLE around the player: metres */
#define TR_SPAWN_FIND_FLAGS 127u          /* its search flags: bits 0..6, the widest set without the type-only bits */
#define TR_SPAWN_WATCH_NS 2000000000ull   /* T9c: where it is 2 s after the first time is logged */
#define TR_SPAWN_PUSH_VZ (-2.0f)          /* T9c: each time on the ground, then SET_ENTITY_VELOCITY(veh, 0, 0, -2 m/s) */
/* T9c: sine and cosine for a heading (radians in this game: GET_ENTITY_HEADING is atan2 folded into [0, 2 pi)); the
 * payload links no libm. Error under 1e-5 (host group S checks it against the C library). A NaN or a huge value: 0. */
static inline float tr_sin_pi(float x) /* x in [-pi, pi] */
{
    const float hp = 1.57079633f, pi = 3.14159265f;
    if (x > hp)
        x = pi - x;
    else if (x < -hp)
        x = -pi - x;
    const float x2 = x * x;
    return x * (1.f + x2 * (-1.f / 6.f + x2 * (1.f / 120.f + x2 * (-1.f / 5040.f + x2 * (1.f / 362880.f)))));
}
static inline void tr_sincos(float h, float *s, float *c)
{
    const float pi = 3.14159265f, tau = 6.28318531f;
    if (!(h == h) || h > 1.0e6f || h < -1.0e6f)
        h = 0.f;
    const float k = h / tau;
    const long n = (long)(k >= 0.f ? k + 0.5f : k - 0.5f);
    const float x = h - (float)n * tau; /* [-pi, pi] */
    float y = x + pi / 2.f;            /* cos x = sin(x + pi/2) */
    if (y > pi)
        y -= tau;
    *s = tr_sin_pi(x), *c = tr_sin_pi(y);
}
#define TR_SPAWN_TAKEN 1ull              /* the word: 0 nothing, the key (handed over), TAKEN (being called), DONE */
#define TR_SPAWN_DONE 2ull
enum {
    TR_SP_IDLE,
    TR_SP_CHECK,   /* asked for: IS_MODEL_A_VEHICLE this tick */
    TR_SP_LOADING, /* REQUEST_MODEL called: HAS_MODEL_LOADED each tick, 6 s at most */
    TR_SP_READY,   /* handed over: the caller's DONE, or 2 s */
    TR_SP_GROUND   /* T9b: called; the new vehicle looked for each tick and put on the ground twice (T9c: then watched
                    * until 2 s after the first time), 3 s without it at most */
};
enum {
    TR_SPE_NONE,
    TR_SPE_REQUESTED, /* "spawn: BANSHEE requested" */
    TR_SPE_NOTVEH,    /* "spawn: not a vehicle model 0x..." */
    TR_SPE_LOADED,    /* "spawn: BANSHEE loaded in 412 ms" */
    TR_SPE_TIMEOUT,   /* "spawn: model did not load in 6 s" */
    TR_SPE_ABORT,     /* the screen faded or a teleport ran before the hand-over: released */
    TR_SPE_DONE,      /* "spawn: BANSHEE done" */
    TR_SPE_NOCALLER,  /* "spawn: caller did not run" (2 s, or withdrawn when the trainer left READY) */
    TR_SPE_GROUNDED,  /* T9b: "spawn: BANSHEE put on the ground" (the first or the second time) */
    TR_SPE_NOTFOUND,  /* T9b: not seen beside the player in 3 s (or the screen faded): left as the game placed it */
    TR_SPE_SETTLED    /* T9c: 2 s after the first time: where it is now (the log's check that it came down) */
};
struct tr_spawn {
    int st;      /* TR_SP_* */
    int vi;      /* the list entry */
    int keep;    /* the player rode a vehicle at the hand-over: the earlier cheat vehicle stays */
    uint64_t key;
    uint64_t t;  /* ns: REQUEST_MODEL (LOADING), the hand-over (READY), DONE (GROUND) */
    int gn;      /* GROUND: the times it was put on the ground (0..2) */
    uint64_t tg; /* GROUND: ns of the first time */
    int onfoot;     /* T9c: on foot at the hand-over with stand read: brought in front of stand the first time */
    float stand[4]; /* T9c: the player's x, y, z and heading (radians) at the hand-over */
};
struct tr_spawn_in {
    uint64_t now;   /* ns */
    int ok;         /* the tick passed its screen test and no teleport waits (a fade aborts a load) */
    int is_vehicle; /* IS_MODEL_A_VEHICLE(key): asked in CHECK */
    int loaded;     /* HAS_MODEL_LOADED(key): asked in LOADING */
    int in_veh;     /* the vehicle read, when loaded == 1: -1 not read, 0, 1 */
    uint64_t go;    /* the word as the tick read it */
    int can_ground; /* T9b: the natives of TR_NEED_SPAWN_GROUND are bound (else DONE ends it, as before) */
    uint64_t veh[2]; /* GROUND: GET_CLOSEST_VEHICLE's two cells for the model around the player (zero: none, or the
                       * vehicle the player rides) */
    int stand_ok;    /* T9c: LOADING, loaded and on foot: stand holds the player's x, y, z, heading (TR_NEED_SPAWN_BRING) */
    float stand[4];
};
struct tr_spawn_out {
    struct tr_call c[2]; /* one call; GROUNDED: SET_VEHICLE_ON_GROUND_PROPERLY (its BOOL is the one read), then the push */
    int n;
    int ev;           /* TR_SPE_* */
    int publish;      /* store key into the word (after keep and the time) */
    int retract;      /* compare-exchange key -> 0, then step again with what the word holds */
    int clear;        /* store 0 into the word (after DONE) */
    uint32_t ms;      /* LOADED: the load's time; NOCALLER: the time since the hand-over; GROUNDED / NOTFOUND: since DONE */
    int gn;           /* GROUNDED: 1 the first time, 2 the second */
    int bring;        /* T9c: GROUNDED the first time, on foot: SET_ENTITY_COORDS(veh, to) before the calls */
    float to[3], ahead; /* T9c: where (stand's z), and how far in front of stand (metres) */
};
/* a Cross: 1 started, 0 busy (or not an entry of the list) */
static inline int tr_spawn_begin(struct tr_spawn *sp, int vi)
{
    if (sp->st != TR_SP_IDLE || vi < 0 || vi >= TR_NVEH)
        return 0;
    memset(sp, 0, sizeof(*sp));
    sp->st = TR_SP_CHECK, sp->vi = vi, sp->key = TR_VEHS[vi].key;
    return 1;
}
#define TR_SPQ_ISVEH 1u  /* IS_MODEL_A_VEHICLE(key) -> is_vehicle */
#define TR_SPQ_LOADED 2u /* HAS_MODEL_LOADED(key) -> loaded; when 1, the vehicle read -> in_veh */
#define TR_SPQ_FIND 4u   /* T9b: GET_ENTITY_COORDS(player) then GET_CLOSEST_VEHICLE(there, 20 m, key, 127) -> veh */
static inline uint32_t tr_spawn_reads(const struct tr_spawn *sp, int ok)
{
    if (!ok)
        return 0;
    return sp->st == TR_SP_CHECK     ? TR_SPQ_ISVEH
           : sp->st == TR_SP_LOADING ? TR_SPQ_LOADED
           : sp->st == TR_SP_GROUND  ? TR_SPQ_FIND
                                     : 0;
}
static inline void tr_spawn_step(struct tr_spawn *sp, const struct tr_spawn_in *in, struct tr_spawn_out *o)
{
    memset(o, 0, sizeof(*o));
    struct tr_hplan p = {o->c, 2, 0};
    const uint64_t key[2] = {sp->key, 0};
    switch (sp->st) {
    case TR_SP_CHECK:
        if (!in->ok) /* nothing asked for yet */
            o->ev = TR_SPE_ABORT, sp->st = TR_SP_IDLE;
        else if (in->is_vehicle != 1)
            o->ev = TR_SPE_NOTVEH, sp->st = TR_SP_IDLE;
        else {
            tr_hp_call(&p, TR_N_REQUEST_MODEL, key, 2); /* REQUEST_MODEL(key, 0) */
            o->ev = TR_SPE_REQUESTED, sp->st = TR_SP_LOADING, sp->t = in->now;
        }
        break;
    case TR_SP_LOADING:
        if (in->ok && in->loaded == 1) {
            o->publish = 1, o->ms = (uint32_t)((in->now - sp->t) / 1000000ull);
            sp->keep = in->in_veh == 1, sp->st = TR_SP_READY, sp->t = in->now;
            sp->onfoot = in->in_veh == 0 && in->stand_ok; /* T9c */
            memcpy(sp->stand, in->stand, sizeof(sp->stand));
            o->ev = TR_SPE_LOADED;
        } else if (!in->ok || in->now - sp->t > TR_SPAWN_LOAD_NS) {
            tr_hp_call(&p, TR_N_SET_MODEL_AS_NO_LONGER_NEEDED, key, 1);
            o->ev = in->ok ? TR_SPE_TIMEOUT : TR_SPE_ABORT, sp->st = TR_SP_IDLE;
        }
        break;
    case TR_SP_READY:
        if (in->go == TR_SPAWN_DONE) {
            tr_hp_call(&p, TR_N_SET_MODEL_AS_NO_LONGER_NEEDED, key, 1);
            o->clear = 1, o->ev = TR_SPE_DONE;
            /* T9b: the game's function leaves the vehicle a little above the road on this setup (the owner, 12-14):
             * find it and put it on the ground */
            sp->st = in->can_ground ? TR_SP_GROUND : TR_SP_IDLE, sp->t = in->now, sp->gn = 0, sp->tg = 0;
        } else if (in->go == TR_SPAWN_TAKEN) {
            /* the call runs now on the pad-read thread */
        } else if (in->go != sp->key) { /* withdrawn: by the caller's own 2 s rule, the worker, or the retract */
            tr_hp_call(&p, TR_N_SET_MODEL_AS_NO_LONGER_NEEDED, key, 1);
            o->ms = (uint32_t)((in->now - sp->t) / 1000000ull);
            o->ev = TR_SPE_NOCALLER, sp->st = TR_SP_IDLE;
        } else if (in->now - sp->t > TR_SPAWN_CALLER_NS)
            o->retract = 1;
        break;
    case TR_SP_GROUND: {
        const uint32_t since = (uint32_t)((in->now - sp->t) / 1000000ull);
        const int found = tr_ent_set(in->veh);
        if (!in->ok) { /* a fade or a teleport: stop looking */
            if (!sp->gn)
                o->ev = TR_SPE_NOTFOUND, o->ms = since;
            sp->st = TR_SP_IDLE;
        } else if (found && (sp->gn == 0 || (sp->gn == 1 && in->now - sp->tg >= TR_SPAWN_REGROUND_NS))) {
            /* T9c (the owner, 12-14: T9b's call alone said "placed" and the car stayed in the air): on foot at the
             * hand-over, the first time it is brought in front of where the player stood (the cheat can leave it in
             * the air, in a wall or further away); each time it is put on its wheels, then pushed down at 2 m/s so
             * its physics wakes and a vehicle still hanging falls. chiev-vi's trainer (GPL-3.0) found these steps
             * (docs: its StepPlace); the code here is ours. */
            if (sp->gn == 0 && sp->onfoot) {
                float sn, cs;
                tr_sincos(sp->stand[3], &sn, &cs);
                const float d = (float)TR_VEH_AHEAD[sp->vi >= 0 && sp->vi < TR_NVEH ? sp->vi : 0];
                o->bring = 1, o->ahead = d; /* forward is (-sin h, cos h) */
                o->to[0] = sp->stand[0] - sn * d, o->to[1] = sp->stand[1] + cs * d, o->to[2] = sp->stand[2];
            }
            const uint64_t g[5] = {in->veh[0], in->veh[1], 1, 0, 0}; /* SET_VEHICLE_ON_GROUND_PROPERLY(veh, 1, 0, 0) */
            tr_hp_call(&p, TR_N_SET_VEHICLE_ON_GROUND_PROPERLY, g, 5);
            const uint64_t v[4] = {in->veh[0], in->veh[1], 0, tr_hf(TR_SPAWN_PUSH_VZ)}; /* SET_ENTITY_VELOCITY(veh, 0|0, -2) */
            tr_hp_call(&p, TR_N_SET_ENTITY_VELOCITY, v, 4);
            if (!sp->gn++)
                sp->tg = in->now;
            o->ev = TR_SPE_GROUNDED, o->ms = since, o->gn = sp->gn;
        } else if (found && sp->gn == 2 && in->now - sp->tg >= TR_SPAWN_WATCH_NS) {
            o->ev = TR_SPE_SETTLED, o->ms = since, sp->st = TR_SP_IDLE; /* T9c: read where it is, then done */
        } else if (in->now - (sp->gn ? sp->tg : sp->t) > TR_SPAWN_GROUND_NS) {
            if (!sp->gn) /* found once or twice and then gone (the player got in): done without a word */
                o->ev = TR_SPE_NOTFOUND, o->ms = since;
            sp->st = TR_SP_IDLE;
        }
        break;
    }
    default:
        break;
    }
    o->n = p.n;
}
