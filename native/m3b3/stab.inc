/* stab.inc - the settings tab, the module's half (ps5-fsr4-lite THIET-KE-SETTINGS-TAB-PS5.md 4, 5, 6): the WindyFilm
 * rows in the game's own Settings menu, drawn by the game, as .3's larp does on the PC. Included by
 * loop_label_inline.inc right after menu.inc (it uses g_wf, mpad_lock, md_build_wf_page, wf_publish, tclight's row).
 *
 * Only with /data/viceFx/ps5-fg-stab (1 on, 2 on + dump logs, 3 probe): at its first poll the worker writes the entries'
 * addresses to STAB_THUNK_FILE and the payload (native/one/stabhook.inc) writes the jumps: the text lookup at
 * 0x1f6b348 (stab_text_entry, pure asm: our labels' text objects), visit 0x52c0010 and collect 0x52bee60 (replaced
 * at their entry by C functions with the game's arguments that call the original through a trampoline), the tab list's
 * block (stab_tab_entry: our two tabs, then the block's own call). One source of truth: g_wf under mpad_lock. A game
 * row's word that moved is applied as a pad press is (stab_sync_now, from collect and from the worker twice a second),
 * then every word is put from the picks. No file, no log, no allocation on a game thread: counters and a small ring
 * of events the worker logs. Without the switch nothing jumps here and this file keeps tables nobody reads. */
#include "stab.h"
#include "stab_rows.h"
#if WF_HAVE_LENSPIC
#include "stab_card.h" /* #37 L3: the lens picture card over the tab (setup.sh stages it with wlp_menu.h) */
#endif

#define STAB_LOG "/data/viceFx/ps5-framegen-logs/ps5-worker.txt"
/* the game's addresses (eboot base 0; the RE notes stab-re-ps5-1217.md) */
#define STAB_VA_POOL 0xAFAC7B0u      /* the menu's row pool: +0xc capacity, +0x10 taken */
#define STAB_VA_ALLOC 0x6B700u       /* the TLS allocator: void *(size) */
#define STAB_VA_TAB_CTOR 0xAB31A0u   /* the tab object's base ctor */
#define STAB_VA_TAB_VT 0xA0DD8C0u    /* the tab object's table, at +0 */
#define STAB_VA_TAB_VT10 0xA0CCF00u  /* ... the one at +0x10 */
#define STAB_VA_TAB_ADD 0x21C6600u   /* add(list, tab) */
#define STAB_HASH_CHOICE 0x374DA11Du /* HdrIntensity: a u32 setting, value type 6 */
#define STAB_HASH_SWITCH 0xE65683E1u /* Hdr: a bool setting, value type 0 */
#define STAB_DUMP_MAX 400

/* ---- what the payload writes (stab_rows.h struct stab_shared; its address is in STAB_THUNK_FILE) ---- */
extern "C" __attribute__((used, aligned(64))) volatile stab_shared g_stab_shared = {STAB_SHARED_MAGIC, 0, 0, 0, 0, 0, 0, 0, 0, 0};

/* ---- the pages and their labels' text objects {the text class's table, the string} ---- */
static stab_pages g_stab_pages;
extern "C" __attribute__((used, aligned(16))) uint64_t g_stab_text[STAB_LAB_MAX][2] = {};
extern "C" __attribute__((used)) volatile uint32_t g_stab_nlab = 0; /* labels the text lookup answers */
/* #37 L3 (THIET-KE-PCTAB-1217 4.6): the label of ours the text lookup answered last (an index from STAB_LABELS; ~0: none
 * since the last collect) - the about of the row under the game's cursor, the PC's rule - and the pool's count after the
 * last collect (0: one under way; the PC's PAGE_TAKES). Stored on the game's threads (the text entry, stab_collect_c),
 * read by the menu thread (stab_card_kind_now) */
extern "C" __attribute__((used)) volatile uint32_t g_stab_last_lab = 0xFFFFFFFFu;
static volatile uint32_t g_stab_page_taken = 0;
extern "C" __attribute__((used)) volatile uint32_t g_stab_text_hits = 0;
extern "C" __attribute__((used)) volatile uint32_t g_stab_vt_hits[16] = {};
extern "C" __attribute__((used)) const void *g_stab_vt[16] = {};
static uint64_t g_stab_members[STAB_NDEFS][32] __attribute__((aligned(16))); /* our rows' members: template copies */
static char g_stab_film_txt[WF_ID_MAX][48];
static const char *g_stab_film_s[WF_ID_MAX];
/* the lens rows' lists (PC-PARITY-1217.md "TAB lens glue"; PCTAB P10): the Lens row the PC's one list - "None, round
 * bokeh", the looks (short.tsv), then every other lens by its name (wf_menu.h wfl_simple_*); All lenses OFF, then every
 * lens "<number> NAME" - fixed while list.tsv and short.tsv are, so the game's labels are written once */
static char g_stab_lens_txt[WFL_MAX + 1][48], g_stab_lall_txt[WFL_MAX + 1][48];
static const char *g_stab_lens_s[WFL_MAX + 2], *g_stab_lall_s[WFL_MAX + 1];

/* ---- the templates: copies of a member of the game's (as .3's keep: 0x40 bytes of a at [0], of its data at [16]) ---- */
static uint64_t g_stab_tpl[4][32] __attribute__((aligned(16))); /* choice, switch, and in dump mode the candidates */
static volatile uint32_t g_stab_tpl_ok[4] = {};                /* 1: kept */
static uint64_t g_stab_tpl_at[4][3];                            /* a, [a], data: for the log */
static volatile uint32_t g_stab_wanted = 0;                     /* page + 1 our collect wants, 0 none */
static uint32_t g_stab_per_row = STAB_PER_ROW_START;

/* ---- counters and a small ring of events (game threads write, the worker logs) ---- */
enum
{
    STAB_EV_TPL = 1,  /* a: slot, b: hash, c: type, d: a, e: [a], f: data */
    STAB_EV_COLLECT,  /* a: page, b: taken before, c: after, d: cap, e: 1 ours wanted / 2 ours refused / 0 not ours */
    STAB_EV_INJECT,   /* a: page index, b: rows in, c: rows the pool stopped, d: the visitor's page */
    STAB_EV_NOTPL,    /* a: page index, b: choice kept, c: switch kept */
    STAB_EV_TABS,     /* a: tabs added, b: the list's count before, c: selected */
    STAB_EV_DUMP,     /* a: type, b: hash, c: page, d: title, e: section, f: control */
    STAB_EV_POOLBAD,  /* d: pool, a: cap, b: taken */
    STAB_EV_ALLOC0,   /* the allocator gave 0 */
};
struct stab_ev
{
    volatile uint32_t seq; /* its index + 1 once written */
    uint32_t kind, a, b, c;
    uint64_t d, e, f;
};
#define STAB_EV_N 1024u /* the dump alone is 400 lines: the console run 12-17 lost the template / tabs lines with 128 */
static stab_ev g_stab_ev[STAB_EV_N];
static volatile uint32_t g_stab_ev_w = 0;
static uint32_t g_stab_ev_r = 0;
static volatile uint32_t g_stab_tabs_added = 0, g_stab_collects = 0, g_stab_dumped = 0, g_stab_guard_refused = 0;
static volatile uint64_t g_stab_collect_tsc = 0; /* when a page of ours was last collected */
static void stab_ev_put(uint32_t kind, uint32_t a, uint32_t b, uint32_t c, uint64_t d = 0, uint64_t e = 0, uint64_t f = 0)
{
    const uint32_t w = __atomic_fetch_add(&g_stab_ev_w, 1u, __ATOMIC_ACQ_REL);
    stab_ev &v = g_stab_ev[w & (STAB_EV_N - 1u)];
    v.kind = kind, v.a = a, v.b = b, v.c = c, v.d = d, v.e = e, v.f = f;
    __atomic_store_n(&v.seq, w + 1u, __ATOMIC_RELEASE);
}

static inline uint32_t stab_mode(void)
{
    return __atomic_load_n(&g_stab_shared.mode, __ATOMIC_ACQUIRE);
}
static inline bool stab_ready(void)
{
    return __atomic_load_n(&g_stab_shared.ready, __ATOMIC_ACQUIRE) != 0;
}
static inline uint32_t stab_game_u32(uint32_t va)
{
    return *(volatile const uint32_t *)(uintptr_t)(GAME_BASE + GB(va));
}
/* the menu's row pool: false when it does not read sanely */
static bool stab_pool(uint32_t *cap, uint32_t *taken, uint64_t *pool_out = nullptr)
{
    const uint64_t pool = *(volatile const uint64_t *)(uintptr_t)(GAME_BASE + GB(STAB_VA_POOL));
    *cap = *taken = 0;
    if (pool_out)
        *pool_out = pool;
    if (pool < 0x10000ull)
        return false;
    *cap = *(volatile const uint32_t *)(uintptr_t)(pool + 0xC);
    *taken = *(volatile const uint32_t *)(uintptr_t)(pool + 0x10);
    return stab_pool_sane(pool, *cap, *taken);
}

/* ---- the attribute object's table: slot 1 the getter, every other slot answers 0 and counts its calls ---- */
extern "C" __attribute__((used)) const uint32_t *stab_attr_get_c(const stab_attr *a, uint32_t id)
{
    const stab_ids k = {stab_game_u32(0xE799360u), stab_game_u32(0xE799380u), stab_game_u32(0xE799384u),
                        stab_game_u32(0xE79935Cu), stab_game_u32(0xE799350u), stab_game_u32(0xE79938Cu),
                        stab_game_u32(0xE5606E8u), stab_game_u32(0xE5606F8u), stab_game_u32(0xE560708u)};
    return stab_attr_get(a, id, k);
}
/* slot 2 (+0x10): the game's own tables answer a count of their attributes (HdrIntensity's 0xb, Hdr's 9): ours answer
 * their template's */
extern "C" __attribute__((used)) uint32_t stab_attr_count_c(const stab_attr *a)
{
    __atomic_add_fetch(&g_stab_vt_hits[2], 1u, __ATOMIC_RELAXED);
    return a && a->control[0] == 2 ? 0xBu : 9u;
}
#define STAB_NOTHING_DECL(i) extern "C" __attribute__((visibility("hidden"))) void stab_nothing_##i(void);
#define STAB_NOTHING_ASM(i)                                                                                            \
    ".p2align 4\n"                                                                                                     \
    ".globl stab_nothing_" #i "\n"                                                                                     \
    ".hidden stab_nothing_" #i "\n"                                                                                    \
    "stab_nothing_" #i ":\n"                                                                                           \
    "  lock incl g_stab_vt_hits+4*" #i "(%rip)\n"                                                                      \
    "  xor %eax, %eax\n"                                                                                               \
    "  vxorps %xmm0, %xmm0, %xmm0\n"                                                                                   \
    "  ret\n"
