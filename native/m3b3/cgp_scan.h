/* cgp_scan.h - the pure part of cgprobe (probe cgp1, 2026-12-18, AI-assisted; chưa kiểm trên máy): read one captured
 * frame (dcbprobe's dump records) and find every pixel / compute program bound in it, where its PGM_LO/HI come from
 * (inline SET_SH_REG words or an SH register table), and dump each program's code head through two memory callbacks.
 * No globals, no syscalls, no game addresses: native/m3b3/tests/cgp_scan_test.cpp runs it against a fake memory.
 *
 * Dump records (dcbprobe.inc): u32 kind, u32 index, u64 address, u64 bytes, then the bytes; kind 2 = a register table
 * a table-load packet points at, 3 = a called buffer, 7 = a chain link of a kick (index = kick << 16 | link). The
 * records this scan writes (into the caller's block, the same layout):
 *   33 program     index: bits 0-7 frame first seen, bit 8 stage (0 pixel, 1 compute); address: code;
 *                  bytes: cgp_prog + before bytes + head bytes + 64 B per bit of sample_mask (offsets CGP_SAMPLE_OFF)
 *   34 PGM table   index: the load opcode (0x63); address: the table; bytes: cgp_pgmtab (pixel programs only)
 *   35 opcodes     index: frame; 256 x u32, type-3 packets by opcode in the links and called buffers
 *   36 counters    index: frame; CGPC_N x u32 (enum below)
 * Records 31 / 32 (s[2:3] tables and their buffers) are written by cgprobe.inc at the capture's end; cgp_recheck()
 * marks them when the live memory no longer matches. */
#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define CGP_BEFORE 0x200u /* bytes before the code (the program's header sits 0x170 .. 0x188 before it in the pack) */
#define CGP_HEAD 0x400u
#define CGP_SAMPLE 64u
#define CGP_NSAMPLES 5
static const uint32_t CGP_SAMPLE_OFF[CGP_NSAMPLES] = {0x1000u, 0x2000u, 0x4000u, 0x6000u, 0x8000u};
#define CGP_TABLE_MAX (16u << 10) /* one SH table read (as dcbprobe's DCBP_TABLE_MAX) */
#define CGP_TIDX_SLOTS (1u << 15) /* kind 2 index: dcbprobe remembers at most 16,384 tables */
#define CGP_ASET_SLOTS (1u << 13) /* programs frame A saw */
#define CGP_TAIL_ROOM 2048u       /* kinds 35 + 36: 2 x 24 + 1024 + 4 x CGPC_N */

/* SH registers (gfx10): SPI_SHADER_PGM_LO/HI_PS, RSRC1/2_PS; COMPUTE_PGM_LO/HI, COMPUTE_PGM_RSRC1/2 */
static const uint32_t CGP_REG_LO[2] = {0x8u, 0x20cu}, CGP_REG_HI[2] = {0x9u, 0x20du};
static const uint32_t CGP_REG_RS1[2] = {0xau, 0x212u}, CGP_REG_RS2[2] = {0xbu, 0x213u};

struct cgp_rec
{
    uint32_t kind, index;
    uint64_t address, bytes;
};
static_assert(sizeof(cgp_rec) == 24, "dcbprobe's record header");

struct cgp_prog
{
    uint32_t flags, prot;
    uint64_t map_start, map_end;
    uint32_t rsrc1, rsrc2;
    uint32_t binds_inline, binds_table;
    uint32_t ntables, before_bytes, head_bytes, sample_mask;
    uint64_t first_inline_addr, first_table_addr;
};
static_assert(sizeof(cgp_prog) == 72, "kind 33 layout");
static constexpr uint32_t CGP_P_READABLE = 1u;
static constexpr uint32_t CGP_P_HI_INHERITED = 2u;
static constexpr uint32_t CGP_P_RSRC1_DIFFERS = 4u;
static constexpr uint32_t CGP_P_OMITTED = 8u; /* frame B: the bytes went out in frame A */
static constexpr uint32_t CGP_P_INLINE = 0x10u;
static constexpr uint32_t CGP_P_TABLE = 0x20u;
static constexpr uint32_t CGP_P_NO_RSRC1 = 0x40u;

struct cgp_pgmtab
{
    uint64_t code_addr;
    uint32_t nrec, rec_lo, rec_hi, loads, rsrc1, prot;
    uint64_t map_start, map_end;
    uint32_t flags, pad;
};
static_assert(sizeof(cgp_pgmtab) == 56, "kind 34 layout");
static constexpr uint32_t CGP_T_SAME = 1u;        /* the live table equals the capture's copy */
static constexpr uint32_t CGP_T_GONE = 2u;        /* not readable now */
static constexpr uint32_t CGP_T_STARTS89 = 4u;    /* its first two records are regs 0x8, 0x9 */
static constexpr uint32_t CGP_T_HIGHREGS = 8u;    /* holds registers above 0xff */
static constexpr uint32_t CGP_T_LIVEREAD = 0x10u; /* no kind 2 copy: read live on the worker */

