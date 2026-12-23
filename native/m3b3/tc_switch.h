/* tc_switch.h - the timecycle switch's pure pieces (the GTA VI lighting handoff of 2026-12-16, part B; .3's PC switch
 * larp timecycle_switch.rs is the logic ported). No console code: tclight.inc uses it in the module, the host test
 * tests/tc_switch_test.cpp on a fake store.
 *
 * The title keeps every timecycle's parsed keyframes in one store and blends the current frame from it every frame.
 * A lighting mod changes some of those stored values; the table (gen_tc_table_h.py, from a .tctg) names each one with
 * the title's own stored form of the mod's value and of the game's. The look (step 1) reads: per entry, does the
 * store hold the game's half, the mod's half, neither, or is its cycle not loaded. "Neither" anywhere = the layout is
 * not what the table says: nothing is written then. The write (step 2, tc_set) puts one side's halves over the other's;
 * tc_decide says when, tc_row_state what the menu row shows.
 *
 * The store on the PS5, 01.002.001 (eboot-B6.elf, static, offsets from the image base = GAME_BASE + x at run time):
 *   var table   0x9e48870: 1407 x 24 B {u32 index, u32 joaat(lower(name)), f32 default, ...} (read-only data)
 *   store       qword at 0xd7971c8 (written at 0x4026da3 = the allocation + 0x20, read by the blend at 0x14ec574);
 *               the allocation's +0x18 holds 64 (the capacity), so the qword just before the store is 64
 *   cycles      u16 at 0xe5565f0 (movzx at 0x14ec564)
 *   cycle i     store + i * 0x11e40, at most 64; its joaat name hash at +0x11e20
 *   sample      cycle + 0x20 + region * 0x8f00 + sample * 0xb00: 1408 x u16 in var-index order
 *   value       binary16 of HALF the float (the blend reads vcvtph2ps, then x + x)
 *   region      s32 at 0xd79c314: the forced region, -1 none */
#pragma once
#include <stddef.h>
#include <stdint.h>
#if __has_include("../one/tc_layout.h")
#include "../one/tc_layout.h" /* the running build's sizes and variable numbers (01.002.001's below) */
#else
#include "tc_layout.h"
#endif

#define TC_VA_VARS 0x9e48870u   /* the var table */
#define TC_VA_STORE 0xd7971c8u  /* qword: cycle 0 */
#define TC_VA_COUNT 0xe5565f0u  /* u16: the cycles loaded */
#define TC_VA_REGION 0xd79c314u /* s32: the forced region, -1 none */
#define TC_VAR_ROW 24u          /* the var table's row */
#define TC_VAR_COUNT 1407u      /* rows in the var table */
#define TC_CYCLE_SIZE 0x11e40u
#define TC_CYCLE_HASH 0x11e20u
#define TC_SAMPLES_AT 0x20u
#define TC_REGION_SIZE 0x8f00u
#define TC_SAMPLE_SIZE 0xb00u
#define TC_REGIONS 2u
#define TC_SAMPLES 13u          /* 0x8f00 / 0xb00 */
#define TC_MAX_CYCLES 64u
#define TC_STORE_CAP 64u        /* the qword before the store */

/* one value the table names: 8 bytes (the .tctg's 16 less the cycle hash and the var hash, kept apart) */
struct tc_entry
{
    uint16_t var;       /* the var's index (and its sample's u16 slot) */
    uint8_t cyc;        /* index into the table's cycle hashes */
    uint8_t rs;         /* region << 4 | sample */
    uint16_t mod_half;  /* the mod's stored value */
    uint16_t game_half; /* the game's stored value */
};
static_assert(sizeof(tc_entry) == 8, "tc_entry is 8 bytes");
/* a var the table uses, with the hash the title's var table must have for it */
struct tc_var
{
    uint16_t index;
    uint32_t hash;
};
/* the whole table (gen_tc_table_h.py's arrays) */
struct tc_table
{
    const char *label;
    const tc_entry *e;
    uint32_t n;
    const uint32_t *cycles; /* the cycles' joaat name hashes */
    uint32_t ncyc;
    const tc_var *vars;
    uint32_t nvars;
};

