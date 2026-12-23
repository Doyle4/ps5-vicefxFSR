/* langpack.inc - the menu's language pack (m3b3/lang/zh-Hans.bin: the words, by lzq960605, and their glyphs) from the
 * payload to /data/viceFx/ps5-fg-lang/zh-Hans.bin, where the module reads it when the player picks CHINESE on the main
 * page's Language row (m3b3/menu_lang.h). At every start, whatever the language is: the row works at once, with nothing
 * to copy. The same file already there is left alone; a new one goes in by a rename, so a game that runs never sees half
 * of it. Included by ps5fg.c; LP_DIR exists for the host test (native/one/tests/langpack_test.c). */
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#ifndef LANG_ZH_BIN
#error "build with -DLANG_ZH_BIN=\"<path to m3b3/lang/zh-Hans.bin>\" (native/one/build.sh)"
#endif
#ifndef LP_DIR
#define LP_DIR "/data/viceFx/ps5-fg-lang"
#endif
__asm__(".section .rodata\n.balign 16\n.global g_lang_zh\ng_lang_zh:\n.incbin \"" LANG_ZH_BIN "\"\n"
        ".global g_lang_zh_end\ng_lang_zh_end:\n.previous\n");
extern const unsigned char g_lang_zh[], g_lang_zh_end[];

static int lp_same(const char *path, const unsigned char *want, size_t n) {
    static unsigned char b[32768];
    const int fd = open(path, O_RDONLY);
    if (fd < 0)
        return 0;
    size_t at = 0;
    int same = 1;
    while (same) {
        const ssize_t r = read(fd, b, sizeof(b));
        if (r <= 0) {
            same = r == 0 && at == n;
            break;
        }
        same = (size_t)r <= n - at && memcmp(b, want + at, (size_t)r) == 0;
        at += (size_t)r;
    }
    close(fd);
    return same;
}
/* 0: it was there; 1: written; -1: could not be written (errno) - the menu then stays English and says so */
static int lp_put(const char *dir, const char *name, const unsigned char *data, size_t n) {
    char path[160], tmp[168];
    snprintf(path, sizeof(path), "%s/%s", dir, name);
    snprintf(tmp, sizeof(tmp), "%s.tmp", path);
    if (lp_same(path, data, n))
        return 0;
    (void)mkdir(dir, 0777);
    const int fd = open(tmp, O_WRONLY | O_CREAT | O_TRUNC, 0777);
    if (fd < 0)
        return -1;
    size_t at = 0;
    int e = 0;
    while (at < n) {
        const ssize_t w = write(fd, data + at, n - at);
        if (w <= 0) {
            e = w < 0 ? errno : ENOSPC;
            break;
        }
        at += (size_t)w;
    }
    if (close(fd) != 0 && !e)
        e = errno;
    if (!e && rename(tmp, path) != 0)
        e = errno;
    if (e) {
        (void)unlink(tmp);
        errno = e;
        return -1;
    }
    return 1;
}
static void langpack_write(void) {
    const size_t n = (size_t)(g_lang_zh_end - g_lang_zh);
    const int r = lp_put(LP_DIR, "zh-Hans.bin", g_lang_zh, n);
    if (r > 0)
        out("menu language: wrote " LP_DIR "/zh-Hans.bin (%zu bytes)\n", n);
    else if (r < 0)
        out("menu language: could not write " LP_DIR "/zh-Hans.bin (%s): the menu stays English\n", strerror(errno));
}