/* kind 31 / 32 index bits set by cgp_recheck */
#define CGP_IDX_GONE (1u << 29)
#define CGP_IDX_CHANGED (1u << 30)

enum
{
    CGPC_LINKS, CGPC_CALLS, CGPC_WORDS,
    CGPC_PS_INLINE, CGPC_PS_TABLE, CGPC_PGMTABS, CGPC_COPIES_MISSING, CGPC_REG_OVER_3FF,
    CGPC_PS, CGPC_PS_CAP, CGPC_PS_READABLE, CGPC_PS_UNREADABLE,
    CGPC_CS, CGPC_CS_CAP, CGPC_CS_READABLE, CGPC_CS_UNREADABLE, CGPC_CS_INLINE, CGPC_CS_TABLE,
    CGPC_TAB_CAP, CGPC_TAB_SAME, CGPC_TAB_CHANGED, CGPC_TAB_GONE, CGPC_TAB_89, CGPC_TAB_NEAR,
    /* filled by cgprobe.inc (the capture's end, on the flip thread) */
    CGPC_UD23, CGPC_UD23_CAP, CGPC_UD23_BAD, CGPC_UD23_SHORT, CGPC_UD23_ALLSLOTS, CGPC_BUF, CGPC_BUF_CUT,
    CGPC_BUF_FULL, CGPC_LINKS_UNSCANNED, CGPC_BUF_BAD,
    /* cgp_recheck */
    CGPC_UD23_CHANGED, CGPC_UD23_GONE, CGPC_BUF_CHANGED, CGPC_BUF_GONE,
    CGPC_BLOCK_FULL, CGPC_LIVE_TABLES, CGPC_OMITTED,
    CGPC_N
};
static_assert(CGPC_N <= 48, "kind 36 stays small");

/* the game's memory, through the caller: query = the mapping holding addr (false: none); read = copy n bytes (only
 * asked for after query said the range is CPU-readable inside one mapping) */
struct cgp_mem
{
    void *ctx;
    bool (*query)(void *ctx, uint64_t addr, uint64_t *start, uint64_t *end, uint32_t *prot);
    bool (*read)(void *ctx, uint64_t addr, void *dst, uint64_t n);
};
/* [a, a + n) CPU-readable inside one mapping; the mapping and prot out (prot 0, map 0 when none) */
static inline bool cgp_mem_ok(const cgp_mem *m, uint64_t a, uint64_t n, uint64_t *st, uint64_t *en, uint32_t *prot)
{
    uint64_t s = 0, e = 0;
    uint32_t p = 0;
    const bool q = m && m->query && n && m->query(m->ctx, a, &s, &e, &p) && s <= a && a < e;
    if (st)
        *st = q ? s : 0;
    if (en)
        *en = q ? e : 0;
    if (prot)
        *prot = q ? p : 0;
    return q && (p & 1u) && n <= e - a;
}
static inline bool cgp_mem_read(const cgp_mem *m, uint64_t a, void *dst, uint64_t n)
{
    return cgp_mem_ok(m, a, n, nullptr, nullptr, nullptr) && m->read && m->read(m->ctx, a, dst, n);
}

/* a buffer V# (dcbprobe's rule in dcbp_deep_scan): word 3's top two bits 0 and its low 12 bits not, base in
 * [0x10_0000_0000, 0x100_0000_0000), extent = stride > 1 ? stride x count : count, at least 16 bytes */
struct cgp_vsharp
{
    uint64_t base, extent;
    uint32_t stride, count;
};
static inline bool cgp_vsharp_decode(const uint32_t *d, cgp_vsharp *v)
{
    const uint64_t base = (uint64_t)(d[1] & 0xffffu) << 32 | d[0];
    const uint32_t stride = (d[1] >> 16) & 0x3fffu;
    const uint64_t ext = stride > 1 ? (uint64_t)stride * d[2] : (uint64_t)d[2];
    if ((d[3] >> 30) != 0 || (d[3] & 0xfffu) == 0 || base < 0x1000000000ull || base >= 0x10000000000ull || ext < 16u)
        return false;
    v->base = base;
    v->extent = ext;
    v->stride = stride;
    v->count = d[2];
    return true;
}
/* an s[2:3] table copy (bytes long): the V# at each slot offset; true if all n decode. *cut: bit k set when slot k's
 * extent is above caps[k] (the copy is cut there) */
static inline bool cgp_ud23_slots(const uint8_t *tab, uint32_t bytes, const uint32_t *slots, const uint32_t *caps, int n,
                                  cgp_vsharp *out, uint32_t *cut)
{
    *cut = 0;
    for (int k = 0; k < n; k++)
    {
        uint32_t d[4];
        if ((slots[k] & 15u) || slots[k] + 16u > bytes)
            return false;
        memcpy(d, tab + slots[k], sizeof(d));
        if (!cgp_vsharp_decode(d, &out[k]))
            return false;
        if (out[k].extent > caps[k])
            *cut |= 1u << k;
    }
    return true;
}

