/* Host test of cgp_scan.h (probe cgp1, the glossy-car probe): a fake game memory and hand-made dcbprobe dumps.
 *   bash native/m3b3/tests/run_cgp_scan_test.sh
 *   (the built binary with --emit <file> writes a synthetic two-section ps5-cgp.bin for the PC decoder's test)
 * No real game bytes here: every code byte is cgp_test_byte(seed, offset). */
#include "../cgp_scan.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <vector>

static int g_fail = 0, g_checks = 0;
#define CHECK(c)                                                                                                       \
    do                                                                                                                 \
    {                                                                                                                  \
        g_checks++;                                                                                                    \
        if (!(c))                                                                                                      \
        {                                                                                                              \
            g_fail++;                                                                                                  \
            fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #c);                                               \
        }                                                                                                              \
    } while (0)

/* ---- a fake memory: regions with a prot ---- */
struct region
{
    uint64_t a;
    uint32_t prot;
    std::vector<uint8_t> b;
};
struct fakemem
{
    std::vector<region> r;
    uint32_t queries = 0, reads = 0;
};
static bool fm_query(void *c, uint64_t a, uint64_t *s, uint64_t *e, uint32_t *p)
{
    fakemem *const m = (fakemem *)c;
    m->queries++;
    for (const region &g : m->r)
        if (a >= g.a && a < g.a + g.b.size())
        {
            *s = g.a;
            *e = g.a + g.b.size();
            *p = g.prot;
            return true;
        }
    return false;
}
static bool fm_read(void *c, uint64_t a, void *d, uint64_t n)
{
    fakemem *const m = (fakemem *)c;
    m->reads++;
    for (const region &g : m->r)
        if (a >= g.a && a + n <= g.a + g.b.size() && (g.prot & 1u))
        {
            memcpy(d, g.b.data() + (a - g.a), n);
            return true;
        }
    return false;
}
static cgp_mem fm(fakemem &m) { return cgp_mem{&m, fm_query, fm_read}; }

/* the made-up code bytes: the first 0x400 from head_seed, the rest from tail_seed (the PC test has the same rule) */
static uint8_t cgp_test_f(uint32_t seed, uint32_t off) { return (uint8_t)((seed * 37u + off * 13u + (off >> 7) * 5u) & 0xffu); }
static uint8_t cgp_test_byte(uint32_t head_seed, uint32_t tail_seed, uint32_t off)
{
    return cgp_test_f(off < 0x400u ? head_seed : tail_seed, off);
}
/* a code mapping: `before` header bytes (0xc0 + i) then `size` code bytes */
static void add_code(fakemem &m, uint64_t code, uint32_t before, uint32_t size, uint32_t hs, uint32_t ts, uint32_t prot = 0x13)
{
    region g;
    g.a = code - before;
    g.prot = prot;
    g.b.resize(before + size);
    for (uint32_t i = 0; i < before; i++)
        g.b[i] = (uint8_t)(0xc0u + i);
    for (uint32_t i = 0; i < size; i++)
        g.b[before + i] = cgp_test_byte(hs, ts, i);
    m.r.push_back(g);
}
static void add_bytes(fakemem &m, uint64_t a, const std::vector<uint8_t> &b, uint32_t prot = 0x33)
{
    region g;
    g.a = a;
    g.prot = prot;
    g.b = b;
    m.r.push_back(g);
}

/* ---- dumps ---- */
struct dump
{
    std::vector<uint8_t> b;
    void rec(uint32_t kind, uint32_t index, uint64_t addr, const void *p, size_t n)
    {
        const cgp_rec r = {kind, index, addr, n};
        const size_t at = b.size();
        b.resize(at + sizeof(r) + n);
        memcpy(b.data() + at, &r, sizeof(r));
        if (n)
            memcpy(b.data() + at + sizeof(r), p, n);
    }
    void words(uint32_t kind, uint32_t index, uint64_t addr, const std::vector<uint32_t> &w)
    {
        rec(kind, index, addr, w.data(), w.size() * 4u);
    }
};
typedef std::vector<uint32_t> words;
static void set_sh(words &w, uint32_t reg, std::initializer_list<uint32_t> vals)
{
    w.push_back(3u << 30 | (uint32_t)vals.size() << 16 | 0x76u << 8);
    w.push_back(reg);
    for (uint32_t v : vals)
        w.push_back(v);
}
static void sh_load(words &w, uint64_t table, uint32_t count)
{
    w.push_back(3u << 30 | 3u << 16 | 0x63u << 8);
    w.push_back((uint32_t)table | 1u); /* low 2 bits: flags */
    w.push_back((uint32_t)(table >> 32));
    w.push_back(0);
    w.push_back(count);
}
static void pkt(words &w, uint32_t op, uint32_t body) /* any type-3 packet with `body` words */
{
    w.push_back(3u << 30 | (body - 1u) << 16 | op << 8);
    for (uint32_t i = 0; i < body; i++)
        w.push_back(0x1000u + i);
}
static std::vector<uint8_t> table(std::initializer_list<std::pair<uint16_t, uint32_t>> recs)
{
    std::vector<uint8_t> t;
    for (auto &r : recs)
    {
        uint8_t e[8] = {};
        memcpy(e, &r.first, 2);
        memcpy(e + 4, &r.second, 4);
        t.insert(t.end(), e, e + 8);
    }
    return t;
}
static uint32_t lo_of(uint64_t code) { return (uint32_t)(code >> 8); }
static uint32_t hi_of(uint64_t code) { return (uint32_t)(code >> 40) & 0xffu; }

