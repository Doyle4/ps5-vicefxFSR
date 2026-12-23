/* Host test of the menu's Language row (native/m3b3/menu_lang.h, the text half of menu_draw.h, lang/zh-Hans.bin):
 *   - English: no text, width or picture changes, before CHINESE was picked and after it is left again;
 *   - the shipped pack loads; words whatever their case, patterns, a slot's own word, texts it does not know;
 *   - every character of every translation has a glyph at the sizes the menu draws it, on the line it belongs to;
 *   - every translated help: two lines at most, each within the 848 px the help has;
 *   - md_fit cuts between characters; the main page and the stats bar drawn in Chinese;
 *   - a cut, changed or hostile file is refused, never read past its end (ASan), and gives its memory back.
 *   bash native/m3b3/tests/run_lang_test.sh */
#include <fcntl.h>
#include <stdio.h>
#include <string>
#include <vector>

#include "../menu_draw.h"

static int g_fail = 0;
static long g_checks = 0;
#define CHECK(c, ...)                                                                                                  \
    do                                                                                                                 \
    {                                                                                                                  \
        g_checks++;                                                                                                    \
        if (!(c) && g_fail++ < 40)                                                                                     \
            printf("FAIL (line %d): ", __LINE__), printf(__VA_ARGS__), printf("\n");                                   \
    } while (0)

static std::vector<uint8_t> g_file;
static const char *open_bytes(const std::vector<uint8_t> &b, lang_pack &p)
{
    char name[] = "/tmp/lang_testXXXXXX";
    const int fd = mkstemp(name);
    unlink(name);
    if (fd < 0 || write(fd, b.data(), b.size()) != (ssize_t)b.size() || lseek(fd, 0, SEEK_SET) != 0)
        exit(2);
    const char *const bad = lang_read(fd, p);
    close(fd);
    return bad;
}
static void drop(lang_pack &p)
{
    for (const uint8_t *&b : p.bits)
        free((void *)b), b = nullptr;
    free((void *)p.h);
    p = lang_pack{};
}
static std::string tr(const char *s)
{
    char b[LANG_LINE];
    const char *const t = md_tr(s, b, sizeof(b));
    return std::string(t, strcspn(t, "\n"));
}
static void lang(bool on)
{
    __atomic_store_n(&g_lang_on, on ? 1 : 0, __ATOMIC_RELEASE);
}

alignas(64) static uint16_t g_cv[(size_t)MD_W * MD_H * 4u], g_cv2[(size_t)MD_W * MD_H * 4u];
static md_view main_view(int sel)
{
    static const char *const names[] = {"AUTO"};
    md_state s = {};
    s.npresets = 1, s.preset_names[0] = names[0], s.preset_help = "", s.save_help = "";
    s.v[IT_LANG] = 1;
    md_build_pages(s);
    md_view v = {};
    v.page = 0, v.sel = sel, v.real_fps = 120, v.gen_fps = 240, v.hdr = true;
    return v;
}

static void test_row()
{
    main_view(0);
    const int r = md_row_of(0, IT_LANG);
    CHECK(r == g_md_rcount[0] - 1, "Language is the main page's last row (%d of %d)", r, g_md_rcount[0]);
    CHECK(MD_IT[IT_LANG].nvals == 2 && !strcmp(MD_IT[IT_LANG].vals[0], "ENGLISH"), "ENGLISH is the first value");
    md_state s = {};
    s.v[IT_LANG] = 1;
    g_lang_bad = 1;
    md_build_pages(s);
    CHECK(g_md_rows[0][r].help == MD_LANG_HELP[1], "a missing file: the row says so");
    s.v[IT_LANG] = 0;
    md_build_pages(s);
    CHECK(g_md_rows[0][r].help == MD_LANG_HELP[0], "ENGLISH: the plain help");
    g_lang_bad = 0;
}