STAB_NOTHING_DECL(0)
STAB_NOTHING_DECL(3)
STAB_NOTHING_DECL(4)
STAB_NOTHING_DECL(5)
STAB_NOTHING_DECL(6)
STAB_NOTHING_DECL(7)
STAB_NOTHING_DECL(8)
STAB_NOTHING_DECL(9)
STAB_NOTHING_DECL(10)
STAB_NOTHING_DECL(11)
STAB_NOTHING_DECL(12)
STAB_NOTHING_DECL(13)
STAB_NOTHING_DECL(14)
STAB_NOTHING_DECL(15)
__asm__(".text\n" STAB_NOTHING_ASM(0) STAB_NOTHING_ASM(3) STAB_NOTHING_ASM(4) STAB_NOTHING_ASM(5)
            STAB_NOTHING_ASM(6) STAB_NOTHING_ASM(7) STAB_NOTHING_ASM(8) STAB_NOTHING_ASM(9) STAB_NOTHING_ASM(10)
                STAB_NOTHING_ASM(11) STAB_NOTHING_ASM(12) STAB_NOTHING_ASM(13) STAB_NOTHING_ASM(14)
                    STAB_NOTHING_ASM(15));

/* ---- the entries: an 8-byte mark right before each, its first 6 bytes mov r11d, tag (the payload checks both) ---- */
extern "C" uint64_t stab_collect_c(uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t);
extern "C" uint64_t stab_visit_c(uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t);
extern "C" void stab_tabs_c(void *list, const uint32_t *selected);
extern "C" __attribute__((visibility("hidden"))) uint64_t stab_collect_orig(uint64_t, uint64_t, uint64_t, uint64_t,
                                                                            uint64_t, uint64_t);
extern "C" __attribute__((visibility("hidden"))) uint64_t stab_visit_orig(uint64_t, uint64_t, uint64_t, uint64_t,
                                                                          uint64_t, uint64_t);
extern "C" __attribute__((visibility("hidden"))) void stab_text_entry(void);
extern "C" __attribute__((visibility("hidden"))) void stab_visit_entry(void);
extern "C" __attribute__((visibility("hidden"))) void stab_collect_entry(void);
extern "C" __attribute__((visibility("hidden"))) void stab_tab_entry(void);
/* where the trampolines go back to: the game's instruction after the bytes they replay */
extern "C" __attribute__((used)) uint64_t stab_text_resume = GAME_BASE + GB(STAB_VA_TEXT) + STAB_TEXT_LEN;
extern "C" __attribute__((used)) uint64_t stab_collect_resume = GAME_BASE + GB(STAB_VA_COLLECT) + STAB_ENTRY_LEN;
extern "C" __attribute__((used)) uint64_t stab_visit_resume = GAME_BASE + GB(STAB_VA_VISIT) + STAB_ENTRY_LEN;
static_assert(STAB_MAGIC_TXT == 0x3154585442415453ull && STAB_MAGIC_VIS == 0x3153495642415453ull &&
                  STAB_MAGIC_COL == 0x314C4F4342415453ull && STAB_MAGIC_TAB == 0x3142415442415453ull,
              "the marks in the asm below are stab_rows.h's");
static_assert(STAB_TAG_TXT == 0x31545854u && STAB_TAG_VIS == 0x31534956u && STAB_TAG_COL == 0x314C4F43u &&
                  STAB_TAG_TAB == 0x31424154u,
              "the tags in the asm below are stab_rows.h's");
static_assert(STAB_LABELS == 0x57460100u, "the text entry's label range");
static_assert(offsetof(stab_shared, tab_resume) == 8, "the tab entry's way back");
__asm__(".text\n"
        /* the text lookup at 0x1f6b348: rbp, r15, r14 pushed (by the game, or gfxtab's gx and its replay); esi = the
         * label; rax, r11 and the flags are free (gx uses them too) */
        ".p2align 4\n"
        ".quad 0x3154585442415453\n" /* STAB_MAGIC_TXT */
        ".globl stab_text_entry\n"
        ".hidden stab_text_entry\n"
        ".type stab_text_entry, @function\n"
        "stab_text_entry:\n"
        "  mov $0x31545854, %r11d\n"           /* the tag */
        "  lea -0x57460100(%rsi), %eax\n"      /* label - LABELS */
        "  cmp g_stab_nlab(%rip), %eax\n"
        "  jae 1f\n"
        "  mov %eax, g_stab_last_lab(%rip)\n"  /* #37 L3: the label asked last (one store, the flags untouched) */
        "  shl $4, %rax\n"                     /* 16 bytes an object (eax was zero-extended) */
        "  lea g_stab_text(%rip), %r11\n"
        "  add %r11, %rax\n"                   /* rax = the text object */
        "  lock incl g_stab_text_hits(%rip)\n"
        "  pop %r14\n"
        "  pop %r15\n"
        "  pop %rbp\n"
        "  ret\n"                              /* as the function's own early return */
        "1:\n"
        "  push %r13\n"                        /* the 15 bytes, replayed */
        "  push %r12\n"
        "  push %rbx\n"
        "  sub $0x48, %rsp\n"
        "  mov %rcx, %r15\n"
        "  mov %rdi, %r14\n"
        "  jmp *stab_text_resume(%rip)\n"      /* 0x1f6b357: mov [rbp - 0x30], esi */
        /* visit at its entry: the game's call, its arguments as it passed them */
        ".p2align 4\n"
        ".quad 0x3153495642415453\n" /* STAB_MAGIC_VIS */
        ".globl stab_visit_entry\n"
        ".hidden stab_visit_entry\n"
        ".type stab_visit_entry, @function\n"
        "stab_visit_entry:\n"
        "  mov $0x31534956, %r11d\n"
        "  jmp stab_visit_c\n"
        ".globl stab_visit_orig\n"
        ".hidden stab_visit_orig\n"
        "stab_visit_orig:\n"                   /* visit's first 13 bytes, then the rest of it */
        "  push %rbp\n"
        "  mov %rsp, %rbp\n"
        "  push %r15\n"
        "  push %r14\n"
        "  push %r13\n"
        "  push %r12\n"
        "  push %rbx\n"
        "  jmp *stab_visit_resume(%rip)\n"
        /* collect at its entry */
        ".p2align 4\n"
        ".quad 0x314C4F4342415453\n" /* STAB_MAGIC_COL */
        ".globl stab_collect_entry\n"
        ".hidden stab_collect_entry\n"
        ".type stab_collect_entry, @function\n"
        "stab_collect_entry:\n"
        "  mov $0x314C4F43, %r11d\n"
        "  jmp stab_collect_c\n"
        ".globl stab_collect_orig\n"
        ".hidden stab_collect_orig\n"
        "stab_collect_orig:\n"
        "  push %rbp\n"
        "  mov %rsp, %rbp\n"
        "  push %r15\n"
        "  push %r14\n"
        "  push %r13\n"
        "  push %r12\n"
        "  push %rbx\n"
        "  jmp *stab_collect_resume(%rip)\n"
        /* the tab list's block: r13 = the list, [rbp - 0x58] -> the selected index, rsp 16-aligned (the 13 bytes end in
         * a call: nothing caller-saved is live across them) */
        ".p2align 4\n"
        ".quad 0x3142415442415453\n" /* STAB_MAGIC_TAB */
        ".globl stab_tab_entry\n"
        ".hidden stab_tab_entry\n"
        ".type stab_tab_entry, @function\n"
        "stab_tab_entry:\n"
        "  mov $0x31424154, %r11d\n"
        "  mov %r13, %rdi\n"
        "  mov -0x58(%rbp), %rsi\n"
        "  call stab_tabs_c\n"                 /* rsp is 16-aligned at the site, so the callee starts at 8 mod 16 */
        "  mov 0(%r13), %rax\n"                /* the 13 bytes, replayed */
        "  mov %r13, %rdi\n"
        "  call *0x80(%rax)\n"                 /* eax = the count, as the block expects */
        "  jmp *g_stab_shared+8(%rip)\n");     /* tab_resume: the block's next instruction (the payload's) */

/* ---- the picks <-> g_wf (under mpad_lock) ---- */
static inline int stab_clamp(int v, int n)
{
    return v < 0 ? 0 : v >= n ? n - 1 : v;
}
static_assert(STAB_CAP_LENS == WF_CAP_LENS && STAB_CAP_DOF == WF_CAP_DOF && STAB_CAP_INPUT == WF_CAP_INPUT && STAB_CAP_HALSTR == WF_CAP_HALSTR &&
                  STAB_CAP_MIST == WF_CAP_MIST && STAB_CAP_VIG == WF_CAP_VIG && STAB_CAP_GEO == WF_CAP_GEO &&
                  STAB_CAP_SOFT == WF_CAP_SOFT && STAB_CAP_CARS == WF_CAP_CARS && STAB_CAP_EV == WF_CAP_EV &&
                  STAB_CAP_GRAINHL == WF_CAP_GRAINHL,
              "the tab's caps are the ViceFX menu's");
/* the lens rows' values (WF_CAP_LENS): 0 none / OFF; Lens: 1 + the entry (wfl_simple_of: the looks, then every other
 * lens), as the ViceFX menu's row */
static int stab_lens_val(const wf_page &g)
{
    const int p = wfl_simple_of(g, g.lnum);
    return g.lon && p >= 0 ? 1 + p : 0;
}
static int stab_lall_val(const wf_page &g)
{
    const int at = wfl_index(g, g.lnum);
    return g.lon && at >= 0 ? 1 + at : 0;
}
/* a lens picked in the tab: 0 none / OFF (the lens kept), else number num ON; true when it changed. As the ViceFX rows'
 * pick (wf_menu.h wfl_press): the lens's look, and #21 D4's rule (wfl_dof_apply: a lens where none ran, the depth of
 * field OFF: Cinematics only; the tab shows it at the next sync, as the look's rows) */
static bool stab_lens_pick(wf_page &g, int num)
{
    const int live0 = wfl_live(g); /* the lens that ran before the pick */
    if (num <= 0)
    {
        const bool ch = g.lon;
        g.lon = false;
        return ch;
    }
    if (wfl_index(g, num) < 0)
        return false;
    const bool ch = !g.lon || g.lnum != num;
    g.lnum = num, g.lon = true;
    const bool look = wfl_looks_apply(g, live0), dof = wfl_dof_apply(g, live0);
    return look || dof || ch;
}
/* PC-PARITY-1217.md "Third-person view": the tab's 70 .. 140 % in steps of 10 (100 the game's) <-> the main page's
 * Field of view pick - the same eight since PCTAB P9 (menu_draw.h MD_FOV_PCT), so the index is the pick */
