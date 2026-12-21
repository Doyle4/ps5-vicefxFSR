/* cgprobe.inc - probe cgp1 (2026-12-18, AI-assisted; chưa kiểm trên máy): LOG ONLY, no picture change. PRIVATE: it
 * holds game layout facts (the s[2:3] slot offsets of the vehicle programs) - never into the public fork.
 * Included by dcbprobe.inc after thunt.inc. Design: notes-2\cargloss\FABLE-CGPROBE-DESIGN.md (private).
 *
 * Question (the glossy car mode, notes-2\STATE-cargloss.md): where do the game's pixel programs' PGM_LO/HI live
 * (persistent register tables or words written each frame), can the CPU write there, do the vehicle programs run in the
 * frames dcbprobe captures - and which compute programs run (the game's own DOF: a "cinematic camera" signal)?
 *
 * Use: create /data/viceFx/ps5-fg-cgprobe (removed when frame A is armed: one switch = one run). The probe arms dcbprobe's
 * capture twice (frame A, then frame B about a second later), each owned by this file (g_dcbp_cgp: no ps5-dcb files,
 * no UI-layer result for mvfg). It writes /data/viceFx/ps5-framegen-logs/ps5-cgp.bin (two sections, each a kind 30 record and
 * then dcbprobe's records of that capture) and ps5-cgp.txt (also in ps5-worker.txt, prefix "cgprobe:"). The PC side,
 * notes-2\cargloss\tools\cg_probe_decode.py, matches the programs against the game's shader pack. Two short hitches. */
#include "cgp_scan.h"

#define CGP_FLAG "/data/viceFx/ps5-fg-cgprobe"
#define CGP_LOG "/data/viceFx/ps5-framegen-logs/ps5-worker.txt"
#define CGP_OUT_BIN "/data/viceFx/ps5-framegen-logs/ps5-cgp.bin"
#define CGP_OUT_TXT "/data/viceFx/ps5-framegen-logs/ps5-cgp.txt"
#define CGP_BLOCK (8u << 20)       /* the worker's block (5 MiB if 8 is refused: program caps halved) */
#define CGP_BLOCK_SMALL (5u << 20)
#define CGP_TXT_MAX (32u << 10)    /* ps5-cgp.txt, at the block's start */
#define CGP_GAP_NS 1000000000ull   /* frame A's end -> frame B's arming */
#define CGP_WAIT_LOG_NS 10000000000ull

static int g_cgp_state = 0; /* the worker's: 0 idle, 1 frame A armed, 2 the gap, 3 frame B armed */
static uint8_t *g_cgp_blk = nullptr;
static size_t g_cgp_blk_size = 0;
static char *g_cgp_txt = nullptr;
static size_t g_cgp_txt_len = 0;
static uint64_t g_cgp_t_arm = 0, g_cgp_t_end = 0, g_cgp_t_wait = 0;
static uint32_t g_cgp_refused = 0;

/* one line: ps5-cgp.txt and ps5-worker.txt */
static void cgp_txt(const char *fmt, ...)
{
    char line[512];
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(line, sizeof(line), fmt, ap);
    va_end(ap);
    if (n <= 0)
        return;
    if ((size_t)n >= sizeof(line))
        n = (int)sizeof(line) - 1;
    flog(CGP_LOG, "cgprobe: %s", line);
    if (g_cgp_txt && g_cgp_txt_len + 9u + (size_t)n < CGP_TXT_MAX)
    {
        memcpy(g_cgp_txt + g_cgp_txt_len, "cgprobe: ", 9);
        memcpy(g_cgp_txt + g_cgp_txt_len + 9, line, (size_t)n);
        g_cgp_txt_len += 9u + (size_t)n;
    }
}
/* dcbprobe's own lines of a capture, as they are (ps5-cgp.txt only) */
static void cgp_txt_raw(const char *p, size_t n)
{
    if (!g_cgp_txt)
        return;
    if (n > CGP_TXT_MAX - g_cgp_txt_len)
        n = CGP_TXT_MAX - g_cgp_txt_len;
    memcpy(g_cgp_txt + g_cgp_txt_len, p, n);
    g_cgp_txt_len += n;
}
static bool cgp_write_all(int fd, const void *p, size_t n)
{
    const uint8_t *q = (const uint8_t *)p;
    while (n)
    {
        const ssize_t k = write(fd, q, n > (1u << 20) ? (1u << 20) : n);
        if (k <= 0)
            return false;
        q += k;
        n -= (size_t)k;
    }
    return true;
}