/* one packet walk (dcbprobe's split): type 2 or the one-word NOP 0xffff1000 = one word, otherwise COUNT + 2; stops at
 * a type-1 header or a size past the end. f(i, size) for each type-3 packet; returns the words walked */
template <class F> static inline uint64_t cgp_walk(const uint32_t *w, uint64_t n, F &&f)
{
    uint64_t i = 0;
    while (i < n)
    {
        const uint32_t h = w[i];
        const uint32_t type = h >> 30;
        const uint64_t size = (type == 2 || h == 0xffff1000u) ? 1 : ((h >> 16) & 0x3fffu) + 2u;
        if (type == 1 || size > n - i)
            break;
        if (type == 3)
            f(i, size);
        i += size;
    }
    return i;
}

struct cgp_pent
{
    uint64_t addr;
    cgp_prog p;
    uint32_t stage, frame, rs1_seen, pad;
};
struct cgp_tent
{
    uint64_t addr;
    cgp_pgmtab t;
    uint64_t copy_off; /* body offset of its kind 2 record in the dump, ~0 when read live */
    uint32_t copy_bytes, pad;
};

/* the scan's state: lives in the caller's block (cgprobe: malloc'ed per run; the test: a vector) */
struct cgp_scan
{
    uint8_t *blk;
    size_t size, used, frame_base;
    uint32_t max_ps, max_cs, max_tabs;
    uint32_t frame;
    uint64_t *aset; /* persistent: program keys whose bytes went out (frame A) */
    /* per frame */
    uint64_t *tidx_a;
    uint64_t *tidx_off;
    uint32_t *phash; /* program key -> index + 1 */
    uint32_t phash_slots;
    uint32_t *thash; /* table address -> index + 1 */
    uint32_t thash_slots;
    cgp_pent *progs;
    uint32_t nprogs, nps, ncs;
    cgp_tent *tabs;
    uint32_t ntabs;
    uint8_t *scratch; /* CGP_TABLE_MAX */
    uint8_t *out;
    size_t out_cap, out_len;
    bool tail_done;
    uint32_t hist[256];
    uint32_t cnt[CGPC_N];
};

static inline void *cgp_alloc(cgp_scan *s, size_t n)
{
    const size_t at = (s->used + 15u) & ~(size_t)15u;
    if (at > s->size || n > s->size - at)
        return nullptr;
    s->used = at + n;
    memset(s->blk + at, 0, n);
    return s->blk + at;
}
static inline uint32_t cgp_pow2_at_least(uint32_t n)
{
    uint32_t p = 1;
    while (p < n)
        p <<= 1;
    return p;
}
/* a block of `size` bytes; false if too small for the caps' tables plus some room for records */
static inline bool cgp_scan_init(cgp_scan *s, void *blk, size_t size, uint32_t max_ps, uint32_t max_cs, uint32_t max_tabs)
{
    memset(s, 0, sizeof(*s));
    s->blk = (uint8_t *)blk;
    s->size = size;
    s->max_ps = max_ps;
    s->max_cs = max_cs;
    s->max_tabs = max_tabs;
    s->aset = (uint64_t *)cgp_alloc(s, CGP_ASET_SLOTS * sizeof(uint64_t));
    s->frame_base = s->used;
    return s->aset != nullptr;
}
static inline uint64_t cgp_hash(uint64_t a) { return (a >> 2) * 0x9E3779B97F4A7C15ull; }
/* the program key: its address with the stage in bit 63 */
static inline uint64_t cgp_pkey(uint64_t addr, uint32_t stage) { return addr | (uint64_t)stage << 63; }
/* the frame-A set: every program frame A saw, bit 62 = its bytes went out. 0 = not seen in A, 1 = seen, 2 = bytes out */
#define CGP_ASET_BYTES (1ull << 62)
static inline int cgp_aset_find(const cgp_scan *s, uint64_t k)
{
    uint64_t h = cgp_hash(k);
    for (uint32_t i = 0; i < CGP_ASET_SLOTS; i++, h += 0x9E3779B97F4A7C15ull)
    {
        const uint64_t v = s->aset[(h >> 40) & (CGP_ASET_SLOTS - 1u)];
        if ((v & ~CGP_ASET_BYTES) == k && v)
            return (v & CGP_ASET_BYTES) ? 2 : 1;
        if (v == 0)
            return 0;
    }
    return 0;
}
static inline void cgp_aset_add(cgp_scan *s, uint64_t k, bool bytes)
{
    uint64_t h = cgp_hash(k);
    for (uint32_t i = 0; i < CGP_ASET_SLOTS; i++, h += 0x9E3779B97F4A7C15ull)
    {
        uint64_t *const v = &s->aset[(h >> 40) & (CGP_ASET_SLOTS - 1u)];
        if (*v == 0 || (*v & ~CGP_ASET_BYTES) == k)
        {
            *v = k | (bytes ? CGP_ASET_BYTES : 0);
            return;
        }
    }
}
/* a new frame (0 = A, 1 = B): everything but the frame-A set is reset; false if the block is too small */
static inline bool cgp_scan_begin(cgp_scan *s, uint32_t frame)
{
    s->used = s->frame_base;
    s->frame = frame;
    s->nprogs = s->nps = s->ncs = s->ntabs = 0;
    s->out = nullptr;
    s->out_len = s->out_cap = 0;
    s->tail_done = false;
    memset(s->hist, 0, sizeof(s->hist));
    memset(s->cnt, 0, sizeof(s->cnt));
    s->phash_slots = cgp_pow2_at_least(2u * (s->max_ps + s->max_cs) + 2u);
    s->thash_slots = cgp_pow2_at_least(2u * s->max_tabs + 2u);
    s->tidx_a = (uint64_t *)cgp_alloc(s, CGP_TIDX_SLOTS * sizeof(uint64_t));
    s->tidx_off = (uint64_t *)cgp_alloc(s, CGP_TIDX_SLOTS * sizeof(uint64_t));
    s->phash = (uint32_t *)cgp_alloc(s, s->phash_slots * sizeof(uint32_t));
    s->thash = (uint32_t *)cgp_alloc(s, s->thash_slots * sizeof(uint32_t));
    s->progs = (cgp_pent *)cgp_alloc(s, (size_t)(s->max_ps + s->max_cs) * sizeof(cgp_pent));
    s->tabs = (cgp_tent *)cgp_alloc(s, (size_t)s->max_tabs * sizeof(cgp_tent));
    s->scratch = (uint8_t *)cgp_alloc(s, CGP_TABLE_MAX);
    if (!s->tidx_a || !s->tidx_off || !s->phash || !s->thash || !s->progs || !s->tabs || !s->scratch)
        return false;
    const size_t at = (s->used + 15u) & ~(size_t)15u;
    s->out = s->blk + at;
    s->out_cap = at < s->size ? s->size - at : 0;
    s->used = s->size;
    if (s->out_cap < 4096u + CGP_TAIL_ROOM)
    {
        s->out = nullptr;
        s->out_cap = 0;
        return false;
    }
    s->out_cap -= CGP_TAIL_ROOM; /* kinds 35 and 36 always fit (cgp_scan_tail gives it back) */
    return true;
}