static_assert(WF_NW(WFW_FOV) == 8, "the tab's eight values (wf_words.h WFW_FOV)");
/* the tab's index is the main page's pick; MD_FOV_PCT is a plain const array (not a constant expression in the
 * payload's clang), so its 100 % at MD_FOV_GAME is checked by menu_test (md_fov) instead */
static_assert(MD_FOV_NVALS == 8, "the tab's index is the main page's pick");
static inline int stab_fov_idx(int pick)
{
    return pick >= 0 && pick < MD_FOV_NVALS ? pick : MD_FOV_GAME;
}
static inline int stab_fov_pick(int idx)
{
    return stab_clamp(idx, MD_FOV_NVALS);
}
static void stab_vals_from_wf(stab_vals &v)
{
    memset(&v, 0, sizeof(v));
    v.v[STAB_F_ON] = g_wf.on ? 1 : 0;
    v.v[STAB_F_FILM] = g_wf.pick >= 0 && g_wf.pick < g_wf.n ? g_wf.pick : 0;
    v.v[STAB_F_HAL] = g_wf.hal, v.v[STAB_F_GRAIN] = g_wf.grain, v.v[STAB_F_STREAK] = g_wf.streak;
    v.v[STAB_F_LIGHT] = tc_row_val();
    v.v[STAB_F_STR] = g_wf.str, v.v[STAB_F_CON] = g_wf.con, v.v[STAB_F_HDR] = g_wf.hdr;
    v.v[STAB_F_EI] = g_wf.ei - WF_EI_MIN;
    v.v[STAB_F_BLOOM] = g_wf.bloom, v.v[STAB_F_GAUGE] = g_wf.gauge, v.v[STAB_F_SSTR] = g_wf.sstr, v.v[STAB_F_SCOL] = g_wf.scol;
    v.v[STAB_F_INPUT] = g_wf.input, v.v[STAB_F_HALSTR] = g_wf.hstr, v.v[STAB_F_MIST] = g_wf.mist; /* FILM3 */
    v.v[STAB_F_GRAINHL] = g_wf.grainhl; /* grainhl */
    v.v[STAB_F_DOF] = g_wf.dfile >= 0 && g_wf.dfile < WFD_NDOF ? g_wf.dfile : 0; /* #21 D3: the index: the file's */
    v.v[STAB_F_DSCALE] = g_wf.dscale, v.v[STAB_F_DSTOP] = g_wf.dstop, v.v[STAB_F_DFOCUS] = g_wf.dfocus;
    v.v[STAB_F_DBOOST] = g_wf.dboost, v.v[STAB_F_DBOOSTAT] = g_wf.dboostat;
    v.v[STAB_F_DQUAL] = g_wf.dqual >= 0 && g_wf.dqual < WFD_NQUAL ? g_wf.dqual : WFD_QUAL_DEF; /* dofhalf */
    v.v[STAB_F_LENS] = stab_lens_val(g_wf), v.v[STAB_F_LENSALL] = stab_lall_val(g_wf);
    v.v[STAB_F_ANA] = g_wf.ana, v.v[STAB_F_AMT] = g_wf.amt;
    v.v[STAB_F_FOV] = stab_fov_idx(g_ival[IT_FOV]);
    v.v[STAB_F_CA] = g_wf.xca, v.v[STAB_F_VIG] = g_wf.xvig, v.v[STAB_F_NATVIG] = g_wf.xnatvig;
    v.v[STAB_F_RADIAL] = g_wf.xradial, v.v[STAB_F_DISTORT] = g_wf.xdistort;
    v.v[STAB_F_SOFT] = g_wf.xsoft; /* softlens */
    v.v[STAB_F_LVIEW] = g_wf.lview >= 0 && g_wf.lview < WLV_N ? g_wf.lview : 0; /* lensview #17: the file's value */
    v.v[STAB_F_CGPRESET] = wfc_pick(g_wf); /* car gloss: Car preset, what is in effect */
    v.v[STAB_F_CGMODE] = g_wf.cgmode, v.v[STAB_F_CGAMT] = g_wf.cgamt, v.v[STAB_F_CGSMOOTH] = g_wf.cgsmooth; /* car gloss */
    v.v[STAB_F_CGFRES] = g_wf.cgfres, v.v[STAB_F_CGMETAL] = g_wf.cgmetal, v.v[STAB_F_CGREACH] = g_wf.cgreach;
    v.v[STAB_F_EV] = g_wf.xev; /* O17 */
}
/* the picks that differ from old into g_wf, each kept in range; true when one changed */
static bool stab_vals_to_wf(const stab_vals &v, const stab_vals &old)
{
    bool ch = false;
#define STAB_SET_IDX(F, field, n)                                                                                      \
    if (v.v[F] != old.v[F])                                                                                            \
    {                                                                                                                  \
        const int to = stab_clamp(v.v[F], (n));                                                                        \
        ch |= g_wf.field != to, g_wf.field = to;                                                                       \
    }
    STAB_SET_IDX(STAB_F_HAL, hal, WF_NHAL)
    STAB_SET_IDX(STAB_F_GRAIN, grain, WF_NGRAIN)
    STAB_SET_IDX(STAB_F_STREAK, streak, WL_NSTREAK)
    STAB_SET_IDX(STAB_F_STR, str, WF_NSTR)
    STAB_SET_IDX(STAB_F_CON, con, WF_NCON)
    STAB_SET_IDX(STAB_F_HDR, hdr, WF_NHDR)
    STAB_SET_IDX(STAB_F_BLOOM, bloom, WF_NBLOOM)
    STAB_SET_IDX(STAB_F_GAUGE, gauge, WF_NGAUGE)
    STAB_SET_IDX(STAB_F_SSTR, sstr, WL_NSSTR)
    STAB_SET_IDX(STAB_F_SCOL, scol, WL_NSCOL)
    STAB_SET_IDX(STAB_F_INPUT, input, WFX_NINPUT) /* FILM3: wf_poll writes their files with the others */
    STAB_SET_IDX(STAB_F_HALSTR, hstr, WFX_NHSTR)
    STAB_SET_IDX(STAB_F_MIST, mist, WFX_NMIST)
    STAB_SET_IDX(STAB_F_GRAINHL, grainhl, WFX_NGHL) /* kept whatever the grain (only Even reads it) */
    STAB_SET_IDX(STAB_F_DOF, dfile, WFD_NDOF) /* #21 D3: Off, Cinematics only, Whole game - the file's 0 / 1 / 2 */
    STAB_SET_IDX(STAB_F_DSCALE, dscale, WFD_NSCALE) /* FILM3 8: kept also while it is OFF (the ViceFX menu greys) */
    STAB_SET_IDX(STAB_F_DSTOP, dstop, WFD_NSTOP)
    STAB_SET_IDX(STAB_F_DFOCUS, dfocus, WFD_NFOCUS)
    STAB_SET_IDX(STAB_F_DBOOST, dboost, WFD_NBOOST)
    STAB_SET_IDX(STAB_F_DBOOSTAT, dboostat, WFD_NBOOSTAT)
    STAB_SET_IDX(STAB_F_DQUAL, dqual, WFD_NQUAL) /* dofhalf: wf_poll writes WFD_QUAL_FILE with the others */
    if (g_wf_caps & WF_CAP_GEO) /* LENSFX: only with their caps (the rows are not built without) */
    {
        STAB_SET_IDX(STAB_F_CA, xca, WFX_NCA)
        STAB_SET_IDX(STAB_F_RADIAL, xradial, WFX_NRADIAL)
        STAB_SET_IDX(STAB_F_DISTORT, xdistort, WFX_NDISTORT)
    }
    if (g_wf_caps & WF_CAP_SOFT) /* softlens */
    {
        STAB_SET_IDX(STAB_F_SOFT, xsoft, WFX_NSOFT)
    }
    if (g_wf_caps & WF_CAP_VIG)
    {
        STAB_SET_IDX(STAB_F_VIG, xvig, WFX_NVIG)
        STAB_SET_IDX(STAB_F_NATVIG, xnatvig, WFX_NNATVIG)
    }
    if (g_wf_caps & WF_CAP_LENS) /* lensview #17: Off, Cinematics only, Whole game - the file's 0 / 1 / 2 */
    {
        STAB_SET_IDX(STAB_F_LVIEW, lview, WLV_N)
    }
    if (g_wf_caps & WF_CAP_CARS) /* car gloss's five (wf_poll writes their file); the mode and Car preset are
                                  * stab_sync_now's (an ask); a row changed: the menu's numbers (Car preset Custom) */
    {
        const int cg0[5] = {g_wf.cgamt, g_wf.cgsmooth, g_wf.cgfres, g_wf.cgmetal, g_wf.cgreach};
        STAB_SET_IDX(STAB_F_CGAMT, cgamt, WFC_NAMT)
        STAB_SET_IDX(STAB_F_CGSMOOTH, cgsmooth, WFC_NSMOOTH)
        STAB_SET_IDX(STAB_F_CGFRES, cgfres, WFC_NFRES)
        STAB_SET_IDX(STAB_F_CGMETAL, cgmetal, WFC_NMETAL)
        STAB_SET_IDX(STAB_F_CGREACH, cgreach, WFC_NREACH)
        const int cg1[5] = {g_wf.cgamt, g_wf.cgsmooth, g_wf.cgfres, g_wf.cgmetal, g_wf.cgreach};
        if (memcmp(cg0, cg1, sizeof(cg0)) != 0)
            g_wf.cgbase = 0;
    }
    if (g_wf_caps & WF_CAP_EV) /* O17: the same */
    {
        STAB_SET_IDX(STAB_F_EV, xev, WFX_NEV)
    }
    if (wfl_ready(g_wf)) /* the lens rows: only with a usable list (they are not built without one) */
    {
        STAB_SET_IDX(STAB_F_ANA, ana, WFL_NANA)
        STAB_SET_IDX(STAB_F_AMT, amt, WFL_NAMT)
        if (v.v[STAB_F_LENSALL] != old.v[STAB_F_LENSALL])
        {
            const int k = stab_clamp(v.v[STAB_F_LENSALL], g_wf.nl + 1);
            ch |= stab_lens_pick(g_wf, k > 0 ? g_wf.l[k - 1].num : 0);
        }
        else if (v.v[STAB_F_LENS] != old.v[STAB_F_LENS])
        {
            const int k = stab_clamp(v.v[STAB_F_LENS], wfl_simple_n(g_wf) + 1);
            ch |= stab_lens_pick(g_wf, k > 0 ? wfl_simple_num(g_wf, k - 1) : 0);
        }
    }
#undef STAB_SET_IDX
    if (v.v[STAB_F_EI] != old.v[STAB_F_EI])
    {
        const int to = WF_EI_MIN + stab_clamp(v.v[STAB_F_EI], WF_NEI);
        ch |= g_wf.ei != to, g_wf.ei = to;
    }
    if ((v.v[STAB_F_FILM] != old.v[STAB_F_FILM] || v.v[STAB_F_ON] != old.v[STAB_F_ON]) && g_wf.n > 0)
    {
        const int pick = v.v[STAB_F_FILM] != old.v[STAB_F_FILM] ? stab_clamp(v.v[STAB_F_FILM], g_wf.n)
                         : g_wf.pick >= 0 && g_wf.pick < g_wf.n ? g_wf.pick
                                                                 : wf_default_pick(g_wf);
        const bool on = v.v[STAB_F_ON] != 0;
        ch |= g_wf.pick != pick || g_wf.on != on;
        g_wf.pick = pick, g_wf.on = on;
    }
    return ch;
}
static inline bool stab_light_ok(void)
{
    const int rs = tc_row_rs();
    return tc_row_shown() && rs != TC_RS_BLOCKED && rs != TC_RS_OFF;
}