/* ---- the capture's end, on the flip thread (dcbp_at_flip, under g_dcbp_lock, every kick walked) ----
 * The pixel programs' s[2:3] table (PS user data 2/3, SH 0xe / 0xf) is per-frame memory: it is copied now (kind 31),
 * with the buffers its V#s at four slots describe (kind 32), before the ring is reused. The worker (0.5 s later) only
 * compares them with the live memory. Slot offsets: the vehicle G-buffer programs of the PS5 pack 01.002.001
 * (notes-2\STATE-cargloss.md section 2): +0x2a0 the material palette, +0x370 the global constants (k at +0x620),
 * +0x500 the per-vehicle records, +0x590 the per-instance records. */
#define CGP_MAX_UD23 1024u
#define CGP_UD23_BYTES 0x600u
#define CGP_UD23_SHORT 0x100u /* when 0x600 is not mapped */
#define CGP_BADPTR_MAX 64u    /* unreadable pointers before the pass stops asking */
#define CGP_MAX_BUFS 64u
static const uint32_t CGP_SLOT_OFF[4] = {0x2a0u, 0x370u, 0x500u, 0x590u};
static const uint32_t CGP_SLOT_CAP[4] = {256u << 10, 4u << 10, 256u << 10, 64u << 10};
static uint32_t g_cgp_fc[CGPC_N]; /* the flip thread's counts of a capture (reset at arming) */
static uint32_t g_cgp_cur = 0;    /* kind 7 index (kick << 16 | link) of the link being scanned */
static uint64_t g_cgp_buf_bytes = 0, g_cgp_flip_ns = 0;

