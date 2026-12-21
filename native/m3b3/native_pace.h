/* I6 (issue 6, the FSR4-only mode): native pacing's pure pieces, kept apart so the host test
 * (tests/native_pace_test.cpp) builds them without the payload. loop_label_inline.inc uses them.
 *
 * With no generated frame and nothing of ours on the picture, the game's own flip already goes into its command
 * buffer (off_direct_ok, F7c's Mode OFF). Native pacing goes one step further: the flip hook skips our CPU pacing (the
 * TSC limiter and VideoOut's back-pressure spin) and the handle gets back a hardware flip rate that holds the game's
 * frame, as the unmodded game runs - VideoOut paces the flips on the vblank, not our TSC. The worker sets that rate
 * (sceVideoOutSetFlipRate is never called on the game's flip thread); design and review: ps5-fsr4-lite
 * THIET-KE-I6-FSR4-ONLY.md, PHAN-BIEN-I6.md.
 *
 * np_rate: the flip rate for the game's frame. k = game_vblanks(vb): the vblanks one game frame needs (0: the game's
 * rate is free - every vblank). VideoOut shows a flip at most every (rate + 1) vblanks and knows rates 0..2, so a frame
 * of 1, 2 or 3 vblanks has one (60 / 30 / 20 fps at 60 Hz, 120 / 60 / 40 at 120 Hz) and anything longer none (-1: 30
 * fps at 120 Hz is 4 vblanks - the limiter keeps it). Not the limiter's period: that one is g_gens', and 30 -> 60 held
 * at 120 Hz (g_hold2) never goes native anyway. Not the rate the game sets itself either (its three call sites cannot
 * be hooked): for the stock game, 30 at 60 Hz, both are 1.
 *
 * np_gate_step: the hook's entry delay. `ok` = this frame may go native. Native only after NP_ENTER_FRAMES such frames
 * in a row AND NP_ENTER_MS of them (a time, not only frames: 8 frames are a quarter second at 30 fps and nothing at
 * 120), so a banner or a menu that comes and goes does not toggle the flip rate; out at the first frame that is not ok.
 *
 * np_watch_fast: the speed watchdog (only while the game's rate is held, g_game_fps != 0: the stock game steps its
 * world per frame, so a flip rate VideoOut lost - an output mode switch, the game's VideoOut reset, VRR - would run it
 * at twice its speed). The last NP_WATCH entry-to-entry intervals of native frames add up to less than
 * NP_FAST_NUM / NP_FAST_DEN of NP_WATCH periods: too fast, out of native at once (the limiter takes that very frame).
 * A window of 32, not 8: after a hitch the game renders the frames its free buffers allow back to back, and 2 short
 * intervals in 8 would read as too fast; in 32 it takes 8, while a game at twice its speed is caught in ~13 frames.
 *
 * np_pend_step: VideoOut's queue (pending flips, read once a native frame, no spin) at NP_PEND_MAX or more for
 * NP_PEND_RUN native frames in a row: the game is not held by its flips - out.
 *
 * np_need_set: the worker sets the rate only when it is not known to be on the handle: the first frame, another
 * handle or rate, or more than `gap` ticks since the worker's last frame (a pause, a stall: anything may have set it
 * since). The rc is checked by the caller: a refusal takes native out until the next entry, NP_STRIKES of them - or of
 * the watchdog's exits - turn it off for the session. */
#pragma once
#include <stdint.h>

#define NP_ENTER_FRAMES 8u
#define NP_ENTER_MS 1000u
#define NP_WATCH 32u
#define NP_FAST_NUM 4u
#define NP_FAST_DEN 5u
#define NP_PEND_MAX 4
#define NP_PEND_RUN 8u
#define NP_STRIKES 3u
#define NP_SET_GAP_MS 500u

/* why a frame is not native (the first that holds, in this order); 0 = native */
enum np_why
{
    NPW_NATIVE = 0,
    NPW_COPY,    /* /data/viceFx/ps5-fg-off-copy: F7c's copies even with nothing on top */
    NPW_GENS,    /* generated frames (Mode / Frame gen on) */
    NPW_HOLD2,   /* 30 -> 60 held at 120 Hz */
    NPW_MENU,    /* the menu is open */
    NPW_STATS,   /* the stats overlay */
    NPW_BANNER,  /* the status banner (menu_note) */
    NPW_CAPTURE, /* a frame capture or a UI capture is armed */
    NPW_SHOT,    /* a screenshot is armed (F4v) */
    NPW_ANTILAG, /* Anti-Lag paces at the flip */
    NPW_SWITCH,  /* /data/viceFx/ps5-fg-native-off */
    NPW_OFF,     /* off for the session: NP_STRIKES refused rates or watchdog exits */
    NPW_RATE,    /* the game's frame has no flip rate (4+ vblanks: 30 fps at 120 Hz) */
    NPW_PREV,    /* the frame before went out by copy (one more frame first, as F7c) */
    NPW_WAIT,    /* all ok, the entry delay is running */
    NPW_RC,      /* the worker's SetFlipRate was refused */
    NPW_FAST,    /* the watchdog: the game ran faster than its rate */
    NPW_PENDING, /* VideoOut's queue stayed full */
    NPW_COUNT
};
static const char *const k_np_why[NPW_COUNT] = {"native",       "off-copy", "frame gen",  "30->60 held", "menu",
                                                 "stats",        "banner",   "capture",    "screenshot",  "anti-lag",
                                                 "switch",       "off",      "no rate",    "copied before",
                                                 "waiting",      "rate refused", "too fast", "queue full"};

static inline int np_rate(uint64_t k, uint64_t vb)
{
    if (vb == 0)
        return -1;
    if (k == 0)
        return 0;
    return k <= 3u ? (int)(k - 1u) : -1;
}

struct np_gate
{
    uint32_t frames;
    uint64_t t0;
};
static inline bool np_gate_step(np_gate *g, bool ok, uint64_t now, uint64_t need_ticks)
{
    if (!ok)
    {
        g->frames = 0;
        g->t0 = 0;
        return false;
    }
    if (g->frames == 0)
        g->t0 = now;
    if (g->frames < NP_ENTER_FRAMES)
        g->frames++;
    return g->frames >= NP_ENTER_FRAMES && now - g->t0 >= need_ticks;
}

struct np_watch
{
    uint64_t ivl[NP_WATCH];
    uint64_t sum;
    uint32_t n, i;
};
static inline void np_watch_reset(np_watch *w)
{
    w->sum = 0;
    w->n = w->i = 0;
}
static inline bool np_watch_fast(np_watch *w, uint64_t ivl, uint64_t period)
{
    if (w->n == NP_WATCH)
        w->sum -= w->ivl[w->i];
    else
        w->n++;
    w->ivl[w->i] = ivl;
    w->sum += ivl;
    w->i = (w->i + 1u) % NP_WATCH;
    if (w->n < NP_WATCH || period == 0)
        return false;
    return w->sum * NP_FAST_DEN < (uint64_t)NP_FAST_NUM * NP_WATCH * period;
}

static inline bool np_pend_step(uint32_t *run, int64_t pending)
{
    if (pending >= NP_PEND_MAX)
    {
        if (*run < NP_PEND_RUN)
            (*run)++;
    }
    else
        *run = 0;
    return *run >= NP_PEND_RUN;
}

struct np_set
{
    int64_t handle;
    int rate;
    uint64_t t; /* the worker's last frame */
    bool valid;
};
static inline bool np_need_set(const np_set *s, int64_t handle, int rate, uint64_t now, uint64_t gap)
{
    return !s->valid || s->handle != handle || s->rate != rate || now - s->t > gap;
}