static void test_words()
{
    static const char *const same[] = {"FSR3", "WINDY NATURAL 1.0", "", "ALPHA 50", "120", "°C"};
    static const char *const en[] = {"Preset", "Mode", "40 REAL", "Colour, 3 of 38. Cross: OFF (and back to this film)."};
    lang(false);
    for (const char *s : en)
    {
        char b[LANG_LINE];
        CHECK(md_tr(s, b, sizeof(b)) == s && md_tr_help(s) == s, "English: \"%s\" is itself", s);
    }
    int px = 0;
    CHECK(!lang_glyph(42, 0x4e2d, &px), "English: no glyph of the pack");
    lang(true);
    for (const char *s : same)
        CHECK(tr(s) == s, "\"%s\" stays (\"%s\")", s, tr(s).c_str());
    CHECK(tr("Preset") == "预设" && tr("PRESET") == "预设" && tr("preset\nnext line") == "预设", "Preset, in any case, one line");
    CHECK(tr("40 REAL") == "40 真实" && tr("-- GEN") == "-- 生成", "the chips");
    CHECK(tr("x REAL") == "x REAL", "digits only");
    CHECK(tr("40 REAL  120 TOTAL") == "40 真实帧  120 总帧率", "two slots: \"%s\"", tr("40 REAL  120 TOTAL").c_str());
    CHECK(tr("Natural, Alpha, 1 of 6.") == "Natural, Alpha，1 / 6。", "a name with a comma: \"%s\"", tr("Natural, Alpha, 1 of 6.").c_str());
    CHECK(tr("VI-PATCH · CAMERA") == "VI-PATCH · 相机", "a slot's own word: \"%s\"", tr("VI-PATCH · CAMERA").c_str());
    const std::string big(LANG_LINE - 1, 'W');
    CHECK(tr((big + ", 1 of 6.").c_str()) == big + ", 1 of 6.", "a line too long for the buffer stays English");
    const std::string near = std::string(LANG_LINE - 20, 'W') + ", 1 of 6.";
    CHECK(tr(near.c_str()).size() < LANG_LINE, "a line near the buffer's end");
    char small[8];
    const char *const six = "Natural, 1 of 6.";
    CHECK(md_tr(six, small, sizeof(small)) == six, "a buffer too small: English");
    const std::string h = md_tr_help(MD_LANG_HELP[0]);
    CHECK(h.find('\n') != std::string::npos && h != MD_LANG_HELP[0], "a row's two help lines are one text");
}

static void test_glyphs()
{
    lang(true);
    static const int fonts[] = {MF_SUB, MF_STAT, MF_ROW, MF_ROWB, MF_PILL, MF_HELP, MF_FOOT};
    long chars = 0;
    for (uint32_t i = 0; i < g_lang.h->nindex + g_lang.h->npat; i++)
    {
        const char *const t = g_lang.text + (i < g_lang.h->nindex ? g_lang.index[i].text : g_lang.pat[i - g_lang.h->nindex].to);
        for (const char *s = t; *s;)
        {
            const uint32_t cp = md_utf8(s);
            if (cp == '\n' || cp == '{' || cp == '}')
                continue;
            chars++;
            for (const int f : fonts)
            {
                float dy = 0.f;
                const mf_glyph *const g = md_glyph_any(f, cp, &dy);
                CHECK(g != nullptr, "U+%04X has no glyph in font %d (\"%s\")", cp, f, t);
                if (!g || cp < 0x3400)
                    continue;
                const float px = (float)g_mf_fonts[f].px, top = (float)g->yoff + dy, bottom = top + (float)g->h;
                CHECK(g->adv > 0.5f * px && g->adv < 1.3f * px, "U+%04X in font %d: %.1f px wide", cp, f, (double)g->adv);
                CHECK(top > -0.2f * px && bottom < 1.25f * px, "U+%04X in font %d: rows %.1f .. %.1f of %.0f", cp, f,
                      (double)top, (double)bottom, (double)px);
            }
        }
    }
    CHECK(chars > 9000, "%ld characters looked at", chars);
}

static void test_helps()
{
    lang(true);
    float widest = 0.f;
    int n = 0;
    for (uint32_t i = 0; i < g_lang.h->nindex; i++)
    {
        const char *t = g_lang.text + g_lang.index[i].text;
        int lines = 0;
        for (const char *s = t; *s; lines++)
        {
            const float w = md_line_w(MF_HELP, s, 0.f);
            widest = w > widest ? w : widest;
            CHECK(w <= (float)(MD_W - 2 * MD_L), "%.1f px: \"%s\"", (double)w, t);
            s += strcspn(s, "\n");
            s += *s == '\n';
        }
        n += lines == 2;
        CHECK(lines <= 2, "%d lines: \"%s\"", lines, t);
    }
    printf("widest line %.1f px of %d, %d texts of two lines\n", (double)widest, MD_W - 2 * MD_L, n);
}

static void test_fit()
{
    lang(true);
    char out[128];
    const char *const s = "Story Mode Weather Fix";
    CHECK(md_fit(MF_ROW, s, 2000.f, out, sizeof(out)) == s, "it fits: the text itself");
    const std::string cut = md_fit(MF_ROW, s, 200.f, out, sizeof(out));
    CHECK(cut.size() > 3 && cut.substr(cut.size() - 3) == "..." && (cut.size() - 3) % 3 == 0, "cut between characters: \"%s\"", cut.c_str());
    CHECK(tr(s).compare(0, cut.size() - 3, cut, 0, cut.size() - 3) == 0, "the start of the translation");
    CHECK(md_text_w(MF_ROW, cut.c_str(), 0.f) <= 200.f, "within its width");
}

