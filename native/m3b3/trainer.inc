/* trainer.inc - the Trainer, MVP (THIET-KE-TRAINER.md "MVP for tonight"), the module's half. Included by menu.inc.
 *
 * Step 1 (no hook): Hour and Freeze time write the game's own clock words from the worker (tr_poll, menu_poll's
 * thread), after the story guard: the game-mode object's two words both story, and the frame counter moved.
 * Step 2 (only with /data/viceFx/ps5-fg-trainer): the payload (native/one/trainer.inc) checks the natives' ids in their
 * handlers and puts a jump at the start of the game's script_call (or, with /data/viceFx/ps5-fg-tr-anchor-b, over
 * GET_GAME_TIMER) to the thunks below. tr_tick then runs once a game frame on the game's script thread: the guard
 * again, the player and the screen, at most one queued command (weather, a teleport, a saved place), and what the
 * page shows. tr_tick never opens a file, allocates or logs: it pushes events the worker writes to ps5-trainer.txt.
 * Round 2 (THIET-KE-TRAINER2.md): before the command, the holds (God mode, Never wanted, ..., Pedestrians) through the
 * planner in ../one/trainer_holds.h; the worker clears them when the trainer leaves READY.
 *
 * Credits: ../one/trainer_rows.h (ScriptHook VI's NativeDB, CC BY 4.0; call forms, the game-mode check and the tick
 * point after ScriptHook VI / Chiev VI, GPL-3.0-or-later). */

#define TR_LOG "/data/viceFx/ps5-framegen-logs/ps5-trainer.txt"
#define TR_SLOTS_FILE "/data/viceFx/ps5-fg-tr-slots.txt"
#define TR_WEATHER_FILE "/data/viceFx/ps5-fg-tr-weather"
#define TR_SEASON_FILE "/data/viceFx/ps5-fg-tr-season" /* the Season row's pick (ViceTuner port V6) */
#define TR_VEHICLE_FILE "/data/viceFx/ps5-fg-tr-vehicle" /* the Spawn row's pick: the model name (T9, 3.9) */
#define TR_CMD_MAX_AGE_NS 3000000000ull /* a command the tick has not taken in 3 s (a load) is dropped */
#define TR_TICK_LOST_NS 5000000000ull   /* no tick for 5 s: CLOCK ONLY */
#define TR_TP_GAP_NS 500000000ull       /* teleports at least 0.5 s apart */
#define TR_TP_CAP_NS 5000000000ull      /* the generated frames stop for a teleport at most this long */
#define TR_TP_AFTER_FRAMES 8            /* ... and until 8 frames after it */

/* ---- what the payload writes (trainer_rows.h struct tr_shared; its address is in TR_THUNK_FILE) ---- */
static volatile tr_shared g_tr_shared __attribute__((used, aligned(64))) = {TR_SHARED_MAGIC, 0, 0, 0, 0, 0, 0, 0,
                                                                            TR_Q_STARTING};
static inline bool tr_bound(uint64_t need)
{
    return (g_tr_shared.bound & need) == need;
}

/* ---- F8.5: when the launch has settled (trainer_rows.h tr_quiet_decide): the payload writes the tick's jump only
 * then. A call on the frame worker that takes TR_BUSY_CALL_MS or more (a compile, a build: the switches poll with
 * LSFG's / FSR3's / MOTION's builds in it, FSR4's build steps) marks the launch busy; tr_poll publishes the rest. ---- */
static volatile uint64_t g_tr_busy_t = 0; /* tsc at the end of the last heavy call */
static volatile uint32_t g_tr_busy_ms = 0; /* how long it took, and where (for the wait's log) */
static const char *volatile g_tr_busy_at = "";
struct tr_busy_probe
{
    uint64_t t0;
    const char *at;
    explicit tr_busy_probe(const char *where) : t0(tsc()), at(where) {}
    ~tr_busy_probe()
    {
        const uint64_t t1 = tsc();
        const uint64_t ns = TSC_NS(t0, t1);
        if (ns >= (uint64_t)TR_BUSY_CALL_MS * 1000000ull)
            g_tr_busy_ms = (uint32_t)(ns / 1000000ull), g_tr_busy_at = at, g_tr_busy_t = t1;
    }
};

/* ---- the tick's entries, in our code: the payload writes "movabs r11, entry ; jmp r11" over the game's first bytes.
 * Each entry has an 8-byte mark right before it, which the payload checks before it writes the jump. ---- */
extern "C" void tr_tick(void);
extern "C" void tr_ggt_c(void *ctx);
extern "C" __attribute__((visibility("hidden"))) void tr_scriptcall_thunk(void);
extern "C" __attribute__((visibility("hidden"))) void tr_ggt_entry(void);
/* where the trampoline goes back to: script_call after the 17 bytes it ran */
extern "C" __attribute__((used)) uint64_t tr_scriptcall_resume = GAME_BASE + GB(TR_VA_SCRIPT_CALL) + TR_SC_LEN;
__asm__(".text\n"
        ".p2align 4\n"
        ".quad 0x314B4E5548545254\n" /* TR_THUNK_MAGIC */
        ".globl tr_scriptcall_thunk\n"
        ".hidden tr_scriptcall_thunk\n"
        ".type tr_scriptcall_thunk, @function\n"
        "tr_scriptcall_thunk:\n"     /* rsp as the game's call left it (8 mod 16) */
        "  sub $8, %rsp\n"           /* the original's stack phase (its aligned stores) */
        "  call tr_scriptcall_tramp\n"
        "  add $8, %rsp\n"
        "  sub $56, %rsp\n" /* keep script_call's results; 0 mod 16 here, so tr_tick starts at 8 mod 16 */
        "  mov %rax, (%rsp)\n"
        "  mov %rdx, 8(%rsp)\n"
        "  movdqu %xmm0, 16(%rsp)\n"
        "  movdqu %xmm1, 32(%rsp)\n"
        "  call tr_tick\n"
        "  movdqu 32(%rsp), %xmm1\n"
        "  movdqu 16(%rsp), %xmm0\n"
        "  mov 8(%rsp), %rdx\n"
        "  mov (%rsp), %rax\n"
        "  add $56, %rsp\n"
        "  ret\n"
        "tr_scriptcall_tramp:\n" /* script_call's first 17 bytes, then the rest of it */
        "  push %rbp\n"
        "  mov %rsp, %rbp\n"
        "  push %r15\n"
        "  push %r14\n"
        "  push %r13\n"
        "  push %r12\n"
        "  push %rbx\n"
        "  sub $0x18, %rsp\n"
        "  jmp *tr_scriptcall_resume(%rip)\n"
        ".p2align 4\n"
        ".quad 0x0031544747545254\n" /* TR_GGT_MAGIC */
        ".globl tr_ggt_entry\n"
        ".hidden tr_ggt_entry\n"
        ".type tr_ggt_entry, @function\n"
        "tr_ggt_entry:\n"            /* GET_GAME_TIMER, replaced: the VM's call, rdi = the native's context */
        "  jmp tr_ggt_c\n");
static_assert(TR_THUNK_MAGIC == 0x314B4E5548545254ull && TR_GGT_MAGIC == 0x0031544747545254ull,
              "the marks in the asm above are trainer_rows.h's");

/* ---- calling a native (M3): void handler(ctx *), the cells 8 bytes each ---- */
struct tr_nctx
{
    uint64_t *args;
    uint64_t *ret;
    int32_t argc;
    int32_t retc;
};
static_assert(sizeof(tr_nctx) == 24, "the 24-byte native context");
static uint32_t g_tr_ncalls[TR_N_COUNT];
static void tr_native(int n, uint64_t *args, uint64_t ret[2])
{
    ret[0] = ret[1] = 0;
    tr_nctx c = {args, ret, TR_NATIVES[n].argc, TR_NATIVES[n].retc};
    ((void (*)(tr_nctx *))(uintptr_t)(GAME_BASE + GB(TR_NATIVES[n].va)))(&c);
    g_tr_ncalls[n]++;
}
static inline uint64_t tr_f(float f) /* a float in a cell's low 32 bits */
{
    uint32_t u;
    memcpy(&u, &f, 4);
    return u;
}
static inline uint64_t tr_xy(float x, float y) /* a position's first cell */
{
    return tr_f(x) | (tr_f(y) << 32);
}
static inline float tr_cf(uint64_t c, int hi)
{
    const uint32_t u = (uint32_t)(hi ? c >> 32 : c);
    float f;
    memcpy(&f, &u, 4);
    return f;
}

/* ---- worker -> tick: the commands (one producer, one consumer) ---- */
enum
{
    TR_OP_HOUR = 1, /* a: +1 / -1 */
    TR_OP_WEATHER,  /* a: the weather index */
    TR_OP_CLEAR,
    TR_OP_WAYPOINT,
    TR_OP_GOTO, /* a: the slot; x y z h */
    TR_OP_SAVE, /* a: the slot */
    TR_OP_SEASON, /* a: the season (1..4), ViceTuner port V6 */
    TR_OP_HEAL,   /* round 2 (THIET-KE-TRAINER2.md 2.3): PLAYER's Heal */
    TR_OP_WANTED, /* a: the level asked for, 0..5 */
    TR_OP_REFILL, /* WEAPONS' Refill ammo */
    TR_OP_REPAIR, /* VEHICLE's Repair */
    TR_OP_FLIP,   /* ... and Flip upright */
    TR_OP_SPAWN,  /* ... and Spawn (T9): a the list entry */
    TR_OP_WSET,   /* WEAPONS' Weapon set (T12): a the set */
    TR_OP_PLACE,  /* TRAINER's Go to place (T13): a the place (trainer_rows.h TR_PLACES) */
    TR_OP_WASH    /* VEHICLE's Wash (T18) */
};
static const char *const TR_OP_NAMES2[] = {"heal", "wanted", "ammo",  "repair", "flip",
                                           "spawn", "weapon set", "place", "wash"}; /* the round 2 ops' log names, from TR_OP_HEAL on */
#define TR_TP_PLACE 100 /* a teleport's kind: 0 the waypoint, 1 + k slot k, TR_TP_PLACE + k place k */
struct tr_cmd
{
    uint32_t op;
    int32_t a;
    float x, y, z, h;
    uint64_t t; /* tsc when queued */
};
static tr_cmd g_tr_q[16];
static volatile uint32_t g_tr_qw = 0, g_tr_qr = 0;
static bool tr_queue(const tr_cmd &c)
{
    const uint32_t w = g_tr_qw;
    if (w - __atomic_load_n(&g_tr_qr, __ATOMIC_ACQUIRE) >= 16u)
        return false;
    g_tr_q[w % 16u] = c;
    g_tr_q[w % 16u].t = tsc();
    __atomic_store_n(&g_tr_qw, w + 1u, __ATOMIC_RELEASE);
    return true;
}

/* ---- tick -> worker: events for the log, and the place Save here read ---- */
enum
{
    TR_EV_CLOCK = 1,  /* a h, b m, c new h */
    TR_EV_WEATHER,    /* a index, b the persist word before, c after (= where it landed); x the entry the hash names,
                       * y the one the game's pairs send it to (-1 none / not looked at), z the rain amount written (-1
                       * none), h: + 1 the pairs were left out for this call, + 2 * TR_RAIN_PLAN_*, + 16 * TR_RAIN_* (why
                       * no words), + 256 the worker pressed it again (the row's own entry stayed dry) */
    TR_EV_CLEAR,      /* a the persist word before, b after the two natives, c 1 ours let go / 2 ours, the lock unknown */
    TR_EV_TP,         /* a kind (0 waypoint, 1 + slot, TR_TP_PLACE + place), b direct; x y z h */
    TR_EV_TP_REFUSED, /* a why (1 still active, 2 within 0.5 s, 3 no waypoint, 4 natives missing) */
    TR_EV_TP_END,     /* a ms until active went 1 -> 0 (-1: never 1), b frames with active 1 */
    TR_EV_TP_CAP,     /* the 5 s cap reached, active still 1 */
    TR_EV_SAVED,      /* a slot; x y z h */
    TR_EV_DROPPED,    /* a op, b age ms */
    TR_EV_MODE_OTHER, /* a cur, b req (latched off) */
    TR_EV_SEASON,     /* a season, b 1 set / 2 set under our Weather, which stays / 0 the game holds the weather; c the
                       * persist word, x the override byte, y the forced type */
    TR_EV_RAIN,       /* the rain words (tr_rain_log): a TR_RAIN_EV_*; SET: b row, c the persist type, x amount, y the
                       * amount before, z index, h the index before; BACK: b TR_RAIN_BY_*, c the index put back, x ours, y
                       * the amount put back, z our index; LEFT: b TR_RAIN_BY_*, c the index found, x ours, y the amount
                       * found, z our index, h + 1 the index, + 2 the amount was ours and put back */
    TR_EV_HOLD,       /* round 2 (tr_holds_tick): a changed | moved << 16, b undone | gone << 16 (tr_hev, a bit per hold);
                       * c the values of holds 0..7, 4 bits each; x those of holds 8.. (the word's bits, tr_u2f: 28
                       * bits do not fit a float's 24 as a number; under 2^30, never a NaN); y Never
                       * wanted's maximum (taken on ON, put back on OFF); z in a vehicle (1) or not (0) */
    TR_EV_HOLD_OVER,  /* a the calls the plan wanted (more than its buffer): nothing written that tick */
    TR_EV_HEAL,       /* a the health before, b after (= before when nothing was called), c the maximum, x the calls */
    TR_EV_WANTED,     /* a the level asked for, b GET_PLAYER_WANTED_LEVEL read after (the same frame), c the calls */
    TR_EV_ACT_REFUSED, /* a the op (a round 2 action): its natives were not found */
    TR_EV_REFILL,      /* a the calls (17) */
    TR_EV_REPAIR,      /* a the calls (4), 0 not in a vehicle */
    TR_EV_FLIP,        /* a the calls (1), 0 not in a vehicle; b the BOOL it returned */
    TR_EV_JUMP,        /* T10: a jump ended - a its pushes, b its passing ticks, x the upward speed before the first */
    TR_EV_SPAWN,       /* T9: a TR_SPE_* (or TR_SPE_BUSY / TR_SPE_NOFN), b the list entry, c ms (the load's, or since the
                        * hand-over), x 1 the earlier cheat vehicle kept, y the game function's own time in ms */
    TR_EV_WSET,        /* T12: a the set, b the calls (1, 0 nothing) */
    TR_EV_WASH         /* T18: a the calls (1), 0 not in a vehicle */
};
#define TR_SPE_BUSY 100 /* a Cross while a spawn is in flight */
#define TR_SPE_NOFN 101 /* the payload did not find the function's bytes (spawn_ok 0): never called */
#define TR_SPE_FOUND 102 /* T9c: the first time it is put down - c ms, x metres from the player along the ground, y its height
                          * above the player, z metres in front of where the player stood it is brought (0: not brought) */
struct tr_ev
{
    uint32_t code;
    int32_t a, b, c;
    float x, y, z, h;
};
static tr_ev g_tr_ev[32];
static volatile uint32_t g_tr_evw = 0, g_tr_evr = 0, g_tr_ev_lost = 0;
static void tr_ev_push(uint32_t code, int32_t a = 0, int32_t b = 0, int32_t c = 0, float x = 0.f, float y = 0.f,
                       float z = 0.f, float h = 0.f)
{
    const uint32_t w = g_tr_evw;
    if (w - __atomic_load_n(&g_tr_evr, __ATOMIC_ACQUIRE) >= 32u)
    {
        g_tr_ev_lost++;
        return;
    }
    g_tr_ev[w % 32u] = tr_ev{code, a, b, c, x, y, z, h};
    __atomic_store_n(&g_tr_evw, w + 1u, __ATOMIC_RELEASE);
}

/* ---- the state both sides read ---- */
static volatile uint64_t g_tr_obj_ok = 0;   /* the game-mode object the worker found readable and in story mode */
static volatile int g_tr_latched = 0;       /* another mode was seen: nothing until the game closes */
static volatile int g_tr_busy = 0;
static volatile int32_t g_tr_frame = -1;    /* the frame the tick last ran in */
static volatile uint64_t g_tr_ticks = 0;    /* ticks that ran (one a frame) */
static volatile uint64_t g_tr_tick_t = 0;   /* tsc of the last one */
static volatile uint64_t g_tr_tick_max = 0; /* the longest, tsc ticks (the worker resets it each report) */
static volatile uint64_t g_tr_cmd_t = 0;    /* tsc of the last tick that could run a command (world, faded in) */
static volatile int g_tr_wp = -1;           /* IS_WAYPOINT_ACTIVE while the page is open (-1 not known) */
static volatile int g_tr_in_veh = -1;       /* round 2: in a vehicle while VEHICLE is open (-1 not known) */
/* the teleport in progress (the tick only) */
/* round 2: the holds (THIET-KE-TRAINER2.md 2.4; the planner is ../one/trainer_holds.h). The pad writes a want byte, the
 * tick plans and calls, the worker logs the changes and clears the wants (and the tick's state, without calling
 * anything) when the trainer leaves READY. Every want is 0 (OFF / GAME) at every launch; nothing is saved. */
static volatile uint8_t g_tr_hwant[TR_H_COUNT] = {};
static volatile int g_tr_hreset = 0;    /* the worker: the tick forgets what it applied (no off call) */
static volatile int g_tr_hold_live = 0; /* the tick: some hold is applied */
static tr_hstate g_tr_hst = {};         /* the tick's own */
static tr_call g_tr_hcalls[TR_HOLD_CALLS_MAX];
static volatile uint64_t g_tr_hold_tsum = 0, g_tr_hold_tmax = 0, g_tr_hold_tn = 0; /* the holds' own time (tsc) */
static volatile uint64_t g_tr_hold_calls = 0;
static volatile int g_tr_hold_treset = 0; /* the worker read them: the tick starts again from 0 */
static int g_tr_hold_over = 0;
static uint32_t g_tr_jump_n = 0, g_tr_jump_len = 0; /* T10 Super jump: this jump's pushes and passing ticks */
/* T9 Spawn (2.7): the tick's state machine, and the word it hands the model key over in to the pad-read thread's
 * caller (menu.inc tr_spawn_caller): 0, the key, TR_SPAWN_TAKEN while it calls, TR_SPAWN_DONE after */
static tr_spawn g_tr_sp = {};
static volatile uint64_t g_tr_spawn_go = 0;
static volatile uint64_t g_tr_spawn_t = 0;       /* tsc of the hand-over (the caller's own 2 s rule) */
static volatile int g_tr_spawn_keep = 0;         /* the player rode a vehicle at the hand-over */
static volatile uint64_t g_tr_spawn_call_ns = 0; /* the game function's own time, the last call */
static volatile int g_tr_spawn_st = TR_SP_IDLE;  /* published by the tick for the page (3.8 rule 6) */
static uint64_t g_tr_spawn_base = 0;             /* tsc: the step's clock starts here */
static float g_tr_jump_vz = 0.f;                    /* ... the upward speed read before its first push */
static bool g_tr_hold_changed = false; /* the worker drained a hold change */