/* ---- the VI-Patch page (VPVT 3, stab.h STAB_VP_BINDS) <-> g_vp, g_ival and menu.inc's g_gpx (under mpad_lock) ---- */
/* the entry the menu owns with this slot, -1 none (looked up at each use: at most MD_VP_MAX entries, and no order to
 * keep with vp_load's parse) */
static int stab_vp_ent(const char *slot)
{
    for (int i = 0; slot && i < g_vp.n; i++)
        if (md_vp_owned(g_vp.e[i]) && strcmp(g_vp.e[i].slot, slot) == 0)
            return i;
    return -1;
}
static int stab_vp_fam(const char *id)
{
    for (int f = 0; id && f < VP_FAM_N; f++)
        if (strcmp(VP_FAMILIES[f].id, id) == 0)
            return f;
    return -1;
}
static int g_stab_vp_room = STAB_LK_UNKNOWN; /* Code room's reading at the last lock (stab_locks_now) */
/* VPVT 5 (3.3): the ViceTuner page's State, from menu_lk.inc's g_lk_ps (lk_poll) and the rows now */
static_assert((int)STAB_VT_ST_READY == (int)LK_ST_READY && (int)STAB_VT_ST_NEXT == (int)LK_ST_NEXT &&
                  (int)STAB_VT_ST_BYTES == (int)LK_ST_BYTES && (int)STAB_VT_ST_NOTICK == (int)LK_ST_NOTICK &&
                  (int)STAB_VT_ST_STOCK == (int)LK_ST_STOCK && (int)STAB_VT_NST == (int)LK_ST_COUNT,
              "stab.h's State words by menu_lk.h's LK_ST_* order");
static inline int stab_vt_word_now(void)
{
    return stab_vt_state_word(g_lk_ps.state, lk_is_stock(g_lk));
}
/* VPVT 2 / 3.1 / 3.3: every row's lock word as the sources stand */
static void stab_locks_now(uint8_t lock[STAB_NDEFS])
{
    memset(lock, 0, STAB_NDEFS);
    stab_vp_state s{};
    s.found = g_vp.found;
    bool pick[MD_VP_MAX];
    md_vp_picks(g_vp, pick);
    s.room = md_vp_room(g_vp, pick, g_vp.bmask);
    s.refused = g_vp.refused >= 0;
    for (int k = 0; k < STAB_NVPB; k++)
    {
        const stab_vp_bind &b = STAB_VP_BINDS[k];
        const int nm = b.how == STAB_VB_FAMILY ? STAB_VB_MEM : b.how == STAB_VB_ENTRY ? 1 : 0;
        for (int m = 0; m < nm; m++)
        {
            const int e = stab_vp_ent(b.how == STAB_VB_FAMILY ? b.mem[m] : b.slot);
            if (e >= 0)
                s.owned[k]++, s.reach[k] += !md_vp_untested_grey(g_vp, g_vp.e[e]);
        }
    }
    stab_vp_locks(s, lock);
    g_stab_vp_room = stab_vp_room_lock(s.room, s.refused);
    stab_vt_locks(stab_vt_word_now(), lock); /* VPVT 5 */
}
/* the page's values from their sources (a held pick shows Off: its pick was taken away) */
static void stab_vals_from_vp(stab_vals &v)
{
    for (int k = 0; k < STAB_NVPB; k++)
    {
        const stab_vp_bind &b = STAB_VP_BINDS[k];
        int x = 0;
        switch (b.how)
        {
        case STAB_VB_ENTRY:
        {
            const int e = stab_vp_ent(b.slot);
            x = e >= 0 && g_vp.e[e].pick ? 1 : 0;
            break;
        }
        case STAB_VB_FAMILY: /* a member a later file adds (on the ViceFX page only) shows as none */
            for (int m = 0; m < STAB_VB_MEM && !x; m++)
            {
                const int e = stab_vp_ent(b.mem[m]);
                x = e >= 0 && g_vp.e[e].pick ? m + 1 : 0;
            }
            break;
        case STAB_VB_WSTORY:
            x = g_ival[IT_WSTORY] == 1 ? 1 : 0;
            break;
        case STAB_VB_BLUR:
            x = g_ival[IT_BLUR] == BLUR_ON ? 1 : 0;
            break;
        case STAB_VB_DARK:
            x = g_gpx.dark ? 1 : 0;
            break;
        case STAB_VB_AIMVIG:
            x = g_gpx.aimvig ? 1 : 0;
            break;
        case STAB_VB_FLARE:
            x = g_gpx.flare_off ? 0 : 1;
            break;
        case STAB_VB_UNTESTED:
            x = g_vp.untested ? 1 : 0;
            break;
        case STAB_VB_MIRROR: /* all39e: stab_vals_from_lk copies its ViceTuner row's */
            break;
        case STAB_VB_ROOM: /* the fallback shows it as a value */
            x = g_stab_vp_room - STAB_LK_FITS;
            break;
        default:
            break;
        }
        v.v[b.field] = x;
    }
}
/* the page's picks that differ from old into their sources, as a press of the ViceFX row: A through md_vp_set_entry /
 * md_vp_set_family (the untested rule, R9, R2, a family's members exclusive), B the value and its press's cross-checks.
 * True when one was taken or refused (stab_sync_now then relocks and puts the true values back in the same sync) */
static bool stab_vals_to_vp(const stab_vals &v, const stab_vals &old)
{
    bool any = false, vals = false, vpb = false;
    for (int k = 0; k < STAB_NVPB; k++)
    {
        const stab_vp_bind &b = STAB_VP_BINDS[k];
        const int to = v.v[b.field];
        if (to == old.v[b.field])
            continue;
        any = true;
        switch (b.how)
        {
        case STAB_VB_ENTRY:
        {
            const int a = md_vp_set_entry(g_vp, stab_vp_ent(b.slot), to != 0);
            vals |= a == MD_VPP_PICK;
            vpb |= a != MD_VPP_NONE; /* MD_VPP_DRAW refused (R9): the ViceFX page's note, Code room's word */
            break;
        }
        case STAB_VB_FAMILY:
        {
            const int ent = to > 0 && to <= STAB_VB_MEM ? stab_vp_ent(b.mem[to - 1]) : -1;
            if (to > 0 && ent < 0)
                break; /* a member not in the file: refused, put back */
            int fov = g_ival[IT_FOV];
            const int a = md_vp_set_family(g_vp, stab_vp_fam(b.slot), ent, &fov);
            if (a == MD_VPP_PICK)
                g_ival[IT_FOV] = fov, vals = true; /* R2: an Ultrawide value set Field of view to 100 % */
            vpb |= a != MD_VPP_NONE;
            break;
        }
        case STAB_VB_WSTORY: /* as a press of the ViceFX row (menu.inc menu_press): one weather patch at a time, its code's
                              * room (the largest VI-Patch pick in the way goes off: the last pick wins) */
            g_ival[IT_WSTORY] = to ? 1 : 0;
            if (to)
                g_ival[IT_WEATHER] = 0;
            md_vp_builtin_set(g_vp, IT_WSTORY, md_vp_bmask_of(g_ival[IT_WSTORY], g_ival[IT_FOV], g_ival[IT_OVERLAY], g_wf.lview != 0));
            vals = vpb = true;
            break;
        case STAB_VB_BLUR:
            g_ival[IT_BLUR] = to ? BLUR_ON : BLUR_OFF;
            vals = true;
            break;
        case STAB_VB_DARK:
            g_gpx.dark = to ? 1 : 0;
            vals = true;
            break;
        case STAB_VB_AIMVIG:
            g_gpx.aimvig = to ? 1 : 0;
            vals = true;
            break;
        case STAB_VB_FLARE:
            g_gpx.flare_off = to ? 0 : 1;
            g_gg.nolensflare = to != 0; /* the Game graphics row it idles, in step (it too acts at the next launch) */
            vals = true;
            break;
        case STAB_VB_UNTESTED:
            g_vp.untested = to != 0;
            g_vp.refused = -1;
            vals = vpb = true;
            break;
        default: /* LOCK, ROOM: always locked, never taken */
            break;
        }
    }
    if (vpb && (g_menu_page == MD_VP || g_menu_page == MD_VPG)) /* the ViceFX page up: drawn as it is now */
        md_vp_build(g_vp, g_menu_page);
    if (vals)
    {
        g_menu_values++; /* the worker writes the switches (menu_write_switches: md_vp_switches, the patch-* files) */
        menu_refresh();
    }
    if (vpb || vals)
        __atomic_add_fetch(&g_menu_change, 1u, __ATOMIC_RELAXED);
    return any;
}
/* ---- the ViceTuner page (VPVT 5, 3.3; stab.h STAB_F_T*, lk_words.h) <-> menu_lk.inc's g_lk (under mpad_lock) ---- */
static void stab_vals_from_lk(stab_vals &v)
{
    v.v[STAB_F_TSTATE] = stab_vt_state_idx(stab_vt_word_now()); /* the fallback shows it as a value */
    v.v[STAB_F_TLOOK] = g_lk.profile >= 0 && g_lk.profile < VT_PRESET_COUNT ? g_lk.profile : 0;
    stab_vt_from(g_lk, v); /* the value rows through their grids (stab.h lkw_of) */
    for (int k = 0; k < STAB_NVPB; k++) /* all39e: the VI-Patch page's mirrors (Vignette, Game bloom) */
        if (STAB_VP_BINDS[k].how == STAB_VB_MIRROR)
            v.v[STAB_VP_BINDS[k].field] = v.v[STAB_VP_BINDS[k].lock];
}
/* the page's picks that differ from old into g_lk, as a press of the ViceFX menu's look rows: Look through lk_pick (0
 * Off, the kept look stays), a value row its grid's value; then lk_pad's tail - lk_poll publishes the table at once and
 * writes look.txt 1 s later, the Look's hold follows. True when one was taken */