/* the kind 2 index: address -> body offset (first copy wins, as dcbprobe keeps one per address) */
static inline void cgp_tidx_put(cgp_scan *s, uint64_t a, uint64_t off)
{
    if (!a)
        return;
    uint64_t h = cgp_hash(a);
    for (uint32_t i = 0; i < CGP_TIDX_SLOTS; i++, h += 0x9E3779B97F4A7C15ull)
    {
        const uint32_t k = (uint32_t)(h >> 40) & (CGP_TIDX_SLOTS - 1u);
        if (s->tidx_a[k] == a)
            return;
        if (s->tidx_a[k] == 0)
        {
            s->tidx_a[k] = a;
            s->tidx_off[k] = off;
            return;
        }
    }
}
static inline bool cgp_tidx_get(const cgp_scan *s, uint64_t a, uint64_t *off)
{
    if (!a)
        return false;
    uint64_t h = cgp_hash(a);
    for (uint32_t i = 0; i < CGP_TIDX_SLOTS; i++, h += 0x9E3779B97F4A7C15ull)
    {
        const uint32_t k = (uint32_t)(h >> 40) & (CGP_TIDX_SLOTS - 1u);
        if (s->tidx_a[k] == a)
        {
            *off = s->tidx_off[k];
            return true;
        }
        if (s->tidx_a[k] == 0)
            return false;
    }
    return false;
}