static int g_tr_tp_phase = 0; /* 0 none, 1 waiting for active 1 -> 0, 2 the frames after it */
static uint64_t g_tr_tp_t0 = 0, g_tr_tp_last = 0;
static int g_tr_tp_seen = 0, g_tr_tp_after = 0;
static bool g_tr_tp_direct = false; /* /data/viceFx/ps5-fg-tr-tp-direct, read once by the worker */

/* the generated frames stop while a teleport runs (THIET-KE-TRAINER.md 5.1): the generators' camera-cut test (mvview's
 * g_mv_cuts, read by MOTION and FSR3 once a block) sees a cut on every frame of it */
static inline void tr_cut(void)
{
#if G6_MVVIEW
    g_mv_cuts++;
#endif
}

static void tr_tp_watch(uint64_t t0)
{
    if (!g_tr_tp_phase)
        return;
    const uint64_t age = TSC_NS(g_tr_tp_t0, t0);
    if (g_tr_tp_phase == 1)
    {
        uint64_t a[2] = {}, r[2];
        tr_native(TR_N_IS_PLAYER_TELEPORT_ACTIVE, a, r);
        if ((uint32_t)r[0])
            g_tr_tp_seen++;
        else if (g_tr_tp_seen || age > 1000000000ull) /* went 1 -> 0, or never 1 within 1 s */
        {
            tr_ev_push(TR_EV_TP_END, g_tr_tp_seen ? (int32_t)(age / 1000000ull) : -1, g_tr_tp_seen);
            g_tr_tp_phase = 2, g_tr_tp_after = TR_TP_AFTER_FRAMES;
        }
    }
    else if (--g_tr_tp_after <= 0)
        g_tr_tp_phase = 0;
    if (g_tr_tp_phase && age >= TR_TP_CAP_NS)
    {
        if (g_tr_tp_phase == 1)
            tr_ev_push(TR_EV_TP_CAP, g_tr_tp_seen);
        g_tr_tp_phase = 0;
    }
    if (g_tr_tp_phase)
        tr_cut();
}

/* kind 0: the waypoint, 1 + k: slot k, TR_TP_PLACE + k: place k */
static void tr_teleport(const uint64_t ped[2], float x, float y, float z, float h, int kind, uint64_t t0)
{
    if (g_tr_tp_phase == 1 || (g_tr_tp_last && TSC_NS(g_tr_tp_last, t0) < TR_TP_GAP_NS))
        return tr_ev_push(TR_EV_TP_REFUSED, g_tr_tp_phase == 1 ? 1 : 2, kind);
    uint64_t a[12] = {}, r[2];
    if (g_tr_tp_direct && tr_bound(TR_NEED_TP_DIRECT))
    {
        /* SET_ENTITY_COORDS(entity, pos, 1, 0, 0, 0, -1.0f): 9 cells */
        a[0] = ped[0], a[1] = ped[1], a[2] = tr_xy(x, y), a[3] = tr_f(z), a[4] = 1, a[5] = 0, a[6] = 0, a[7] = 0,
        a[8] = tr_f(-1.0f);
        tr_native(TR_N_SET_ENTITY_COORDS, a, r);
        g_tr_tp_phase = 2, g_tr_tp_after = TR_TP_AFTER_FRAMES;
    }
    else
    {
        if (!tr_bound(TR_NEED_TP))
            return tr_ev_push(TR_EV_TP_REFUSED, 4, kind);
        tr_native(TR_N_IS_PLAYER_TELEPORT_ACTIVE, a, r);
        if ((uint32_t)r[0])
            return tr_ev_push(TR_EV_TP_REFUSED, 1, kind);
        tr_native(TR_N_GET_PLAYER_INDEX, a, r);
        const uint64_t player = (uint32_t)r[0];
        /* START_PLAYER_TELEPORT(player, pos, heading, 1, 1, 1, 0, 0, 1): 10 cells */
        a[0] = player, a[1] = tr_xy(x, y), a[2] = tr_f(z), a[3] = tr_f(h), a[4] = 1, a[5] = 1, a[6] = 1, a[7] = 0,
        a[8] = 0, a[9] = 1;
        tr_native(TR_N_START_PLAYER_TELEPORT, a, r);
        g_tr_tp_phase = 1, g_tr_tp_seen = 0;
    }
    g_tr_tp_t0 = g_tr_tp_last = t0;
    tr_cut();
    tr_ev_push(TR_EV_TP, kind, g_tr_tp_direct ? 1 : 0, 0, x, y, z, h);
}

/* the player's position and heading (GET_ENTITY_COORDS(entity, 1), GET_ENTITY_HEADING(entity)) */
static bool tr_player_pos(const uint64_t ped[2], float *x, float *y, float *z, float *h)
{
    if (!tr_bound(TR_NEED_POS))
        return false;
    uint64_t a[4] = {ped[0], ped[1], 1, 0}, r[2];
    tr_native(TR_N_GET_ENTITY_COORDS, a, r);
    *x = tr_cf(r[0], 0), *y = tr_cf(r[0], 1), *z = tr_cf(r[1], 0);
    uint64_t b[4] = {ped[0], ped[1], 0, 0};
    tr_native(TR_N_GET_ENTITY_HEADING, b, r);
    *h = tr_cf(r[0], 0);
    return tr_num_ok(*x) && tr_num_ok(*y) && tr_num_ok(*z) && tr_num_ok(*h);
}

/* the persist word (trainer_rows.h "who holds the weather"): the type our last Weather left there, -1 none. The tick
 * writes it, the worker reads it (and drops it once the word is no longer ours). */
static volatile int32_t g_tr_wx_ours = -1;
static inline volatile int32_t *tr_wx_word(void)
{
    return (volatile int32_t *)(uintptr_t)(GAME_BASE + GB(TR_VA_WX_SCRIPT));
}
/* let our own persist type go: -1 in the word, under the weather lock, only while it is still ours. What the game's
 * release does (0x14f2b0a) when the forecast has the type; a transition CLEAR_WEATHER_TYPE_PERSIST started stays. The
 * lock's bytes are the ones the payload checked for the season (season_ok). */
static bool tr_wx_let_go(int32_t ours)
{
    if (ours < 0 || !g_tr_shared.season_ok)
        return false;
    void *const lock = (void *)(uintptr_t)(GAME_BASE + GB(TR_VA_WX_LOCK));
    ((void (*)(void *))(uintptr_t)(GAME_BASE + GB(TR_VA_LOCK_FN)))(lock);
    const bool ok = *tr_wx_word() == ours;
    if (ok)
        *tr_wx_word() = -1;
    ((void (*)(void *))(uintptr_t)(GAME_BASE + GB(TR_VA_UNLOCK_FN)))(lock);
    return ok;
}

/* ---- the rain words (trainer_rows.h "the rain"): the amount override and the forced rain-modifier index. A rain row
 * writes them over the game's own values only (< 0, the init's -1.0 and -1), with a compare-and-swap, and they stay
 * while that weather is ours. They go back the same way, each only while it still holds ours: on Clear weather, on the
 * next Weather row, when the persist word is no longer the type they were written for, and when another game mode
 * latches the trainer off. The worker finds the rain modifier in the game's loaded list (as 0x81fa333 does) and checks
 * the pages; the tick uses that index only while the list is the one checked. The tick and the worker take a spin lock
 * (a few instructions) around the words and their state. ---- */
static volatile int g_tr_rain_on = 0;       /* 1: the words hold ours */
static volatile int32_t g_tr_rain_for = -1; /* the persist type they were written for */
static float g_tr_rain_amt = -1.f, g_tr_rain_amt_was = -1.f;
static int32_t g_tr_rain_mod = -1, g_tr_rain_mod_was = -1;
static volatile uint8_t g_tr_rain_dry[TR_NWEATHER] = {}; /* the worker saw the row's own entry stay dry with the words */
static volatile int32_t g_tr_rmod_idx = -1;              /* the rain modifier's index the worker found (-1: none) */
static volatile uint64_t g_tr_rmod_list = 0, g_tr_state_ptr = 0;
static volatile uint32_t g_tr_rmod_n = 0;
static volatile char g_tr_rain_spin = 0;
struct tr_rain_guard
{
    tr_rain_guard()
    {
        while (__atomic_test_and_set(&g_tr_rain_spin, __ATOMIC_ACQUIRE))
            __builtin_ia32_pause();
    }
    ~tr_rain_guard()
    {
        __atomic_clear(&g_tr_rain_spin, __ATOMIC_RELEASE);
    }
};
enum
{
    TR_RAIN_EV_SET = 1,
    TR_RAIN_EV_BACK, /* put back */
    TR_RAIN_EV_LEFT  /* they no longer held ours: left as found */
};
enum
{
    TR_RAIN_BY_ROW,   /* the next Weather row */
    TR_RAIN_BY_CLEAR, /* Clear weather */
    TR_RAIN_BY_LOST,  /* the persist word is no longer the type they were written for */
    TR_RAIN_BY_MODE,  /* another game mode: the trainer is off until the game closes */
    TR_RAIN_BY_NOLAND /* the call did not land */
};
static inline volatile uint32_t *tr_rain_amount_word(void)
{
    return (volatile uint32_t *)(uintptr_t)(GAME_BASE + GB(TR_VA_RAIN_AMOUNT));
}
static inline volatile int32_t *tr_rain_force_word(void)
{
    return (volatile int32_t *)(uintptr_t)(GAME_BASE + GB(TR_VA_RAIN_MOD_FORCE));
}
static inline float tr_u2f(uint32_t u)
{
    float f;
    memcpy(&f, &u, 4);
    return f;
}
/* the words back to what they held before ours, each only while it still holds ours (and the freeze's copy of the
 * amount, which 0x6c92ae0 would put back): 3 both put back, else + 1 the index, + 2 the amount was ours and put back
 * (the other one held something else: left as found). *found: what was there */
static int tr_rain_put_back(float *amt_found, int32_t *mod_found)
{
    int32_t m = g_tr_rain_mod;
    const bool mok = __atomic_compare_exchange_n(tr_rain_force_word(), &m, g_tr_rain_mod_was, false, __ATOMIC_ACQ_REL,
                                                 __ATOMIC_ACQUIRE);
    uint32_t a = (uint32_t)tr_f(g_tr_rain_amt);
    const bool aok = __atomic_compare_exchange_n(tr_rain_amount_word(), &a, (uint32_t)tr_f(g_tr_rain_amt_was), false,
                                                 __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE);
    uint32_t f = (uint32_t)tr_f(g_tr_rain_amt);
    __atomic_compare_exchange_n((volatile uint32_t *)(uintptr_t)(GAME_BASE + GB(TR_VA_RAIN_FREEZE)), &f,
                                (uint32_t)tr_f(g_tr_rain_amt_was), false, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE);
    *amt_found = tr_u2f(a), *mod_found = m;
    return (mok ? 1 : 0) + (aok ? 2 : 0);
}
/* with the spin lock held: ours put back (-1: none were ours, else tr_rain_put_back's) */
static int tr_rain_restore(float *amt_found, int32_t *mod_found)
{
    if (!__atomic_exchange_n(&g_tr_rain_on, 0, __ATOMIC_ACQ_REL))
        return -1;
    return tr_rain_put_back(amt_found, mod_found);
}
/* the tick, with the spin lock held: ours put back, and the event for the log */
static void tr_rain_restore_ev(int by)
{
    float af = 0.f;
    int32_t mf = 0;
    const int r = tr_rain_restore(&af, &mf);
    if (r == 3)
        tr_ev_push(TR_EV_RAIN, TR_RAIN_EV_BACK, by, g_tr_rain_mod_was, g_tr_rain_amt, g_tr_rain_amt_was,
                   (float)g_tr_rain_mod);
    else if (r >= 0)
        tr_ev_push(TR_EV_RAIN, TR_RAIN_EV_LEFT, by, mf, g_tr_rain_amt, af, (float)g_tr_rain_mod, (float)r);
}
/* the tick: may the words be written now (TR_RAIN_OK or why not), and the rain modifier's index. Reads only what the
 * worker checked: the list while it is the one the index was found in, the freeze state's word while its pointer is
 * the one checked */
static int tr_rain_why_now(int32_t *mod)
{
    *mod = -1;
    const int32_t idx = __atomic_load_n(&g_tr_rmod_idx, __ATOMIC_ACQUIRE);
    if (idx < 0)
        return TR_RAIN_NO_MOD;
    const uint64_t list = *(volatile uint64_t *)(uintptr_t)(GAME_BASE + GB(TR_VA_TC_MODS));
    const uint32_t n = *(volatile uint32_t *)(uintptr_t)(GAME_BASE + GB(TR_VA_TC_MODS_N));
    if (list != g_tr_rmod_list || n != g_tr_rmod_n || (uint32_t)idx >= n ||
        *(volatile uint32_t *)(uintptr_t)(list + (uint64_t)idx * TR_TC_MOD_STRIDE) != TR_TC_MOD_RAIN)
        return TR_RAIN_NO_MOD;
    const uint64_t sp = *(volatile uint64_t *)(uintptr_t)(GAME_BASE + GB(TR_VA_TC_STATE_PTR));
    if (!sp || sp != g_tr_state_ptr)
        return TR_RAIN_NO_STATE;
    *mod = idx;
    return tr_rain_free(idx, tr_u2f(*tr_rain_amount_word()), *tr_rain_force_word(), *(volatile int32_t *)(uintptr_t)sp);
}
/* the tick, with the weather lock and the spin lock held: the amount, then the index, each over a value < 0 only */
static int tr_rain_write(int32_t mod, float amount)
{
    uint32_t a = *tr_rain_amount_word();
    int32_t m = *tr_rain_force_word();
    if (!(tr_u2f(a) < 0.f))
        return TR_RAIN_AMOUNT_SET;
    if (m >= 0)
        return TR_RAIN_FORCE_SET;
    if (!__atomic_compare_exchange_n(tr_rain_amount_word(), &a, (uint32_t)tr_f(amount), false, __ATOMIC_ACQ_REL,
                                     __ATOMIC_ACQUIRE))
        return TR_RAIN_AMOUNT_SET;
    if (!__atomic_compare_exchange_n(tr_rain_force_word(), &m, mod, false, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE))
    {
        uint32_t ours = (uint32_t)tr_f(amount);
        __atomic_compare_exchange_n(tr_rain_amount_word(), &ours, a, false, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE);
        return TR_RAIN_FORCE_SET;
    }
    g_tr_rain_amt = amount, g_tr_rain_amt_was = tr_u2f(a), g_tr_rain_mod = mod, g_tr_rain_mod_was = m;
    return TR_RAIN_OK;
}

/* the type table, read on the tick under the weather lock (the native reads the same): a hash's index, -1 none */
static int32_t tr_wx_find(uint32_t h, float *rain)
{
    const uint32_t nt = *(volatile uint32_t *)(uintptr_t)(GAME_BASE + GB(TR_VA_WX_NTYPES));
    const uint64_t tab = *(volatile uint64_t *)(uintptr_t)(GAME_BASE + GB(TR_VA_WX_TYPES));
    if (!tab || nt > 1024u)
        return -1;
    for (uint32_t i = 0; i < nt; i++)
    {
        const uint64_t e = tab + (uint64_t)i * TR_WX_TYPE_STRIDE;
        if (*(volatile uint32_t *)(uintptr_t)e != h)
            continue;
        const uint64_t v = *(volatile uint64_t *)(uintptr_t)(e + TR_WX_TYPE_VALS);
        *rain = v ? *(volatile float *)(uintptr_t)(v + TR_WX_VAL_RAIN) : -1.f;
        return (int32_t)i;
    }
    return -1;
}

/* round 2's actions: run the planned calls, each with its own zeroed copy of the cells; read one int (low 32 bits) */
static uint64_t tr_calls_run(const tr_call *k, int n, int want = -1) /* call want's return cell (-1: the last's) */
{
    uint64_t a[12], r[2] = {}, w = 0;
    for (int i = 0; i < n; i++)
    {
        memset(a, 0, sizeof(a));
        memcpy(a, k[i].a, sizeof(k[i].a));
        r[0] = r[1] = 0;
        tr_native(k[i].n, a, r);
        if (i == want)
            w = r[0];
    }
    return want < 0 ? r[0] : w;
}
/* the vehicle the player is in (2.3: IS_PED_IN_ANY_VEHICLE(ped, 0, 0, 0), then GET_VEHICLE_PED_IS_USING(ped, 0); a zero
 * reference counts as on foot): 1 and veh, or 0 */
static int tr_veh_of(const uint64_t ped[2], uint64_t veh[2])
{
    uint64_t a[12] = {}, r[2] = {};
    veh[0] = veh[1] = 0;
    a[0] = ped[0], a[1] = ped[1];
    tr_native(TR_N_IS_PED_IN_ANY_VEHICLE, a, r);
    if (!(uint8_t)r[0])
        return 0;
    memset(a, 0, sizeof(a)), a[0] = ped[0], a[1] = ped[1];
    tr_native(TR_N_GET_VEHICLE_PED_IS_USING, a, r);
    veh[0] = r[0], veh[1] = r[1];
    return tr_ent_set(veh);
}
static int32_t tr_read_ent_i(int nat, const uint64_t e[2], uint64_t v2 = 0, bool third = false)
{
    uint64_t a[12] = {}, r[2] = {};
    a[0] = e[0], a[1] = e[1];
    if (third)
        a[2] = v2;
    tr_native(nat, a, r);
    return (int32_t)(uint32_t)r[0];
}