static bool stab_vals_to_lk(const stab_vals &v0, const stab_vals &old)
{
    stab_vals v = v0; /* all39e: a VI-Patch mirror moved is its ViceTuner row moved */
    for (int k = 0; k < STAB_NVPB; k++)
    {
        const stab_vp_bind &b = STAB_VP_BINDS[k];
        if (b.how == STAB_VB_MIRROR && v0.v[b.field] != old.v[b.field] && v0.v[b.lock] == old.v[b.lock])
            v.v[b.lock] = v0.v[b.field];
    }
    bool any = false;
    if (v.v[STAB_F_TLOOK] != old.v[STAB_F_TLOOK])
        lk_pick(g_lk, v.v[STAB_F_TLOOK]), any = true;
    any = stab_vt_to(v, old, g_lk) || any; /* a moved index only: an off-grid value shown is not written back */
    if (!any)
        return false;
    lk_clamp(g_lk); /* a grid's value is one already */
    md_build_lk_page(g_lk, g_lk_ps);
    __atomic_add_fetch(&g_lk_rev, 1u, __ATOMIC_RELEASE);
    lk_hold_sync(); /* the film's hold and WINDYLIGHTING's Look row; g_menu_change */
    return true;
}
/* the last sync's figures, for the worker's log */
static volatile uint32_t g_stab_sync_taken = 0, g_stab_sync_refused = 0, g_stab_sync_refreshed = 0;
static volatile int g_stab_last_row = -1, g_stab_last_from = -1, g_stab_last_to = -1;
/* one sync (THIET-KE 5.2): the game's words to g_wf, then g_wf to the words. Any thread; takes mpad_lock */
static void stab_sync_now(void)
{
    if (!g_stab_pages.builds)
        return;
    mpad_lock();
    stab_vals v, old;
    stab_vals_from_wf(v);
    stab_vals_from_vp(v); /* VPVT 3 */
    stab_vals_from_lk(v); /* VPVT 5 */
    old = v;
    const bool lv0 = g_wf.lview != 0;
    const stab_hold h = {stab_light_ok()};
    stab_sync_out o;
    stab_sync_rows(g_stab_pages, v, h, o);
    if (o.taken > 0 && stab_vals_to_wf(v, old))
    {
        md_build_wf_page(g_wf);
#ifndef MD_WA
        md_build_wl_page(g_wf);
#endif
        wf_publish(g_wf);
        __atomic_add_fetch(&g_wf_changes, 1u, __ATOMIC_ACQ_REL);
        __atomic_add_fetch(&g_menu_change, 1u, __ATOMIC_RELAXED);
    }
    if (lv0 != (g_wf.lview != 0)) /* lensview #17: its code's room on the VI-Patch page, as the ViceFX row's press */
        md_vp_builtin_set(g_vp, IT_FOV, md_vp_bmask_of(g_ival[IT_WSTORY], g_ival[IT_FOV], g_ival[IT_OVERLAY], g_wf.lview != 0));
    if (v.v[STAB_F_FOV] != old.v[STAB_F_FOV]) /* the main page's Field of view, as a press of its row (menu_press) */
    {
        const int pick = stab_fov_pick(v.v[STAB_F_FOV]);
        if (pick != g_ival[IT_FOV])
        {
            g_ival[IT_FOV] = pick;
            md_vp_builtin_set(g_vp, IT_FOV, md_vp_bmask_of(g_ival[IT_WSTORY], g_ival[IT_FOV], g_ival[IT_OVERLAY], g_wf.lview != 0));
            g_menu_values++; /* the worker writes the switch and the live word (fov_live) */
            menu_refresh();
            __atomic_add_fetch(&g_menu_change, 1u, __ATOMIC_RELAXED);
        }
    }
    if ((g_wf_caps & WF_CAP_CARS) && v.v[STAB_F_CGMODE] != old.v[STAB_F_CGMODE]) /* Glossy cars: an ask to the worker,
                                                                                   * as the ViceFX row's press */
    {
        const int to = stab_clamp(v.v[STAB_F_CGMODE], WFC_NMODE);
        if (to != g_wf.cgmode && (g_wf.cgflags & (int)(WFC_VF_KILL | WFC_VF_NOSTATE)) == 0)
        {
            wfc_mode_ask(g_wf, to);
            md_build_wf_page(g_wf);
            wf_publish(g_wf);
            __atomic_add_fetch(&g_menu_change, 1u, __ATOMIC_RELAXED);
        }
    }
    if ((g_wf_caps & WF_CAP_CARS) && v.v[STAB_F_CGPRESET] != old.v[STAB_F_CGPRESET]) /* Car preset: as the ViceFX
                                                                                       * row's (wfc_pick_set); refused:
                                                                                       * the next sync shows what is */
    {
        if (wfc_pick_set(g_wf, stab_clamp(v.v[STAB_F_CGPRESET], WFC_NPRESET)))
        {
            md_build_wf_page(g_wf);
            wf_publish(g_wf);
            __atomic_add_fetch(&g_menu_change, 1u, __ATOMIC_RELAXED);
        }
    }
    if (o.light >= 0 && h.light_ok && o.light != tc_row_val())
    {
        tc_row_press(); /* tclight.inc's worker writes it at its next poll */
        __atomic_add_fetch(&g_menu_change, 1u, __ATOMIC_RELAXED);
    }
    const bool vp = o.taken > 0 && stab_vals_to_vp(v, old); /* VPVT 3: the VI-Patch page's picks */
    const bool lk = o.taken > 0 && stab_vals_to_lk(v, old); /* VPVT 5: the ViceTuner page's */
    if (vp || lk)
    {
        /* the locks follow at once (Untested entries, Code room, State), and a pick the source refused shows its true
         * value in this sync: the second pass of step 2 (stab.h stab_refresh_rows) */
        uint8_t lock[STAB_NDEFS];
        stab_locks_now(lock);
        (void)stab_apply_locks(g_stab_pages, lock);
        stab_vals_from_vp(v);
        stab_vals_from_lk(v);
        v.v[STAB_F_FOV] = stab_fov_idx(g_ival[IT_FOV]); /* R2: Ultrawide took Field of view to 100 % */
        stab_refresh_rows(g_stab_pages, v, nullptr, o);
    }
    mpad_unlock();
    if (o.taken)
    {
        g_stab_last_row = o.last_row;
        g_stab_last_from = o.last_from;
        g_stab_last_to = o.last_to;
        __atomic_add_fetch(&g_stab_sync_taken, (uint32_t)o.taken, __ATOMIC_RELEASE);
    }
    if (o.refused)
        __atomic_add_fetch(&g_stab_sync_refused, (uint32_t)o.refused, __ATOMIC_RELAXED);
    if (o.refreshed)
        __atomic_add_fetch(&g_stab_sync_refreshed, (uint32_t)o.refreshed, __ATOMIC_RELAXED);
}

/* ---- the pages (built in the tab hook, on the game's thread that builds the menu) ---- */
static void stab_film_name(char *out, size_t cap, const char *pre, const char *name, int num)
{
    /* G9 (PC parity 12-18): a list label as the PC's Settings tab writes it [settings_tab.rs build(): the film and
     * lens names as they are, mixed case and punctuation kept ("Swirl, Helios 44-2"), a LUT can as "LUT <name>"]:
     * the game's own font draws the tab, not the ViceFX pill's. num > 0 only for All lenses (PS5 only: "by its
     * number"); the Film and Lens lists have no place number, as the PC's. Only a byte outside printable ASCII turns
     * to a space. */
    int o = num > 0 ? snprintf(out, cap, "%d ", num) : 0;
    for (int k = 0; k < 2; k++)
        for (const char *p = k ? name : pre; p && *p && o >= 0 && (size_t)o + 1 < cap; p++)
            out[o++] = *p >= ' ' && *p <= '~' ? *p : ' ';
    if (o >= 0 && (size_t)o < cap)
        out[o] = 0;
}
#ifdef WF_CAP_LENS
#define STAB_CAPS_NOW (g_wf_caps)
#else
#define STAB_CAPS_NOW 0u
#endif
/* the locks alone, as the state is now (a page of ours collected: stab_collect_c, before its sync): no name formatting,
 * no dynamic list, no label (stab.h stab_apply_locks) */
