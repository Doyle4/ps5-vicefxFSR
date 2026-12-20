/* fx-crash 3 (12-18): a text dump formatted in small chunks on the caller's stack and written as each fills - in place
 * of a large static buffer. The flicker diagnostic's dump (fsr4_f4.inc f4_flk_dump) had a 201 KiB static one, and the
 * Frame gen ON launch crash tracks the payload module's region size (every pass <= 47152 KiB, every crash >= 47424).
 * The bytes written are the same as one buffer written once, for any line shorter than the chunk
 * (tests/run_f4_chunkw_test.sh). */
#pragma once
#include <stdarg.h>
#include <stddef.h>
#include <stdio.h>
#include <unistd.h>

#define F4_CHUNKW_BYTES 4096u
struct f4_chunkw
{
    int fd;
    size_t n;            /* bytes in b not written yet */
    long long total;     /* bytes written so far */
    bool failed;         /* a write failed: the rest is dropped */
    char b[F4_CHUNKW_BYTES];
};
static inline void f4cw_flush(f4_chunkw *w)
{
    size_t off = 0;
    while (off < w->n && !w->failed)
    {
        const ssize_t r = write(w->fd, w->b + off, w->n - off);
        if (r <= 0)
        {
            w->failed = true;
            break;
        }
        off += (size_t)r;
        w->total += r;
    }
    w->n = 0;
}
/* one formatted piece (a line); a piece that does not fit what is left of the chunk goes after a flush; a piece longer
 * than the chunk itself is cut to it */
static inline void f4cw_put(f4_chunkw *w, const char *fmt, ...) __attribute__((format(printf, 2, 3)));
static inline void f4cw_put(f4_chunkw *w, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    int k = vsnprintf(w->b + w->n, sizeof(w->b) - w->n, fmt, ap);
    va_end(ap);
    if (k < 0)
        return;
    if ((size_t)k >= sizeof(w->b) - w->n)
    {
        f4cw_flush(w);
        va_start(ap, fmt);
        k = vsnprintf(w->b, sizeof(w->b), fmt, ap);
        va_end(ap);
        if (k < 0)
            return;
        if ((size_t)k >= sizeof(w->b))
            k = (int)sizeof(w->b) - 1;
    }
    w->n += (size_t)k;
}
