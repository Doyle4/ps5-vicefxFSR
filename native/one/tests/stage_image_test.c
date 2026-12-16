/* Host test of stage_image.h (VI-Patch step 2, ps5-fsr4-lite THIET-KE-VIPATCH-STEP2.md 2.6 and 6) with the REAL
 * committed blobs (m2r/reghook_blob.h, m3b2/threadblob_blob.h): the launch hook at +0 with hook2 at REG_HOOK2_OFF
 * 0xC80, the module loader at +0x1000 with its thread entry at +0x400, the image within STG_IMG_MAX; each blob's
 * placeholder patched where it occurs (the launch hook's twice, the loader's once) to the right address and no other
 * byte changed; the sum equal to the stage's sum of the written file, read back in pieces as the stage reads it. The
 * run script then checks the file a second, independent way (Python: the image rebuilt from the blob headers, and its
 * fnv1a-64). Also every refusal of stg_img_build.
 *   bash native/one/tests/run_stage_image_test.sh */
#define _GNU_SOURCE
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "../../m2r/reg_shared.h"
#include "../../m2r/reghook_blob.h"
#include "../../m3b2/alloc_shared.h"
#include "../../m3b2/threadblob_blob.h"
#include "../stage_image.h"

static int g_fail, g_checks;
#define CHECK(c, ...)                                                                                                   \
    do {                                                                                                                \
        g_checks++;                                                                                                     \
        if (!(c)) {                                                                                                     \
            g_fail++;                                                                                                   \
            printf("FAIL %s:%d: ", __FILE__, __LINE__);                                                                 \
            printf(__VA_ARGS__);                                                                                        \
            printf("\n");                                                                                               \
        }                                                                                                               \
    } while (0)

#define THREAD_ENTRY_OFF 0x400u /* m3b3c.c: the loader's thread entry (threadblob.ld places it) */

static const struct stg_blob HOOK = {reghook_blob, sizeof(reghook_blob), REG_PLACEHOLDER};
static const struct stg_blob LOADER = {threadblob_blob, sizeof(threadblob_blob), A_PLACEHOLDER};

static void le64(uint64_t v, uint8_t out[8]) {
    for (int i = 0; i < 8; i++)
        out[i] = (uint8_t)(v >> (8 * i));
}
/* where v occurs in p[0, n) as 8 little-endian bytes (not overlapping), into at[]; returns the count */
static unsigned find64(const uint8_t *p, size_t n, uint64_t v, size_t *at, unsigned max) {
    uint8_t k[8];
    le64(v, k);
    unsigned c = 0;
    for (size_t i = 0; i + 8 <= n; i++)
        if (memcmp(p + i, k, 8) == 0) {
            if (c < max)
                at[c] = i;
            c++;
            i += 7;
        }
    return c;
}
/* the image's [off, off + len) is the blob with value at its placeholder places and nothing else changed */
static void check_part(const uint8_t *img, size_t off, const struct stg_blob *b, uint64_t value, const char *what) {
    size_t at[8];
    const unsigned n = find64(b->bytes, b->len, b->placeholder, at, 8);
    uint8_t v[8];
    le64(value, v);
    size_t diff = 0, ph_bad = 0;
    for (size_t i = 0; i < b->len; i++) {
        int in_ph = 0;
        for (unsigned j = 0; j < n && j < 8; j++)
            if (i >= at[j] && i < at[j] + 8) {
                in_ph = 1;
                ph_bad += img[off + i] != v[i - at[j]];
            }
        if (!in_ph && img[off + i] != b->bytes[i])
            diff++;
    }
    CHECK(n >= 1 && n <= 8 && ph_bad == 0, "%s: %u placeholders, %zu of their bytes not the address", what, n, ph_bad);
    CHECK(diff == 0, "%s: %zu bytes outside the placeholders differ from the blob", what, diff);
}
/* the stage's sum of the file: read() in pieces until image_bytes, fnv1a-64 over what it read (stage.c / the
 * prototype's loop, volatile bytes as there) */
