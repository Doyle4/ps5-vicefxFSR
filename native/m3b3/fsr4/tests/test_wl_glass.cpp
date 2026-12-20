/* wl_glass.h against the PC's own tables: g++ -O2 -Wall -Wextra test_wl_glass.cpp -o t && ./t <windylens.wld> <ref.bin>
 * ref.bin: every lens at five settings, 128 x 131 x 4 halves each, from the PC's glass.rs (75 MB, not in the pack).
 * Without it: the checksum alone (12-17: no half of 37 560 320 differed, glibc g++ and clang++; another libm's powf may
 * move a half by one step and so the checksum). */
#include "wl_glass.h"
#include <stdio.h>
#include <stdlib.h>
static const struct { uint32_t amount; float stop; uint32_t w, h; float squeeze; } SET[5] = {
    {100, 0.f, 3840, 2160, 1.f}, {100, 2.8f, 3840, 2160, 2.f}, {200, 0.f, 2560, 1440, 1.f}, {50, 1.4f, 1920, 1080, 1.33f}, {100, 0.f, 3440, 1440, 1.f}};
static uint8_t *load(const char *p, uint64_t *n)
{
    FILE *f = fopen(p, "rb");
    if (!f) return nullptr;
    fseek(f, 0, SEEK_END), *n = (uint64_t)ftell(f), rewind(f);
    uint8_t *b = (uint8_t *)malloc(*n);
    if (fread(b, 1, *n, f) != *n) exit(2);
    fclose(f);
    return b;
}
int main(int ac, char **av)
{
    uint64_t n = 0, rn = 0;
    const uint8_t *b = ac > 1 ? load(av[1], &n) : nullptr, *r = ac > 2 ? load(av[2], &rn) : nullptr;
    wlg_file f;
    if (!wlg_open(f, b, n)) return printf("not the lens file\n"), 1;
    static uint32_t t[WLG_WORDS];
    if (wlg_open(f, b, n - 1) || !wlg_open(f, b, n)) return printf("a short file was taken\n"), 1;
    uint64_t off = 0, diff = 0, all = 0, h = 1469598103934665603ull;
    int worst = 0;
    for (uint32_t l = 1; l <= f.lenses; l++)
        for (int s = 0; s < 5; s++)
        {
            if (!wlg_bake(f, l, SET[s].amount, SET[s].stop, SET[s].w, SET[s].h, t, SET[s].squeeze)) return printf("no lens %u\n", l), 1;
            const uint8_t *q = (const uint8_t *)t;
            for (uint32_t i = 0; i < WLG_BYTES; i++) h = (h ^ q[i]) * 1099511628211ull;
            for (uint32_t i = 0; r && i < WLG_BYTES / 2; i++, off += 2, all++)
            {
                uint16_t a, c;
                memcpy(&a, q + 2 * i, 2), memcpy(&c, r + off, 2);
                const int d = abs((int)a - (int)c);
                diff += d != 0, worst = d > worst ? d : worst;
            }
        }
    char name[41];
    wlg_name(f, 43, name);
    printf("%u lenses, %u maps, lens 43 = %s, fnv %016llx\n", f.lenses, f.maps, name, (unsigned long long)h);
    if (r) printf("%llu halves, %llu differ, by %d step(s) at most\n", (unsigned long long)all, (unsigned long long)diff, worst);
    if (!r) printf("the PC's checksum: %s\n", h == 0x386f56afd6b88ad2ull ? "the same" : "NOT the same (see the header)");
    return r && (worst > 1 || off != rn);
}