/* the scan's output records */
struct outrec
{
    cgp_rec r;
    const uint8_t *body;
};
static std::vector<outrec> outs(const cgp_scan &s)
{
    std::vector<outrec> v;
    size_t at = 0;
    while (at + sizeof(cgp_rec) <= s.out_len)
    {
        outrec o;
        memcpy(&o.r, s.out + at, sizeof(cgp_rec));
        o.body = s.out + at + sizeof(cgp_rec);
        if (o.r.bytes > s.out_len - at - sizeof(cgp_rec))
        {
            CHECK(!"an output record runs past the end");
            break;
        }
        v.push_back(o);
        at += sizeof(cgp_rec) + o.r.bytes;
    }
    CHECK(at == s.out_len);
    return v;
}
static const outrec *find(const std::vector<outrec> &v, uint32_t kind, uint64_t addr)
{
    for (const outrec &o : v)
        if (o.r.kind == kind && o.r.address == addr)
            return &o;
    return nullptr;
}
static cgp_prog prog_of(const outrec *o)
{
    cgp_prog p = {};
    if (o)
        memcpy(&p, o->body, sizeof(p));
    return p;
}
static cgp_pgmtab tab_of(const outrec *o)
{
    cgp_pgmtab t = {};
    if (o)
        memcpy(&t, o->body, sizeof(t));
    return t;
}
static int count_kind(const std::vector<outrec> &v, uint32_t kind)
{
    int n = 0;
    for (const outrec &o : v)
        n += o.r.kind == kind;
    return n;
}

struct scanner
{
    std::vector<uint8_t> blk;
    cgp_scan s;
    scanner(size_t size = 8u << 20, uint32_t ps = 2048, uint32_t cs = 768, uint32_t tabs = 4096) : blk(size)
    {
        CHECK(cgp_scan_init(&s, blk.data(), blk.size(), ps, cs, tabs));
    }
    std::vector<outrec> run(dump &d, fakemem &m, uint32_t frame = 0)
    {
        const cgp_mem mem = fm(m);
        CHECK(cgp_scan_begin(&s, frame));
        cgp_scan_dump(&s, d.b.data(), d.b.size(), &mem);
        cgp_scan_code(&s, &mem);
        cgp_scan_tables(&s, d.b.data(), d.b.size(), &mem);
        cgp_recheck(d.b.data(), d.b.size(), &mem, s.scratch, CGP_TABLE_MAX, s.cnt);
        cgp_scan_tail(&s);
        return outs(s);
    }
};

static const uint64_t LINK = 0x1000200000ull, C1 = 0x1234567800ull, C2 = 0x1234600000ull, C3 = 0x1234700000ull;