static void stab_relock(void)
{
    if (!g_stab_pages.builds)
        return;
    uint8_t lock[STAB_NDEFS];
    mpad_lock();
    stab_locks_now(lock);
    (void)stab_apply_locks(g_stab_pages, lock);
    mpad_unlock();
}
static bool stab_build_now(void)
{
    stab_env e{};
    if (g_gb != GB_0102) /* the file has to be VI-Patch's for this version; the title id is not the only one */
        e.nofile_about = "No VI-Patch file. Put VI-Patch's file for game version 01.003.001 in /data/viceFx/ps5-fg-patches/ and "
                         "launch the game again.";
    e.lock_keep = !STAB_LOCK_ONE; /* the fallback (K1): a locked row keeps its values */
    const wfw_ev_list evl; /* O17: the EV words' pointers on the stack (no static table) */
    /* PCTAB P2: the PC's words (wf_words.h WFW_*), not the pills' capitals; the rows not there yet keep the pills' */
    e.names[STAB_F_HAL] = {WFW_HAL, WF_NHAL};
    e.names[STAB_F_GRAIN] = {WFW_GRAIN, WF_NGRAIN};
    e.names[STAB_F_STREAK] = {WFW_STREAK, WL_NSTREAK}; /* P7: "Lens flare, UDS style" (the pill: UDS FLARE) */
    e.names[STAB_F_STR] = {WFW_STR, WF_NSTR};
    e.names[STAB_F_CON] = {WFW_CON, WF_NCON};
    e.names[STAB_F_HDR] = {WFW_HDR, WF_NHDR};
    e.names[STAB_F_EI] = {WFW_EI, WF_NEI};
    e.names[STAB_F_BLOOM] = {WFW_BLOOM, WF_NBLOOM};
    e.names[STAB_F_GAUGE] = {WFW_GAUGE, WF_NGAUGE};
    e.names[STAB_F_SSTR] = {WFW_SSTR, WL_NSSTR};
    e.names[STAB_F_SCOL] = {WFW_SCOL, WL_NSCOL};
    e.names[STAB_F_INPUT] = {WFW_INPUT, WFX_NINPUT}; /* FILM3: listed with their caps */
    e.names[STAB_F_HALSTR] = {WFW_HSTR, WFX_NHSTR};
    e.names[STAB_F_MIST] = {WFW_MIST, WFX_NMIST};
    e.names[STAB_F_GRAINHL] = {WFW_GRAINHL, WFX_NGHL};
    e.names[STAB_F_DOF] = {WFW_DOF, WFD_NDOF}; /* FILM3 8: with WF_CAP_DOF and its kernels made */
    e.names[STAB_F_DSCALE] = {WFW_SCALE, WFD_NSCALE};
    e.names[STAB_F_DSTOP] = {WFW_STOP, WFD_NSTOP};
    e.names[STAB_F_DFOCUS] = {WFW_FOCUS, WFD_NFOCUS};
    e.names[STAB_F_DBOOST] = {WFW_BOOST, WFD_NBOOST};
    e.names[STAB_F_DBOOSTAT] = {WFW_BOOSTAT, WFD_NBOOSTAT};
    e.names[STAB_F_DQUAL] = {WFW_DQUAL, WFD_NQUAL};
    e.dof_ok = __atomic_load_n(&g_wd_live_ok, __ATOMIC_ACQUIRE) != 0; /* -1 not known yet: listed, as the menu */
    e.names[STAB_F_FOV] = {WFW_FOV, WF_NW(WFW_FOV)};
    e.names[STAB_F_ANA] = {WFW_ANA, WFL_NANA}; /* fixed labels: given at the first build, used with the cap */
    e.names[STAB_F_AMT] = {WFW_AMT, WFL_NAMT};
    e.names[STAB_F_CA] = {WFW_CA, WFX_NCA}; /* LENSFX: listed with their caps (e.caps below) */
    e.names[STAB_F_VIG] = {WFW_VIG, WFX_NVIG};
    e.names[STAB_F_NATVIG] = {WFW_NATVIG, WFX_NNATVIG};
    e.names[STAB_F_RADIAL] = {WFW_RADIAL, WFX_NRADIAL};
    e.names[STAB_F_DISTORT] = {WFW_DISTORT, WFX_NDISTORT};
    e.names[STAB_F_SOFT] = {WFW_SOFT, WFX_NSOFT}; /* softlens */
    e.names[STAB_F_LVIEW] = {WFW_LVIEW, WLV_N}; /* lensview #17: with the lens's rows (e.caps below) */
    e.names[STAB_F_CGPRESET] = {WFW_CGPRESET, WFC_NPRESET}; /* Car preset: the seventh (Params file) shown only */
    e.names[STAB_F_CGMODE] = {WFW_CGPRESET, WFC_NMODE}; /* car gloss: listed with WF_CAP_CARS (e.caps) */
    e.names[STAB_F_CGAMT] = {WFW_CGAMT, WFC_NAMT};
    e.names[STAB_F_CGSMOOTH] = {WFW_CGSMOOTH, WFC_NSMOOTH};
    e.names[STAB_F_CGFRES] = {WFW_CGFRES, WFC_NFRES};
    e.names[STAB_F_CGMETAL] = {WFW_CGMETAL, WFC_NMETAL};
    e.names[STAB_F_CGREACH] = {WFW_CGREACH, WFC_NREACH};
    e.names[STAB_F_EV] = {evl.s, WFX_NEV}; /* O17: with WF_CAP_EV */
    stab_vp_names(e); /* VPVT 3: the VI-Patch page's words (stab.h STAB_VP_BINDS) */
    stab_vt_names(e); /* VPVT 5: the ViceTuner page's (lk_words.h, made once) */
    mpad_lock();
    /* the lens rows' lists (with WF_CAP_LENS and a usable list.tsv; without, the rows are not built) */
    const bool lens = (STAB_CAPS_NOW & STAB_CAP_LENS) != 0u && wfl_ready(g_wf);
    if (lens)
    {
        const int nl = g_wf.nl > WFL_MAX ? WFL_MAX : g_wf.nl, ns = g_wf.ns > WFL_SHORT_MAX ? WFL_SHORT_MAX : g_wf.ns;
        snprintf(g_stab_lall_txt[0], sizeof(g_stab_lall_txt[0]), "OFF");
        g_stab_lall_s[0] = g_stab_lens_s[0] = g_stab_lall_txt[0];
        for (int i = 0; i < nl; i++)
        {
            stab_film_name(g_stab_lall_txt[1 + i], sizeof(g_stab_lall_txt[1 + i]), nullptr, g_wf.l[i].name, g_wf.l[i].num);
            g_stab_lall_s[1 + i] = g_stab_lall_txt[1 + i];
        }
        snprintf(g_stab_lens_txt[0], sizeof(g_stab_lens_txt[0]), "%s", WFW_LENSNONE[0]); /* P10: the PC's words */
        g_stab_lens_s[0] = g_stab_lens_txt[0];
        int n = 1;
        for (int i = 0; i < nl && n < WFL_MAX + 1; i++, n++) /* the looks, then every other lens: names, no number */
        {
            const int at = wfl_simple_at(g_wf, i);
            stab_film_name(g_stab_lens_txt[n], sizeof(g_stab_lens_txt[n]), nullptr,
                           at < 0 ? "" : i < ns ? g_wf.s[i].look : g_wf.l[at].name, 0);
            g_stab_lens_s[n] = g_stab_lens_txt[n];
        }
        e.names[STAB_F_LENS] = {g_stab_lens_s, n};
        e.names[STAB_F_LENSALL] = {g_stab_lall_s, 1 + nl};
    }
    const int n = g_wf.n < 0 ? 0 : g_wf.n > WF_ID_MAX ? WF_ID_MAX : g_wf.n;
    for (int i = 0; i < n; i++)
    {
        /* the PC's list: the films, then the LUT cans as "LUT <name>" (ids above WF_ID_FILMS), no place number */
        stab_film_name(g_stab_film_txt[i], sizeof(g_stab_film_txt[i]), g_wf.e[i].id > WF_ID_FILMS ? "LUT " : nullptr,
                       g_wf.e[i].name, 0);
        g_stab_film_s[i] = g_stab_film_txt[i];
    }
    e.nfilm = n;
    e.names[STAB_F_FILM] = {g_stab_film_s, n};
    /* VPVT 3: the VI-Patch page always (no file: its rows say so); STAB_CAP_NOCLOTH with it since the owner's yes (Q1,
     * 12-20 "minh cho phep": every row the PC has);
     * VPVT 5: the ViceTuner page always (State says whether the look's hook is in) */
    e.caps = ((lens ? STAB_CAPS_NOW : STAB_CAPS_NOW & ~STAB_CAP_LENS) & ~(STAB_CAP_VP | STAB_CAP_NOCLOTH | STAB_CAP_VT)) |
             STAB_CAP_VIEW | STAB_CAP_VP | STAB_CAP_NOCLOTH | STAB_CAP_VT;
    e.light = tc_row_shown();
    stab_locks_now(e.lock);
    const bool ok = stab_build(g_stab_pages, e, (const void *const *)g_stab_vt);
    /* the new labels' text objects, before the lookup may answer them */
    const uint32_t from = __atomic_load_n(&g_stab_nlab, __ATOMIC_ACQUIRE), to = g_stab_pages.L.n;
    for (uint32_t i = from; i < to && i < STAB_LAB_MAX; i++)
        g_stab_text[i][0] = GAME_BASE + GB(STAB_VA_TEXT_VT), g_stab_text[i][1] = (uint64_t)(uintptr_t)g_stab_pages.L.s[i];
    if (to > from)
        __atomic_store_n(&g_stab_nlab, to, __ATOMIC_RELEASE);
    mpad_unlock();
    return ok;
}

/* ---- the C sides of the entries (game threads: no file, no log) ---- */
extern "C" __attribute__((used)) void stab_tabs_c(void *list, const uint32_t *selected)
{
    const uint32_t mode = stab_mode();
    if (!stab_ready() || (mode != STAB_MODE_ON && mode != STAB_MODE_DUMP) || !list)
        return;
    (void)stab_build_now();
    typedef uint32_t (*count_fn)(void *);
    typedef void *(*alloc_fn)(uint64_t);
    typedef void (*ctor_fn)(void *);
    typedef void (*add_fn)(void *, void *);
    const alloc_fn alloc = (alloc_fn)(uintptr_t)(GAME_BASE + GB(STAB_VA_ALLOC));
    const ctor_fn ctor = (ctor_fn)(uintptr_t)(GAME_BASE + GB(STAB_VA_TAB_CTOR));
    const add_fn add = (add_fn)(uintptr_t)(GAME_BASE + GB(STAB_VA_TAB_ADD));
    uint32_t added = 0, count0 = 0, sel = selected ? *selected : 0xFFFFFFFFu;
    for (int p = 0; p < STAB_NTABS; p++) /* all39d: a tab each part of a page (stab.h STAB_PARTS) */
    {
        if (g_stab_pages.tab_rows[p] <= 0)
            continue;
        const count_fn cnt = (count_fn)(*(void *const *const *)list)[0x80 / 8];
        const uint32_t count = cnt(list);
        if (!added)
            count0 = count;
        uint8_t *o = (uint8_t *)alloc(0x40);
        if (!o)
        {
            stab_ev_put(STAB_EV_ALLOC0, (uint32_t)p, 0, 0);
            break;
        }
        memset(o, 0, 0x18);
        ctor(o);
        uint32_t desc[4];
        stab_desc(g_stab_pages, p, desc, g_stab_shared.tab_site == 1); /* VPVT 1: "VI-Patch (ViceFX)" beside VI-Patch's */
        stab_tab_fill(o, GAME_BASE + GB(STAB_VA_TAB_VT), GAME_BASE + GB(STAB_VA_TAB_VT10), desc, sel == count);
        add(list, o);
        added++;
    }
    __atomic_add_fetch(&g_stab_tabs_added, added, __ATOMIC_RELAXED);
    stab_ev_put(STAB_EV_TABS, added, count0, sel);
}

