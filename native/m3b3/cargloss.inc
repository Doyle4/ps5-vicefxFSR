/* cargloss.inc - glossy cars on the PS5 by program swap (route C; design notes-2/cargloss/FABLE-ROUTEC-DESIGN.md,
 * PRIVATE branch): the console side of cargloss.h.
 *
 * Off by default, and while no mode was ever asked for it allocates nothing and writes nothing. Modes Off / Gloss /
 * Very glossy / Mirror: R3 + D-pad Up steps them (not while the menu is open), or /data/viceFx/ps5-fg-cargloss-mode (a digit
 * 0..3, read and applied when the file appears: remove it and make it again to change it). /data/viceFx/ps5-fg-cargloss-off forces Off (every table back) and
 * holds it while there. /data/viceFx/ps5-fg-cargloss-stage (1 / 2 / 3, read while Off; a test aid): 1 = the copies carry no
 * gloss block, 2 = only the constants' load, 3 = the whole block. /data/viceFx/ps5-fg-cargloss-params: six integers in
 * thousandths in place of the mode's preset (amount, to, floor, metal, low, high), and an optional seventh, MatteLift
 * (cg_constants: 0 = the PC's math, 1000 = matte paint lifted too), read when it appears - kept for one version, the
 * ini below replaces it (while there it wins over the ini). Every switch file is read once when it appears: a read on
 * /data can stall and the worker is on the frame path.
 *
 * The ENB-style config /data/viceFx/ps5-cargloss.ini (cargloss.h cg_parse_ini; a commented default beside this file,
 * ps5-cargloss.ini): [GENERAL] Mode, and per mode the seven numbers (Amount ... MatteLift). Read when it appears and
 * each time it is saved: the housekeeping thread's stat sees the edit (sw_ver), the worker then reads it once. Its
 * Mode applies when the file appears or its Mode changes (saving other numbers does not move the mode); its numbers
 * apply at once to the mode that is on. Removed: the presets again.
 *
 * Threads: rstat's walk (status thread, once a second) hands in each pixel program's SH table it meets while a mode is on
 * (cg_rstat_hook); the worker (poll_live_switches, every 0.5 s) classifies them by hash, builds the copies and switches
 * the tables; the pad thread counts the chord. Log /data/viceFx/ps5-framegen-logs/ps5-cargloss.txt, lines start "cargloss:". */
#ifndef G6_CARGLOSS
#define G6_CARGLOSS 1 /* this branch only */
#endif
typedef void (*cg_hook_fn)(void *ctx, uint64_t table, uint32_t nrec);
/* the worker's mode for the menu's Glossy cars row (cg_view): the mode 0..3 and these flags */
#define CG_VF_KILL 0x10u    /* /data/viceFx/ps5-fg-cargloss-off is there: the mode row is greyed */
#define CG_VF_PARAMS 0x20u  /* the params file's numbers win: the five rows are greyed */
#define CG_VF_NOSTATE 0x40u /* the state could not be made this session: the mode row is greyed */
#define CG_VF_INI1 0x100u   /* ps5-cargloss.ini gives keys for mode 1 (0x200: mode 2, 0x400: mode 3): Car preset's INI */
#if G6_CARGLOSS && G6_FSR4_F4 && G6_MVVIEW
#define CG_HAVE 1 /* wf_menu.h: the ADVANCED · CARS page's cap (WF_CAP_CARS) */
#include "cargloss.h"
#include "cargloss_tab.h"