static void tr_run(const tr_cmd &c, const uint64_t ped[2], uint64_t t0)
{
    /* what each command calls, found by the payload (the rows are greyed without it; this is the last check) */
    const uint64_t need = c.op == TR_OP_HOUR      ? TR_NEED_HOUR
                          : c.op == TR_OP_WEATHER  ? TR_NEED_WEATHER
                          : c.op == TR_OP_CLEAR    ? TR_NEED_CLEAR
                          : c.op == TR_OP_WAYPOINT ? TR_NEED_WAYPOINT
                          : c.op == TR_OP_SAVE     ? TR_NEED_POS
                          : c.op == TR_OP_HEAL     ? TR_NEED_HEAL
                          : c.op == TR_OP_WANTED   ? TR_NEED_WANTED
                          : c.op == TR_OP_REFILL   ? TR_NEED_REFILL
                          : c.op == TR_OP_REPAIR   ? TR_NEED_REPAIR
                          : c.op == TR_OP_FLIP     ? TR_NEED_FLIP
                          : c.op == TR_OP_SPAWN    ? TR_NEED_SPAWN
                          : c.op == TR_OP_WSET     ? TR_NEED_WSET
                          : c.op == TR_OP_WASH     ? TR_NEED_WASH
                                                   : TR_NEED_GATE; /* GOTO, PLACE: tr_teleport checks its own; SEASON */
    if (!tr_bound(need))
        return tr_ev_push(c.op >= TR_OP_HEAL ? TR_EV_ACT_REFUSED : TR_EV_TP_REFUSED, c.op >= TR_OP_HEAL ? (int32_t)c.op : 4,
                          (int32_t)c.op);
    uint64_t a[12] = {}, r[2];
    switch (c.op)
    {
    case TR_OP_HOUR:
    {
        const int h = *(volatile int32_t *)(uintptr_t)(GAME_BASE + GB(TR_VA_HOUR));
        const int m = *(volatile int32_t *)(uintptr_t)(GAME_BASE + GB(TR_VA_MINUTE));
        const int nh = tr_hour_step(h, c.a);
        a[0] = (uint32_t)nh, a[1] = (uint32_t)(m >= 0 && m < 60 ? m : 0), a[2] = 0, a[3] = 0; /* SET_CLOCK_TIME(h, m, 0, 0) */
        tr_native(TR_N_SET_CLOCK_TIME, a, r);
        tr_ev_push(TR_EV_CLOCK, h, m, nh);
        break;
    }
    case TR_OP_WEATHER:
    {
        if (c.a < 0 || c.a >= TR_NWEATHER)
            break;
        /* SET_WEATHER_TYPE(hash, 1, 1, 0, 0.0f, 0, 1): the type now, and held - its index goes into the persist word,
         * which keeps the season's cycle out until Clear weather. With the weather lock held (recursive: the native
         * takes it again), the entry the hash names and the one the game's pairs send it to are looked up; when the
         * named one is to be used, the pairs' count is 0 for this one call and back before the lock is let go
         * (trainer_rows.h "where SET_WEATHER_TYPE lands"). A rain row (trainer_rows.h "the rain") first puts any rain
         * words of ours back, then lands on its own entry (THUNDER on THUNDERSTORM's) and writes the two words: the
         * rain modifier's index and the amount = that entry's own rain. When they may not be written: the tr7 type
         * (am_hurricane_au / am_hurricane), nothing written. After its own entry stayed dry once (the worker's 10 s
         * check): that type, with the words. Without the lock's checked bytes: the tr7 type, as the game sends it. */
        const int as = TR_RAIN_ROW_AS[c.a];
        int plan = TR_RAIN_PLAN_NONE, why = TR_RAIN_OK;
        uint32_t h = TR_WEATHER_HASH[c.a];
        float amount = -1.f;
        int32_t mod = -1;
        bool wrote = false;
        const int32_t was = *tr_wx_word();
        int32_t named = -1, game = -1, now = -1;
        float named_rain = -1.f, game_rain = -1.f;
        bool direct = false;
        if (g_tr_shared.season_ok)
        {
            void *const lock = (void *)(uintptr_t)(GAME_BASE + GB(TR_VA_WX_LOCK));
            ((void (*)(void *))(uintptr_t)(GAME_BASE + GB(TR_VA_LOCK_FN)))(lock);
            {
                tr_rain_guard g;
                tr_rain_restore_ev(TR_RAIN_BY_ROW);
                if (as >= 0)
                {
                    const int32_t own = tr_wx_find(TR_WEATHER_HASH[as], &amount);
                    why = own < 0 ? TR_RAIN_NO_ENTRY : !(amount > 0.f) ? TR_RAIN_DRY_ENTRY : tr_rain_why_now(&mod);
                    plan = tr_rain_plan(c.a, why, g_tr_rain_dry[c.a]);
                    if (plan != TR_RAIN_PLAN_FB)
                    {
                        why = tr_rain_write(mod, amount);
                        wrote = why == TR_RAIN_OK;
                        if (!wrote)
                            plan = TR_RAIN_PLAN_FB;
                    }
                    h = plan == TR_RAIN_PLAN_OWN ? TR_WEATHER_HASH[as] : tr_joaat(TR_WX_FALLBACK[c.a]);
                }
            }
            volatile uint32_t *const pn = (volatile uint32_t *)(uintptr_t)(GAME_BASE + GB(TR_VA_WX_REMAP_N));
            const uint32_t n = *pn;
            const uint32_t *const pairs = (const uint32_t *)(uintptr_t)*(volatile uint64_t *)(uintptr_t)(GAME_BASE + GB(TR_VA_WX_REMAP));
            if (n <= TR_WX_REMAP_MAX)
            {
                named = tr_wx_find(h, &named_rain);
                game = tr_wx_find(tr_wx_remap(h, pairs, n), &game_rain);
                direct = plan == TR_RAIN_PLAN_OWN ? named >= 0 && game != named
                                                  : tr_wx_direct(named, named_rain, game, game_rain) != 0;
            }
            if (direct)
                *pn = 0;
            a[0] = h, a[1] = 1, a[2] = 1, a[3] = 0, a[4] = tr_f(0.0f), a[5] = 0, a[6] = 1;
            tr_native(TR_N_SET_WEATHER_TYPE, a, r);
            if (direct)
                *pn = n;
            now = *tr_wx_word();
            if (wrote)
            {
                tr_rain_guard g;
                if (now >= 0)
                {
                    g_tr_rain_for = now;
                    __atomic_store_n(&g_tr_rain_on, 1, __ATOMIC_RELEASE);
                }
                else
                {
                    float af = 0.f;
                    int32_t mf = 0;
                    const int pb = tr_rain_put_back(&af, &mf);
                    if (pb == 3)
                        tr_ev_push(TR_EV_RAIN, TR_RAIN_EV_BACK, TR_RAIN_BY_NOLAND, g_tr_rain_mod_was, amount,
                                   g_tr_rain_amt_was, (float)mod);
                    else
                        tr_ev_push(TR_EV_RAIN, TR_RAIN_EV_LEFT, TR_RAIN_BY_NOLAND, mf, amount, af, (float)mod, (float)pb);
                    wrote = false;
                }
            }
            ((void (*)(void *))(uintptr_t)(GAME_BASE + GB(TR_VA_UNLOCK_FN)))(lock);
        }
        else
        {
            if (as >= 0)
                plan = TR_RAIN_PLAN_FB, why = TR_RAIN_NO_LOCK, h = tr_joaat(TR_WX_FALLBACK[c.a]);
            a[0] = h, a[1] = 1, a[2] = 1, a[3] = 0, a[4] = tr_f(0.0f), a[5] = 0, a[6] = 1;
            tr_native(TR_N_SET_WEATHER_TYPE, a, r);
            now = *tr_wx_word();
        }
        if (now >= 0)
            g_tr_wx_ours = now;
        tr_ev_push(TR_EV_WEATHER, c.a, was, now, (float)named, (float)game, wrote ? amount : -1.f,
                   (float)((direct ? 1 : 0) + 2 * plan + 16 * why + (c.x > 0.f ? 256 : 0)));
        if (wrote)
            tr_ev_push(TR_EV_RAIN, TR_RAIN_EV_SET, c.a, now, amount, g_tr_rain_amt_was, (float)mod,
                       (float)g_tr_rain_mod_was);
        break;
    }
    case TR_OP_CLEAR:
    {
        /* our rain words back first; then the game's two natives. The persist word stays when the type is not in the
         * season's forecast (0x14f29f0): then, if it is the type our Weather left, we let it go ourselves */
        {
            tr_rain_guard g;
            tr_rain_restore_ev(TR_RAIN_BY_CLEAR);
        }
        const int32_t was = *tr_wx_word();
        tr_native(TR_N_CLEAR_OVERRIDE_WEATHER, a, r);
        tr_native(TR_N_CLEAR_WEATHER_TYPE_PERSIST, a, r);
        const int32_t now = *tr_wx_word(), ours = g_tr_wx_ours;
        int let = 0;
        if (now >= 0 && now == ours)
            let = tr_wx_let_go(ours) ? 1 : 2;
        if (now < 0 || let == 1)
            g_tr_wx_ours = -1;
        tr_ev_push(TR_EV_CLEAR, was, now, let);
        break;
    }
    case TR_OP_WAYPOINT:
    {
        tr_native(TR_N_IS_WAYPOINT_ACTIVE, a, r);
        if (!(uint32_t)r[0])
        {
            tr_ev_push(TR_EV_TP_REFUSED, 3, 0);
            break;
        }
        tr_native(TR_N_GET_WAYPOINT_COORDS, a, r);
        const float wx = tr_cf(r[0], 0), wy = tr_cf(r[0], 1);
        float x, y, z, h;
        if (!tr_player_pos(ped, &x, &y, &z, &h) || !tr_num_ok(wx) || !tr_num_ok(wy))
            break;
        tr_teleport(ped, wx, wy, z, h, 0, t0); /* z: where the player is (the teleport finds the ground) */
        break;
    }
    case TR_OP_GOTO:
        tr_teleport(ped, c.x, c.y, c.z, c.h, 1 + c.a, t0);
        break;
    case TR_OP_PLACE: /* T13: as Go to slot, to one of the fixed places, heading 0 */
        if (c.a >= 0 && c.a < TR_NPLACE)
            tr_teleport(ped, TR_PLACES[c.a].x, TR_PLACES[c.a].y, TR_PLACES[c.a].z, 0.f, TR_TP_PLACE + c.a, t0);
        break;
    case TR_OP_SAVE:
    {
        float x, y, z, h;
        if (tr_player_pos(ped, &x, &y, &z, &h))
            tr_ev_push(TR_EV_SAVED, c.a, 0, 0, x, y, z, h);
        break;
    }
    case TR_OP_SEASON: /* ViceTuner's call (heap_patch.c), here on the script tick: the guards, then lock / set / unlock */
    {
        if (c.a <= TR_SEASON_GAME || c.a >= TR_NSEASON || !g_tr_shared.season_ok)
            break;
        const uint8_t ovr = *(volatile uint8_t *)(uintptr_t)(GAME_BASE + GB(TR_VA_WX_OVR));
        const int32_t force = *(volatile int32_t *)(uintptr_t)(GAME_BASE + GB(TR_VA_WX_FORCE));
        const int32_t script = *tr_wx_word();
        /* ViceTuner's three words, except the persist type our own Weather left: the season is set under it and our
         * weather stays on top (tr4run2: letting it go turned the sky sunny at once - the season's cycle walks its
         * own forecast, mostly dry types); Clear weather hands over to the season's cycle */
        const int hold = tr_wx_hold(ovr, force, script, g_tr_wx_ours);
        if (hold == TR_HOLD_GAME)
        {
            tr_ev_push(TR_EV_SEASON, c.a, 0, script, (float)ovr, (float)force);
            break;
        }
        void *const lock = (void *)(uintptr_t)(GAME_BASE + GB(TR_VA_WX_LOCK));
        ((void (*)(void *))(uintptr_t)(GAME_BASE + GB(TR_VA_LOCK_FN)))(lock);
        ((void (*)(uint32_t, uint32_t))(uintptr_t)(GAME_BASE + GB(TR_VA_SEASON_SET)))(TR_SEASON_SET[c.a], TR_SEASON_CYC[c.a]);
        ((void (*)(void *))(uintptr_t)(GAME_BASE + GB(TR_VA_UNLOCK_FN)))(lock);
        tr_ev_push(TR_EV_SEASON, c.a, hold == TR_HOLD_OURS ? 2 : 1, script);
        break;
    }
    case TR_OP_HEAL: /* 2.3: the maximum and the health, SET_ENTITY_HEALTH while alive, the health after for the log */
    {
        const int32_t max = tr_read_ent_i(TR_N_GET_ENTITY_MAX_HEALTH, ped, 0, true); /* (ped, 0) */
        const int32_t cur = tr_read_ent_i(TR_N_GET_ENTITY_HEALTH, ped);
        tr_call k[1];
        const int n = tr_plan_heal(ped, max, cur, k, 1);
        tr_calls_run(k, n);
        tr_ev_push(TR_EV_HEAL, cur, n > 0 ? tr_read_ent_i(TR_N_GET_ENTITY_HEALTH, ped) : cur, max, (float)n);
        break;
    }
    case TR_OP_WANTED: /* 2.3: clear, raise to the level asked for, read it back for the log */
    {
        tr_call k[2];
        const int n = tr_plan_wanted(ped, c.a, k, 2);
        tr_calls_run(k, n);
        tr_ev_push(TR_EV_WANTED, c.a, tr_read_ent_i(TR_N_GET_PLAYER_WANTED_LEVEL, ped), n);
        break;
    }
    case TR_OP_REFILL: /* 2.3: every ammo type to 9999 (the game keeps each at its maximum) */
    {
        tr_call k[TR_NAMMO];
        const int n = tr_plan_refill(ped, k, TR_NAMMO);
        tr_calls_run(k, n);
        tr_ev_push(TR_EV_REFILL, n);
        break;
    }
    case TR_OP_REPAIR: /* 2.3: only in a vehicle - fixed, then the three healths to 1.0 */
    case TR_OP_FLIP:   /* ... SET_VEHICLE_ON_GROUND_PROPERLY(veh, 1, 0, 0) */
    {
        uint64_t veh[2];
        tr_call k[4];
        const int n = !tr_veh_of(ped, veh) ? 0 : c.op == TR_OP_REPAIR ? tr_plan_repair(veh, k, 4) : tr_plan_flip(veh, k, 4);
        const uint64_t ret = tr_calls_run(k, n);
        tr_ev_push(c.op == TR_OP_REPAIR ? TR_EV_REPAIR : TR_EV_FLIP, n, (int32_t)(uint8_t)ret);
        break;
    }
    case TR_OP_WASH: /* T18: only in a vehicle - SET_VEHICLE_DIRT_LEVEL(veh, 0.0) */
    {
        uint64_t veh[2];
        tr_call k[1];
        const int n = tr_veh_of(ped, veh) ? tr_plan_wash(veh, k, 1) : 0;
        tr_calls_run(k, n);
        tr_ev_push(TR_EV_WASH, n);
        break;
    }
    case TR_OP_WSET: /* T12: the named set replaces what the player carries */
    {
        tr_call k[1];
        const int n = tr_plan_wset(ped, c.a, k, 1);
        tr_calls_run(k, n);
        tr_ev_push(TR_EV_WSET, c.a, n);
        break;
    }
    case TR_OP_SPAWN: /* 2.7: the state machine starts; tr_spawn_tick does the rest over the next ticks */
        if (!g_tr_shared.spawn_ok)
            tr_ev_push(TR_EV_SPAWN, TR_SPE_NOFN, c.a);
        else if (!tr_spawn_begin(&g_tr_sp, c.a))
            tr_ev_push(TR_EV_SPAWN, TR_SPE_BUSY, c.a);
        break;
    }
}

/* T9 Spawn's caller (2.7 point 2), on the thread the game reads the pad on (menu.inc menu_pad_hook, after its own
 * work, outside the pad lock): it takes the handed-over key, keeps the earlier cheat vehicle while the player rides
 * (or'ing "none" into its handle word, as the game's own code does at 0x537a395), calls the game's vehicle cheat
 * function, and says DONE. The function's bytes were checked by the payload (spawn_ok). More than 2 s after the
 * hand-over it is not called: the key is taken back (the tick then releases the model). */
static void tr_spawn_caller(void)
{
    uint64_t k = __atomic_load_n(&g_tr_spawn_go, __ATOMIC_ACQUIRE);
    if (k <= TR_SPAWN_DONE)
        return;
    const uint64_t t = g_tr_spawn_t, now = tsc();
    if (!g_tr_shared.spawn_ok || (now > t && TSC_NS(t, now) > TR_SPAWN_CALLER_NS))
    {
        (void)__atomic_compare_exchange_n(&g_tr_spawn_go, &k, 0ull, false, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE);
        return;
    }
    if (!__atomic_compare_exchange_n(&g_tr_spawn_go, &k, TR_SPAWN_TAKEN, false, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE))
        return; /* another pad-read thread, or the tick's take-back, was first */
    if (g_tr_spawn_keep)
        __atomic_or_fetch((volatile uint32_t *)(uintptr_t)(GAME_BASE + GB(TR_VA_SPAWN_WORD)), TR_SPAWN_NONE, __ATOMIC_SEQ_CST);
    const uint64_t t0 = tsc();
    ((void (*)(uint64_t))(uintptr_t)(GAME_BASE + GB(TR_VA_SPAWN_FN)))(k);
    g_tr_spawn_call_ns = TSC_NS(t0, tsc());
    __atomic_store_n(&g_tr_spawn_go, TR_SPAWN_DONE, __ATOMIC_RELEASE);
}

/* T9 Spawn, once a tick (2.7): the reads tr_spawn_reads asks for, the step's one call, the hand-over word. ok: the
 * screen is faded in and no teleport waits for its end (otherwise a load is given up and the model released) */