/* 1. inline SET_SH_REG over 0x8 .. 0xf: one program, its LO word's address, RSRC1/2, the code bytes */
static void test_inline(void)
{
    fakemem m;
    add_code(m, C1, 0x1000, 0x9000, 1, 2);
    dump d;
    words w;
    w.push_back(0x80000000u); /* a type-2 word */
    pkt(w, 0x2d, 2);
    set_sh(w, 0x8, {lo_of(C1), hi_of(C1), 0x00ac0041u, 0x0000002cu, 0x11u, 0x22u, 0x33u, 0x44u});
    const uint64_t lo_word = LINK + 4u * (1u + 3u + 2u);
    pkt(w, 0x2d, 2);
    d.words(7, 0, LINK, w);
    scanner sc;
    const auto v = sc.run(d, m);
    CHECK(sc.s.nps == 1 && sc.s.ncs == 0);
    const outrec *o = find(v, 33, C1);
    CHECK(o != nullptr);
    const cgp_prog p = prog_of(o);
    CHECK(o && o->r.index == 0u);
    CHECK((p.flags & (CGP_P_INLINE | CGP_P_READABLE)) == (CGP_P_INLINE | CGP_P_READABLE));
    CHECK(!(p.flags & (CGP_P_HI_INHERITED | CGP_P_TABLE | CGP_P_NO_RSRC1 | CGP_P_RSRC1_DIFFERS)));
    CHECK(p.first_inline_addr == lo_word && p.binds_inline == 1 && p.binds_table == 0);
    CHECK(p.rsrc1 == 0x00ac0041u && p.rsrc2 == 0x2cu && p.prot == 0x13u);
    CHECK(p.map_start == C1 - 0x1000 && p.map_end == C1 + 0x9000);
    CHECK(p.before_bytes == CGP_BEFORE && p.head_bytes == CGP_HEAD && p.sample_mask == 0x1fu);
    CHECK(o && o->r.bytes == sizeof(cgp_prog) + CGP_BEFORE + CGP_HEAD + 5u * CGP_SAMPLE);
    if (o)
    {
        const uint8_t *b = o->body + sizeof(cgp_prog);
        CHECK(b[0] == (uint8_t)(0xc0u + 0x1000u - CGP_BEFORE) && b[CGP_BEFORE - 1] == (uint8_t)(0xc0u + 0xfffu));
        bool same = true;
        for (uint32_t i = 0; i < CGP_HEAD; i++)
            same &= b[CGP_BEFORE + i] == cgp_test_byte(1, 2, i);
        for (int k = 0; k < 5; k++)
            for (uint32_t i = 0; i < CGP_SAMPLE; i++)
                same &= b[CGP_BEFORE + CGP_HEAD + k * CGP_SAMPLE + i] == cgp_test_byte(1, 2, CGP_SAMPLE_OFF[k] + i);
        CHECK(same);
    }
    CHECK(sc.s.cnt[CGPC_PS_INLINE] == 1 && sc.s.cnt[CGPC_PS_READABLE] == 1 && sc.s.cnt[CGPC_LINKS] == 1);
    CHECK(sc.s.hist[0x76] == 1 && sc.s.hist[0x2d] == 2);
    CHECK(count_kind(v, 34) == 0 && count_kind(v, 35) == 1 && count_kind(v, 36) == 1);
    const outrec *c = find(v, 36, 0);
    CHECK(c && c->r.bytes == sizeof(sc.s.cnt) && c == &v.back());
}

/* 2 + 3. op 0x63 with a kind 2 table: source table, record indices, loads, ntables */
static void test_tables(void)
{
    fakemem m;
    add_code(m, C1, 0x200, 0x2000, 3, 4);
    add_code(m, C2, 0x200, 0x2000, 5, 6);
    const uint64_t T1 = 0x2000001000ull, T2 = 0x2000002000ull, T3 = 0x2000003000ull;
    /* T1: 0xa, 0x8, 0x9 in that order; T2: 0x8, 0x9 first (and a context register above 0xff); T3: C1 again */
    const auto t1 = table({{0xa, 0x00ac0041u}, {0x8, lo_of(C1)}, {0x9, hi_of(C1)}});
    const auto t2 = table({{0x8, lo_of(C2)}, {0x9, hi_of(C2)}, {0xa, 0x00ac0081u}, {0x8f, 0xf3ffffu}, {0x203, 0x10u}});
    const auto t3 = table({{0x8, lo_of(C1)}, {0x9, 0u}, {0xa, 0x00ac0042u}});
    add_bytes(m, T1, t1);
    add_bytes(m, T2, t2);
    std::vector<uint8_t> t3live = t3;
    t3live[4] ^= 0xffu; /* T3 changed after the capture */
    add_bytes(m, T3, t3live);
    dump d;
    words w;
    sh_load(w, T1, 3);
    pkt(w, 0x2d, 2);
    sh_load(w, T1, 3);
    sh_load(w, T2, 5);
    sh_load(w, T1, 3);
    sh_load(w, T3, 3);
    d.rec(2, 0x63, T1, t1.data(), t1.size());
    d.rec(2, 0x63, T2, t2.data(), t2.size());
    d.rec(2, 0x63, T3, t3.data(), t3.size());
    d.words(7, 0, LINK, w);
    scanner sc;
    const auto v = sc.run(d, m);
    CHECK(sc.s.nps == 2);
    const cgp_prog p1 = prog_of(find(v, 33, C1)), p2 = prog_of(find(v, 33, C2));
    CHECK((p1.flags & CGP_P_TABLE) && !(p1.flags & CGP_P_INLINE) && p1.binds_table == 4 && p1.ntables == 2);
    CHECK(p1.first_table_addr == T1 && (p1.flags & CGP_P_RSRC1_DIFFERS) && p1.rsrc1 == 0x00ac0041u);
    CHECK(p2.binds_table == 1 && p2.ntables == 1 && p2.first_table_addr == T2);
    const cgp_pgmtab a = tab_of(find(v, 34, T1)), b = tab_of(find(v, 34, T2)), c = tab_of(find(v, 34, T3));
    CHECK(a.code_addr == C1 && a.nrec == 3 && a.rec_lo == 1 && a.rec_hi == 2 && a.loads == 3 && a.rsrc1 == 0x00ac0041u);
    CHECK(a.flags == CGP_T_SAME && a.prot == 0x33u && a.map_start == T1);
    CHECK(b.code_addr == C2 && b.rec_lo == 0 && b.rec_hi == 1 && b.loads == 1);
    CHECK(b.flags == (CGP_T_SAME | CGP_T_STARTS89 | CGP_T_HIGHREGS));
    CHECK(c.code_addr == C1 && c.flags == CGP_T_STARTS89 && c.loads == 1); /* changed: no SAME bit */
    CHECK(find(v, 34, T1)->r.index == 0x63u && count_kind(v, 34) == 3);
    CHECK(sc.s.cnt[CGPC_PGMTABS] == 3 && sc.s.cnt[CGPC_TAB_SAME] == 2 && sc.s.cnt[CGPC_TAB_CHANGED] == 1);
    CHECK(sc.s.cnt[CGPC_TAB_89] == 2 && sc.s.cnt[CGPC_PS_TABLE] == 5 && sc.s.cnt[CGPC_COPIES_MISSING] == 0);
}