/* the prot of the mapping dcbp_readable just found for p (its cache) */
static uint32_t cgp_dcbp_prot(uint64_t p)
{
    for (uint32_t i = 0; i < g_dcbp_nmaps; i++)
        if (g_dcbp_maps[i].start <= p && p < g_dcbp_maps[i].end)
            return g_dcbp_maps[i].prot;
    return 0;
}
/* a user data 2/3 pointer (dcbp_ud_regs, cgp mode) */
static void cgp_cap_ud23(uint64_t p)
{
    if ((p & 7u) || p < 0x10000ull || p >= 0x0000800000000000ull)
        return;
    if (g_cgp_fc[CGPC_UD23_BAD] >= CGP_BADPTR_MAX)
        return;
    if (g_cgp_fc[CGPC_UD23] >= CGP_MAX_UD23)
    {
        g_cgp_fc[CGPC_UD23_CAP]++;
        return;
    }
    if (dcbp_seen(p ^ 0x0800000000000000ull))
        return;
    uint32_t n = CGP_UD23_BYTES;
    if (!dcbp_readable(p, n))
    {
        n = CGP_UD23_SHORT;
        if (!dcbp_readable(p, n))
        {
            g_cgp_fc[CGPC_UD23_BAD]++;
            return;
        }
        g_cgp_fc[CGPC_UD23_SHORT]++;
    }
    if (g_dcbp_len + sizeof(dcbp_rec) + n > g_dcbp_cap)
    {
        g_cgp_fc[CGPC_BUF_FULL]++;
        return;
    }
    const size_t at = g_dcbp_len;
    if (!dcbp_append(31, g_cgp_cur & 0x000fffffu, p, (const void *)(uintptr_t)p, n))
        return;
    g_cgp_fc[CGPC_UD23]++;
    cgp_vsharp v[4];
    uint32_t cut = 0;
    if (n != CGP_UD23_BYTES ||
        !cgp_ud23_slots(g_dcbp_buf + at + sizeof(dcbp_rec), n, CGP_SLOT_OFF, CGP_SLOT_CAP, 4, v, &cut))
        return; /* kept (cheap), but no buffers: other passes' tables must not eat the space */
    g_cgp_fc[CGPC_UD23_ALLSLOTS]++;
    for (int k = 0; k < 4; k++)
    {
        if (dcbp_seen(v[k].base ^ ((uint64_t)(1 + k) << 56))) /* once per (base, slot) */
            continue;
        if (g_cgp_fc[CGPC_BUF] >= CGP_MAX_BUFS)
        {
            g_cgp_fc[CGPC_BUF_FULL]++;
            continue;
        }
        const uint64_t nb = (v[k].extent > CGP_SLOT_CAP[k] ? CGP_SLOT_CAP[k] : v[k].extent) & ~15ull; /* whole words */
        if (!nb || !dcbp_readable(v[k].base, nb))
        {
            g_cgp_fc[CGPC_BUF_BAD]++;
            continue;
        }
        if (g_dcbp_len + sizeof(dcbp_rec) + nb > g_dcbp_cap)
        {
            g_cgp_fc[CGPC_BUF_FULL]++;
            continue;
        }
        const uint32_t cutk = (cut >> k) & 1u;
        if (dcbp_append(32, CGP_SLOT_OFF[k] | (cgp_dcbp_prot(v[k].base) & 0xffu) << 16 | cutk << 28, v[k].base,
                        (const void *)(uintptr_t)v[k].base, nb))
        {
            g_cgp_fc[CGPC_BUF]++;
            g_cgp_fc[CGPC_BUF_CUT] += cutk;
            g_cgp_buf_bytes += nb;
        }
    }
}
/* after the last kick's walk: user data 2/3 of every link (dcbp_scan_userdata, cgp mode), the reserve released */
static void cgp_flip_scan(void)
{
    const uint64_t t0 = tsc();
    g_dcbp_reserve = 0;
    /* dcbp_scan_userdata's other passes stay off: an earlier manual dump may have left these set */
    g_dcbp_ud_all = false;
    g_dcbp_pgm_pass = false;
    for (uint32_t l = 0; l < g_dcbp_link_n; l++)
    {
        const dcbp_rec *const r = (const dcbp_rec *)(g_dcbp_buf + g_dcbp_link_off[l]);
        g_cgp_cur = r->index;
        dcbp_scan_userdata((const uint32_t *)(r + 1), r->bytes / 4u);
    }
    g_cgp_fc[CGPC_LINKS_UNSCANNED] = g_dcbp_links > g_dcbp_link_n ? g_dcbp_links - g_dcbp_link_n : 0u;
    g_cgp_flip_ns = TSC_NS(t0, tsc());
    dcbp_txt("cgprobe: %u links scanned for user data 2/3 in %llu us: %u tables, %u with all four slots, %u buffers "
             "(%llu KiB)\n", g_dcbp_link_n, (unsigned long long)(g_cgp_flip_ns / 1000ull), g_cgp_fc[CGPC_UD23],
             g_cgp_fc[CGPC_UD23_ALLSLOTS], g_cgp_fc[CGPC_BUF], (unsigned long long)(g_cgp_buf_bytes >> 10));
}

/* ---- the worker's pass (cgp_take): cgp_scan.h over the dump, the game's memory read through a readable check ----
 * Its own mapping cache (dcbprobe's g_dcbp_maps belongs to the render / flip threads while they capture). */