#define CG_LOG "/data/viceFx/ps5-framegen-logs/ps5-cargloss.txt"
#define CG_SW_OFF "/data/viceFx/ps5-fg-cargloss-off"
#define CG_SW_MODE "/data/viceFx/ps5-fg-cargloss-mode"
#define CG_SW_STAGE "/data/viceFx/ps5-fg-cargloss-stage"
#define CG_SW_PARAMS "/data/viceFx/ps5-fg-cargloss-params"
#define CG_SW_NORSTAT "/data/viceFx/ps5-fg-norstat" /* fsr4_rstat.inc's RS_FLAG_OFF: no walk, no tables found */
#ifndef VFX_ROOT
#define VFX_ROOT "/data/viceFx" /* the owner's ViceFX folder (notes-2 DATADIR-DESIGN-1218: vfx_paths.h, same value) */
#endif
#define CG_INI VFX_ROOT "/ps5-cargloss.ini"

extern "C" int64_t sceKernelGetDirectMemorySize(void);
extern "C" int32_t sceKernelAllocateDirectMemory(int64_t, int64_t, size_t, size_t, int, int64_t *);
extern "C" int32_t sceKernelMapDirectMemory(void **, size_t, int, int, int64_t, size_t);

/* the worker's state and the status thread's set + the queue between them: one block of our own memory made at the
 * first arm (cg_poll_once: cg_os_state_mem, cg_state_init), never freed; nullptr until then - none of it in the
 * module's loaded size */
static cg_core *g_cgc = nullptr;           /* the worker's only */
static cg_feed *g_cgf = nullptr;           /* stored (release) before g_cg_feed_on first goes on */
static volatile int g_cg_feed_on = 0;      /* a mode is on: the walk hands tables in */
static volatile uint32_t g_cg_forget = 0;  /* the worker's forget count (the status thread clears its set on a change) */
static volatile uint32_t g_cg_chord = 0;   /* R3 + Up presses */
static bool g_cg_held = false;             /* the chord held at the last pad read (under the pad lock) */
/* the menu (FABLE-CGROWS-DESIGN.md 3, 4): its five rows (thousandths, -1 = as the mode) and its ask word ((count << 2) |
 * mode, an edge like the chord), six atomic loads in menu.inc - nothing read from a file here */
static void wf_cg_take(int rows[5], uint32_t *ask, int *base, uint32_t *boot);
/* ... and back: the mode with its CG_VF_* flags, then the ask word last taken (stored in that order, read in the
 * other: a reader that sees an ack sees the mode that followed it) */
static volatile uint32_t g_cg_view_mode = 0, g_cg_view_ack = 0;
static uint32_t cg_view(uint32_t *ack)
{
    *ack = __atomic_load_n(&g_cg_view_ack, __ATOMIC_ACQUIRE);
    return __atomic_load_n(&g_cg_view_mode, __ATOMIC_ACQUIRE);
}

/* ---- memory, through our own small mapping cache (cleared each poll) ---- */
static dcbp_map g_cg_maps[16];
static uint32_t g_cg_nmaps = 0, g_cg_queries = 0;
static uint32_t cg_os_prot(void *, uint64_t p, uint64_t n)
{
    if (!sceKernelQueryMemoryProtection || p < 0x10000ull || p >= 0x0000800000000000ull || n == 0 || n > (1u << 20))
        return 0;
    for (uint32_t i = 0; i < g_cg_nmaps; i++)
        if (g_cg_maps[i].start <= p && p < g_cg_maps[i].end)
            return p + n <= g_cg_maps[i].end ? g_cg_maps[i].prot : 0u;
    void *start = nullptr, *end = nullptr;
    uint32_t prot = 0;
    g_cg_queries++;
    if (sceKernelQueryMemoryProtection((void *)(uintptr_t)p, &start, &end, &prot) != 0)
        return 0;
    const dcbp_map m = {(uint64_t)(uintptr_t)start, (uint64_t)(uintptr_t)end, prot};
    if (!(m.start <= p && p < m.end))
        return 0;
    g_cg_maps[g_cg_nmaps < 16 ? g_cg_nmaps++ : (g_cg_queries & 15u)] = m;
    return p + n <= m.end ? prot : 0u;
}
static const uint8_t *cg_os_read(void *ctx, uint64_t p, uint64_t n)
{
    return (cg_os_prot(ctx, p, n) & 1u) ? (const uint8_t *)(uintptr_t)p : nullptr;
}
static bool cg_os_cas(void *, uint64_t a, uint32_t expect, uint32_t val)
{
    return __atomic_compare_exchange_n((uint32_t *)(uintptr_t)a, &expect, val, false, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST);
}
static void cg_os_flush(void *, uint64_t a, uint64_t n) { ps5vk_flush_cpu_cache((const void *)(uintptr_t)a, (size_t)n); }
/* GPU-visible direct memory as the driver's own (type 12, CPU + GPU read / write), one address for both */
static uint8_t *cg_os_chunk(void *, uint32_t bytes, uint64_t *gpu, int32_t *arc, int32_t *mrc)
{
    int64_t phys = -1;
    void *addr = nullptr;
    *arc = sceKernelAllocateDirectMemory(0, sceKernelGetDirectMemorySize(), bytes, bytes, 12, &phys);
    *mrc = *arc == 0 ? sceKernelMapDirectMemory(&addr, bytes, 0x33, 0, phys, bytes) : -1;
    if (*arc != 0 || *mrc != 0 || !addr)
        return nullptr;
    *gpu = (uint64_t)(uintptr_t)addr;
    return (uint8_t *)addr;
}
/* CPU memory of our own for the state (never the game's heap): direct memory type 0 (WB_ONION, the Vulkan driver's
 * general kind: driver/ps5vk_private.h), CPU read / write */