/* 4. LO without HI (inherited); a table load with no copy: read live, or missing */
static void test_inherit_missing(void)
{
    fakemem m;
    const uint64_t CH = 0x10001234500ull; /* HI = 1 */
    add_code(m, CH, 0x100, 0x1000, 7, 7);
    const uint64_t TL = 0x2000004000ull, TX = 0x2000005000ull;
    add_bytes(m, TL, table({{0x8, lo_of(CH)}}));
    dump d;
    words w;
    set_sh(w, 0x9, {1u});          /* HI alone */
    set_sh(w, 0x8, {lo_of(CH)});   /* LO alone: inherits HI 1 */
    sh_load(w, TL, 1);             /* not in the dump: read live */
    sh_load(w, TX, 4);             /* nowhere */
    d.words(7, 0, LINK, w);
    scanner sc;
    const auto v = sc.run(d, m);
    CHECK(sc.s.nps == 1);
    const outrec *o = find(v, 33, CH);
    const cgp_prog p = prog_of(o);
    CHECK(o && (p.flags & CGP_P_HI_INHERITED) && (p.flags & CGP_P_NO_RSRC1) && p.binds_inline == 1 && p.binds_table == 1);
    CHECK(p.before_bytes == 0x100 && p.head_bytes == CGP_HEAD && p.sample_mask == 0);
    const cgp_pgmtab t = tab_of(find(v, 34, TL));
    CHECK(t.code_addr == CH && (t.flags & CGP_T_LIVEREAD) && !(t.flags & CGP_T_SAME));
    CHECK(sc.s.cnt[CGPC_COPIES_MISSING] == 2 && sc.s.cnt[CGPC_LIVE_TABLES] == 1);
}

/* 5. broken streams: the walk stops cleanly (ASan / UBSan watch) */
static void test_broken(void)
{
    fakemem m;
    add_code(m, C1, 0x200, 0x2000, 1, 1);
    const uint64_t T = 0x2000006000ull;
    const auto t = table({{0x8, lo_of(C1)}, {0x9, 0}});
    {
        dump d; /* a type-1 header ends the walk: the bind after it is not seen */
        words w;
        set_sh(w, 0x8, {lo_of(C1), 0});
        w.push_back(0x40000000u);
        set_sh(w, 0x8, {lo_of(C2), 0});
        d.words(7, 0, LINK, w);
        scanner sc;
        sc.run(d, m);
        CHECK(sc.s.nps == 1);
    }
    {
        dump d; /* a packet whose size runs past the end */
        words w;
        set_sh(w, 0x8, {lo_of(C1), 0});
        w.push_back(3u << 30 | 0x3000u << 16 | 0x76u << 8);
        w.push_back(0x8);
        d.words(3, 0x3f, LINK, w);
        scanner sc;
        sc.run(d, m);
        CHECK(sc.s.nps == 1 && sc.s.cnt[CGPC_CALLS] == 1);
    }
    {
        dump d; /* a load count larger than the copy: only the copied records; a zero-length record; a short record */
        words w;
        sh_load(w, T, 1000);
        d.rec(2, 0x63, T, t.data(), t.size());
        d.rec(7, 0, LINK + 0x1000, nullptr, 0);
        d.words(7, 1, LINK, w);
        d.rec(7, 2, LINK + 0x2000, t.data(), 6); /* 6 bytes: 1 word walked */
        const cgp_rec bad = {7, 3, LINK + 0x3000, 1ull << 40};
        const size_t at = d.b.size();
        d.b.resize(at + sizeof(bad) + 8);
        memcpy(d.b.data() + at, &bad, sizeof(bad)); /* its bytes run past the dump */
        add_bytes(m, T, t);
        scanner sc;
        const auto v = sc.run(d, m);
        CHECK(sc.s.nps == 1 && tab_of(find(v, 34, T)).nrec == 2);
        CHECK(sc.s.cnt[CGPC_LINKS] == 3);
    }
    {
        dump d; /* a dump cut inside a record header */
        words w;
        set_sh(w, 0x8, {lo_of(C1), 0});
        d.words(7, 0, LINK, w);
        d.b.resize(d.b.size() + 10);
        scanner sc;
        sc.run(d, m);
        CHECK(sc.s.nps == 1);
    }
}