static void tr_spawn_tick(const uint64_t ped[2], uint64_t t0, bool ok)
{
    if (g_tr_sp.st == TR_SP_IDLE)
    {
        g_tr_spawn_st = TR_SP_IDLE;
        return;
    }
    if (!g_tr_spawn_base)
        g_tr_spawn_base = t0;
    tr_spawn_in in = {};
    in.now = TSC_NS(g_tr_spawn_base, t0), in.ok = ok, in.in_veh = -1;
    const uint32_t q = tr_spawn_reads(&g_tr_sp, ok);
    uint64_t a[12] = {}, r[2] = {};
    if (q & TR_SPQ_ISVEH)
    {
        a[0] = g_tr_sp.key; /* IS_MODEL_A_VEHICLE(key) */
        tr_native(TR_N_IS_MODEL_A_VEHICLE, a, r);
        in.is_vehicle = (uint8_t)r[0] ? 1 : 0;
    }
    if (q & TR_SPQ_LOADED)
    {
        memset(a, 0, sizeof(a)), a[0] = g_tr_sp.key; /* HAS_MODEL_LOADED(key) */
        tr_native(TR_N_HAS_MODEL_LOADED, a, r);
        in.loaded = (uint8_t)r[0] ? 1 : 0;
        uint64_t veh[2];
        if (in.loaded)
            in.in_veh = tr_veh_of(ped, veh);
        /* T9c: on foot, where the player stands and faces: the new vehicle is brought in front of it */
        if (in.loaded && in.in_veh == 0 && tr_bound(TR_NEED_SPAWN_BRING))
            in.stand_ok = tr_player_pos(ped, &in.stand[0], &in.stand[1], &in.stand[2], &in.stand[3]) ? 1 : 0;
    }
    float px = 0.f, py = 0.f, pz = 0.f, vx = 0.f, vy = 0.f, vz = 0.f; /* T9c: the player's and the vehicle's position */
    if (q & TR_SPQ_FIND) /* T9b: the model's closest vehicle around the player, not the one the player rides */
    {
        uint64_t c[4] = {ped[0], ped[1], 1, 0}, pos[2] = {}, veh[2] = {}, own[2];
        tr_native(TR_N_GET_ENTITY_COORDS, c, pos);
        px = tr_cf(pos[0], 0), py = tr_cf(pos[0], 1), pz = tr_cf(pos[1], 0);
        memset(a, 0, sizeof(a));
        float rad = TR_SPAWN_FIND_RADIUS;
        uint32_t radbits;
        memcpy(&radbits, &rad, 4);
        a[0] = pos[0], a[1] = pos[1], a[2] = radbits, a[3] = g_tr_sp.key, a[4] = TR_SPAWN_FIND_FLAGS;
        tr_native(TR_N_GET_CLOSEST_VEHICLE, a, veh);
        if (tr_ent_set(veh) && !(tr_veh_of(ped, own) && tr_ent_eq(veh, own)))
        {
            in.veh[0] = veh[0], in.veh[1] = veh[1];
            uint64_t e[4] = {veh[0], veh[1], 1, 0}, vp[2] = {};
            tr_native(TR_N_GET_ENTITY_COORDS, e, vp);
            vx = tr_cf(vp[0], 0), vy = tr_cf(vp[0], 1), vz = tr_cf(vp[1], 0);
        }
    }
    in.go = __atomic_load_n(&g_tr_spawn_go, __ATOMIC_ACQUIRE);
    in.can_ground = tr_bound(TR_NEED_SPAWN_GROUND);
    const int vi = g_tr_sp.vi;
    tr_spawn_out o;
    tr_spawn_step(&g_tr_sp, &in, &o);
    if (o.retract) /* 2 s and the caller has not taken it: take it back, unless it just did */
    {
        uint64_t want = g_tr_sp.key;
        if (__atomic_compare_exchange_n(&g_tr_spawn_go, &want, 0ull, false, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE))
            want = 0;
        in.go = want;
        tr_spawn_step(&g_tr_sp, &in, &o);
    }
    if (o.bring) /* T9c: SET_ENTITY_COORDS(veh, to, 0, 0, 0, 0, -1.0f), before it is put on its wheels */
    {
        uint64_t b[12] = {}, rb[2];
        b[0] = in.veh[0], b[1] = in.veh[1], b[2] = tr_xy(o.to[0], o.to[1]), b[3] = tr_f(o.to[2]), b[8] = tr_f(-1.0f);
        tr_native(TR_N_SET_ENTITY_COORDS, b, rb);
    }
    /* GROUNDED: call 0 is SET_VEHICLE_ON_GROUND_PROPERLY, its BOOL; otherwise the one call's cell */
    const uint64_t ret = tr_calls_run(o.c, o.n, o.ev == TR_SPE_GROUNDED ? 0 : -1);
    float vz_after = vz;
    static float s_vz_put = 0.f; /* T9c: its height right after the last time it was put down */
    if (o.ev == TR_SPE_GROUNDED && tr_ent_set(in.veh))
    {
        uint64_t e[4] = {in.veh[0], in.veh[1], 1, 0}, vp[2] = {};
        tr_native(TR_N_GET_ENTITY_COORDS, e, vp);
        vz_after = s_vz_put = tr_cf(vp[1], 0);
    }
    if (o.publish)
    {
        g_tr_spawn_keep = g_tr_sp.keep;
        g_tr_spawn_t = t0;
        __atomic_store_n(&g_tr_spawn_go, g_tr_sp.key, __ATOMIC_RELEASE);
    }
    if (o.clear)
        __atomic_store_n(&g_tr_spawn_go, 0ull, __ATOMIC_RELEASE);
    if (o.ev == TR_SPE_GROUNDED && o.gn == 1) /* T9c: where it was found, before anything moved it */
    {
        const float dx = vx - px, dy = vy - py;
        float d = dx * dx + dy * dy, m = d > 1.f ? d : 1.f; /* metres: a few Newton steps (no libm) */
        for (int i = 0; i < 20; i++)
            m = 0.5f * (m + d / m);
        tr_ev_push(TR_EV_SPAWN, TR_SPE_FOUND, vi, (int32_t)o.ms, d > 0.f ? m : 0.f, vz - pz, o.bring ? o.ahead : 0.f);
    }
    if (o.ev == TR_SPE_GROUNDED) /* x: the first or the second time, y: SET_VEHICLE_ON_GROUND_PROPERLY's BOOL, z / h:
                                  * its height before and right after (T9c) */
        tr_ev_push(TR_EV_SPAWN, o.ev, vi, (int32_t)o.ms, (float)o.gn, (float)(uint8_t)ret, vz, vz_after);
    else if (o.ev == TR_SPE_SETTLED) /* T9c: x its height now, y right after the last time, z the player's */
        tr_ev_push(TR_EV_SPAWN, o.ev, vi, (int32_t)o.ms, vz, s_vz_put, pz);
    else if (o.ev)
        tr_ev_push(TR_EV_SPAWN, o.ev, vi, (int32_t)o.ms, (float)g_tr_sp.keep,
                   o.ev == TR_SPE_DONE ? (float)(g_tr_spawn_call_ns / 1000000ull) : 0.f);
    g_tr_spawn_st = g_tr_sp.st;
}

/* round 2's holds, once a passing tick (THIET-KE-TRAINER2.md 2.4): the reads the planner asks for, its calls, one
 * event when something changed. A BOOL comes back in the low 8 bits, an int in the low 32, a float's bits in the
 * low 32. Each call gets its own zeroed 8-cell copy of the planned cells. */
static void tr_holds_tick(const uint64_t ped[2])
{
    const uint64_t t0 = tsc();
    if (__atomic_exchange_n(&g_tr_hreset, 0, __ATOMIC_ACQ_REL))
        memset(&g_tr_hst, 0, sizeof(g_tr_hst)), g_tr_jump_n = g_tr_jump_len = 0;
    tr_hwant w;
    bool any = false;
    for (int h = 0; h < TR_H_COUNT; h++)
        w.v[h] = __atomic_load_n(&g_tr_hwant[h], __ATOMIC_RELAXED), any |= w.v[h] || g_tr_hst.applied[h];
    if (!any && !tr_ent_set(g_tr_hst.on_veh) && !tr_ent_set(g_tr_hst.on_vspd))
    {
        g_tr_hst.tick++;
        g_tr_hold_live = 0;
        return; /* nothing on and nothing to undo: no read, no call */
    }
    tr_hctx cx = {};
    cx.ped[0] = ped[0], cx.ped[1] = ped[1], cx.in_veh = -1, cx.jumping = -1, cx.bound = g_tr_shared.bound;
    uint32_t q = tr_holds_reads(&g_tr_hst, &w, &cx);
    uint64_t a[8] = {}, r[2];
    cx.in_veh = 0;
    if (q & TR_Q_VEH)
    {
        a[0] = ped[0], a[1] = ped[1]; /* IS_PED_IN_ANY_VEHICLE(ped, 0, 0, 0) */
        tr_native(TR_N_IS_PED_IN_ANY_VEHICLE, a, r);
        if ((uint8_t)r[0])
        {
            memset(a, 0, sizeof(a)), a[0] = ped[0], a[1] = ped[1]; /* GET_VEHICLE_PED_IS_USING(ped, 0) */
            tr_native(TR_N_GET_VEHICLE_PED_IS_USING, a, r);
            cx.veh[0] = r[0], cx.veh[1] = r[1];
            cx.in_veh = tr_ent_set(cx.veh) ? 1 : 0;
        }
    }
    cx.jumping = 0;
    if (q & TR_Q_JUMPING)
    {
        memset(a, 0, sizeof(a)), a[0] = ped[0], a[1] = ped[1]; /* IS_PED_JUMPING(ped) */
        tr_native(TR_N_IS_PED_JUMPING, a, r);
        cx.jumping = (uint8_t)r[0] ? 1 : 0;
    }
    if (q & (TR_Q_VEH | TR_Q_JUMPING))
        q |= tr_holds_reads(&g_tr_hst, &w, &cx); /* now the old vehicle, and the jump's speed */
    if (q & TR_Q_SPEED)
    {
        memset(a, 0, sizeof(a)), a[0] = ped[0], a[1] = ped[1]; /* GET_ENTITY_SPEED_VECTOR(ped, 0): x | y << 32, z */
        tr_native(TR_N_GET_ENTITY_SPEED_VECTOR, a, r);
        cx.vel[0] = tr_cf(r[0], 0), cx.vel[1] = tr_cf(r[0], 1), cx.vel[2] = tr_cf(r[1], 0), cx.vel_ok = 1;
    }
    if (q & TR_Q_WANTED)
    {
        memset(a, 0, sizeof(a)), a[0] = ped[0], a[1] = ped[1];
        tr_native(TR_N_GET_PLAYER_WANTED_LEVEL, a, r);
        cx.wanted = (int32_t)(uint32_t)r[0];
    }
    if (q & TR_Q_MAXWANTED)
    {
        memset(a, 0, sizeof(a));
        tr_native(TR_N_GET_MAX_WANTED_LEVEL, a, r);
        cx.max_wanted_now = (int32_t)(uint32_t)r[0];
    }
    if (q & TR_Q_STAMINA)
    {
        memset(a, 0, sizeof(a)), a[0] = ped[0], a[1] = ped[1];
        tr_native(TR_N_GET_PED_MAX_STAMINA, a, r);
        cx.max_stamina = tr_cf(r[0], 0);
    }
    uint32_t ex = 0;
    for (int h = 0; h <= TR_H_COUNT + 1; h++) /* the old peds, then the two old vehicles */
    {
        const uint32_t bit = h < TR_H_COUNT ? TR_Q_OLD_PED(h) : h == TR_H_COUNT ? TR_Q_OLD_VEH : TR_Q_OLD_VSPD;
        if (!(q & bit))
            continue;
        const uint64_t *e = h < TR_H_COUNT ? g_tr_hst.on_ped[h] : h == TR_H_COUNT ? g_tr_hst.on_veh : g_tr_hst.on_vspd;
        memset(a, 0, sizeof(a)), a[0] = e[0], a[1] = e[1]; /* DOES_ENTITY_EXIST(the old one) */
        tr_native(TR_N_DOES_ENTITY_EXIST, a, r);
        if ((uint8_t)r[0])
            ex |= bit;
    }
    const int32_t mw_before = g_tr_hst.max_wanted;
    tr_hev ev;
    const int n = tr_holds_plan(&g_tr_hst, &w, &cx, ex, g_tr_hcalls, TR_HOLD_CALLS_MAX, &ev);
    if (n < 0 && !g_tr_hold_over)
        g_tr_hold_over = 1, tr_ev_push(TR_EV_HOLD_OVER, TR_HOLD_CALLS_MAX);
    for (int i = 0; i < n; i++)
    {
        memcpy(a, g_tr_hcalls[i].a, sizeof(a));
        tr_native(g_tr_hcalls[i].n, a, r);
        if (g_tr_hcalls[i].n == TR_N_SET_ENTITY_VELOCITY) /* T10: Super jump pushed */
        {
            if (!g_tr_jump_n)
                g_tr_jump_vz = cx.vel[2];
            g_tr_jump_n++;
        }
    }
    if (g_tr_hst.jump_ticks) /* one line a jump, when it ends (2.8's kill rule is judged from these and the screen) */
        g_tr_jump_len = g_tr_hst.jump_ticks;
    else if (g_tr_jump_len)
    {
        tr_ev_push(TR_EV_JUMP, (int32_t)g_tr_jump_n, (int32_t)g_tr_jump_len, 0, g_tr_jump_vz);
        g_tr_jump_n = g_tr_jump_len = 0;
    }
    if (ev.changed | ev.moved | ev.undone | ev.gone)
    {
        uint32_t lo = 0, hi = 0;
        for (int h = 0; h < TR_H_COUNT; h++)
            if (h < 8)
                lo |= (uint32_t)(g_tr_hst.applied[h] & 15u) << (4 * h);
            else
                hi |= (uint32_t)(g_tr_hst.applied[h] & 15u) << (4 * (h - 8));
        const int32_t mw = g_tr_hst.applied[TR_H_NOWANTED] ? g_tr_hst.max_wanted : mw_before;
        tr_ev_push(TR_EV_HOLD, (int32_t)(ev.changed | (uint32_t)ev.moved << 16),
                   (int32_t)(ev.undone | (uint32_t)ev.gone << 16), (int32_t)lo, tr_u2f(hi), (float)mw,
                   (float)(cx.in_veh > 0));
    }
    g_tr_hst.tick++;
    int live = 0;
    for (int h = 0; h < TR_H_COUNT; h++)
        live |= g_tr_hst.applied[h] != 0;
    g_tr_hold_live = live;
    /* its own time (THIET-KE-TRAINER2.md risk 3: under 50 us), read and restarted by the worker */
    if (__atomic_exchange_n(&g_tr_hold_treset, 0, __ATOMIC_ACQ_REL))
        g_tr_hold_tsum = g_tr_hold_tmax = g_tr_hold_tn = g_tr_hold_calls = 0;
    const uint64_t dt = tsc() - t0;
    g_tr_hold_tsum = g_tr_hold_tsum + dt, g_tr_hold_tn = g_tr_hold_tn + 1, g_tr_hold_calls = g_tr_hold_calls + (n > 0 ? n : 0);
    if (dt > g_tr_hold_tmax)
        g_tr_hold_tmax = dt;
}

static void tr_tick_body(uint64_t t0)
{
    /* (3) the story guard: the object the worker checked, its words read again now */
    const uint64_t obj = *(volatile uint64_t *)(uintptr_t)(GAME_BASE + GB(TR_VA_MODE_PTR));
    if (!obj || obj != g_tr_obj_ok || g_tr_latched)
        return;
    const uint32_t cur = *(volatile uint32_t *)(uintptr_t)(obj + TR_MODE_CUR_OFF);
    const uint32_t req = *(volatile uint32_t *)(uintptr_t)(obj + TR_MODE_REQ_OFF);
    const int m = tr_mode_decide(1, cur, req);
    if (m == TR_MODE_OTHER)
    {
        g_tr_latched = 1;
        tr_ev_push(TR_EV_MODE_OTHER, (int32_t)cur, (int32_t)req);
    }
    if (m != TR_MODE_STORY)
        return;
    /* (4) the player, then the screen */
    if (!tr_bound(TR_NEED_GATE))
        return;
    uint64_t a[2] = {}, ped[2];
    tr_native(TR_N_PLAYER_PED_ID, a, ped);
    if (!ped[0] && !ped[1])
        return;
    tr_tp_watch(t0); /* a teleport in progress fades the screen: watched before the faded-in test */
    uint64_t r[2];
    tr_native(TR_N_IS_SCREEN_FADED_IN, a, r);
    if ((uint32_t)r[0] != 1u)
    {
        tr_spawn_tick(ped, t0, false); /* T9: a load is given up during a fade */
        return;
    }
    g_tr_cmd_t = t0;
    /* (5a) round 2's holds: not while a teleport waits for its end */
    if (g_tr_tp_phase != 1)
        tr_holds_tick(ped);
    /* (5) at most one command */
    const uint32_t rd = g_tr_qr;
    if (rd != __atomic_load_n(&g_tr_qw, __ATOMIC_ACQUIRE))
    {
        const tr_cmd c = g_tr_q[rd % 16u];
        __atomic_store_n(&g_tr_qr, rd + 1u, __ATOMIC_RELEASE);
        if (TSC_NS(c.t, t0) > TR_CMD_MAX_AGE_NS)
            tr_ev_push(TR_EV_DROPPED, (int32_t)c.op, (int32_t)(TSC_NS(c.t, t0) / 1000000ull));
        else
            tr_run(c, ped, t0);
    }
    /* (5b) T9 Spawn: its step (a Cross above starts it this same tick) */
    tr_spawn_tick(ped, t0, g_tr_tp_phase != 1);
    /* (6) what the page shows: the waypoint, only while the page is open */
    if (g_menu_open && g_menu_page == MD_TR && tr_bound(TR_BIT(TR_N_IS_WAYPOINT_ACTIVE)))
    {
        tr_native(TR_N_IS_WAYPOINT_ACTIVE, a, r);
        g_tr_wp = (uint32_t)r[0] ? 1 : 0;
    }
    else
        g_tr_wp = -1;
    /* round 2: in a vehicle, only while VEHICLE is open (Repair and Flip upright greyed on foot, 3.8 rule 5) */
    if (g_menu_open && g_menu_page == MD_TRV && tr_bound(TR_NEED_VEH))
    {
        uint64_t veh[2];
        g_tr_in_veh = tr_veh_of(ped, veh);
    }
    else
        g_tr_in_veh = -1;
}

/* (1) once a game frame (the frame counter moved), (2) on one thread at a time */
extern "C" __attribute__((used)) void tr_tick(void)
{
    const int32_t fc = *(volatile int32_t *)(uintptr_t)(GAME_BASE + GB(TR_VA_FRAME));
    if (fc == g_tr_frame)
        return;
    if (__atomic_exchange_n(&g_tr_busy, 1, __ATOMIC_ACQUIRE))
        return;
    if (fc != g_tr_frame)
    {
        g_tr_frame = fc;
        const uint64_t t0 = tsc();
        tr_tick_body(t0);
        const uint64_t t1 = tsc();
        if (t1 - t0 > g_tr_tick_max)
            g_tr_tick_max = t1 - t0;
        g_tr_tick_t = t1;
        g_tr_ticks++;
    }
    __atomic_store_n(&g_tr_busy, 0, __ATOMIC_RELEASE);
}

/* anchor B: GET_GAME_TIMER itself (its id when asked, the timer), then the tick */
extern "C" __attribute__((used)) void tr_ggt_c(void *ctx)
{
    tr_nctx *c = (tr_nctx *)ctx;
    if (c->argc < 0)
        *c->args = TR_GGT_ID;
    *c->ret = (uint64_t)(int64_t) * (volatile int32_t *)(uintptr_t)(GAME_BASE + GB(TR_VA_TIMER));
    tr_tick();
}

/* ---- the worker's half (tr_poll, twice a second from menu_poll) ---- */
static volatile int g_tr_req_hour = 0;                       /* the pad: hours to add */
static volatile uint32_t g_tr_req_weather = 0, g_tr_req_clear = 0, g_tr_req_wp = 0, g_tr_req_goto = 0,
                         g_tr_req_save = 0, g_tr_req_switch = 0; /* the pad: presses */
