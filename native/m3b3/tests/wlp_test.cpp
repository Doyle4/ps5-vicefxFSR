/* Host test of the lens picture card's pack reader, BC1 decode and compose (native/m3b3/wlp.h, #37 L1,
 * THIET-KE-PCTAB-1217 4.7). Made-up pictures only (colour ramps over the blocks): no lens, photo, drawing or name of
 * the owner's pack is in it.
 *   bash native/m3b3/tests/run_wlp_test.sh */
#include "../wlp.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

static int g_checks = 0, g_failed = 0;
#define CHECK(c, ...)                                                                                                  \
    do                                                                                                                 \
    {                                                                                                                  \
        g_checks++;                                                                                                    \
        if (!(c))                                                                                                      \
        {                                                                                                              \
            g_failed++;                                                                                                \
            printf("FAIL %s:%d: ", __FILE__, __LINE__);                                                                \
            printf(__VA_ARGS__);                                                                                       \
            printf("\n");                                                                                              \
        }                                                                                                              \
    } while (0)

/* ---- made-up pictures: every block one colour, red along x, green along y, blue the picture's seed ---- */
static uint32_t ramp_565(int seed, uint32_t bx, uint32_t by)
{
    return (bx * 31u / (WLP_W / 4u - 1u)) << 11 | (by * 63u / (WLP_H / 4u - 1u)) << 5 | (uint32_t)(seed * 5 % 32);
}
static void put16(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)v, p[1] = (uint8_t)(v >> 8);
}
static void put32(uint8_t *p, uint32_t v)
{
    for (int i = 0; i < 4; i++)
        p[i] = (uint8_t)(v >> (8 * i));
}
static std::vector<uint8_t> ramp(int seed)
{
    std::vector<uint8_t> b(WLP_BLOB);
    for (uint32_t by = 0; by < WLP_H / 4u; by++)
        for (uint32_t bx = 0; bx < WLP_W / 4u; bx++)
        {
            uint8_t *k = &b[8u * (by * (WLP_W / 4u) + bx)];
            put16(k, ramp_565(seed, bx, by)), put16(k + 2, 0), put32(k + 4, 0); /* c0 > c1 (or both 0): index 0, c0 */
        }
    return b;
}
/* a picture of one colour left of block column `split` and another from it on */
static std::vector<uint8_t> halves(uint32_t left, uint32_t right, uint32_t split = 65u)
{
    std::vector<uint8_t> b(WLP_BLOB);
    for (uint32_t by = 0; by < WLP_H / 4u; by++)
        for (uint32_t bx = 0; bx < WLP_W / 4u; bx++)
        {
            uint8_t *k = &b[8u * (by * (WLP_W / 4u) + bx)];
            put16(k, bx < split ? left : right), put16(k + 2, 0), put32(k + 4, 0);
        }
    return b;
}
static void rgb_of(uint32_t c, uint8_t o[3])
{
    wlp_565(c, o);
}

