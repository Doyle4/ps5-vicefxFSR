/* Host test of native/one/langpack.inc: the pack goes to its folder once, the same file is left alone, a changed or cut
 * one is replaced whole, and a folder that cannot be made leaves nothing behind. bash native/one/tests/run_langpack_test.sh */
#include <stdarg.h>
#include <stdlib.h>
#include <sys/types.h>

static char g_said[512];
static void out(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
#define LP_DIR "lp-test/ps5-fg-lang"
#include "../langpack.inc"
static void out(const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(g_said, sizeof(g_said), fmt, ap);
    va_end(ap);
}

static int g_fail, g_checks;
#define CHECK(c, ...) do { g_checks++; if (!(c)) { g_fail++; printf("FAIL (line %d): ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)
#define F LP_DIR "/zh-Hans.bin"
static void spoil(const char *path, off_t size, const void *b, size_t n, off_t at) {
    const int fd = open(path, O_RDWR);
    if (size >= 0 && ftruncate(fd, size) != 0)
        exit(2);
    if (n && pwrite(fd, b, n, at) != (ssize_t)n)
        exit(2);
    close(fd);
}
int main(void) {
    const size_t n = (size_t)(g_lang_zh_end - g_lang_zh);
    struct stat a, b;
    CHECK(n > 1000 && !memcmp(g_lang_zh, "VFXLANG1", 8), "the pack is in the payload (%zu bytes)", n);
    (void)mkdir("lp-test", 0777);
    langpack_write();
    CHECK(lp_same(F, g_lang_zh, n) && strstr(g_said, "wrote"), "a first start writes it: %s", g_said);
    CHECK(stat(F, &a) == 0 && (size_t)a.st_size == n, "its size");
    g_said[0] = 0;
    langpack_write();
    CHECK(stat(F, &b) == 0 && a.st_ino == b.st_ino && !g_said[0], "the same file is left alone, and nothing is said");
    spoil(F, -1, "\x7f\x7f\x7f", 3, (off_t)n / 2);
    CHECK(!lp_same(F, g_lang_zh, n), "a changed byte is seen");
    langpack_write();
    CHECK(lp_same(F, g_lang_zh, n), "a changed one is replaced");
    spoil(F, (off_t)n - 1, NULL, 0, 0);
    langpack_write();
    CHECK(lp_same(F, g_lang_zh, n), "a cut one is replaced");
    spoil(F, -1, "x", 1, (off_t)n);
    CHECK(!lp_same(F, g_lang_zh, n), "a longer one is seen");
    langpack_write();
    CHECK(lp_same(F, g_lang_zh, n) && access(F ".tmp", F_OK) != 0, "a longer one is replaced, no .tmp left");
    CHECK(lp_put("lp-test/no/such", "zh-Hans.bin", g_lang_zh, n) == -1, "a folder that cannot be made: -1");
    CHECK(mkdir("lp-test/taken", 0777) == 0 && mkdir("lp-test/taken/zh-Hans.bin", 0777) == 0 &&
              lp_put("lp-test/taken", "zh-Hans.bin", g_lang_zh, n) == -1 && access("lp-test/taken/zh-Hans.bin.tmp", F_OK) != 0,
          "a folder in its place: -1, no .tmp left");
    printf("langpack_test: %s (%d checks, %d failed)\n", g_fail ? "FAIL" : "PASS", g_checks, g_fail);
    return g_fail != 0;
}