#define CGP_MAX_PROGS 2048u /* pixel programs (1024 with the 5 MiB block) */
#define CGP_MAX_CS 768u     /* compute programs (384) */
#define CGP_MAX_PGMTABS 4096u
struct cgp_qcache
{
    dcbp_map m[32];
    uint32_t n, q;
};
static cgp_scan *g_cgp_scan = nullptr;
static cgp_qcache *g_cgp_qc = nullptr;
static bool cgp_q(void *ctx, uint64_t a, uint64_t *st, uint64_t *en, uint32_t *prot)
{
    cgp_qcache *const c = (cgp_qcache *)ctx;
    if (!sceKernelQueryMemoryProtection || a < 0x10000ull || a >= 0x0000800000000000ull)
        return false;
    for (uint32_t i = 0; i < c->n; i++)
        if (c->m[i].start <= a && a < c->m[i].end)
        {
            *st = c->m[i].start, *en = c->m[i].end, *prot = c->m[i].prot;
            return true;
        }
    void *s = nullptr, *e = nullptr;
    uint32_t p = 0;
    c->q++;
    if (sceKernelQueryMemoryProtection((void *)(uintptr_t)a, &s, &e, &p) != 0)
        return false;
    const dcbp_map m = {(uint64_t)(uintptr_t)s, (uint64_t)(uintptr_t)e, p};
    if (!(m.start <= a && a < m.end))
        return false;
    c->m[c->n < 32u ? c->n++ : (c->q & 31u)] = m;
    *st = m.start, *en = m.end, *prot = m.prot;
    return true;
}
/* only after cgp_q said the range is CPU-readable inside one mapping (cgp_mem_read) */
static bool cgp_r(void *ctx, uint64_t a, void *d, uint64_t n)
{
    (void)ctx;
    memcpy(d, (const void *)(uintptr_t)a, (size_t)n);
    return true;
}
/* "0x13 x640, 0x10 x3" - the prot values seen (pixel programs or PGM tables), most common first, up to four */
static void cgp_prot_line(bool tables, char *out, size_t cap)
{
    uint32_t val[4] = {}, cnt[4] = {}, other = 0;
    int n = 0;
    const cgp_scan *const s = g_cgp_scan;
    const uint32_t total = tables ? s->ntabs : s->nprogs;
    for (uint32_t i = 0; i < total; i++)
    {
        if (!tables && s->progs[i].stage != 0)
            continue;
        const uint32_t p = tables ? s->tabs[i].t.prot : s->progs[i].p.prot;
        int k = 0;
        while (k < n && val[k] != p)
            k++;
        if (k == n && n < 4)
            val[n++] = p;
        if (k < n)
            cnt[k]++;
        else
            other++;
    }
    for (int i = 1; i < n; i++)
        for (int j = i; j > 0 && cnt[j] > cnt[j - 1]; j--)
        {
            const uint32_t v = val[j], c = cnt[j];
            val[j] = val[j - 1], cnt[j] = cnt[j - 1];
            val[j - 1] = v, cnt[j - 1] = c;
        }
    size_t len = 0;
    out[0] = 0;
    for (int i = 0; i < n && len < cap; i++)
    {
        const int k = snprintf(out + len, cap - len, "%s%#x x%u", i ? ", " : "", val[i], cnt[i]);
        if (k > 0)
            len += (size_t)k;
    }
    if (other && len < cap)
        snprintf(out + len, cap - len, ", other x%u", other);
    if (!n)
        snprintf(out, cap, "none");
}
/* the pass over a finished capture; its records are left in the scan's output */
static void cgp_worker_pass(char fr)
{
    cgp_scan *const s = g_cgp_scan;
    g_cgp_qc->n = g_cgp_qc->q = 0; /* mappings may have changed since the last frame */
    const cgp_mem mem = {g_cgp_qc, cgp_q, cgp_r};
    if (!cgp_scan_begin(s, fr == 'B' ? 1u : 0u))
    {
        cgp_txt("frame %c: the block is too small for the scan's tables - programs not scanned\n", fr);
        return;
    }
    cgp_scan_dump(s, g_dcbp_buf, g_dcbp_len, &mem);
    cgp_scan_code(s, &mem);
    cgp_scan_tables(s, g_dcbp_buf, g_dcbp_len, &mem);
    cgp_recheck(g_dcbp_buf, g_dcbp_len, &mem, s->scratch, CGP_TABLE_MAX, s->cnt);
    for (uint32_t i = CGPC_UD23; i <= CGPC_BUF_BAD; i++)
        s->cnt[i] = g_cgp_fc[i];
    cgp_scan_tail(s);
    const uint32_t *const c = s->cnt;
    char pp[96], tp[96];
    cgp_prot_line(false, pp, sizeof(pp));
    cgp_prot_line(true, tp, sizeof(tp));
    cgp_txt("frame %c: PGM writes inline %u, table %u in %u tables (copies missing %u, read live %u; table records with "
            "reg > 0x3ff: %u)\n", fr, c[CGPC_PS_INLINE], c[CGPC_PS_TABLE], c[CGPC_PGMTABS], c[CGPC_COPIES_MISSING],
            c[CGPC_LIVE_TABLES], c[CGPC_REG_OVER_3FF]);
    cgp_txt("frame %c: PS programs %u (cap %s); code readable %u, unreadable %u; prot %s\n", fr, c[CGPC_PS],
            c[CGPC_PS_CAP] ? "HIT" : "no", c[CGPC_PS_READABLE], c[CGPC_PS_UNREADABLE], pp);
    cgp_txt("frame %c: CS programs %u (cap %s; binds inline %u, table %u); code readable %u, unreadable %u\n", fr,
            c[CGPC_CS], c[CGPC_CS_CAP] ? "HIT" : "no", c[CGPC_CS_INLINE], c[CGPC_CS_TABLE], c[CGPC_CS_READABLE],
            c[CGPC_CS_UNREADABLE]);
    cgp_txt("frame %c: PGM tables %u (cap %s): prot %s; live copy same %u, changed %u, gone %u; start with 8/9: %u; "
            "code - table <= 0x200: %u\n", fr, s->ntabs, c[CGPC_TAB_CAP] ? "HIT" : "no", tp, c[CGPC_TAB_SAME],
            c[CGPC_TAB_CHANGED], c[CGPC_TAB_GONE], c[CGPC_TAB_89], c[CGPC_TAB_NEAR]);
    cgp_txt("frame %c: since the capture: ud23 tables changed %u, gone %u; slot buffers changed %u, gone %u\n", fr,
            c[CGPC_UD23_CHANGED], c[CGPC_UD23_GONE], c[CGPC_BUF_CHANGED], c[CGPC_BUF_GONE]);
    cgp_txt("frame %c: records %.1f MiB of %.1f (block full %s); code omitted (dumped in frame A) %u; %u memory queries\n",
            fr, (double)s->out_len / (1u << 20), (double)(s->size - (size_t)(s->out - s->blk)) / (1u << 20),
            c[CGPC_BLOCK_FULL] ? "YES" : "no", c[CGPC_OMITTED], g_cgp_qc->q);
}