static inline uint32_t tc_region(const tc_entry &e)
{
    return (uint32_t)(e.rs >> 4);
}
static inline uint32_t tc_sample(const tc_entry &e)
{
    return (uint32_t)(e.rs & 15u);
}
/* the entry fits the store's shape and the table */
static inline bool tc_fits(const tc_entry &e, uint32_t ncyc)
{
    return e.var < TC_VAR_COUNT && tc_region(e) < TC_REGIONS && tc_sample(e) < TC_SAMPLES && e.cyc < ncyc;
}
/* the entry's offset from the store, its cycle at store index ci: the running build's sizes and variable number */
static inline uint64_t tc_offset(uint32_t ci, const tc_entry &e)
{
    const tc_lay &l = *tc_lay_now();
    return (uint64_t)ci * l.cycle + TC_SAMPLES_AT + tc_region(e) * l.region + tc_sample(e) * l.sample +
           2u * (uint64_t)tc_var_now(e.var);
}
static_assert(TC_SAMPLES_AT + TC_REGIONS * TC_REGION_SIZE <= TC_CYCLE_HASH, "the samples end before the cycle's hash");
static_assert(TC_SAMPLES * TC_SAMPLE_SIZE == TC_REGION_SIZE, "13 samples a region");
static_assert(2u * (TC_VAR_COUNT + 1u) == TC_SAMPLE_SIZE, "1408 u16 a sample");
static_assert(TC_SAMPLES == TC_LAY_SAMPLES && TC_REGIONS == TC_LAY_REGIONS && TC_SAMPLES_AT == TC_LAY_HEAD, "tc_layout.h");

/* the title's hash of a name: Jenkins one-at-a-time over the lowercase bytes (host test only: the table holds hashes) */
static inline uint32_t tc_joaat(const char *s)
{
    uint32_t h = 0;
    for (; *s; s++)
    {
        const uint8_t c = (uint8_t)(*s >= 'A' && *s <= 'Z' ? *s + 32 : *s);
        h += c, h += h << 10, h ^= h >> 6;
    }
    h += h << 3, h ^= h >> 11;
    return h + (h << 15);
}

/* the title's var table at vt agrees with every var the table uses (each at its number in the running build, by its
 * name's hash): true, or false with the first that does not */
static inline bool tc_vars_agree(const volatile uint8_t *vt, const tc_table &t, uint32_t *bad)
{
    for (uint32_t i = 0; i < t.nvars; i++)
    {
        const tc_var &v = t.vars[i];
        if (v.index >= TC_VAR_COUNT)
        {
            *bad = i;
            return false;
        }
        const uint32_t at = tc_var_now(v.index);
        const volatile uint8_t *row = vt + (uint64_t)at * TC_VAR_ROW;
        const uint32_t idx = (uint32_t)row[0] | (uint32_t)row[1] << 8 | (uint32_t)row[2] << 16 | (uint32_t)row[3] << 24;
        const uint32_t h = (uint32_t)row[4] | (uint32_t)row[5] << 8 | (uint32_t)row[6] << 16 | (uint32_t)row[7] << 24;
        if (idx != at || h != v.hash)
        {
            *bad = i;
            return false;
        }
    }
    return true;
}

