/* d2s_test.c - host check: translate each <dir>/dxbc/N.dxbc with dxbc2spv and compare with <dir>/new/N.rb.spv (vkd3d-compiler's
 * output with the bindings renumbered by register name, rebind.py). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "dxbc2spv.h"

static void *slurp(const char *p, size_t *n)
{
    FILE *f = fopen(p, "rb");
    if (!f) return NULL;
    fseek(f, 0, SEEK_END); *n = (size_t)ftell(f); fseek(f, 0, SEEK_SET);
    void *b = malloc(*n); if (fread(b, 1, *n, f) != *n) { free(b); b = NULL; }
    fclose(f); return b;
}

int main(int argc, char **argv)
{
    const char *dir = argc > 1 ? argv[1] : ".";
    static const int ids[] = {255, 256, 280, 281, 282, 283, 284, 285, 286, 287, 288, 289, 290, 291, 292, 293, 294, 295,
                              296, 297, 298, 299, 300, 301, 302};
    int same = 0, diff = 0, fail = 0;
    for (size_t i = 0; i < sizeof(ids) / sizeof(ids[0]); ++i)
    {
        char p[1024]; size_t n = 0, m = 0, sn = 0; void *spv = NULL; char *msg = NULL;
        snprintf(p, sizeof(p), "%s/dxbc/%d.dxbc", dir, ids[i]);
        void *d = slurp(p, &n);
        snprintf(p, sizeof(p), "%s/new/%d.rb.spv", dir, ids[i]);
        void *ref = slurp(p, &m);
        if (!d || !ref) { printf("%d: missing input\n", ids[i]); ++fail; continue; }
        const int rc = dxbc2spv(d, n, &spv, &sn, &msg);
        if (rc < 0) { printf("%d: rc %d %s\n", ids[i], rc, msg ? msg : ""); ++fail; }
        else if (sn == m && !memcmp(spv, ref, m)) ++same;
        else { printf("%d: differs (%zu vs %zu bytes)\n", ids[i], sn, m); ++diff;
               snprintf(p, sizeof(p), "%s/new/%d.d2s.spv", dir, ids[i]); FILE *f = fopen(p, "wb"); fwrite(spv, 1, sn, f); fclose(f); }
        if (spv) dxbc2spv_free(spv);
        if (msg) dxbc2spv_free_messages(msg);
        free(d); free(ref);
    }
    printf("dxbc2spv: %d byte-identical, %d differ, %d failed\n", same, diff, fail);
    return fail ? 1 : 0;
}