/* the end of a run: the txt file, the block zeroed and freed */
static void cgp_finish(void)
{
    if (g_cgp_txt)
        dcbp_write(CGP_OUT_TXT, g_cgp_txt, g_cgp_txt_len);
    if (g_cgp_blk)
    {
        memset(g_cgp_blk, 0, g_cgp_blk_size); /* freed memory keeps its bytes: no stale copies for thunt to find */
        free(g_cgp_blk);
    }
    g_cgp_blk = nullptr;
    g_cgp_txt = nullptr;
    g_cgp_scan = nullptr;
    g_cgp_qc = nullptr;
    g_cgp_blk_size = g_cgp_txt_len = 0;
    g_dcbp_cgp = false;
    g_cgp_state = 0;
}

/* a capture owned by cgprobe (dcbprobe's automatic path: no ps5-dcb files, no AGC slot log, no deep mode) */
static bool cgp_arm(void)
{
    memset(g_cgp_fc, 0, sizeof(g_cgp_fc));
    g_cgp_cur = 0;
    g_cgp_buf_bytes = g_cgp_flip_ns = 0;
    g_dcbp_cgp = true;
    if (dcbp_arm(true))
    {
        g_cgp_t_wait = tsc();
        return true;
    }
    g_dcbp_cgp = false;
    return false;
}

