/* LD_PRELOAD malloc tracer: records malloc/free/calloc/realloc/memalign between mtrace_mark(1) and mtrace_mark(0)
 * into an mmap'd buffer, written to $MTRACE_OUT at mtrace_mark(0). Record: op, tid, a, b, c (see below). */
#define _GNU_SOURCE
#include <stdint.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/mman.h>
#include <sys/syscall.h>
extern void *__libc_malloc(size_t);
extern void __libc_free(void *);
extern void *__libc_calloc(size_t, size_t);
extern void *__libc_realloc(void *, size_t);
extern void *__libc_memalign(size_t, size_t);
typedef struct { uint32_t op, tid; uint64_t a, b, c; } rec; /* 1 malloc(b=size)->c  2 free(a)  3 calloc(b=total)->c
                                                               4 realloc(a,b)->c  5 memalign(a=align,b)->c  9 mark(a) */
static rec *g_buf; static size_t g_n, g_cap = (size_t)1 << 25;
static volatile int g_lock, g_on;
static void put(uint32_t op, uint64_t a, uint64_t b, uint64_t c)
{
    if (!g_on) return;
    while (__atomic_exchange_n(&g_lock, 1, __ATOMIC_ACQUIRE)) ;
    if (g_buf && g_n < g_cap) { rec *r = &g_buf[g_n++]; r->op = op; r->tid = (uint32_t)syscall(SYS_gettid); r->a = a; r->b = b; r->c = c; }
    __atomic_store_n(&g_lock, 0, __ATOMIC_RELEASE);
}
void mtrace_mark(int on)
{
    if (!g_buf) {
        void *p = mmap(0, g_cap * sizeof(rec), PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
        if (p == MAP_FAILED) return;
        g_buf = (rec *)p;
    }
    if (on) { g_on = 1; put(9, 1, 0, 0); return; }
    put(9, 0, 0, 0); g_on = 0;
    const char *o = getenv("MTRACE_OUT");
    if (!o) return;
    int fd = open(o, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (fd < 0) return;
    size_t left = g_n * sizeof(rec); const char *s = (const char *)g_buf;
    while (left) { ssize_t w = write(fd, s, left); if (w <= 0) break; s += w; left -= (size_t)w; }
    close(fd);
}
void *malloc(size_t n) { void *p = __libc_malloc(n); put(1, 0, n, (uint64_t)p); return p; }
void free(void *p) { if (p) put(2, (uint64_t)p, 0, 0); __libc_free(p); }
void *calloc(size_t a, size_t b) { void *p = __libc_calloc(a, b); put(3, 0, a * b, (uint64_t)p); return p; }
void *realloc(void *o, size_t n) { void *p = __libc_realloc(o, n); put(4, (uint64_t)o, n, (uint64_t)p); return p; }
void *memalign(size_t al, size_t n) { void *p = __libc_memalign(al, n); put(5, al, n, (uint64_t)p); return p; }
void *aligned_alloc(size_t al, size_t n) { return memalign(al, n); }
int posix_memalign(void **m, size_t al, size_t n) { void *p = memalign(al, n); if (!p) return 12; *m = p; return 0; }
void *valloc(size_t n) { return memalign(4096, n); }