/* ---- a made-up pack: seeds (-1 none) for each lens's photo and drawing (entry 0: no lens) and the named ones ---- */
struct spec
{
    uint32_t n_lens = 4, n_named = WLP_NAMED;
    std::vector<int> photo, draw, named;
};
struct built
{
    std::vector<uint8_t> f;
    std::vector<uint32_t> photo, draw, named; /* the offsets written */
};
static built make_pack(const spec &s)
{
    built b;
    const uint32_t ib = WLP_HEAD + (s.n_lens + 1u) * 8u + s.n_named * 4u;
    uint32_t at = (ib + 63u) / 64u * 64u;
    b.f.assign(at, 0);
    memcpy(&b.f[0], "WLP1", 4);
    put32(&b.f[4], 1), put16(&b.f[8], WLP_W), put16(&b.f[10], WLP_H), put16(&b.f[12], WLP_W), put16(&b.f[14], WLP_H);
    put32(&b.f[16], s.n_lens), put32(&b.f[20], s.n_named), put32(&b.f[24], 1);
    auto blob = [&](int seed) -> uint32_t {
        if (seed < 0)
            return 0u;
        const uint32_t o = (uint32_t)b.f.size();
        const std::vector<uint8_t> p = ramp(seed);
        b.f.insert(b.f.end(), p.begin(), p.end());
        return o;
    };
    for (uint32_t i = 0; i <= s.n_lens; i++)
    {
        const uint32_t po = blob(i < s.photo.size() ? s.photo[i] : -1), dr = blob(i < s.draw.size() ? s.draw[i] : -1);
        b.photo.push_back(po), b.draw.push_back(dr);
        put32(&b.f[WLP_HEAD + 8u * i], po), put32(&b.f[WLP_HEAD + 8u * i + 4u], dr);
    }
    for (uint32_t k = 0; k < s.n_named; k++)
    {
        const uint32_t o = blob(k < s.named.size() ? s.named[k] : -1);
        b.named.push_back(o);
        put32(&b.f[WLP_HEAD + 8u * (s.n_lens + 1u) + 4u * k], o);
    }
    return b;
}
/* lens 1: photo + drawing; 2: a drawing only; 3: photo + drawing; 4: nothing; entry 0: its drawing. Every named
 * photograph but streak-warm (as the owner's pack: no streak-warm photograph exists) */
static spec the_spec()
{
    spec s;
    s.photo = {-1, 11, -1, 13, -1};
    s.draw = {20, 21, 22, 23, -1};
    s.named = {30, 31, 32, 33, -1, 35, 36, 37, 38};
    return s;
}

static const char *open_bytes(wlp_pack &p, const std::vector<uint8_t> &f)
{
    return wlp_open(p, f.data(), f.size(), f.size());
}

static void test_header(void)
{
    const built b = make_pack(the_spec());
    wlp_pack p;
    CHECK(!open_bytes(p, b.f), "the made-up pack opens");
    CHECK(p.n_lens == 4 && p.n_named == WLP_NAMED && p.size == b.f.size() &&
              p.index_bytes == WLP_HEAD + 5u * 8u + WLP_NAMED * 4u,
          "its numbers: %u lenses, %u named, index %u", p.n_lens, p.n_named, p.index_bytes);
    auto refused = [&](std::vector<uint8_t> f, const char *what) {
        wlp_pack q;
        q.n_lens = 99;
        const char *why = open_bytes(q, f);
        CHECK(why && q.ix == nullptr && q.n_lens == 0, "%s: refused (%s)", what, why ? why : "opened");
    };
    {
        std::vector<uint8_t> f = b.f;
        f[3] = '2';
        refused(f, "bad magic");
    }
    {
        std::vector<uint8_t> f = b.f;
        put32(&f[4], 2);
        refused(f, "version 2");
    }
    {
        std::vector<uint8_t> f = b.f;
        put16(&f[8], 768);
        refused(f, "a photo of 768 wide");
    }
    {
        std::vector<uint8_t> f = b.f;
        put16(&f[14], 192);
        refused(f, "a drawing of 192 high");
    }
    {
        std::vector<uint8_t> f = b.f;
        put32(&f[16], 0);
        refused(f, "n_lens 0");
    }
    {
        std::vector<uint8_t> f = b.f;
        put32(&f[16], WLP_LENS_MAX + 1u);
        refused(f, "n_lens 1001");
    }
    {
        std::vector<uint8_t> f = b.f;
        put32(&f[20], WLP_NAMED_MAX + 1u);
        refused(f, "33 named");
    }
    {
        std::vector<uint8_t> f = b.f;
        put32(&f[24], 2);
        refused(f, "codec 2");
    }
    refused(std::vector<uint8_t>(b.f.begin(), b.f.begin() + 10), "10 bytes");
    refused(std::vector<uint8_t>(b.f.begin(), b.f.begin() + WLP_HEAD + 16), "cut inside its index");
    {
        std::vector<uint8_t> f = b.f;
        put32(&f[WLP_HEAD + 8u], (uint32_t)f.size() - WLP_BLOB + 1u);
        refused(f, "a photo one byte past the end");
    }
    {
        std::vector<uint8_t> f = b.f;
        put32(&f[WLP_HEAD + 12u], 8u);
        refused(f, "a drawing inside the index");
    }
    {
        std::vector<uint8_t> f = b.f;
        put32(&f[WLP_HEAD + 8u * 5u + 4u * 2u], 0xFFFFFFF0u);
        refused(f, "a named photo far past the end");
    }
    {
        std::vector<uint8_t> f = b.f;
        put32(&f[WLP_HEAD + 8u], (uint32_t)f.size() - WLP_BLOB);
        wlp_pack q;
        CHECK(!open_bytes(q, f), "a picture ending at the file's end opens");
    }
    {
        std::vector<uint8_t> f = b.f; /* the whole file is there, only its first bytes in the buffer */
        wlp_pack q;
        const char *why = wlp_open(q, f.data(), p.index_bytes - 1u, f.size());
        CHECK(why != nullptr, "an index read short is refused");
        CHECK(!wlp_open(q, f.data(), p.index_bytes, f.size()), "the index alone (and the size) is enough");
    }
    {
        uint8_t h[WLP_HEAD] = {};
        memcpy(h, "WLP1", 4);
        put32(h + 4, 1), put16(h + 8, WLP_W), put16(h + 10, WLP_H), put16(h + 12, WLP_W), put16(h + 14, WLP_H);
        put32(h + 16, WLP_LENS_MAX), put32(h + 20, WLP_NAMED_MAX), put32(h + 24, 1);
        uint32_t ib = 0;
        CHECK(!wlp_head_check(h, 1u << 30, &ib) && ib == WLP_INDEX_MAX, "the largest index: %u bytes (%u)", ib,
              WLP_INDEX_MAX);
        CHECK(wlp_head_check(h, WLP_INDEX_MAX - 1u, &ib) && ib == 0, "a file shorter than that index");
    }
}