static void *cg_os_state_mem(uint32_t bytes, uint64_t *at, int32_t *arc, int32_t *mrc)
{
    int64_t phys = -1;
    void *addr = nullptr;
    *arc = sceKernelAllocateDirectMemory(0, sceKernelGetDirectMemorySize(), bytes, CG_STATE_PAGE, 0, &phys);
    *mrc = *arc == 0 ? sceKernelMapDirectMemory(&addr, bytes, 0x3, 0, phys, CG_STATE_PAGE) : -1;
    *at = (uint64_t)(uintptr_t)addr;
    return (*arc == 0 && *mrc == 0) ? addr : nullptr;
}
/* the poll's lines, written to the log in one go at its end (each open / write on /data may stall: frame path) */
static char g_cg_logbuf[8192];
static uint32_t g_cg_loglen = 0, g_cg_logdrop = 0;
static void cg_os_log(void *, const char *line)
{
    const size_t n = strlen(line);
    if (g_cg_loglen + n + 11u > sizeof(g_cg_logbuf))
    {
        g_cg_logdrop++;
        return;
    }
    memcpy(g_cg_logbuf + g_cg_loglen, "cargloss: ", 10);
    memcpy(g_cg_logbuf + g_cg_loglen + 10u, line, n);
    g_cg_loglen += (uint32_t)n + 11u;
    g_cg_logbuf[g_cg_loglen - 1u] = '\n';
}
static void cg_log_flush(void)
{
    if (!g_cg_loglen && !g_cg_logdrop)
        return;
    const int fd = open(CG_LOG, O_WRONLY | O_CREAT | O_APPEND, 0777);
    if (fd >= 0)
    {
        (void)!write(fd, g_cg_logbuf, g_cg_loglen);
        if (g_cg_logdrop)
        {
            char t[96];
            const int k = snprintf(t, sizeof(t), "cargloss: (%u lines of this poll not logged: its buffer was full)\n",
                                   g_cg_logdrop);
            if (k > 0)
                (void)!write(fd, t, (size_t)k < sizeof(t) ? (size_t)k : sizeof(t) - 1u);
        }
        close(fd);
    }
    g_cg_loglen = 0;
    g_cg_logdrop = 0;
}
/* a line while there is no state (cg_log needs one) */
static void cg_logf(const char *fmt, ...)
{
    char b[320];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(b, sizeof(b), fmt, ap);
    va_end(ap);
    cg_os_log(nullptr, b);
}