/* the program entry for (addr, stage), made on first sight; null when its stage's cap is reached (counted) */
static inline cgp_pent *cgp_prog_get(cgp_scan *s, uint64_t addr, uint32_t stage)
{
    const uint64_t key = cgp_pkey(addr, stage);
    uint64_t h = cgp_hash(key);
    for (uint32_t i = 0; i < s->phash_slots; i++, h += 0x9E3779B97F4A7C15ull)
    {
        uint32_t *const slot = &s->phash[(uint32_t)(h >> 32) & (s->phash_slots - 1u)];
        if (*slot && cgp_pkey(s->progs[*slot - 1u].addr, s->progs[*slot - 1u].stage) == key)
            return &s->progs[*slot - 1u];
        if (*slot == 0)
        {
            if (stage ? s->ncs >= s->max_cs : s->nps >= s->max_ps)
            {
                s->cnt[stage ? CGPC_CS_CAP : CGPC_PS_CAP]++;
                return nullptr;
            }
            cgp_pent *const e = &s->progs[s->nprogs];
            memset(e, 0, sizeof(*e));
            e->addr = addr;
            e->stage = stage;
            e->frame = s->frame != 0 && cgp_aset_find(s, key) ? 0u : s->frame; /* the frame it was first seen in */
            *slot = ++s->nprogs;
            stage ? s->ncs++ : s->nps++;
            return e;
        }
    }
    s->cnt[stage ? CGPC_CS_CAP : CGPC_PS_CAP]++;
    return nullptr;
}
/* the PGM table entry for a pixel program's table; *made = it is new; null at the cap (counted) */
static inline cgp_tent *cgp_tab_get(cgp_scan *s, uint64_t addr, bool *made)
{
    *made = false;
    uint64_t h = cgp_hash(addr);
    for (uint32_t i = 0; i < s->thash_slots; i++, h += 0x9E3779B97F4A7C15ull)
    {
        uint32_t *const slot = &s->thash[(uint32_t)(h >> 32) & (s->thash_slots - 1u)];
        if (*slot && s->tabs[*slot - 1u].addr == addr)
            return &s->tabs[*slot - 1u];
        if (*slot == 0)
        {
            if (s->ntabs >= s->max_tabs)
                break;
            cgp_tent *const e = &s->tabs[s->ntabs];
            memset(e, 0, sizeof(*e));
            e->addr = addr;
            e->t.rec_hi = 0xffffffffu;
            *slot = ++s->ntabs;
            *made = true;
            return e;
        }
    }
    s->cnt[CGPC_TAB_CAP]++;
    return nullptr;
}

/* one bind seen: LO (and maybe HI / RSRC1 / RSRC2) of a stage, inline (src = the LO word's game address) or from a
 * table (src = the table) */
struct cgp_bind
{
    uint32_t lo, hi, rs1, rs2;
    bool has_hi, has_rs1, has_rs2, table;
    uint64_t src;
};
static inline cgp_pent *cgp_bind_prog(cgp_scan *s, uint32_t stage, const cgp_bind &b, const uint32_t *last_hi)
{
    if (!b.lo)
        return nullptr;
    const uint32_t hi = b.has_hi ? b.hi : last_hi[stage];
    const uint64_t addr = ((uint64_t)(hi & 0xffu) << 32 | b.lo) << 8;
    if (stage == 0)
        s->cnt[b.table ? CGPC_PS_TABLE : CGPC_PS_INLINE]++;
    else
        s->cnt[b.table ? CGPC_CS_TABLE : CGPC_CS_INLINE]++;
    cgp_pent *const e = cgp_prog_get(s, addr, stage);
    if (!e)
        return nullptr;
    if (!b.has_hi)
        e->p.flags |= CGP_P_HI_INHERITED;
    if (b.table)
    {
        e->p.binds_table++;
        e->p.flags |= CGP_P_TABLE;
        if (!e->p.first_table_addr)
            e->p.first_table_addr = b.src;
    }
    else
    {
        e->p.binds_inline++;
        e->p.flags |= CGP_P_INLINE;
        if (!e->p.first_inline_addr)
            e->p.first_inline_addr = b.src;
    }
    if (b.has_rs1)
    {
        if (!e->rs1_seen)
        {
            e->rs1_seen = 1;
            e->p.rsrc1 = b.rs1;
        }
        else if (e->p.rsrc1 != b.rs1)
            e->p.flags |= CGP_P_RSRC1_DIFFERS;
    }
    if (b.has_rs2 && !e->p.rsrc2)
        e->p.rsrc2 = b.rs2;
    return e;
}

/* an SH table's records (u16 reg, u16 pad, u32 value): the binds in it, and the PGM-table entry for a pixel one */
static inline void cgp_table_binds(cgp_scan *s, uint64_t ta, const uint8_t *t, uint32_t nrec, bool live, uint64_t copy_off,
                                   uint32_t *last_hi)
{
    cgp_bind b[2] = {};
    uint32_t rec_lo[2] = {0xffffffffu, 0xffffffffu}, rec_hi[2] = {0xffffffffu, 0xffffffffu};
    bool high = false;
    for (uint32_t r = 0; r < nrec; r++)
    {
        uint16_t reg;
        uint32_t v;
        memcpy(&reg, t + 8u * r, 2);
        memcpy(&v, t + 8u * r + 4u, 4);
        if (reg > 0xffu)
            high = true;
        if (reg > 0x3ffu)
            s->cnt[CGPC_REG_OVER_3FF]++;
        for (uint32_t st = 0; st < 2; st++)
        {
            if (reg == CGP_REG_LO[st] && rec_lo[st] == 0xffffffffu)
                b[st].lo = v, rec_lo[st] = r;
            else if (reg == CGP_REG_HI[st] && rec_hi[st] == 0xffffffffu)
                b[st].hi = v, b[st].has_hi = true, rec_hi[st] = r;
            else if (reg == CGP_REG_RS1[st])
                b[st].rs1 = v, b[st].has_rs1 = true;
            else if (reg == CGP_REG_RS2[st])
                b[st].rs2 = v, b[st].has_rs2 = true;
        }
    }
    for (uint32_t st = 0; st < 2; st++)
    {
        b[st].table = true;
        b[st].src = ta;
        cgp_pent *const e = cgp_bind_prog(s, st, b[st], last_hi);
        if (b[st].has_hi)
            last_hi[st] = b[st].hi;
        if (!e || st != 0)
            continue;
        bool made = false;
        cgp_tent *const te = cgp_tab_get(s, ta, &made);
        if (!te)
            continue;
        te->t.loads++;
        if (!made)
            continue;
        e->p.ntables++;
        s->cnt[CGPC_PGMTABS]++;
        te->t.code_addr = e->addr;
        te->t.nrec = nrec;
        te->t.rec_lo = rec_lo[0];
        te->t.rec_hi = rec_hi[0];
        te->t.rsrc1 = b[0].rs1;
        te->t.flags = (rec_lo[0] == 0 && rec_hi[0] == 1 ? CGP_T_STARTS89 : 0u) | (high ? CGP_T_HIGHREGS : 0u) |
                      (live ? CGP_T_LIVEREAD : 0u);
        te->copy_off = live ? ~0ull : copy_off;
        te->copy_bytes = nrec * 8u;
    }
}