static volatile int g_tr_freeze_want = 0;                    /* the Freeze time row (OFF at every launch) */
static volatile int g_tr_wpick = 0, g_tr_slot = 0;           /* the Weather and Slot rows' picks */
static volatile int g_tr_spick = 0;                          /* the Season row's pick (ViceTuner port V6) */
static volatile uint32_t g_tr_req_season = 0, g_tr_spick_n = 0; /* its Cross; its pick changed (written 1 s later) */
static volatile uint32_t g_tr_req_heal = 0, g_tr_req_wanted = 0; /* round 2: PLAYER's Heal and Wanted level presses */
static volatile uint32_t g_tr_req_refill = 0;                    /* ... WEAPONS' Refill ammo */
static volatile uint32_t g_tr_req_repair = 0, g_tr_req_flip = 0; /* ... VEHICLE's Repair and Flip upright */
static volatile uint32_t g_tr_req_spawn = 0;                     /* ... and Spawn (T9) */
static volatile uint32_t g_tr_req_wset = 0;                      /* WEAPONS' Weapon set (T12) */
static volatile uint32_t g_tr_req_place = 0, g_tr_req_wash = 0;  /* TRAINER's Go to place (T13), VEHICLE's Wash (T18) */
static volatile int g_tr_place_pick = 0; /* the Go to place pick: the first place at every launch, not saved */
static volatile int g_tr_wset_pick = 0; /* the Weapon set pick: the first set at every launch, not saved */
static volatile int g_tr_veh_pick = 0;      /* the Spawn pick, kept in /data/viceFx/ps5-fg-tr-vehicle (3.9) */
static volatile uint32_t g_tr_veh_pick_n = 0; /* ... its changes (written 1 s after the last) */
static volatile int g_tr_wanted_pick = 0; /* the Wanted level pick: 0 at every launch, not saved (3.9) */
/* the season asked for (the worker): calls at most TR_SEASON_TRIES, TR_SEASON_GAP_NS apart, until the cycle is on */
static int g_tr_season_want = TR_SEASON_GAME, g_tr_season_tries = 0;
static uint64_t g_tr_season_next = 0;
static bool g_tr_season_refused = false;
static volatile uint32_t g_tr_pick_n = 0;                    /* the weather pick changed (written 1 s later) */
static int g_tr_freeze_applied = 0, g_tr_freeze_saved = 0;
static tr_slot g_tr_slots[TR_NSLOTS];
static char g_tr_slot_txt[TR_NSLOTS][24];
static char g_tr_clock_txt[2][8] = {"--.--", "--.--"};
static int g_tr_clock_k = 0;
static int g_tr_mode_w = -1;   /* the guard's last decision (the worker) */
static bool g_tr_story = false, g_tr_running = false, g_tr_words_ok = false;
static bool g_tr_sw_launch = false; /* /data/viceFx/ps5-fg-trainer at this launch */
static tr_page_state g_tr_ps = {};

static bool tr_writable(uint64_t p, uint64_t n)
{
    if (!sceKernelQueryMemoryProtection || p < 0x10000ull || p >= 0x0000800000000000ull)
        return false;
    void *start = nullptr, *end = nullptr;
    uint32_t prot = 0;
    if (sceKernelQueryMemoryProtection((void *)(uintptr_t)p, &start, &end, &prot) != 0)
        return false;
    return (prot & 3u) == 3u && (uint64_t)(uintptr_t)start <= p && p + n <= (uint64_t)(uintptr_t)end;
}
static void tr_write_file(const char *path, const char *text, size_t n)
{
    const int fd = open(path, O_WRONLY | O_CREAT | O_TRUNC, 0777);
    if (fd < 0)
    {
        flog(TR_LOG, "could not write %s\n", path);
        return;
    }
    (void)!write(fd, text, n);
    close(fd);
}
static void tr_slot_texts(void)
{
    for (int k = 0; k < TR_NSLOTS; k++)
        if (g_tr_slots[k].used)
            snprintf(g_tr_slot_txt[k], sizeof(g_tr_slot_txt[k]), "%d  %d %d", k + 1, (int)g_tr_slots[k].x,
                     (int)g_tr_slots[k].y);
        else
            snprintf(g_tr_slot_txt[k], sizeof(g_tr_slot_txt[k]), "%d  EMPTY", k + 1);
}

/* menu_install: tell the payload where the tick's entries are */
static void tr_publish(void)
{
    char s[160];
    const int n = tr_thunk_format(s, sizeof(s), (uint64_t)(uintptr_t)&tr_scriptcall_thunk,
                                  (uint64_t)(uintptr_t)&tr_ggt_entry, (uint64_t)(uintptr_t)&g_tr_shared);
    if (n > 0)
        tr_write_file(TR_THUNK_FILE, s, (size_t)n);
    g_tr_sw_launch = flag_on("trainer");
    g_tr_tp_direct = flag_on("tr-tp-direct");
    char buf[512];
    memset(g_tr_slots, 0, sizeof(g_tr_slots));
    if (menu_read_file(TR_SLOTS_FILE, buf, sizeof(buf)) >= 0)
        (void)tr_slots_parse(buf, g_tr_slots);
    tr_slot_texts();
    if (menu_read_file(TR_WEATHER_FILE, buf, sizeof(buf)) >= 0)
        g_tr_wpick = tr_weather_parse(buf);
    if (menu_read_file(TR_SEASON_FILE, buf, sizeof(buf)) >= 0)
        g_tr_spick = tr_season_parse(buf);
    if (menu_read_file(TR_VEHICLE_FILE, buf, sizeof(buf)) >= 0)
        g_tr_veh_pick = tr_veh_parse(buf);
    int used = 0;
    for (int k = 0; k < TR_NSLOTS; k++)
        used += g_tr_slots[k].used;
    flog(TR_LOG, "trainer (test) for %s: thunk %p, ggt %p, shared %p%s; script tick %s%s; %d of %d slots hold a place; "
                 "weather pick %s; season pick %s; vehicle pick %s\n",
         TR_GAME_VER, (void *)&tr_scriptcall_thunk, (void *)&tr_ggt_entry, (void *)&g_tr_shared,
         n > 0 ? "" : " (NOT written to " TR_THUNK_FILE ")", g_tr_sw_launch ? "switched on (/data/viceFx/ps5-fg-trainer)" : "off",
         g_tr_tp_direct ? ", teleports through SET_ENTITY_COORDS (tr-tp-direct)" : "", used, TR_NSLOTS,
         TR_WEATHER_NAMES[g_tr_wpick], TR_SEASON_NAMES[g_tr_spick], TR_VEHS[g_tr_veh_pick].name);
    flog("/data/viceFx/ps5-framegen-logs/ps5-worker.txt", "trainer: script tick %s; its log is ps5-trainer.txt\n",
         g_tr_sw_launch ? "switched on" : "off");
    tr_page_state ps = {};
    ps.state = TR_ST_NOTSTORY, ps.why = TR_WHY_NOT_STORY, ps.clock = g_tr_clock_txt[0];
    ps.light_shown = tc_row_shown() ? 1 : 0, ps.light_val = tc_row_val(), ps.light_rs = tc_row_rs(); /* tclight.inc */
    for (int k = 0; k < TR_NSLOTS; k++)
        ps.slot_used[k] = g_tr_slots[k].used != 0, ps.slot_txt[k] = g_tr_slot_txt[k];
    md_build_tr_page(ps); /* before the pad hook and the first poll: the page always has its rows */
}

/* the story guard on the worker: the object pointer, its two words (readable?), the frame counter moving */
static void tr_guard(uint64_t now)
{
    uint64_t obj = 0;
    uint32_t cur = 0, req = 0;
    int m = TR_MODE_NOOBJ;
    if (mgg_readable(GAME_BASE + GB(TR_VA_MODE_PTR), 8))
        obj = *(volatile uint64_t *)(uintptr_t)(GAME_BASE + GB(TR_VA_MODE_PTR));
    if (obj && mgg_readable(obj + TR_MODE_CUR_OFF, 12))
    {
        cur = *(volatile uint32_t *)(uintptr_t)(obj + TR_MODE_CUR_OFF);
        req = *(volatile uint32_t *)(uintptr_t)(obj + TR_MODE_REQ_OFF);
        m = tr_mode_decide(1, cur, req);
    }
    if (m == TR_MODE_OTHER)
        g_tr_latched = 1;
    g_tr_obj_ok = m == TR_MODE_STORY ? obj : 0;
    if (m != g_tr_mode_w)
    {
        static const char *const NAMES[4] = {"no game-mode object yet", "wait", "story", "another mode: off until the game closes"};
        flog(TR_LOG, "trainer: mode cur=%08x req=%08x -> %s\n", cur, req, NAMES[m]);
        g_tr_mode_w = m;
    }
    g_tr_story = m == TR_MODE_STORY && !g_tr_latched;
    static int32_t fc_seen = 0;
    static uint64_t fc_t = 0;
    const int32_t fc = *(volatile int32_t *)(uintptr_t)(GAME_BASE + GB(TR_VA_FRAME));
    if (fc != fc_seen || !fc_t)
        fc_seen = fc, fc_t = now;
    g_tr_running = TSC_NS(fc_t, now) < 1000000000ull;
}

static bool tr_tick_ready(uint64_t now)
{
    const uint64_t t = g_tr_tick_t;
    return g_tr_shared.anchor && t && now >= t && TSC_NS(t, now) < TR_TICK_LOST_NS;
}

/* ---- the weather words on the worker (only once the tick ran a Weather, Clear or Season, or with the tick READY):
 * a report 10 s and 60 s after each of those, the row's types' own rain and the rain modifier once, who holds the
 * weather for the State row. Reads only, except putting our own rain words back (tr_rain_restore_by_worker). ---- */
static bool tr_season_cycle(uint32_t *cyc);
static bool g_tr_wx_ok = false; /* the words' pages were readable (checked once) */
static uint64_t g_tr_wx_rep_t[2] = {0, 0};
static char g_tr_wx_rep_what[48] = "";
static bool tr_wx_words(void)
{
    static int checked = 0;
    if (!checked)
    {
        checked = 1;
        g_tr_wx_ok = mgg_readable(GAME_BASE + GB(TR_VA_WX_NTYPES), 0x40) && mgg_readable(GAME_BASE + GB(TR_VA_WX_PREV), 0x80) &&
                     mgg_readable(GAME_BASE + GB(TR_VA_TC_RAIN_MOD), 4) &&
                     mgg_readable(GAME_BASE + GB(TR_VA_TC_FRAME), (tc_lay_now()->vars + 1u) * 4u) &&
                     mgg_readable(GAME_BASE + GB(TR_VA_TC_RAIN_STR), TR_VA_RAIN_MOD_FORCE + 4u - TR_VA_TC_RAIN_STR) &&
                     mgg_readable(GAME_BASE + GB(TR_VA_TC_STATE_PTR), 8);
        if (!g_tr_wx_ok)
            flog(TR_LOG, "trainer: the weather words are not readable: no weather report\n");
    }
    return g_tr_wx_ok;
}
/* the game's name of a hash the rows know ("RAIN", "am_hurricane"), or nullptr */
static const char *tr_wx_name(uint32_t h)
{
    for (int r = 0; r < TR_NWEATHER; r++)
    {
        if (TR_WEATHER_HASH[r] == h)
            return TR_WEATHER_NAMES[r];
        if (TR_WX_FALLBACK[r] && tr_joaat(TR_WX_FALLBACK[r]) == h)
            return TR_WX_FALLBACK[r];
    }
    return nullptr;
}
/* a type's hash and its own rain value (-1 when not readable); false when the index is not a type */
static bool tr_wx_type(int32_t idx, uint32_t *hash, float *rain)
{
    const uint32_t nt = *(volatile uint32_t *)(uintptr_t)(GAME_BASE + GB(TR_VA_WX_NTYPES));
    if (idx < 0 || (uint32_t)idx >= nt || nt > 1024u)
        return false;
    const uint64_t tab = *(volatile uint64_t *)(uintptr_t)(GAME_BASE + GB(TR_VA_WX_TYPES));
    const uint64_t e = tab + (uint64_t)idx * TR_WX_TYPE_STRIDE;
    if (!tab || !mgg_readable(e, TR_WX_TYPE_STRIDE))
        return false;
    *hash = *(volatile uint32_t *)(uintptr_t)e;
    const uint64_t v = *(volatile uint64_t *)(uintptr_t)(e + TR_WX_TYPE_VALS);
    *rain = v && mgg_readable(v + TR_WX_VAL_RAIN, 4) ? *(volatile float *)(uintptr_t)(v + TR_WX_VAL_RAIN) : -1.f;
    return true;
}
/* "RAIN #12 (own rain 0.80)", or "#40 0x1234abcd (own rain 0.00)", or "none" */
static const char *tr_wx_type_txt(int32_t idx, char *buf, size_t n)
{
    uint32_t h = 0;
    float rain = -1.f;
    if (idx < 0 || !tr_wx_type(idx, &h, &rain))
    {
        snprintf(buf, n, idx < 0 ? "none" : "#%d (not a type)", (int)idx);
        return buf;
    }
    int k = 0;
    while (k < TR_NWEATHER && TR_WEATHER_HASH[k] != h)
        k++;
    const char *const nm = tr_wx_name(h);
    if (k < TR_NWEATHER)
        snprintf(buf, n, "%s #%d (own rain %.2f)", TR_WEATHER_NAMES[k], (int)idx, (double)rain);
    else
        snprintf(buf, n, "#%d %s%s%#x (own rain %.2f)", (int)idx, nm ? nm : "", nm ? " " : "", (unsigned)h, (double)rain);
    return buf;
}
/* the last Weather row the log saw and its plan (the worker's 10 s check), -1 after Clear weather */
static int g_tr_wx_last_row = -1, g_tr_wx_last_plan = TR_RAIN_PLAN_NONE;
static void tr_wx_report_at(const char *what, uint64_t now)
{
    snprintf(g_tr_wx_rep_what, sizeof(g_tr_wx_rep_what), "%s", what);
    g_tr_wx_rep_t[0] = now + NS_TO_TSC(10000000000ull), g_tr_wx_rep_t[1] = now + NS_TO_TSC(60000000000ull);
}
static void tr_wx_report(int secs)
{
    if (!tr_wx_words())
        return;
    const int32_t prev = *(volatile int32_t *)(uintptr_t)(GAME_BASE + GB(TR_VA_WX_PREV));
    const int32_t next = *(volatile int32_t *)(uintptr_t)(GAME_BASE + GB(TR_VA_WX_NEXT));
    const float interp = *(volatile float *)(uintptr_t)(GAME_BASE + GB(TR_VA_WX_INTERP));
    const float rain = *(volatile float *)(uintptr_t)(GAME_BASE + GB(TR_VA_WX_RAIN));
    const int32_t mod = *(volatile int32_t *)(uintptr_t)(GAME_BASE + GB(TR_VA_TC_RAIN_MOD));
    const uint8_t ovr = *(volatile uint8_t *)(uintptr_t)(GAME_BASE + GB(TR_VA_WX_OVR));
    const int32_t force = *(volatile int32_t *)(uintptr_t)(GAME_BASE + GB(TR_VA_WX_FORCE));
    const int32_t script = *tr_wx_word();
    const int32_t ours = g_tr_wx_ours;
    uint32_t cyc = 0;
    const bool known = tr_season_cycle(&cyc);
    int season = TR_SEASON_GAME;
    for (int k = 1; k < TR_NSEASON; k++)
        if (known && cyc == TR_SEASON_CYC[k])
            season = k;
    static const char *const HOLD[3] = {"none: the season's cycle runs", "OURS (the Weather row's)",
                                        "THE GAME'S (a mission or story script)"};
    const volatile float *const fr = (const volatile float *)(uintptr_t)(GAME_BASE + GB(TR_VA_TC_FRAME));
    const float slot = *(volatile float *)(uintptr_t)(GAME_BASE + GB(TR_VA_TC_RAIN_STR));
    const float amt = tr_u2f(*tr_rain_amount_word());
    const int32_t fmod = *tr_rain_force_word();
    const bool rain_ours = __atomic_load_n(&g_tr_rain_on, __ATOMIC_ACQUIRE) != 0;
    char pa[128], pb[128];
    flog(TR_LOG, "trainer: weather %d s after %s: %s -> %s at %.2f; rain level %.2f (GET_RAIN_LEVEL's word), time-cycle "
                 "rain modifier %d; frame: rain var %.2f, floor %.2f, block %.2f / %.2f, place %.2f, weight %.2f, lane y "
                 "%.2f; rain slot %.2f (weight x amount); rain words: amount %.2f, forced index %d (%s); hold %s (persist "
                 "%d, ours %d, override %u, forced %d); cycle %s%#x%s%s\n",
         secs, g_tr_wx_rep_what, tr_wx_type_txt(prev, pa, sizeof(pa)), tr_wx_type_txt(next, pb, sizeof(pb)),
         (double)interp, (double)rain, (int)mod, (double)fr[tc_var_now(TR_TC_VAR_RAIN)], (double)fr[tc_var_now(TR_TC_VAR_FLOOR)],
         (double)fr[tc_var_now(TR_TC_VAR_BLOCK_A)], (double)fr[tc_var_now(TR_TC_VAR_BLOCK_B)], (double)fr[tc_var_now(TR_TC_VAR_PLACE)],
         (double)fr[tc_var_now(TR_TC_VAR_WEIGHT)], (double)fr[tc_var_now(TR_TC_VAR_LANE_Y)], (double)slot, (double)amt, (int)fmod,
         rain_ours ? "ours" : amt < 0.f && fmod < 0 ? "the game's own, none" : "NOT ours: the game's",
         HOLD[tr_wx_hold(ovr, force, script, ours)], (int)script, (int)ours, (unsigned)ovr, (int)force,
         known ? "" : "(not readable) ", (unsigned)cyc, season ? " = season " : "", season ? TR_SEASON_NAMES[season] : "");
    /* 10 s after a rain row landed on its own entry with the words: still no rain there (the frame's weight var is 0,
     * so weight x amount is 0): the row goes to its fallback type with the same words from now on, pressed again now */
    const int row = g_tr_wx_last_row;
    if (secs == 10 && row >= 0 && row < TR_NWEATHER && g_tr_wx_last_plan == TR_RAIN_PLAN_OWN && rain_ours &&
        rain <= TR_RAIN_DRY_LEVEL && !g_tr_rain_dry[row])
    {
        g_tr_rain_dry[row] = 1;
        const bool q = tr_queue(tr_cmd{TR_OP_WEATHER, row, 1.f, 0, 0, 0, 0});
        flog(TR_LOG, "trainer: %s's own entry stays dry with the rain words set (rain slot %.2f = weight %.2f x amount "
                     "%.2f; level %.2f): from now on %s goes to %s with the same words%s\n",
             TR_WEATHER_NAMES[row], (double)slot, (double)fr[tc_var_now(TR_TC_VAR_WEIGHT)], (double)amt, (double)rain,
             TR_WEATHER_NAMES[row], TR_WX_FALLBACK[row], q ? "; pressed again for you now" : "; the queue is full: press it again");
    }
}
/* once, with the tick READY: each row's own entry and where the game's pairs send it, with their own rain; then every
 * type that carries rain of its own (the rest carry none) */