static void test_lookups(void)
{
    const built b = make_pack(the_spec());
    wlp_pack p;
    CHECK(!open_bytes(p, b.f), "opens");
    CHECK(wlp_photo(p, 1) == b.photo[1] && wlp_photo(p, 3) == b.photo[3] && wlp_photo(p, 2) == 0 && wlp_photo(p, 0) == 0 &&
              wlp_photo(p, 5) == 0 && wlp_photo(p, -1) == 0,
          "photos: own, none, no lens, past the pack");
    CHECK(wlp_draw(p, 0) == b.draw[0] && wlp_draw(p, -7) == b.draw[0] && wlp_draw(p, 2) == b.draw[2] &&
              wlp_draw(p, 4) == 0 && wlp_draw(p, 5) == 0,
          "drawings: no lens (0 and below), a lens, none, past the pack");
    CHECK(wlp_named_off(p, WLP_ROUND) == b.named[0] && wlp_named_off(p, WLP_STREAK_WARM) == 0 &&
              wlp_named_off(p, WLP_NAMED) == 0 && wlp_named_off(p, -1) == 0,
          "named: there, missing, out of range");
    const wlp_pack none{};
    CHECK(wlp_photo(none, 1) == 0 && wlp_draw(none, 0) == 0 && wlp_named_off(none, 0) == 0, "no pack: nothing");

    auto pick = [&](wlp_shot s) { return wlp_pick(p, s); };
    auto is = [](wlp_card c, uint32_t big, uint32_t corner, int lens) {
        return c.big == big && c.corner == corner && c.lens == lens;
    };
    wlp_shot s{};
    s.kind = WLP_K_LENS, s.lens = 1;
    CHECK(is(pick(s), b.photo[1], b.draw[1], 1), "Lens with its own photo: photo + its drawing in the corner");
    s.lens = 2;
    CHECK(is(pick(s), b.draw[2], 0, 2), "Lens without a photo: its drawing, full size");
    s.lens = 0;
    CHECK(is(pick(s), b.named[WLP_ROUND], b.draw[0], 0), "no lens: the round photo + the plain drawing");
    s.lens = -3;
    CHECK(is(pick(s), b.named[WLP_ROUND], b.draw[0], 0), "a lens OFF (negative): as no lens");
    s.lens = 4;
    CHECK(is(pick(s), 0, 0, 0), "a lens with nothing in the pack: no card");
    s.lens = 5;
    CHECK(is(pick(s), 0, 0, 0), "a lens past the pack: no card");
    s.kind = WLP_K_AMOUNT, s.lens = 1;
    CHECK(is(pick(s), b.draw[1], 0, 1), "Lens amount: the drawing alone, even with a photo");
    s.lens = 0;
    CHECK(is(pick(s), b.draw[0], 0, 0), "Lens amount, no lens: the plain drawing");
    s = wlp_shot{};
    s.kind = WLP_K_ANA, s.lens = 2;
    const int sq[5] = {100, 133, 150, 180, 200};
    const int want[5] = {WLP_ROUND, WLP_ANA133, WLP_ANA150, WLP_ANA200, WLP_ANA200}; /* the PC's own test */
    for (int i = 0; i < 5; i++)
    {
        s.squeeze_x100 = sq[i];
        CHECK(wlp_named_of(s) == want[i] && is(pick(s), b.named[want[i]], b.draw[2], 2),
              "Anamorphic %d: named %d, the lens's drawing in the corner", sq[i], want[i]);
    }
    s = wlp_shot{};
    s.kind = WLP_K_STREAK, s.lens = 1;
    CHECK(is(pick(s), b.named[WLP_ROUND], b.draw[1], 1), "no streak: round");
    s.streak = true, s.flare = true;
    CHECK(is(pick(s), b.named[WLP_FLARE], b.draw[1], 1), "the flare");
    s.flare = false, s.blue = true;
    CHECK(is(pick(s), b.named[WLP_STREAK], b.draw[1], 1), "a blue streak");
    s.blue = false;
    CHECK(wlp_named_of(s) == WLP_STREAK_WARM && is(pick(s), b.draw[1], 0, 1),
          "a warm streak: no such photo in the pack, the drawing full size (the PC's file() None)");
    s = wlp_shot{};
    s.kind = WLP_K_BLUR, s.lens = 3, s.blur = true;
    CHECK(is(pick(s), b.named[WLP_ROUND], b.draw[3], 3), "depth of field on: round");
    s.blur = false;
    CHECK(is(pick(s), b.named[WLP_SHARP], b.draw[3], 3), "depth of field off: sharp");
    s.kind = WLP_K_APERTURE;
    CHECK(is(pick(s), b.named[WLP_APERTURE], b.draw[3], 3), "Aperture / Amount of blur: the aperture photo");
    s.lens = 9;
    CHECK(is(pick(s), b.named[WLP_APERTURE], 0, 0), "a lens past the pack: the named photo, no corner, no caption");
    s.lens = 4;
    CHECK(is(pick(s), b.named[WLP_APERTURE], 0, 4), "a lens without a drawing: the named photo alone");
    CHECK(is(wlp_pick(none, s), 0, 0, 0), "no pack: no card");
    {
        spec t = the_spec();
        t.n_named = 2; /* round and sharp only */
        t.named.resize(2);
        const built c = make_pack(t);
        wlp_pack q;
        CHECK(!open_bytes(q, c.f), "a pack with two named photos opens");
        s.lens = 1;
        CHECK(is(wlp_pick(q, s), c.draw[1], 0, 1), "a named photo the pack does not have: the drawing full size");
        s.kind = WLP_K_BLUR, s.blur = false;
        CHECK(is(wlp_pick(q, s), c.named[WLP_SHARP], c.draw[1], 1), "... and one it has");
    }
    CHECK(wlp_same(wlp_card{1, 2, 3}, wlp_card{1, 2, 3}) && !wlp_same(wlp_card{1, 2, 3}, wlp_card{1, 2, 4}) &&
              !wlp_same(wlp_card{1, 2, 3}, wlp_card{1, 0, 3}),
          "wlp_same");

    /* the reads: the card's two pictures at their offsets */
    std::vector<uint8_t> big(WLP_BLOB), corner(WLP_BLOB, 0xAA);
    int reads = 0;
    auto rd = [&](void *dst, size_t n, uint64_t off) {
        reads++;
        if (off + n > b.f.size())
            return false;
        memcpy(dst, &b.f[(size_t)off], n);
        return true;
    };
    s = wlp_shot{};
    s.kind = WLP_K_LENS, s.lens = 3;
    wlp_card c = wlp_pick(p, s);
    CHECK(wlp_read_card(rd, c, big.data(), corner.data()) && reads == 2 && big == ramp(13) && corner == ramp(23),
          "a card's photo and drawing read");
    s.lens = 2, reads = 0;
    std::fill(corner.begin(), corner.end(), 0xAA);
    c = wlp_pick(p, s);
    CHECK(wlp_read_card(rd, c, big.data(), corner.data()) && reads == 1 && big == ramp(22) && corner[0] == 0xAA,
          "a drawing alone: one read, the corner's room untouched");
    reads = 0;
    CHECK(!wlp_read_card(rd, wlp_card{}, big.data(), corner.data()) && reads == 0, "no card: no read");
    auto bad = [](void *, size_t, uint64_t) { return false; };
    CHECK(!wlp_read_card(bad, wlp_pick(p, s), big.data(), corner.data()), "a read that fails: no card");
}