/* 6. code reads: an unreadable page, a mapping ending 0x300 after the code, code at the mapping's start */
static void test_code_reads(void)
{
    fakemem m;
    add_code(m, C1, 0x200, 0x1000, 1, 1, 0x10u); /* GPU only */
    add_code(m, C2, 0x200, 0x300, 2, 2);
    add_code(m, C3, 0, 0x8100, 3, 4);
    dump d;
    words w;
    set_sh(w, 0x8, {lo_of(C1), 0});
    set_sh(w, 0x8, {lo_of(C2), 0});
    set_sh(w, 0x8, {lo_of(C3), 0});
    set_sh(w, 0x8, {lo_of(0x0777700000ull), 0}); /* not mapped at all */
    d.words(7, 0, LINK, w);
    scanner sc;
    const auto v = sc.run(d, m);
    const cgp_prog a = prog_of(find(v, 33, C1)), b = prog_of(find(v, 33, C2)), c = prog_of(find(v, 33, C3)),
                   z = prog_of(find(v, 33, 0x0777700000ull));
    CHECK(!(a.flags & CGP_P_READABLE) && a.prot == 0x10u && a.head_bytes == 0 && find(v, 33, C1)->r.bytes == sizeof(cgp_prog));
    CHECK((b.flags & CGP_P_READABLE) && b.head_bytes == 0x300 && b.before_bytes == 0x200 && b.sample_mask == 0);
    CHECK((c.flags & CGP_P_READABLE) && c.before_bytes == 0 && c.head_bytes == CGP_HEAD && c.sample_mask == 0x1fu);
    CHECK(!(z.flags & CGP_P_READABLE) && z.prot == 0 && z.map_start == 0);
    CHECK(sc.s.cnt[CGPC_PS_READABLE] == 2 && sc.s.cnt[CGPC_PS_UNREADABLE] == 2);
}

/* 7. caps: programs, tables, a block too small for every record */
static void test_caps(void)
{
    fakemem m;
    dump d;
    words w;
    std::vector<uint64_t> codes;
    for (uint32_t i = 0; i < 6; i++)
    {
        const uint64_t c = 0x1300000000ull + (uint64_t)i * 0x10000u;
        codes.push_back(c);
        add_code(m, c, 0x200, 0x9000, 10 + i, 20 + i);
        set_sh(w, 0x8, {lo_of(c), 0});
    }
    for (uint32_t i = 0; i < 3; i++)
    {
        const uint64_t T = 0x2100000000ull + i * 0x100u;
        const auto t = table({{0x8, lo_of(codes[i])}, {0x9, 0}});
        d.rec(2, 0x63, T, t.data(), t.size());
        add_bytes(m, T, t);
        sh_load(w, T, 2);
    }
    d.words(7, 0, LINK, w);
    {
        scanner sc(8u << 20, 4, 1, 2);
        const auto v = sc.run(d, m);
        CHECK(sc.s.nps == 4 && sc.s.cnt[CGPC_PS_CAP] == 2 && sc.s.ntabs == 2 && sc.s.cnt[CGPC_TAB_CAP] == 1);
        CHECK(count_kind(v, 33) == 4 && count_kind(v, 34) == 2);
    }
    {
        /* the per-frame tables take ~0.75 MiB with these caps; leave room for about two kind 33 records */
        scanner probe(8u << 20, 8, 1, 8);
        CHECK(cgp_scan_begin(&probe.s, 0));
        const size_t need = (size_t)(probe.s.out - probe.blk.data()) + CGP_TAIL_ROOM + 4096u + 2u * 1952u;
        scanner sc(need, 8, 1, 8);
        const auto v = sc.run(d, m);
        CHECK(sc.s.nps == 6 && sc.s.cnt[CGPC_BLOCK_FULL] >= 1);
        CHECK(count_kind(v, 33) >= 2 && count_kind(v, 33) < 6 && count_kind(v, 36) == 1);
        const cgp_prog p = prog_of(find(v, 33, codes[0]));
        CHECK(p.head_bytes == CGP_HEAD && p.sample_mask == 0x1fu);
    }
    {
        std::vector<uint8_t> tiny(4096);
        cgp_scan s;
        CHECK(!cgp_scan_init(&s, tiny.data(), tiny.size(), 8, 1, 8));
    }
    {
        scanner probe(8u << 20, 8, 1, 8);
        CHECK(cgp_scan_begin(&probe.s, 0));
        const size_t base = (size_t)(probe.s.out - probe.blk.data());
        scanner sc(base + 100, 8, 1, 8); /* the tables fit, the records do not: begin refuses, the passes do nothing */
        CHECK(!cgp_scan_begin(&sc.s, 0));
        const cgp_mem mem = fm(m);
        cgp_scan_dump(&sc.s, d.b.data(), d.b.size(), &mem);
        cgp_scan_code(&sc.s, &mem);
        cgp_scan_tables(&sc.s, d.b.data(), d.b.size(), &mem);
        cgp_scan_tail(&sc.s);
        CHECK(sc.s.out_len == 0 && sc.s.nps == 0);
    }
}