static void tr_wx_types_line(void)
{
    if (!tr_wx_words())
        return;
    static uint32_t hs[1024];
    static float rs[1024];
    const uint32_t nt0 = *(volatile uint32_t *)(uintptr_t)(GAME_BASE + GB(TR_VA_WX_NTYPES));
    const uint32_t nt = nt0 < 1024u ? nt0 : 1024u;
    for (uint32_t i = 0; i < nt; i++)
        if (!tr_wx_type((int32_t)i, &hs[i], &rs[i]))
            hs[i] = 0, rs[i] = -1.f;
    auto find = [&](uint32_t h) {
        for (uint32_t i = 0; i < nt; i++)
            if (hs[i] == h)
                return (int32_t)i;
        return (int32_t)-1;
    };
    const uint32_t np = *(volatile uint32_t *)(uintptr_t)(GAME_BASE + GB(TR_VA_WX_REMAP_N));
    const uint64_t pp = *(volatile uint64_t *)(uintptr_t)(GAME_BASE + GB(TR_VA_WX_REMAP));
    const bool pairs_ok = np <= TR_WX_REMAP_MAX && (np == 0 || (pp && mgg_readable(pp, (uint64_t)np * 8u)));
    char buf[900];
    int n = snprintf(buf, sizeof(buf), "trainer: weather types %u, the game's pairs %u%s; each row: its own entry -> "
                                       "where the pairs send it, own rain:",
                     (unsigned)nt0, (unsigned)np, pairs_ok ? "" : " (not readable)");
    for (int k = 0; k < TR_NWEATHER && n > 0 && n < (int)sizeof(buf); k++)
    {
        const int32_t a = find(TR_WEATHER_HASH[k]);
        const int32_t b = pairs_ok ? find(tr_wx_remap(TR_WEATHER_HASH[k], (const uint32_t *)(uintptr_t)pp, np)) : -1;
        n += snprintf(buf + n, sizeof(buf) - (size_t)n, " %s #%d %.2f -> #%d %.2f,", TR_WEATHER_NAMES[k], (int)a,
                      (double)(a >= 0 ? rs[a] : -1.f), (int)b, (double)(b >= 0 ? rs[b] : -1.f));
    }
    if (n > 0 && n < (int)sizeof(buf) && buf[n - 1] == ',')
        buf[n - 1] = 0;
    flog(TR_LOG, "%s\n", buf);
    int wet = 0;
    for (uint32_t i = 0; i < nt; i++)
        wet += rs[i] > 0.f;
    n = snprintf(buf, sizeof(buf), "trainer: weather types with rain of their own (%d of %u):", wet, (unsigned)nt0);
    for (uint32_t i = 0; i < nt; i++)
    {
        if (!(rs[i] > 0.f))
            continue;
        if (n > 760)
        {
            flog(TR_LOG, "%s\n", buf);
            n = snprintf(buf, sizeof(buf), "trainer: ... rain of their own:");
        }
        n += snprintf(buf + n, sizeof(buf) - (size_t)n, " #%u %#x %.2f", (unsigned)i, (unsigned)hs[i], (double)rs[i]);
    }
    flog(TR_LOG, "%s\n", buf);
    /* the rain rows: the entry each lands on, its own rain (the amount it writes), the fallback */
    n = snprintf(buf, sizeof(buf), "trainer: the rain rows (entry, amount = its own rain; else the fallback):");
    for (int k = 0; k < TR_NWEATHER && n > 0 && n < (int)sizeof(buf); k++)
    {
        const int as = TR_RAIN_ROW_AS[k];
        if (as < 0)
            continue;
        const int32_t e = find(TR_WEATHER_HASH[as]), f = find(tr_joaat(TR_WX_FALLBACK[k]));
        n += snprintf(buf + n, sizeof(buf) - (size_t)n, " %s -> %s%s #%d %.2f, else %s #%d;", TR_WEATHER_NAMES[k],
                      as == k ? "" : TR_WEATHER_NAMES[as], as == k ? "its own" : "'s", (int)e,
                      (double)(e >= 0 ? rs[e] : -1.f), TR_WX_FALLBACK[k], (int)f);
    }
    if (n > 0 && n < (int)sizeof(buf))
        snprintf(buf + n, sizeof(buf) - (size_t)n, " HURRICANE -> where the game's pairs send it (it rains by itself)");
    flog(TR_LOG, "%s\n", buf);
}

/* the rain words' lines (TR_EV_RAIN's fields; the worker's own put-back uses the same) */
static void tr_rain_log(int kind, int b, int32_t c, float x, float y, float z, float h)
{
    static const char *const BY[5] = {"another Weather row", "Clear weather", "the weather is no longer ours",
                                      "another game mode", "the call did not land"};
    const char *const by = b >= 0 && b < 5 ? BY[b] : "?";
    if (kind == TR_RAIN_EV_SET)
        flog(TR_LOG, "trainer: rain words SET for %s: amount override %.2f -> %.2f, forced rain modifier %d -> %d (over "
                     "the game's own values; they stay while persist type %d is ours)\n",
             b >= 0 && b < TR_NWEATHER ? TR_WEATHER_NAMES[b] : "?", (double)y, (double)x, (int)h, (int)z, (int)c);
    else if (kind == TR_RAIN_EV_BACK)
        flog(TR_LOG, "trainer: rain words PUT BACK (%s): amount override %.2f -> %.2f, forced rain modifier %d -> %d\n", by,
             (double)x, (double)y, (int)z, (int)c);
    else if (kind == TR_RAIN_EV_LEFT)
    {
        const int back = (int)h;
        char mt[96], at[96];
        if (back & 1)
            snprintf(mt, sizeof(mt), "the forced index held ours (%d): put back", (int)z);
        else
            snprintf(mt, sizeof(mt), "the forced index held %d, not ours (%d): left", (int)c, (int)z);
        if (back & 2)
            snprintf(at, sizeof(at), "the amount override held ours (%.2f): put back", (double)x);
        else
            snprintf(at, sizeof(at), "the amount override held %.2f, not ours (%.2f): left", (double)y, (double)x);
        flog(TR_LOG, "trainer: rain words NOT ALL OURS any more (%s): %s; %s\n", by, at, mt);
    }
}
/* the worker: the rain modifier in the game's loaded list (as 0x81fa333 finds it), checked again whenever the list,
 * its count or the freeze state's pointer move; the tick uses the index only while they are the ones checked here.
 * With ready_line: the line READY logs (the index, the words, whether the rain rows may write them). */
static void tr_rain_scan(bool ready_line)
{
    const uint32_t n = *(volatile uint32_t *)(uintptr_t)(GAME_BASE + GB(TR_VA_TC_MODS_N));
    const uint64_t list = *(volatile uint64_t *)(uintptr_t)(GAME_BASE + GB(TR_VA_TC_MODS));
    const uint64_t sp = *(volatile uint64_t *)(uintptr_t)(GAME_BASE + GB(TR_VA_TC_STATE_PTR));
    static uint64_t seen_list = 1, seen_sp = 1;
    static uint32_t seen_n = 0xFFFFFFFFu;
    static int moves = 0;
    if (!ready_line && list == seen_list && n == seen_n && sp == seen_sp)
        return;
    seen_list = list, seen_n = n, seen_sp = sp;
    __atomic_store_n(&g_tr_rmod_idx, -1, __ATOMIC_RELEASE);
    int32_t idx = -1;
    if (list && n <= TR_TC_MODS_MAX && mgg_readable(list, (uint64_t)n * TR_TC_MOD_STRIDE))
        idx = tr_tc_mod_find((const uint8_t *)(uintptr_t)list, n, TR_TC_MOD_RAIN);
    g_tr_state_ptr = sp && mgg_readable(sp, 4) ? sp : 0;
    g_tr_rmod_list = list;
    g_tr_rmod_n = n;
    __atomic_store_n(&g_tr_rmod_idx, idx, __ATOMIC_RELEASE);
    if (ready_line)
    {
        const int32_t state = g_tr_state_ptr ? *(volatile int32_t *)(uintptr_t)g_tr_state_ptr : 0;
        const float amt = tr_u2f(*tr_rain_amount_word());
        const int32_t force = *tr_rain_force_word();
        const float fz = *(volatile float *)(uintptr_t)(GAME_BASE + GB(TR_VA_RAIN_FREEZE));
        const int why = g_tr_state_ptr ? tr_rain_free(idx, amt, force, state) : TR_RAIN_NO_STATE;
        flog(TR_LOG, "trainer: rain: the time-cycle modifier list has %u entries at %#llx; the rain modifier %#x is entry "
                     "%d (the reports' \"time-cycle rain modifier\": one index for the whole game, not a field of the "
                     "types; the game makes it -1 while the time cycle gives no rain amount); the words: amount override "
                     "%.2f, forced index %d, freeze copy %.2f, freeze state %d -> %s%s\n",
             (unsigned)n, (unsigned long long)list, (unsigned)TR_TC_MOD_RAIN, (int)idx, (double)amt, (int)force,
             (double)fz, (int)state, why == TR_RAIN_OK ? "the rain rows may write them" : "the rain rows go to the "
                                                                                          "fallback: ",
             why == TR_RAIN_OK ? "" : TR_RAIN_WHY[why]);
    }
    else if (moves < 20)
    {
        moves++;
        flog(TR_LOG, "trainer: rain: the modifier list moved: %u entries at %#llx, the rain modifier entry %d; freeze "
                     "state pointer %#llx%s\n",
             (unsigned)n, (unsigned long long)list, (int)idx, (unsigned long long)g_tr_state_ptr,
             moves == 20 ? " (no more of these lines)" : "");
    }
}
/* the worker: our rain words back (the weather no longer ours, or another game mode), checked again under the lock */
static void tr_rain_restore_by_worker(int by)
{
    float af = 0.f, oa, wa;
    int32_t mf = 0, om, wm;
    int r;
    {
        tr_rain_guard g;
        if (!__atomic_load_n(&g_tr_rain_on, __ATOMIC_ACQUIRE) ||
            (by == TR_RAIN_BY_LOST && *tr_wx_word() == g_tr_rain_for))
            return;
        oa = g_tr_rain_amt, wa = g_tr_rain_amt_was, om = g_tr_rain_mod, wm = g_tr_rain_mod_was;
        r = tr_rain_restore(&af, &mf);
    }
    if (r == 3)
        tr_rain_log(TR_RAIN_EV_BACK, by, wm, oa, wa, (float)om, 0.f);
    else if (r >= 0)
        tr_rain_log(TR_RAIN_EV_LEFT, by, mf, oa, af, (float)om, (float)r);
}

/* the tick's events -> the log; a saved place -> the slots file */
static void tr_drain(void)
{
    static const char *const WHY[5] = {"", "a teleport is still running", "within 0.5 s of the last one",
                                       "no waypoint on the map", "its natives were not found"};
    while (g_tr_evr != __atomic_load_n(&g_tr_evw, __ATOMIC_ACQUIRE))
    {
        const tr_ev e = g_tr_ev[g_tr_evr % 32u];
        __atomic_store_n(&g_tr_evr, g_tr_evr + 1u, __ATOMIC_RELEASE);
        switch (e.code)
        {
        case TR_EV_CLOCK:
            flog(TR_LOG, "native SET_CLOCK_TIME argc=4: clock %02d:%02d -> %02d:%02d\n", e.a, e.b, e.c, e.b);
            break;
        case TR_EV_WEATHER:
        {
            if (e.a < 0 || e.a >= TR_NWEATHER)
                break;
            const int named = (int)e.x, game = (int)e.y, code = (int)e.h;
            const int plan = (code >> 1) & 7, why = (code >> 4) & 15, again = (code >> 8) & 1;
            const int as = TR_RAIN_ROW_AS[e.a];
            const uint32_t h = plan == TR_RAIN_PLAN_OWN    ? TR_WEATHER_HASH[as]
                               : plan != TR_RAIN_PLAN_NONE ? tr_joaat(TR_WX_FALLBACK[e.a])
                                                           : TR_WEATHER_HASH[e.a];
            char how[200] = "", where[96], landed[128];
            if (plan == TR_RAIN_PLAN_OWN)
                snprintf(how, sizeof(how), " -> %s%s with the rain words (amount %.2f = its own rain)",
                         as == e.a ? "its own entry" : TR_WEATHER_NAMES[as], as == e.a ? "" : "'s entry (its own rain is 0)",
                         (double)e.z);
            else if (plan == TR_RAIN_PLAN_FB_AMT)
                snprintf(how, sizeof(how), " -> %s with the rain words (amount %.2f, %s's own rain): its own entry "
                                           "stayed dry at this launch%s",
                         TR_WX_FALLBACK[e.a], (double)e.z, TR_WEATHER_NAMES[as], again ? "; pressed again for you" : "");
            else if (plan == TR_RAIN_PLAN_FB)
                snprintf(how, sizeof(how), " -> %s, no rain words (%s): the tr7 mapping", TR_WX_FALLBACK[e.a],
                         why >= 0 && why < TR_RAIN_NWHY ? TR_RAIN_WHY[why] : "?");
            if (named < 0 && game < 0)
                snprintf(where, sizeof(where), "the game's pairs not looked at");
            else if (code & 1)
                snprintf(where, sizeof(where), "entry #%d, the game's pairs send it to #%d: left out for this call",
                         named, game);
            else
                snprintf(where, sizeof(where), "entry #%d, the game's pairs send it to #%d: kept", named, game);
            flog(TR_LOG, "native SET_WEATHER_TYPE argc=7 (%#x, 1, 1, 0, 0.0, 0, 1): %s%s (%s); landed on %s; persist "
                         "word %d -> %d%s\n",
                 (unsigned)h, TR_WEATHER_NAMES[e.a], how, where, tr_wx_type_txt(e.c, landed, sizeof(landed)), e.b, e.c,
                 e.c >= 0 ? " (held until Clear weather; a Season goes under it)"
                          : " (the type was not found: nothing changed)");
            g_tr_wx_last_row = e.a, g_tr_wx_last_plan = plan;
            char w[48];
            snprintf(w, sizeof(w), "Weather %s", TR_WEATHER_NAMES[e.a]);
            tr_wx_report_at(w, tsc());
            break;
        }
        case TR_EV_RAIN:
            tr_rain_log(e.a, e.b, e.c, e.x, e.y, e.z, e.h);
            break;
        case TR_EV_CLEAR:
            if (e.b < 0)
                flog(TR_LOG, "native CLEAR_OVERRIDE_WEATHER argc=0 + CLEAR_WEATHER_TYPE_PERSIST argc=0: persist word %d -> "
                             "-1, the game's weather back\n",
                     e.a);
            else if (e.c == 1)
                flog(TR_LOG, "native CLEAR_OVERRIDE_WEATHER argc=0 + CLEAR_WEATHER_TYPE_PERSIST argc=0: persist word %d -> "
                             "%d (the game keeps a type its season's forecast does not have); it was our Weather's: let go "
                             "(-1), the season's weather comes back\n",
                     e.a, e.b);
            else if (e.c == 2)
                flog(TR_LOG, "native CLEAR_OVERRIDE_WEATHER argc=0 + CLEAR_WEATHER_TYPE_PERSIST argc=0: persist word %d -> "
                             "%d, our Weather's, NOT let go (the weather lock's bytes were not found at this launch)\n",
                     e.a, e.b);
            else
                flog(TR_LOG, "native CLEAR_OVERRIDE_WEATHER argc=0 + CLEAR_WEATHER_TYPE_PERSIST argc=0: persist word %d -> "
                             "%d, not ours (a mission or story script holds the weather): left as it is\n",
                     e.a, e.b);
            g_tr_wx_last_row = -1, g_tr_wx_last_plan = TR_RAIN_PLAN_NONE;
            tr_wx_report_at("Clear weather", tsc());
            break;
        case TR_EV_TP:
            if (e.a >= TR_TP_PLACE && e.a < TR_TP_PLACE + TR_NPLACE)
                flog(TR_LOG, "tp: %s to %s (%s: %.2f %.2f %.2f)\n", e.b ? "SET_ENTITY_COORDS" : "START_PLAYER_TELEPORT",
                     TR_PLACES[e.a - TR_TP_PLACE].pill, TR_PLACES[e.a - TR_TP_PLACE].name, (double)e.x, (double)e.y,
                     (double)e.z);
            else if (e.a)
                flog(TR_LOG, "tp: %s to slot %d (%.2f %.2f %.2f, heading %.3f)\n",
                     e.b ? "SET_ENTITY_COORDS" : "START_PLAYER_TELEPORT", e.a, (double)e.x, (double)e.y, (double)e.z,
                     (double)e.h);
            else
                flog(TR_LOG, "tp: %s to the waypoint (%.2f %.2f, z %.2f where the player stands, heading %.3f)\n",
                     e.b ? "SET_ENTITY_COORDS" : "START_PLAYER_TELEPORT", (double)e.x, (double)e.y, (double)e.z,
                     (double)e.h);
            break;
        case TR_EV_TP_REFUSED:
            flog(TR_LOG, "tp: not now (%s)\n", WHY[e.a >= 0 && e.a < 5 ? e.a : 0]);
            break;
        case TR_EV_TP_END:
            if (e.a >= 0)
                flog(TR_LOG, "tp: START_PLAYER_TELEPORT active 1 -> 0 after %.1f s (%d frames active); generated frames "
                             "back %d frames later\n",
                     e.a / 1000.0, e.b, TR_TP_AFTER_FRAMES);
            else
                flog(TR_LOG, "tp: START_PLAYER_TELEPORT active never 1 within 1 s (the game refused it?)\n");
            break;
        case TR_EV_TP_CAP:
            flog(TR_LOG, "tp: still active after 5 s (%d frames): generated frames back anyway\n", e.a);
            break;
        case TR_EV_SAVED:
            if (e.a >= 0 && e.a < TR_NSLOTS)
            {
                g_tr_slots[e.a] = tr_slot{1, e.x, e.y, e.z, e.h};
                char buf[256];
                const int n = tr_slots_format(buf, sizeof(buf), g_tr_slots);
                if (n > 0)
                    tr_write_file(TR_SLOTS_FILE, buf, (size_t)n);
                tr_slot_texts();
                g_menu_change++; /* the Slot row's text changed (the page itself may not) */
                flog(TR_LOG, "slots: %d = %.2f %.2f %.2f heading %.3f (saved in %s)\n", e.a + 1, (double)e.x,
                     (double)e.y, (double)e.z, (double)e.h, TR_SLOTS_FILE);
            }
            break;
        case TR_EV_DROPPED:
            flog(TR_LOG, "command %d dropped: not run within %d ms (loading?)\n", e.a, e.b);
            break;
        case TR_EV_MODE_OTHER:
            flog(TR_LOG, "trainer: tick saw mode cur=%08x req=%08x -> another mode: off until the game closes\n",
                 (unsigned)e.a, (unsigned)e.b);
            break;
        case TR_EV_SEASON:
            if (e.a <= TR_SEASON_GAME || e.a >= TR_NSEASON)
                break;
            if (e.b)
            {
                g_tr_season_refused = false;
                if (e.b == 2)
                    flog(TR_LOG, "trainer: season %s set %#x cycle %#x under our Weather (type %d), which stays on top: "
                                 "Clear weather hands over to the season's cycle (try %d of %d)\n",
                         TR_SEASON_NAMES[e.a], TR_SEASON_SET[e.a], TR_SEASON_CYC[e.a], e.c, g_tr_season_tries,
                         TR_SEASON_TRIES);
                else
                    flog(TR_LOG, "trainer: season %s set %#x cycle %#x (try %d of %d)\n", TR_SEASON_NAMES[e.a],
                         TR_SEASON_SET[e.a], TR_SEASON_CYC[e.a], g_tr_season_tries, TR_SEASON_TRIES);
                char w[48];
                snprintf(w, sizeof(w), "Season %s", TR_SEASON_NAMES[e.a]);
                tr_wx_report_at(w, tsc());
            }
            else
            {
                if (g_tr_season_tries > 0)
                    g_tr_season_tries--; /* not a try: ViceTuner waits as well while the game holds the weather */
                if (!g_tr_season_refused)
                    flog(TR_LOG, "trainer: season %s not set: THE GAME holds the weather (override byte %d, forced type %d, "
                                 "persist type %d, ours %d): a mission or story script; asked again every 15 s - it goes "
                                 "through in free roam once the mission is over\n",
                         TR_SEASON_NAMES[e.a], (int)e.x, (int)e.y, e.c, (int)g_tr_wx_ours);
                g_tr_season_refused = true;
            }
            break;
        case TR_EV_HOLD: /* round 2 (THIET-KE-TRAINER2.md 2.10) */
        {
            g_tr_hold_changed = true; /* tr_poll: the holds' time over the next 10 s */
            const uint32_t changed = (uint32_t)e.a & 0xFFFFu, moved = (uint32_t)e.a >> 16;
            const uint32_t undone = (uint32_t)e.b & 0xFFFFu, gone = (uint32_t)e.b >> 16;
            const uint32_t lo = (uint32_t)e.c, hi = (uint32_t)tr_f(e.x);
            for (int h = 0; h < TR_H_COUNT; h++)
            {
                const uint32_t bit = 1u << h;
                const int v = (int)(h < 8 ? (lo >> (4 * h)) & 15u : (hi >> (4 * (h - 8))) & 15u);
                const bool veh = h == TR_H_VEHGOD || h == TR_H_TOPSPEED;
                if (changed & bit)
                {
                    char more[64] = "";
                    if (h == TR_H_NOWANTED)
                        snprintf(more, sizeof(more), " (max wanted %s %d)", v ? "was" : "back to", (int)e.y);
                    else if (veh && v && e.z == 0.f)
                        snprintf(more, sizeof(more), " (on foot: it takes the next vehicle you ride)");
                    else if (!v && (undone & bit))
                        snprintf(more, sizeof(more), veh ? " (the vehicle undone)" : " (the old ped undone too)");
                    else if (!v && (gone & bit))
                        snprintf(more, sizeof(more), veh ? " (the vehicle is gone)" : " (the old ped is gone)");
                    flog(TR_LOG, "hold: %s %s%s\n", TR_HOLD_NAME[h], tr_hold_val_name(h, v), more);
                }
                else if (moved & bit)
                    flog(TR_LOG, "hold: %s moved to the new %s (old %s %s)\n", TR_HOLD_NAME[h],
                         veh ? "vehicle" : "player ped", veh ? "one" : "ped", undone & bit ? "undone" : "gone");
                else if ((undone | gone) & bit)
                    flog(TR_LOG, "hold: %s left the vehicle (%s)\n", TR_HOLD_NAME[h],
                         undone & bit ? "undone" : "the vehicle is gone");
            }
            break;
        }
        case TR_EV_HOLD_OVER:
            flog(TR_LOG, "holds: the plan did not fit its %d calls: nothing written that tick (logged once)\n", e.a);
            break;
        case TR_EV_HEAL:
            if (e.x > 0.f)
                flog(TR_LOG, "heal: health %d -> %d (max %d)\n", e.a, e.b, e.c);
            else
                flog(TR_LOG, "heal: not done (health %d, max %d: %s)\n", e.a, e.c,
                     e.c <= 0 ? "the game gave no maximum" : "the player is down");
            break;
        case TR_EV_WANTED:
            flog(TR_LOG, "wanted: asked %d, now %d%s\n", e.a, e.b,
                 e.b == e.a ? "" : " (read in the same frame: the HUD shows whether the game took it)");
            break;
        case TR_EV_REFILL:
            flog(TR_LOG, "ammo: refilled %d types\n", e.a);
            break;
        case TR_EV_JUMP:
            if (e.a)
                flog(TR_LOG, "super jump: pushed upward on %d of the jump's %d ticks (going up at %.1f m/s, set to %.1f)\n",
                     e.a, e.b, (double)e.x, (double)TR_JUMP_VZ);
            else
                flog(TR_LOG, "super jump: a jump of %d ticks, not pushed (not going up when read)\n", e.b);
            break;
        case TR_EV_WSET:
        {
            const tr_wset &w = TR_WSETS[e.a >= 0 && e.a < TR_NWSET ? e.a : 0];
            if (e.b > 0)
                flog(TR_LOG, "weapon set: %s (%s, %#x) given: it replaces what the player carried; the save keeps it\n",
                     w.pill, w.name, w.hash);
            else
                flog(TR_LOG, "weapon set: not given (no player)\n");
            break;
        }
        case TR_EV_SPAWN:
        {
            const tr_veh &v = TR_VEHS[e.b >= 0 && e.b < TR_NVEH ? e.b : 0];
            static bool cheat_note = false;
            switch (e.a)
            {
            case TR_SPE_REQUESTED:
                flog(TR_LOG, "spawn: %s requested\n", v.pill);
                break;
            case TR_SPE_NOTVEH:
                flog(TR_LOG, "spawn: not a vehicle model 0x%016llx (%s): nothing called\n", (unsigned long long)v.key,
                     v.name);
                break;
            case TR_SPE_LOADED:
                flog(TR_LOG, "spawn: %s loaded in %d ms\n", v.pill, e.c);
                break;
            case TR_SPE_TIMEOUT:
                flog(TR_LOG, "spawn: model did not load in 6 s (%s): released\n", v.pill);
                break;
            case TR_SPE_ABORT:
                flog(TR_LOG, "spawn: %s stopped before the call (the screen faded or a teleport ran)\n", v.pill);
                break;
            case TR_SPE_DONE:
                flog(TR_LOG, "spawn: %s done (the game's function took %d ms%s)\n", v.pill, (int)e.y,
                     e.x > 0.f ? "; kept the earlier one: you were riding" : "");
                if (!cheat_note)
                    flog(TR_LOG, "spawn: whether the game marks the save as \"cheats used\" is not read here (no known "
                                 "place for it): look at the save, on a copy\n");
                cheat_note = true;
                break;
            case TR_SPE_NOCALLER:
                flog(TR_LOG, "spawn: caller did not run (%s, %d ms after the hand-over): released\n", v.pill, e.c);
                break;
            case TR_SPE_FOUND:
                if (e.z > 0.f)
                    flog(TR_LOG, "spawn: %s found %.1f m from you, %.1f m above you (%d ms after the call): brought %.0f m "
                                 "in front of where you stood\n", v.pill, (double)e.x, (double)e.y, e.c, (double)e.z);
                else
                    flog(TR_LOG, "spawn: %s found %.1f m from you, %.1f m above you (%d ms after the call): left where it "
                                 "is (you were riding, or where you stood was not read)\n", v.pill, (double)e.x,
                         (double)e.y, e.c);
                break;
            case TR_SPE_GROUNDED:
                flog(TR_LOG, "spawn: %s put on the ground and pushed down (%s time, %d ms after the call; the game says "
                             "%s; height %.2f -> %.2f)\n", v.pill, e.x > 1.5f ? "the second" : "the first", e.c,
                     e.y > 0.5f ? "placed" : "not placed", (double)e.z, (double)e.h);
                break;
            case TR_SPE_SETTLED:
                flog(TR_LOG, "spawn: %s %d ms after the call: height %.2f (%.2f right after it was put down, you at %.2f)%s\n",
                     v.pill, e.c, (double)e.x, (double)e.y, (double)e.z,
                     e.x - e.y > 0.5f || e.y - e.x > 0.5f ? ": it moved since" : "");
                break;
            case TR_SPE_NOTFOUND:
                flog(TR_LOG, "spawn: %s not seen within %d m of the player (%d ms after the call): left as the game "
                             "placed it\n", v.pill, (int)TR_SPAWN_FIND_RADIUS, e.c);
                break;
            case TR_SPE_BUSY:
                flog(TR_LOG, "spawn: busy (a spawn is in flight)\n");
                break;
            case TR_SPE_NOFN:
                flog(TR_LOG, "spawn: the game's vehicle function was not found at this launch (see ps5-fg-loader.txt): "
                             "not called\n");
                break;
            }
            break;
        }
        case TR_EV_REPAIR:
            flog(TR_LOG, e.a > 0 ? "repair: done\n" : "repair: not in a vehicle\n");
            break;
        case TR_EV_FLIP:
            if (e.a > 0)
                flog(TR_LOG, "flip: done (%d)\n", e.b);
            else
                flog(TR_LOG, "flip: not in a vehicle\n");
            break;
        case TR_EV_WASH:
            flog(TR_LOG, e.a > 0 ? "wash: done\n" : "wash: not in a vehicle\n");
            break;
        case TR_EV_ACT_REFUSED:
        {
            const int k = e.a - TR_OP_HEAL;
            const int nn = (int)(sizeof(TR_OP_NAMES2) / sizeof(TR_OP_NAMES2[0]));
            flog(TR_LOG, "%s: its natives were not found in this game version (the row is greyed)\n",
                 k >= 0 && k < nn ? TR_OP_NAMES2[k] : "action");
            break;
        }
        }
    }
}