/* the walk of one buffer (a link or a called buffer) at game address ga */
static inline void cgp_scan_words(cgp_scan *s, const uint8_t *dump, uint64_t len, const uint32_t *w, uint64_t n, uint64_t ga,
                                  const cgp_mem *mem)
{
    uint32_t last_hi[2] = {0, 0};
    s->cnt[CGPC_WORDS] += (uint32_t)n;
    cgp_walk(w, n, [&](uint64_t i, uint64_t size) {
        const uint32_t op = (w[i] >> 8) & 0xffu;
        s->hist[op]++;
        if (op == 0x76 && size >= 3)
        {
            const uint32_t reg0 = w[i + 1] & 0xffffu;
            const uint64_t nv = size - 2;
            for (uint32_t st = 0; st < 2; st++)
            {
                cgp_bind b = {};
                const uint32_t regs[4] = {CGP_REG_LO[st], CGP_REG_HI[st], CGP_REG_RS1[st], CGP_REG_RS2[st]};
                bool cov[4];
                uint32_t val[4];
                for (int k = 0; k < 4; k++)
                {
                    cov[k] = regs[k] >= reg0 && regs[k] - reg0 < nv;
                    val[k] = cov[k] ? w[i + 2 + (regs[k] - reg0)] : 0u;
                }
                if (cov[0])
                {
                    b.lo = val[0];
                    b.hi = val[1], b.has_hi = cov[1];
                    b.rs1 = val[2], b.has_rs1 = cov[2];
                    b.rs2 = val[3], b.has_rs2 = cov[3];
                    b.src = ga + 4u * (i + 2 + (regs[0] - reg0));
                    cgp_bind_prog(s, st, b, last_hi);
                }
                if (cov[1])
                    last_hi[st] = val[1];
            }
        }
        else if (op == 0x63 && size >= 5)
        {
            const uint64_t ta = (uint64_t)w[i + 2] << 32 | (w[i + 1] & ~3u);
            const uint64_t count = w[i + 4];
            uint64_t off = 0;
            if (cgp_tidx_get(s, ta, &off))
            {
                cgp_rec r;
                memcpy(&r, dump + off - sizeof(cgp_rec), sizeof(r));
                uint64_t bytes = r.bytes < count * 8u ? r.bytes : count * 8u;
                if (off + bytes > len)
                    bytes = 0;
                cgp_table_binds(s, ta, dump + off, (uint32_t)(bytes / 8u), false, off, last_hi);
            }
            else if (count)
            {
                s->cnt[CGPC_COPIES_MISSING]++;
                uint64_t bytes = count * 8u > CGP_TABLE_MAX ? CGP_TABLE_MAX : count * 8u;
                if (!cgp_mem_ok(mem, ta, bytes, nullptr, nullptr, nullptr))
                    bytes = count * 4u > CGP_TABLE_MAX ? CGP_TABLE_MAX : count * 4u;
                if (cgp_mem_read(mem, ta, s->scratch, bytes))
                {
                    s->cnt[CGPC_LIVE_TABLES]++;
                    cgp_table_binds(s, ta, s->scratch, (uint32_t)(bytes / 8u), true, 0, last_hi);
                }
            }
        }
    });
}