/* a template from a member of the game's: 0x40 bytes of a, 0x40 of its data (as .3's keep) */
static void stab_keep(int slot, const uint64_t *a, const uint8_t *data, uint32_t hash, uint32_t type)
{
    if (g_stab_tpl_ok[slot])
        return;
    memcpy(&g_stab_tpl[slot][0], a, 0x40);
    memcpy(&g_stab_tpl[slot][16], data, 0x40);
    g_stab_tpl_at[slot][0] = (uint64_t)(uintptr_t)a, g_stab_tpl_at[slot][1] = a[0],
    g_stab_tpl_at[slot][2] = (uint64_t)(uintptr_t)data;
    __atomic_store_n(&g_stab_tpl_ok[slot], 1u, __ATOMIC_RELEASE);
    stab_ev_put(STAB_EV_TPL, (uint32_t)slot, hash, type, (uint64_t)(uintptr_t)a, a[0], (uint64_t)(uintptr_t)data);
}
/* a member's attribute through its own getter: the u32 it points at, 0xFFFFFFFF none */
static uint32_t stab_member_attr(const uint8_t *data, uint32_t id_va)
{
    const uint64_t obj = *(const uint64_t *)(const void *)data;
    if (obj < 0x10000ull)
        return 0xFFFFFFFFu;
    typedef const uint32_t *(*get_fn)(const void *, uint32_t);
    const get_fn get = (get_fn)(*(const uint64_t *)(uintptr_t)(*(const uint64_t *)(uintptr_t)obj + 8));
    const uint32_t *p = get((const void *)(uintptr_t)obj, stab_game_u32(id_va));
    return p ? *p : 0xFFFFFFFFu;
}
extern "C" __attribute__((used)) uint64_t stab_visit_c(uint64_t visitor, uint64_t member, uint64_t a2, uint64_t a3,
                                                     uint64_t a4, uint64_t a5)
{
    const uint32_t mode = stab_mode();
    if (mode == STAB_MODE_OFF)
        return stab_visit_orig(visitor, member, a2, a3, a4, a5);
    const uint64_t *m = (const uint64_t *)(uintptr_t)member;
    const uint64_t *a = m ? (const uint64_t *)(uintptr_t)m[0] : nullptr;
    const uint8_t *data = a ? (const uint8_t *)(uintptr_t)a[1] : nullptr;
    if (data && (uintptr_t)data >= 0x10000u)
    {
        uint32_t hash;
        memcpy(&hash, data + 0x18, 4);
        const uint32_t type = data[0x1C];
        if (!g_stab_tpl_ok[0] && hash == STAB_HASH_CHOICE && type == 6)
            stab_keep(0, a, data, hash, type);
        else if (!g_stab_tpl_ok[1] && hash == STAB_HASH_SWITCH && type == 0)
            stab_keep(1, a, data, hash, type);
        if (mode == STAB_MODE_DUMP)
        {
            if (!g_stab_tpl_ok[2] && type == 6)
                stab_keep(2, a, data, hash, type);
            if (!g_stab_tpl_ok[3] && type == 0)
                stab_keep(3, a, data, hash, type);
            if (g_stab_dumped < STAB_DUMP_MAX)
            {
                const uint32_t page = stab_member_attr(data, 0xE799360u);
                if (page != 0xFFFFFFFFu)
                {
                    __atomic_add_fetch(&g_stab_dumped, 1u, __ATOMIC_RELAXED);
                    stab_ev_put(STAB_EV_DUMP, type, hash, page, stab_member_attr(data, 0xE799380u),
                                stab_member_attr(data, 0xE79935Cu), stab_member_attr(data, 0xE799350u));
                }
            }
        }
    }
    uint32_t w = __atomic_load_n(&g_stab_wanted, __ATOMIC_ACQUIRE);
    if (g_stab_tpl_ok[0] && g_stab_tpl_ok[1] && w != 0 &&
        *(const uint32_t *)(uintptr_t)(visitor + 0x10) == STAB_PAGE + w - 1u && /* the visitor's own page (RE) */
        __atomic_compare_exchange_n(&g_stab_wanted, &w, 0u, false, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE))
    {
        const uint32_t vpage = *(const uint32_t *)(uintptr_t)(visitor + 0x10);
        const int p = (int)w - 1;
        uint32_t in = 0, stopped = 0;
        for (int i = 0; i < STAB_NDEFS; i++)
            {
                stab_row &r = g_stab_pages.row[i];
                if (!r.listed || r.tab != p) /* all39d: the rows of this tab */
                    continue;
                uint32_t cap, taken;
                if (!stab_pool(&cap, &taken) || !stab_row_fits(cap, taken, g_stab_per_row))
                {
                    stopped++;
                    break;
                }
                if (!r.member)
                {
                    uint64_t *c = g_stab_members[i];
                    memcpy(c, g_stab_tpl[STAB_DEFS[i].kind == STAB_SWITCH ? 1 : 0], sizeof(g_stab_members[i]));
                    c[16] = (uint64_t)(uintptr_t)&r.attr; /* data[0]: our attribute object */
                    c[1] = (uint64_t)(uintptr_t)&c[16];   /* a[1]: our data */
                    r.member = c;
                }
                uint64_t ours[3] = {(uint64_t)(uintptr_t)r.member, 0, (uint64_t)(uintptr_t)&r.value};
                (void)stab_visit_orig(visitor, (uint64_t)(uintptr_t)ours, a2, a3, a4, a5);
                in++;
            }
        stab_ev_put(STAB_EV_INJECT, (uint32_t)p, in, stopped, vpage);
    }
    return stab_visit_orig(visitor, member, a2, a3, a4, a5);
}
extern "C" __attribute__((used)) uint64_t stab_collect_c(uint64_t menu, uint64_t page, uint64_t a2, uint64_t a3,
                                                       uint64_t a4, uint64_t a5)
{
    const uint32_t mode = stab_mode();
    if (mode == STAB_MODE_OFF)
        return stab_collect_orig(menu, page, a2, a3, a4, a5);
    const uint32_t pg = (uint32_t)page, p = pg - STAB_PAGE;
    const bool ours = p < STAB_NTABS && (mode == STAB_MODE_ON || mode == STAB_MODE_DUMP) && stab_ready() &&
                      g_stab_pages.tab_rows[p] > 0; /* all39d: p is a tab */
    /* #37 L3: any page (re)built - as the PC's collect, the card over the tab waits for the game's next about ask */
    __atomic_store_n(&g_stab_last_lab, 0xFFFFFFFFu, __ATOMIC_RELEASE);
    __atomic_store_n(&g_stab_page_taken, 0u, __ATOMIC_RELEASE);
    uint32_t cap = 0, t0 = 0, t1 = 0, flag = 0;
    uint64_t pool = 0;
    const bool sane = stab_pool(&cap, &t0, &pool);
    if (ours)
    {
        stab_relock();   /* VPVT 2: the locks as the state is now */
        stab_sync_now(); /* the page opens on the picks of this instant */
        /* collect frees the rows of the page it replaces before it fills the new one (console 12-17: Graphics' 77 rows
         * -> 0 on our page), so the room for ours is the whole capacity; the visit checks each row against the pool as
         * it is then */
        if (sane && stab_page_fits(cap, 0, g_stab_pages.tab_rows[p], g_stab_pages.tab_sec[p], g_stab_per_row))
            __atomic_store_n(&g_stab_wanted, p + 1u, __ATOMIC_RELEASE), flag = 1;
        else
        {
            __atomic_store_n(&g_stab_wanted, 0u, __ATOMIC_RELEASE), flag = 2;
            __atomic_add_fetch(&g_stab_guard_refused, 1u, __ATOMIC_RELAXED);
            if (!sane)
                stab_ev_put(STAB_EV_POOLBAD, cap, t0, 0, pool);
        }
        __atomic_store_n(&g_stab_collect_tsc, tsc(), __ATOMIC_RELEASE);
    }
    else
        __atomic_store_n(&g_stab_wanted, 0u, __ATOMIC_RELEASE);
    const uint64_t r = stab_collect_orig(menu, page, a2, a3, a4, a5);
    uint32_t cap1 = 0;
    (void)stab_pool(&cap1, &t1);
    __atomic_store_n(&g_stab_page_taken, t1, __ATOMIC_RELEASE); /* #37 L3: the PC's PAGE_TAKES (0: the pool did not read) */
    __atomic_add_fetch(&g_stab_collects, 1u, __ATOMIC_RELAXED);
    if (ours && __atomic_exchange_n(&g_stab_wanted, 0u, __ATOMIC_ACQ_REL) != 0) /* no visit took it */
    {
        stab_ev_put(STAB_EV_NOTPL, p, g_stab_tpl_ok[0], g_stab_tpl_ok[1]);
        /* dump mode: a template the walk never met becomes the first member of its type (THIET-KE 4.2, fallback) */
        for (int k = 0; k < 2 && mode == STAB_MODE_DUMP; k++)
            if (!g_stab_tpl_ok[k] && g_stab_tpl_ok[2 + k])
            {
                memcpy(g_stab_tpl[k], g_stab_tpl[2 + k], sizeof(g_stab_tpl[k]));
                memcpy(g_stab_tpl_at[k], g_stab_tpl_at[2 + k], sizeof(g_stab_tpl_at[k]));
                __atomic_store_n(&g_stab_tpl_ok[k], 1u, __ATOMIC_RELEASE);
                stab_ev_put(STAB_EV_TPL, 4u + (uint32_t)k, 0, 0, g_stab_tpl_at[k][0], g_stab_tpl_at[k][1], g_stab_tpl_at[k][2]);
            }
    }
    else if (ours && flag == 1 && t1 > 0)
        g_stab_per_row = stab_per_row(0, t1, g_stab_pages.tab_rows[p], g_stab_pages.tab_sec[p], g_stab_per_row);
    stab_ev_put(STAB_EV_COLLECT, pg, t0, t1, cap, flag);
    return r;
}

#if WF_HAVE_LENSPIC
/* #37 L3 (THIET-KE-PCTAB-1217 4.6): the menu thread's look at the game's Settings tab (menu.inc card_step, while the
 * ViceFX menu is closed) - the card the row under the game's cursor has (wlp.h WLP_K_*; -1: none). The two words the
 * game's threads store and the pool as it is now (stab_card.h stab_card_step); no lock, no call into the game */
static int stab_card_kind_now(void)
{
    static stab_card_view v = {-1};
    const uint32_t mode = stab_mode();
    if ((mode != STAB_MODE_ON && mode != STAB_MODE_DUMP) || !stab_ready())
    {
        v.row = -1;
        return -1;
    }
    const uint32_t page_taken = __atomic_load_n(&g_stab_page_taken, __ATOMIC_ACQUIRE);
    uint32_t lab = __atomic_load_n(&g_stab_last_lab, __ATOMIC_ACQUIRE), cap = 0, taken = 0;
    /* the pool from this thread (as the PC's watcher) only once a collect read it sanely and a label of ours was asked
     * since; else stab_card_step answers none without it */
    const bool sane = page_taken != 0u && lab != STAB_CARD_NONE && stab_pool(&cap, &taken);
    const stab_card_look k = stab_card_step(v, g_stab_pages, lab, page_taken, sane, taken);
    if (k.forget) /* unless a new ask came in meanwhile */
        (void)__atomic_compare_exchange_n(&g_stab_last_lab, &lab, (uint32_t)STAB_CARD_NONE, false, __ATOMIC_ACQ_REL,
                                          __ATOMIC_ACQUIRE);
    return k.kind;
}
#endif