/* 8. V# decode of the four slots */
static void test_vsharp(void)
{
    const uint32_t slots[4] = {0x20, 0x40, 0x60, 0x80}, caps[4] = {0x1000, 0x100, 0x1000, 0x1000};
    std::vector<uint8_t> t(0x100);
    auto put = [&](uint32_t off, uint64_t base, uint32_t stride, uint32_t count, uint32_t w3) {
        const uint32_t d[4] = {(uint32_t)base, ((uint32_t)(base >> 32) & 0xffffu) | stride << 16, count, w3};
        memcpy(t.data() + off, d, 16);
    };
    put(0x20, 0x1000100000ull, 0x40, 16, 0x20014fac);  /* 0x400 */
    put(0x40, 0x1000200000ull, 1, 0x800, 0x20014fac);  /* raw 0x800: above its 0x100 cap */
    put(0x60, 0x10ff000000ull, 16, 4, 0x00000fac);     /* 0x40 */
    put(0x80, 0x1000300000ull, 0, 0x20, 0x00000001);   /* stride 0: count bytes */
    cgp_vsharp v[4];
    uint32_t cut = 0;
    CHECK(cgp_ud23_slots(t.data(), (uint32_t)t.size(), slots, caps, 4, v, &cut));
    CHECK(v[0].base == 0x1000100000ull && v[0].extent == 0x400 && v[0].stride == 0x40 && v[0].count == 16);
    CHECK(v[1].extent == 0x800 && cut == 2u && v[2].extent == 0x40 && v[3].extent == 0x20);
    put(0x60, 0x10ff000000ull, 16, 4, 0x80000fac); /* word 3 top bits set: not a buffer */
    CHECK(!cgp_ud23_slots(t.data(), (uint32_t)t.size(), slots, caps, 4, v, &cut));
    put(0x60, 0x0fff000000ull, 16, 4, 0x00000fac); /* base below the range */
    CHECK(!cgp_ud23_slots(t.data(), (uint32_t)t.size(), slots, caps, 4, v, &cut));
    put(0x60, 0x10ff000000ull, 16, 0, 0x00000fac); /* empty */
    CHECK(!cgp_ud23_slots(t.data(), (uint32_t)t.size(), slots, caps, 4, v, &cut));
    put(0x60, 0x10ff000000ull, 16, 4, 0x00000000); /* low 12 bits of word 3 zero */
    CHECK(!cgp_ud23_slots(t.data(), (uint32_t)t.size(), slots, caps, 4, v, &cut));
    put(0x60, 0x10ff000000ull, 16, 4, 0x00000fac);
    CHECK(!cgp_ud23_slots(t.data(), 0x70, slots, caps, 4, v, &cut)); /* a table shorter than a slot */
    const uint32_t odd[1] = {0x24};
    CHECK(!cgp_ud23_slots(t.data(), (uint32_t)t.size(), odd, caps, 1, v, &cut));
}