/* the active weather cycle's hash (ViceTuner's walk, every step's memory checked first); false when not readable */
static bool tr_season_cycle(uint32_t *cyc)
{
    if (!mgg_readable(GAME_BASE + GB(TR_VA_CYC_ARR0), 0x18))
        return false;
    const uint64_t arr0 = *(volatile uint64_t *)(uintptr_t)(GAME_BASE + GB(TR_VA_CYC_ARR0));
    const uint16_t cnt0 = *(volatile uint16_t *)(uintptr_t)(GAME_BASE + GB(TR_VA_CYC_CNT0));
    const uint32_t idx0 = *(volatile uint32_t *)(uintptr_t)(GAME_BASE + GB(TR_VA_CYC_IDX0));
    const uint32_t idx1 = *(volatile uint32_t *)(uintptr_t)(GAME_BASE + GB(TR_VA_CYC_IDX1));
    const uint64_t e0 = tr_cycle_elem0(arr0, idx0, cnt0);
    if (!e0 || !mgg_readable(e0, 24))
        return false;
    const uint64_t arr1 = *(volatile uint64_t *)(uintptr_t)(e0 + 8);
    const uint16_t cnt1 = *(volatile uint16_t *)(uintptr_t)(e0 + 0x10);
    const uint64_t at = tr_cycle_at(arr1, idx1, cnt1);
    if (!at || !mgg_readable(at, 4))
        return false;
    *cyc = *(volatile uint32_t *)(uintptr_t)at;
    return true;
}

#if G6_FSR4_F4 && G6_FSR4_FG && G6_FSR4_LSFG
static bool f4t_build_to_come(void); /* fsr4/fsr4_f4t.inc (included later): LSFG's build is still to come */
#endif
/* F8.5: the launch's state for the payload (trainer_rows.h tr_quiet_decide), every poll */
static void tr_quiet_publish(uint64_t now)
{
    static uint64_t up_t = 0;
    static int last_q = -1;
    if (!up_t)
        up_t = now;
    const uint64_t busy = g_tr_busy_t;
    const uint64_t from = busy && busy > up_t ? busy : up_t;
    const uint64_t up_ms = TSC_NS(up_t, now) / 1000000ull;
    const uint64_t since_busy_ms = now > from ? TSC_NS(from, now) / 1000000ull : 0;
    int reset_open = 0, lsfg = 0;
#if G6_MVVIEW
    reset_open = g_ul_req_open || *(volatile uint8_t *)(uintptr_t)UL_RESET_PENDING != 0 ||
                 *(volatile uint8_t *)(uintptr_t)UL_IN_RESET != 0 || ul_menu_state() == 1;
#endif
#if G6_FSR4_F4 && G6_FSR4_FG && G6_FSR4_LSFG
    lsfg = f4t_build_to_come();
#endif
    const int q = tr_quiet_decide(up_ms, since_busy_ms, reset_open, lsfg);
    g_tr_shared.quiet_why = (uint32_t)q;
    g_tr_shared.quiet = q == TR_Q_SETTLED ? 1u : 0u;
    static uint64_t said_busy_t = 0;
    if (g_tr_shared.seen && !g_tr_shared.anchor) /* only while the payload waits on it */
    {
        if (q != last_q)
            flog(TR_LOG, "trainer: the launch, for the tick's jump (F8.5): %s (up %.1f s)\n", TR_Q_NAMES[q],
                 (double)up_ms / 1000.0);
        if (busy && busy != said_busy_t)
            flog(TR_LOG, "trainer: busy: %s took %u ms (up %.1f s)\n", g_tr_busy_at, g_tr_busy_ms,
                 (double)up_ms / 1000.0);
        said_busy_t = busy;
    }
    last_q = q;
}