/* the store against the table (timecycle_switch.rs Seen) */
struct tc_seen
{
    uint32_t cycles;               /* cycles the store has (its count, capped at 64) */
    uint32_t mods, games, other;   /* entries in those: the mod's half, the game's half, neither */
    uint32_t missing;              /* entries in table cycles the store does not have */
    int32_t at[TC_MAX_CYCLES];     /* per table cycle: its index in the store, -1 not there */
    uint32_t miss[TC_MAX_CYCLES];  /* per table cycle not there: its entries */
    int32_t first_other;           /* the first entry that holds neither, -1 none */
    uint16_t first_other_val;      /* ... what it holds */
    uint32_t dup;                  /* table cycles the store has twice (the first is taken; logged) */
};
static inline uint32_t tc_present(const tc_seen &s)
{
    return s.mods + s.games + s.other;
}
/* the store's cycle i's name hash */
static inline uint32_t tc_cycle_hash(const volatile uint8_t *store, uint32_t i)
{
    return *(const volatile uint32_t *)(store + (uint64_t)i * tc_lay_now()->cycle + tc_lay_now()->hash_at);
}
/* walks every entry: read only */
static inline void tc_look(const volatile uint8_t *store, uint32_t count, const tc_table &t, tc_seen *s)
{
    *s = tc_seen{};
    s->first_other = -1;
    s->cycles = count < TC_MAX_CYCLES ? count : TC_MAX_CYCLES;
    for (uint32_t c = 0; c < t.ncyc && c < TC_MAX_CYCLES; c++)
    {
        s->at[c] = -1;
        for (uint32_t i = 0; i < s->cycles; i++)
            if (tc_cycle_hash(store, i) == t.cycles[c])
            {
                if (s->at[c] < 0)
                    s->at[c] = (int32_t)i;
                else
                    s->dup++;
            }
    }
    for (uint32_t k = 0; k < t.n; k++)
    {
        const tc_entry &e = t.e[k];
        if (e.cyc >= t.ncyc || e.cyc >= TC_MAX_CYCLES || s->at[e.cyc] < 0)
        {
            s->missing++;
            if (e.cyc < TC_MAX_CYCLES)
                s->miss[e.cyc]++;
            continue;
        }
        const uint16_t now = *(const volatile uint16_t *)(store + tc_offset((uint32_t)s->at[e.cyc], e));
        if (now == e.mod_half)
            s->mods++;
        else if (now == e.game_half)
            s->games++;
        else
        {
            if (s->other++ == 0)
                s->first_other = (int32_t)k, s->first_other_val = now;
        }
    }
}

/* what the store holds (timecycle_switch.rs verdict, without "the last switch": step 1 writes nothing) */
enum
{
    TC_V_NONE,    /* no entry in a loaded cycle */
    TC_V_GAME,    /* every one the game's */
    TC_V_MOD,     /* every one the mod's */
    TC_V_MIXED,   /* both, none neither */
    TC_V_NEITHER, /* at least one holds neither: the layout is not the table's - never write */
    TC_V_COUNT
};
static const char *const TC_V_NAMES[TC_V_COUNT] = {"NOTHING LOADED", "GAME", "MOD", "MIXED", "NEITHER"};
static inline int tc_verdict(const tc_seen &s)
{
    const uint32_t p = tc_present(s);
    if (p == 0)
        return TC_V_NONE;
    if (s.other)
        return TC_V_NEITHER;
    return s.games == p ? TC_V_GAME : s.mods == p ? TC_V_MOD : TC_V_MIXED;
}
/* ---- step 2: the write (timecycle_switch.rs set) ---- */
/* writes the mod's halves (to_mod) or the game's over the other's, in the cycles the store has: how many were written,
 * or -1 with NOTHING written when no entry is in a loaded cycle or any holds neither. A look first, then aligned u16
 * stores only where the value is not already the wanted one (it is then the other half: the look said so). */
static inline int64_t tc_set(volatile uint8_t *store, uint32_t count, const tc_table &t, bool to_mod, tc_seen *s)
{
    tc_look(store, count, t, s);
    if (tc_present(*s) == 0 || s->other != 0)
        return -1;
    int64_t written = 0;
    for (uint32_t k = 0; k < t.n; k++)
    {
        const tc_entry &e = t.e[k];
        if (e.cyc >= TC_MAX_CYCLES || s->at[e.cyc] < 0)
            continue;
        volatile uint16_t *p = (volatile uint16_t *)(store + tc_offset((uint32_t)s->at[e.cyc], e));
        const uint16_t want = to_mod ? e.mod_half : e.game_half;
        if (*p != want)
            *p = want, written++;
    }
    return written;
}

/* what the worker does at a look (tests/tc_switch_test.cpp runs every case):
 *   want_mod  the row / switch asks for the mod's lighting
 *   wrote     what this launch last wrote: TC_W_NONE, TC_W_MOD, TC_W_GAME
 *   verdict   tc_verdict of the look
 * Nothing is ever written on NOTHING LOADED or NEITHER. With the row at GAME and nothing of ours written this launch,
 * nothing is written either: the store is the game's own (a mod in common.rpf, part A, would stay as it is). */