/* 9. compute programs: inline and table, their own cap, no kind 34, the two stages' HI kept apart */
static void test_compute(void)
{
    fakemem m;
    add_code(m, C1, 0x200, 0x2000, 1, 1);
    add_code(m, C2, 0x200, 0x2000, 2, 2);
    const uint64_t CPH = 0x10001234500ull; /* the PS's HI 1 */
    add_code(m, CPH, 0x200, 0x2000, 3, 3);
    const uint64_t T = 0x2000007000ull;
    const auto t = table({{0x20c, lo_of(C2)}, {0x20d, 0}, {0x212, 0x2c0u}, {0x213, 0x90u}});
    add_bytes(m, T, t);
    dump d;
    words w;
    set_sh(w, 0x20c, {lo_of(C1), 0, 0, 0, 0, 0, 0x2c1u, 0x91u}); /* 0x20c .. 0x213 */
    pkt(w, 0x15, 3);
    sh_load(w, T, 4);
    pkt(w, 0x15, 3);
    set_sh(w, 0x8, {lo_of(CPH), 1u});  /* a PS with HI 1 */
    set_sh(w, 0x20c, {lo_of(C1)});     /* a CS LO alone: its HI stays the compute one (0) */
    d.rec(2, 0x63, T, t.data(), t.size());
    d.words(7, 0, LINK, w);
    scanner sc(8u << 20, 16, 1, 16);
    const auto v = sc.run(d, m);
    CHECK(sc.s.ncs == 1 && sc.s.cnt[CGPC_CS_CAP] == 1 && sc.s.nps == 1); /* C2 refused at the compute cap of 1 */
    const outrec *o = find(v, 33, C1);
    const cgp_prog p = prog_of(o);
    CHECK(o && o->r.index == 0x100u && p.binds_inline == 2 && p.rsrc1 == 0x2c1u && p.rsrc2 == 0x91u);
    CHECK((p.flags & CGP_P_HI_INHERITED) && find(v, 33, CPH) != nullptr);
    CHECK(count_kind(v, 34) == 0 && sc.s.cnt[CGPC_CS_INLINE] == 2 && sc.s.cnt[CGPC_CS_TABLE] == 1);
    CHECK(sc.s.hist[0x15] == 2);
    scanner sc2(8u << 20, 16, 4, 16);
    const auto v2 = sc2.run(d, m);
    const cgp_prog q = prog_of(find(v2, 33, C2));
    CHECK(sc2.s.ncs == 2 && (q.flags & CGP_P_TABLE) && q.rsrc1 == 0x2c0u && q.first_table_addr == T && count_kind(v2, 34) == 0);
}

/* 10. kinds 31 / 32 against the live memory; 11. frame B leaves out what frame A dumped */
static void test_recheck_and_frames(void)
{
    fakemem m;
    add_code(m, C1, 0x200, 0x2000, 1, 1);
    add_code(m, C2, 0x200, 0x2000, 2, 2, 0x10u);
    std::vector<uint8_t> a(0x600, 0x5a), b(0x3000, 0x11), c(0x100, 0x22);
    add_bytes(m, 0x1100000000ull, a);
    std::vector<uint8_t> blive = b;
    blive[0x2fff] = 0x12;
    add_bytes(m, 0x1100010000ull, blive);
    dump d;
    words w;
    set_sh(w, 0x8, {lo_of(C1), 0});
    set_sh(w, 0x8, {lo_of(C2), 0});
    d.words(7, 0, LINK, w);
    d.rec(31, 5, 0x1100000000ull, a.data(), a.size());
    d.rec(32, 0x2a0 | 0x33 << 16, 0x1100010000ull, b.data(), b.size());
    d.rec(31, 6, 0x1100020000ull, c.data(), c.size()); /* gone */
    scanner sc;
    sc.run(d, m, 0);
    std::vector<cgp_rec> rs;
    for (size_t at = 0; at + sizeof(cgp_rec) <= d.b.size();)
    {
        cgp_rec r;
        memcpy(&r, d.b.data() + at, sizeof(r));
        rs.push_back(r);
        at += sizeof(r) + r.bytes;
    }
    CHECK(rs.size() == 4 && rs[1].index == 5u && rs[2].index == (0x2a0u | 0x33u << 16 | CGP_IDX_CHANGED));
    CHECK(rs[3].index == (6u | CGP_IDX_GONE));
    CHECK(sc.s.cnt[CGPC_BUF_CHANGED] == 1 && sc.s.cnt[CGPC_UD23_GONE] == 1 && sc.s.cnt[CGPC_UD23_CHANGED] == 0);
    /* frame B: C1's bytes went out in A (omitted now, first seen 0); C2 was not readable in A (asked again, still 0) */
    dump d2;
    words w2;
    set_sh(w2, 0x8, {lo_of(C1), 0});
    set_sh(w2, 0x8, {lo_of(C2), 0});
    set_sh(w2, 0x8, {lo_of(C3), 0});
    d2.words(7, 0, LINK, w2);
    add_code(m, C3, 0x200, 0x2000, 3, 3);
    const auto v = sc.run(d2, m, 1);
    const outrec *o1 = find(v, 33, C1), *o2 = find(v, 33, C2), *o3 = find(v, 33, C3);
    CHECK(o1 && o1->r.index == 0u && (prog_of(o1).flags & CGP_P_OMITTED) && o1->r.bytes == sizeof(cgp_prog));
    CHECK(o2 && o2->r.index == 0u && !(prog_of(o2).flags & CGP_P_OMITTED));
    CHECK(o3 && o3->r.index == 1u && prog_of(o3).head_bytes == CGP_HEAD);
    CHECK(sc.s.cnt[CGPC_OMITTED] == 1 && v.back().r.kind == 36 && v.back().r.index == 1u);
}