/* ---- the worker (poll_live_switches, twice a second, right after menu_poll) ---- */
static uint32_t g_stab_file_mode = 0; /* the switch as the module read it at its first poll */
static uint32_t stab_read_switch(void)
{
    char t[16];
    const int fd = open(STAB_SWITCH_FILE, O_RDONLY);
    if (fd < 0)
        return STAB_MODE_OFF;
    const ssize_t n = read(fd, t, sizeof(t));
    close(fd);
    return stab_mode_parse(t, n > 0 ? (size_t)n : 0u);
}
static void stab_start(void)
{
    g_stab_vt[0] = (const void *)&stab_nothing_0;
    g_stab_vt[1] = (const void *)&stab_attr_get_c;
    const void *const rest[14] = {(const void *)&stab_attr_count_c, (const void *)&stab_nothing_3,
                                  (const void *)&stab_nothing_4,  (const void *)&stab_nothing_5,
                                  (const void *)&stab_nothing_6,  (const void *)&stab_nothing_7,
                                  (const void *)&stab_nothing_8,  (const void *)&stab_nothing_9,
                                  (const void *)&stab_nothing_10, (const void *)&stab_nothing_11,
                                  (const void *)&stab_nothing_12, (const void *)&stab_nothing_13,
                                  (const void *)&stab_nothing_14, (const void *)&stab_nothing_15};
    for (int i = 0; i < 14; i++)
        g_stab_vt[2 + i] = rest[i];
    g_stab_file_mode = stab_read_switch();
    if (g_stab_file_mode == STAB_MODE_OFF)
    {
        (void)unlink(STAB_THUNK_FILE);
        flog(STAB_LOG, "settings tab: off (no %s)\n", STAB_SWITCH_FILE);
        return;
    }
    stab_addrs ad;
    ad.entry[STAB_H_TEXT] = (uint64_t)(uintptr_t)&stab_text_entry;
    ad.entry[STAB_H_VISIT] = (uint64_t)(uintptr_t)&stab_visit_entry;
    ad.entry[STAB_H_COLLECT] = (uint64_t)(uintptr_t)&stab_collect_entry;
    ad.entry[STAB_H_TAB] = (uint64_t)(uintptr_t)&stab_tab_entry;
    ad.shared = (uint64_t)(uintptr_t)&g_stab_shared;
    char s[256];
    const int n = stab_thunk_format(s, sizeof(s), &ad);
    const int fd = n > 0 ? open(STAB_THUNK_FILE, O_WRONLY | O_CREAT | O_TRUNC, 0777) : -1;
    const bool ok = fd >= 0 && write(fd, s, (size_t)n) == (ssize_t)n;
    if (fd >= 0)
        close(fd);
    flog(STAB_LOG, "settings tab: mode %u, the entries for the payload %s: %s", g_stab_file_mode,
         ok ? "written" : "NOT written", n > 0 ? s : "\n");
}
static const char *stab_row_name(int i)
{
    return i >= 0 && i < STAB_NDEFS ? STAB_DEFS[i].name : "?";
}
static void stab_drain(void)
{
    for (uint32_t k = 0; k < STAB_EV_N; k++)
    {
        stab_ev &v = g_stab_ev[g_stab_ev_r & (STAB_EV_N - 1u)];
        if (__atomic_load_n(&v.seq, __ATOMIC_ACQUIRE) != g_stab_ev_r + 1u)
        {
            if (__atomic_load_n(&g_stab_ev_w, __ATOMIC_ACQUIRE) - g_stab_ev_r > STAB_EV_N) /* overrun: skip ahead */
            {
                g_stab_ev_r = __atomic_load_n(&g_stab_ev_w, __ATOMIC_ACQUIRE) - STAB_EV_N / 2u;
                flog(STAB_LOG, "settings tab: events lost (the ring overran)\n");
            }
            return;
        }
        g_stab_ev_r++;
        switch (v.kind)
        {
        case STAB_EV_TPL:
            flog(STAB_LOG, "settings tab: template %s: a %#llx [a] %#llx (eboot+%#llx) data %#llx (eboot+%#llx) hash %#x type %u\n",
                 v.a == 0   ? "choice"
                 : v.a == 1 ? "switch"
                 : v.a == 2 ? "candidate type 6"
                 : v.a == 3 ? "candidate type 0"
                 : v.a == 4 ? "choice (no member with its hash: the first type 6 member)"
                            : "switch (no member with its hash: the first type 0 member)",
                 (unsigned long long)v.d, (unsigned long long)v.e, (unsigned long long)(v.e - GAME_BASE),
                 (unsigned long long)v.f, (unsigned long long)(v.f - GAME_BASE), v.b, v.c);
            break;
        case STAB_EV_COLLECT:
        {
            /* collect may run every frame while a page is shown: a line when the page or its cost changes, 300 at most */
            static uint32_t peak = 0, logged = 0, last_pg = 0, last_cost = 0;
            const uint32_t cost = v.c >= v.b ? v.c - v.b : 0u;
            if (logged < 300 && (v.a != last_pg || cost != last_cost || v.c > peak))
            {
                last_pg = v.a, last_cost = cost;
                logged++;
                flog(STAB_LOG, "settings tab: page %#x collected: pool taken %u -> %u of %u%s\n", v.a, v.b, v.c,
                     (unsigned)v.d, v.e == 1 ? " (ours)" : v.e == 2 ? " (ours, NOT filled: no room or the pool reads wrong)" : "");
            }
            if (v.c > peak)
                peak = v.c;
            break;
        }
        case STAB_EV_INJECT:
            flog(STAB_LOG, "settings tab: page %u: %u rows in%s (the visitor's page %#x), %u places a row\n", v.a, v.b,
                 v.c ? ", the pool stopped the rest" : "", (unsigned)v.d, g_stab_per_row);
            break;
        case STAB_EV_NOTPL:
            flog(STAB_LOG, "settings tab: page %u left empty: no visit took it (template choice %u, switch %u)\n", v.a,
                 v.b, v.c);
            break;
        case STAB_EV_TABS:
            flog(STAB_LOG, "settings tab: %u tabs added (the list had %u, selected %d)\n", v.a, v.b, (int)v.c);
            break;
        case STAB_EV_DUMP:
            flog(STAB_LOG, "settings tab: member type %u hash %#x page %#x title %#x section %#x control %#x\n", v.a, v.b,
                 v.c, (unsigned)v.d, (unsigned)v.e, (unsigned)v.f);
            break;
        case STAB_EV_POOLBAD:
            flog(STAB_LOG, "settings tab: the menu's pool reads %#llx cap %u taken %u: page left empty\n",
                 (unsigned long long)v.d, v.a, v.b);
            break;
        case STAB_EV_ALLOC0:
            flog(STAB_LOG, "settings tab: the game's allocator gave nothing for tab %u: no more tabs\n", v.a);
            break;
        }
    }
}
static void stab_poll(void)
{
    static bool started = false, ready_logged = false, fail_logged = false;
    static uint32_t seq_seen = 0, taken_seen = 0, refused_seen = 0, refreshed_seen = 0, hits_seen = 0;
    static uint32_t vt_seen[16] = {};
    if (!started)
    {
        started = true;
        stab_start();
    }
    if (g_stab_file_mode == STAB_MODE_OFF)
        return;
    if (!ready_logged && stab_ready())
    {
        ready_logged = true;
        flog(STAB_LOG, "settings tab: the payload put it in (mode %u, tab site %u)\n", stab_mode(), g_stab_shared.tab_site);
    }
    if (!fail_logged && g_stab_shared.fail != STAB_FAIL_NONE)
    {
        fail_logged = true;
        const uint32_t f = g_stab_shared.fail;
        flog(STAB_LOG, "settings tab: the payload did not put it in: %s at %s\n",
             f < sizeof(STAB_FAIL_NAMES) / sizeof(STAB_FAIL_NAMES[0]) ? STAB_FAIL_NAMES[f] : "?",
             g_stab_shared.fail_site < STAB_NH ? STAB_H_NAMES[g_stab_shared.fail_site] : "?");
    }
    const uint32_t mode = stab_mode();
    if (stab_ready() && (mode == STAB_MODE_ON || mode == STAB_MODE_DUMP))
    {
        const uint32_t seq = (uint32_t)__atomic_load_n(&g_wf_live_seq, __ATOMIC_ACQUIRE);
        const uint32_t r0 = g_stab_sync_refreshed;
        stab_sync_now();
        const uint32_t t = g_stab_sync_taken, rf = g_stab_sync_refused, rr = g_stab_sync_refreshed;
        if (t != taken_seen)
            flog(STAB_LOG, "settings tab: %s: the game's pick %d (was %d), applied\n", stab_row_name(g_stab_last_row),
                 g_stab_last_to, g_stab_last_from);
        if (rf != refused_seen)
            flog(STAB_LOG, "settings tab: %u game picks refused (put back)\n", rf - refused_seen);
        if (rr != r0 && seq != seq_seen)
        {
            const uint64_t c = __atomic_load_n(&g_stab_collect_tsc, __ATOMIC_ACQUIRE);
            flog(STAB_LOG, "settings tab: menu seq %u -> %u, %u words refreshed (%llu ms after a page of ours was last collected)\n",
                 seq_seen, seq, rr - r0, c ? (unsigned long long)(TSC_NS(c, tsc()) / 1000000ull) : 0ull);
        }
        seq_seen = seq, taken_seen = t, refused_seen = rf, refreshed_seen = rr;
    }
    stab_drain();
    {
        static uint32_t tpl_logged = 0;
        for (uint32_t k = 0; k < 2; k++)
            if (!(tpl_logged & (1u << k)) && __atomic_load_n(&g_stab_tpl_ok[k], __ATOMIC_ACQUIRE))
            {
                tpl_logged |= 1u << k;
                uint32_t h;
                memcpy(&h, (const uint8_t *)&g_stab_tpl[k][16] + 0x18, 4);
                flog(STAB_LOG, "settings tab: the %s template is kept: a %#llx [a] eboot+%#llx data %#llx hash %#x\n",
                     k ? "switch" : "choice", (unsigned long long)g_stab_tpl_at[k][0],
                     (unsigned long long)(g_stab_tpl_at[k][1] - GAME_BASE), (unsigned long long)g_stab_tpl_at[k][2], h);
            }
    }
    const uint32_t hits = g_stab_text_hits;
    if (hits != hits_seen && (hits_seen == 0 || hits - hits_seen >= 500))
    {
        flog(STAB_LOG, "settings tab: our labels asked %u times\n", hits);
        hits_seen = hits;
    }
    for (int i = 0; i < 16; i++)
        if (g_stab_vt_hits[i] != vt_seen[i])
        {
            flog(STAB_LOG, "settings tab: the attribute table's slot %d called %u times (%s)\n", i, g_stab_vt_hits[i],
                 i == 2 ? "answered 0xb / 9 as the templates" : "answered 0");
            vt_seen[i] = g_stab_vt_hits[i];
        }
    (void)refreshed_seen;
}