/* ---- the status thread: rstat's walk ---- */
static void cg_sh_table_cb(void *, uint64_t table, uint32_t nrec)
{
    cg_feed *const f = __atomic_load_n(&g_cgf, __ATOMIC_ACQUIRE); /* set: the hook is only handed out after it */
    if (f)
        cg_feed_table(f, table, nrec, __atomic_load_n(&g_cg_forget, __ATOMIC_ACQUIRE));
}
/* fsr4_rstat.inc, before each walk: the hook while a mode is on, else nullptr (the walk as before) */
static cg_hook_fn cg_rstat_hook(void)
{
    return __atomic_load_n(&g_cg_feed_on, __ATOMIC_ACQUIRE) ? cg_sh_table_cb : nullptr;
}

/* ---- the pad thread (menu_pad_hook, under its lock): b = the buttons, menu = our menu open or its shortcut held ---- */
static uint32_t cg_pad(uint32_t b, bool menu) /* returns the buttons to hide from the game (cg_pad_hide) */
{
    if (cg_chord_step(b, menu, &g_cg_held))
        __atomic_add_fetch(&g_cg_chord, 1u, __ATOMIC_RELEASE);
    return cg_pad_hide(b, menu);
}

/* ---- the worker ---- */
static int cg_read_small(const char *path, char *buf, size_t cap)
{
    const int fd = open(path, O_RDONLY);
    if (fd < 0)
        return -1;
    const ssize_t n = read(fd, buf, cap - 1u);
    close(fd);
    buf[n > 0 ? n : 0] = 0;
    return (int)n;
}
/* a small file's text, read once when it appears (a read on /data can stall 100-200 ms and the worker is on the frame
 * path: loop_label_inline.inc's switch cache) - to change it, remove the file and make it again; false while not there */