static void tr_poll(void)
{
    const uint64_t now = tsc();
    static bool first = true;
    static bool words_logged = false;
    tr_quiet_publish(now);
    if (first)
    {
        first = false;
        g_tr_words_ok = mgg_readable(GAME_BASE + GB(TR_VA_HOUR), 16) && mgg_readable(GAME_BASE + GB(TR_VA_PAUSE), 1) &&
                        mgg_readable(GAME_BASE + GB(TR_VA_FRAME), 4);
    }
    if (!words_logged && g_tr_words_ok)
    {
        words_logged = true;
        flog(TR_LOG, "trainer: the clock words are readable (%02d:%02d:%02d, pause byte %u)\n",
             *(volatile int32_t *)(uintptr_t)(GAME_BASE + GB(TR_VA_HOUR)), *(volatile int32_t *)(uintptr_t)(GAME_BASE + GB(TR_VA_MINUTE)),
             *(volatile int32_t *)(uintptr_t)(GAME_BASE + GB(TR_VA_SECOND)), *(volatile uint8_t *)(uintptr_t)(GAME_BASE + GB(TR_VA_PAUSE)));
    }
    if (g_tr_words_ok)
        tr_guard(now);
    else
        g_tr_story = false, g_tr_running = false;
    const bool ready = tr_tick_ready(now);
    const bool step1 = g_tr_story && g_tr_running;

    /* the tick: its first run, then its rate once a minute */
    {
        static uint64_t seen = 0, rep_t = 0, rep_ticks = 0;
        static uint32_t anchor_logged = 0;
        const uint64_t ticks = g_tr_ticks;
        const uint32_t anchor = g_tr_shared.anchor;
        /* the payload's natives (THIET-KE-TRAINER2.md 2.10): once, when it has written them */
        static bool natives_logged = false;
        if (!natives_logged && g_tr_shared.seen)
        {
            natives_logged = true;
            const uint64_t b = g_tr_shared.bound;
            const int found = __builtin_popcountll(b & TR_ALL_BOUND);
            flog(TR_LOG, "trainer: natives %d known, %d found, %d missing\n", (int)TR_N_COUNT, found,
                 (int)TR_N_COUNT - found);
            for (int k = 0; k < TR_N_COUNT; k++)
                if (!(b & TR_BIT(k)))
                    flog(TR_LOG, "trainer: %s not found at %#x - its rows stay greyed\n", TR_NATIVES[k].name,
                         (unsigned)TR_NATIVES[k].va);
        }
        if (anchor && anchor != anchor_logged)
        {
            anchor_logged = anchor;
            flog(TR_LOG, "tick: %s (the payload put the jump in; %d natives found, mask %#llx)\n",
                 anchor == 2 ? "anchor B, GET_GAME_TIMER" : "anchor A, script_call",
                 __builtin_popcountll(g_tr_shared.bound), (unsigned long long)g_tr_shared.bound);
        }
        if (ticks && !seen)
        {
            flog(TR_LOG, "tick: first run at frame %d (%s)\n", (int)g_tr_frame, anchor == 2 ? "anchor B" : "anchor A");
            rep_t = now, rep_ticks = ticks;
        }
        seen = ticks;
        if (rep_t && TSC_NS(rep_t, now) >= 60000000000ull)
        {
            const double s = (double)TSC_NS(rep_t, now) / 1e9;
            flog(TR_LOG, "tick: %.0f/s, max %llu us; native calls %u (ped) %u (faded)\n", (double)(ticks - rep_ticks) / s,
                 (unsigned long long)(TSC_NS(0, g_tr_tick_max) / 1000ull), g_tr_ncalls[TR_N_PLAYER_PED_ID],
                 g_tr_ncalls[TR_N_IS_SCREEN_FADED_IN]);
            rep_t = now, rep_ticks = ticks, g_tr_tick_max = 0;
        }
    }
    tr_drain();
    /* round 2: the holds' own cost (THIET-KE-TRAINER2.md risk 3, budget 50 us a tick): over the 10 s after a change, then
     * once a minute while one is on */
    {
        static uint64_t win_t = 0, rep_at = 0;
        if (g_tr_hold_changed)
        {
            g_tr_hold_changed = false;
            __atomic_store_n(&g_tr_hold_treset, 1, __ATOMIC_RELEASE);
            win_t = now, rep_at = now + NS_TO_TSC(10000000000ull);
        }
        if ((rep_at && now >= rep_at) || (g_tr_hold_live && win_t && TSC_NS(win_t, now) >= 60000000000ull))
        {
            const uint64_t tn = g_tr_hold_tn, tsum = g_tr_hold_tsum, tmax = g_tr_hold_tmax, calls = g_tr_hold_calls;
            int on = 0;
            for (int h = 0; h < TR_H_COUNT; h++)
                on += g_tr_hwant[h] != 0;
            if (tn)
                flog(TR_LOG, "holds: %d on; %llu ticks in %.0f s, mean %.1f us, max %.1f us a tick; %llu native calls\n",
                     on, (unsigned long long)tn, (double)TSC_NS(win_t, now) / 1e9,
                     (double)TSC_NS(0, tsum) / 1000.0 / (double)tn, (double)TSC_NS(0, tmax) / 1000.0,
                     (unsigned long long)calls);
            __atomic_store_n(&g_tr_hold_treset, 1, __ATOMIC_RELEASE);
            win_t = g_tr_hold_live ? now : 0, rep_at = 0;
        }
    }

    /* the weather (trainer_rows.h "who holds the weather"), with the tick READY in story mode: the types once, our
     * hold dropped once the persist word is no longer ours, the reports due, who holds it for the State row */
    int wx_hold = TR_HOLD_NONE;
    if (ready && g_tr_story && tr_wx_words())
    {
        static bool types_logged = false;
        if (!types_logged)
            types_logged = true, tr_rain_scan(true), tr_wx_types_line();
        else
            tr_rain_scan(false);
        const uint8_t ovr = *(volatile uint8_t *)(uintptr_t)(GAME_BASE + GB(TR_VA_WX_OVR));
        const int32_t force = *(volatile int32_t *)(uintptr_t)(GAME_BASE + GB(TR_VA_WX_FORCE));
        const int32_t word = *tr_wx_word();
        /* our rain words follow the persist type they were written for */
        if (__atomic_load_n(&g_tr_rain_on, __ATOMIC_ACQUIRE) && word != g_tr_rain_for)
            tr_rain_restore_by_worker(TR_RAIN_BY_LOST);
        int32_t ours = g_tr_wx_ours;
        if (ours >= 0 && word != ours &&
            __atomic_compare_exchange_n(&g_tr_wx_ours, &ours, -1, false, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE))
            flog(TR_LOG, "trainer: our Weather's hold ended: the persist word is %d now (%s)\n", (int)word,
                 word < 0 ? "let go by the game" : "a mission or story script set its own type");
        for (int k = 0; k < 2; k++)
            if (g_tr_wx_rep_t[k] && now >= g_tr_wx_rep_t[k])
                g_tr_wx_rep_t[k] = 0, tr_wx_report(k ? 60 : 10);
        wx_hold = tr_wx_hold(ovr, force, word, g_tr_wx_ours);
        static int hold_logged = -1;
        if (wx_hold != hold_logged)
        {
            if (hold_logged >= 0 || wx_hold != TR_HOLD_NONE)
                flog(TR_LOG, "trainer: the weather is held by %s (override byte %u, forced type %d, persist type %d, ours "
                             "%d)\n",
                     wx_hold == TR_HOLD_GAME   ? "THE GAME: a mission or story script (Season waits; the State row says so)"
                     : wx_hold == TR_HOLD_OURS ? "our Weather row (Clear weather lets it go; a Season goes under it)"
                                               : "nobody now: the season's cycle runs",
                     (unsigned)ovr, (int)force, (int)word, (int)g_tr_wx_ours);
            hold_logged = wx_hold;
        }
    }

    /* another game mode latched the trainer off: our rain words back */
    if (g_tr_latched && __atomic_load_n(&g_tr_rain_on, __ATOMIC_ACQUIRE))
        tr_rain_restore_by_worker(TR_RAIN_BY_MODE);

    /* Hour: the native through the tick when it is READY, else the clock word itself */
    const int dh = __atomic_exchange_n(&g_tr_req_hour, 0, __ATOMIC_ACQ_REL);
    if (dh)
    {
        volatile int32_t *const hw = (volatile int32_t *)(uintptr_t)(GAME_BASE + GB(TR_VA_HOUR));
        const int h = hw[0], m = hw[1];
        if (!step1)
            flog(TR_LOG, "clock: not changed (%s)\n", !g_tr_story ? "not story mode" : "the game is paused or loading");
        else if (ready && tr_bound(TR_NEED_HOUR))
        {
            tr_cmd c = {TR_OP_HOUR, dh % 24, 0, 0, 0, 0, 0};
            if (!tr_queue(c))
                flog(TR_LOG, "clock: the command queue is full\n");
        }
        else if (!tr_writable(GAME_BASE + GB(TR_VA_HOUR), 4) || h < 0 || h > 23)
            flog(TR_LOG, "clock: the hour word is not writable or not an hour (%d): not changed\n", h);
        else
        {
            const int nh = tr_hour_step(h, dh);
            hw[0] = nh; /* one aligned 32-bit store; minutes and seconds stay */
            flog(TR_LOG, "clock %02d:%02d -> %02d:%02d (direct)\n", h, m, nh, m);
        }
    }
    /* Freeze time: ON stores 1 in the pause byte, OFF puts back what was there */
    const int fw = g_tr_freeze_want;
    if (fw != g_tr_freeze_applied)
    {
        volatile uint8_t *const pb = (volatile uint8_t *)(uintptr_t)(GAME_BASE + GB(TR_VA_PAUSE));
        if (fw && (!step1 || !tr_writable(GAME_BASE + GB(TR_VA_PAUSE), 1)))
        {
            flog(TR_LOG, "freeze: not now (%s)\n", !g_tr_story ? "not story mode" : !g_tr_running ? "the game is paused or loading" : "the byte is not writable");
            g_tr_freeze_want = 0, g_menu_change++;
        }
        else if (fw)
        {
            g_tr_freeze_saved = *pb;
            *pb = 1;
            g_tr_freeze_applied = 1;
            flog(TR_LOG, "freeze: byte %u -> 1\n", (unsigned)g_tr_freeze_saved);
        }
        else
        {
            const unsigned was = *pb;
            if (tr_writable(GAME_BASE + GB(TR_VA_PAUSE), 1))
                *pb = (uint8_t)g_tr_freeze_saved;
            g_tr_freeze_applied = 0;
            flog(TR_LOG, "freeze: byte %u -> %u\n", was, (unsigned)g_tr_freeze_saved);
        }
    }
    /* the rows that need the tick */
    {
        static uint32_t weather_seen = 0, clear_seen = 0, wp_seen = 0, goto_seen = 0, save_seen = 0;
        const uint32_t w = g_tr_req_weather, cl = g_tr_req_clear, wp = g_tr_req_wp, go = g_tr_req_goto,
                       sv = g_tr_req_save;
        const bool can = ready && g_tr_story;
        auto take = [&](uint32_t now_n, uint32_t &seen_n, const tr_cmd &c, const char *what) {
            if (now_n == seen_n)
                return;
            seen_n = now_n;
            if (!can)
                flog(TR_LOG, "%s: needs the script tick in story mode (state %s)\n", what, TR_STATE_NAMES[g_tr_ps.state]);
            else if (!tr_queue(c))
                flog(TR_LOG, "%s: the command queue is full\n", what);
        };
        const int k = g_tr_slot >= 0 && g_tr_slot < TR_NSLOTS ? g_tr_slot : 0;
        const int wi = g_tr_wpick >= 0 && g_tr_wpick < TR_NWEATHER ? g_tr_wpick : 0;
        take(w, weather_seen, tr_cmd{TR_OP_WEATHER, wi, 0, 0, 0, 0, 0}, "weather");
        take(cl, clear_seen, tr_cmd{TR_OP_CLEAR, 0, 0, 0, 0, 0, 0}, "clear weather");
        take(wp, wp_seen, tr_cmd{TR_OP_WAYPOINT, 0, 0, 0, 0, 0, 0}, "waypoint");
        if (go != goto_seen && !g_tr_slots[k].used)
            goto_seen = go, flog(TR_LOG, "go to slot %d: it is empty\n", k + 1);
        const tr_slot &sl = g_tr_slots[k];
        take(go, goto_seen, tr_cmd{TR_OP_GOTO, k, sl.x, sl.y, sl.z, sl.h, 0}, "go to slot");
        take(sv, save_seen, tr_cmd{TR_OP_SAVE, k, 0, 0, 0, 0, 0}, "save here");
        /* round 2's actions (THIET-KE-TRAINER2.md 2.3) */
        static uint32_t heal_seen = 0, wanted_seen = 0;
        const uint32_t he = g_tr_req_heal, wa = g_tr_req_wanted;
        take(he, heal_seen, tr_cmd{TR_OP_HEAL, 0, 0, 0, 0, 0, 0}, "heal");
        if (wa != wanted_seen && __atomic_load_n(&g_tr_hwant[TR_H_NOWANTED], __ATOMIC_ACQUIRE))
            wanted_seen = wa, flog(TR_LOG, "wanted: Never wanted is ON: switch it OFF first\n");
        const int wl = g_tr_wanted_pick >= 0 && g_tr_wanted_pick <= TR_WANTED_MAX ? g_tr_wanted_pick : 0;
        take(wa, wanted_seen, tr_cmd{TR_OP_WANTED, wl, 0, 0, 0, 0, 0}, "wanted");
        static uint32_t refill_seen = 0;
        take(g_tr_req_refill, refill_seen, tr_cmd{TR_OP_REFILL, 0, 0, 0, 0, 0, 0}, "ammo");
        static uint32_t repair_seen = 0, flip_seen = 0;
        take(g_tr_req_repair, repair_seen, tr_cmd{TR_OP_REPAIR, 0, 0, 0, 0, 0, 0}, "repair");
        take(g_tr_req_flip, flip_seen, tr_cmd{TR_OP_FLIP, 0, 0, 0, 0, 0, 0}, "flip");
        static uint32_t spawn_seen = 0;
        const int vp = g_tr_veh_pick >= 0 && g_tr_veh_pick < TR_NVEH ? g_tr_veh_pick : 0;
        take(g_tr_req_spawn, spawn_seen, tr_cmd{TR_OP_SPAWN, vp, 0, 0, 0, 0, 0}, "spawn");
        static uint32_t wset_seen = 0;
        const int ws = g_tr_wset_pick >= 0 && g_tr_wset_pick < TR_NWSET ? g_tr_wset_pick : 0;
        take(g_tr_req_wset, wset_seen, tr_cmd{TR_OP_WSET, ws, 0, 0, 0, 0, 0}, "weapon set");
        static uint32_t place_seen = 0, wash_seen = 0; /* T13, T18 */
        const int pl = g_tr_place_pick >= 0 && g_tr_place_pick < TR_NPLACE ? g_tr_place_pick : 0;
        take(g_tr_req_place, place_seen, tr_cmd{TR_OP_PLACE, pl, 0, 0, 0, 0, 0}, "go to place");
        take(g_tr_req_wash, wash_seen, tr_cmd{TR_OP_WASH, 0, 0, 0, 0, 0, 0}, "wash");
    }
    /* the weather pick: written 1 s after the last change (a pick, not an applied state) */
    {
        static uint32_t pick_seen = 0;
        static uint64_t pick_t = 0;
        const uint32_t pn = g_tr_pick_n;
        if (pn != pick_seen)
            pick_seen = pn, pick_t = now;
        else if (pick_t && TSC_NS(pick_t, now) > 1000000000ull)
        {
            pick_t = 0;
            char s[16];
            const int n = snprintf(s, sizeof(s), "%d\n", g_tr_wpick);
            tr_write_file(TR_WEATHER_FILE, s, (size_t)n);
        }
    }
    /* the Spawn pick (T9, 3.9): the model name, written 1 s after the last change */
    {
        static uint32_t vpick_seen = 0;
        static uint64_t vpick_t = 0;
        const uint32_t pn = g_tr_veh_pick_n;
        if (pn != vpick_seen)
            vpick_seen = pn, vpick_t = now;
        else if (vpick_t && TSC_NS(vpick_t, now) > 1000000000ull)
        {
            vpick_t = 0;
            char s[40];
            const int v = g_tr_veh_pick >= 0 && g_tr_veh_pick < TR_NVEH ? g_tr_veh_pick : 0;
            const int n = snprintf(s, sizeof(s), "%s\n", TR_VEHS[v].name);
            tr_write_file(TR_VEHICLE_FILE, s, (size_t)n);
        }
    }
    /* Season (ViceTuner port V6): Cross asks for the picked season; the tick calls the setter at most 3 times, 15 s
     * apart, until the active cycle is the one asked for. GAME: our tries stop (the story's season comes back when
     * the game sets it). The pick is written 1 s after the last change, like the weather's. */
    {
        static uint32_t req_seen = 0, spick_seen = 0;
        static uint64_t spick_t = 0;
        const uint32_t rq = g_tr_req_season;
        const int sp = g_tr_spick >= 0 && g_tr_spick < TR_NSEASON ? g_tr_spick : 0;
        if (rq != req_seen)
        {
            req_seen = rq;
            if (sp == TR_SEASON_GAME)
            {
                flog(TR_LOG, "trainer: season GAME: %s; the story's own season comes back when the game sets it\n",
                     g_tr_season_want != TR_SEASON_GAME ? "our tries stopped" : "nothing of ours runs");
                g_tr_season_want = TR_SEASON_GAME;
            }
            else if (!(ready && g_tr_story))
                flog(TR_LOG, "season: needs the script tick in story mode (state %s)\n", TR_STATE_NAMES[g_tr_ps.state]);
            else if (!g_tr_shared.season_ok)
                flog(TR_LOG, "season: the setter's bytes were not found at this launch (see ps5-fg-loader.txt): not set\n");
            else
                g_tr_season_want = sp, g_tr_season_tries = 0, g_tr_season_next = now, g_tr_season_refused = false;
        }
        if (g_tr_season_want != TR_SEASON_GAME && now >= g_tr_season_next && ready && g_tr_story)
        {
            const int w = g_tr_season_want;
            uint32_t cyc = 0;
            const bool known = tr_season_cycle(&cyc);
            if (known && cyc == TR_SEASON_CYC[w])
            {
                flog(TR_LOG, "trainer: season %s is on (cycle %#x)\n", TR_SEASON_NAMES[w], cyc);
                g_tr_season_want = TR_SEASON_GAME;
            }
            else if (g_tr_season_tries >= TR_SEASON_TRIES)
            {
                flog(TR_LOG, "trainer: season %s: still cycle %s%#x after %d tries: stopped (the game or a script sets "
                             "its own)\n",
                     TR_SEASON_NAMES[w], known ? "" : "(not readable) ", cyc, TR_SEASON_TRIES);
                g_tr_season_want = TR_SEASON_GAME;
            }
            else if (tr_queue(tr_cmd{TR_OP_SEASON, w, 0, 0, 0, 0, 0}))
                g_tr_season_tries++, g_tr_season_next = now + NS_TO_TSC(TR_SEASON_GAP_NS);
            else
                g_tr_season_next = now + NS_TO_TSC(1000000000ull); /* the queue is full: again in 1 s */
        }
        const uint32_t sn = g_tr_spick_n;
        if (sn != spick_seen)
            spick_seen = sn, spick_t = now;
        else if (spick_t && TSC_NS(spick_t, now) > 1000000000ull)
        {
            spick_t = 0;
            char s[16];
            const int n = snprintf(s, sizeof(s), "%d\n", sp);
            tr_write_file(TR_SEASON_FILE, s, (size_t)n);
        }
    }
    /* the State row's Cross: the switch for the next launch */
    {
        static uint32_t sw_seen = 0;
        const uint32_t sw = g_tr_req_switch;
        if (sw != sw_seen)
        {
            sw_seen = sw;
            const bool on = !flag_on("trainer");
            flag_set("trainer", on);
            flog(TR_LOG, "trainer: /data/viceFx/ps5-fg-trainer %s (applies at the next launch)\n", on ? "created" : "removed");
        }
    }
    /* round 2's holds: cleared without calling anything when the trainer leaves READY (THIET-KE-TRAINER2.md 2.4):
     * another game mode, not story mode, or the script tick stopped while the game's frames go on. A pause (the pause
     * menu, the map, a load: the frames stop as well) keeps them; the tick goes on with them afterwards. */
    {
        const char *const why = g_tr_latched           ? "another game mode"
                                : !g_tr_story          ? "left story mode"
                                : !ready && g_tr_running ? "the script tick stopped"
                                                       : nullptr;
        if (why)
        {
            /* T9: a model handed over and not yet taken is taken back (the tick then releases it) */
            uint64_t k = __atomic_load_n(&g_tr_spawn_go, __ATOMIC_ACQUIRE);
            if (k > TR_SPAWN_DONE &&
                __atomic_compare_exchange_n(&g_tr_spawn_go, &k, 0ull, false, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE))
                flog(TR_LOG, "spawn: taken back before the call: %s\n", why);
            bool any = false;
            for (int h = 0; h < TR_H_COUNT; h++)
                any |= __atomic_exchange_n(&g_tr_hwant[h], (uint8_t)0, __ATOMIC_ACQ_REL) != 0;
            if (any || g_tr_hold_live)
            {
                __atomic_store_n(&g_tr_hreset, 1, __ATOMIC_RELEASE);
                g_tr_hold_live = 0;
                flog(TR_LOG, "holds cleared: %s\n", why);
                g_menu_change++;
            }
        }
    }

    /* the page */
    tr_page_state s = {};
    const bool sw_now = flag_on("trainer");
    if (g_tr_latched)
        s.state = TR_ST_OFF, s.why = TR_WHY_OFF;
    else if (!g_tr_story)
        s.state = TR_ST_NOTSTORY, s.why = TR_WHY_NOT_STORY;
    else if (ready)
        s.state = TR_ST_READY, s.why = !sw_now ? TR_WHY_SW_GONE : wx_hold == TR_HOLD_GAME ? TR_WHY_WX_GAME : TR_WHY_READY;
    else
    {
        s.state = TR_ST_CLOCK;
        s.why = !g_tr_sw_launch ? (sw_now ? TR_WHY_SW_NEXT : TR_WHY_SW_OFF)
                : !g_tr_shared.anchor ? (!sw_now                                                          ? TR_WHY_SW_OFF
                                         : g_tr_shared.seen && g_tr_shared.fail == TR_FAIL_NONE ? TR_WHY_WAIT
                                                                                                : TR_WHY_NOT_IN)
                                      : TR_WHY_NO_TICK;
    }
    s.bound = g_tr_shared.bound;
    s.wp_none = g_tr_wp == 0;
    s.season_ok = g_tr_shared.season_ok != 0;
    s.spawn_ok = g_tr_shared.spawn_ok != 0;
    s.spawning = g_tr_spawn_st != TR_SP_IDLE;
    for (int k = 0; k < TR_NSLOTS; k++)
        s.slot_used[k] = g_tr_slots[k].used != 0, s.slot_txt[k] = g_tr_slot_txt[k];
    s.slot = g_tr_slot;
    for (int h = 0; h < TR_H_COUNT; h++) /* round 2: TRAINER's "N ON" pills */
        s.hold[h] = __atomic_load_n(&g_tr_hwant[h], __ATOMIC_ACQUIRE);
    s.freeze = g_tr_freeze_want != 0;
    s.in_veh = g_tr_in_veh;
    s.light_shown = tc_row_shown() ? 1 : 0, s.light_val = tc_row_val(), s.light_rs = tc_row_rs(); /* tclight.inc */
    {
        const int h = *(volatile int32_t *)(uintptr_t)(GAME_BASE + GB(TR_VA_HOUR));
        const int m = *(volatile int32_t *)(uintptr_t)(GAME_BASE + GB(TR_VA_MINUTE));
        char t[8];
        if (h >= 0 && h < 24 && m >= 0 && m < 60)
            snprintf(t, sizeof(t), "%02d.%02d", h, m);
        else
            snprintf(t, sizeof(t), "--.--");
        if (strcmp(t, g_tr_clock_txt[g_tr_clock_k]) != 0)
        {
            const int k = g_tr_clock_k ^ 1; /* the other buffer, then the pointer: the menu thread never sees half */
            memcpy(g_tr_clock_txt[k], t, sizeof(t));
            g_tr_clock_k = k;
        }
        s.clock = g_tr_clock_txt[g_tr_clock_k];
    }
    if (memcmp(&s, &g_tr_ps, sizeof(s)) != 0)
    {
        if (s.state != g_tr_ps.state || !g_tr_ps.clock)
            flog(TR_LOG, "trainer: state %s\n", TR_STATE_NAMES[s.state]);
        g_tr_ps = s;
        mpad_lock(); /* the pad reads the rows */
        md_build_tr_page(s);
        mpad_unlock();
        if (g_menu_open && (g_menu_page == MD_TR || MD_TR_IS_SUB(g_menu_page)))
            g_menu_change++;
    }
}