/* the worker, dcbp_poll's state 3 with g_dcbp_cgp: frame A or B is captured (the dump is still dcbprobe's) */
static void cgp_take(void)
{
    g_dcbp_cgp = false;
    g_dcbp_reserve = 0;
    if ((g_cgp_state != 1 && g_cgp_state != 3) || !g_cgp_blk)
        return;
    const uint32_t frame = g_cgp_state == 3 ? 1u : 0u;
    const char fr = frame ? 'B' : 'A';
    const uint64_t t0 = tsc();
    /* the links (kind 7) of the capture */
    uint32_t links = 0;
    uint64_t lbytes = 0;
    for (size_t at = 0; at + sizeof(dcbp_rec) <= g_dcbp_len;)
    {
        dcbp_rec r;
        memcpy(&r, g_dcbp_buf + at, sizeof(r));
        if (r.bytes > g_dcbp_len - at - sizeof(r))
            break;
        if (r.kind == 7)
            links++, lbytes += r.bytes;
        at += sizeof(r) + (size_t)r.bytes;
    }
    cgp_txt("frame %c: kicks %u links %u words %llu dump %.1f of %zu MiB (truncated %s)\n", fr, g_dcbp_nkicks, links,
            (unsigned long long)(lbytes / 4u), (double)g_dcbp_len / (1u << 20), g_dcbp_cap >> 20,
            g_dcbp_truncated ? "YES" : "no");
    if (!g_dcbp_nkicks)
        cgp_txt("frame %c: no chain captured - nothing to scan (SubmitDcb hook %s)\n", fr,
                g_orig_submitdcb ? "installed" : "NOT installed");
    const uint32_t *const fc = g_cgp_fc;
    cgp_txt("frame %c: ud23 pointers %u copied (cap %s, unreadable %u, 0x100 only %u, all four slots %u); slot buffers "
            "%u (%llu KiB; cut %u, unreadable %u, no room %u); links not scanned %u; flip thread %llu us\n",
            fr, fc[CGPC_UD23], fc[CGPC_UD23_CAP] ? "HIT" : "no", fc[CGPC_UD23_BAD], fc[CGPC_UD23_SHORT],
            fc[CGPC_UD23_ALLSLOTS], fc[CGPC_BUF], (unsigned long long)(g_cgp_buf_bytes >> 10), fc[CGPC_BUF_CUT],
            fc[CGPC_BUF_BAD], fc[CGPC_BUF_FULL], fc[CGPC_LINKS_UNSCANNED], (unsigned long long)(g_cgp_flip_ns / 1000ull));
    /* the programs, their PGM sources and code heads, the PGM tables, the copies against the live memory */
    if (g_cgp_scan)
        cgp_worker_pass(fr);
    const uint8_t *const recs = g_cgp_scan && g_cgp_scan->out ? g_cgp_scan->out : nullptr;
    const size_t nrecs = recs ? g_cgp_scan->out_len : 0;
    /* the section: kind 30, the dump as it is (kinds 31 / 32 marked by the re-check), then the scan's records */
    uint8_t head[32] = {};
    const uint32_t ver = 1, dl = (uint32_t)g_dcbp_len, trunc = g_dcbp_truncated ? 1u : 0u;
    const uint64_t ns = TSC_NS(g_cgp_t_arm, tsc()), calls = g_dcbp_submit_calls;
    memcpy(head, &ver, 4);
    memcpy(head + 4, &frame, 4);
    memcpy(head + 8, &ns, 8);
    memcpy(head + 16, &calls, 8);
    memcpy(head + 24, &dl, 4);
    memcpy(head + 28, &trunc, 4);
    const dcbp_rec r30 = {30, frame, 0, sizeof(head)};
    const int fd = open(CGP_OUT_BIN, O_WRONLY | O_CREAT | (frame ? O_APPEND : O_TRUNC), 0777);
    bool ok = fd >= 0;
    ok = ok && cgp_write_all(fd, &r30, sizeof(r30)) && cgp_write_all(fd, head, sizeof(head)) &&
         cgp_write_all(fd, g_dcbp_buf, g_dcbp_len) && (!nrecs || cgp_write_all(fd, recs, nrecs));
    if (fd >= 0)
        close(fd);
    cgp_txt_raw(g_dcbp_txt, g_dcbp_txt_len);
    cgp_txt("frame %c: worker %llu ms, wrote %.1f MiB%s\n", fr, (unsigned long long)(TSC_NS(t0, tsc()) / 1000000ull),
            (double)(sizeof(r30) + sizeof(head) + g_dcbp_len + nrecs) / (1u << 20), ok ? "" : " - THE WRITE FAILED");
    if (frame == 0)
    {
        g_cgp_state = 2;
        g_cgp_t_end = tsc();
        g_cgp_refused = 0;
        return;
    }
    cgp_txt("done - %s and %s; block freed\n", CGP_OUT_BIN, CGP_OUT_TXT);
    cgp_finish();
}