/* --emit: a synthetic two-section ps5-cgp.bin for notes-2\cargloss\tools\test_cg_probe_decode.py. The fake pack there
 * holds: P1 "vehicle" (seeds 101/102), P2 and P3 with the same head (201/202, 201/203), CS1 named like the game's DOF
 * main blur (301/302), CS2 a cutscene codec one (401/402, run in frame B only). Every code is 0x2000 bytes. */
static const uint64_t E_P1 = 0x1400000000ull, E_P2 = 0x1400010000ull, E_P3 = 0x1400020000ull, E_CS1 = 0x1400030000ull,
                      E_CS2 = 0x1400040000ull, E_T = 0x2200000000ull, E_UD = 0x1180000000ull;
static void emit_frame(FILE *f, scanner &sc, fakemem &m, uint32_t frame)
{
    dump d;
    words w;
    set_sh(w, 0xe, {(uint32_t)E_UD, (uint32_t)(E_UD >> 32)}); /* user data 2/3 */
    set_sh(w, 0x8, {lo_of(E_P1), 0, 0x00ac0041u, 0x2cu});
    pkt(w, 0x2d, 2);
    pkt(w, 0x2d, 2);
    sh_load(w, E_T, 2);
    pkt(w, 0x2d, 2);
    set_sh(w, 0x8, {lo_of(E_P3), 0});
    pkt(w, 0x2d, 2);
    set_sh(w, 0x20c, {lo_of(E_CS1), 0});
    pkt(w, 0x15, 3);
    pkt(w, 0x15, 3);
    if (frame == 1)
    {
        set_sh(w, 0x20c, {lo_of(E_CS2), 0});
        pkt(w, 0x16, 3);
    }
    const auto t = table({{0x8, lo_of(E_P2)}, {0x9, 0}});
    d.rec(2, 0x63, E_T, t.data(), t.size());
    d.words(7, 0, LINK, w);
    std::vector<uint8_t> ud(0x600, 0);
    d.rec(31, 0, E_UD, ud.data(), ud.size());
    const cgp_mem mem = fm(m);
    CHECK(cgp_scan_begin(&sc.s, frame));
    cgp_scan_dump(&sc.s, d.b.data(), d.b.size(), &mem);
    cgp_scan_code(&sc.s, &mem);
    cgp_scan_tables(&sc.s, d.b.data(), d.b.size(), &mem);
    cgp_recheck(d.b.data(), d.b.size(), &mem, sc.s.scratch, CGP_TABLE_MAX, sc.s.cnt);
    cgp_scan_tail(&sc.s);
    uint8_t head[32] = {};
    const uint32_t ver = 1, dl = (uint32_t)d.b.size(), trunc = 0;
    const uint64_t ns = frame ? 1250000000ull : 0, calls = 100u + 71u * frame;
    memcpy(head, &ver, 4);
    memcpy(head + 4, &frame, 4);
    memcpy(head + 8, &ns, 8);
    memcpy(head + 16, &calls, 8);
    memcpy(head + 24, &dl, 4);
    memcpy(head + 28, &trunc, 4);
    const cgp_rec r = {30, frame, 0, sizeof(head)};
    fwrite(&r, sizeof(r), 1, f);
    fwrite(head, sizeof(head), 1, f);
    fwrite(d.b.data(), 1, d.b.size(), f);
    fwrite(sc.s.out, 1, sc.s.out_len, f);
}
static int emit(const char *path)
{
    FILE *f = fopen(path, "wb");
    if (!f)
        return 1;
    fakemem m;
    add_code(m, E_P1, 0x200, 0x2000, 101, 102);
    add_code(m, E_P2, 0x200, 0x2000, 201, 202);
    add_code(m, E_P3, 0x200, 0x2000, 201, 203);
    add_code(m, E_CS1, 0x200, 0x2000, 301, 302);
    add_code(m, E_CS2, 0x200, 0x2000, 401, 402);
    add_bytes(m, E_T, table({{0x8, lo_of(E_P2)}, {0x9, 0}}));
    add_bytes(m, E_UD, std::vector<uint8_t>(0x600, 0));
    scanner sc;
    emit_frame(f, sc, m, 0);
    emit_frame(f, sc, m, 1);
    fclose(f);
    return g_fail ? 1 : 0;
}

int main(int argc, char **argv)
{
    if (argc == 3 && !strcmp(argv[1], "--emit"))
        return emit(argv[2]);
    test_inline();
    test_tables();
    test_inherit_missing();
    test_broken();
    test_code_reads();
    test_caps();
    test_vsharp();
    test_compute();
    test_recheck_and_frames();
    printf("cgp_scan_test: %d checks, %d failures\n", g_checks, g_fail);
    return g_fail ? 1 : 0;
}