static void test_bc1(void)
{
    uint8_t px[16][3];
    auto eq = [&](int j, int r, int g, int b) { return px[j][0] == r && px[j][1] == g && px[j][2] == b; };
    /* A: red over blue, four colours; indices 0 1 2 3 along each row */
    const uint8_t a[8] = {0x00, 0xF8, 0x1F, 0x00, 0xE4, 0xE4, 0xE4, 0xE4};
    wlp_bc1_block(a, px);
    bool ok = true;
    for (int y = 0; y < 4; y++)
        ok = ok && eq(4 * y, 255, 0, 0) && eq(4 * y + 1, 0, 0, 255) && eq(4 * y + 2, 170, 0, 85) && eq(4 * y + 3, 85, 0, 170);
    CHECK(ok, "A: c0 > c1, 2/3 and 1/3 (%d %d %d / %d %d %d)", px[2][0], px[2][1], px[2][2], px[3][0], px[3][1], px[3][2]);
    /* B: blue below green, three colours and black */
    const uint8_t bb[8] = {0x1F, 0x00, 0xE0, 0x07, 0xE4, 0xE4, 0xE4, 0xE4};
    wlp_bc1_block(bb, px);
    CHECK(eq(0, 0, 0, 255) && eq(1, 0, 255, 0) && eq(2, 0, 127, 127) && eq(3, 0, 0, 0) && eq(15, 0, 0, 0),
          "B: c0 < c1, the half way and black (%d %d %d)", px[2][0], px[2][1], px[2][2]);
    /* C: one grey (c0 == c1): three-colour mode, index 3 black */
    const uint8_t c[8] = {0xEF, 0x7B, 0xEF, 0x7B, 0x00, 0x00, 0xAA, 0xFF};
    wlp_bc1_block(c, px);
    CHECK(eq(0, 123, 125, 123) && eq(7, 123, 125, 123) && eq(8, 123, 125, 123) && eq(11, 123, 125, 123) &&
              eq(12, 0, 0, 0) && eq(15, 0, 0, 0),
          "C: c0 == c1 (%d %d %d at 8)", px[8][0], px[8][1], px[8][2]);
    /* D: white over black, each row 3 2 1 0 */
    const uint8_t d[8] = {0xFF, 0xFF, 0x00, 0x00, 0x1B, 0x1B, 0x1B, 0x1B};
    wlp_bc1_block(d, px);
    ok = true;
    for (int y = 0; y < 4; y++)
        ok = ok && eq(4 * y, 85, 85, 85) && eq(4 * y + 1, 170, 170, 170) && eq(4 * y + 2, 0, 0, 0) && eq(4 * y + 3, 255, 255, 255);
    CHECK(ok, "D: white / black, the indices' order within a row");
    /* a whole made-up picture: every texel its block's colour */
    const std::vector<uint8_t> r = ramp(5);
    std::vector<uint8_t> rgb(WLP_TMP_BYTES);
    std::vector<uint16_t> cv((size_t)WLP_W * WLP_H * 4u);
    wlp_decode_rgb(r.data(), rgb.data());
    wlp_decode(r.data(), cv.data());
    int bad = 0;
    for (uint32_t y = 0; y < WLP_H; y++)
        for (uint32_t x = 0; x < WLP_W; x++)
        {
            uint8_t k[3];
            rgb_of(ramp_565(5, x / 4u, y / 4u), k);
            const uint8_t *q = &rgb[3u * ((size_t)y * WLP_W + x)];
            const uint16_t *t = &cv[4u * ((size_t)y * WLP_W + x)];
            if (memcmp(q, k, 3) || t[0] != k[0] * 257u || t[1] != k[1] * 257u || t[2] != k[2] * 257u || t[3] != 65535u)
                bad++;
        }
    CHECK(bad == 0, "a whole picture, RGB and canvas: %d texels wrong", bad);
}