/* pass 1 of a frame: index the tables, then walk every link (kind 7) and called buffer (kind 3) */
static inline void cgp_scan_dump(cgp_scan *s, const uint8_t *dump, uint64_t len, const cgp_mem *mem)
{
    if (!s->out) /* cgp_scan_begin failed */
        return;
    for (int pass = 0; pass < 2; pass++)
    {
        uint64_t at = 0;
        while (at + sizeof(cgp_rec) <= len)
        {
            cgp_rec r;
            memcpy(&r, dump + at, sizeof(r));
            const uint64_t body = at + sizeof(cgp_rec);
            if (r.bytes > len - body)
                break;
            if (pass == 0 && r.kind == 2)
                cgp_tidx_put(s, r.address, body);
            else if (pass == 1 && (r.kind == 7 || r.kind == 3) && (body & 3u) == 0)
            {
                s->cnt[r.kind == 7 ? CGPC_LINKS : CGPC_CALLS]++;
                cgp_scan_words(s, dump, len, (const uint32_t *)(dump + body), r.bytes / 4u, r.address, mem);
            }
            else if (pass == 1 && (r.kind == 7 || r.kind == 3))
            {
                /* an unaligned body (never in dcbprobe's dumps: every body is whole words): copy to scratch first */
                const uint64_t n = r.bytes > CGP_TABLE_MAX ? CGP_TABLE_MAX : r.bytes;
                memcpy(s->scratch, dump + body, n);
                s->cnt[r.kind == 7 ? CGPC_LINKS : CGPC_CALLS]++;
                cgp_scan_words(s, dump, len, (const uint32_t *)(void *)s->scratch, n / 4u, r.address, nullptr);
            }
            at = body + r.bytes;
        }
    }
    for (uint32_t i = 0; i < s->nprogs; i++)
        if (!s->progs[i].rs1_seen)
            s->progs[i].p.flags |= CGP_P_NO_RSRC1;
    s->cnt[CGPC_PS] = s->nps;
    s->cnt[CGPC_CS] = s->ncs;
}

/* a record into the block's output; null when it does not fit (counted) */
static inline uint8_t *cgp_out_open(cgp_scan *s, uint64_t max_body)
{
    if (s->out_len + sizeof(cgp_rec) + max_body > s->out_cap)
    {
        s->cnt[CGPC_BLOCK_FULL]++;
        return nullptr;
    }
    return s->out + s->out_len + sizeof(cgp_rec);
}
static inline void cgp_out_close(cgp_scan *s, uint32_t kind, uint32_t index, uint64_t addr, uint64_t bytes)
{
    const cgp_rec r = {kind, index, addr, bytes};
    memcpy(s->out + s->out_len, &r, sizeof(r));
    s->out_len += sizeof(r) + (size_t)bytes;
}

/* pass 2: each program's code page (prot, mapping) and bytes -> kind 33 */
static inline void cgp_scan_code(cgp_scan *s, const cgp_mem *mem)
{
    for (uint32_t i = 0; s->out && i < s->nprogs; i++)
    {
        cgp_pent *const e = &s->progs[i];
        const uint64_t key = cgp_pkey(e->addr, e->stage);
        uint64_t st = 0, en = 0;
        uint32_t prot = 0;
        const bool ok = cgp_mem_ok(mem, e->addr, 1, &st, &en, &prot);
        e->p.prot = prot;
        e->p.map_start = st;
        e->p.map_end = en;
        const bool omit = s->frame != 0 && cgp_aset_find(s, key) == 2;
        uint8_t *const body = cgp_out_open(s, sizeof(cgp_prog) + CGP_BEFORE + CGP_HEAD + CGP_NSAMPLES * CGP_SAMPLE);
        if (!body)
            return;
        uint64_t n = sizeof(cgp_prog);
        if (ok)
        {
            e->p.flags |= CGP_P_READABLE;
            s->cnt[e->stage ? CGPC_CS_READABLE : CGPC_PS_READABLE]++;
        }
        else
            s->cnt[e->stage ? CGPC_CS_UNREADABLE : CGPC_PS_UNREADABLE]++;
        if (omit)
        {
            e->p.flags |= CGP_P_OMITTED;
            s->cnt[CGPC_OMITTED]++;
        }
        else if (ok)
        {
            const uint64_t before = e->addr - st < CGP_BEFORE ? e->addr - st : CGP_BEFORE;
            const uint64_t head = en - e->addr < CGP_HEAD ? en - e->addr : CGP_HEAD;
            bool good = (!before || cgp_mem_read(mem, e->addr - before, body + n, before)) &&
                        cgp_mem_read(mem, e->addr, body + n + before, head);
            if (good)
            {
                e->p.before_bytes = (uint32_t)before;
                e->p.head_bytes = (uint32_t)head;
                n += before + head;
                for (int k = 0; k < CGP_NSAMPLES; k++)
                    if (CGP_SAMPLE_OFF[k] + CGP_SAMPLE <= en - e->addr &&
                        cgp_mem_read(mem, e->addr + CGP_SAMPLE_OFF[k], body + n, CGP_SAMPLE))
                    {
                        e->p.sample_mask |= 1u << k;
                        n += CGP_SAMPLE;
                    }
            }
            else
            {
                e->p.flags &= ~CGP_P_READABLE;
                n = sizeof(cgp_prog);
            }
        }
        if (s->frame == 0)
            cgp_aset_add(s, key, n > sizeof(cgp_prog));
        memcpy(body, &e->p, sizeof(cgp_prog));
        cgp_out_close(s, 33, (e->frame & 0xffu) | e->stage << 8, e->addr, n);
    }
}