/* the worker, first thing in dcbp_poll (every 0.5 s) */
static void cgp_poll(void)
{
    if (g_cgp_state == 0)
    {
        if (!sw_on(CGP_FLAG) || !dcbp_idle())
            return;
        sw_set(CGP_FLAG, false);
        g_cgp_blk_size = CGP_BLOCK;
        g_cgp_blk = (uint8_t *)malloc(g_cgp_blk_size);
        if (!g_cgp_blk)
        {
            g_cgp_blk_size = CGP_BLOCK_SMALL;
            g_cgp_blk = (uint8_t *)malloc(g_cgp_blk_size);
        }
        if (!g_cgp_blk)
        {
            g_cgp_blk_size = 0;
            flog(CGP_LOG, "cgprobe: no memory for the block (8 and 5 MiB refused) - not started\n");
            return;
        }
        /* the block: the txt, the mapping cache, the scan's state, then its arena (the frame-A set, the per-frame
         * tables, the records) */
        memset(g_cgp_blk, 0, CGP_TXT_MAX + sizeof(cgp_qcache) + sizeof(cgp_scan) + 64u);
        g_cgp_txt = (char *)g_cgp_blk;
        g_cgp_txt_len = 0;
        g_cgp_qc = (cgp_qcache *)(void *)(g_cgp_blk + CGP_TXT_MAX);
        const size_t so = (CGP_TXT_MAX + sizeof(cgp_qcache) + 15u) & ~(size_t)15u;
        g_cgp_scan = (cgp_scan *)(void *)(g_cgp_blk + so);
        const size_t ao = (so + sizeof(cgp_scan) + 15u) & ~(size_t)15u;
        const bool small = g_cgp_blk_size < CGP_BLOCK;
        if (!cgp_scan_init(g_cgp_scan, g_cgp_blk + ao, g_cgp_blk_size - ao, small ? CGP_MAX_PROGS / 2u : CGP_MAX_PROGS,
                           small ? CGP_MAX_CS / 2u : CGP_MAX_CS, small ? CGP_MAX_PGMTABS / 2u : CGP_MAX_PGMTABS))
            g_cgp_scan = nullptr; /* cannot happen with 5 MiB; the captures and the raw file still go on */
        g_cgp_t_arm = tsc();
        if (!cgp_arm())
        {
            cgp_txt("frame A: dcbprobe refused to arm (see the line above) - nothing captured\n");
            cgp_finish();
            return;
        }
        g_cgp_state = 1;
        cgp_txt("armed frame A (dump %zu MiB, reserve %zu MiB, block %zu MiB; SubmitDcb hook %s)\n", g_dcbp_cap >> 20,
                g_dcbp_reserve >> 20, g_cgp_blk_size >> 20, g_orig_submitdcb ? "installed" : "NOT installed");
        return;
    }
    if (g_cgp_state == 1 || g_cgp_state == 3)
    {
        if (TSC_NS(g_cgp_t_wait, tsc()) >= CGP_WAIT_LOG_NS)
        {
            g_cgp_t_wait = tsc();
            flog(CGP_LOG, "cgprobe: waiting for an upscaler call (frame %c armed)\n", g_cgp_state == 3 ? 'B' : 'A');
        }
        return;
    }
    /* the gap: frame B once a second has passed and dcbprobe is idle again (its callback restored) */
    if (TSC_NS(g_cgp_t_end, tsc()) < CGP_GAP_NS)
        return;
    if (dcbp_idle() && cgp_arm())
    {
        g_cgp_state = 3;
        cgp_txt("frame B armed after %llu ms (%llu SubmitDcb calls so far)\n",
                (unsigned long long)(TSC_NS(g_cgp_t_arm, tsc()) / 1000000ull), (unsigned long long)g_dcbp_submit_calls);
        return;
    }
    if (++g_cgp_refused >= 10)
    {
        cgp_txt("frame B missing (dcbprobe busy or refused 10 times) - %s holds frame A only\n", CGP_OUT_BIN);
        cgp_finish();
    }
}