static uint64_t stage_sum_of_file(const char *path, uint64_t image_bytes, uint64_t *got) {
    uint8_t *v = calloc(1, 0x20000);
    uint64_t off = 0, sum = UINT64_C(1469598103934665603); /* stage_proto.c's literal */
    const int fd = open(path, O_RDONLY);
    if (fd >= 0 && v) {
        while (off < image_bytes) {
            const uint64_t want = image_bytes - off < 1000 ? image_bytes - off : 1000; /* short reads, as a pipe would */
            const ssize_t n = read(fd, v + off, (size_t)want);
            if (n <= 0)
                break;
            off += (uint64_t)n;
        }
        close(fd);
        for (uint64_t i = 0; i < off; i++) {
            sum ^= (uint64_t)((volatile uint8_t *)v)[i];
            sum *= UINT64_C(1099511628211);
        }
    }
    free(v);
    *got = off;
    return sum;
}
static int is_prologue(const uint8_t *p) { /* push rbp; mov rbp, rsp */
    return p[0] == 0x55 && p[1] == 0x48 && p[2] == 0x89 && p[3] == 0xe5;
}

static void test_real_blobs(const char *dir) {
    static uint8_t img[STG_IMG_MAX];
    struct stg_img_info info;
    CHECK(reghook_blob_len == sizeof(reghook_blob) && threadblob_blob_len == sizeof(threadblob_blob), "blob lengths");
    CHECK(REG_HOOK2_OFF == 0xC80u, "REG_HOOK2_OFF is %#x", REG_HOOK2_OFF);
    CHECK(STG_IMG_HOOK_OFF == 0 && STG_IMG_LOADER_OFF == 0x1000u && STG_IMG_MAX == 0x2000u, "the image's offsets");
    size_t at[8];
    const unsigned hook_n = find64(reghook_blob, sizeof(reghook_blob), REG_PLACEHOLDER, at, 8);
    const unsigned loader_n = find64(threadblob_blob, sizeof(threadblob_blob), A_PLACEHOLDER, at, 8);
    CHECK(hook_n >= 1, "the launch hook holds its placeholder %u times", hook_n);
    CHECK(loader_n == 1, "the loader holds its placeholder %u times", loader_n);
    CHECK(find64(reghook_blob, sizeof(reghook_blob), A_PLACEHOLDER, at, 8) == 0 &&
              find64(threadblob_blob, sizeof(threadblob_blob), REG_PLACEHOLDER, at, 8) == 0,
          "neither blob holds the other's placeholder");

    static const uint64_t bases[] = {UINT64_C(0x400000), UINT64_C(0x8a8800000), UINT64_C(0x7ffd5c3a4000)};
    uint64_t sums[3];
    for (int k = 0; k < 3; k++) {
        const uint64_t base = bases[k];
        memset(img, 0x5a, sizeof(img));
        const int rc = stg_img_build(img, sizeof(img), &HOOK, &LOADER, base, &info);
        CHECK(rc == STG_IMG_OK, "base %#llx: %s", (unsigned long long)base, stg_img_error(rc));
        CHECK(info.bytes == STG_IMG_LOADER_OFF + threadblob_blob_len && info.bytes == 0x1814u && info.bytes <= STG_IMG_MAX,
              "image bytes %zu", info.bytes);
        CHECK(info.hook_patched == hook_n && info.loader_patched == 1, "patched %u / %u", info.hook_patched,
              info.loader_patched);
        check_part(img, STG_IMG_HOOK_OFF, &HOOK, base + 0xe7c6000u, "the launch hook");
        check_part(img, STG_IMG_LOADER_OFF, &LOADER, base + 0xe7c7000u, "the module loader");
        size_t gap_bad = 0;
        for (size_t i = STG_IMG_HOOK_OFF + reghook_blob_len; i < STG_IMG_LOADER_OFF; i++)
            gap_bad += img[i] != STG_IMG_FILL;
        CHECK(gap_bad == 0, "the gap between the blobs: %zu bytes not int3", gap_bad);
        CHECK(img[info.bytes] == 0x5a, "a byte past the image was written");
        /* no placeholder is left anywhere in the image */
        CHECK(find64(img, info.bytes, REG_PLACEHOLDER, at, 8) == 0 && find64(img, info.bytes, A_PLACEHOLDER, at, 8) == 0,
              "a placeholder is left in the image");
        /* the addresses are where they belong, as many times as the blobs hold placeholders */
        CHECK(find64(img, STG_IMG_LOADER_OFF, base + 0xe7c6000u, at, 8) == hook_n, "reg_shared's address in the hook");
        CHECK(find64(img + STG_IMG_LOADER_OFF, threadblob_blob_len, base + 0xe7c7000u, at, 8) == 1,
              "alloc_shared's address in the loader");
        CHECK(find64(img, info.bytes, base + 0xe7c7000u, at, 8) == 1 &&
                  find64(img, info.bytes, base + 0xe7c6000u, at, 8) == hook_n,
              "each address only in its own blob");
        /* the entry points: reg_entry at 0, hook2 at 0xC80, the flip hook at 0x1000, the thread entry at 0x1400 */
        CHECK(reghook_blob_len > REG_HOOK2_OFF + 8 && threadblob_blob_len > THREAD_ENTRY_OFF + 8, "entries inside");
        CHECK(is_prologue(img + STG_IMG_HOOK_OFF), "reg_entry at +0");
        CHECK(is_prologue(img + STG_IMG_HOOK_OFF + REG_HOOK2_OFF) && img[STG_IMG_HOOK_OFF + REG_HOOK2_OFF - 1] == 0xcc,
              "hook2 at +0xc80");
        CHECK(is_prologue(img + STG_IMG_LOADER_OFF), "the flip hook at +0x1000");
        CHECK(is_prologue(img + STG_IMG_LOADER_OFF + THREAD_ENTRY_OFF) &&
                  img[STG_IMG_LOADER_OFF + THREAD_ENTRY_OFF - 1] == 0xcc,
              "the thread entry at +0x1400");
        CHECK(info.sum == stg_fnv1a64(img, info.bytes), "the sum is the image's");
        sums[k] = info.sum;
        /* the same base again: the same bytes */
        static uint8_t img2[STG_IMG_MAX];
        struct stg_img_info info2;
        CHECK(stg_img_build(img2, sizeof(img2), &HOOK, &LOADER, base, &info2) == STG_IMG_OK && info2.sum == info.sum &&
                  memcmp(img, img2, info.bytes) == 0,
              "the image is not the same twice");
    }
    CHECK(sums[0] != sums[1] && sums[1] != sums[2] && sums[0] != sums[2], "the sum follows the base");

    /* the file for the owner's 10.40 base example, written as the payload will (temporary name, then rename), and the
     * stage's sum of it */
    const uint64_t base = bases[1];
    CHECK(stg_img_build(img, sizeof(img), &HOOK, &LOADER, base, &info) == STG_IMG_OK, "build");
    char path[512], tmp[520];
    snprintf(path, sizeof(path), "%s/stage.img", dir);
    snprintf(tmp, sizeof(tmp), "%s.tmp", path);
    const int fd = open(tmp, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    CHECK(fd >= 0, "open %s", tmp);
    if (fd >= 0) {
        CHECK(write(fd, img, info.bytes) == (ssize_t)info.bytes, "write");
        close(fd);
        CHECK(rename(tmp, path) == 0, "rename");
    }
    uint64_t got = 0;
    const uint64_t ssum = stage_sum_of_file(path, info.bytes, &got);
    CHECK(got == info.bytes && got == 6164u, "the stage read %llu of %zu", (unsigned long long)got, info.bytes);
    CHECK(ssum == info.sum, "the stage's sum %#llx, the builder's %#llx", (unsigned long long)ssum,
          (unsigned long long)info.sum);
    /* a short file: the stage's sum is of fewer bytes and differs */
    if (truncate(path, 4096) == 0) {
        const uint64_t short_sum = stage_sum_of_file(path, info.bytes, &got);
        CHECK(got == 4096 && short_sum != info.sum, "a short file: read %llu", (unsigned long long)got);
        const int fd2 = open(path, O_WRONLY | O_TRUNC);
        CHECK(fd2 >= 0 && write(fd2, img, info.bytes) == (ssize_t)info.bytes, "rewrite");
        if (fd2 >= 0)
            close(fd2);
    }
    /* for the run script's independent check */
    printf("image %s base %#llx bytes %zu sum %#018llx hook_patched %u loader_patched %u\n", path,
           (unsigned long long)base, info.bytes, (unsigned long long)info.sum, info.hook_patched, info.loader_patched);
}

static void test_refusals(void) {
    static uint8_t img[STG_IMG_MAX], big[0x1800];
    struct stg_img_info info;
    const uint64_t base = UINT64_C(0x8a8800000);
    /* a buffer one byte short */
    CHECK(stg_img_build(img, 0x1813, &HOOK, &LOADER, base, &info) == STG_IMG_E_CAP && info.bytes == 0, "cap");
    CHECK(stg_img_build(NULL, sizeof(img), &HOOK, &LOADER, base, &info) == STG_IMG_E_ARGS, "no buffer");
    CHECK(stg_img_build(img, sizeof(img), NULL, &LOADER, base, &info) == STG_IMG_E_ARGS, "no hook");
    CHECK(stg_img_build(img, sizeof(img), &HOOK, &LOADER, base, NULL) == STG_IMG_E_ARGS, "no info");
    /* the launch hook up to the loader's offset fits; one byte more does not */
    memset(big, 0x90, sizeof(big));
    uint8_t ph[8];
    le64(REG_PLACEHOLDER, ph);
    memcpy(big + 16, ph, 8);
    struct stg_blob h = {big, STG_IMG_LOADER_OFF, REG_PLACEHOLDER};
    CHECK(stg_img_build(img, sizeof(img), &h, &LOADER, base, &info) == STG_IMG_OK && info.hook_patched == 1, "0x1000");
    h.len = STG_IMG_LOADER_OFF + 1;
    CHECK(stg_img_build(img, sizeof(img), &h, &LOADER, base, &info) == STG_IMG_E_HOOK_LEN, "hook too long");
    h.len = 0;
    CHECK(stg_img_build(img, sizeof(img), &h, &LOADER, base, &info) == STG_IMG_E_HOOK_LEN, "empty hook");
    /* the loader up to STG_IMG_MAX fits; one byte more does not */
    le64(A_PLACEHOLDER, ph);
    memcpy(big + 16, ph, 8);
    struct stg_blob l = {big, STG_IMG_MAX - STG_IMG_LOADER_OFF, A_PLACEHOLDER};
    CHECK(stg_img_build(img, sizeof(img), &HOOK, &l, base, &info) == STG_IMG_OK && info.bytes == STG_IMG_MAX, "0x2000");
    l.len = STG_IMG_MAX - STG_IMG_LOADER_OFF + 1;
    CHECK(stg_img_build(img, sizeof(img), &HOOK, &l, base, &info) == STG_IMG_E_LOADER_LEN, "loader too long");
    /* placeholders: none in the hook; none or two in the loader; the blobs swapped */
    memset(big, 0x90, sizeof(big));
    h.len = 64;
    CHECK(stg_img_build(img, sizeof(img), &h, &LOADER, base, &info) == STG_IMG_E_HOOK_PH, "no hook placeholder");
    l.len = 64;
    CHECK(stg_img_build(img, sizeof(img), &HOOK, &l, base, &info) == STG_IMG_E_LOADER_PH, "no loader placeholder");
    memcpy(big + 8, ph, 8);
    memcpy(big + 40, ph, 8);
    memset(img, 0x77, sizeof(img));
    CHECK(stg_img_build(img, sizeof(img), &HOOK, &l, base, &info) == STG_IMG_E_LOADER_PH && info.bytes == 0,
          "two loader placeholders");
    size_t left = 0;
    for (size_t i = 0; i < STG_IMG_LOADER_OFF + 64; i++)
        left += img[i] != 0;
    CHECK(left == 0, "a refused image is cleared (%zu bytes left)", left);
    const struct stg_blob hs = {reghook_blob, sizeof(reghook_blob), A_PLACEHOLDER},
                          ls = {threadblob_blob, sizeof(threadblob_blob), REG_PLACEHOLDER};
    CHECK(stg_img_build(img, sizeof(img), &hs, &ls, base, &info) == STG_IMG_E_HOOK_PH, "placeholders swapped");
    CHECK(strcmp(stg_img_error(STG_IMG_E_LOADER_PH), "the module loader does not hold its placeholder exactly once") ==
              0,
          "an error's text");
    /* the module load's "fnv1a-64": its basis 1469598103934665603 (not the published 0xcbf29ce484222325), FNV's prime.
     * Values worked out apart (Python) with that basis */
    CHECK(stg_fnv1a64((const uint8_t *)"", 0) == UINT64_C(0x14650fb0739d0383), "the sum of nothing is the basis");
    CHECK(stg_fnv1a64((const uint8_t *)"a", 1) == UINT64_C(0x44bd8ad473cd9906), "the sum of \"a\"");
    CHECK(stg_fnv1a64((const uint8_t *)"foobar", 6) == UINT64_C(0x88fad7c0a8ff07f2), "the sum of \"foobar\"");
}

int main(int argc, char **argv) {
    if (argc != 2) {
        fprintf(stderr, "usage: stage_image_test <dir for stage.img>\n");
        return 2;
    }
    test_real_blobs(argv[1]);
    test_refusals();
    if (g_fail) {
        printf("stage_image_test: %d of %d checks FAILED\n", g_fail, g_checks);
        return 1;
    }
    printf("stage_image_test: PASS (%d checks)\n", g_checks);
    return 0;
}