enum
{
    TC_W_NONE,
    TC_W_MOD,
    TC_W_GAME
};
enum
{
    TC_DO_NOTHING,
    TC_DO_MOD,
    TC_DO_GAME
};
static inline int tc_decide(bool want_mod, int wrote, int verdict)
{
    if (verdict == TC_V_NONE || verdict == TC_V_NEITHER)
        return TC_DO_NOTHING;
    if (want_mod)
        return verdict == TC_V_MOD ? TC_DO_NOTHING : TC_DO_MOD; /* MIXED: a cycle loaded since, or reloaded */
    if (wrote != TC_W_MOD && wrote != TC_W_GAME)
        return TC_DO_NOTHING;
    return verdict == TC_V_GAME ? TC_DO_NOTHING : TC_DO_GAME;
}

/* the row's state (whichever page holds it): what the store holds now, or why nothing is written */
enum
{
    TC_RS_GAME,    /* the game's own lighting */
    TC_RS_MOD,     /* the mod's */
    TC_RS_WAIT,    /* the store is not loaded yet, or not looked at yet: the row's pick applies once it is */
    TC_RS_BLOCKED, /* a value holds neither half: nothing is written (the log names it) */
    TC_RS_OFF,     /* no table in this build, the game's var table disagrees, or the store cannot be written */
    TC_RS_HELD,    /* WMENU3: a Look holds the lighting - the game's own runs, the row's pick is kept (shown only) */
    TC_RS_COUNT
};
static inline int tc_row_state(bool usable, int verdict, bool looked)
{
    if (!usable)
        return TC_RS_OFF;
    if (!looked || verdict == TC_V_NONE)
        return TC_RS_WAIT;
    if (verdict == TC_V_NEITHER)
        return TC_RS_BLOCKED;
    return verdict == TC_V_MOD ? TC_RS_MOD : TC_RS_GAME; /* MIXED: the next look writes the rest */
}
/* the state the pages show: HELD while a Look holds the lighting (THIET-KE-WMENU3-LOOK.md 3.3), unless the row cannot
 * work at all - OFF and BLOCKED keep their own help */
static inline int tc_row_shown_state(int rs, bool held)
{
    return held && rs != TC_RS_OFF && rs != TC_RS_BLOCKED ? TC_RS_HELD : rs;
}

/* ---- the crash guard (F4t's pattern; tclight.inc's TC_GUARD, /data/viceFx/ps5-fg-tclight-writing) ----
 * made right before a write, taken away a few seconds after it (the frames that blend the new values: a crash from
 * the values comes there, not inside the stores), at once when the write wrote nothing. A launch that finds it: the
 * last one stopped inside that window (or was closed in it) - the row's switch would bring the same write back, so
 * NH9iG is not applied and the switch goes.
 *   marker  the guard was there at launch
 *   sw      /data/viceFx/ps5-fg-tclight was there at launch */
struct tc_start_out
{
    bool want;       /* the row starts at NH9iG */
    bool clear_sw;   /* take /data/viceFx/ps5-fg-tclight away */
    const char *why; /* nullptr: no guard found */
};
static inline tc_start_out tc_guard_start(bool marker, bool sw)
{
    if (!marker)
        return {sw, false, nullptr};
    return {false, sw,
            sw ? "the last launch stopped (or was closed) soon after a lighting write: NH9iG not applied, its switch "
                 "taken away"
               : "the last launch stopped (or was closed) soon after a lighting write; its switch was not there"};
}
/* after tc_set: held  the guard was already there (an earlier write's window); written  tc_set's answer */
enum
{
    TC_G_HOLD, /* a new window from now (something was written) */
    TC_G_KEEP, /* the earlier window goes on as it was */
    TC_G_DROP  /* take it away now: nothing written, no earlier window */
};
static inline int tc_guard_after(bool held, int64_t written)
{
    if (written > 0)
        return TC_G_HOLD;
    return held ? TC_G_KEEP : TC_G_DROP;
}

/* two looks say the same */
static inline bool tc_same(const tc_seen &a, const tc_seen &b)
{
    return a.cycles == b.cycles && a.mods == b.mods && a.games == b.games && a.other == b.other &&
           a.missing == b.missing && a.first_other == b.first_other && a.dup == b.dup;
}