static void test_pictures()
{
    const md_view v = main_view(1);
    lang(false);
    memset(g_cv, 0, sizeof(g_cv));
    md_render(g_cv, v);
    lang(true);
    memset(g_cv2, 0, sizeof(g_cv2));
    md_render(g_cv2, v);
    long differ = 0;
    for (size_t i = 0; i < sizeof(g_cv) / sizeof(g_cv[0]); i += 4)
        differ += memcmp(g_cv + i, g_cv2 + i, 8) != 0;
    CHECK(differ > 5000, "the Chinese page differs in %ld texels", differ);
    lang(false);
    memset(g_cv2, 0, sizeof(g_cv2));
    md_render(g_cv2, v);
    CHECK(memcmp(g_cv, g_cv2, sizeof(g_cv)) == 0, "ENGLISH again: the same picture to the byte");
    md_stats_view st = {};
    st.real_fps = 40, st.total_fps = 120, st.cpu_c = 63, st.cpu_pct = 47, st.gpu_c = 71, st.gpu_mhz = 2230, st.fan_pct = 38,
    st.power_w = 212, st.rows = true, st.note1 = "FRAME GEN ON", st.note2 = "40 REAL  120 TOTAL";
    lang(true);
    const int rows = md_render_bar(g_cv, st);
    CHECK(rows >= 1 && rows <= 3, "the bar in Chinese: %d rows", rows);
    md_render_stats(g_cv, st);
}

static void test_damage()
{
    lang_pack p = {};
    CHECK(!open_bytes(g_file, p), "the file as it is");
    drop(p);
    const lang_head *const h = (const lang_head *)g_file.data();
    const size_t cuts[] = {0, 1, 63, 64, 65, 1000, h->o_text, h->o_bits, h->o_bits + 1u, h->o_bits + LANG_PIECE, g_file.size() - 1};
    for (const size_t n : cuts)
    {
        const std::vector<uint8_t> b(g_file.begin(), g_file.begin() + (long)n);
        CHECK(open_bytes(b, p) != nullptr && !p.h, "cut at %zu", n);
    }
    unsigned r = 12345;
    const auto rnd = [&r]() { return r = r * 1103515245u + 12345u, (r >> 8) & 0xffffffu; };
    for (int k = 0; k < 60; k++) /* a changed byte: the checksum */
    {
        std::vector<uint8_t> b = g_file;
        b[64 + rnd() % (b.size() - 64)] ^= (uint8_t)(1 + rnd() % 255);
        CHECK(open_bytes(b, p) != nullptr && !p.h, "a changed byte, try %d", k);
    }
    /* a wrong table with a right checksum: whatever loads can be looked up and drawn from end to end */
    long loaded = 0;
    for (int k = 0; k < 250; k++)
    {
        std::vector<uint8_t> b = g_file;
        lang_head *const q = (lang_head *)b.data();
        for (unsigned c = 0; c <= rnd() % 3; c++)
        {
            const uint32_t v = rnd() % 4 == 0 ? 0xffffffffu - rnd() % 64 : rnd() % 3 ? rnd() % 2000000 : rnd() % 64;
            const size_t at = k % 2 ? 16 + 4 * (rnd() % 12) : q->o_glyphs + 4 * (rnd() % 14000);
            if (at + 4 <= b.size())
                memcpy(&b[at], &v, 4);
        }
        q->sum = lang_sum(2166136261u, b.data() + 64, b.size() - 64);
        lang(false);
        lang_pack x = {};
        if (open_bytes(b, x))
            continue;
        loaded++;
        const lang_pack keep = g_lang;
        g_lang = x;
        lang(true);
        static uint16_t line[1024 * 128 * 4];
        g_md_cw = 1024, g_md_ch = 128;
        for (const char *s : {"Preset", "Sharpness", "40 REAL  120 TOTAL", "Lens 3: x", "HAIL"})
            for (const int f : {MF_ROW, MF_STAT, MF_PILL})
                md_text(line, f, 4.f, 10.f, s, MD_WHITE, 0.f);
        lang(false);
        g_lang = keep;
        drop(x);
    }
    CHECK(loaded > 0, "some wrong tables load and are drawn (%ld)", loaded);
}

int main(int argc, char **argv)
{
    const int fd = open(argc > 1 ? argv[1] : "lang/zh-Hans.bin", O_RDONLY);
    if (fd < 0)
        return puts("no language pack"), 2;
    uint8_t b[65536];
    for (ssize_t n; (n = read(fd, b, sizeof(b))) > 0;)
        g_file.insert(g_file.end(), b, b + n);
    test_row();
    lseek(fd, 0, SEEK_SET);
    const char *const bad = lang_read(fd, g_lang);
    close(fd);
    if (bad)
        return printf("the shipped pack: %s\n", bad), 1;
    printf("the shipped pack: %zu bytes, %u texts, %u patterns, %u glyphs\n", g_file.size(), g_lang.h->nindex,
           g_lang.h->npat, g_lang.h->nglyphs);
    test_words();
    test_glyphs();
    test_helps();
    test_fit();
    test_pictures();
    test_damage();
    drop(g_lang);
    printf("lang_test: %s (%ld checks, %d failed)\n", g_fail ? "FAIL" : "PASS", g_checks, g_fail);
    return g_fail != 0;
}