struct cg_file
{
    const char *path;
    bool there;
    uint32_t age;
    char text[96];
};
static bool cg_file_text(cg_file *f)
{
    if (!sw_on(f->path))
        return f->there = false;
    if (!f->there)
    {
        f->age = 0;
        if (cg_read_small(f->path, f->text, sizeof(f->text)) < 0)
            f->text[0] = 0;
        for (char *q = f->text; *q; q++)
            if (*q == '\n' || *q == '\r')
                *q = ' ';
    }
    f->there = true;
    return true;
}
/* the ini: read when it appears and when the housekeeping thread sees it saved (sw_ver); true when it changed */
static char g_cg_inibuf[4096];
struct cg_ini_file
{
    bool there;
    uint64_t ver;
    cg_ini ini;
};
static cg_ini_file g_cg_inif;
static bool cg_ini_poll(void)
{
    cg_ini_file *const f = &g_cg_inif;
    if (!sw_on(CG_INI))
    {
        if (!f->there)
            return false;
        f->there = false;
        cg_logf("ini: %s removed - the presets", CG_INI);
        return true;
    }
    const uint64_t ver = sw_ver(CG_INI);
    if (f->there && ver == f->ver)
        return false;
    f->there = true, f->ver = ver;
    const int n = cg_read_small(CG_INI, g_cg_inibuf, sizeof(g_cg_inibuf));
    cg_parse_ini(g_cg_inibuf, n > 0 ? (size_t)n : 0u, &f->ini);
    const cg_ini &i = f->ini;
    char m[8], t[32] = "";
    snprintf(m, sizeof(m), "%d", i.mode);
    if (i.bad)
        snprintf(t, sizeof(t), " (the first: line %u)", i.first_bad);
    cg_logf("ini: read %s (%d bytes%s): Mode %s; keys GLOSS %d, VERYGLOSSY %d, MIRROR %d; %u unknown, %u not read%s",
            CG_INI, n, n >= (int)sizeof(g_cg_inibuf) - 1 ? ", only the first 4095" : "", i.mode < 0 ? "not given" : m,
            __builtin_popcount(i.has[1]), __builtin_popcount(i.has[2]), __builtin_popcount(i.has[3]), i.unknown, i.bad, t);
    return true;
}
static int cg_file_digit(cg_file *f)
{
    if (!cg_file_text(f))
        return -1;
    const char *s = f->text;
    while (*s == ' ')
        s++;
    return (*s >= '0' && *s <= '9') ? *s - '0' : -1;
}
static void cg_poll_once(void)
{
    static bool started = false, armed = false, off_pending = false, params_on = false, said_norstat = false;
    static int mode = 0, file_last = -1;
    static uint32_t chord_seen = 0, lost_at_line = 0, off_polls = 0, ask_seen = 0;
    static uint64_t next_line_t = 0;
    static float params[6], params_lift = 0.0f;
    static int ini_mode_last = -1, k_mode = 0;
    static float k_p[6], k_lift = 0.0f;
    static cg_file f_mode = {CG_SW_MODE, false, 0, {}}, f_stage = {CG_SW_STAGE, false, 0, {}},
                   f_params = {CG_SW_PARAMS, false, 0, {}};
    static cg_pre pre = {3, 0};     /* until the state is made */
    static bool state_failed = false;
    cg_core *c = g_cgc;             /* nullptr until the first arm */
    int rows[5], base = 1;
    uint32_t ask = 0, boot = 0;
    static bool edge_taken = false; /* an edge (pad, file, ini, menu) taken this session: a late saved-mode ask loses */
    wf_cg_take(rows, &ask, &base, &boot);
    if (!started)
    {
        started = true;
        chord_seen = __atomic_load_n(&g_cg_chord, __ATOMIC_ACQUIRE);
        /* ask_seen stays 0: the menu's saved-mode ask (FABLE-CARPRESET-DESIGN.md 4), published before this poll, counts */
        cg_logf("ready: mode Off, not armed (table %u programs, block %u B; R3 + Up steps the mode; %s forces Off)",
                CG_NTAB, cg_block_bytes(3), CG_SW_OFF);
    }
    g_cg_nmaps = 0;
    const bool kill = sw_on(CG_SW_OFF);
    const uint32_t ch = __atomic_load_n(&g_cg_chord, __ATOMIC_ACQUIRE);
    const int file = cg_file_digit(&f_mode);
    const bool ini_new = cg_ini_poll();
    const int ini_mode = g_cg_inif.there ? g_cg_inif.ini.mode : -1;
    int want = mode;
    const char *why = "";
    if (kill)
    {
        want = 0, why = "kill switch";
        chord_seen = ch;   /* presses while it is there do nothing later */
        file_last = file;  /* nor does the file */
        if (ini_new)
            ini_mode_last = ini_mode; /* nor the ini's Mode */
        ask_seen = ask;               /* nor the menu */
    }
    else
    {
        if (ch != chord_seen)
        {
            want = (int)(((uint32_t)mode + (ch - chord_seen)) & 3u), why = "pad";
            chord_seen = ch;
        }
        const int f = cg_mode_file_edge(file, &file_last);
        if (f >= 0)
            want = f, why = "file";
        if (ini_new)
        {
            if (ini_mode >= 0 && ini_mode != ini_mode_last)
                want = ini_mode, why = "ini";
            ini_mode_last = ini_mode;
        }
        if (ask != ask_seen) /* the menu's Glossy cars row (or the tab's): the last edge in time wins */
        {
            if (ask == boot && (ini_mode >= 0 || edge_taken)) /* the saved mode: the ini's Mode= (or an earlier edge) wins */
                cg_logf("saved mode %s not taken (%s)", CG_MODE_NAME[ask & 3u], ini_mode >= 0 ? "ini Mode=" : "an earlier ask");
            else
                want = (int)(ask & 3u), why = ask == boot ? "saved" : "menu";
            ask_seen = ask;
        }
        if (want != mode)
            edge_taken = true;
    }
    if (mode == 0) /* the stage: only while Off (cg_set_stage logs a change) */
    {
        const int st = cg_file_digit(&f_stage), to = st >= 1 && st <= 3 ? st : 3;
        if (c)
            cg_set_stage(c, to);
        else
        {
            const int was = pre.stage;
            if (cg_pre_stage(&pre, to))
                cg_logf("stage %d -> %d (0 tables forgotten)", was, to);
        }
        __atomic_store_n(&g_cg_forget, c ? c->forget : pre.forget, __ATOMIC_RELEASE);
    }
    if (want != 0 && !armed)
    {
        if (!c && !state_failed) /* the state, once: as the static one stood (cg_state_init) */
        {
            int32_t arc = -1, mrc = -1;
            uint64_t at = 0;
            void *const m = cg_os_state_mem(CG_STATE_BYTES, &at, &arc, &mrc);
            if (m)
            {
                cg_state *const s =
                    cg_state_init(m, {nullptr, cg_os_read, cg_os_prot, cg_os_cas, cg_os_flush, cg_os_chunk, cg_os_log},
                                  CG_TAB, CG_NTAB, pre);
                g_cgc = c = &s->core;
                __atomic_store_n(&g_cgf, &s->feed, __ATOMIC_RELEASE);
                cg_logf("state: %u KiB of our own memory at 0x%llx (type 0, alloc rc 0x%08x, map rc 0x%08x)",
                        CG_STATE_BYTES >> 10, (unsigned long long)at, (unsigned)arc, (unsigned)mrc);
            }
            else
            {
                state_failed = true;
                cg_logf("arm FAILED: state (%u KiB) alloc rc 0x%08x map rc 0x%08x at 0x%llx - the mode stays Off",
                        CG_STATE_BYTES >> 10, (unsigned)arc, (unsigned)mrc, (unsigned long long)at);
            }
        }
        armed = c && cg_arm(c);
        if (!armed)
            want = 0;
        else if (!said_norstat && sw_on(CG_SW_NORSTAT))
        {
            said_norstat = true;
            cg_log(c, "the frame walk is off (%s): no programs will be found", CG_SW_NORSTAT);
        }
    }
    bool k_now = false;
    if (want != 0)
    {
        float p[6], lift = 0.0f;
        const bool on = cg_file_text(&f_params) && cg_parse_params(f_params.text, p, &lift);
        if (on != params_on || (on && (memcmp(p, params, sizeof(p)) != 0 || lift != params_lift)))
        {
            params_on = on;
            if (on)
                memcpy(params, p, sizeof(p)), params_lift = lift;
            if (on)
                cg_log(c, "params file %s: %s (the old six numbers; it wins over the ini)", CG_SW_PARAMS, f_params.text);
            else
                cg_log(c, "params file gone: the ini or the presets");
            k_now = true;
        }
    }
    if (want != mode)
    {
        cg_log(c, "mode %s -> %s (%s)", CG_MODE_NAME[mode], CG_MODE_NAME[want], why);
        if (mode == 0)
            off_pending = false;
        if (want == 0)
        {
            off_pending = true, off_polls = 0;
            cg_write_k(c, 0, nullptr); /* amount 0: a table still at a copy (one we lost) gives the game's bits */
            k_mode = 0;
        }
        k_now = want != 0;
        mode = want;
        __atomic_store_n(&g_cg_feed_on, mode != 0, __ATOMIC_RELEASE);
    }
    /* Car preset's INI (FABLE-CARPRESET-DESIGN.md D3): the ini's numbers for a mode only while the menu's base is the ini
     * and the ini has keys for that mode - then the rows are not applied; else the rows over the preset (no ini, no
     * lift). The params file wins over both */
    uint32_t ini_bits = 0;
    for (int m = 1; m <= 3; m++)
        if (g_cg_inif.there && g_cg_inif.ini.has[m])
            ini_bits |= CG_VF_INI1 << (m - 1);
    if (mode != 0) /* the numbers (cg_numbers); K rewritten on a change */
    {
        float p[6], lift = 0.0f;
        const bool use_ini = base != 0 && (ini_bits & (CG_VF_INI1 << (mode - 1))) != 0;
        const char *const src = CG_SRC_NAME[cg_numbers(params_on ? params : nullptr, params_lift,
                                                       use_ini ? &g_cg_inif.ini : nullptr, mode, use_ini ? nullptr : rows,
                                                       p, &lift)];
        if (k_now || k_mode != mode || memcmp(p, k_p, sizeof(p)) != 0 || lift != k_lift)
        {
            cg_write_k(c, mode, p, lift);
            float k[6];
            cg_constants(mode, p, k, lift);
            cg_log(c, "K = amount %.3f to %.3f floor %.3f metal %.3f low %.3f per %.3f (%s, matte lift %.3f)", k[0], k[1],
                   k[2], k[3], k[4], k[5], src, lift);
            k_mode = mode, k_lift = lift;
            memcpy(k_p, p, sizeof(p));
        }
    }
    __atomic_store_n(&g_cg_view_mode,
                     (uint32_t)mode | (kill ? CG_VF_KILL : 0u) | (params_on ? CG_VF_PARAMS : 0u) |
                         (state_failed ? CG_VF_NOSTATE : 0u) | ini_bits,
                     __ATOMIC_RELEASE);
    __atomic_store_n(&g_cg_view_ack, ask_seen, __ATOMIC_RELEASE);
    if (!armed)
        return;
    uint64_t v;
    for (uint32_t i = 0; i < 256u && cg_q_pop(g_cgf, &v); i++)
        cg_take_table(c, v & 0x0000ffffffffffffull, (uint32_t)(v >> 56), mode != 0);
    const cg_apply_out o = cg_apply(c, mode != 0);
    if (off_pending)
        off_polls++;
    if (off_pending && (o.waiting == 0 || off_polls % 20u == 0))
    {
        cg_log(c, "off: %u tables put back, %u verified, %u lost, %u waiting (not readable / writable now)", o.switched,
               o.verified, o.lost, o.waiting);
        off_pending = o.waiting != 0;
    }
    __atomic_store_n(&g_cg_forget, c->forget, __ATOMIC_RELEASE);
    const uint64_t now = tsc();
    if (now >= next_line_t && (mode != 0 || c->n_lost != lost_at_line))
    {
        next_line_t = now + 10ull * g_tsc_hz;
        lost_at_line = c->n_lost;
        uint32_t ours = 0, orig = 0, used = 0;
        for (uint32_t i = 0; i < c->ntables; i++)
            (c->tables[i].state == CG_T_OURS ? ours : orig)++;
        for (uint32_t i = 0; i < c->nchunks; i++)
            used += c->chunk_used[i];
        cg_log(c, "%s: tables seen %u (walk calls %u, queue full %u, set cleared %u); programs vehicle %u other %u refused "
                  "%u; copies %u (%llu KiB); tables ours %u orig %u lost %u waiting %u; arena %u KiB of %u",
               CG_MODE_NAME[mode], g_cgf->nseen, g_cgf->calls, g_cgf->q_full, g_cgf->cleared, c->n_vehicle, c->n_other,
               c->n_refused, c->ncopies, (unsigned long long)(c->copy_bytes >> 10), ours, orig, c->n_lost, o.waiting, used >> 10,
               (c->nchunks * CG_ARENA_CHUNK) >> 10);
    }
}
static void cg_poll(void)
{
    cg_poll_once();
    cg_log_flush();
}
#else
#define CG_HAVE 0
static inline uint32_t cg_view(uint32_t *ack) { return *ack = 0u, 0u; }
static inline uint32_t cg_pad(uint32_t, bool) { return 0u; }
static inline void cg_poll(void) {}
static inline cg_hook_fn cg_rstat_hook(void) { return nullptr; }
#endif