static const uint16_t *tx(const std::vector<uint16_t> &cv, uint32_t x, uint32_t y)
{
    return &cv[4u * ((size_t)y * WLP_W + x)];
}
static bool is_rgb(const uint16_t *t, int r, int g, int b)
{
    return t[0] == r * 257 && t[1] == g * 257 && t[2] == b * 257 && t[3] == 65535;
}
static bool is_pink(const uint16_t *t)
{
    return is_rgb(t, 0xF0, 0x7C, 0xA6);
}

static void test_compose(void)
{
    const std::vector<uint8_t> big = ramp(7), red_blue = halves(0xF800, 0x001F), grey = halves(0x7BEF, 0x7BEF);
    std::vector<uint8_t> tmp(WLP_TMP_BYTES);
    std::vector<uint16_t> cv((size_t)WLP_W * WLP_H * 4u, 0x1234);
    auto big_at = [&](uint32_t x, uint32_t y, uint32_t div) { /* the picture's texel, the strip's a third of it */
        uint8_t k[3];
        rgb_of(ramp_565(7, x / 4u, y / 4u), k);
        const uint16_t *t = tx(cv, x, y);
        return (uint32_t)t[0] == k[0] * 257u / div && (uint32_t)t[1] == k[1] * 257u / div &&
               (uint32_t)t[2] == k[2] * 257u / div && t[3] == 65535u;
    };
    /* a photo, no caption, no corner */
    wlp_compose(cv.data(), big.data(), nullptr, false, tmp.data());
    int opaque = 0;
    for (size_t i = 0; i < (size_t)WLP_W * WLP_H; i++)
        opaque += cv[4u * i + 3u] == 65535u;
    CHECK(opaque == (int)(WLP_W * WLP_H), "the card is opaque: %d of %u", opaque, WLP_W * WLP_H);
    CHECK(is_pink(tx(cv, 0, 0)) && is_pink(tx(cv, 1, 200)) && is_pink(tx(cv, WLP_W - 1, WLP_H - 1)) &&
              is_pink(tx(cv, 300, WLP_H - 2)) && is_pink(tx(cv, 200, 1)) && is_pink(tx(cv, WLP_W - 2, 100)),
          "the frame: 2 px of pink at every edge");
    CHECK(big_at(2, 200, 1) && big_at(200, 2, 1) && big_at(WLP_W - 3, 100, 1) && big_at(300, WLP_H - 3, 1),
          "the frame is 2 px: the picture right inside it");
    CHECK(big_at(100, 10, 1) && big_at(400, 300, 1) && big_at(WLP_W - 10, WLP_H - 10, 1),
          "no caption, no corner: the picture everywhere inside");

    /* with a caption and a corner */
    wlp_compose(cv.data(), big.data(), red_blue.data(), true, tmp.data());
    CHECK(big_at(100, 10, 3) && big_at(300, WLP_CAP_H - 1, 3), "the caption's strip a third as bright");
    CHECK(big_at(100, WLP_CAP_H, 1) && big_at(300, 200, 1), "below the strip: the picture");
    const uint32_t x0 = WLP_W - WLP_CW, y0 = WLP_H - WLP_CH;
    CHECK(x0 == 308 && y0 == 231 && WLP_CW == 204 && WLP_CH == 153, "the corner: 204 x 153 at (308, 231), as the PC's 2/5");
    CHECK(big_at(x0 - 1, 300, 1) && big_at(400, y0 - 1, 1), "the picture up to the corner");
    CHECK(is_pink(tx(cv, x0, 300)) && is_pink(tx(cv, x0 + 1, 300)) && is_pink(tx(cv, 400, y0)) &&
              is_pink(tx(cv, 400, y0 + 1)),
          "the corner's own 2 px frame");
    CHECK(is_rgb(tx(cv, x0 + 2, y0 + 2), 255, 0, 0) && is_rgb(tx(cv, x0 + 90, y0 + 70), 255, 0, 0) &&
              is_rgb(tx(cv, x0 + 110, y0 + 70), 0, 0, 255) && is_rgb(tx(cv, WLP_W - 3, WLP_H - 3), 0, 0, 255),
          "the drawing made small: its left part red, its right blue");
    {
        /* the small one's column 103 lies over the drawing's columns 258 .. 261, two of each colour: their mean */
        const uint16_t *m = tx(cv, x0 + 103u, y0 + 70);
        CHECK(is_rgb(m, 128, 0, 128), "the mean at the seam: %u %u %u", (unsigned)m[0] / 257u, (unsigned)m[1] / 257u,
              (unsigned)m[2] / 257u);
        CHECK(is_rgb(tx(cv, x0 + 102u, y0 + 70), 255, 0, 0) && is_rgb(tx(cv, x0 + 104u, y0 + 70), 0, 0, 255),
              "either side of it: one colour");
    }
    wlp_compose(cv.data(), big.data(), grey.data(), false, tmp.data());
    int grey_ok = 0;
    for (uint32_t y = y0 + 2; y < WLP_H - 2; y++)
        for (uint32_t x = x0 + 2; x < WLP_W - 2; x++)
            grey_ok += is_rgb(tx(cv, x, y), 123, 125, 123);
    CHECK(grey_ok == (int)((WLP_CW - 4) * (WLP_CH - 4)), "a drawing of one grey stays that grey, small: %d", grey_ok);
    CHECK(big_at(100, 10, 1), "no caption: no strip");

    /* the caption */
    auto w10 = [](const char *s) { return 10.f * (float)strlen(s); };
    char out[64];
    wlp_caption(out, sizeof(out), 7, "Made-up 50", 1000.f, w10);
    CHECK(!strcmp(out, "7 Made-up 50"), "fits: as it is (%s)", out);
    wlp_caption(out, sizeof(out), 13, "A made-up lens of a long name", 120.f, w10);
    CHECK(!strcmp(out, "13 A made-u."), "cut to 12 letters, a '.' last (%s)", out);
    wlp_caption(out, sizeof(out), 2, "Caf\xc3\xa9 x", 1000.f, w10);
    CHECK(!strcmp(out, "2 Caf   x"), "not ASCII: spaces (%s)", out);
    wlp_caption(out, sizeof(out), 112, nullptr, 1000.f, w10);
    CHECK(!strcmp(out, "112 "), "no name: the number (%s)", out);
    wlp_caption(out, sizeof(out), 5, "Wide", 10.f, w10);
    CHECK(!strcmp(out, "5 W."), "never cut below a letter and its '.' (%s)", out);
}

int main()
{
    test_header();
    test_lookups();
    test_bc1();
    test_compose();
    printf("wlp_test: %d checks, %d failed\n", g_checks, g_failed);
    if (g_failed)
        return 1;
    printf("wlp_test: PASS\n");
    return 0;
}