/* pass 3: each pixel PGM table (prot, mapping, the live bytes against the capture's) -> kind 34 */
static inline void cgp_scan_tables(cgp_scan *s, const uint8_t *dump, uint64_t len, const cgp_mem *mem)
{
    for (uint32_t i = 0; s->out && i < s->ntabs; i++)
    {
        cgp_tent *const e = &s->tabs[i];
        uint64_t st = 0, en = 0;
        uint32_t prot = 0;
        const uint64_t n = e->copy_bytes ? e->copy_bytes : 8u;
        const bool ok = cgp_mem_ok(mem, e->addr, n, &st, &en, &prot);
        e->t.prot = prot;
        e->t.map_start = st;
        e->t.map_end = en;
        if (!ok)
        {
            e->t.flags |= CGP_T_GONE;
            s->cnt[CGPC_TAB_GONE]++;
        }
        else if (e->copy_off != ~0ull && e->copy_bytes && e->copy_off + e->copy_bytes <= len &&
                 e->copy_bytes <= CGP_TABLE_MAX && cgp_mem_read(mem, e->addr, s->scratch, e->copy_bytes))
        {
            if (memcmp(s->scratch, dump + e->copy_off, e->copy_bytes) == 0)
            {
                e->t.flags |= CGP_T_SAME;
                s->cnt[CGPC_TAB_SAME]++;
            }
            else
                s->cnt[CGPC_TAB_CHANGED]++;
        }
        if (e->t.flags & CGP_T_STARTS89)
            s->cnt[CGPC_TAB_89]++;
        if (e->t.code_addr > e->addr && e->t.code_addr - e->addr <= CGP_BEFORE)
            s->cnt[CGPC_TAB_NEAR]++;
        uint8_t *const body = cgp_out_open(s, sizeof(cgp_pgmtab));
        if (!body)
            return;
        memcpy(body, &e->t, sizeof(cgp_pgmtab));
        cgp_out_close(s, 34, 0x63u, e->addr, sizeof(cgp_pgmtab));
    }
}

/* the copies made at the capture's end (kinds 31, 32) against the live memory now: index bit 30 = differs, bit 29 =
 * not readable any more. Compares in scratch-sized pieces. The dump is changed in place (the index words only). */
static inline void cgp_recheck(uint8_t *dump, uint64_t len, const cgp_mem *mem, uint8_t *scratch, uint32_t scratch_n,
                               uint32_t *cnt)
{
    uint64_t at = 0;
    while (at + sizeof(cgp_rec) <= len && scratch_n)
    {
        cgp_rec r;
        memcpy(&r, dump + at, sizeof(r));
        const uint64_t body = at + sizeof(cgp_rec);
        if (r.bytes > len - body)
            break;
        if ((r.kind == 31 || r.kind == 32) && r.bytes)
        {
            uint32_t bit = 0;
            if (!cgp_mem_ok(mem, r.address, r.bytes, nullptr, nullptr, nullptr))
                bit = CGP_IDX_GONE;
            else
                for (uint64_t o = 0; o < r.bytes && !bit; o += scratch_n)
                {
                    const uint64_t k = r.bytes - o < scratch_n ? r.bytes - o : scratch_n;
                    if (!cgp_mem_read(mem, r.address + o, scratch, k))
                        bit = CGP_IDX_GONE;
                    else if (memcmp(scratch, dump + body + o, k) != 0)
                        bit = CGP_IDX_CHANGED;
                }
            if (bit)
            {
                r.index |= bit;
                memcpy(dump + at, &r, sizeof(r));
                if (r.kind == 31)
                    cnt[bit == CGP_IDX_GONE ? CGPC_UD23_GONE : CGPC_UD23_CHANGED]++;
                else
                    cnt[bit == CGP_IDX_GONE ? CGPC_BUF_GONE : CGPC_BUF_CHANGED]++;
            }
        }
        at = body + r.bytes;
    }
}

/* the frame's last two records: kind 35 (opcodes), kind 36 (counters) */
static inline void cgp_scan_tail(cgp_scan *s)
{
    static_assert(2 * sizeof(cgp_rec) + sizeof(cgp_scan::hist) + sizeof(cgp_scan::cnt) <= CGP_TAIL_ROOM, "tail room");
    if (s->tail_done || !s->out)
        return;
    s->tail_done = true;
    s->out_cap += CGP_TAIL_ROOM; /* kept back by cgp_scan_begin: both always fit; nothing is written after them */
    memcpy(s->out + s->out_len + sizeof(cgp_rec), s->hist, sizeof(s->hist));
    cgp_out_close(s, 35, s->frame, 0, sizeof(s->hist));
    memcpy(s->out + s->out_len + sizeof(cgp_rec), s->cnt, sizeof(s->cnt)); /* last: the counts are final */
    cgp_out_close(s, 36, s->frame, 0, sizeof(s->cnt));
    s->out_cap = s->out_len; /* full: a record opened after the tail is refused */
}
