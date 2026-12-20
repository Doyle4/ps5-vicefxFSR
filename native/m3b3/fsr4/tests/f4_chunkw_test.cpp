// fx-crash 3 (12-18): f4_chunkw.h writes the same bytes as one buffer written once - the flicker dump (fsr4_f4.inc
// f4_flk_dump) moved from a 201 KiB static buffer to 4 KiB chunks on the worker's stack. Checks: random line sets
// (lengths 0..4095, many near the chunk's edge), a full 512-line dump in f4_flk_dump's own format, and a write that
// fails (the rest dropped, nothing past it).
#include "../f4_chunkw.h"
#include <algorithm>
#include <fcntl.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <vector>

static int g_checks = 0, g_failed = 0;
static void check(bool ok, const char *what, long long a = 0, long long b = 0)
{
    g_checks++;
    if (!ok)
    {
        g_failed++;
        fprintf(stderr, "FAIL %s (%lld vs %lld)\n", what, a, b);
    }
}
static std::string read_all(const char *path)
{
    std::string s;
    FILE *f = fopen(path, "rb");
    if (!f)
        return s;
    char b[65536];
    size_t n;
    while ((n = fread(b, 1, sizeof(b), f)) > 0)
        s.append(b, n);
    fclose(f);
    return s;
}
static uint64_t g_rng = 0x9e3779b97f4a7c15ull;
static uint32_t rnd(uint32_t n)
{
    g_rng ^= g_rng << 13;
    g_rng ^= g_rng >> 7;
    g_rng ^= g_rng << 17;
    return (uint32_t)(g_rng % n);
}
// lines through f4cw_put ("%s"), and the same lines concatenated: equal files
static void one_set(const char *path, const std::vector<std::string> &lines, const char *what)
{
    const int fd = open(path, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    f4_chunkw w = {};
    w.fd = fd;
    std::string want;
    for (const auto &l : lines)
    {
        f4cw_put(&w, "%s", l.c_str());
        want += l;
    }
    f4cw_flush(&w);
    close(fd);
    const std::string got = read_all(path);
    check(got == want, what, (long long)got.size(), (long long)want.size());
    check(w.total == (long long)want.size() && !w.failed, "total bytes", w.total, (long long)want.size());
}
int main(int argc, char **argv)
{
    const char *dir = argc > 1 ? argv[1] : "/tmp";
    char path[512];
    snprintf(path, sizeof(path), "%s/f4_chunkw_test.out", dir);
    // 1. random line sets: lengths anywhere below the chunk, and clustered at its edges
    for (int set = 0; set < 300; set++)
    {
        std::vector<std::string> lines;
        const int nl = 1 + (int)rnd(400);
        for (int i = 0; i < nl; i++)
        {
            uint32_t len;
            switch (rnd(4))
            {
            case 0: len = rnd(F4_CHUNKW_BYTES); break;              // anything that fits a chunk
            case 1: len = F4_CHUNKW_BYTES - 1u - rnd(8); break;     // the chunk's edge
            case 2: len = rnd(64); break;                            // short
            default: len = 200u + rnd(300); break;                   // a dump line's size
            }
            std::string l(len, ' ');
            for (auto &ch : l)
                ch = (char)(33 + rnd(90));
            if (len)
                l.back() = '\n';
            lines.push_back(l);
        }
        one_set(path, lines, "random set");
    }
    // 2. exact fills: pieces summing to exactly one chunk minus one, then one more byte
    {
        std::vector<std::string> lines = {std::string(F4_CHUNKW_BYTES - 2u, 'a'), "b", "c", std::string(10, 'd')};
        one_set(path, lines, "exact fill");
    }
    // 3. a full dump in f4_flk_dump's format (the header, 512 lines of 28 numbers)
    {
        const int fd = open(path, O_WRONLY | O_CREAT | O_TRUNC, 0644);
        f4_chunkw w = {};
        w.fd = fd;
        static char big[512u * 400u + 1024u]; // the old static buffer, as it was
        size_t n = 0;
        const char *hdr = "# flk: seq | gpu: ok in_mean in_lg taa_mean taa_lg ours_prev_mean ours_prev_lg ev_before "
                          "ev_after in_w pre_g pre_q pre pre_n | cpu: seq call tsc_us flags reads r0 r1 r2 r3 A lock "
                          "strk_raw strk_out strk_rel\n";
        f4cw_put(&w, "%s", hdr);
        n += (size_t)snprintf(big + n, sizeof(big) - n, "%s", hdr);
        for (uint32_t k = 0; k < 512u && n + 440u < sizeof(big); k++)
        {
            float g[15];
            for (auto &x : g)
                x = (float)((double)rnd(2000000) / 997.0 - 1000.0);
            const uint32_t gs = rnd(4000000), seq = 4000u + k, flags = rnd(8), reads = rnd(100000), lock = rnd(2);
            const unsigned long long call = rnd(1u << 30), us = (unsigned long long)k * 36137ull;
            const float r[4] = {g[1] * 0.5f, g[2], g[3], g[4]}, A = g[5], fs[3] = {g[6], g[7], g[8]};
#define F4_FLK_LINE                                                                                                    \
    "%u | %u %.6g %.5f %.6g %.5f %.6g %.5f %.6g %.6g %.1f %.5f %.4f %.5f %.0f | %u %llu %llu %u %u %.6g %.6g %.6g %.6g "  \
    "%.6g %u %.6g %.6g %.4f\n",                                                                                        \
        gs, g[10] == 1.0f ? 1u : 0u, (double)g[1], (double)g[2], (double)g[3], (double)g[4], (double)g[5],             \
        (double)g[6], (double)g[7], (double)g[8], (double)g[9], (double)g[11], (double)g[12], (double)g[13],           \
        (double)g[14], seq, call, us, flags, reads, (double)r[0], (double)r[1], (double)r[2], (double)r[3], (double)A, \
        lock, (double)fs[0], (double)fs[1], (double)fs[2]
            f4cw_put(&w, F4_FLK_LINE);
            n += (size_t)snprintf(big + n, sizeof(big) - n, F4_FLK_LINE);
        }
        f4cw_flush(&w);
        close(fd);
        const std::string got = read_all(path);
        check(got.size() == n && memcmp(got.data(), big, n) == 0, "512-line dump = the old static buffer",
              (long long)got.size(), (long long)n);
        check(std::count(got.begin(), got.end(), '\n') == 513, "513 lines", (long long)std::count(got.begin(), got.end(), '\n'), 513);
        check(w.total == (long long)n, "dump total", w.total, (long long)n);
    }
    // 4. a failed write (a closed descriptor): marked, the rest dropped, no crash
    {
        f4_chunkw w = {};
        w.fd = -1;
        for (int i = 0; i < 50; i++)
            f4cw_put(&w, "line %d of a dump nobody reads, padded %0200d\n", i, i);
        f4cw_flush(&w);
        check(w.failed && w.total == 0 && w.n == 0, "failed write", w.total, 0);
    }
    unlink(path);
    printf("f4_chunkw_test: %d checks, %d failed\n", g_checks, g_failed);
    return g_failed ? 1 : 0;
}
